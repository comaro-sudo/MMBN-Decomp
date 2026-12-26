/* ROM-traced C hooked into the live game (plan C-1, see hle_hooks.h).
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
#include "hle_hooks.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "modern_api.h"

/* ---- flag helpers (ARMv4T semantics) ---- */

static uint32_t nz(uint32_t cpsr, uint32_t r) {
    cpsr &= ~(EMU_CPSR_N | EMU_CPSR_Z);
    if (r & 0x80000000u) cpsr |= EMU_CPSR_N;
    if (r == 0) cpsr |= EMU_CPSR_Z;
    return cpsr;
}

static uint32_t set_cv(uint32_t cpsr, int c, int v) {
    cpsr &= ~(EMU_CPSR_C | EMU_CPSR_V);
    if (c) cpsr |= EMU_CPSR_C;
    if (v) cpsr |= EMU_CPSR_V;
    return cpsr;
}

/* adds a + b: all four flags */
static uint32_t flags_add(uint32_t cpsr, uint32_t a, uint32_t b) {
    uint32_t r = a + b;
    return nz(set_cv(cpsr, r < a, (int) ((~(a ^ b) & (a ^ r)) >> 31)), r);
}

/* cmp a, b: all four flags */
static uint32_t flags_cmp(uint32_t cpsr, uint32_t a, uint32_t b) {
    uint32_t r = a - b;
    return nz(set_cv(cpsr, a >= b, (int) (((a ^ b) & (a ^ r)) >> 31)), r);
}

static bool cond_lt(uint32_t cpsr) { return !!(cpsr & EMU_CPSR_N) != !!(cpsr & EMU_CPSR_V); }

/* push {regs..., lr}: the words land below sp; sp itself is restored by the pop. */
static void push_words(Emu* emu, uint32_t sp, const uint32_t* vals, int n) {
    for (int i = 0; i < n; ++i) emu_write32(emu, sp - 4u * (uint32_t) (n - i), vals[i]);
}

/* Host pointer to GBA RAM (EWRAM or IWRAM), or NULL. */
static uint8_t* ram_ptr(Emu* emu, uint32_t addr, uint32_t len) {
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

/* ---- 0x08001AF8 SeedRNG: ldr r0,=seed; ldr r1,=0x02001790; str r0,[r1]; mov pc,lr ---- */
#define RNG_ADDR 0x02001790u

static int hle_seed_rng(Emu* emu, EmuCpu* c, void* user) {
    u32 v = 0;
    SeedRNG(&v);
    if (MUTATE(user)) v ^= 1;
    emu_write32(emu, RNG_ADDR, v);
    c->r[0] = v;
    c->r[1] = RNG_ADDR;
    c->r[15] = c->r[14];
    return HLE_CYCLES_SEED_RNG;
}

/* ---- 0x08001B00 GetRNG: push {r7,lr}; rotate-left-1 + 1, eor mask; pop {r7,pc} ---- */
static int hle_get_rng(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13];
    const uint32_t pushed[2] = { c->r[7], c->r[14] };
    push_words(emu, sp, pushed, 2);
    u32 state = emu_read32(emu, RNG_ADDR);
    uint32_t old = state;
    u32 v = StepRNG(&state);
    if (MUTATE(user)) v ^= 1, state = v;
    emu_write32(emu, RNG_ADDR, state);
    uint32_t r2 = old << 1, r3 = old >> 31, t = r2 + r3;
    uint32_t cpsr = flags_add(c->cpsr, t, 1);  /* adds r0, #1 gives C and V */
    c->cpsr = nz(cpsr, v);                       /* eors r0, r1 gives N and Z */
    c->r[0] = v;
    c->r[1] = RNG_XOR_MASK;
    c->r[2] = r2;
    c->r[3] = r3;
    c->r[15] = c->r[14];
    return HLE_CYCLES_GET_RNG;
}

/* ---- event flags (sl = gToolkit, [sl+0x48] = flag bytes, MSB first) ----
 * Common head: r3 = base + (id >> 3) (adds: C, V); r1 = 0x80 >> (id & 7).
 * The shifts leave C = 0; V comes from the add. */
static bool flag_head(Emu* emu, const EmuCpu* c, uint32_t* base, uint32_t* addr, uint32_t* mask, uint32_t* cpsr,
                      struct Toolkit* tk) {
    uint32_t id = c->r[0];
    *base = emu_read32(emu, c->r[10] + 0x48);
    *addr = *base + (id >> 3);
    *mask = 0x80u >> (id & 7);
    uint8_t* flags = ram_ptr(emu, *base, (id >> 3) + 1);
    if (!flags || id > 0xFFFF) return false;  /* not a case the C models: let the asm run */
    memset(tk, 0, sizeof *tk);
    tk->eventFlags = flags;
    uint32_t f = flags_add(c->cpsr, *base, id >> 3);
    *cpsr = set_cv(f, 0, !!(f & EMU_CPSR_V));
    return true;
}

/* 0x080250A0 TestEventFlag: ...; ldrb r0,[r3]; tst r0,r1; mov pc,lr (result in Z) */
static int hle_test_event_flag(Emu* emu, EmuCpu* c, void* user) {
    uint32_t base, addr, mask, cpsr;
    struct Toolkit tk;
    if (!flag_head(emu, c, &base, &addr, &mask, &cpsr, &tk)) return -1;
    int set = EventFlagTest(&tk, (u16) c->r[0]);
    if (MUTATE(user)) set = !set;
    c->r[0] = emu_read8(emu, addr);
    c->r[1] = mask;
    c->r[3] = addr;
    c->cpsr = nz(cpsr, set ? mask : 0);
    c->r[15] = c->r[14];
    return HLE_CYCLES_TEST_EVENT_FLAG;
}

/* 0x0802504C SetEventFlag: ...; ldrb r0,[r3]; orrs r0,r1; strb r0,[r3]; mov pc,lr */
static int hle_set_event_flag(Emu* emu, EmuCpu* c, void* user) {
    uint32_t base, addr, mask, cpsr;
    struct Toolkit tk;
    if (!flag_head(emu, c, &base, &addr, &mask, &cpsr, &tk)) return -1;
    EventFlagSet(&tk, (u16) (MUTATE(user) ? c->r[0] + 1 : c->r[0]));
    uint32_t byte = emu_read8(emu, addr);
    c->r[0] = byte;
    c->r[1] = mask;
    c->r[3] = addr;
    c->cpsr = nz(cpsr, byte);
    c->r[15] = c->r[14];
    return HLE_CYCLES_SET_EVENT_FLAG;
}

/* ---- 0x08003578 WorldToScreen_Ortho(r0 = object position) ----
 * push {r4-r7,lr}; r3 = [sl+0xC] (camera); in range: r0 = x, r1 = y, r2 = 1;
 * else r0 = 0xA0, r1 = 0x50, r2 = 0. r4-r7 come back from the stack. */
#define ORTHO_FLIP_ADDR 0x0200A3C8u

static int hle_world_to_screen_ortho(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13];
    const uint32_t pushed[5] = { c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, pushed, 5);
    uint32_t pos = c->r[0];
    uint32_t cam = emu_read32(emu, c->r[10] + 0xC);
    s32 wx = (s32) emu_read32(emu, pos), wy = (s32) emu_read32(emu, pos + 4), wz = (s32) emu_read32(emu, pos + 8);
    s32 cx = (s32) emu_read32(emu, cam + 0x38), cy = (s32) emu_read32(emu, cam + 0x3C), cz = (s32) emu_read32(emu, cam + 0x40);
    u8 flip = (u8) emu_read8(emu, ORTHO_FLIP_ADDR);
    s32 ox = 0, oy = 0;
    u32 in = RomWorldToScreenOrtho(wx, wy, wz, cx, cy, cz, flip, &ox, &oy);
    if (MUTATE(user)) ox += 1;

    /* The asm's compare chain, for the flags the caller sees. */
    uint32_t sx = (uint32_t) ((s16) (wx >> 16) - (cx >> 16));
    if (flip) sx = 0u - sx;
    sx += 0x78;
    uint32_t sy = (uint32_t) (((s16) (wy >> 16) - (cy >> 16)) + 0x50) - (uint32_t) ((s16) (wz >> 16) - (cz >> 16));
    uint32_t cpsr = c->cpsr;
    bool out = false;
    cpsr = flags_cmp(cpsr, sx, (uint32_t) -0x20);
    if (cond_lt(cpsr)) out = true;
    if (!out) { cpsr = flags_cmp(cpsr, sx, 0x110); if (!cond_lt(cpsr)) out = true; }
    if (!out) { cpsr = flags_cmp(cpsr, sy, (uint32_t) -0x20); if (cond_lt(cpsr)) out = true; }
    if (!out) { cpsr = flags_cmp(cpsr, sy, 0xE0); if (!cond_lt(cpsr)) out = true; }

    c->r[3] = cam;
    if (!out) {
        /* adds r0, r1, #0; adds r1, r6, #0 (C = V = 0); movs r2, #1 */
        cpsr = nz(set_cv(cpsr, 0, 0), 1);
    } else {
        cpsr = nz(cpsr, 0);  /* movs r2, #0 */
    }
    c->r[0] = (uint32_t) ox;
    c->r[1] = (uint32_t) oy;
    c->r[2] = in;
    c->cpsr = cpsr;
    c->r[15] = c->r[14];
    return HLE_CYCLES_ORTHO;
}

/* ---- 0x08003728 CylinderCol_TestOverlap(r0 = a, r1 = b) ----
 * Entry layout: s16 x, y, z at +0/+2/+4; u8 radius +6, height +7.
 * push {lr}; clobbers r2-r6 (callee-saved by the ABI, but not here). */
static void read_cyl(Emu* emu, uint32_t p, struct RomCylinderEntry* e) {
    memset(e, 0, sizeof *e);
    e->x = (s16) emu_read16(emu, p);
    e->y = (s16) emu_read16(emu, p + 2);
    e->z = (s16) emu_read16(emu, p + 4);
    e->radius = (u8) emu_read8(emu, p + 6);
    e->height = (u8) emu_read8(emu, p + 7);
}

static int hle_cylinder_test_overlap(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13];
    const uint32_t pushed[1] = { c->r[14] };
    push_words(emu, sp, pushed, 1);
    struct RomCylinderEntry a, b;
    read_cyl(emu, c->r[0], &a);
    read_cyl(emu, c->r[1], &b);
    u32 hit = RomCylinderColTestOverlap(&a, &b);
    if (MUTATE(user)) hit = !hit;

    /* The asm's path, for r2-r6 and the flags. */
    uint32_t dx = (uint32_t) ((s32) a.x - b.x), dy = (uint32_t) ((s32) a.y - b.y);
    uint32_t d2 = dx * dx + dy * dy;
    uint32_t rs = (uint32_t) a.radius + b.radius, rs2 = rs * rs;
    uint32_t r2, r3, r4, r5 = dy, r6;
    uint32_t cpsr = flags_cmp(c->cpsr, d2, rs2);
    if (!(cpsr & EMU_CPSR_N)) {
        r2 = d2, r3 = rs2, r4 = rs, r6 = 2;
    } else {
        r6 = 4;
        uint32_t az = (uint32_t) (s32) a.z, bz = (uint32_t) (s32) b.z;
        cpsr = flags_cmp(cpsr, az, bz);
        if (!(cpsr & EMU_CPSR_N)) {
            r4 = b.height;
            r2 = az, r3 = bz + r4;
            cpsr = flags_cmp(cpsr, r2, r3);
        } else {
            r4 = a.height;
            r3 = bz, r2 = az + r4;
            cpsr = flags_cmp(cpsr, r3, r2);
        }
    }
    c->r[0] = hit;
    c->r[2] = r2;
    c->r[3] = r3;
    c->r[4] = r4;
    c->r[5] = r5;
    c->r[6] = r6;
    c->cpsr = nz(cpsr, hit);  /* movs r0, #0 / #1 */
    c->r[15] = c->r[14];
    return HLE_CYCLES_OVERLAP;
}

/* ---- table ---- */

typedef struct {
    const char* name;
    uint32_t addr;      /* Red Sun */
    uint32_t bm_delta;  /* Blue Moon = Red Sun + this */
    uint32_t first;     /* the function's first word (same in both ROMs) */
    EmuHleFn fn;
    uint32_t exits[4];  /* Red Sun addresses of the return instructions (pop {..pc} / mov pc, lr) */
} HleDef;

static const HleDef DEFS[] = {
    { "SeedRNG", 0x08001AF8u, 0, 0x4920481Fu, hle_seed_rng, { 0x08001AFEu } },
    { "GetRNG", 0x08001B00u, 0, 0x4F1FB580u, hle_get_rng, { 0x08001B14u } },
    { "TestEventFlag", 0x080250A0u, 4, 0x6C9B4653u, hle_test_event_flag, { 0x080250B4u } },
    { "SetEventFlag", 0x0802504Cu, 4, 0x6C9B4653u, hle_set_event_flag, { 0x08025062u } },
    { "WorldToScreen_Ortho", 0x08003578u, 0, 0x4653B5F0u, hle_world_to_screen_ortho, { 0x080035D2u, 0x080035DAu } },
    { "CylinderCol_TestOverlap", 0x08003728u, 0, 0x2600B500u, hle_cylinder_test_overlap,
      { 0x08003754u, 0x0800376Au, 0x08003776u, 0x0800377Au } },
};
#define N_DEFS ((int) (sizeof DEFS / sizeof DEFS[0]))

/* This ROM's address shift for DEFS (0 for Red Sun), or -1 if not BN4 US. */
static int64_t rom_delta(const Emu* emu, const HleDef* d) {
    char code[16];
    emu_game_code(emu, code);
    if (!strcmp(code, "AGB-B4WE")) return 0;
    if (!strcmp(code, "AGB-B4BE")) return d->bm_delta;
    return -1;
}

/* Checks the function is where DEFS says (first word, and every return is a
 * pop {.., pc} or mov pc, lr). Returns its shift, or -1 with a message. */
static int64_t def_locate(Emu* emu, int i) {
    const HleDef* d = &DEFS[i];
    int64_t delta = rom_delta(emu, d);
    if (delta < 0) {
        fprintf(stderr, "hle: not a US BN4 ROM: no hooks\n");
        return -1;
    }
    uint32_t a = d->addr + (uint32_t) delta;
    if (emu_read32(emu, a) != d->first) {
        fprintf(stderr, "hle: %s: %08X does not start the expected code (ROM changed?)\n", d->name, (unsigned) a);
        return -1;
    }
    for (int e = 0; e < 4 && d->exits[e]; ++e) {
        uint16_t op = (uint16_t) emu_read16(emu, d->exits[e] + (uint32_t) delta);
        if ((op & 0xFF00) != 0xBD00 && op != 0x46F7) {
            fprintf(stderr, "hle: %s: no return at %08X\n", d->name, (unsigned) (d->exits[e] + (uint32_t) delta));
            return -1;
        }
    }
    return delta;
}

/* hook id per def, per Emu (at most 4 Emus, as in emu_mgba.c) */
static struct {
    const Emu* emu;
    int id[N_DEFS];
} g_installed[4];

static bool in_list(const char* list, const char* name) {
    if (!strcmp(list, "all")) return true;
    size_t n = strlen(name);
    for (const char* p = list; *p;) {
        const char* end = strchr(p, ',');
        size_t len = end ? (size_t) (end - p) : strlen(p);
        if (len == n && !strncmp(p, name, n)) return true;
        if (!end) break;
        p = end + 1;
    }
    return false;
}

int hle_install(Emu* emu, const char* list, const char* mutate) {
    if (!list || !*list) return 0;
    /* every name in list must exist */
    if (strcmp(list, "all")) {
        for (const char* p = list; *p;) {
            const char* end = strchr(p, ',');
            size_t len = end ? (size_t) (end - p) : strlen(p);
            bool known = false;
            for (int i = 0; i < N_DEFS; ++i)
                if (strlen(DEFS[i].name) == len && !strncmp(p, DEFS[i].name, len)) known = true;
            if (!known) {
                fprintf(stderr, "hle: unknown hook '%.*s' (known: %s)\n", (int) len, p, hle_list());
                return -1;
            }
            if (!end) break;
            p = end + 1;
        }
    }
    if (mutate && *mutate) {
        bool known = false;
        for (int i = 0; i < N_DEFS; ++i) known |= !strcmp(DEFS[i].name, mutate);
        if (!known) {
            fprintf(stderr, "hle: unknown mutate target '%s'\n", mutate);
            return -1;
        }
    }
    int slot = -1;
    for (int i = 0; i < 4; ++i)
        if (!g_installed[i].emu || g_installed[i].emu == emu) { slot = i; break; }
    if (slot < 0) return -1;
    g_installed[slot].emu = emu;
    int count = 0;
    for (int i = 0; i < N_DEFS; ++i) {
        g_installed[slot].id[i] = -1;
        if (!in_list(list, DEFS[i].name)) continue;
        void* user = (mutate && !strcmp(mutate, DEFS[i].name)) ? (void*) emu : NULL;
        int64_t delta = def_locate(emu, i);
        if (delta < 0) return -1;
        int id = emu_hle_add(emu, DEFS[i].addr + (uint32_t) delta, DEFS[i].fn, user);
        if (id < 0) {
            fprintf(stderr, "hle: could not hook %s at %08X\n", DEFS[i].name, (unsigned) DEFS[i].addr);
            return -1;
        }
        g_installed[slot].id[i] = id;
        ++count;
    }
    return count;
}

void hle_report(const Emu* emu, FILE* out) {
    for (int s = 0; s < 4; ++s) {
        if (g_installed[s].emu != emu) continue;
        for (int i = 0; i < N_DEFS; ++i)
            if (g_installed[s].id[i] >= 0)
                fprintf(out, "hle %-24s %08X hits=%llu\n", DEFS[i].name,
                        (unsigned) (DEFS[i].addr + (uint32_t) rom_delta(emu, &DEFS[i])),
                        (unsigned long long) emu_hle_hits(emu, g_installed[s].id[i]));
    }
}

const char* hle_list(void) {
    return "SeedRNG,GetRNG,TestEventFlag,SetEventFlag,WorldToScreen_Ortho,CylinderCol_TestOverlap";
}

/* ---- --hle-probe: measure what the asm costs (cycles from entry to its return
 * instruction), with probes that run the original code. ---- */

#define PROBE_BUCKETS 512
typedef struct {
    const Emu* emu;
    int def;
    uint64_t entered;
    bool pending;
    uint64_t n, sum, min, max;
    uint32_t hist[PROBE_BUCKETS];
} Probe;
static Probe g_probes[N_DEFS];

static int probe_entry(Emu* emu, EmuCpu* c, void* user) {
    (void) c;
    Probe* p = user;
    p->entered = emu_cycles(emu);
    p->pending = true;
    return -1;
}

static int probe_exit(Emu* emu, EmuCpu* c, void* user) {
    (void) c;
    Probe* p = user;
    if (!p->pending) return -1;
    p->pending = false;
    uint64_t d = emu_cycles(emu) - p->entered;
    ++p->n;
    p->sum += d;
    if (p->n == 1 || d < p->min) p->min = d;
    if (d > p->max) p->max = d;
    ++p->hist[d < PROBE_BUCKETS ? d : PROBE_BUCKETS - 1];
    return -1;
}

int hle_probe_install(Emu* emu) {
    for (int i = 0; i < N_DEFS; ++i) {
        Probe* p = &g_probes[i];
        memset(p, 0, sizeof *p);
        p->emu = emu;
        p->def = i;
        int64_t delta = def_locate(emu, i);
        if (delta < 0) return -1;
        if (emu_hle_add(emu, DEFS[i].addr + (uint32_t) delta, probe_entry, p) < 0) return -1;
        for (int e = 0; e < 4 && DEFS[i].exits[e]; ++e)
            if (emu_hle_add(emu, DEFS[i].exits[e] + (uint32_t) delta, probe_exit, p) < 0) return -1;
    }
    return N_DEFS;
}

void hle_probe_report(FILE* out) {
    for (int i = 0; i < N_DEFS; ++i) {
        const Probe* p = &g_probes[i];
        if (!p->emu) continue;
        uint64_t half = (p->n + 1) / 2, acc = 0;
        int median = 0;
        for (int b = 0; b < PROBE_BUCKETS; ++b) {
            acc += p->hist[b];
            if (acc >= half) { median = b; break; }
        }
        int mode = 0;
        for (int b = 0; b < PROBE_BUCKETS; ++b)
            if (p->hist[b] > p->hist[mode]) mode = b;
        fprintf(out, "probe %-24s calls=%llu cycles min=%llu median=%d mode=%d mean=%.1f max=%llu\n", DEFS[i].name,
                (unsigned long long) p->n, (unsigned long long) p->min, median, mode,
                p->n ? (double) p->sum / (double) p->n : 0.0, (unsigned long long) p->max);
    }
}

/* ---- --hle check: per-call proof, independent of timing ----
 * At each call: snapshot registers and RAM, run the C wrapper and record its
 * result (registers, NZCV, every RAM byte it wrote), undo its writes, and let
 * the asm run. At the asm's return instruction the actual state is compared
 * with the prediction: r0-r12, sp and pc after the return (registers a pop
 * restores are read from the stack), lr, NZCV, all of EWRAM and IWRAM. */

#define EW_SIZE 0x40000u
#define IW_SIZE 0x8000u
#define CHECK_MAX_WRITES 64

typedef struct {
    int def;
    bool pending, skip;
    EmuCpu pred;
    uint32_t n_writes;
    uint32_t w_addr[CHECK_MAX_WRITES];
    uint8_t w_val[CHECK_MAX_WRITES];
    uint64_t calls, ok, bad, declined, irq;
    char first_bad[256];
    uint16_t exit_op[4];
    uint32_t delta;  /* this ROM's address shift */
    bool mutate;     /* --hle-mutate: the C result is deliberately broken */
} Check;

/* An interrupt between entry and return pushes its frame on the IRQ stack
 * (below 0x03007BA0, crt0), so a change there marks the call as split. For
 * those, registers and NZCV are still compared (the handler restores them)
 * and every byte the C wrote must be present, but RAM the handler itself
 * wrote is not held against the C. */
#define IRQ_STACK_LO 0x7A00u
#define IRQ_STACK_HI 0x7BA0u
static Check g_checks[N_DEFS];
static uint8_t* g_pre_ew;
static uint8_t* g_pre_iw;
static FILE* g_check_log;

static int check_entry(Emu* emu, EmuCpu* c, void* user) {
    Check* k = user;
    size_t ews = 0, iws = 0;
    uint8_t* ew = emu_mem_ptr(emu, EMU_MEM_EWRAM, &ews);
    uint8_t* iw = emu_mem_ptr(emu, EMU_MEM_IWRAM, &iws);
    ++k->calls;
    memcpy(g_pre_ew, ew, EW_SIZE);
    memcpy(g_pre_iw, iw, IW_SIZE);
    k->pred = *c;
    int cyc = DEFS[k->def].fn(emu, &k->pred, k->mutate ? (void*) emu : NULL);
    k->skip = cyc < 0;
    k->n_writes = 0;
    bool overflow = false;
    for (uint32_t i = 0; i < EW_SIZE + IW_SIZE; ++i) {
        uint8_t* cur = i < EW_SIZE ? &ew[i] : &iw[i - EW_SIZE];
        uint8_t pre = i < EW_SIZE ? g_pre_ew[i] : g_pre_iw[i - EW_SIZE];
        if (*cur == pre) continue;
        if (k->n_writes < CHECK_MAX_WRITES) {
            k->w_addr[k->n_writes] = i < EW_SIZE ? 0x02000000u + i : 0x03000000u + (i - EW_SIZE);
            k->w_val[k->n_writes] = *cur;
            ++k->n_writes;
        } else {
            overflow = true;
        }
        *cur = pre;  /* undo: the asm runs from the same state */
    }
    if (overflow) k->skip = true;
    if (k->skip) ++k->declined;
    k->pending = !k->skip;
    return -1;
}

static void check_fail(Check* k, const char* fmt, uint32_t a, uint32_t want, uint32_t got) {
    ++k->bad;
    if (!k->first_bad[0]) {
        char what[96];
        snprintf(what, sizeof what, fmt, (unsigned) a);
        snprintf(k->first_bad, sizeof k->first_bad, "call %llu: %s asm=%08X c=%08X", (unsigned long long) k->calls,
                 what, (unsigned) got, (unsigned) want);
    }
    if (g_check_log) fprintf(g_check_log, "%s call=%llu ", DEFS[k->def].name, (unsigned long long) k->calls),
        fprintf(g_check_log, fmt, (unsigned) a), fprintf(g_check_log, " asm=%08X c=%08X\n", (unsigned) got, (unsigned) want);
}

static int check_exit(Emu* emu, EmuCpu* c, void* user) {
    Check* k = user;
    if (!k->pending) return -1;
    k->pending = false;
    /* state after the return instruction */
    EmuCpu after = *c;
    uint16_t op = 0;
    for (int e = 0; e < 4; ++e)
        if (DEFS[k->def].exits[e] && DEFS[k->def].exits[e] + k->delta == c->r[15]) op = k->exit_op[e];
    if ((op & 0xFE00) == 0xBC00) {  /* pop {rlist[, pc]} */
        uint32_t sp = c->r[13];
        for (int r = 0; r < 8; ++r)
            if (op & (1u << r)) after.r[r] = emu_read32(emu, sp), sp += 4;
        if (op & 0x100) after.r[15] = emu_read32(emu, sp), sp += 4;
        after.r[13] = sp;
    } else if (op == 0x46F7) {  /* mov pc, lr */
        after.r[15] = c->r[14];
    } else {
        return -1;
    }
    size_t ews = 0, iws = 0;
    const uint8_t* ew = emu_mem_ptr(emu, EMU_MEM_EWRAM, &ews);
    const uint8_t* iw = emu_mem_ptr(emu, EMU_MEM_IWRAM, &iws);
    bool split = memcmp(iw + IRQ_STACK_LO, g_pre_iw + IRQ_STACK_LO, IRQ_STACK_HI - IRQ_STACK_LO) != 0;
    if (split) ++k->irq;
    uint64_t bad0 = k->bad;
    for (int r = 0; r < 15; ++r)
        if (after.r[r] != k->pred.r[r]) check_fail(k, "r%u", (uint32_t) r, k->pred.r[r], after.r[r]);
    if ((after.r[15] & ~1u) != (k->pred.r[15] & ~1u)) check_fail(k, "pc%u", 0, k->pred.r[15], after.r[15]);
    if ((after.cpsr ^ k->pred.cpsr) & 0xF0000000u) check_fail(k, "nzcv%u", 0, k->pred.cpsr >> 28, after.cpsr >> 28);
    /* expected RAM = pre-state + predicted writes */
    for (uint32_t w = 0; w < k->n_writes; ++w) {
        uint32_t a = k->w_addr[w];
        if (a < 0x03000000u) g_pre_ew[a - 0x02000000u] = k->w_val[w];
        else g_pre_iw[a - 0x03000000u] = k->w_val[w];
    }
    int ram_bad = 0;
    if (split) {
        for (uint32_t w = 0; w < k->n_writes && ram_bad < 4; ++w) {
            uint32_t a = k->w_addr[w];
            uint8_t got = a < 0x03000000u ? ew[a - 0x02000000u] : iw[a - 0x03000000u];
            if (got != k->w_val[w]) check_fail(k, "ram %08X", a, k->w_val[w], got), ++ram_bad;
        }
        if (k->bad == bad0) ++k->ok;
        return -1;
    }
    for (uint32_t i = 0; i < EW_SIZE && ram_bad < 4; ++i)
        if (ew[i] != g_pre_ew[i]) check_fail(k, "ram %08X", 0x02000000u + i, g_pre_ew[i], ew[i]), ++ram_bad;
    for (uint32_t i = 0; i < IW_SIZE && ram_bad < 4; ++i)
        if (iw[i] != g_pre_iw[i]) check_fail(k, "ram %08X", 0x03000000u + i, g_pre_iw[i], iw[i]), ++ram_bad;
    if (k->bad == bad0) ++k->ok;
    return -1;
}

int hle_check_install(Emu* emu, const char* list, const char* mutate, FILE* log) {
    if (!g_pre_ew) g_pre_ew = malloc(EW_SIZE), g_pre_iw = malloc(IW_SIZE);
    if (!g_pre_ew || !g_pre_iw) return -1;
    g_check_log = log;
    int n = 0;
    for (int i = 0; i < N_DEFS; ++i) {
        Check* k = &g_checks[i];
        memset(k, 0, sizeof *k);
        k->def = i;
        if (!in_list(list, DEFS[i].name)) { k->def = -1; continue; }
        int64_t delta = def_locate(emu, i);
        if (delta < 0) return -1;
        k->delta = (uint32_t) delta;
        k->mutate = mutate && !strcmp(mutate, DEFS[i].name);
        for (int e = 0; e < 4 && DEFS[i].exits[e]; ++e)
            k->exit_op[e] = (uint16_t) emu_read16(emu, DEFS[i].exits[e] + k->delta);
        if (emu_hle_add(emu, DEFS[i].addr + k->delta, check_entry, k) < 0) return -1;
        for (int e = 0; e < 4 && DEFS[i].exits[e]; ++e)
            if (emu_hle_add(emu, DEFS[i].exits[e] + k->delta, check_exit, k) < 0) return -1;
        ++n;
    }
    return n;
}

int hle_check_report(FILE* out) {
    int failed = 0;
    for (int i = 0; i < N_DEFS; ++i) {
        const Check* k = &g_checks[i];
        if (k->def < 0 || !k->calls) {
            if (k->def >= 0) fprintf(out, "check %-24s calls=0 (not reached)\n", DEFS[i].name);
            continue;
        }
        fprintf(out, "check %-24s calls=%llu ok=%llu bad=%llu (irq-split %llu) declined=%llu%s%s\n", DEFS[i].name,
                (unsigned long long) k->calls, (unsigned long long) k->ok, (unsigned long long) k->bad,
                (unsigned long long) k->irq, (unsigned long long) k->declined, k->first_bad[0] ? " first: " : "",
                k->first_bad);
        if (k->bad) ++failed;
    }
    return failed;
}
