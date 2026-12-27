/* ROM-traced C hooked into the live game: shared helpers and the table row
 * format, for the hook areas (the files in ports/common/hle/) and the harness (hle_core.c).
 *
 * Each wrapper takes its result from the decomp/src/modern/ function and
 * rebuilds what the asm leaves behind for the caller: scratch registers,
 * NZCV (callers branch on them: TestEventFlag returns in Z), and the stale
 * words a push writes below sp. If the C disagrees with the asm, r0 or RAM
 * differs and `mmbn4 --diff` reports the frame.
 *
 * Addresses are Red Sun's; Blue Moon's code_02 is 4 bytes later (the event
 * flag routines), code_00 is not shifted (decomp/symbols/map_rs_bm.txt).
 * Each hook checks the function's first word and its return instructions
 * before it patches anything. */
#ifndef MMBN4_HLE_UTIL_H
#define MMBN4_HLE_UTIL_H

#include "hle_hooks.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "modern_api.h"

/* ---- flag helpers (ARMv4T semantics) ---- */

static inline uint32_t nz(uint32_t cpsr, uint32_t r) {
    cpsr &= ~(EMU_CPSR_N | EMU_CPSR_Z);
    if (r & 0x80000000u) cpsr |= EMU_CPSR_N;
    if (r == 0) cpsr |= EMU_CPSR_Z;
    return cpsr;
}

static inline uint32_t set_cv(uint32_t cpsr, int c, int v) {
    cpsr &= ~(EMU_CPSR_C | EMU_CPSR_V);
    if (c) cpsr |= EMU_CPSR_C;
    if (v) cpsr |= EMU_CPSR_V;
    return cpsr;
}

/* adds a + b: all four flags */
static inline uint32_t flags_add(uint32_t cpsr, uint32_t a, uint32_t b) {
    uint32_t r = a + b;
    return nz(set_cv(cpsr, r < a, (int) ((~(a ^ b) & (a ^ r)) >> 31)), r);
}

/* cmp a, b: all four flags */
static inline uint32_t flags_cmp(uint32_t cpsr, uint32_t a, uint32_t b) {
    uint32_t r = a - b;
    return nz(set_cv(cpsr, a >= b, (int) (((a ^ b) & (a ^ r)) >> 31)), r);
}

static inline bool cond_lt(uint32_t cpsr) { return !!(cpsr & EMU_CPSR_N) != !!(cpsr & EMU_CPSR_V); }
static inline bool cond_le(uint32_t cpsr) { return (cpsr & EMU_CPSR_Z) || cond_lt(cpsr); }

/* push {regs..., lr}: the words land below sp; sp itself is restored by the pop. */
static inline void push_words(Emu* emu, uint32_t sp, const uint32_t* vals, int n) {
    for (int i = 0; i < n; ++i) emu_write32(emu, sp - 4u * (uint32_t) (n - i), vals[i]);
}

/* Host pointer to GBA RAM (EWRAM or IWRAM), or NULL. */
static inline uint8_t* ram_ptr(Emu* emu, uint32_t addr, uint32_t len) {
    EmuMemRegion reg;
    uint32_t base;
    if (addr >= 0x02000000u && addr < 0x02040000u) reg = EMU_MEM_EWRAM, base = 0x02000000u;
    else if (addr >= 0x03000000u && addr < 0x03008000u) reg = EMU_MEM_IWRAM, base = 0x03000000u;
    else return NULL;
    size_t size = 0;
    uint8_t* p = emu_mem_ptr(emu, reg, &size);
    if (!p || addr - base + len > size) return NULL;
    return p + (addr - base);
}

#define MUTATE(user) ((user) != NULL)

/* Cycles charged per call, on top of the return's pipeline refill: the mode
 * of the asm's entry-to-return time measured with --hle probe (US Red Sun,
 * 1,800 boot frames, 2026-12-25). Ortho had no calls there: estimated from
 * its 37 instructions. Timing differences only move interrupts; see the
 * --diff notes in ports/pc/src/main.c. */
#define HLE_CYCLES_SEED_RNG         8
#define HLE_CYCLES_GET_RNG          38
#define HLE_CYCLES_TEST_EVENT_FLAG  21
#define HLE_CYCLES_SET_EVENT_FLAG   23
#define HLE_CYCLES_ORTHO            60
#define HLE_CYCLES_OVERLAP          74
#define HLE_CYCLES_CHECKSUM         425000

/* the three RNG states (primary as SeedRNG writes it) */
#define RNG_ADDR 0x02001790u
/* ---- the RNG family, 0x08001B00..0x08001B60 ----
 * push {r7,lr}; r7 = state; v = rotl1(state) + 1 ^ mask; store; [positive:
 * lsls r0,#1; lsrs r0,#1]; pop {r7,pc}. Three states: primary 0x02001790,
 * secondary 0x020015D4, tertiary 0x02001E98. */
#define RNG2_ADDR 0x020015D4u
#define RNG3_ADDR 0x02001E98u

static inline int rng_step(Emu* emu, EmuCpu* c, void* user, uint32_t addr, bool positive) {
    uint32_t sp = c->r[13];
    const uint32_t pushed[2] = { c->r[7], c->r[14] };
    push_words(emu, sp, pushed, 2);
    u32 state = emu_read32(emu, addr);
    uint32_t old = state;
    u32 v = positive ? (u32) StepPositiveSignedRNG(&state) : StepRNG(&state);
    if (MUTATE(user)) v ^= 1, state ^= 1;
    emu_write32(emu, addr, state);
    uint32_t r2 = old << 1, r3 = old >> 31, t = r2 + r3;
    uint32_t cpsr = flags_add(c->cpsr, t, 1);  /* adds r0, #1 gives C and V */
    cpsr = nz(cpsr, state);                      /* eors r0, r1 gives N and Z */
    if (positive) {
        /* lsls r0, #1 (C = bit 31); lsrs r0, #1 (C = 0, N = 0) */
        cpsr = nz(set_cv(cpsr, 0, !!(cpsr & EMU_CPSR_V)), state & 0x7FFFFFFFu);
    }
    c->cpsr = cpsr;
    c->r[0] = v;
    c->r[1] = RNG_XOR_MASK;
    c->r[2] = r2;
    c->r[3] = r3;
    c->r[15] = c->r[14];
    return HLE_CYCLES_GET_RNG + (positive ? 2 : 0);
}

/* ---- BIOS calls, as mGBA's HLE BIOS runs them (the port loads no BIOS file) ----
 * Div (svc 6): r0 = quotient, r1 = remainder, r3 = |quotient|. Sqrt (svc 8):
 * r0 only. ArcTan2 (svc 0xA): r0 = u16 angle, r1 = the polynomial's a (or y
 * on an axis), r3 = 0x170. Flags are untouched. A zero divisor hangs real
 * hardware, so the wrappers decline those calls. */
static inline int32_t atan_poly(int32_t i, int32_t* a_out) {
    int32_t a = -((i * i) >> 14);
    int32_t b = ((0xA9 * a) >> 14) + 0x390;
    b = ((b * a) >> 14) + 0x91C;
    b = ((b * a) >> 14) + 0xFB6;
    b = ((b * a) >> 14) + 0x16AA;
    b = ((b * a) >> 14) + 0x2081;
    b = ((b * a) >> 14) + 0x3651;
    b = ((b * a) >> 14) + 0xA2F9;
    *a_out = a;
    return (int16_t) ((i * b) >> 16);
}

static inline uint32_t swi_atan2(int32_t x, int32_t y, uint32_t* r1) {
    int32_t a = 0, res;
    *r1 = (uint32_t) y;
    if (!y) return x >= 0 ? 0 : 0x8000;
    if (!x) return y >= 0 ? 0x4000 : 0xC000;
    if (y >= 0) {
        if (x >= 0 && x >= y) res = atan_poly((y << 14) / x, &a);
        else if (x < 0 && -x >= y) res = atan_poly((y << 14) / x, &a) + 0x8000;
        else res = 0x4000 - atan_poly((x << 14) / y, &a);
    } else {
        if (x <= 0 && -x > -y) res = atan_poly((y << 14) / x, &a) + 0x8000;
        else if (x > 0 && x >= -y) res = atan_poly((y << 14) / x, &a) + 0x10000;
        else res = 0xC000 - atan_poly((x << 14) / y, &a);
    }
    *r1 = (uint32_t) a;
    return (uint16_t) res;
}

static inline uint32_t swi_sqrt(uint32_t v) {
    uint32_t s = (uint32_t) sqrt((double) v);
    while ((uint64_t) s * s > v) --s;
    while ((uint64_t) (s + 1) * (s + 1) <= v) ++s;
    return s;
}

/* false on a zero divisor */
static inline bool swi_div(uint32_t num, uint32_t den, uint32_t* q, uint32_t* rem, uint32_t* absq) {
    int32_t n = (int32_t) num, d = (int32_t) den;
    if (!d) return false;
    if (d == -1 && n == INT32_MIN) {
        *q = 0x80000000u, *rem = 0, *absq = 0x80000000u;
        return true;
    }
    int32_t qq = n / d;
    *q = (uint32_t) qq, *rem = (uint32_t) (n % d), *absq = qq < 0 ? 0u - (uint32_t) qq : (uint32_t) qq;
    return true;
}

static inline uint32_t abs32(uint32_t v) { return (int32_t) v < 0 ? 0u - v : v; }

/* Host pointer for len bytes of EWRAM or IWRAM, or NULL (also for len 0). */
static inline uint8_t* ram_span(Emu* emu, uint32_t addr, uint32_t len) { return len ? ram_ptr(emu, addr, len) : NULL; }

/* Reads len bytes from RAM or ROM into buf (len <= cap); false if neither. */
static inline bool read_src(Emu* emu, uint32_t addr, uint32_t len, uint8_t* buf, uint32_t cap) {
    if (len > cap) return false;
    bool rom = addr >= 0x08000000u && addr + len <= 0x0A000000u && addr + len >= addr;
    if (!rom && !ram_span(emu, addr, len)) return false;
    for (uint32_t i = 0; i < len; ++i) buf[i] = (uint8_t) emu_read8(emu, addr + i);
    return true;
}

/* CylinderCol_Push (camera_col.c), for the areas whose functions call it */
int hle_cylinder_push(Emu* emu, EmuCpu* c, void* user);

#define HLE_MAX_EXITS 8  /* return instructions per hooked function (BN4_DIRECTION has 5) */
/* ---- LZ77UnComp as mGBA's HLE BIOS runs it: the save_lz77 hooks and the sprite loaders
 * that call them ---- */
#define LZ77_MAX_OUT 0x40000u

/* Length of the source stream, or 0 if the C cannot model it. */
static inline uint32_t lz77_scan(Emu* emu, uint32_t src, uint32_t size, bool vram) {
    uint32_t pos = 4, out = 0;
    while (out < size) {
        uint32_t flags = emu_read8(emu, src + pos++);
        for (int bit = 0; bit < 8 && out < size; ++bit, flags <<= 1) {
            if (!(flags & 0x80)) {
                ++pos, ++out;
                continue;
            }
            uint32_t b1 = emu_read8(emu, src + pos), b2 = emu_read8(emu, src + pos + 1);
            uint32_t count = (b1 >> 4) + 3, disp = ((b1 & 0xF) << 8 | b2) + 1;
            if (disp > out || (vram && disp == 1) || out + count > size) return 0;
            pos += 2, out += count;
        }
    }
    return pos;
}

/* bios.c _unLz77 over a stream lz77_scan accepted: its bus accesses, writing
 * the bytes of out to dst. Returns the cycle count (biosStall). */
static inline int lz77_unpack(Emu* emu, uint32_t src, uint32_t dst, const uint8_t* out, uint32_t size, bool vram) {
    int cycles = 20;
    emu_timed_load(emu, src, 4, &cycles);
    uint32_t source = src + 4, i = 0, flags = 0;
    int blocks = 0;
    while (i < size) {
        cycles += 14;
        if (!blocks) {
            flags = emu_timed_load(emu, source++, 1, &cycles);
            blocks = 8;
            continue;
        }
        cycles += 18;
        bool match = flags & 0x80;
        uint32_t count = 1, from = 0;
        if (match) {
            uint32_t lo = emu_timed_load(emu, source + 1, 1, &cycles);
            uint32_t block = emu_timed_load(emu, source, 1, &cycles) << 8 | lo;
            source += 2;
            from = dst + i - (block & 0xFFF) - 1;
            count = (block >> 12) + 3;
        } else {
            emu_timed_load(emu, source++, 1, &cycles);
        }
        for (; count; --count, ++i, ++from) {
            if (match) {
                cycles += 10;
                emu_timed_load(emu, vram ? from & ~1u : from, vram ? 2 : 1, &cycles);
            }
            if (!vram) emu_timed_store(emu, dst + i, out[i], 1, &cycles);
            else if (i & 1) emu_timed_store(emu, dst + i - 1, (uint32_t) (out[i - 1] | out[i] << 8), 2, &cycles);
            if (match && vram) cycles += 4;
        }
        flags <<= 1;
        --blocks;
    }
    return cycles;
}

typedef struct {
    const char* name;
    uint32_t addr;      /* Red Sun */
    uint32_t bm_delta;  /* Blue Moon = Red Sun + this */
    uint32_t first;     /* the function's first word (same in both ROMs) */
    EmuHleFn fn;
    uint32_t exits[HLE_MAX_EXITS];  /* Red Sun addresses of the return instructions (pop {..pc} / mov pc, lr); unused ones 0 */
    bool bios;          /* calls BIOS Div/Sqrt/ArcTan2: see BIOS_SCRATCH in check mode */
    bool required;      /* the smoke test's game runs must reach it (hle_required_list) */
} HleDef;

/* BN4_EMOTION's wrapper (navi_stats.c), for wrappers whose asm calls it. */
int hle_battle_emotion(Emu* emu, EmuCpu* c, void* user);

/* One area of the table: its rows and its --hle-fuzz input setup (registry.c). */
typedef void (*HleFuzzFn)(Emu* emu, const char* name, EmuCpu* c, uint32_t sl);
typedef struct {
    const char* file;
    const HleDef* defs;
    const int* n;
    HleFuzzFn fuzz;
} HleArea;
extern const HleArea hle_areas[];
extern const int hle_n_areas;
#define HLE_MAX_DEFS 1024 /* rows in all areas together */

/* ---- --hle-fuzz random inputs (the state is set per function by hle_check_fuzz) ---- */
#define FUZZ_SCRATCH 0x0203F000u
extern uint32_t hle_fuzz_rng;
static inline uint32_t frand(void) {
    uint32_t x = hle_fuzz_rng;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    return hle_fuzz_rng = x;
}
/* small signed value in [-span, span] */
static inline uint32_t fsmall(uint32_t span) { return (uint32_t) ((int32_t) (frand() % (2 * span + 1)) - (int32_t) span); }

/* ---- composite hooks: a function that calls others, transcribed call by call ----
 * A body works on a copy of the registers (n->c). Calls go to the callee's own
 * hook wrapper (hle_call), so a nested callee leaves what it leaves in check
 * mode. A callee that declines makes the whole call decline; a "txn" hook then
 * also puts EWRAM and IWRAM back, so a body need not predict every decline. */
typedef struct {
    Emu* emu;
    EmuCpu c;
    int cyc;
    bool fail;
} HleNest;

static inline EmuHleFn hle_callee(const char* name) {
    for (int a = 0; a < hle_n_areas; ++a)
        for (int j = 0; j < *hle_areas[a].n; ++j)
            if (!strcmp(hle_areas[a].defs[j].name, name)) return hle_areas[a].defs[j].fn;
    return NULL;
}

/* bl at bl_addr to the hooked function `name`, with n->c's registers */
static inline void hle_call(HleNest* n, const char* name, uint32_t bl_addr) {
    if (n->fail) return;
    EmuHleFn fn = hle_callee(name);
    uint32_t pc = n->c.r[15];
    n->c.r[14] = (bl_addr + 4) | 1u;
    int cyc = fn ? fn(n->emu, &n->c, NULL) : -1;
    n->c.r[15] = pc;
    if (cyc < 0) n->fail = true;
    else n->cyc += cyc + 4;
}

/* push/pop {regs in mask (bits 0..12), lr/pc}: sp moves as the asm's does */
static inline void hle_push(HleNest* n, unsigned mask, bool lr) {
    uint32_t w[16];
    int k = 0;
    for (int r = 0; r < 13; ++r)
        if (mask & (1u << r)) w[k++] = n->c.r[r];
    if (lr) w[k++] = n->c.r[14];
    push_words(n->emu, n->c.r[13], w, k);
    n->c.r[13] -= 4u * (uint32_t) k;
}
static inline void hle_pop(HleNest* n, unsigned mask, bool pc) {
    for (int r = 0; r < 13; ++r)
        if (mask & (1u << r)) n->c.r[r] = emu_read32(n->emu, n->c.r[13]), n->c.r[13] += 4;
    if (pc) n->c.r[13] += 4;
}
static inline void hle_cmp(HleNest* n, uint32_t a, uint32_t b) { n->c.cpsr = flags_cmp(n->c.cpsr, a, b); }
static inline void hle_nz(HleNest* n, uint32_t v) { n->c.cpsr = nz(n->c.cpsr, v); }
static inline void hle_adds(HleNest* n, uint32_t a, uint32_t b) { n->c.cpsr = flags_add(n->c.cpsr, a, b); }

typedef void (*HleBody)(HleNest* n);

static inline int hle_run(Emu* emu, EmuCpu* c, void* user, HleBody body, int cycles, bool txn) {
    static uint8_t save_ew[0x40000], save_iw[0x8000];
    static int depth;
    if (c->r[13] < 0x03000200u || c->r[13] > 0x03008000u || (c->r[13] & 3u)) return -1;
    size_t ews = 0, iws = 0;
    uint8_t* ew = emu_mem_ptr(emu, EMU_MEM_EWRAM, &ews);
    uint8_t* iw = emu_mem_ptr(emu, EMU_MEM_IWRAM, &iws);
    bool save = txn && !depth;
    if (save) memcpy(save_ew, ew, sizeof save_ew), memcpy(save_iw, iw, sizeof save_iw), ++depth;
    HleNest n = { emu, *c, 0, false };
    body(&n);
    if (save) {
        --depth;
        if (n.fail) memcpy(ew, save_ew, sizeof save_ew), memcpy(iw, save_iw, sizeof save_iw);
    }
    if (n.fail) return -1;
    if (MUTATE(user)) n.c.r[0] ^= 1;
    n.c.r[15] = c->r[14];
    *c = n.c;
    return cycles + n.cyc;
}
#define HLE_BODY(fn, body, cycles, txn) \
    static int fn(Emu* e, EmuCpu* c, void* u) { return hle_run(e, c, u, body, cycles, txn); }

/* Rows whose cost does not vary are charged their --hle probe median whole
 * (BM battle and RS forced; docs/tests/hle-c3-b2b.md), not own + callees. */
#define HLE_FIXED(fn, body, total, txn)                              \
    static int fn(Emu* e, EmuCpu* c, void* u) {                      \
        return hle_run(e, c, u, body, 0, txn) < 0 ? -1 : (total);    \
    }

/* The whole 8 MB ROM as the C's (rom, romSize) arguments, read once per run. */
#define HLE_ROM_SIZE 0x800000u
static inline const uint8_t* hle_rom(Emu* emu) {
    static uint8_t* rom;
    static char code[16];
    char now[16];
    emu_game_code(emu, now);
    if (!rom) rom = malloc(HLE_ROM_SIZE);
    if (strcmp(code, now)) {
        for (uint32_t i = 0; i < HLE_ROM_SIZE; i += 4) {
            uint32_t v = emu_read32(emu, 0x08000000u + i);
            memcpy(rom + i, &v, 4);
        }
        strcpy(code, now);
    }
    return rom;
}

#endif
