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

#include <math.h>
#include <stddef.h>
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
static bool cond_le(uint32_t cpsr) { return (cpsr & EMU_CPSR_Z) || cond_lt(cpsr); }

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
#define HLE_CYCLES_CHECKSUM         425000
#define HLE_CYCLES_LZ77_BASE        100
#define HLE_CYCLES_LZ77_LITERAL     38
#define HLE_CYCLES_LZ77_MATCH       56
#define HLE_CYCLES_LZ77_BYTE_X2     17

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

/* ---- the RNG family, 0x08001B00..0x08001B60 ----
 * push {r7,lr}; r7 = state; v = rotl1(state) + 1 ^ mask; store; [positive:
 * lsls r0,#1; lsrs r0,#1]; pop {r7,pc}. Three states: primary 0x02001790,
 * secondary 0x020015D4, tertiary 0x02001E98. */
#define RNG2_ADDR 0x020015D4u
#define RNG3_ADDR 0x02001E98u

static int rng_step(Emu* emu, EmuCpu* c, void* user, uint32_t addr, bool positive) {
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

static int hle_get_rng(Emu* emu, EmuCpu* c, void* user) { return rng_step(emu, c, user, RNG_ADDR, false); }
static int hle_get_pos_rng(Emu* emu, EmuCpu* c, void* user) { return rng_step(emu, c, user, RNG_ADDR, true); }
static int hle_get_rng2(Emu* emu, EmuCpu* c, void* user) { return rng_step(emu, c, user, RNG2_ADDR, false); }
static int hle_get_pos_rng2(Emu* emu, EmuCpu* c, void* user) { return rng_step(emu, c, user, RNG2_ADDR, true); }
static int hle_get_rng3(Emu* emu, EmuCpu* c, void* user) { return rng_step(emu, c, user, RNG3_ADDR, false); }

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

/* 0x08025068 ClearEventFlag (..; bics r0,r1; strb) and 0x08025084 ToggleEventFlag (..; eors r0,r1; strb) */
static int flag_change(Emu* emu, EmuCpu* c, void* user, bool toggle) {
    uint32_t base, addr, mask, cpsr;
    struct Toolkit tk;
    if (!flag_head(emu, c, &base, &addr, &mask, &cpsr, &tk)) return -1;
    u16 id = (u16) c->r[0];
    if (MUTATE(user)) {  /* always visible: clear sets the bit, toggle does nothing */
        if (!toggle) EventFlagSet(&tk, id);
    } else if (toggle) {
        EventFlagToggle(&tk, id);
    } else {
        EventFlagClear(&tk, id);
    }
    uint32_t byte = emu_read8(emu, addr);
    c->r[0] = byte;
    c->r[1] = mask;
    c->r[3] = addr;
    c->cpsr = nz(cpsr, byte);
    c->r[15] = c->r[14];
    return HLE_CYCLES_SET_EVENT_FLAG;
}
static int hle_clear_event_flag(Emu* emu, EmuCpu* c, void* user) { return flag_change(emu, c, user, false); }
static int hle_toggle_event_flag(Emu* emu, EmuCpu* c, void* user) { return flag_change(emu, c, user, true); }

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

/* ---- 0x080035E0 WorldToScreen_Iso(r0 = object position) ----
 * push {r4-r7,lr}; push {r8}; r0/r1 = screen x/y on both paths, r2 = 1/0,
 * r3 = camera; r4-r8 come back. Ends on adds #0 (C = V = 0), then movs r2. */
static int hle_world_to_screen_iso(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13];
    const uint32_t pushed[6] = { c->r[8], c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, pushed, 6);
    uint32_t pos = c->r[0];
    uint32_t cam = emu_read32(emu, c->r[10] + 0xC);
    s32 wx = (s32) emu_read32(emu, pos), wy = (s32) emu_read32(emu, pos + 4), wz = (s32) emu_read32(emu, pos + 8);
    s32 cx = (s32) emu_read32(emu, cam + 0x38), cy = (s32) emu_read32(emu, cam + 0x3C), cz = (s32) emu_read32(emu, cam + 0x40);
    s32 ox = 0, oy = 0;
    u32 in = RomWorldToScreenIso(wx, wy, wz, cx, cy, cz, &ox, &oy);
    if (MUTATE(user)) ox += 1;
    c->r[0] = (uint32_t) ox;
    c->r[1] = (uint32_t) oy;
    c->r[2] = in;
    c->r[3] = cam;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), in);
    c->r[15] = c->r[14];
    return HLE_CYCLES_ORTHO;
}

/* ---- 0x0800366C CylinderCol_Push(r0 = x, r1 = y, r2 = z (16.16), r3 = radius | height << 8,
 * r4 = self mask, r5 = hit mask, r6 = out-flags pointer) ----
 * push {lr}; r7 is scratch (not saved). Queue: count at 0x0200B130, 32 entries
 * of 0x14 B at 0x02008930: {x | y << 16, z | r3 << 16, r4, r5, r6}. */
#define CYL_COUNT 0x0200B130u
#define CYL_ENTRIES 0x02008930u

static int hle_cylinder_push(Emu* emu, EmuCpu* c, void* user) {
    static struct RomCylinderQueue q;
    uint32_t count = emu_read32(emu, CYL_COUNT);
    if (count >= 32u && (int32_t) count < 0) return -1;  /* "negative": the asm would store, the C would not */
    uint32_t sp = c->r[13];
    const uint32_t pushed[1] = { c->r[14] };
    push_words(emu, sp, pushed, 1);
    uint32_t in0 = c->r[0], in1 = c->r[1], in2 = c->r[2], in3 = c->r[3];
    uint32_t r0 = (in0 + 0x8000u) >> 16;
    c->r[1] = (((in1 + 0x8000u) >> 16) << 16) | r0;
    c->r[2] = ((in2 + 0x8000u) >> 16) | (in3 << 16);
    c->r[3] = in3 << 16;
    c->r[7] = CYL_COUNT;
    c->r[15] = c->r[14];
    q.count = count;
    u32 stored = RomCylinderColPush(&q, (s32) in0, (s32) in1, (s32) in2, (u8) in3, (u8) (in3 >> 8), c->r[4], c->r[5],
                                    (u32*) (uintptr_t) c->r[6]);
    if (!stored) {  /* full: cmp r0, #0x20 not negative */
        c->r[0] = count;
        c->cpsr = flags_cmp(c->cpsr, count, 0x20);
        return 20;
    }
    const struct RomCylinderEntry* en = &q.entries[count];
    uint32_t at = CYL_ENTRIES + 0x14u * count;
    uint16_t x = (uint16_t) en->x;
    if (MUTATE(user)) x ^= 1;
    emu_write32(emu, at, x | (uint32_t) (uint16_t) en->y << 16);
    emu_write32(emu, at + 4, (uint16_t) en->z | ((uint32_t) en->radius | (uint32_t) en->height << 8) << 16);
    emu_write32(emu, at + 8, en->selfMask);
    emu_write32(emu, at + 12, en->hitMask);
    emu_write32(emu, at + 16, (uint32_t) (uintptr_t) en->outFlags);
    emu_write32(emu, CYL_COUNT, q.count);
    c->r[0] = q.count;
    c->cpsr = flags_add(c->cpsr, count, 1);
    return 40;
}

/* ---- 0x08000A94 CountBcdDigits(r0): r0 = r1 = digit count; ends on adds r0, r1, #0 ---- */
static int hle_count_bcd_digits(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    u32 n = RomCountBcdDigits(c->r[0]);
    if (MUTATE(user)) n += 1;
    c->r[0] = n;
    c->r[1] = n;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), n);
    c->r[15] = c->r[14];
    return 4 + 6 * (int) n;
}

/* ---- 0x08000CD6 CompactByteArrayFF(r0 = array, r1 = length) ----
 * push {r5,r6,lr}; r7 is scratch (not saved). Ends: r1 = 0xFF, r2 = the last
 * byte read, r7 = end; cmp r7, r5 equal (Z = C = 1). */
static int hle_compact_bytes(Emu* emu, EmuCpu* c, void* user) {
    uint32_t arr = c->r[0], len = c->r[1];
    uint8_t* host = len ? ram_ptr(emu, arr, len) : NULL;
    if (!host) return -1;  /* len 0 loops over 4 GB in the asm */
    uint32_t sp = c->r[13];
    const uint32_t pushed[3] = { c->r[5], c->r[6], c->r[14] };
    push_words(emu, sp, pushed, 3);
    uint8_t last = host[len - 1];
    RomCompactByteArrayFF(host, len);
    if (MUTATE(user)) host[0] ^= 1;
    c->r[1] = 0xFF;
    c->r[2] = last;
    c->r[7] = arr + len;
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);
    c->r[15] = c->r[14];
    return 8 + 9 * (int) len;
}

/* ---- 0x08000CFC CompactHalfwordArrayFFFF(r0 = array, r1 = count) ----
 * push {r5,r6,r7,lr}; ends: r1 = 0, r2 = the last halfword read, r3 = 0xFFFF;
 * cmp r7, r5 equal. */
static int hle_compact_halfwords(Emu* emu, EmuCpu* c, void* user) {
    uint32_t arr = c->r[0], n = c->r[1];
    uint8_t* host = (n && !(arr & 1)) ? ram_ptr(emu, arr, 2 * n) : NULL;
    if (!host) return -1;
    uint32_t sp = c->r[13];
    const uint32_t pushed[4] = { c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, pushed, 4);
    u16* h = (u16*) (void*) host;
    uint16_t last = h[n - 1];
    RomCompactHalfwordArrayFFFF(h, n);
    if (MUTATE(user)) h[0] ^= 1;
    c->r[1] = 0;
    c->r[2] = last;
    c->r[3] = 0xFFFF;
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);
    c->r[15] = c->r[14];
    return 10 + 10 * (int) n;
}

/* ---- 0x080017DE IsPointInSquareRadius(r0 = x1, r1 = y1, r2 = x2, r3 = y2, r4 = half size) ----
 * r2 = span = r4 << 1; unsigned compares (bhs); r1 = dy if the x test passed. */
static int hle_point_in_square(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    u32 in = RomIsPointInSquareRadius((s32) c->r[0], (s32) c->r[1], (s32) c->r[2], (s32) c->r[3], c->r[4]);
    if (MUTATE(user)) in = !in;
    uint32_t span = c->r[4] << 1;
    uint32_t dx = c->r[0] - c->r[2] + c->r[4];
    uint32_t cpsr = flags_cmp(c->cpsr, dx, span);
    if (cpsr & EMU_CPSR_C) {
        /* x out: r1 unchanged */
    } else {
        uint32_t dy = c->r[1] - c->r[3] + c->r[4];
        c->r[1] = dy;
        cpsr = flags_cmp(cpsr, dy, span);
    }
    c->r[0] = in;
    c->r[2] = span;
    c->cpsr = nz(cpsr, in);
    c->r[15] = c->r[14];
    return 12;
}

/* ---- 0x080017F8 IsPointInCircleRadius(r0 = x1, r1 = y1, r2 = x2, r3 = y2, r4 = radius) ----
 * r1 = dy * dy, r2 = dy, r4 = radius * radius; cmp r4, r0 (bmi = outside). */
static int hle_point_in_circle(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    u32 in = RomIsPointInCircleRadius((s32) c->r[0], (s32) c->r[1], (s32) c->r[2], (s32) c->r[3], (s32) c->r[4]);
    if (MUTATE(user)) in = !in;
    uint32_t dx = c->r[0] - c->r[2], dy = c->r[1] - c->r[3], r = c->r[4];
    uint32_t d2 = dx * dx + dy * dy, r2 = r * r;
    c->cpsr = nz(flags_cmp(c->cpsr, r2, d2), in);
    c->r[0] = in;
    c->r[1] = dy * dy;
    c->r[2] = dy;
    c->r[4] = r2;
    c->r[15] = c->r[14];
    return 30;
}

/* ---- playthrough and game time: r3 = [sl+0x44] (struct ProgressState, GBA layout) ---- */
static struct ProgressState* progress_ptr(Emu* emu, const EmuCpu* c, uint32_t* addr) {
    *addr = emu_read32(emu, c->r[10] + 0x44);
    return (struct ProgressState*) (void*) ram_ptr(emu, *addr, (uint32_t) sizeof(struct ProgressState));
}

/* 0x08000C44 GetPlaythrough: r0 = playthrough; no flags */
static int hle_get_playthrough(Emu* emu, EmuCpu* c, void* user) {
    uint32_t a;
    struct Toolkit tk;
    memset(&tk, 0, sizeof tk);
    if (!(tk.progress = progress_ptr(emu, c, &a))) return -1;
    u8 v = GetPlaythrough(&tk);
    if (MUTATE(user)) v ^= 1;
    c->r[0] = v;
    c->r[3] = a;
    c->r[15] = c->r[14];
    return 8;
}

/* 0x08000C4C GetPlaythroughTier: cmp r0, #2; blt; movs r0, #2 */
static int hle_get_playthrough_tier(Emu* emu, EmuCpu* c, void* user) {
    uint32_t a;
    struct Toolkit tk;
    memset(&tk, 0, sizeof tk);
    if (!(tk.progress = progress_ptr(emu, c, &a))) return -1;
    u8 p = tk.progress->playthrough;
    u8 v = GetPlaythroughTier(&tk);
    if (MUTATE(user)) v ^= 1;
    uint32_t cpsr = flags_cmp(c->cpsr, p, 2);
    if (!cond_lt(cpsr)) cpsr = nz(cpsr, 2);
    c->r[0] = v;
    c->r[3] = a;
    c->cpsr = cpsr;
    c->r[15] = c->r[14];
    return 10;
}

/* 0x08000C5A IncPlaythrough: cmp r0, #0x62; bge; adds r0, #1; strb */
static int hle_inc_playthrough(Emu* emu, EmuCpu* c, void* user) {
    uint32_t a;
    struct Toolkit tk;
    memset(&tk, 0, sizeof tk);
    if (!(tk.progress = progress_ptr(emu, c, &a))) return -1;
    u8 p = tk.progress->playthrough;
    IncPlaythrough(&tk);
    if (MUTATE(user)) tk.progress->playthrough ^= 1;
    uint32_t cpsr = flags_cmp(c->cpsr, p, 0x62);
    if (cond_lt(cpsr)) {
        cpsr = flags_add(cpsr, p, 1);
        c->r[0] = p + 1u;
    } else {
        c->r[0] = p;
    }
    c->r[3] = a;
    c->cpsr = cpsr;
    c->r[15] = c->r[14];
    return 12;
}

/* 0x08000C2C CapIncrementGameTimeFrames: r0 = frames + 1 (signed ble cap) or cap; r1 = cap */
#define GAME_TIME_CAP 0x014988F0u
static int hle_cap_increment_game_time(Emu* emu, EmuCpu* c, void* user) {
    uint32_t a;
    struct Toolkit tk;
    memset(&tk, 0, sizeof tk);
    if (!(tk.progress = progress_ptr(emu, c, &a))) return -1;
    uint32_t f1 = tk.progress->gameTimeFrames + 1u;
    if ((int32_t) f1 < 0) return -1;  /* the asm compares signed, the C unsigned */
    CapIncrementGameTimeFrames(&tk);
    if (MUTATE(user)) tk.progress->gameTimeFrames ^= 1;
    uint32_t cpsr = flags_cmp(flags_add(c->cpsr, f1 - 1u, 1), f1, GAME_TIME_CAP);
    if (!cond_le(cpsr)) cpsr = flags_add(cpsr, GAME_TIME_CAP, 0);
    c->r[0] = tk.progress->gameTimeFrames;
    c->r[1] = GAME_TIME_CAP;
    c->r[3] = a;
    c->cpsr = cpsr;
    c->r[15] = c->r[14];
    return 14;
}

/* ---- BIOS calls, as mGBA's HLE BIOS runs them (the port loads no BIOS file) ----
 * Div (svc 6): r0 = quotient, r1 = remainder, r3 = |quotient|. Sqrt (svc 8):
 * r0 only. ArcTan2 (svc 0xA): r0 = u16 angle, r1 = the polynomial's a (or y
 * on an axis), r3 = 0x170. Flags are untouched. A zero divisor hangs real
 * hardware, so the wrappers decline those calls. */
static int32_t atan_poly(int32_t i, int32_t* a_out) {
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

static uint32_t swi_atan2(int32_t x, int32_t y, uint32_t* r1) {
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

static uint32_t swi_sqrt(uint32_t v) {
    uint32_t s = (uint32_t) sqrt((double) v);
    while ((uint64_t) s * s > v) --s;
    while ((uint64_t) (s + 1) * (s + 1) <= v) ++s;
    return s;
}

/* false on a zero divisor */
static bool swi_div(uint32_t num, uint32_t den, uint32_t* q, uint32_t* rem, uint32_t* absq) {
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

static uint32_t abs32(uint32_t v) { return (int32_t) v < 0 ? 0u - v : v; }

/* ---- the trig and trajectory block, 0x08001760..0x080019A6 (core_physics_rom.c) ----
 * Return addresses of the internal bl's (code_00: the same in both ROMs). */
#define ATAN2_LR_VEC4   0x0800177Bu
#define POLAR_LR_CARD   0x080017D7u
#define DIV_LR_VZ_A     0x0800184Du
#define SQRT_LR_VZ_A    0x08001851u
#define DIV_LR_VZ_B     0x08001887u
#define DIV_LR_VZ_C     0x080018A3u
#define DIV_LR_VEL_3    0x080018E7u
#define ATAN2_LR_APEX   0x08001905u
#define DIV_LR_APEX     0x0800193Bu
#define ATAN2_LR_FRAMES 0x0800196Bu
#define POLAR_LR_FRAMES 0x0800198Du
#define POLAR_LITERALS  0x080017C0u /* .word cos table, -sin table */

/* Atan2_8Bit's registers after its return, from r0 = dy, r1 = dx (16.16):
 * asrs, asrs, adds r1 (C = V = 0), svc ArcTan2, lsrs r0, #8 (C = bit 7). */
static void atan2_regs(EmuCpu* c, uint32_t ang8) {
    int32_t y = (int32_t) c->r[0] >> 16, x = (int32_t) c->r[1] >> 16;
    uint32_t r1;
    uint32_t a16 = swi_atan2(x, y, &r1);
    c->r[0] = ang8;
    c->r[1] = r1;
    c->r[2] = (uint32_t) y;
    c->r[3] = 0x170;
    c->cpsr = set_cv(nz(c->cpsr, ang8), (int) ((a16 >> 7) & 1), 0);
}

/* PolarToCartesian's registers, from r0 = angle, r1 = radius: r2 = radius *
 * sin, r3 = radius * cos (the ROM tables); last asrs r1 gives N, Z and C. */
static void polar_regs(Emu* emu, EmuCpu* c, s32 ox, s32 oy) {
    uint32_t ang = c->r[0], rad = c->r[1];
    uint32_t cs = (uint32_t) (int32_t) (int16_t) emu_read16(emu, emu_read32(emu, POLAR_LITERALS) + 2 * ang);
    uint32_t sn = 0u - (uint32_t) (int32_t) (int16_t) emu_read16(emu, emu_read32(emu, POLAR_LITERALS + 4) + 2 * ang);
    uint32_t p2 = rad * sn;
    c->r[0] = (uint32_t) ox;
    c->r[1] = (uint32_t) oy;
    c->r[2] = p2;
    c->r[3] = rad * cs;
    c->cpsr = set_cv(nz(c->cpsr, (uint32_t) oy), (int) ((p2 >> 7) & 1), 0);
}

/* 0x08001760 Atan2_8Bit(r0 = dy, r1 = dx): push {lr} */
static int hle_atan2_8bit(Emu* emu, EmuCpu* c, void* user) {
    const uint32_t pushed[1] = { c->r[14] };
    push_words(emu, c->r[13], pushed, 1);
    u32 ang = RomAtan2_8Bit((s32) c->r[0], (s32) c->r[1]);
    if (MUTATE(user)) ang ^= 1;
    atan2_regs(c, ang);
    c->r[15] = c->r[14];
    return 40;
}

/* 0x0800176E VecToCardinalDir4(r0 = dy, r1 = dx): 0 for (0,0), else 1..4; push {lr}, bl Atan2_8Bit */
static int hle_vec_to_dir4(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], ret = c->r[14];
    const uint32_t pushed[2] = { ATAN2_LR_VEC4, c->r[14] };
    u32 d = RomVecToCardinalDir4((s32) c->r[0], (s32) c->r[1]);
    if (MUTATE(user)) d ^= 1;
    if ((c->r[0] | c->r[1]) == 0) {
        push_words(emu, sp, pushed + 1, 1);
        c->r[0] = d;
        c->r[2] = 0;
        c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);  /* adds r2, r0, #0; orrs */
    } else {
        push_words(emu, sp, pushed, 2);
        atan2_regs(c, (u32) RomAtan2_8Bit((s32) c->r[0], (s32) c->r[1]));
        c->r[0] = d;
        c->r[14] = ATAN2_LR_VEC4;
        c->cpsr = flags_add(c->cpsr, d - 1u, 1);
    }
    c->r[15] = ret;
    return 50;
}

/* 0x080017A8 PolarToCartesian(r0 = angle 0..255, r1 = radius): mov pc, lr */
static int hle_polar_to_cartesian(Emu* emu, EmuCpu* c, void* user) {
    if (c->r[0] > 0xFF) return -1;  /* the asm indexes past its tables; the C takes a u8 */
    s32 ox = 0, oy = 0;
    RomPolarToCartesian((u8) c->r[0], (s32) c->r[1], &ox, &oy);
    if (MUTATE(user)) ox += 1;
    polar_regs(emu, c, ox, oy);
    c->r[15] = c->r[14];
    return 20;
}

/* 0x080017C8 CardinalDirToVec(r0 = dir 0..4, r1 = speed): push {lr}; bl PolarToCartesian */
static int hle_cardinal_to_vec(Emu* emu, EmuCpu* c, void* user) {
    uint32_t dir = c->r[0], ret = c->r[14];
    if (dir > 4) return -1;  /* (dir - 1) << 6 would leave the u8 angle */
    const uint32_t pushed[1] = { c->r[14] };
    push_words(emu, c->r[13], pushed, 1);
    s32 ox = 0, oy = 0;
    RomCardinalDirToVec(dir, (s32) c->r[1], &ox, &oy);
    if (MUTATE(user)) ox += 1;
    if (dir == 0) {
        c->r[0] = (uint32_t) ox;
        c->r[1] = (uint32_t) oy;
        c->cpsr = nz(c->cpsr, 0);  /* tst; movs r0, #0; movs r1, #0: C and V kept */
    } else {
        c->r[0] = (dir - 1u) << 6;
        polar_regs(emu, c, ox, oy);
        c->r[14] = POLAR_LR_CARD;
    }
    c->r[15] = ret;
    return 30;
}

/* 0x08001834 CalcParabolaVzAndFrames(r0 = start xyz, r1-r3 = target xyz,
 * r4 = horizontal speed, r6 = gravity): r0 = vz, r1 = frames. push {r5, lr}.
 * With a speed whose distance rounds to 0 frames, the asm falls into the
 * speed-0 path with r0 = start + 8 and r4 = speed >> 1. */
static int hle_parabola_vz_frames(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], p = c->r[0], tx = c->r[1], ty = c->r[2], tz = c->r[3], speed = c->r[4], g = c->r[6];
    uint32_t ret = c->r[14];
    s32 start[5];
    for (int k = 0; k < 5; ++k) start[k] = (s32) emu_read32(emu, p + 4u * (uint32_t) k);
    s32 vz = 0, frames = 0;
    RomCalcParabolaVzAndFrames(start, (s32) tx, (s32) ty, (s32) tz, (s32) speed, (s32) g, &vz, &frames);
    if (MUTATE(user)) vz += 1;
    uint32_t q, rem, aq;
    uint32_t base = p, r4 = speed, lr = c->r[14];
    uint32_t r2 = c->r[2], r3 = c->r[3], r7 = c->r[7];
    uint32_t w[5] = { 0, 0, 0, c->r[5], c->r[14] };  /* sp-20 .. sp-4 */
    int nw = 2;
    if (speed) {
        int32_t dx = (int32_t) (tx - (uint32_t) start[0]) >> 8, dy = (int32_t) (ty - (uint32_t) start[1]) >> 8;
        uint32_t sum = (uint32_t) dx * (uint32_t) dx + (uint32_t) dy * (uint32_t) dy;
        uint32_t dist = swi_sqrt(sum) << 8;
        swi_div(dist, speed, &q, &rem, &aq);  /* speed != 0 */
        r4 = speed >> 1;
        if (!((rem - r4) & 0x80000000u)) q += 1;
        w[0] = speed, w[1] = p + 8, w[2] = tz;
        nw = 5;
        r2 = (uint32_t) dy * (uint32_t) dy;
        r3 = tz;
        r7 = (uint32_t) start[1];
        lr = DIV_LR_VZ_B;
        if (q) {  /* the frames path */
            w[2] = q;
            uint32_t q2, rem2, aq2;
            swi_div(tz - (uint32_t) start[2], q, &q2, &rem2, &aq2);
            uint32_t half = ((0u - g) * q) >> 1;
            push_words(emu, sp, w + 2, 3);  /* sp-20/-16 end as BIOS scratch (svc at sp-12) */
            c->r[0] = (uint32_t) vz;
            c->r[1] = (uint32_t) frames;
            c->r[2] = half;
            c->r[3] = aq2;
            c->r[4] = r4;
            c->r[7] = r7;
            c->r[14] = DIV_LR_VZ_C;
            c->cpsr = flags_add(c->cpsr, q2, half);
            c->r[15] = ret;
            return 150;
        }
        base = p + 8;
    }
    /* _0800183A: ldr r0, [base, #8]; subs r0, r3, r0; bmi */
    uint32_t z = emu_read32(emu, base + 8);  /* start[2], or start[4] after the speed path */
    uint32_t d = tz - z;
    if (!(d & 0x80000000u)) {
        push_words(emu, sp, w + 5 - nw, nw);
        c->r[0] = (uint32_t) vz;
        c->r[1] = (uint32_t) frames;
        c->r[2] = r2;
        c->r[3] = r3;
        c->r[4] = r4;
        c->r[7] = r7;
        c->r[14] = lr;
        c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);  /* adds r0, r4, #0; movs r1, #0 */
        c->r[15] = ret;
        return 20;
    }
    if (!swi_div(d, g >> 8, &q, &rem, &aq)) return -1;
    uint32_t sq = swi_sqrt(q);
    uint32_t up = (sq & 0xFF) ? 1u : 0u;
    push_words(emu, sp, w + 3, 2);
    if (nw == 5) push_words(emu, sp - 16, w, 1);  /* sp-16/-12 end as BIOS scratch (svc at sp-8) */
    c->r[0] = (uint32_t) vz;
    c->r[1] = (uint32_t) frames;
    c->r[2] = up;
    c->r[3] = aq;
    c->r[4] = r4;
    c->r[7] = r7;
    c->r[14] = SQRT_LR_VZ_A;
    c->cpsr = nz(flags_add(c->cpsr, sq >> 8, up), 0);  /* adds r1, r0, r2; movs r0, #0 */
    c->r[15] = ret;
    return 120;
}

/* 0x080018AE CalcParabolaVelFromVz(r0 = start xy, r1/r2 = target xy, r3 = vz,
 * r4 = gravity): r0 = frames, r1 = vx, r2 = vy. push {lr}, three Divs. */
static int hle_parabola_vel_from_vz(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], p = c->r[0], ret = c->r[14];
    s32 start[2] = { (s32) emu_read32(emu, p), (s32) emu_read32(emu, p + 4) };
    uint32_t dx = c->r[1] - (uint32_t) start[0], dy = c->r[2] - (uint32_t) start[1];
    uint32_t q, rem, aq, vy, vx, a;
    if (!swi_div(c->r[3] << 1, 0u - c->r[4], &q, &rem, &aq)) return -1;
    if (!((rem - (aq >> 1)) & 0x80000000u)) q += 1;
    if (!q) return -1;  /* the asm divides by 0 frames */
    swi_div(dy, q, &vy, &rem, &a);
    swi_div(dx, q, &vx, &rem, &a);
    s32 frames = 0, cvx = 0, cvy = 0;
    RomCalcParabolaVelFromVz(start, (s32) c->r[1], (s32) c->r[2], (s32) c->r[3], (s32) c->r[4], &frames, &cvx, &cvy);
    if (MUTATE(user)) cvx += 1;
    const uint32_t pushed[3] = { q, (uint32_t) cvy, c->r[14] };  /* sp-12 .. sp-4 after the last push {r0, r2} */
    push_words(emu, sp, pushed, 3);
    c->r[0] = (uint32_t) frames;
    c->r[1] = (uint32_t) cvx;
    c->r[2] = (uint32_t) cvy;
    c->r[3] = abs32((uint32_t) cvx);
    c->r[7] = (uint32_t) start[1];
    c->r[14] = DIV_LR_VEL_3;
    c->cpsr = set_cv(nz(c->cpsr, (uint32_t) cvx), 0, 0);  /* adds r1, r0, #0 */
    c->r[15] = ret;
    return 200;
}

/* 0x080018EC CalcArcVelocityByApex(r0 = start xyz, r1/r2 = target xy, r4 =
 * apex height, r6 = half the frames): r0-r2 = vx, vy, vz, r3 = gravity,
 * r4 = dir 0..7. Saves r5 and r8; leaves r6 = 0xE0, r7 = r8. */
static int hle_arc_by_apex(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], p = c->r[0], h = c->r[6], ret = c->r[14];
    if ((int32_t) h <= 0 || h * h == 0) return -1;  /* the C's domain; the asm divides by 2h and h * h */
    s32 start[3] = { (s32) emu_read32(emu, p), (s32) emu_read32(emu, p + 4), (s32) emu_read32(emu, p + 8) };
    s32 vx = 0, vy = 0, vz = 0, g = 0;
    u32 dir = 0;
    RomCalcArcVelocityByApex(start, (s32) c->r[1], (s32) c->r[2], (s32) c->r[4], (s32) h, &vx, &vy, &vz, &g, &dir);
    if (MUTATE(user)) vz += 1;
    /* sp-36: Atan2's push; sp-32/-28 (dy, dx) end as BIOS scratch (svc at sp-24);
     * sp-24 .. sp-16: vx, vy, r5; sp-12 untouched; sp-8, sp-4: r8, lr */
    const uint32_t at[1] = { ATAN2_LR_APEX };
    const uint32_t mid[3] = { (uint32_t) vx, (uint32_t) vy, c->r[5] };
    const uint32_t hi[2] = { c->r[8], c->r[14] };
    push_words(emu, sp - 32, at, 1);
    push_words(emu, sp - 12, mid, 3);
    push_words(emu, sp, hi, 2);
    c->r[0] = (uint32_t) vx;
    c->r[1] = (uint32_t) vy;
    c->r[2] = (uint32_t) vz;
    c->r[3] = (uint32_t) g;
    c->r[4] = dir;
    c->r[6] = 0xE0;
    c->r[7] = c->r[8];
    c->r[14] = DIV_LR_APEX;
    c->cpsr = set_cv(nz(c->cpsr, dir), 0, 0);  /* lsrs r4, #5: C = bit 4 = 0 */
    c->r[15] = ret;
    return 250;
}

/* 0x08001956 CalcArcVelocityByFrames(r0 = start xyz, r1-r3 = target xyz,
 * r4 = frames, r6 = gravity): r0-r2 = vx, vy, vz, r3 = |vz|. push {r4-r6, lr}. */
static int hle_arc_by_frames(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], p = c->r[0], f = c->r[4], ret = c->r[14];
    if ((int32_t) f <= 0) return -1;
    s32 start[3] = { (s32) emu_read32(emu, p), (s32) emu_read32(emu, p + 4), (s32) emu_read32(emu, p + 8) };
    s32 vx = 0, vy = 0, vz = 0;
    RomCalcArcVelocityByFrames(start, (s32) c->r[1], (s32) c->r[2], (s32) c->r[3], (s32) f, (s32) c->r[6], &vx, &vy, &vz);
    if (MUTATE(user)) vz += 1;
    /* sp-44: Atan2's push; sp-40 .. sp-28 (dy, dx, sz, tz) end as BIOS scratch;
     * sp-24 .. sp-4: vx, vy, r4, r5, r6, lr */
    const uint32_t at[1] = { ATAN2_LR_FRAMES };
    const uint32_t w[6] = { (uint32_t) vx, (uint32_t) vy, c->r[4], c->r[5], c->r[6], c->r[14] };
    push_words(emu, sp - 40, at, 1);
    push_words(emu, sp, w, 6);
    c->r[0] = (uint32_t) vx;
    c->r[1] = (uint32_t) vy;
    c->r[2] = (uint32_t) vz;
    c->r[3] = abs32((uint32_t) vz);
    c->r[14] = POLAR_LR_FRAMES;
    c->cpsr = set_cv(nz(c->cpsr, (uint32_t) vz), 0, 0);  /* adds r2, r0, #0 */
    c->r[15] = ret;
    return 250;
}

/* ---- memory, BCD, lists and time: 0x08000938..0x08000CD4 (core_input.c, core_util_rom.c) ---- */

/* Host pointer for len bytes of EWRAM or IWRAM, or NULL (also for len 0). */
static uint8_t* ram_span(Emu* emu, uint32_t addr, uint32_t len) { return len ? ram_ptr(emu, addr, len) : NULL; }

/* Reads len bytes from RAM or ROM into buf (len <= cap); false if neither. */
static bool read_src(Emu* emu, uint32_t addr, uint32_t len, uint8_t* buf, uint32_t cap) {
    if (len > cap) return false;
    bool rom = addr >= 0x08000000u && addr + len <= 0x0A000000u && addr + len >= addr;
    if (!rom && !ram_span(emu, addr, len)) return false;
    for (uint32_t i = 0; i < len; ++i) buf[i] = (uint8_t) emu_read8(emu, addr + i);
    return true;
}

/* 0x08000938 ZeroFillByWord(r0 = dst, r1 = bytes): BIOS CpuSet (fill, 32-bit) from a
 * zero word at sp-24; push {r0-r3, lr} ... pop {r0-r3, pc}: only lr and NZCV change. */
static int hle_zero_fill_by_word(Emu* emu, EmuCpu* c, void* user) {
    uint32_t dst = c->r[0], len = c->r[1], sp = c->r[13];
    if ((dst & 3) || len >= 0x400000u) return -1;  /* the BIOS aligns dst; the count field is 20 bits */
    uint8_t* host = (len >> 2) ? ram_span(emu, dst, len & ~3u) : NULL;
    if ((len >> 2) && !host) return -1;  /* VRAM, OAM, PRAM: not modelled */
    if (host) ZeroFillByWord(host, len);
    if (MUTATE(user) && host) host[0] ^= 1;
    const uint32_t w[6] = { 0, c->r[0], c->r[1], c->r[2], c->r[3], c->r[14] };
    push_words(emu, sp, w, 6);
    c->r[14] = 0x0800094Fu;
    c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);  /* adds r1, r0, #0; movs r0, #0 */
    c->r[15] = w[5];
    return 110 + 10 * (int) (len >> 2);  /* the wrapper and SWI path, then cmp/stm/blt per word (hle-bios.s CpuSet) */
}

/* 0x08000978 CopyBytes(r0 = src, r1 = dst, r2 = bytes): copies from the end down.
 * Ends with r2 = 0, r3 = src[0], subs r2, #1 = 0 (Z = C = 1). */
static int hle_copy_bytes(Emu* emu, EmuCpu* c, void* user) {
    uint32_t src = c->r[0], dst = c->r[1], len = c->r[2];
    static uint8_t buf[0x40000];
    uint8_t* d = ram_span(emu, dst, len);
    if (!d || len > sizeof buf) return -1;  /* len 0 loops over 4 GB */
    uint8_t* s = ram_span(emu, src, len);
    if (!s) {  /* ROM source */
        if (!read_src(emu, src, len, buf, sizeof buf)) return -1;
        s = buf;
    }
    CopyBytes(s, d, len);  /* in place: overlapping ranges behave as in the asm */
    if (MUTATE(user)) d[0] ^= 1;
    c->r[2] = 0;
    c->r[3] = (uint32_t) (s == buf ? buf[0] : (uint8_t) emu_read8(emu, src));
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);
    c->r[15] = c->r[14];
    return 15 * (int) len;  /* --hle probe: 15 cycles per byte (ROM source) */
}

/* 0x08000994 CopyWords(r0 = src, r1 = dst, r2 = bytes): BIOS CpuSet (copy, 32-bit);
 * push {r0-r3, lr} ... pop: lr, and NZC from lsrs/orrs (V kept). */
static int hle_copy_words(Emu* emu, EmuCpu* c, void* user) {
    uint32_t src = c->r[0], dst = c->r[1], len = c->r[2], sp = c->r[13];
    static uint8_t buf[0x40000];
    if (((src | dst) & 3) || len >= 0x400000u) return -1;
    uint32_t n = len & ~3u;
    if (n) {
        uint8_t* d = ram_span(emu, dst, n);
        if (!d || n > sizeof buf) return -1;
        uint8_t* s = ram_span(emu, src, n);
        if (!s) {
            if (!read_src(emu, src, n, buf, sizeof buf)) return -1;
            s = buf;
        }
        CopyWords(s, d, len);  /* forward, in place: overlap as in the BIOS */
        if (MUTATE(user)) d[0] ^= 1;
    }
    const uint32_t w[5] = { c->r[0], c->r[1], c->r[2], c->r[3], c->r[14] };
    push_words(emu, sp, w, 5);
    c->r[14] = 0x080009A1u;
    c->cpsr = set_cv(c->cpsr & ~(EMU_CPSR_N | EMU_CPSR_Z), (int) ((len >> 1) & 1), !!(c->cpsr & EMU_CPSR_V));
    c->r[15] = w[4];
    return 110 + 16 * (int) (len >> 2);  /* as ZeroFillByWord, plus the ldm per word */
}

/* The asm's digit loops (cmp r0, r1; bmi): subtract while v - d is not negative. */
static uint32_t digit_loop(uint32_t* v, uint32_t d) {
    uint32_t n = 0;
    while (!((*v - d) & 0x80000000u)) *v -= d, ++n;
    return n;
}

/* BcdConvert's registers after its return (r4, r7 are restored by its pop). */
static void bcd_regs(EmuCpu* c, uint32_t v, uint32_t result) {
    if (!((v - 0x05F5E0FFu) & 0x80000000u)) {  /* cmp r0, #99999999; bmi not taken */
        c->r[1] = 0x05F5E0FFu;
        c->cpsr = flags_cmp(c->cpsr, v, 0x05F5E0FFu);
    } else {
        c->r[1] = 1;  /* the last divisor */
        c->r[2] = result;
        c->r[3] = 0;
        c->cpsr = set_cv(nz(c->cpsr, result), 0, 0);  /* adds r0, r2, #0 */
    }
    c->r[0] = result;
}

/* 0x08000A38 BcdConvert(r0 = value): 8 BCD digits, or 0x99999999 */
static int hle_bcd_convert(Emu* emu, EmuCpu* c, void* user) {
    const uint32_t w[3] = { c->r[4], c->r[7], c->r[14] };
    push_words(emu, c->r[13], w, 3);
    u32 r = RomBcdConvert((s32) c->r[0]);
    if (MUTATE(user)) r ^= 1;
    bcd_regs(c, c->r[0], r);
    c->r[15] = w[2];
    return 200;
}

/* 0x08000BBC BcdTime(r0 = frames): hh mm ss in BCD << 8 | centiseconds (BcdConvert).
 * Its overflow path pops pc from the r4 slot (pop {pc} after push {r4, r7, lr}): declined. */
static int hle_bcd_time(Emu* emu, EmuCpu* c, void* user) {
    uint32_t v = c->r[0], sp = c->r[13], ret = c->r[14];
    if (!((v - 0x01499700u) & 0x80000000u)) return -1;
    uint32_t table = emu_read32(emu, 0x08000BFCu);
    uint32_t hms = 0, digit = 0;
    for (uint32_t i = 0; i < 6; ++i) digit = digit_loop(&v, emu_read32(emu, table + 4 * i)), hms = hms << 4 | digit;
    uint32_t centis = (v * 0x1AAAAu) >> 16;
    u32 r = RomBcdTime((s32) c->r[0]);
    if (MUTATE(user)) r ^= 1;
    /* sp-28 .. sp-4: BcdConvert's push {r4, r7, lr}, hms << 8, then r4, r7, lr */
    const uint32_t w[7] = { digit, table + 24, 0x08000BF5u, hms << 8, c->r[4], c->r[7], c->r[14] };
    push_words(emu, sp, w, 7);
    EmuCpu in = *c;
    bcd_regs(&in, centis, RomBcdConvert((s32) centis));
    c->r[0] = r;
    c->r[1] = in.r[1];
    c->r[2] = hms << 8;
    c->r[3] = in.r[3];
    c->r[14] = 0x08000BF5u;
    c->cpsr = nz(in.cpsr, r);  /* orrs r0, r2 */
    c->r[15] = ret;
    return 300;
}

/* 0x08000AAA.. Shuffle{Byte,Halfword}List_{Primary,Secondary}RNG(r0 = list, r1 = length,
 * r2 = swaps): per swap two GetPositiveSigned*RNG % length (BIOS Div). Ends with r2 = 0,
 * r3 = the last first index (x 2 for halfwords), subs r2 = 0 (Z = C = 1); r4-r7 kept. */
static int shuffle(Emu* emu, EmuCpu* c, void* user, uint32_t rng_addr, bool half, uint32_t lr) {
    uint32_t arr = c->r[0], len = c->r[1], swaps = c->r[2], sp = c->r[13], ret = c->r[14];
    if ((int32_t) len <= 0 || !swaps || swaps > 0x10000u) return -1;  /* Div by 0; negative indexes */
    uint8_t* host = (half && (arr & 1)) ? NULL : ram_span(emu, arr, len << (half ? 1 : 0));
    if (!host) return -1;
    u32 state = emu_read32(emu, rng_addr), replay = state;
    s32 a = 0;
    for (uint32_t n = 0; n < swaps; ++n) {
        a = StepPositiveSignedRNG(&replay) % (s32) len;
        (void) StepPositiveSignedRNG(&replay);
    }
    if (half) RomShuffleHalfwordList((u16*) (void*) host, (s32) len, swaps, &state);
    else RomShuffleByteList(host, (s32) len, swaps, &state);
    if (MUTATE(user)) host[0] ^= 1;
    emu_write32(emu, rng_addr, state);
    /* sp-32 .. sp-4: length, the last first index, list, 1 (the last r2), r4, r5, r6, lr;
     * below: the RNG's and the BIOS's scratch */
    const uint32_t w[8] = { len, (uint32_t) a, arr, 1, c->r[4], c->r[5], c->r[6], c->r[14] };
    push_words(emu, sp, w, 8);
    c->r[2] = 0;
    c->r[3] = (uint32_t) a << (half ? 1 : 0);
    c->r[14] = lr;
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);
    c->r[15] = ret;
    return 120 * (int) swaps;
}
static int hle_shuffle_bytes_1(Emu* e, EmuCpu* c, void* u) { return shuffle(e, c, u, RNG_ADDR, false, 0x08000AC5u); }
static int hle_shuffle_bytes_2(Emu* e, EmuCpu* c, void* u) { return shuffle(e, c, u, RNG2_ADDR, false, 0x08000AF9u); }
static int hle_shuffle_halves_1(Emu* e, EmuCpu* c, void* u) { return shuffle(e, c, u, RNG_ADDR, true, 0x08000B2Du); }
static int hle_shuffle_halves_2(Emu* e, EmuCpu* c, void* u) { return shuffle(e, c, u, RNG2_ADDR, true, 0x08000B65u); }

/* 0x08000B82 PickRandomByte_PrimaryRNG(r0 = list, r1 = length): list[rng % length].
 * push {r7, lr}; push {r1, r7}; bl GetPositiveSignedRNG; bl SWI_Div. NZCV are the RNG's. */
static int hle_pick_random_byte(Emu* emu, EmuCpu* c, void* user) {
    uint32_t arr = c->r[0], len = c->r[1], sp = c->r[13], ret = c->r[14];
    if ((int32_t) len <= 0) return -1;
    uint8_t buf[0x1000];
    if (!read_src(emu, arr, len, buf, sizeof buf)) return -1;
    u32 state = emu_read32(emu, RNG_ADDR);
    u8 v = RomPickRandomByte(buf, (s32) len, &state);
    if (MUTATE(user)) v ^= 1;
    EmuCpu t = *c;  /* the RNG call, as rng_step models it */
    t.r[7] = arr, t.r[13] = sp - 16, t.r[14] = 0x08000B8Du;
    rng_step(emu, &t, NULL, RNG_ADDR, true);
    emu_write32(emu, RNG_ADDR, state);
    uint32_t q, rem, aq;
    swi_div(t.r[0], len, &q, &rem, &aq);
    const uint32_t w[2] = { c->r[7], c->r[14] };
    push_words(emu, sp, w, 2);
    c->r[0] = v;
    c->r[1] = rem;
    c->r[2] = t.r[2];
    c->r[3] = aq;
    c->r[14] = 0x08000B93u;
    c->cpsr = t.cpsr;
    c->r[15] = ret;
    return 120;
}

/* 0x08000B96 SortByteArrayAscending(r0 = list, r1 = length): insertion through the
 * front. Ends with r2 = list[length - 1], r3 = length, cmp r3, r1 equal. */
static int hle_sort_bytes(Emu* emu, EmuCpu* c, void* user) {
    uint32_t arr = c->r[0], len = c->r[1], sp = c->r[13];
    const uint32_t w[3] = { c->r[4], c->r[6], c->r[14] };
    if ((len - 2u) & 0x80000000u) {  /* cmp r1, #2; bmi: nothing to sort */
        push_words(emu, sp, w, 3);
        c->cpsr = flags_cmp(c->cpsr, len, 2);
        c->r[15] = w[2];
        return 8;
    }
    uint8_t* host = len <= 0x1000u ? ram_span(emu, arr, len) : NULL;
    if (!host) return -1;
    RomSortByteArrayAscending(host, (s32) len);
    if (MUTATE(user)) host[0] ^= 1;
    push_words(emu, sp, w, 3);
    c->r[2] = host[len - 1];
    c->r[3] = len;
    c->cpsr = flags_cmp(c->cpsr, len, len);
    c->r[15] = w[2];
    return 10 * (int) (len * len / 2 + 1);
}

/* 0x08000C6A FramesToHoursMinutesSeconds(r0 = frames): r1 = hours, r2 = minutes,
 * r0 = r3 = seconds; the leftover frames go to r4, which the pop then restores. */
static int hle_frames_to_hms(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], ret = c->r[14];
    s32 h = 0, m = 0, s = 0, f = 0;
    RomFramesToHms((s32) c->r[0], &h, &m, &s, &f);
    if (MUTATE(user)) s += 1;
    /* sp-16 .. sp-4: hours, minutes, r4, lr (BIOS scratch below) */
    const uint32_t w[4] = { (uint32_t) h, (uint32_t) m, c->r[4], c->r[14] };
    push_words(emu, sp, w, 4);
    c->r[0] = (uint32_t) s;
    c->r[1] = (uint32_t) h;
    c->r[2] = (uint32_t) m;
    c->r[3] = (uint32_t) s;
    c->r[14] = 0x08000C89u;
    c->cpsr = set_cv(nz(c->cpsr, (uint32_t) f), 0, 0);  /* adds r4, r1, #0 */
    c->r[15] = ret;
    return 150;
}

/* 0x08000CA0 WeightedRandomIndex(r0 = weights, r1 = count): (GetRNG & 0x3FF) % sum + 1,
 * then the first index whose running sum reaches it. r0 = r2 = index, r1 = target,
 * r3 = weights[index]; r4-r7 kept. */
static int hle_weighted_random_index(Emu* emu, EmuCpu* c, void* user) {
    uint32_t arr = c->r[0], n = c->r[1], sp = c->r[13], ret = c->r[14];
    uint8_t buf[0x1000];
    if ((int32_t) n <= 0 || !read_src(emu, arr, n, buf, sizeof buf)) return -1;
    uint32_t sum = 0;
    for (uint32_t i = 0; i < n; ++i) sum += buf[i];
    if (!sum) return -1;  /* Div by 0 */
    u32 state = emu_read32(emu, RNG_ADDR), model = state;
    u32 roll = StepRNG(&model) & 0x3FFu;
    u32 idx = RomWeightedRandomIndex(buf, (s32) n, &state);
    if (MUTATE(user)) idx ^= 1;
    emu_write32(emu, RNG_ADDR, state);
    uint32_t q, rem, aq;
    swi_div(roll, sum, &q, &rem, &aq);
    uint32_t i = 0, acc = 0;
    for (;; ++i) {
        acc += buf[i];
        if (!cond_lt(flags_cmp(0, acc, rem + 1))) break;
    }
    /* sp-28 .. sp-4: weights, count - 1, r4-r7, lr (the RNG's push and BIOS scratch below) */
    const uint32_t w[7] = { arr, n - 1, c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, w, 7);
    c->r[0] = idx;
    c->r[1] = rem + 1;
    c->r[2] = i;
    c->r[3] = buf[i];
    c->r[14] = 0x08000CA9u;
    c->cpsr = set_cv(nz(c->cpsr, idx), 0, 0);  /* adds r0, r2, #0 */
    c->r[15] = ret;
    return 200;
}

/* ---- sprite setters: 0x080028C4, 0x08002DEC..0x0800309C (core_oam_rom.c) ---- */

/* A SpriteObj is 0x38 bytes at obj + ((obj[2] >> 4) << 4). struct RomSpriteObj
 * matches it to +0x17; from +0x18 it holds host pointers, so the wrappers copy
 * the fields between GBA RAM and a host struct. */
#define SPRITE_SIZE 0x38u
_Static_assert(offsetof(struct RomSpriteObj, flags16) == 0x16, "RomSpriteObj layout");

static uint32_t rd32h(const uint8_t* h) { uint32_t v; memcpy(&v, h, 4); return v; }
static void wr32h(uint8_t* h, uint32_t v) { memcpy(h, &v, 4); }

static void sprite_load(const uint8_t* h, struct RomSpriteObj* s) {
    memcpy(s, h, 0x18);
    s->spriteData = (const u8*) (uintptr_t) rd32h(h + 0x18);
    s->curFrameTiles = (const u8*) (uintptr_t) rd32h(h + 0x1C);
    s->frameMeta[0] = rd32h(h + 0x20);
    s->frameMeta[1] = rd32h(h + 0x24);
    s->lastTileOffset = (s32) rd32h(h + 0x28);
    s->subOamMask = rd32h(h + 0x2C);
    s->field30 = rd32h(h + 0x30);
    s->customPalettePtr = (const u16*) (uintptr_t) rd32h(h + 0x34);
}

static void sprite_store(uint8_t* h, const struct RomSpriteObj* s) {
    memcpy(h, s, 0x18);
    wr32h(h + 0x18, (uint32_t) (uintptr_t) s->spriteData);
    wr32h(h + 0x1C, (uint32_t) (uintptr_t) s->curFrameTiles);
    wr32h(h + 0x20, s->frameMeta[0]);
    wr32h(h + 0x24, s->frameMeta[1]);
    wr32h(h + 0x28, (uint32_t) s->lastTileOffset);
    wr32h(h + 0x2C, s->subOamMask);
    wr32h(h + 0x30, s->field30);
    wr32h(h + 0x34, (uint32_t) (uintptr_t) s->customPalettePtr);
}

/* ldrb r3, [obj, #2]; lsrs/lsls #4; adds r3, r3, obj: r3 = the SpriteObj, NZCV of the add */
static uint8_t* sprite_begin(Emu* emu, EmuCpu* c, uint32_t obj, struct RomSpriteObj* s) {
    uint8_t* o = ram_ptr(emu, obj, 3);
    if (!o) return NULL;
    uint32_t off = o[2] & 0xF0u;
    uint8_t* h = ram_ptr(emu, obj + off, SPRITE_SIZE);
    if (!h) return NULL;
    sprite_load(h, s);
    c->r[3] = obj + off;
    c->cpsr = flags_add(c->cpsr, off, obj);
    return h;
}

static int sprite_end(EmuCpu* c, uint8_t* h, const struct RomSpriteObj* s, void* user) {
    sprite_store(h, s);
    if (MUTATE(user)) h[0x15] ^= 0x40u;
    c->r[15] = c->r[14];
    return 12;
}

/* the mosaic register shadow: halfword +2 of [sl+8] */
static uint16_t* mosaic_reg(Emu* emu, EmuCpu* c) {
    uint8_t* sl = ram_ptr(emu, c->r[10] + 8, 4);
    if (!sl) return NULL;
    uint32_t a = rd32h(sl) + 2;
    return (a & 1) ? NULL : (uint16_t*) (void*) ram_ptr(emu, a, 2);
}

/* 0x080028C4 SpriteObj_InitFromData(r5 = the SpriteObj itself, r0 = archive) */
static int hle_sprite_init(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* h = c->r[0] ? ram_ptr(emu, c->r[5], SPRITE_SIZE) : NULL;
    if (!h) return -1;
    struct RomSpriteObj s;
    sprite_load(h, &s);
    RomSpriteObjInit(&s, (const u8*) (uintptr_t) c->r[0]);
    c->cpsr = nz(flags_add(c->cpsr, c->r[0], 4), 8);  /* adds r0, #4 ... movs r0, #8 */
    c->r[0] = 8;
    return sprite_end(c, h, &s, user) + 10;
}

static int hle_sprite_set_palette(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetPaletteIndex(&s, (u8) c->r[0]);
    return sprite_end(c, h, &s, user);
}

static int hle_sprite_get_palette(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[0], &s);
    if (!h) return -1;
    c->r[0] = RomSpriteObjGetPaletteIndex(&s) ^ (MUTATE(user) ? 1u : 0u);
    return sprite_end(c, h, &s, NULL);
}

static int hle_sprite_set_anim(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetAnimIndex(&s, (u8) c->r[0]);
    return sprite_end(c, h, &s, user);
}

/* 0x08002E20 SetPaletteBank(r1 = bank << 4; 0x08002E1C passes 0xF0) */
static int sprite_bank(Emu* emu, EmuCpu* c, void* user, uint32_t bits) {
    if (bits & ~0xF0u) return -1;  /* the asm ORs r1 in unmasked */
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetPaletteBank(&s, (u8) (bits >> 4));
    c->r[0] = s.attr2Hi, c->r[1] = bits, c->r[2] = 0xF0;
    c->cpsr = nz(c->cpsr, c->r[0]);
    return sprite_end(c, h, &s, user);
}
static int hle_sprite_bank_max(Emu* e, EmuCpu* c, void* u) { return sprite_bank(e, c, u, 0xF0u); }
static int hle_sprite_bank(Emu* e, EmuCpu* c, void* u) { return sprite_bank(e, c, u, c->r[1]); }

static int hle_sprite_get_bank(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[0], &s);
    if (!h) return -1;
    c->r[0] = s.attr2Hi;
    c->r[1] = RomSpriteObjGetPaletteBank(&s) ^ (MUTATE(user) ? 0x10u : 0u);
    c->cpsr = nz(c->cpsr, c->r[1]);
    return sprite_end(c, h, &s, NULL);
}

static int hle_sprite_clear_bank(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjClearPaletteBank(&s);
    c->r[0] = s.attr2Hi, c->r[1] = 0xF0;
    c->cpsr = nz(c->cpsr, c->r[0]);
    return sprite_end(c, h, &s, user);
}

/* r0 = status (bits 6-7 cleared while a delay runs), r1 = r2 = anim index; flags of cmp delay, #0 */
static int hle_sprite_frame_status(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    uint32_t v = RomSpriteObjGetAnimFrameStatus(&s) ^ (MUTATE(user) ? 1u : 0u);
    c->cpsr = flags_cmp(c->cpsr, s.animDelay, 0);
    if (s.animDelay) c->cpsr = nz(c->cpsr, v);
    c->r[0] = v, c->r[1] = c->r[2] = s.animIndex;
    return sprite_end(c, h, &s, NULL);
}

static int hle_sprite_priority(Emu* emu, EmuCpu* c, void* user) {
    if (c->r[0] > 3) return -1;  /* unmasked in the asm */
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetPriority(&s, (u8) c->r[0]);
    c->r[0] <<= 2, c->r[1] = s.attr2Hi, c->r[2] = 0xC;
    c->cpsr = set_cv(nz(c->cpsr, c->r[1]), 0, !!(c->cpsr & EMU_CPSR_V));  /* lsls r0, #2: C = 0 */
    return sprite_end(c, h, &s, user);
}

static int sprite_anim_flags(Emu* emu, EmuCpu* c, void* user, bool pause) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    if (pause) RomSpriteObjPauseAnim(&s);
    else RomSpriteObjResumeAnim(&s);
    c->r[0] = s.flags, c->r[1] = 4;
    c->cpsr = nz(c->cpsr, c->r[0]);
    return sprite_end(c, h, &s, user);
}
static int hle_sprite_pause(Emu* e, EmuCpu* c, void* u) { return sprite_anim_flags(e, c, u, true); }
static int hle_sprite_resume(Emu* e, EmuCpu* c, void* u) { return sprite_anim_flags(e, c, u, false); }

static int hle_sprite_set_flash(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetFlashColor(&s, (u16) c->r[0]);
    return sprite_end(c, h, &s, user);
}

static int hle_sprite_get_flash(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[0], &s);
    if (!h) return -1;
    c->r[0] = RomSpriteObjGetFlashColor(&s) ^ (MUTATE(user) ? 1u : 0u);
    return sprite_end(c, h, &s, NULL);
}

static int hle_sprite_clear_flash(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetFlashColor(&s, 0);
    c->r[0] = 0;
    c->cpsr = nz(c->cpsr, 0);
    return sprite_end(c, h, &s, user);
}

/* DisableMosaic's registers: r1 = attr0Hi, r0 = 0x10 */
static int sprite_mosaic_off(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetMosaic(&s, 0);
    c->r[0] = 0x10, c->r[1] = s.attr0Hi;
    c->cpsr = nz(c->cpsr, c->r[1]);
    return sprite_end(c, h, &s, user);
}

/* EnableMosaic(r0 = size, r2 = attr bits); 0 in either is DisableMosaic */
static int sprite_mosaic_on(Emu* emu, EmuCpu* c, void* user, uint32_t size, uint32_t bits) {
    if (!size || !bits) {
        c->r[0] = size;
        return sprite_mosaic_off(emu, c, user);
    }
    uint16_t* reg = mosaic_reg(emu, c);
    struct RomSpriteObj s;
    uint8_t* h = reg ? sprite_begin(emu, c, c->r[5], &s) : NULL;
    if (!h) return -1;
    uint16_t old = *reg;
    RomSpriteObjEnableMosaic(&s, reg, size, bits);
    if (MUTATE(user)) *reg ^= 0x100u;
    c->r[0] = size << 8;
    c->r[1] = (old & 0xFFu) | (size << 8);
    c->r[2] = 0xFF00;
    c->r[3] = rd32h(ram_ptr(emu, c->r[10] + 8, 4));
    c->cpsr = set_cv(nz(c->cpsr, c->r[1]), 0, !!(c->cpsr & EMU_CPSR_V));  /* lsls r2, #8: C = 0 */
    return sprite_end(c, h, &s, NULL) + 10;
}
static int hle_sprite_mosaic_on(Emu* e, EmuCpu* c, void* u) { return sprite_mosaic_on(e, c, u, c->r[0], c->r[2]); }
static int hle_sprite_mosaic_hv(Emu* e, EmuCpu* c, void* u) {
    c->r[1] <<= 4;  /* lsls r1, #4; orrs r0, r1; movs r2, #0x10 */
    c->r[2] = 0x10;
    return sprite_mosaic_on(e, c, u, c->r[0] | c->r[1], 0x10);
}
static int hle_sprite_mosaic_off(Emu* e, EmuCpu* c, void* u) { return sprite_mosaic_off(e, c, u); }

/* r0 = mosaic size (shadow >> 8), r2 = attr0Hi & 0x10, r1 = 0xFF, r3 = [sl+8] */
static int hle_sprite_get_mosaic(Emu* emu, EmuCpu* c, void* user) {
    uint16_t* reg = mosaic_reg(emu, c);
    struct RomSpriteObj s;
    uint8_t* h = reg ? sprite_begin(emu, c, c->r[0], &s) : NULL;
    if (!h) return -1;
    u8 en = 0;
    c->r[0] = RomSpriteObjGetMosaic(&s, reg, &en) ^ (MUTATE(user) ? 1u : 0u);
    c->r[1] = 0xFF, c->r[2] = en;
    c->r[3] = rd32h(ram_ptr(emu, c->r[10] + 8, 4));
    c->cpsr = set_cv(nz(c->cpsr, c->r[0]), 0, !!(c->cpsr & EMU_CPSR_V));
    return sprite_end(c, h, &s, NULL);
}

static int hle_sprite_set_flip(Emu* emu, EmuCpu* c, void* user) {
    if (c->r[0] > 3) return -1;
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetFlip(&s, (u8) c->r[0]);
    c->r[2] = c->r[0] << 4, c->r[0] = 0x30, c->r[1] = s.flags16 & 0xFFu;
    c->cpsr = set_cv(nz(c->cpsr, c->r[1]), 0, !!(c->cpsr & EMU_CPSR_V));
    return sprite_end(c, h, &s, user);
}

static int hle_sprite_get_flip(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[0], &s);
    if (!h) return -1;
    c->r[0] = RomSpriteObjGetFlip(&s) ^ (MUTATE(user) ? 1u : 0u), c->r[1] = 0x30;
    c->cpsr = set_cv(nz(c->cpsr, c->r[0]), 0, !!(c->cpsr & EMU_CPSR_V));
    return sprite_end(c, h, &s, NULL);
}

static int sprite_suboam(Emu* emu, EmuCpu* c, void* user, bool set) {
    if (c->r[0] >= 32) return -1;
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    if (set) RomSpriteObjSetSubOamBit(&s, c->r[0]);
    else RomSpriteObjClearSubOamBit(&s, c->r[0]);
    c->r[1] = 0x80000000u >> c->r[0], c->r[0] = s.subOamMask;
    c->cpsr = set_cv(nz(c->cpsr, c->r[0]), 0, !!(c->cpsr & EMU_CPSR_V));
    return sprite_end(c, h, &s, user);
}
static int hle_sprite_suboam_set(Emu* e, EmuCpu* c, void* u) { return sprite_suboam(e, c, u, true); }
static int hle_sprite_suboam_clear(Emu* e, EmuCpu* c, void* u) { return sprite_suboam(e, c, u, false); }

/* 0x0800309C SetPaletteBankIdx(r0 = bank 0-15) */
static int hle_sprite_bank_idx(Emu* emu, EmuCpu* c, void* user) {
    if (c->r[0] > 15) return -1;
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetPaletteBank(&s, (u8) c->r[0]);
    c->r[0] <<= 4, c->r[1] = s.attr2Hi, c->r[2] = 0xF0;
    c->cpsr = set_cv(nz(c->cpsr, c->r[1]), 0, !!(c->cpsr & EMU_CPSR_V));
    return sprite_end(c, h, &s, user);
}

/* ---- C-2 batch 6: object list and sprite cache ---- */
/* core_object_list_rom.c and core_sprite_cache_rom.c work on GBA addresses in
 * an EWRAM image. Each helper below declines (false) before it writes anything.
 * The cycle charges are --hle probe times or instruction-count estimates. */

static uint8_t* ewram_base(Emu* emu) {
    size_t size = 0;
    uint8_t* p = emu_mem_ptr(emu, EMU_MEM_EWRAM, &size);
    return size >= 0x40000u ? p : NULL;
}

/* 0x0800312C ObjectList_Init: r0 = head, r1 = tail, r2 = &current, r3 = 0 */
static int hle_objlist_init(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    if (!ew) return -1;
    RomGbaObjListInit(ew);
    c->r[0] = ROM_OBJLIST_HEAD_ADDR, c->r[1] = ROM_OBJLIST_TAIL_ADDR, c->r[2] = ROM_OBJLIST_CURRENT_ADDR, c->r[3] = 0;
    if (MUTATE(user)) c->r[3] ^= 1;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 40;
}

/* InsertTail / InsertHead: r0 = node = r5 - 0x10 (flags of the subs), r1 = the sentinel, r2 = the neighbour */
static bool insert_end(Emu* emu, EmuCpu* c, void* user, bool head) {
    uint8_t* ew = ewram_base(emu);
    u32 node = c->r[5] - 0x10u, other = 0;
    if (!ew || !(head ? RomGbaObjListInsertHead(ew, node, &other) : RomGbaObjListInsertTail(ew, node, &other))) return false;
    c->cpsr = flags_cmp(c->cpsr, c->r[5], 0x10);
    c->r[0] = node;
    c->r[1] = head ? ROM_OBJLIST_HEAD_ADDR : ROM_OBJLIST_TAIL_ADDR;
    c->r[2] = MUTATE(user) ? other ^ 4u : other;
    return true;
}

static int hle_objlist_tail(Emu* emu, EmuCpu* c, void* user) {
    if (!insert_end(emu, c, user, false)) return -1;
    c->r[15] = c->r[14];
    return 35;
}

static int hle_objlist_head(Emu* emu, EmuCpu* c, void* user) {
    if (!insert_end(emu, c, user, true)) return -1;
    c->r[15] = c->r[14];
    return 35;
}

/* 0x0800337C: push {lr}; after the current object, else bl InsertTail (lr = 0x0800339F) */
static bool insert_after(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    u32 node = c->r[5] - 0x10u, cur = 0, other = 0, sp = c->r[13], lr = c->r[14];
    if (!ew) return false;
    int path = RomGbaObjListInsertAfterCurrent(ew, node, &cur, &other);
    if (!path) return false;
    push_words(emu, sp, &lr, 1);
    if (path == ROM_OBJLIST_AFTER) {
        c->cpsr = nz(flags_cmp(c->cpsr, node, cur), cur);
        c->r[1] = cur;
        c->r[2] = other;
    } else {
        c->cpsr = flags_cmp(c->cpsr, c->r[5], 0x10);
        c->r[1] = ROM_OBJLIST_TAIL_ADDR;
        c->r[2] = other;
        c->r[14] = 0x0800339Fu;
    }
    c->r[0] = MUTATE(user) ? node ^ 4u : node;
    return true;
}

static int hle_objlist_after(Emu* emu, EmuCpu* c, void* user) {
    uint32_t lr = c->r[14];
    if (!insert_after(emu, c, user)) return -1;
    c->r[15] = lr;
    return 86;
}

/* 0x080033D4 Object_Delete(r5 = object): push {r5, lr}; bl SpriteObj_FreeAffine
 * (push {r5, lr}), which calls 0x08025CC6 only if the sprite has a slot. */
static int hle_object_delete(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    uint32_t obj = c->r[5], sp = c->r[13];
    uint8_t* o = ram_ptr(emu, obj, 3);
    if (!ew || !o || (o[2] & 0x0F) > 5) return -1;  /* six pools */
    uint32_t mask = emu_read32(emu, 0x080030FCu + 4u * (o[2] & 0x0Fu));
    struct RomGbaObjDelete d = { 0 };
    if (!RomGbaObjDelete(ew, obj, mask, &d)) return -1;
    const uint32_t w[4] = { obj, 0x08003405u, obj, c->r[14] };
    push_words(emu, sp, w, 4);
    c->cpsr = flags_add(c->cpsr, obj, d.spriteOff);  /* C and V of adds r5, r5, r3 */
    if (d.freedAffine) {
        c->r[0] = d.affineSlot, c->r[1] = d.affineMask, c->r[2] = d.affineBit, c->r[3] = ROM_AFFINE_ALLOC_ADDR;
        c->cpsr = nz(set_cv(c->cpsr, 0, !!(c->cpsr & EMU_CPSR_V)), d.affineMask);
        c->r[14] = 0x08002DEBu;
    } else {
        c->r[0] = d.spriteMode, c->r[1] = 3, c->r[2] = d.next, c->r[3] = d.spriteOff;
        c->cpsr = nz(c->cpsr, 0);
        c->r[14] = 0x08003405u;
    }
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = w[3];
    return 125;
}

/* The pool record of an object kind (ROM 0x08003268 + 16 * kind). There are
 * five records; those of kinds 1, 3 and 4 point to RAM, 0 and 2 are zero. */
static bool pool_of(Emu* emu, uint32_t kind, struct RomGbaObjPool* p) {
    uint32_t a = 0x08003268u + 16u * kind;
    p->maskAddr = emu_read32(emu, a);
    p->first = emu_read32(emu, a + 4);
    p->end = emu_read32(emu, a + 8);
    p->stride = (u8) emu_read8(emu, a + 12);
    p->clearSize = (u8) emu_read8(emu, a + 13);
    p->flags = (u8) emu_read8(emu, a + 14);
    return kind < 5 && p->maskAddr >= 0x02000000u && p->maskAddr < 0x02040000u && p->stride != 0;
}

/* 0x08003210 BN4_SPAWN_COMMON(r0 = kind, r1 = five words): push {r4, r6, r7, lr},
 * the params pointer, and for a free element bl ZeroFillByWord (its stack and
 * BIOS fill; it leaves lr = 0x0800094F and Z). r5 = the object, or 0. */
static bool spawn_common(Emu* emu, EmuCpu* c, const u32 params[5], const struct RomGbaObjPool* pool) {
    uint8_t* ew = ewram_base(emu);
    uint32_t sp = c->r[13], kind = c->r[0] & 0xF;
    struct RomGbaObjSpawn s;
    if (!ew || !RomGbaObjSpawnCommon(ew, pool, params, &s)) return false;
    const uint32_t w[5] = { c->r[1], c->r[4], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, w, 5);
    if (s.obj) {
        const uint32_t z[6] = { 0, s.obj + 4, pool->clearSize, s.bit, pool->end, 0x0800324Fu };
        push_words(emu, sp - 20, z, 6);
        for (int r = 0; r < 4; ++r) c->r[r] = params[r];
        c->r[14] = 0x0800094Fu;
        c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);
    } else {
        c->r[0] = kind << 4, c->r[1] = pool->maskAddr, c->r[2] = s.bit, c->r[3] = pool->end;
        c->cpsr = nz(flags_cmp(c->cpsr, s.scanEnd, pool->end), 0);
    }
    c->r[5] = s.obj;
    return true;
}

static int hle_spawn_common(Emu* emu, EmuCpu* c, void* user) {
    uint32_t p = c->r[1], sp = c->r[13], lr = c->r[14];
    struct RomGbaObjPool pool;
    u32 params[5];
    if ((p & 3) || !ram_ptr(emu, p, 20) || (p < sp && p + 20 > sp - 0x30) || !pool_of(emu, c->r[0] & 0xF, &pool)) return -1;
    for (int k = 0; k < 5; ++k) params[k] = emu_read32(emu, p + 4u * (uint32_t) k);
    if (!spawn_common(emu, c, params, &pool)) return -1;
    if (MUTATE(user)) c->r[5] ^= 4;
    c->r[15] = lr;
    return c->r[5] ? 220 + 10 * (pool.clearSize >> 2) : 130;
}

/* 0x080032B8..0x08003378, BN4_SPAWN_*: push {r7, lr}; r0-r4 on the stack;
 * bl SPAWN_COMMON; if it gave an object, bl one of the three inserts. */
enum { INSERT_AFTER, INSERT_TAIL, INSERT_HEAD };

static int spawn(Emu* emu, EmuCpu* c, void* user, uint32_t start, uint32_t kind, int insert) {
    uint8_t* ew = ewram_base(emu);
    uint32_t sp = c->r[13], lr = c->r[14], r7 = c->r[7];
    struct RomGbaObjPool pool;
    if (!ew || !pool_of(emu, kind, &pool) || !RomGbaObjListValid(ew, pool.first)) return -1;
    u32 params[5];
    for (int k = 0; k < 5; ++k) params[k] = c->r[k];
    EmuCpu in = *c;
    in.r[0] = kind, in.r[1] = sp - 28, in.r[7] = sp - 8, in.r[13] = sp - 28, in.r[14] = start + 0x11;
    if (!spawn_common(emu, &in, params, &pool)) return -1;
    const uint32_t outer[2] = { r7, lr };
    push_words(emu, sp, outer, 2);
    for (int k = 0; k < 5; ++k) emu_write32(emu, sp - 28 + 4u * (uint32_t) k, params[k]);
    if (in.r[5]) {
        in.r[14] = start + 0x19;
        if (!(insert == INSERT_AFTER ? insert_after(emu, &in, NULL) : insert_end(emu, &in, NULL, insert == INSERT_HEAD)))
            return -1;  /* unreachable: the list was checked above */
    }
    in.r[7] = r7, in.r[13] = sp, in.r[15] = lr;
    if (MUTATE(user)) in.r[5] ^= 4;
    *c = in;
    return in.r[5] ? 340 + 10 * (pool.clearSize >> 2) : 170;
}

static int hle_spawn_1(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x080032B8u, 1, INSERT_AFTER); }
static int hle_spawn_1_last(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x080032D4u, 1, INSERT_TAIL); }
static int hle_spawn_3(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x080032F0u, 3, INSERT_AFTER); }
static int hle_spawn_3_last(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x0800330Cu, 3, INSERT_TAIL); }
static int hle_spawn_3_first(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x08003328u, 3, INSERT_HEAD); }
static int hle_spawn_4(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x08003344u, 4, INSERT_AFTER); }
static int hle_spawn_1_last2(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x08003360u, 1, INSERT_TAIL); }

/* 0x08002A18 SpriteCache_Init(r0 = data address): push {r5, lr}, push {r0};
 * ZeroFillByWord, HalfwordFill 0x080009C4 (BIOS CpuSet, 16-bit fill from a
 * stack word) and ByteFill 0x080009BC, whose last subs leaves Z and C. */
static int hle_cache_init(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    uint32_t sp = c->r[13], cache = ROM_SPRITE_CACHE_ADDR;
    if (!ew || !RomGbaSpriteCacheInit(ew, cache, c->r[0])) return -1;
    /* The first word is ZeroFillByWord's zero, which the BIOS overwrites during
     * HalfwordFill's SWI: mGBA's HLE BIOS stall pushes {r2, lr} on the caller's
     * stack, lr = 0x080009DB (after the bl to the SWI). */
    const uint32_t w[9] = { 0x080009DBu, 0x7FFFu, cache + 4, 0x10, 0x7FFFu, c->r[3], 0x08002A3Du, c->r[5], c->r[14] };
    push_words(emu, sp, w, 9);
    c->r[0] = cache + 0x14, c->r[1] = 0, c->r[2] = 0xFF;
    c->r[14] = 0x08002A49u;
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);
    if (MUTATE(user)) c->r[2] ^= 1;
    c->r[15] = w[8];
    return 750;
}

/* 0x08002ACA BN4_SPRITE_CACHED(r0 = key): push {r5, lr} */
static int hle_cache_lookup(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    u32 data = 0, last = 0;
    if (!ew) return -1;
    int slot = RomGbaSpriteCacheLookup(ew, ROM_SPRITE_CACHE_ADDR, c->r[0], &data, &last);
    if (slot < 0) return -1;
    const uint32_t w[2] = { c->r[5], c->r[14] };
    push_words(emu, c->r[13], w, 2);
    c->r[0] = data;
    c->r[1] = slot < 8 ? 4u * (uint32_t) slot + 0x14u : last;
    c->r[2] = (uint32_t) slot;
    /* found: NZCV of the last adds (all clear); not found: cmp r2, #8 then movs r0, #0 */
    c->cpsr = slot < 8 ? set_cv(nz(c->cpsr, 1), 0, 0) : set_cv(nz(c->cpsr, 0), 1, 0);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = w[1];
    return 31 + 20 * (slot < 8 ? slot : 8);
}

/* 0x08002C54 SpriteCache_ClearNextSlot(r5 = cache): push {r0-r7, lr} ... pop:
 * only NZCV changes (N from mvns; C, V of adds r7, #0x14). */
static int hle_cache_clear_next(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    uint32_t cache = c->r[5];
    if (!ew || !RomGbaSpriteCacheClearNextSlot(ew, cache)) return -1;
    uint32_t w[9];
    for (int r = 0; r < 8; ++r) w[r] = c->r[r];
    w[8] = c->r[14];
    push_words(emu, c->r[13], w, 9);
    c->cpsr = set_cv(nz(c->cpsr, 0x80000000u), 0, 0);
    if (MUTATE(user)) emu_write8(emu, cache + 4, emu_read8(emu, cache + 4) ^ 1);
    c->r[15] = w[8];
    return 80;
}

/* 0x08002C72: push {r5, lr}; pop {r5, pc} */
static int hle_cache_stub(Emu* emu, EmuCpu* c, void* user) {
    const uint32_t w[2] = { c->r[5], c->r[14] };
    push_words(emu, c->r[13], w, 2);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = w[1];
    return 14;
}
/* ---- C-4 batch 1: camera shake, appear bits, BG scroll ---- */

/* 0x08025FE0 CameraShake(r5 = camera): push {lr}; in battle ([[sl]] == 8) it
 * calls TimeStop (0x08007948: [[sl+0x18]+0x32] & 4) and, if time runs, the
 * pause byte (0x080078EC: [[sl+0x40]+9]). Two exits, both pop {pc}. */
#define SHAKE_FLIP_ADDR 0x0200A3C8u
#define SHAKE_SIZE      0x48u

static int hle_camera_shake_step(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], sl = c->r[10], fn = c->r[15] & ~1u;
    uint8_t* h = ram_ptr(emu, c->r[5], SHAKE_SIZE);
    if (!h || (c->r[5] & 3)) return -1;
    struct RomCameraShakeState cam;
    memcpy(&cam.shakeFrames, h + 0x0C, 2);
    memcpy(&cam.shakeStrength, h + 0x0E, 2);
    memcpy(&cam.baseX, h + 0x2C, 4), memcpy(&cam.baseY, h + 0x30, 4), memcpy(&cam.baseZ, h + 0x34, 4);
    memcpy(&cam.outX, h + 0x38, 4), memcpy(&cam.outY, h + 0x3C, 4), memcpy(&cam.outZ, h + 0x40, 4);
    memcpy(&cam.mirrorDeltaX, h + 0x44, 4);

    bool battle = emu_read8(emu, emu_read32(emu, sl)) == 8;
    bool stopped = false;
    uint32_t pause = 0, pause_base = 0;
    if (battle) {
        stopped = (emu_read16(emu, emu_read32(emu, sl + 0x18) + 0x32) & 4) != 0;
        if (!stopped) {
            pause_base = emu_read32(emu, sl + 0x40);
            pause = emu_read8(emu, pause_base + 9);
        }
    }
    bool reset = (battle && !stopped && pause) || !cam.shakeFrames;
    if (!reset && cam.shakeStrength > 3) return -1;  /* the asm indexes the table unmasked */
    uint32_t flip = emu_read8(emu, SHAKE_FLIP_ADDR);
    u32 state = emu_read32(emu, RNG_ADDR);
    u32 rng = state;
    RomCameraShakeStep(&cam, battle, stopped, (u8) pause, (u8) flip, &rng);
    if (MUTATE(user)) cam.outX ^= 1;

    const uint32_t pushed = c->r[14];
    push_words(emu, sp, &pushed, 1);
    if (battle) {  /* TimeStop's push {lr} */
        emu_write32(emu, sp - 8, fn + 0x11);
        c->r[0] = stopped ? 4 : pause;
        c->r[1] = stopped ? 4 : pause_base;
        c->r[14] = stopped ? 0x0800794Fu : fn + 0x17;  /* the last bl */
    }
    if (reset) {
        if (!(battle && !stopped && pause)) c->r[0] = 0;
        c->r[2] = 0;
        c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);  /* C, V of cmp #8 or cmp #0; Z of movs r2, #0 */
    } else {
        u32 first = state;
        StepRNG(&first);  /* the second call's input: its shifts stay in r3 */
        uint32_t table = emu_read32(emu, fn + 0x84) + 8u * cam.shakeStrength;
        const uint32_t frame[2] = { table, fn + 0x57 };  /* GetRNG's push {r7, lr} */
        push_words(emu, sp - 4, frame, 2);
        uint32_t dy = (uint32_t) cam.outY - (uint32_t) cam.baseY;
        emu_write32(emu, RNG_ADDR, rng);
        c->r[0] = dy;
        c->r[1] = RNG_XOR_MASK;
        c->r[2] = (uint32_t) cam.baseZ;
        c->r[3] = first >> 31;
        c->r[4] = flip;
        c->r[6] = 8u * cam.shakeStrength;
        c->r[7] = table;
        c->r[14] = fn + 0x57;
        c->cpsr = flags_add(c->cpsr, (uint32_t) cam.baseY, dy);
    }
    memcpy(h + 0x0C, &cam.shakeFrames, 2);
    memcpy(h + 0x38, &cam.outX, 4), memcpy(h + 0x3C, &cam.outY, 4), memcpy(h + 0x40, &cam.outZ, 4);
    memcpy(h + 0x44, &cam.mirrorDeltaX, 4);
    c->r[15] = pushed;
    return reset ? (battle ? 125 : 60) : 220;  /* --hle probe modes; the shake path estimated */
}

/* 0x0802608C CameraShakeSet(r0 = strength, r1 = frames): strh into [sl+0xC] + 0xE / + 0xC */
static int hle_camera_shake_set(Emu* emu, EmuCpu* c, void* user) {
    uint32_t base = emu_read32(emu, c->r[10] + 0xC);
    uint8_t* h = ram_ptr(emu, base, 0x10);
    if (!h || (base & 1)) return -1;
    struct RomCameraShakeState cam = { 0 };
    RomCameraShakeSet(&cam, (u16) c->r[0], (u16) c->r[1]);
    if (MUTATE(user)) cam.shakeStrength ^= 1;
    memcpy(h + 0x0C, &cam.shakeFrames, 2);
    memcpy(h + 0x0E, &cam.shakeStrength, 2);
    c->r[2] = base;
    c->r[15] = c->r[14];
    return 16;
}

/* 0x080019A8..0x080019CE: the word at [sl+0x18] + 0x64 */
enum { APPEAR_SET, APPEAR_CLEAR, APPEAR_GET, APPEAR_WRITE };

static int appear_bits(Emu* emu, EmuCpu* c, void* user, int op) {
    uint32_t base = emu_read32(emu, c->r[10] + 0x18);
    if ((base & 3) || !ram_ptr(emu, base + 0x64, 4)) return -1;
    u32 v = emu_read32(emu, base + 0x64);
    if (op == APPEAR_SET) RomAppearBitsSet(&v, c->r[0]);
    else if (op == APPEAR_CLEAR) RomAppearBitsClear(&v, c->r[0]);
    else if (op == APPEAR_WRITE) RomAppearBitsWrite(&v, c->r[0]);
    if (op == APPEAR_GET) {
        c->r[0] = RomAppearBitsGet(&v) ^ (MUTATE(user) ? 1u : 0u);
    } else {
        if (MUTATE(user)) v ^= 1;
        emu_write32(emu, base + 0x64, v);
        c->r[1] = base;
        if (op != APPEAR_WRITE) c->r[2] = v, c->cpsr = nz(c->cpsr, v);  /* orrs / bics */
    }
    c->r[15] = c->r[14];
    return op == APPEAR_GET ? 8 : op == APPEAR_WRITE ? 7 : 14;  /* --hle probe */
}
static int hle_appear_set(Emu* e, EmuCpu* c, void* u) { return appear_bits(e, c, u, APPEAR_SET); }
static int hle_appear_clear(Emu* e, EmuCpu* c, void* u) { return appear_bits(e, c, u, APPEAR_CLEAR); }
static int hle_appear_get(Emu* e, EmuCpu* c, void* u) { return appear_bits(e, c, u, APPEAR_GET); }
static int hle_appear_write(Emu* e, EmuCpu* c, void* u) { return appear_bits(e, c, u, APPEAR_WRITE); }

/* 0x08001D80 ClearBlendRegs: push {lr}; ZeroFillByWord([sl+0x20], 8); pop {pc} */
static int hle_blend_regs_clear(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], sl = c->r[10], lr = c->r[14], fn = c->r[15] & ~1u;
    uint32_t dst = emu_read32(emu, sl + 0x20);
    uint8_t* h = ram_ptr(emu, dst, sizeof(struct RomBlendRegs));
    if (!h || (dst & 3)) return -1;
    struct RomBlendRegs bld;
    memcpy(&bld, h, sizeof bld);
    RomBlendRegsClear(&bld);
    if (MUTATE(user)) bld.bldy ^= 1;
    memcpy(h, &bld, sizeof bld);
    /* sp-28: CpuSet's zero word; then ZeroFillByWord's push {r0-r3, lr}; our push {lr} */
    const uint32_t w[7] = { 0, dst, 8, sl, c->r[3], fn + 0xD, lr };
    push_words(emu, sp, w, 7);
    c->r[0] = dst, c->r[1] = 8, c->r[2] = sl;
    c->r[14] = 0x0800094Fu;
    c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);
    c->r[15] = lr;
    return 160;
}

/* 0x08001ED2..0x08001FAC, the BG scroll callbacks: accumulators at 0x0200A150,
 * scroll shadow registers at [sl+8]. r1 ends as [sl+8]; the unsigned shift
 * leaves C, the adds/subs before it V. */
#define BGSCROLL_ACC 0x0200A150u
#define BGOFS_END    0x1Cu  /* dispcnt .. bgOfs[3][1] */
_Static_assert(offsetof(struct RomRenderRegs, bgOfs) + 16 == BGOFS_END, "RomRenderRegs layout");

static int bg_scroll(Emu* emu, EmuCpu* c, void* user, enum RomBgScrollMode mode) {
    uint32_t base = emu_read32(emu, c->r[10] + 8);
    uint8_t* h = ram_ptr(emu, base, BGOFS_END);
    if (!h || (base & 1)) return -1;
    struct RomRenderRegs regs;
    struct RomBgScrollState st;
    memset(&regs, 0, sizeof regs);
    memcpy(&regs, h, BGOFS_END);
    st.acc0 = (s32) emu_read32(emu, BGSCROLL_ACC);
    st.acc1 = (s32) emu_read32(emu, BGSCROLL_ACC + 4);
    uint32_t a0 = (uint32_t) st.acc0, a1 = (uint32_t) st.acc1;
    RomBgScrollStep(&st, &regs, mode);
    if (MUTATE(user)) st.acc0 ^= 1;
    uint32_t n0 = (uint32_t) st.acc0, n1 = (uint32_t) st.acc1;
    bool diag = mode == ROM_BGSCROLL_BG1_DIAG_LEFT_UP || mode == ROM_BGSCROLL_BG3_DIAG_LEFT_UP;
    emu_write32(emu, BGSCROLL_ACC, n0);
    if (diag) emu_write32(emu, BGSCROLL_ACC + 4, n1);
    if (mode == ROM_BGSCROLL_BG1_ACCEL_LEFT) {
        uint32_t step = (uint32_t) (st.acc0 >> 16), old, sum;
        uint16_t x;
        memcpy(&x, h + 0x10, 2);
        old = x, sum = old + step;
        c->r[2] = step, c->r[3] = sum;
        c->cpsr = flags_add(c->cpsr, old, step);
    } else {
        bool up = mode == ROM_BGSCROLL_BG1_DOWN || mode == ROM_BGSCROLL_BG3_DOWN || mode == ROM_BGSCROLL_BG1_RIGHT;
        bool in_r3 = mode == ROM_BGSCROLL_BG3_UP || mode == ROM_BGSCROLL_BG1_UP;
        uint32_t last_old = diag ? a1 : a0, last_new = diag ? n1 : n0;
        uint32_t d = diag || in_r3 ? 4u : mode == ROM_BGSCROLL_BG1_DOWN || mode == ROM_BGSCROLL_BG3_DOWN ? 4u : 8u;
        uint32_t f = up ? flags_add(c->cpsr, last_old, d) : flags_cmp(c->cpsr, last_old, d);  /* V */
        uint32_t shifted = last_new >> 4;
        c->cpsr = set_cv(nz(f, shifted), (int) ((last_new >> 3) & 1), !!(f & EMU_CPSR_V));
        if (diag) c->r[2] = n0 >> 4, c->r[3] = n1 >> 4;
        else if (in_r3) c->r[3] = shifted;
        else c->r[2] = shifted;
    }
    memcpy(h, &regs, BGOFS_END);
    c->r[1] = base;
    c->r[15] = c->r[14];
    return diag ? 50 : mode == ROM_BGSCROLL_BG1_ACCEL_LEFT ? 55 : 32;
}
#define BG_SCROLL(name, mode) \
    static int name(Emu* e, EmuCpu* c, void* u) { return bg_scroll(e, c, u, mode); }
BG_SCROLL(hle_bg1_diag, ROM_BGSCROLL_BG1_DIAG_LEFT_UP)
BG_SCROLL(hle_bg3_diag, ROM_BGSCROLL_BG3_DIAG_LEFT_UP)
BG_SCROLL(hle_bg3_up, ROM_BGSCROLL_BG3_UP)
BG_SCROLL(hle_bg1_up, ROM_BGSCROLL_BG1_UP)
BG_SCROLL(hle_bg1_down, ROM_BGSCROLL_BG1_DOWN)
BG_SCROLL(hle_bg3_down, ROM_BGSCROLL_BG3_DOWN)
BG_SCROLL(hle_bg1_right, ROM_BGSCROLL_BG1_RIGHT)
BG_SCROLL(hle_bg1_left, ROM_BGSCROLL_BG1_LEFT)
BG_SCROLL(hle_bg3_left, ROM_BGSCROLL_BG3_LEFT)
BG_SCROLL(hle_bg1_accel, ROM_BGSCROLL_BG1_ACCEL_LEFT)

/* 0x08001DE8 SetBgTileEntry(r0 = x, r1 = y, r2 = bg, r3 = entry); tilemaps at [sl+0x28] */
typedef u16 (*Tilemaps)[1024];
#define TILEMAPS_SIZE 0x2000u

static Tilemaps tilemaps_ptr(Emu* emu, const EmuCpu* c, uint32_t* base) {
    *base = emu_read32(emu, c->r[10] + 0x28);
    return (*base & 1) ? NULL : (Tilemaps) (void*) ram_ptr(emu, *base, TILEMAPS_SIZE);
}

static int hle_set_bg_tile(Emu* emu, EmuCpu* c, void* user) {
    uint32_t x = c->r[0], y = c->r[1], bg = c->r[2], base;
    Tilemaps maps = tilemaps_ptr(emu, c, &base);
    if (!maps || x > 31 || y > 31 || bg > 3) return -1;  /* the asm does not wrap; the C does */
    RomBgTilemapSetEntry(maps, bg, x, y, (u16) (c->r[3] ^ (MUTATE(user) ? 1u : 0u)));
    uint32_t off = (x << 1) + (y << 6) + (bg << 11);
    c->r[0] = off;
    c->r[1] = base + off;
    c->r[2] = bg << 11;
    c->cpsr = flags_add(c->cpsr, base, off);
    c->r[15] = c->r[14];
    return 18;  /* --hle probe */
}

/* 0x08001E34 / 0x08001E58 WriteBgTile{Row,Col}Wrap(r0 = x, r1 = y, r2 = bg,
 * r3 = source, r4 = count): push {r6, r7, lr}; a do-while, so count <= 0 writes
 * one entry (declined: the C writes none). */
static int bg_tile_wrap(Emu* emu, EmuCpu* c, void* user, bool col) {
    uint32_t x = c->r[0], y = c->r[1], bg = c->r[2], src = c->r[3], base, sp = c->r[13];
    int32_t n = (int32_t) c->r[4];
    Tilemaps maps = tilemaps_ptr(emu, c, &base);
    static uint8_t buf[0x1000];
    if (!maps || x > 31 || y > 31 || bg > 3 || n <= 0 || n > (int32_t) (sizeof buf / 2) || (src & 1)) return -1;
    uint32_t len = 2u * (uint32_t) n;
    uint8_t* s = ram_span(emu, src, len);
    if (!s) {
        if (!read_src(emu, src, len, buf, sizeof buf)) return -1;
        s = buf;
    }
    const uint32_t pushed[3] = { c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, pushed, 3);  /* before the copy: the source may be the stack */
    if (col) RomBgTilemapWriteColWrap(maps, bg, x, y, (const u16*) (const void*) s, n);
    else RomBgTilemapWriteRowWrap(maps, bg, x, y, (const u16*) (const void*) s, n);
    if (MUTATE(user)) maps[bg][(y << 5) | x] ^= 1;
    if (col) c->r[0] = 0x1F, c->r[1] = (y + (uint32_t) n) & 31u;
    else c->r[0] = (x + (uint32_t) n) & 31u, c->r[1] = 0x1F;
    c->r[2] = bg << 11;
    c->r[3] = src + len;
    c->r[4] = 0;
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);  /* cmp r4, #0 */
    c->r[15] = pushed[2];
    return 30 + 30 * n;
}
static int hle_bg_tile_row(Emu* e, EmuCpu* c, void* u) { return bg_tile_wrap(e, c, u, false); }
static int hle_bg_tile_col(Emu* e, EmuCpu* c, void* u) { return bg_tile_wrap(e, c, u, true); }

/* ---- C-3 batch 1: battle panels and leaves ---- */

/* The panel grid at 0x0203AC70: 5 rows of 8 cells, 0x20 bytes each (struct
 * RomPanelGridCell has the GBA layout); cols 1..6 x rows 1..3 are the field. */
/* --hle-fuzz inputs of this batch (see fuzz_setup): 0x02025000..0x020253FF has
 * no literal in the asm and is zero after both battle runs */
#define C3_SCRATCH 0x02025000u

#define PANEL_GRID 0x0203AC70u
#define PANEL_GRID_SIZE 0x500u

static struct RomPanelGridCell* panel_grid(Emu* emu) {
    return (struct RomPanelGridCell*) (void*) ram_ptr(emu, PANEL_GRID, PANEL_GRID_SIZE);
}

/* The 6x3 field as the query engine's struct. */
static void panel_query_grid(Emu* emu, struct RomPanelGrid* g) {
    memset(g, 0, sizeof *g);
    for (uint32_t y = 1; y <= 3; ++y)
        for (uint32_t x = 1; x <= 6; ++x) {
            uint32_t at = PANEL_GRID + ((y << 3) + x) * 0x20;
            struct RomPanelCell* cell = &g->cells[y - 1][x - 1];
            cell->type = (u8) emu_read8(emu, at);
            cell->owner = (u8) emu_read8(emu, at + 1);
            cell->flags = emu_read32(emu, at + 4);
        }
}

/* 0x0800A3D8 GetPanelPtr(r0 = col, r1 = row), a leaf: r0 = the cell or 0. In
 * range r1 = the grid, r3 = row - 1 and the flags are the last adds; out of
 * range r3 = the failing index - 1 and Z, with C and V of its cmp. */
static void panel_ptr(Emu* emu, uint32_t col, uint32_t row, EmuCpu* c) {
    struct RomPanelGridCell* grid = panel_grid(emu);
    struct RomPanelGridCell* p = RomPanelGridGetPtr(grid, (s32) col, (s32) row);
    if (p) {
        uint32_t off = (uint32_t) ((uint8_t*) p - (uint8_t*) grid);
        c->r[0] = PANEL_GRID + off;
        c->r[1] = PANEL_GRID;
        c->r[3] = row - 1;
        c->cpsr = flags_add(c->cpsr, off, PANEL_GRID);
        return;
    }
    bool col_bad = col - 1 >= 6u;
    c->r[0] = 0;
    c->r[1] = row;
    c->r[3] = col_bad ? col - 1 : row - 1;
    c->cpsr = nz(flags_cmp(c->cpsr, c->r[3], col_bad ? 6u : 3u), 0);
}

static int hle_panel_get_ptr(Emu* emu, EmuCpu* c, void* user) {
    panel_ptr(emu, c->r[0], c->r[1], c);
    if (MUTATE(user)) c->r[0] ^= 4;
    c->r[15] = c->r[14];
    return 30;
}

/* 0x08009ABC: push {lr}; ldr r2, =GetPanelPtr; mov lr, pc; bx r2; pop {pc} */
#define PANEL_GET_PTR_WORD 0x0800A3D9u
#define PANEL_GET_PTR_LR 0x08009AC4u

static void panel_ptr_call(Emu* emu, uint32_t col, uint32_t row, EmuCpu* c, uint32_t sp, uint32_t lr) {
    const uint32_t w[1] = { lr };
    push_words(emu, sp, w, 1);
    panel_ptr(emu, col, row, c);
    c->r[2] = PANEL_GET_PTR_WORD;
    c->r[14] = PANEL_GET_PTR_LR;
}

static int hle_panel_get_ptr_call(Emu* emu, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    panel_ptr_call(emu, c->r[0], c->r[1], c, c->r[13], ret);
    if (MUTATE(user)) c->r[0] ^= 4;
    c->r[15] = ret;
    return 55;
}

/* 0x08009A86 PanelGetFlags(r0 = col, r1 = row): push {lr}; bl 0x08009ABC;
 * r0 = cell->flags or 0. N and Z of the pointer, C and V of GetPanelPtr. */
static void panel_flags_call(Emu* emu, uint32_t col, uint32_t row, EmuCpu* c, uint32_t sp, uint32_t lr) {
    const uint32_t w[1] = { lr };
    push_words(emu, sp, w, 1);
    u32 flags = RomPanelGridGetFlags(panel_grid(emu), (s32) col, (s32) row);
    panel_ptr_call(emu, col, row, c, sp - 4, 0x08009A8Du);
    c->cpsr = nz(c->cpsr, c->r[0]);
    c->r[0] = flags;
}

static int hle_panel_get_flags(Emu* emu, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    panel_flags_call(emu, c->r[0], c->r[1], c, c->r[13], ret);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = ret;
    return 80;
}

/* 0x08009ED8 PanelIsFloor(r0 = col, r1 = row): r0 = flags & 0x10, r1 = 0x10 */
static int hle_panel_is_floor(Emu* emu, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14], sp = c->r[13];
    const uint32_t w[1] = { ret };
    push_words(emu, sp, w, 1);
    panel_flags_call(emu, c->r[0], c->r[1], c, sp - 4, 0x08009EDFu);
    u32 r = RomPanelIsFloor(c->r[0]);
    if (MUTATE(user)) r ^= 0x10;
    c->r[0] = r;
    c->r[1] = 0x10;
    c->cpsr = nz(c->cpsr, r);
    c->r[15] = ret;
    return 100;
}

/* 0x08009EAC PanelMatchesMasks(r0 = col, r1 = row, r2 = required, r3 =
 * forbidden): push {r4, r5, lr}; r0 = 1/0; r2, r3 and lr are PanelGetFlags's. */
static void panel_matches_call(Emu* emu, EmuCpu* c, uint32_t sp, uint32_t lr) {
    uint32_t col = c->r[0], row = c->r[1], req = c->r[2], forbid = c->r[3];
    const uint32_t w[3] = { c->r[4], c->r[5], lr };
    push_words(emu, sp, w, 3);
    panel_flags_call(emu, col, row, c, sp - 12, 0x08009EB7u);
    uint32_t flags = c->r[0];
    u32 r = RomPanelMatchesMasks(flags, req, forbid);
    c->cpsr = nz(c->cpsr, flags);
    if (flags && !(flags & forbid)) c->cpsr = flags_cmp(c->cpsr, flags & req, req);
    c->r[0] = r;
    c->cpsr = nz(c->cpsr, r);
}

static int hle_panel_matches(Emu* emu, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    panel_matches_call(emu, c, c->r[13], ret);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = ret;
    return 120;
}

/* 0x08009E98 PanelInBounds(r0 = col, r1 = row), a leaf: r0 = 1/0, r1 = row - 1
 * unless the column failed. C and V are the last cmp's. */
static void panel_in_bounds(EmuCpu* c) {
    uint32_t col = c->r[0], row = c->r[1];
    u32 in = RomPanelInBounds((s32) col, (s32) row);
    if (col - 1 >= 6u) {
        c->cpsr = flags_cmp(c->cpsr, col - 1, 6);
    } else {
        c->r[1] = row - 1;
        c->cpsr = flags_cmp(c->cpsr, row - 1, 3);
    }
    c->r[0] = in;
    c->cpsr = nz(c->cpsr, in);
}

static int hle_panel_in_bounds(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    panel_in_bounds(c);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = c->r[14];
    return 20;
}

/* 0x08009DA0 HighlightPanel(r0 = col, r1 = row): push {lr}; bl PanelInBounds;
 * in range: map[row * 8 + col] = 1 at 0x02037ABE, r0 = col, r1 = the offset,
 * r2 = 1, r3 = the map; else r2 = col, r3 = row. */
#define PANEL_HIGHLIGHT 0x02037ABEu

static int hle_panel_highlight(Emu* emu, EmuCpu* c, void* user) {
    uint32_t col = c->r[0], row = c->r[1], ret = c->r[14];
    uint8_t* map = ram_ptr(emu, PANEL_HIGHLIGHT, 40);
    const uint32_t w[1] = { ret };
    push_words(emu, c->r[13], w, 1);
    panel_in_bounds(c);
    c->r[2] = col;
    c->r[3] = row;
    if (c->r[0]) {
        RomPanelHighlight(map, (s32) col, (s32) row);
        if (MUTATE(user)) map[row * 8 + col] = 2;
        c->r[0] = col;
        c->r[1] = row * 8 + col;
        c->r[2] = 1;
        c->r[3] = PANEL_HIGHLIGHT;
        c->cpsr = nz(set_cv(c->cpsr, 0, 0), 1);
    } else if (MUTATE(user)) {
        c->r[2] ^= 1;
    }
    c->r[14] = 0x08009DABu;
    c->r[15] = ret;
    return 50;
}

/* 0x08009E22 AreaArmColStealTimer(r0 = col 1..6): 1800 to 0x0203BF40 + col * 4 */
static int hle_area_arm_steal_timer(Emu* emu, EmuCpu* c, void* user) {
    uint32_t col = c->r[0];
    if (col - 1 >= 6u) return -1;  /* the asm writes any index */
    struct RomAreaColTimer* t = (struct RomAreaColTimer*) (void*) ram_ptr(emu, 0x0203BF44u, 6 * 4);
    RomAreaArmColStealTimer(t, (s32) col);
    if (MUTATE(user)) t[col - 1].stealTimer ^= 1;
    c->r[0] = 0x708;
    c->r[1] = 0x0203BF40u + col * 4;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), c->r[1]);
    c->r[15] = c->r[14];
    return 16;
}

/* 0x08009A38 PanelSnapshot: types of the 40 cells to 0x02037AE6, owners to
 * 0x02037B0E. push {r5, lr}; r0 = the last owner, r4 = 40, r6/r7 = the arrays. */
static int hle_panel_snapshot(Emu* emu, EmuCpu* c, void* user) {
    const uint32_t w[2] = { c->r[5], c->r[14] };
    push_words(emu, c->r[13], w, 2);
    uint8_t* types = ram_ptr(emu, 0x02037AE6u, 80);
    RomPanelGridSnapshotTypesAndOwners(panel_grid(emu), types, types + 40);
    if (MUTATE(user)) types[0] ^= 1;
    c->r[0] = emu_read8(emu, PANEL_GRID + 39 * 0x20 + 1);
    c->r[4] = 40;
    c->r[6] = 0x02037AE6u;
    c->r[7] = 0x02037B0Eu;
    c->cpsr = flags_cmp(c->cpsr, 40, 40);
    c->r[15] = w[1];
    return 800;
}

/* 0x080091BC BattleLoadFieldLayout(r0 = layout): push {r4, r5, r7, lr}; the
 * owner bytes of all 40 cells from 0x08009218 (sub_080091F4), then the types
 * of the 18 field cells from the layout's three words at 0x0800A424 + 12 r0. */
static int hle_load_field_layout(Emu* emu, EmuCpu* c, void* user) {
    uint32_t id = c->r[0], sp = c->r[13], ret = c->r[14];
    if (id >= 0x100u) return -1;  /* 0x080091F4 also stores a 0 to the address `id` (BIOS space) */
    uint8_t* grid = ram_ptr(emu, PANEL_GRID, PANEL_GRID_SIZE);
    const uint32_t w[6] = { c->r[4], 0x080091C5u, c->r[4], c->r[5], c->r[7], ret };
    push_words(emu, sp, w, 6);
    uint32_t owner = 0;
    for (uint32_t i = 0; i < 40; ++i) owner = emu_read8(emu, 0x08009218u + i), grid[i * 0x20 + 1] = (uint8_t) owner;
    uint32_t words[3];
    for (uint32_t i = 0; i < 3; ++i) words[i] = emu_read32(emu, 0x0800A424u + 12 * id + 4 * i);
    struct BattlePanel field[18];
    memset(field, 0, sizeof field);
    RomBattleLoadFieldLayout(field, words);
    if (MUTATE(user)) field[0].state ^= 1;
    for (uint32_t y = 1; y <= 3; ++y)
        for (uint32_t x = 1; x <= 6; ++x)
            grid[((y << 3) + x) * 0x20] = field[BattleGridIndex((u8) x, (u8) y)].state;
    c->r[0] = 40;
    c->r[1] = words[2] >> 24;
    c->r[2] = (words[2] >> 20) & 0xF;
    c->r[3] = 0x0203AD90u + 3 * (6 * 0x20 + 0x40);
    c->r[14] = 0x080091C5u;
    c->cpsr = flags_cmp(c->cpsr, 1, 1);
    c->r[15] = ret;
    return 700;
}

/* 0x0800A368 PanelUpdateFlags(r0 = col, r1 = row): flags = base(type) | type |
 * owner << 5 | 0x80 if an object stands on it | the occupants' bits
 * (sub_0800A3F8: for each bit of 0x020360C0[row * 8 + col], MSB first, the
 * upper half of +0x58 of the n-th 0x90-byte object at [sl+0x30]).
 * push {r4-r7, lr}. */
static int hle_panel_update_flags(Emu* emu, EmuCpu* c, void* user) {
    uint32_t col = c->r[0], row = c->r[1], sp = c->r[13], ret = c->r[14];
    struct RomPanelGridCell* p = RomPanelGridGetPtr(panel_grid(emu), (s32) col, (s32) row);
    if (p && p->type >= 12) return -1;  /* past the flag table: not modelled */
    const uint32_t w[5] = { c->r[4], c->r[5], c->r[6], c->r[7], ret };
    push_words(emu, sp, w, 5);
    panel_ptr(emu, col, row, c);
    int cyc = 60;
    if (!p) {
        c->cpsr = nz(c->cpsr, 0);
        c->r[14] = 0x0800A373u;
        if (MUTATE(user)) c->r[0] ^= 1;
    } else {
        u32 base = RomPanelBaseFlags(p->type);
        uint32_t own = base | p->type | (uint32_t) p->owner << 5;
        if (emu_read32(emu, c->r[0] + 0x14)) own |= 0x80;
        uint32_t mask = emu_read32(emu, 0x020360C0u + 4 * (row * 8 + col));
        uint32_t obj = emu_read32(emu, c->r[10] + 0x30), bits = 0, last = base;
        for (;;) {
            uint32_t carry = mask >> 31;
            mask <<= 1;
            if (carry) {
                last = emu_read32(emu, obj + 0x58) & 0xFFFF0000u;
                bits |= last;
            } else if (!mask) {
                break;
            }
            obj += 0x90;
            cyc += 14;
        }
        uint32_t flags = own | bits;
        if (MUTATE(user)) flags ^= 1;
        p->flags = flags;
        c->r[0] = bits;
        c->r[1] = obj;
        c->r[2] = 0;
        c->r[3] = last;
        c->r[14] = 0x0800A39Du;
        c->cpsr = nz(set_cv(c->cpsr, 0, 0), flags);
    }
    c->r[15] = ret;
    return cyc;
}

/* 0x08009F40 PanelCount(r0 = type, r1 = owner): r0 = matching cells. Locals
 * {col, row, type, owner, count} below the pushed lr; r2 = the last word the
 * last cell was compared with. */
static int hle_panel_count(Emu* emu, EmuCpu* c, void* user) {
    uint32_t type = c->r[0], owner = c->r[1], sp = c->r[13], ret = c->r[14];
    if (type > 0xFF || owner > 0xFF) return -1;  /* the C takes bytes */
    struct RomPanelGrid g;
    panel_query_grid(emu, &g);
    u32 n = RomPanelCountByTypeOwner(&g, (u8) type, (u8) owner);
    if (MUTATE(user)) n += 1;
    const uint32_t w[7] = { 0x08009F5Du, 1, 4, type, owner, n, ret };
    push_words(emu, sp, w, 7);
    c->r[0] = n;
    c->r[1] = 4;
    c->r[2] = g.cells[2][5].owner == owner ? type : owner;
    c->r[3] = 2;
    c->r[14] = PANEL_GET_PTR_LR;
    c->cpsr = flags_cmp(c->cpsr, 4, 3);
    c->r[15] = ret;
    return 1700;
}

/* 0x08009F90 PanelCountNotTypeByOwner(r0 = type, r1 = owner):
 * push {r4, r6, r7, lr}; r0 = count, r1 = 0, r2 = type, r3 = owner. */
static int hle_panel_count_not(Emu* emu, EmuCpu* c, void* user) {
    uint32_t type = c->r[0], owner = c->r[1], sp = c->r[13], ret = c->r[14];
    if (type > 0xFF || owner > 0xFF) return -1;
    struct RomPanelGrid g;
    panel_query_grid(emu, &g);
    u32 n = RomPanelCountNotTypeByOwner(&g, (u8) type, (u8) owner);
    /* the count before the last cell (col 1, row 1), as pushed around its lookup */
    const struct RomPanelCell* last = &g.cells[0][0];
    uint32_t before = n - (last->owner == owner && last->type != type);
    if (MUTATE(user)) n += 1;
    const uint32_t w[10] = { 0x08009FA3u, 1, 1, type, owner, before, c->r[4], c->r[6], c->r[7], ret };
    push_words(emu, sp, w, 10);
    c->r[0] = n;
    c->r[1] = 0;
    c->r[2] = type;
    c->r[3] = owner;
    c->r[14] = PANEL_GET_PTR_LR;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), n);
    c->r[15] = ret;
    return 1700;
}

/* 0x0800A000 PanelCollectMatching(r2 = required, r3 = forbidden, r7 = out):
 * push {r4, r6, lr}; out[] = row << 4 | col, rows 3..1, cols 6..1; r0 = count. */
static int hle_panel_collect(Emu* emu, EmuCpu* c, void* user) {
    uint32_t req = c->r[2], forbid = c->r[3], out = c->r[7], sp = c->r[13], ret = c->r[14];
    /* the asm stores as it goes: decline an output over its own frames or the grid */
    if ((out < sp && out + 18 > sp - 48) || (out < PANEL_GRID + PANEL_GRID_SIZE && out + 18 > PANEL_GRID)) return -1;
    struct RomPanelGrid g;
    panel_query_grid(emu, &g);
    u8 packed[18];
    u32 n = RomPanelCollectMatching(&g, req, forbid, packed);
    uint8_t* host = n ? ram_span(emu, out, n) : NULL;
    if (n && !host) return -1;
    if (n) memcpy(host, packed, n);
    uint32_t before = n - (n && packed[n - 1] == 0x11);
    if (MUTATE(user)) {
        if (n) host[0] ^= 1;
        else n = 1;
    }
    const uint32_t w[11] = { 0x08009A8Du, 0x0800A00Fu, 1, 1, req, forbid, before, out, c->r[4], c->r[6], ret };
    push_words(emu, sp, w, 11);
    c->r[0] = n;
    c->r[1] = 0;
    c->r[14] = PANEL_GET_PTR_LR;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), n);
    c->r[15] = ret;
    return 1900;
}

/* 0x0800A1AE PanelFindFrontmostInRow(r0 = side, r1 = row, r2 = required, r3 =
 * forbidden): scans cols from 6 - 5 * side; r0 = the column or 0, r1-r3 kept.
 * push {r4, r5, lr}, push {r0-r3} around PanelMatchesMasks and PanelInBounds. */
static int hle_panel_frontmost(Emu* emu, EmuCpu* c, void* user) {
    uint32_t side = c->r[0], row = c->r[1], req = c->r[2], forbid = c->r[3], sp = c->r[13], ret = c->r[14];
    if (side > 1) return -1;  /* the asm's step is -(2 side - 1): others may not end */
    struct RomPanelGrid g;
    panel_query_grid(emu, &g);
    u32 found = RomPanelFindFrontmostInRow(&g, side, (s32) row, req, forbid);
    uint32_t step = side ? 1u : 0xFFFFFFFFu;
    const uint32_t w[3] = { c->r[4], c->r[5], ret };
    push_words(emu, sp, w, 3);
    /* replay the loop for the stack words and the flags of its last calls */
    EmuCpu t = *c;
    uint32_t x = 6 - 5 * side;
    for (;;) {
        const uint32_t a[4] = { x, row, req, forbid };
        push_words(emu, sp - 12, a, 4);
        t.r[0] = x, t.r[1] = row, t.r[2] = req, t.r[3] = forbid, t.r[4] = side, t.r[5] = step;
        panel_matches_call(emu, &t, sp - 28, 0x0800A1CDu);
        if (t.r[0]) {
            c->r[14] = PANEL_GET_PTR_LR;
            c->cpsr = nz(t.cpsr, x);
            break;
        }
        x += step;
        const uint32_t b[4] = { x, row, req, forbid };
        push_words(emu, sp - 12, b, 4);
        t.r[0] = x, t.r[1] = row;
        panel_in_bounds(&t);
        if (!t.r[0]) {
            x = 0;
            c->r[14] = 0x0800A1DBu;
            c->cpsr = nz(t.cpsr, 0);
            break;
        }
    }
    u32 r = found;
    if (MUTATE(user)) r ^= 1;
    c->r[0] = r;
    c->r[15] = ret;
    return 250;
}

/* ---- battle state (sl+0x18): flags +0x32, the turn queue +0x58 ---- */

static uint32_t battle_state(Emu* emu, const EmuCpu* c) { return emu_read32(emu, c->r[10] + 0x18); }

/* 0x08007A74/80/8C: |= r0, &= ~r0, read; r1 = the state, r2 = the new word */
static int flags_op(Emu* emu, EmuCpu* c, void* user, int op) {
    uint32_t st = battle_state(emu, c);
    u16* f = (u16*) (void*) ram_ptr(emu, st + 0x32, 2);
    if (!f || (st & 1)) return -1;
    if (op < 0) {
        c->r[0] = RomBattleFlagsGet(f);
        if (MUTATE(user)) c->r[0] ^= 1;
    } else {
        uint32_t old = *f, mask = c->r[0];
        if (op) RomBattleFlagsClear(f, (u16) mask);
        else RomBattleFlagsSet(f, (u16) mask);
        if (MUTATE(user)) *f ^= 1;
        c->r[2] = op ? old & ~mask : old | mask;
        c->cpsr = nz(c->cpsr, c->r[2]);
    }
    c->r[1] = st;
    c->r[15] = c->r[14];
    return op < 0 ? 16 : 22;
}
static int hle_battle_flags_set(Emu* e, EmuCpu* c, void* u) { return flags_op(e, c, u, 0); }
static int hle_battle_flags_clear(Emu* e, EmuCpu* c, void* u) { return flags_op(e, c, u, 1); }
static int hle_battle_flags_get(Emu* e, EmuCpu* c, void* u) { return flags_op(e, c, u, -1); }

/* 0x08007948 BattleIsTimeStop: push {lr}; bl FlagsGet; r0 &= 4, r1 = 4 */
static int hle_battle_is_time_stop(Emu* emu, EmuCpu* c, void* user) {
    uint32_t st = battle_state(emu, c), ret = c->r[14];
    const uint32_t w[1] = { ret };
    push_words(emu, c->r[13], w, 1);
    u32 r = RomBattleIsTimeStop(emu_read16(emu, st + 0x32));
    if (MUTATE(user)) r ^= 4;
    c->r[0] = r;
    c->r[1] = 4;
    c->r[14] = 0x0800794Fu;
    c->cpsr = nz(c->cpsr, r);
    c->r[15] = ret;
    return 45;
}

/* 0x08007954 BattleInputClear: 2 x 8 bytes at 0x02037C40 */
#define BATTLE_INPUT 0x02037C40u

static int hle_battle_input_clear(Emu* emu, EmuCpu* c, void* user) {
    struct RomBattleInputState* s = (struct RomBattleInputState*) (void*) ram_ptr(emu, BATTLE_INPUT, 16);
    RomBattleInputClear(s);
    if (MUTATE(user)) s[0].held = 1;
    c->r[0] = BATTLE_INPUT + 8;
    c->r[1] = 0;
    c->cpsr = flags_add(c->cpsr, BATTLE_INPUT, 8);
    c->r[15] = c->r[14];
    return 30;
}

/* 0x08007964 BattleInputUpdate(r0 = side, r1 = held): r0 = ~r1, r2 = released, r3 = the side's entry */
static int hle_battle_input_update(Emu* emu, EmuCpu* c, void* user) {
    uint32_t side = c->r[0], held = c->r[1];
    if (side >= 2) return -1;  /* the asm writes any index */
    struct RomBattleInputState* s = (struct RomBattleInputState*) (void*) ram_ptr(emu, BATTLE_INPUT, 16);
    uint32_t prev = s[side].held;
    RomBattleInputUpdate(s, side, (u16) held);
    if (MUTATE(user)) s[side].pressed ^= 1;
    c->r[0] = ~held;
    c->r[2] = prev & ~held;
    c->r[3] = BATTLE_INPUT + 8 * side;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), c->r[2]);
    c->r[15] = c->r[14];
    return 30;
}

/* 0x08007C00: r0 = 1 if [[sl]] != 8 or 0x0203F6D4[1] == 2, else 0; push {lr} */
static int hle_battle_not_fighting_mode8(Emu* emu, EmuCpu* c, void* user) {
    uint32_t main_state = emu_read32(emu, c->r[10]), ret = c->r[14];
    uint8_t mode = (uint8_t) emu_read8(emu, main_state), link = (uint8_t) emu_read8(emu, 0x0203F6D5u);
    const uint32_t w[1] = { ret };
    push_words(emu, c->r[13], w, 1);
    u32 r = RomBattleIsNotFightingMode8(mode, link);
    c->r[1] = mode;
    c->r[3] = main_state;
    if (mode != 8) {
        c->cpsr = flags_cmp(c->cpsr, mode, 8);
    } else {
        c->r[1] = link;
        c->r[3] = 0x0203F6D4u;
        c->cpsr = flags_cmp(c->cpsr, link, 2);
        if (link != 2) c->cpsr = nz(c->cpsr, 0);
    }
    if (MUTATE(user)) r ^= 1;
    c->r[0] = r;
    c->r[15] = ret;
    return 45;
}

/* 0x08007F04 BattleQueueIsHead(r5 = actor): slot 0 == actor id (+0x0E) */
#define QUEUE_OFF 0x58u

static struct RomBattleTurnQueue* battle_queue(Emu* emu, const EmuCpu* c) {
    return (struct RomBattleTurnQueue*) (void*) ram_ptr(emu, battle_state(emu, c) + QUEUE_OFF, 8);
}

static int hle_battle_queue_is_head(Emu* emu, EmuCpu* c, void* user) {
    struct RomBattleTurnQueue* q = battle_queue(emu, c);
    if (!q) return -1;
    u8 id = (u8) emu_read8(emu, c->r[5] + 0x0E);
    u32 r = RomBattleQueueIsHead(q, id);
    if (MUTATE(user)) r ^= 1;
    c->r[0] = r;
    c->r[1] = id;
    c->r[2] = r;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), r);
    c->r[15] = c->r[14];
    return 30;
}

/* 0x08007F1C BattleQueueEnter(r5 = actor): push {r7, lr}; r0 = 1 if appended,
 * r1 = the last slot read, r2 = the id; C = 1, V = 0 on every path. */
static int hle_battle_queue_enter(Emu* emu, EmuCpu* c, void* user) {
    struct RomBattleTurnQueue* q = battle_queue(emu, c);
    if (!q) return -1;
    u8 id = (u8) emu_read8(emu, c->r[5] + 0x0E);
    const uint32_t w[2] = { c->r[7], c->r[14] };
    push_words(emu, c->r[13], w, 2);
    uint32_t last = 0;
    for (uint32_t i = 0; i < 8; ++i) {
        last = q->slots[i];
        if (last == id || last == 0xFF) break;
    }
    u32 r = RomBattleQueueEnter(q, id);
    if (MUTATE(user)) r ^= 1;
    c->r[0] = r;
    c->r[1] = last;
    c->r[2] = id;
    c->cpsr = set_cv(nz(c->cpsr, r), 1, 0);
    c->r[15] = w[1];
    return 80;
}

/* 0x08007F46 BattleQueueLeave(r5 = actor): push {lr}, then move_up
 * (0x08007F6A, push {r4, lr}). r1 = r3 = slot 7's address, r2 = the id; r0 =
 * 0xFF if move_up filled, else the byte it read from slot 6. */
static int hle_battle_queue_leave(Emu* emu, EmuCpu* c, void* user) {
    uint32_t at = battle_state(emu, c) + QUEUE_OFF, ret = c->r[14];
    struct RomBattleTurnQueue* q = battle_queue(emu, c);
    if (!q) return -1;
    u8 id = (u8) emu_read8(emu, c->r[5] + 0x0E);
    const uint32_t w[3] = { c->r[4], 0x08007F69u, ret };
    push_words(emu, c->r[13], w, 3);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < 7; ++i)
        if (q->slots[i] != id && q->slots[i] != 0xFF) ++kept;
    uint8_t slot6 = q->slots[6] == id ? 0xFF : q->slots[6];
    RomBattleQueueLeave(q, id);
    if (MUTATE(user)) q->slots[0] ^= 1;
    c->r[0] = kept < 7 ? 0xFF : slot6;
    c->r[1] = at + 7;
    c->r[2] = id;
    c->r[3] = at + 7;
    c->r[14] = 0x08007F69u;
    c->cpsr = flags_cmp(c->cpsr, at + 7, at + 7);
    c->r[15] = ret;
    return 250;
}

/* ---- actor leaves (r5 = actor): coordinates and HP ---- */

/* 0x0800AB20 WorldToPanel(r0 = x, r1 = y, 16.16): two BIOS Div; r0 = col, r1 =
 * row, r3 = |row|. push {r5, r6, lr}, push {col} around the second Div. */
static int hle_world_to_panel(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], ret = c->r[14];
    s32 col = 0, row = 0;
    RomBattleWorldToPanel((s32) c->r[0], (s32) c->r[1], &col, &row);
    const uint32_t w[4] = { (uint32_t) col, c->r[5], c->r[6], ret };
    push_words(emu, sp, w, 4);
    if (MUTATE(user)) col += 1;
    c->r[0] = (uint32_t) col;
    c->r[1] = (uint32_t) row;
    c->r[3] = abs32((uint32_t) row);
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), (uint32_t) row);
    c->r[15] = ret;
    return 220;
}

/* 0x0800AB3E PanelToWorld(r0 = col, r1 = row, signed bytes): r2 = the y origin;
 * flags of the last adds */
static int hle_panel_to_world(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    s32 wx = 0, wy = 0;
    RomBattlePanelToWorld((s8) c->r[0], (s8) c->r[1], &wx, &wy);
    uint32_t yo = 0xFFEC0000u;
    c->cpsr = flags_add(c->cpsr, (uint32_t) wy - yo, yo);
    if (MUTATE(user)) wx ^= 1;
    c->r[0] = (uint32_t) wx;
    c->r[1] = (uint32_t) wy;
    c->r[2] = yo;
    c->r[15] = c->r[14];
    return 30;
}

/* 0x0800AB8A SideFacingDir(r0 = side): +1 / -1; rsbs flags */
static int hle_side_facing_dir(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    uint32_t side = c->r[0];
    if (side > 0xFF) return -1;  /* the C takes a byte */
    s32 r = RomBattleSideFacingDir((u8) side);
    c->cpsr = flags_cmp(c->cpsr, 0, 0u - (uint32_t) r);
    if (MUTATE(user)) r += 1;
    c->r[0] = (uint32_t) r;
    c->r[15] = c->r[14];
    return 10;
}

/* 0x0800AB92 BattleActorSubHP(r0 = damage, r5 = actor): HP +0x24; r1 = the new HP */
static int hle_actor_sub_hp(Emu* emu, EmuCpu* c, void* user) {
    uint32_t at = c->r[5] + 0x24, dmg = c->r[0];
    if ((at & 1) || !ram_ptr(emu, at, 2)) return -1;
    uint32_t hp = emu_read16(emu, at);
    s16 v = RomBattleSubHpClamped((s16) hp, (s32) dmg);
    if (MUTATE(user)) v ^= 1;
    emu_write16(emu, at, (uint16_t) v);
    c->cpsr = flags_cmp(c->cpsr, hp, dmg);
    c->r[1] = hp - dmg;
    if (cond_lt(c->cpsr)) c->r[1] = 0, c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 20;
}

/* 0x0800ABBA BattleActorAddHP(r0 = amount, r5 = actor): +0x24 capped at +0x26
 * (signed); r0 = the cap, r1 = the new HP */
static int hle_actor_add_hp(Emu* emu, EmuCpu* c, void* user) {
    uint32_t at = c->r[5] + 0x24, amount = c->r[0];
    if ((at & 1) || !ram_ptr(emu, at, 4)) return -1;
    u16 hp = (u16) emu_read16(emu, at), max = (u16) emu_read16(emu, at + 2);
    uint32_t sum = hp + amount;
    RomBattleActorAddHP(&hp, max, (s32) amount);
    if (MUTATE(user)) hp ^= 1;
    emu_write16(emu, at, hp);
    c->cpsr = flags_cmp(c->cpsr, sum, max);
    c->r[0] = max;
    c->r[1] = sum;
    if (!cond_le(c->cpsr)) c->r[1] = max, c->cpsr = nz(set_cv(c->cpsr, 0, 0), max);  /* adds r1, r0, #0 */
    c->r[15] = c->r[14];
    return 22;
}

/* 0x0800AC20 BattleSumHitSlots(r5 = actor): [r5+0x54]+0x28 = the sum of the 5
 * halfwords at +0x2A; push {r4, lr}; r0 = sum, r1 = 0, r2 = the last, r3 = the struct */
static int hle_sum_hit_slots(Emu* emu, EmuCpu* c, void* user) {
    uint32_t st = emu_read32(emu, c->r[5] + 0x54);
    if ((st & 1) || !ram_ptr(emu, st + 0x28, 12)) return -1;
    const uint32_t w[2] = { c->r[4], c->r[14] };
    push_words(emu, c->r[13], w, 2);
    u16 slots[5], total = 0;
    for (uint32_t i = 0; i < 5; ++i) slots[i] = (u16) emu_read16(emu, st + 0x2A + 2 * i);
    u32 sum = RomBattleSumHitSlots(slots, &total);
    if (MUTATE(user)) total ^= 1;
    emu_write16(emu, st + 0x28, total);
    c->r[0] = sum;
    c->r[1] = 0;
    c->r[2] = slots[4];
    c->r[3] = st;
    c->cpsr = flags_cmp(c->cpsr, 1, 1);
    c->r[15] = w[1];
    return 80;
}

/* ---- batch 5: New Game+, save checksum, LZ77 ---- */

/* The New Game+ backup/restore block (0x08000EC0..0x080016F0) has no C in
 * decomp/src/modern, so it is not hooked. */

#define SAVE_IMAGE_LEN 0x73D2u

/* [sl+0x44] + 0x34 as an offset into the save image, or 0 if the C cannot take it. */
static uint32_t checksum_field(Emu* emu, const EmuCpu* c, uint32_t* progress) {
    *progress = emu_read32(emu, c->r[10] + 0x44);
    uint32_t off = *progress + 0x34u - 0x02000000u;
    if ((*progress & 3) || *progress < 0x02000000u || off + 4u > SAVE_IMAGE_LEN) return 0;
    return off;
}

static uint8_t checksum_version(const Emu* emu) {
    char code[16];
    emu_game_code(emu, code);
    return !strcmp(code, "AGB-B4BE");
}

/* 0x08048960 ComputeSaveChecksum (BM +8): r7 = progress (not saved); zeroes
 * +0x34, adds up 0x02000000..0x020073D1 from the end down, adds the version
 * key and stores. r0 = sum, r1 = 0x02000000, r2 = -1, r3 = byte 0; flags of
 * the adds. */
static int hle_compute_checksum(Emu* emu, EmuCpu* c, void* user) {
    uint32_t progress, off = checksum_field(emu, c, &progress);
    uint8_t* image = ram_ptr(emu, 0x02000000u, SAVE_IMAGE_LEN);
    if (!off || !image) return -1;
    uint8_t ver = checksum_version(emu);
    uint32_t sum = RomSramComputeSaveChecksum(image, off, ver);
    uint32_t key = RomSaveChecksumKey(ver);
    c->cpsr = flags_add(c->cpsr, sum - key, key);
    if (MUTATE(user)) sum ^= 1, image[off] ^= 1;
    c->r[0] = sum;
    c->r[1] = 0x02000000u;
    c->r[2] = 0xFFFFFFFFu;
    c->r[3] = image[0];
    c->r[7] = progress;
    c->r[15] = c->r[14];
    return HLE_CYCLES_CHECKSUM;
}

/* 0x0804898E VerifySaveChecksum (BM +8): push {r4-r7, lr}; leaves +0x34 zeroed.
 * r0 = 0 (match) or 1, r1-r3 as above; C and V from cmp r0, r6, N and Z from
 * the movs. */
static int hle_verify_checksum(Emu* emu, EmuCpu* c, void* user) {
    uint32_t progress, off = checksum_field(emu, c, &progress);
    uint8_t* image = ram_ptr(emu, 0x02000000u, SAVE_IMAGE_LEN);
    if (!off || !image) return -1;
    uint32_t sp = c->r[13];
    const uint32_t pushed[5] = { c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, pushed, 5);
    uint32_t stored = emu_read32(emu, progress + 0x34);
    uint8_t ver = checksum_version(emu);
    uint32_t bad = RomSramVerifySaveChecksum(image, off, ver);
    uint32_t sum = RomSaveChecksumKey(ver);
    for (uint32_t i = 0; i < SAVE_IMAGE_LEN; ++i) sum += image[i];  /* for the cmp's C and V */
    if (MUTATE(user)) bad ^= 1;
    c->cpsr = nz(flags_cmp(c->cpsr, sum, stored), bad);
    c->r[0] = bad;
    c->r[1] = 0x02000000u;
    c->r[2] = 0xFFFFFFFFu;
    c->r[3] = image[0];
    c->r[15] = c->r[14];
    return HLE_CYCLES_CHECKSUM;
}

/* 0x08111890 svc 0x12; bx lr (LZ77UnCompVram) and 0x08111894 svc 0x11; bx lr
 * (LZ77UnCompWram), BM +0x14. The port's BIOS is mGBA's HLE (bios.c _unLz77):
 * r0 = end of the source read, r1 = dst + size, r3 = 0; no flags. Its stall
 * loop runs as BIOS code, which pushes on the caller's and the SVC stack
 * (BIOS_SCRATCH in check mode). VRAM is written in halfwords: an odd last
 * byte is never stored.
 *
 * Declined: a bad type byte, a match reaching before dst or past the
 * size (the BIOS runs on), for VRAM a distance of 1 (it reads the halfword
 * still being built) or an odd dst, overlapping source and destination, a WRAM
 * unpack outside EWRAM/IWRAM, an ARM caller. */
#define LZ77_MAX_OUT 0x40000u

/* Length of the source stream, or 0 if the C cannot model it. *cost is the
 * cycles to charge: per literal, match and matched byte, fitted to the in-game
 * calls (asm entry to return, Red Sun). */
static uint32_t lz77_scan(Emu* emu, uint32_t src, uint32_t size, bool vram, uint32_t* cost) {
    uint32_t pos = 4, out = 0;
    while (out < size) {
        uint32_t flags = emu_read8(emu, src + pos++);
        for (int bit = 0; bit < 8 && out < size; ++bit, flags <<= 1) {
            if (!(flags & 0x80)) {
                ++pos, ++out;
                *cost += HLE_CYCLES_LZ77_LITERAL;
                continue;
            }
            uint32_t b1 = emu_read8(emu, src + pos), b2 = emu_read8(emu, src + pos + 1);
            uint32_t count = (b1 >> 4) + 3, disp = ((b1 & 0xF) << 8 | b2) + 1;
            if (disp > out || (vram && disp == 1) || out + count > size) return 0;
            pos += 2, out += count;
            *cost += HLE_CYCLES_LZ77_MATCH + HLE_CYCLES_LZ77_BYTE_X2 * count / 2;
        }
    }
    return pos;
}

static int lz77_call(Emu* emu, EmuCpu* c, void* user, bool vram) {
    static uint8_t in[LZ77_MAX_OUT + LZ77_MAX_OUT / 8 + 8], out[LZ77_MAX_OUT];
    uint32_t src = c->r[0], dst = c->r[1];
    bool rom = src >= 0x08000000u && src < 0x0A000000u;
    if ((src & 3) || !(c->r[14] & 1) || (!rom && !ram_span(emu, src, 4))) return -1;
    uint32_t header = emu_read32(emu, src), size = header >> 8;
    if ((header & 0xFF) != 0x10 || size > LZ77_MAX_OUT) return -1;  /* size 0 happens in the game */
    uint32_t cost = 0, used = lz77_scan(emu, src, size, vram, &cost);
    if (!used || !read_src(emu, src, used, in, sizeof in)) return -1;
    bool in_vram = vram && dst >= 0x06000000u && dst < 0x06018000u && size <= 0x06018000u - dst;
    uint8_t* host = in_vram ? NULL : ram_span(emu, dst, size);
    if ((!in_vram && !host && size) || (vram && (dst & 1))) return -1;
    if (!rom && src < dst + size && dst < src + used) return -1;  /* unpacking over itself */
    if (Lz77Decompress(in, used, out, size) != size) return -1;
    if (MUTATE(user) && size) out[0] ^= 1;
    uint32_t stored = vram ? size & ~1u : size;
    if (in_vram)
        for (uint32_t i = 0; i < stored; i += 2) emu_write16(emu, dst + i, (uint16_t) (out[i] | out[i + 1] << 8));
    else
        if (stored) memcpy(host, out, stored);
    c->r[0] = src + used;
    c->r[1] = dst + size;
    c->r[3] = 0;
    c->r[15] = c->r[14];
    return HLE_CYCLES_LZ77_BASE + (int) (vram ? cost + cost / 8 : cost);  /* VRAM: halfword reads and writes */
}

static int hle_lz77_vram(Emu* emu, EmuCpu* c, void* user) { return lz77_call(emu, c, user, true); }
static int hle_lz77_wram(Emu* emu, EmuCpu* c, void* user) { return lz77_call(emu, c, user, false); }

/* ---- table ---- */

typedef struct {
    const char* name;
    uint32_t addr;      /* Red Sun */
    uint32_t bm_delta;  /* Blue Moon = Red Sun + this */
    uint32_t first;     /* the function's first word (same in both ROMs) */
    EmuHleFn fn;
    uint32_t exits[4];  /* Red Sun addresses of the return instructions (pop {..pc} / mov pc, lr) */
    bool bios;          /* calls BIOS Div/Sqrt/ArcTan2: see BIOS_SCRATCH in check mode */
    bool required;      /* the smoke test's game runs must reach it (hle_required_list) */
} HleDef;

static const HleDef DEFS[] = {
    /* RNG and event flags (C-1, C-2 batch 1) */
    { "SeedRNG", 0x08001AF8u, 0, 0x4920481Fu, hle_seed_rng, { 0x08001AFEu }, false, true },
    { "GetRNG", 0x08001B00u, 0, 0x4F1FB580u, hle_get_rng, { 0x08001B14u }, false, true },
    { "GetPositiveSignedRNG", 0x08001B16u, 0, 0x4F1BB580u, hle_get_pos_rng, { 0x08001B2Eu }, false, true },
    { "GetSecondaryRNG", 0x08001B30u, 0, 0x4F16B580u, hle_get_rng2, { 0x08001B44u }, false, true },
    { "GetPositiveSignedSecondaryRNG", 0x08001B46u, 0, 0x4F11B580u, hle_get_pos_rng2, { 0x08001B5Eu }, false, true },
    { "GetTertiaryRNG", 0x08001B60u, 0, 0x4F0CB580u, hle_get_rng3, { 0x08001B74u }, false, false },
    { "TestEventFlag", 0x080250A0u, 4, 0x6C9B4653u, hle_test_event_flag, { 0x080250B4u }, false, true },
    { "SetEventFlag", 0x0802504Cu, 4, 0x6C9B4653u, hle_set_event_flag, { 0x08025062u }, false, true },
    { "ClearEventFlag", 0x08025068u, 4, 0x6C9B4653u, hle_clear_event_flag, { 0x0802507Eu }, false, true },
    { "ToggleEventFlag", 0x08025084u, 4, 0x6C9B4653u, hle_toggle_event_flag, { 0x0802509Au }, false, false },
    /* camera projection and cylinder collision (C-1, C-2 batch 1) */
    { "WorldToScreen_Ortho", 0x08003578u, 0, 0x4653B5F0u, hle_world_to_screen_ortho, { 0x080035D2u, 0x080035DAu }, false, true },
    { "WorldToScreen_Iso", 0x080035E0u, 0, 0x4644B5F0u, hle_world_to_screen_iso, { 0x0800363Cu, 0x08003648u }, false, false },
    { "CylinderCol_TestOverlap", 0x08003728u, 0, 0x2600B500u, hle_cylinder_test_overlap, { 0x08003754u, 0x0800376Au, 0x08003776u, 0x0800377Au }, false, true },
    { "CylinderCol_Push", 0x0800366Cu, 0, 0x2780B500u, hle_cylinder_push, { 0x08003690u, 0x080036ACu }, false, true },
    /* BCD digits, playthrough and game time, arrays, point tests (C-2 batch 1) */
    { "CountBcdDigits", 0x08000A94u, 0, 0x42002101u, hle_count_bcd_digits, { 0x08000AA8u }, false, true },
    { "CapIncrementGameTimeFrames", 0x08000C2Cu, 0, 0x6C5B4653u, hle_cap_increment_game_time, { 0x08000C3Eu }, false, true },
    { "GetPlaythrough", 0x08000C44u, 0, 0x6C5B4653u, hle_get_playthrough, { 0x08000C4Au }, false, true },
    { "GetPlaythroughTier", 0x08000C4Cu, 0, 0x6C5B4653u, hle_get_playthrough_tier, { 0x08000C58u }, false, false },
    { "IncPlaythrough", 0x08000C5Au, 0, 0x6C5B4653u, hle_inc_playthrough, { 0x08000C68u }, false, false },
    { "CompactByteArrayFF", 0x08000CD6u, 0, 0x1845B560u, hle_compact_bytes, { 0x08000CFAu }, false, false },
    { "CompactHalfwordArrayFFFF", 0x08000CFCu, 0, 0x184AB5E0u, hle_compact_halfwords, { 0x08000D22u }, false, false },
    { "IsPointInSquareRadius", 0x080017DEu, 0, 0x19001A80u, hle_point_in_square, { 0x080017F2u, 0x080017F6u }, false, false },
    { "IsPointInCircleRadius", 0x080017F8u, 0, 0x1AC91A80u, hle_point_in_circle, { 0x08001810u, 0x08001814u }, false, false },
    /* trig and trajectories (C-2 batch 2) */
    { "Atan2_8Bit", 0x08001760u, 0, 0x1402B500u, hle_atan2_8bit, { 0x0800176Cu }, true, false },
    { "VecToCardinalDir4", 0x0800176Eu, 0, 0x1C02B500u, hle_vec_to_dir4, { 0x08001782u }, true, false },
    { "PolarToCartesian", 0x080017A8u, 0, 0x4A050040u, hle_polar_to_cartesian, { 0x080017BCu }, false, false },
    { "CardinalDirToVec", 0x080017C8u, 0, 0x4200B500u, hle_cardinal_to_vec, { 0x080017D6u, 0x080017DCu }, false, false },
    { "CalcParabolaVzAndFrames", 0x08001834u, 0, 0x4224B520u, hle_parabola_vz_frames, { 0x08001844u, 0x08001860u, 0x080018ACu }, true, false },
    { "CalcParabolaVelFromVz", 0x080018AEu, 0, 0x6807B500u, hle_parabola_vel_from_vz, { 0x080018EAu }, true, false },
    { "CalcArcVelocityByApex", 0x080018ECu, 0, 0x4647B500u, hle_arc_by_apex, { 0x08001954u }, true, false },
    { "CalcArcVelocityByFrames", 0x08001956u, 0, 0xB458B570u, hle_arc_by_frames, { 0x080019A6u }, true, false },
    /* memory, BCD, lists and time (C-2 batch 3) */
    { "ZeroFillByWord", 0x08000938u, 0, 0x4A06B50Fu, hle_zero_fill_by_word, { 0x08000950u }, true, true },
    { "CopyBytes", 0x08000978u, 0, 0x5C833A01u, hle_copy_bytes, { 0x08000980u }, false, true },
    { "CopyWords", 0x08000994u, 0, 0x4B03B50Fu, hle_copy_words, { 0x080009A0u }, true, true },
    { "BcdConvert", 0x08000A38u, 0, 0x4914B590u, hle_bcd_convert, { 0x08000A64u }, false, false },
    { "ShuffleByteList_PrimaryRNG", 0x08000AAAu, 0, 0xB405B570u, hle_shuffle_bytes_1, { 0x08000ADCu }, true, false },
    { "ShuffleByteList_SecondaryRNG", 0x08000ADEu, 0, 0xB405B570u, hle_shuffle_bytes_2, { 0x08000B10u }, true, false },
    { "ShuffleHalfwordList_PrimaryRNG", 0x08000B12u, 0, 0xB405B570u, hle_shuffle_halves_1, { 0x08000B48u }, true, true },
    { "ShuffleHalfwordList_SecondaryRNG", 0x08000B4Au, 0, 0xB405B570u, hle_shuffle_halves_2, { 0x08000B80u }, true, true },
    { "PickRandomByte_PrimaryRNG", 0x08000B82u, 0, 0x1C07B580u, hle_pick_random_byte, { 0x08000B94u }, true, false },
    { "SortByteArrayAscending", 0x08000B96u, 0, 0x2902B550u, hle_sort_bytes, { 0x08000BBAu }, false, false },
    { "BcdTime", 0x08000BBCu, 0, 0x4918B590u, hle_bcd_time, { 0x08000BC6u, 0x08000BF8u }, false, false },
    { "FramesToHoursMinutesSeconds", 0x08000C6Au, 0, 0xB082B510u, hle_frames_to_hms, { 0x08000C92u }, true, false },
    { "WeightedRandomIndex", 0x08000CA0u, 0, 0xB403B5F0u, hle_weighted_random_index, { 0x08000CD4u }, true, true },
    /* sprite setters (C-2 batch 4) */
    { "SpriteObj_InitFromData", 0x080028C4u, 0, 0x61A83004u, hle_sprite_init, { 0x080028F0u }, false, true },
    { "SpriteObj_SetPaletteIndex", 0x08002DECu, 0, 0x091B78ABu, hle_sprite_set_palette, { 0x08002DF6u }, false, true },
    { "SpriteObj_GetPaletteIndex", 0x08002DF8u, 0, 0x091B7883u, hle_sprite_get_palette, { 0x08002E02u }, false, false },
    { "SpriteObj_SetAnimIndex", 0x08002E04u, 0, 0x091B78ABu, hle_sprite_set_anim, { 0x08002E0Eu }, false, false },
    { "SpriteObj_SetAnimIndex_Alt", 0x08002E10u, 0, 0x091B78ABu, hle_sprite_set_anim, { 0x08002E1Au }, false, true },
    { "SpriteObj_SetPaletteBankMax", 0x08002E1Cu, 0, 0xE7FF21F0u, hle_sprite_bank_max, { 0x08002E32u }, false, false },
    { "SpriteObj_SetPaletteBank", 0x08002E20u, 0, 0x091B78ABu, hle_sprite_bank, { 0x08002E32u }, false, false },
    { "SpriteObj_GetPaletteBank", 0x08002E34u, 0, 0x091B7883u, hle_sprite_get_bank, { 0x08002E42u }, false, false },
    { "SpriteObj_ClearPaletteBank", 0x08002E44u, 0, 0x091B78ABu, hle_sprite_clear_bank, { 0x08002E54u }, false, false },
    { "SpriteObj_GetAnimFrameStatus", 0x08002E56u, 0, 0x091B78ABu, hle_sprite_frame_status, { 0x08002E6Eu }, false, false },
    { "SpriteObj_SetPriority", 0x08002E80u, 0, 0x091B78ABu, hle_sprite_priority, { 0x08002E94u }, false, true },
    { "SpriteObj_PauseAnim", 0x08002E96u, 0, 0x091B78ABu, hle_sprite_pause, { 0x08002EAAu }, false, true },
    { "SpriteObj_ResumeAnim", 0x08002EACu, 0, 0x091B78ABu, hle_sprite_resume, { 0x08002EC0u }, false, false },
    { "SpriteObj_SetFlashColor", 0x08002F22u, 0, 0x091B78ABu, hle_sprite_set_flash, { 0x08002F2Cu }, false, false },
    { "SpriteObj_GetFlashColor", 0x08002F2Eu, 0, 0x091B7883u, hle_sprite_get_flash, { 0x08002F38u }, false, false },
    { "SpriteObj_ClearFlashColor", 0x08002F3Au, 0, 0x091B78ABu, hle_sprite_clear_flash, { 0x08002F46u }, false, true },
    { "SpriteObj_SetMosaicHV", 0x08002F48u, 0, 0x43080109u, hle_sprite_mosaic_hv, { 0x08002F7Cu, 0x08002F8Eu }, false, true },
    { "SpriteObj_EnableMosaic", 0x08002F54u, 0, 0xD0124212u, hle_sprite_mosaic_on, { 0x08002F7Cu, 0x08002F8Eu }, false, false },
    { "SpriteObj_DisableMosaic", 0x08002F7Eu, 0, 0x091B78ABu, hle_sprite_mosaic_off, { 0x08002F8Eu }, false, false },
    { "SpriteObj_GetMosaic", 0x08002F90u, 0, 0x091B7883u, hle_sprite_get_mosaic, { 0x08002FAAu }, false, false },
    { "SpriteObj_SetFlip", 0x08002FAEu, 0, 0x091B78ABu, hle_sprite_set_flip, { 0x08002FCEu }, false, true },
    { "SpriteObj_GetFlip", 0x08002FD0u, 0, 0x091B7883u, hle_sprite_get_flip, { 0x08002FE0u }, false, false },
    { "SpriteObj_SetSubOamBit", 0x08003010u, 0, 0x091B78ABu, hle_sprite_suboam_set, { 0x08003024u }, false, false },
    { "SpriteObj_ClearSubOamBit", 0x08003026u, 0, 0x091B78ABu, hle_sprite_suboam_clear, { 0x0800303Au }, false, false },
    { "SpriteObj_SetPaletteBankIdx", 0x0800309Cu, 0, 0x091B78ABu, hle_sprite_bank_idx, { 0x080030B0u }, false, false },
    /* object list, spawns and sprite cache (C-2 batch 6) */
    { "ObjectList_Init", 0x0800312Cu, 0, 0x49064805u, hle_objlist_init, { 0x0800313Eu }, false, true },
    { "ObjectList_InsertAfterCurrent", 0x0800337Cu, 0, 0x2010B500u, hle_objlist_after, { 0x0800339Eu }, false, true },
    { "ObjectList_InsertTail", 0x080033A4u, 0, 0x1A282010u, hle_objlist_tail, { 0x080033B4u }, false, true },
    { "ObjectList_InsertHead", 0x080033BCu, 0, 0x1A282010u, hle_objlist_head, { 0x080033CCu }, false, false },
    { "Object_Delete", 0x080033D4u, 0, 0x2100B520u, hle_object_delete, { 0x08003404u }, false, true },
    { "ObjectSpawn_Common", 0x08003210u, 0, 0xB081B5D0u, hle_spawn_common, { 0x08003262u }, true, true },
    { "ObjectSpawn_1", 0x080032B8u, 0, 0xB085B580u, hle_spawn_1, { 0x080032D2u }, true, true },
    { "ObjectSpawn_1_Last", 0x080032D4u, 0, 0xB085B580u, hle_spawn_1_last, { 0x080032EEu }, true, false },
    { "ObjectSpawn_3", 0x080032F0u, 0, 0xB085B580u, hle_spawn_3, { 0x0800330Au }, true, false },
    { "ObjectSpawn_3_Last", 0x0800330Cu, 0, 0xB085B580u, hle_spawn_3_last, { 0x08003326u }, true, false },
    { "ObjectSpawn_3_First", 0x08003328u, 0, 0xB085B580u, hle_spawn_3_first, { 0x08003342u }, true, false },
    { "ObjectSpawn_4", 0x08003344u, 0, 0xB085B580u, hle_spawn_4, { 0x0800335Eu }, true, true },
    { "ObjectSpawn_1_Last2", 0x08003360u, 0, 0xB085B580u, hle_spawn_1_last2, { 0x0800337Au }, true, false },
    { "SpriteCache_Init", 0x08002A18u, 0, 0x4D97B520u, hle_cache_init, { 0x08002A48u }, true, true },
    { "SpriteCache_Lookup", 0x08002ACAu, 0, 0x4D6AB520u, hle_cache_lookup, { 0x08002AE0u, 0x08002AEAu }, false, true },
    { "SpriteCache_ClearNextSlot", 0x08002C54u, 0, 0x782BB5FFu, hle_cache_clear_next, { 0x08002C70u }, false, false },
    { "SpriteCache_Stub", 0x08002C72u, 0, 0xBD20B520u, hle_cache_stub, { 0x08002C74u }, false, false },
    /* camera shake, appear bits, BG tiles and scroll (C-4 batch 1) */
    { "CameraShake", 0x08025FE0u, 4, 0x4650B500u, hle_camera_shake_step, { 0x0802604Au, 0x0802605Cu }, false, true },
    { "CameraShakeSet", 0x0802608Cu, 4, 0x68D24652u, hle_camera_shake_set, { 0x08026094u }, false, false },
    { "AppearBits_Set", 0x080019A8u, 0, 0x69894651u, hle_appear_set, { 0x080019B2u }, false, true },
    { "AppearBits_Clear", 0x080019B4u, 0, 0x69894651u, hle_appear_clear, { 0x080019BEu }, false, false },
    { "AppearBits_Get", 0x080019C0u, 0, 0x69804650u, hle_appear_get, { 0x080019C6u }, false, true },
    { "AppearBits_Write", 0x080019C8u, 0, 0x69894651u, hle_appear_write, { 0x080019CEu }, false, true },
    { "ClearBlendRegs", 0x08001D80u, 0, 0x4652B500u, hle_blend_regs_clear, { 0x08001D8Cu }, true, true },
    { "SetBgTileEntry", 0x08001DE8u, 0, 0x01890040u, hle_set_bg_tile, { 0x08001DFAu }, false, true },
    { "WriteBgTileRowWrap", 0x08001E34u, 0, 0x4656B5C0u, hle_bg_tile_row, { 0x08001E56u }, false, false },
    { "WriteBgTileColWrap", 0x08001E58u, 0, 0x4656B5C0u, hle_bg_tile_col, { 0x08001E7Au }, false, false },
    { "BgScroll_Bg1DiagLeftUp", 0x08001ED2u, 0, 0x680A4937u, hle_bg1_diag, { 0x08001EECu }, false, true },
    { "BgScroll_Bg3DiagLeftUp", 0x08001EEEu, 0, 0x680A4930u, hle_bg3_diag, { 0x08001F08u }, false, true },
    { "BgScroll_Bg3Up", 0x08001F0Au, 0, 0x680B4929u, hle_bg3_up, { 0x08001F1Au }, false, false },
    { "BgScroll_Bg1Up", 0x08001F1Cu, 0, 0x680B4924u, hle_bg1_up, { 0x08001F2Cu }, false, false },
    { "BgScroll_Bg1Down", 0x08001F2Eu, 0, 0x680A4920u, hle_bg1_down, { 0x08001F3Eu }, false, false },
    { "BgScroll_Bg3Down", 0x08001F40u, 0, 0x680A491Bu, hle_bg3_down, { 0x08001F50u }, false, false },
    { "BgScroll_Bg1Right", 0x08001F52u, 0, 0x680A4917u, hle_bg1_right, { 0x08001F62u }, false, false },
    { "BgScroll_Bg1Left", 0x08001F64u, 0, 0x680A4912u, hle_bg1_left, { 0x08001F74u }, false, false },
    { "BgScroll_Bg3Left", 0x08001F76u, 0, 0x680A490Eu, hle_bg3_left, { 0x08001F86u }, false, false },
    { "BgScroll_Bg1AccelLeft", 0x08001F88u, 0, 0x680A4909u, hle_bg1_accel, { 0x08001FACu }, false, false },
    /* battle panels, state and actors (C-3 batch 1) */
    { "BattleLoadFieldLayout", 0x080091BCu, 0, 0x1C07B5B0u, hle_load_field_layout, { 0x080091EAu }, false, true },
    { "PanelSnapshotTypesOwners", 0x08009A38u, 0, 0x2400B520u, hle_panel_snapshot, { 0x08009A52u }, false, false },
    { "PanelGetFlags", 0x08009A86u, 0, 0xF000B500u, hle_panel_get_flags, { 0x08009A92u, 0x08009A96u }, false, false },
    { "PanelGetPtrCall", 0x08009ABCu, 0, 0x4A02B500u, hle_panel_get_ptr_call, { 0x08009AC4u }, false, true },
    { "PanelHighlight", 0x08009DA0u, 0, 0x1C02B500u, hle_panel_highlight, { 0x08009DBCu }, false, false },
    { "AreaArmColStealTimer", 0x08009E22u, 0, 0x49020080u, hle_area_arm_steal_timer, { 0x08009E2Cu }, false, false },
    { "PanelInBounds", 0x08009E98u, 0, 0x28063801u, hle_panel_in_bounds, { 0x08009EA6u, 0x08009EAAu }, false, true },
    { "PanelMatchesMasks", 0x08009EACu, 0, 0x1C14B530u, hle_panel_matches, { 0x08009EC6u, 0x08009ECAu }, false, false },
    { "PanelIsFloor", 0x08009ED8u, 0, 0xF7FFB500u, hle_panel_is_floor, { 0x08009EE2u }, false, false },
    { "PanelCountByTypeOwner", 0x08009F40u, 0, 0xB085B500u, hle_panel_count, { 0x08009F8Eu }, false, false },
    { "PanelCountNotTypeByOwner", 0x08009F90u, 0, 0x1C02B5D0u, hle_panel_count_not, { 0x08009FC0u }, false, false },
    { "PanelCollectMatching", 0x0800A000u, 0, 0x2600B550u, hle_panel_collect, { 0x0800A02Eu }, false, false },
    { "PanelFindFrontmostInRow", 0x0800A1AEu, 0, 0xB40FB530u, hle_panel_frontmost, { 0x0800A1E2u }, false, false },
    { "PanelUpdateFlags", 0x0800A368u, 0, 0x1C04B5F0u, hle_panel_update_flags, { 0x0800A3A0u }, false, true },
    { "PanelGetPtr", 0x0800A3D8u, 0, 0x2B061E43u, hle_panel_get_ptr, { 0x0800A3EEu, 0x0800A3F2u }, false, true },
    { "BattleFlagsSet", 0x08007A74u, 0, 0x69894651u, hle_battle_flags_set, { 0x08007A7Eu }, false, false },
    { "BattleFlagsClear", 0x08007A80u, 0, 0x69894651u, hle_battle_flags_clear, { 0x08007A8Au }, false, false },
    { "BattleFlagsGet", 0x08007A8Cu, 0, 0x69894651u, hle_battle_flags_get, { 0x08007A92u }, false, true },
    { "BattleIsTimeStop", 0x08007948u, 0, 0xF000B500u, hle_battle_is_time_stop, { 0x08007952u }, false, true },
    { "BattleInputClear", 0x08007954u, 0, 0x21004809u, hle_battle_input_clear, { 0x08007962u }, false, true },
    { "BattleInputUpdate", 0x08007964u, 0, 0x4B0500C0u, hle_battle_input_update, { 0x0800797Au }, false, true },
    { "BattleIsNotFightingMode8", 0x08007C00u, 0, 0x2001B500u, hle_battle_not_fighting_mode8, { 0x08007C18u }, false, true },
    { "BattleQueueIsHead", 0x08007F04u, 0, 0x69804650u, hle_battle_queue_is_head, { 0x08007F1Au }, false, true },
    { "BattleQueueEnter", 0x08007F1Cu, 0, 0x4657B580u, hle_battle_queue_enter, { 0x08007F40u, 0x08007F44u }, false, true },
    { "BattleQueueLeave", 0x08007F46u, 0, 0x4653B500u, hle_battle_queue_leave, { 0x08007F68u }, false, true },
    { "BattleWorldToPanel", 0x0800AB20u, 0, 0x1C0EB560u, hle_world_to_panel, { 0x0800AB3Cu }, true, false },
    { "BattlePanelToWorld", 0x0800AB3Eu, 0, 0x06002228u, hle_panel_to_world, { 0x0800AB5Au }, false, true },
    { "BattleSideFacingDir", 0x0800AB8Au, 0, 0x38010040u, hle_side_facing_dir, { 0x0800AB90u }, false, true },
    { "BattleActorSubHP", 0x0800AB92u, 0, 0x1A098CA9u, hle_actor_sub_hp, { 0x0800AB9Cu }, false, true },
    { "BattleActorAddHP", 0x0800ABBAu, 0, 0x18098CA9u, hle_actor_add_hp, { 0x0800ABC8u }, false, false },
    { "BattleSumHitSlots", 0x0800AC20u, 0, 0x6D6BB510u, hle_sum_hit_slots, { 0x0800AC38u }, false, false },
    /* save checksum and LZ77 (C-2 batch 5) */
    { "ComputeSaveChecksum", 0x08048960u, 8, 0x6C7F4657u, hle_compute_checksum, { 0x0804897Au }, false, false },
    { "VerifySaveChecksum", 0x0804898Eu, 8, 0x4657B5F0u, hle_verify_checksum, { 0x080489B0u, 0x080489B4u }, false, true },
    { "LZ77UnCompVram", 0x08111890u, 0x14, 0x4770DF12u, hle_lz77_vram, { 0x08111892u }, true, true },
    { "LZ77UnCompWram", 0x08111894u, 0x14, 0x4770DF11u, hle_lz77_wram, { 0x08111896u }, true, true },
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
 * pop {.., pc}, mov pc, lr or bx lr). Returns its shift, or -1 with a message. */
static int64_t def_locate(Emu* emu, int i) {
    const HleDef* d = &DEFS[i];
    int64_t delta = rom_delta(emu, d);
    if (delta < 0) {
        fprintf(stderr, "hle: not a US BN4 ROM: no hooks\n");
        return -1;
    }
    uint32_t a = d->addr + (uint32_t) delta;
    /* two halfwords: a function may start on a halfword boundary, and the bus reads words aligned */
    if ((emu_read16(emu, a) | emu_read16(emu, a + 2) << 16) != d->first) {
        fprintf(stderr, "hle: %s: %08X does not start the expected code (ROM changed?)\n", d->name, (unsigned) a);
        return -1;
    }
    for (int e = 0; e < 4 && d->exits[e]; ++e) {
        uint16_t op = (uint16_t) emu_read16(emu, d->exits[e] + (uint32_t) delta);
        if ((op & 0xFF00) != 0xBD00 && op != 0x46F7 && op != 0x4770) {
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

/* Hooks left out of the run-mode "all" list. --hle check all and the fuzz still
 * prove them, and they can be run by name. Their cycle charge is a fit, not
 * mGBA's per-access LZ77 cost (ext/mgba/src/gba/bios.c _unLz77, wait states per
 * load and store), so --diff on the RS walk diverges for good with them on
 * (docs/tests/hle-c2.md, "Merge of batches 5, 6, C-3 and C-4 batch 1"). */
static bool run_selected(const char* list, const char* name) {
    if (!strcmp(list, "all") && (!strcmp(name, "LZ77UnCompWram") || !strcmp(name, "LZ77UnCompVram"))) return false;
    return in_list(list, name);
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
    static int64_t deltas[N_DEFS];
    for (int i = 0; i < N_DEFS; ++i)  /* locate all before patching any, as in hle_check_install */
        if (run_selected(list, DEFS[i].name) && (deltas[i] = def_locate(emu, i)) < 0) return -1;
    for (int i = 0; i < N_DEFS; ++i) {
        g_installed[slot].id[i] = -1;
        if (!run_selected(list, DEFS[i].name)) continue;
        void* user = (mutate && !strcmp(mutate, DEFS[i].name)) ? (void*) emu : NULL;
        int64_t delta = deltas[i];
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

const char* hle_required_list(void) {
    static char buf[4096];
    if (!buf[0])
        for (int i = 0; i < N_DEFS; ++i)
            if (DEFS[i].required) {
                if (buf[0]) strcat(buf, ",");
                strcat(buf, DEFS[i].name);
            }
    return buf;
}

const char* hle_list(void) {
    static char buf[8192];
    if (!buf[0]) {
        for (int i = 0; i < N_DEFS; ++i) {
            if (i) strncat(buf, ",", sizeof buf - strlen(buf) - 1);
            strncat(buf, DEFS[i].name, sizeof buf - strlen(buf) - 1);
        }
    }
    return buf;
}

/* ---- --hle-probe: measure what the asm costs (cycles from entry to its return
 * instruction), with probes that run the original code. ---- */

#define PROBE_BUCKETS 512
typedef struct {
    const Emu* emu;
    int def;
    uint64_t entered;
    int64_t delta;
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

/* One hook per return address: a tail call (b sub_08002E20) or a shared tail
 * (EnableMosaic -> DisableMosaic) ends two calls at one instruction, so every
 * pending probe or check whose exit is this pc ends here, innermost first. */
static bool exit_add(Emu* emu, uint32_t* seen, int* n_seen, uint32_t addr, EmuHleFn fn) {
    for (int i = 0; i < *n_seen; ++i)
        if (seen[i] == addr) return true;
    if (emu_hle_add(emu, addr, fn, (void*) (uintptr_t) addr) < 0) return false;
    seen[(*n_seen)++] = addr;
    return true;
}

static int probe_exit_at(Emu* emu, EmuCpu* c, void* user) {
    uint32_t pc = (uint32_t) (uintptr_t) user;
    for (int i = 0; i < N_DEFS; ++i) {
        Probe* p = &g_probes[i];
        if (!p->pending) continue;
        for (int e = 0; e < 4 && DEFS[i].exits[e]; ++e)
            if (DEFS[i].exits[e] + (uint32_t) p->delta == pc) probe_exit(emu, c, p);
    }
    return -1;
}

int hle_probe_install(Emu* emu) {
    static uint32_t seen[N_DEFS * 4];
    int n_seen = 0;
    for (int i = 0; i < N_DEFS; ++i) {
        Probe* p = &g_probes[i];
        memset(p, 0, sizeof *p);
        p->emu = emu;
        p->def = i;
        p->delta = def_locate(emu, i);
        if (p->delta < 0) return -1;
    }
    for (int i = 0; i < N_DEFS; ++i) {  /* patch after locating, as in hle_check_install */
        Probe* p = &g_probes[i];
        uint32_t delta = (uint32_t) p->delta;
        if (emu_hle_add(emu, DEFS[i].addr + delta, probe_entry, p) < 0) return -1;
        for (int e = 0; e < 4 && DEFS[i].exits[e]; ++e)
            if (!exit_add(emu, seen, &n_seen, DEFS[i].exits[e] + delta, probe_exit_at)) return -1;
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

#define FUZZ_TRAP 0x08000000u  /* the return address of --hle-fuzz calls (never executed) */
#define EW_SIZE 0x40000u
#define IW_SIZE 0x8000u
#define CHECK_MAX_WRITES 1024
#define CHECK_MAX_WRITES_LZ77 0x40000  /* an unpack's whole output is logged */
#define VRAM_SIZE 0x18000u
#define CHECK_DEPTH 4  /* nested checked calls (a hooked function calling another) */

typedef struct {
    int def;
    bool pending, skip;
    EmuCpu pred;
    uint32_t n_writes, max_writes;
    uint32_t* w_addr;
    uint8_t* w_val;
    uint64_t calls, ok, bad, declined, irq;
    char first_bad[256];
    uint16_t exit_op[4];
    uint32_t delta;  /* this ROM's address shift */
    bool mutate;     /* --hle-mutate: the C result is deliberately broken */
    int level;       /* its snapshot while pending (nesting depth at entry) */
    uint32_t entry_sp, entry_lr;
    uint8_t* snap_vram;  /* an unpack's own VRAM snapshot, else NULL */
} Check;

/* An interrupt between entry and return pushes its frame on the IRQ stack
 * (below 0x03007BA0, crt0), so a change there marks the call as split. For
 * those, registers and NZCV are still compared (the handler restores them)
 * and every byte the C wrote must be present, but RAM the handler itself
 * wrote is not held against the C. */
#define BIOS_SCRATCH_DEAD 0x80u
#define BIOS_SVC_STACK_LO 0x7F00u  /* IWRAM offset; crt0 puts the SVC stack below 0x03007FE0 */
#define IRQ_STACK_LO 0x7A00u
#define IRQ_STACK_HI 0x7BA0u
static Check g_checks[N_DEFS];
/* One RAM snapshot per nesting level: VecToCardinalDir4's asm calls the
 * hooked Atan2_8Bit, whose check must not overwrite the outer snapshot. */
static uint8_t* g_snap_ew[CHECK_DEPTH];
static uint8_t* g_snap_iw[CHECK_DEPTH];
static int g_depth;
static FILE* g_check_log;
static bool def_unpacks(int i) { return DEFS[i].fn == hle_lz77_vram || DEFS[i].fn == hle_lz77_wram; }

/* Host pointer to a logged address's region, and the offset in it. */
static uint8_t* region_of(uint32_t a, uint8_t* ew, uint8_t* iw, uint8_t* vr) {
    if (a >= 0x06000000u) return vr + (a - 0x06000000u);
    if (a >= 0x03000000u) return iw + (a - 0x03000000u);
    return ew + (a - 0x02000000u);
}
static EmuCpu g_ctx;  /* the last real call's registers: a valid sp and sl for --hle-fuzz */
static bool g_have_ctx;
static bool g_fuzzing;  /* set during hle_check_fuzz: nested calls must not move g_ctx */

static int check_entry(Emu* emu, EmuCpu* c, void* user) {
    Check* k = user;
    size_t ews = 0, iws = 0;
    uint8_t* ew = emu_mem_ptr(emu, EMU_MEM_EWRAM, &ews);
    uint8_t* iw = emu_mem_ptr(emu, EMU_MEM_IWRAM, &iws);
    size_t vrs = 0;
    uint8_t* vr = emu_mem_ptr(emu, EMU_MEM_VRAM, &vrs);
    bool unpacks = k->snap_vram != NULL;
    /* CopyBytes loops back to its first instruction: that is the asm's loop, not a call */
    if (k->pending && c->r[13] == k->entry_sp && c->r[14] == k->entry_lr) return -1;
    ++k->calls;
    if (k->pending || g_depth >= CHECK_DEPTH) {  /* recursion, or nested too deep: let it run unchecked */
        ++k->declined;
        return -1;
    }
    uint8_t* g_pre_ew = g_snap_ew[g_depth];
    uint8_t* g_pre_iw = g_snap_iw[g_depth];
    if (!g_fuzzing) g_ctx = *c, g_have_ctx = true;
    memcpy(g_pre_ew, ew, EW_SIZE);
    memcpy(g_pre_iw, iw, IW_SIZE);
    if (unpacks) memcpy(k->snap_vram, vr, VRAM_SIZE);
    k->pred = *c;
    k->entry_sp = c->r[13], k->entry_lr = c->r[14];
    int cyc = DEFS[k->def].fn(emu, &k->pred, k->mutate ? (void*) emu : NULL);
    k->skip = cyc < 0;
    k->n_writes = 0;
    bool overflow = false;
    /* An unpack's output [dst, dst + size) is logged whole, so that a call split
     * by an interrupt still has every output byte compared. */
    uint32_t out_lo = unpacks && !k->skip ? c->r[1] : 0, out_hi = unpacks && !k->skip ? k->pred.r[1] : 0;
    const struct { uint32_t base, size; uint8_t *cur, *pre; } regions[3] = {
        { 0x02000000u, EW_SIZE, ew, g_pre_ew },
        { 0x03000000u, IW_SIZE, iw, g_pre_iw },
        { 0x06000000u, unpacks ? VRAM_SIZE : 0, vr, k->snap_vram },
    };
    for (int g = 0; g < 3; ++g) {
        for (uint32_t at = 0; at < regions[g].size; at += 64) {  /* all sizes are multiples of 64 */
            uint32_t a = regions[g].base + at;
            if (!(a < out_hi && a + 64 > out_lo) && !memcmp(regions[g].cur + at, regions[g].pre + at, 64)) continue;
            for (uint32_t i = 0; i < 64; ++i, ++a) {
                uint8_t* cur = &regions[g].cur[at + i];
                uint8_t pre = regions[g].pre[at + i];
                if (*cur == pre && !(a >= out_lo && a < out_hi)) continue;
                if (k->n_writes < k->max_writes) {
                    k->w_addr[k->n_writes] = a;
                    k->w_val[k->n_writes] = *cur;
                    ++k->n_writes;
                } else {
                    overflow = true;
                }
                *cur = pre;  /* undo: the asm runs from the same state */
            }
        }
    }
    if (overflow) k->skip = true;
    if (k->skip) ++k->declined;
    k->pending = !k->skip;
    if (k->pending) k->level = g_depth++;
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
    g_depth = k->level;
    uint8_t* g_pre_ew = g_snap_ew[k->level];
    uint8_t* g_pre_iw = g_snap_iw[k->level];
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
    } else if (op == 0x46F7 || op == 0x4770) {  /* mov pc, lr; bx lr */
        after.r[15] = c->r[14];
    } else {
        return -1;
    }
    size_t ews = 0, iws = 0, vrs = 0;
    uint8_t* ew = emu_mem_ptr(emu, EMU_MEM_EWRAM, &ews);
    uint8_t* iw = emu_mem_ptr(emu, EMU_MEM_IWRAM, &iws);
    uint8_t* vr = emu_mem_ptr(emu, EMU_MEM_VRAM, &vrs);
    bool split = memcmp(iw + IRQ_STACK_LO, g_pre_iw + IRQ_STACK_LO, IRQ_STACK_HI - IRQ_STACK_LO) != 0;
    if (split) ++k->irq;
    uint64_t bad0 = k->bad;
    for (int r = 0; r < 15; ++r)
        if (after.r[r] != k->pred.r[r]) check_fail(k, "r%u", (uint32_t) r, k->pred.r[r], after.r[r]);
    if ((after.r[15] & ~1u) != (k->pred.r[15] & ~1u)) check_fail(k, "pc%u", 0, k->pred.r[15], after.r[15]);
    if ((after.cpsr ^ k->pred.cpsr) & 0xF0000000u) check_fail(k, "nzcv%u", 0, k->pred.cpsr >> 28, after.cpsr >> 28);
    /* expected RAM = pre-state + predicted writes */
    for (uint32_t w = 0; w < k->n_writes; ++w)
        *region_of(k->w_addr[w], g_pre_ew, g_pre_iw, k->snap_vram) = k->w_val[w];
    int ram_bad = 0;
    if (split) {
        for (uint32_t w = 0; w < k->n_writes && ram_bad < 4; ++w) {
            uint32_t a = k->w_addr[w];
            uint8_t got = *region_of(a, ew, iw, vr);
            if (got != k->w_val[w]) check_fail(k, "ram %08X", a, k->w_val[w], got), ++ram_bad;
        }
        if (k->bad == bad0) ++k->ok;
        return -1;
    }
    for (uint32_t i = 0; i < EW_SIZE && ram_bad < 4; ++i)
        if (ew[i] != g_pre_ew[i]) check_fail(k, "ram %08X", 0x02000000u + i, g_pre_ew[i], ew[i]), ++ram_bad;
    if (k->snap_vram)
        for (uint32_t i = 0; i < VRAM_SIZE && ram_bad < 4; ++i)
            if (vr[i] != k->snap_vram[i]) check_fail(k, "vram %08X", 0x06000000u + i, k->snap_vram[i], vr[i]), ++ram_bad;
    /* BIOS_SCRATCH: mGBA's HLE BIOS burns a SWI's stall in BIOS code that pushes
     * {r2, lr} on the caller's stack and {spsr, r11, r12, lr} on the SVC stack
     * (ext/mgba/src/gba/hle-bios.s). For functions that call the BIOS, writes
     * the C did not predict are allowed there: in the 128 B of dead stack below
     * the entry sp, and on the SVC stack. Predicted writes must still be present. */
    uint32_t scratch_lo = 0, scratch_hi = 0;
    uint8_t predicted[BIOS_SCRATCH_DEAD] = { 0 };
    if (DEFS[k->def].bios) {
        scratch_hi = k->entry_sp - 0x03000000u;
        scratch_lo = scratch_hi - BIOS_SCRATCH_DEAD;
        for (uint32_t w = 0; w < k->n_writes; ++w) {
            uint32_t a = k->w_addr[w] - 0x03000000u;
            if (a >= scratch_lo && a < scratch_hi) predicted[a - scratch_lo] = 1;
        }
    }
    for (uint32_t i = 0; i < IW_SIZE && ram_bad < 4; ++i) {
        if (iw[i] == g_pre_iw[i]) continue;
        if (DEFS[k->def].bios && ((i >= scratch_lo && i < scratch_hi && !predicted[i - scratch_lo]) || i >= BIOS_SVC_STACK_LO))
            continue;
        check_fail(k, "ram %08X", 0x03000000u + i, g_pre_iw[i], iw[i]), ++ram_bad;
    }
    if (k->bad == bad0) ++k->ok;
    else if (g_check_log)
        fprintf(g_check_log, "%s call=%llu: entry sp=%08X lr=%08X, at return sp=%08X\n", DEFS[k->def].name,
                (unsigned long long) k->calls, (unsigned) k->entry_sp, (unsigned) k->entry_lr, (unsigned) c->r[13]);
    return -1;
}

static int check_exit_at(Emu* emu, EmuCpu* c, void* user) {
    uint32_t pc = (uint32_t) (uintptr_t) user;
    for (;;) {  /* innermost first: check_exit restores g_depth to the call's level */
        Check* best = NULL;
        for (int i = 0; i < N_DEFS; ++i) {
            Check* k = &g_checks[i];
            if (k->def < 0 || !k->pending || (best && k->level < best->level)) continue;
            for (int e = 0; e < 4 && DEFS[i].exits[e]; ++e)
                if (DEFS[i].exits[e] + k->delta == pc) best = k;
        }
        if (!best) return -1;
        check_exit(emu, c, best);
    }
}

int hle_check_install(Emu* emu, const char* list, const char* mutate, FILE* log) {
    static uint32_t seen[N_DEFS * 4];
    int n_seen = 0;
    for (int l = 0; l < CHECK_DEPTH; ++l) {
        if (!g_snap_ew[l]) g_snap_ew[l] = malloc(EW_SIZE), g_snap_iw[l] = malloc(IW_SIZE);
        if (!g_snap_ew[l] || !g_snap_iw[l]) return -1;
    }
    g_depth = 0;
    g_check_log = log;
    int n = 0;
    for (int i = 0; i < N_DEFS; ++i) {
        Check* k = &g_checks[i];
        free(k->w_addr), free(k->w_val), free(k->snap_vram);
        memset(k, 0, sizeof *k);
        k->def = i;
        k->max_writes = def_unpacks(i) ? CHECK_MAX_WRITES_LZ77 : CHECK_MAX_WRITES;
        k->w_addr = malloc(k->max_writes * sizeof *k->w_addr);
        k->w_val = malloc(k->max_writes);
        if (!k->w_addr || !k->w_val) return -1;
        if (def_unpacks(i) && !(k->snap_vram = malloc(VRAM_SIZE))) return -1;
        if (!in_list(list, DEFS[i].name)) { k->def = -1; continue; }
        int64_t delta = def_locate(emu, i);
        if (delta < 0) return -1;
        k->delta = (uint32_t) delta;
        k->mutate = mutate && !strcmp(mutate, DEFS[i].name);
        for (int e = 0; e < 4 && DEFS[i].exits[e]; ++e)
            k->exit_op[e] = (uint16_t) emu_read16(emu, DEFS[i].exits[e] + k->delta);
        ++n;
    }
    /* patch only after every function was located: exits can be shared, and a
     * BKPT already written over one would fail the next function's check */
    for (int i = 0; i < N_DEFS; ++i) {
        Check* k = &g_checks[i];
        if (k->def < 0) continue;
        if (emu_hle_add(emu, DEFS[i].addr + k->delta, check_entry, k) < 0) return -1;
        for (int e = 0; e < 4 && DEFS[i].exits[e]; ++e)
            if (!exit_add(emu, seen, &n_seen, DEFS[i].exits[e] + k->delta, check_exit_at)) return -1;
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

/* ---- --hle-fuzz: synthetic calls after the run ----
 * Calls every checked function n times straight from the CPU (emu_call),
 * with random arguments and RAM inputs set up per function, so the check
 * hooks above compare the C with the asm on inputs the run never reached
 * (IncPlaythrough, the iso camera, ...). The game state is lost after this. */
#define FUZZ_SCRATCH 0x0203F000u

static uint32_t g_fuzz_rng;
static uint32_t frand(void) {
    uint32_t x = g_fuzz_rng;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    return g_fuzz_rng = x;
}
/* small signed value in [-span, span] */
static uint32_t fsmall(uint32_t span) { return (uint32_t) ((int32_t) (frand() % (2 * span + 1)) - (int32_t) span); }

static void fuzz_cyl(Emu* emu, uint32_t p) {
    emu_write16(emu, p, (uint16_t) fsmall(64));
    emu_write16(emu, p + 2, (uint16_t) fsmall(64));
    emu_write16(emu, p + 4, (uint16_t) fsmall(64));
    emu_write8(emu, p + 6, (uint8_t) (frand() % 48));
    emu_write8(emu, p + 7, (uint8_t) (frand() % 48));
}

/* C-2 batch 6: a valid list head -> nodes 0..m-1 -> tail at 0x0203DC00 (0x40
 * apart), a current object, and the inputs of one list or spawn function. */
#define FUZZ_OBJ_NODES 0x0203DC00u
#define FUZZ_OBJ_PARAMS 0x0203DF00u
static void fuzz_objlist(Emu* emu, const char* n, EmuCpu* c) {
    uint32_t m = frand() % 5;
    uint32_t prev = ROM_OBJLIST_HEAD_ADDR;
    for (uint32_t k = 0; k < 0x300; k += 4) emu_write32(emu, FUZZ_OBJ_NODES + k, frand());
    emu_write32(emu, ROM_OBJLIST_HEAD_ADDR, 0);
    for (uint32_t i = 0; i < m; ++i) {
        uint32_t node = FUZZ_OBJ_NODES + 0x40 * i;
        emu_write32(emu, prev + 4, node);
        emu_write32(emu, node, prev);
        prev = node;
    }
    emu_write32(emu, prev + 4, ROM_OBJLIST_TAIL_ADDR);
    emu_write32(emu, ROM_OBJLIST_TAIL_ADDR, prev);
    emu_write32(emu, ROM_OBJLIST_TAIL_ADDR + 4, 0);
    uint32_t added = FUZZ_OBJ_NODES + 0x40 * 6, k = frand() % 6;
    uint32_t cur = k == 0 || !m ? 0 : k == 1 && !strncmp(n, "ObjectList_", 11) ? added : FUZZ_OBJ_NODES + 0x40 * (frand() % m);
    emu_write32(emu, ROM_OBJLIST_CURRENT_ADDR, cur);
    if (!strncmp(n, "ObjectList_", 11)) {
        c->r[5] = added + 0x10;
        return;
    }
    if (!strcmp(n, "Object_Delete")) {
        /* a listed node; its sprite (obj + 0..0xF0) may overlap the other nodes */
        uint32_t obj = FUZZ_OBJ_NODES + 0x40 * (m ? frand() % m : 6) + 0x10;
        if (!m) {  /* an unlisted node needs links */
            emu_write32(emu, obj - 0x10, ROM_OBJLIST_HEAD_ADDR);
            emu_write32(emu, obj - 0x0C, ROM_OBJLIST_TAIL_ADDR);
        }
        uint32_t off = frand() % 4 ? 0x50 + 0x10 * (frand() % 11) : 0;
        emu_write8(emu, obj + 2, (uint8_t) (off | frand() % 6));
        emu_write8(emu, obj + 3, (uint8_t) (frand() % 4 ? frand() % 32 : frand()));
        if (off) emu_write8(emu, obj + off + 0x11, (uint8_t) (frand() & 1 ? frand() & 0xFC : frand()));
        c->r[5] = obj;
        return;
    }
    /* spawns: the pool mask empty, partly or fully taken */
    static const uint32_t KINDS[3] = { 1, 3, 4 };
    uint32_t kind = !strncmp(n, "ObjectSpawn_1", 13) ? 1 : !strncmp(n, "ObjectSpawn_3", 13) ? 3
                  : !strncmp(n, "ObjectSpawn_4", 13) ? 4 : KINDS[frand() % 3];
    uint32_t mask = emu_read32(emu, 0x08003268u + 16 * kind), f = frand() % 5;
    emu_write32(emu, mask, f == 0 ? 0xFFFFFFFFu : f == 1 ? 0 : f == 2 ? 0xFFFFFFFFu << (frand() % 32) : frand());
    if (!strcmp(n, "ObjectSpawn_Common")) {
        for (uint32_t i = 0; i < 5; ++i) emu_write32(emu, FUZZ_OBJ_PARAMS + 4 * i, frand());
        c->r[0] = (frand() & 0xFFFFFFF0u) | kind;
        c->r[1] = FUZZ_OBJ_PARAMS;
    }
}

/* Sets up one call of DEFS[i]: registers in c, inputs in RAM. */
static void fuzz_setup(Emu* emu, int i, EmuCpu* c) {
    const char* n = DEFS[i].name;
    uint32_t sl = c->r[10];
    for (int r = 0; r < 8; ++r) c->r[r] = frand();
    if (!strcmp(n, "SeedRNG")) return;
    if (!strcmp(n, "Atan2_8Bit") || !strcmp(n, "VecToCardinalDir4")) {
        uint32_t k = frand() % 7;
        uint32_t x = fsmall(0x200), y = fsmall(0x200);
        if (k == 0) y = 0;            /* the BIOS's axis cases */
        else if (k == 1) x = 0;
        else if (k == 2) y = x;       /* the diagonals, where the branches meet */
        else if (k == 3) y = 0u - x;
        c->r[0] = y << 16 | (frand() & 0xFFFF);
        c->r[1] = x << 16 | (frand() & 0xFFFF);
        if (k == 4) c->r[0] = c->r[1] = 0;
        return;
    }
    if (!strcmp(n, "PolarToCartesian") || !strcmp(n, "CardinalDirToVec")) {
        c->r[0] = n[0] == 'P' ? frand() & 0xFF : frand() % 5;
        c->r[1] = frand() % 4 ? fsmall(0x40000) : frand();
        return;
    }
    if (!strncmp(n, "CalcParabola", 12) || !strncmp(n, "CalcArc", 7)) {
        uint32_t p = FUZZ_SCRATCH + 0x300;
        for (uint32_t k = 0; k < 5; ++k) emu_write32(emu, p + 4 * k, fsmall(0x100) << 16 | (frand() & 0xFFFF));
        c->r[0] = p;
        for (int r = 1; r <= 3; ++r) {
            uint32_t span = frand() % 4 ? 0x80 : 2;  /* sometimes close: 0 frames */
            c->r[r] = emu_read32(emu, p + 4u * (uint32_t) (r - 1)) + (fsmall(span) << 16) + (frand() & 0xFFFF);
        }
        uint32_t k = frand() % 4;
        if (!strcmp(n, "CalcParabolaVzAndFrames")) {
            c->r[4] = k == 0 ? 0 : k == 1 ? 0x100 + frand() % 0x40000 : k == 2 ? frand() % 0x400000 : frand();
            c->r[6] = frand() % 3 ? fsmall(0x10000) : frand();
        } else if (!strcmp(n, "CalcParabolaVelFromVz")) {
            c->r[3] = fsmall(0x80000);
            c->r[4] = k == 0 ? 0 : fsmall(0x4000);
        } else if (!strcmp(n, "CalcArcVelocityByApex")) {
            c->r[4] = frand() % 64;
            c->r[6] = k == 0 ? fsmall(2) : 1 + frand() % 60;
        } else {
            c->r[4] = k == 0 ? fsmall(2) : 1 + frand() % 60;
            c->r[6] = fsmall(0x4000);
        }
        return;
    }
    /* C-2 batch 6: nodes and spawn params at 0x0203DC00..0x0203DFFF (above the
     * kind-3 pool, which ends at 0x0203DB70); the real list, pools and cache */
    if (!strncmp(n, "ObjectList_", 11) || !strncmp(n, "Object_", 7) || !strncmp(n, "ObjectSpawn_", 12)) {
        fuzz_objlist(emu, n, c);
        return;
    }
    if (!strncmp(n, "SpriteCache_", 12)) {
        uint32_t cache = ROM_SPRITE_CACHE_ADDR, k = frand() % 4;
        uint16_t keys[8];
        emu_write8(emu, cache, (uint8_t) (k ? frand() % 9 : frand()));
        for (uint32_t i = 0; i < 8; ++i) {
            keys[i] = (uint16_t) (frand() % 3 ? frand() : frand() % 4);
            emu_write16(emu, cache + 4 + 2 * i, keys[i]);
            emu_write32(emu, cache + 0x14 + 4 * i, frand());
        }
        if (!strcmp(n, "SpriteCache_Lookup")) c->r[0] = k == 0 ? frand() : k == 1 ? frand() % 4 : keys[frand() % 8];
        if (!strcmp(n, "SpriteCache_ClearNextSlot")) c->r[5] = cache;
        return;
    }
    /* C-4 batch 1: inputs in the game's own structs (via sl) and 0x0203C000..0x0203CFFF */
    if (!strcmp(n, "CameraShake")) {
        uint32_t cam = 0x0203C000u;
        for (uint32_t k = 0; k < SHAKE_SIZE; k += 4) emu_write32(emu, cam + k, frand());
        emu_write16(emu, cam + 0x0C, (uint16_t) (frand() % 4 ? 1 + frand() % 0x40 : 0));
        emu_write16(emu, cam + 0x0E, (uint16_t) (frand() % 8 ? frand() % 4 : frand() % 6));
        emu_write8(emu, emu_read32(emu, sl), (uint8_t) (frand() % 2 ? 8 : frand() % 16));
        emu_write16(emu, emu_read32(emu, sl + 0x18) + 0x32, (uint16_t) frand());
        emu_write8(emu, emu_read32(emu, sl + 0x40) + 9, (uint8_t) (frand() % 2 ? 0 : frand()));
        emu_write8(emu, SHAKE_FLIP_ADDR, (uint8_t) (frand() % 3));
        emu_write32(emu, RNG_ADDR, frand() % 4 ? frand() : frand() % 8);
        c->r[5] = cam;
        return;
    }
    if (!strcmp(n, "CameraShakeSet")) return;  /* any r0, r1 */
    if (!strncmp(n, "AppearBits", 10)) {
        emu_write32(emu, emu_read32(emu, sl + 0x18) + 0x64, frand());
        if (frand() % 4 == 0) c->r[0] = frand() % 2 ? 0 : 0xFFFFFFFFu;
        return;
    }
    if (!strcmp(n, "ClearBlendRegs")) {
        uint32_t b = emu_read32(emu, sl + 0x20);
        emu_write32(emu, b, frand()), emu_write32(emu, b + 4, frand());
        return;
    }
    if (!strncmp(n, "BgScroll_", 9)) {
        uint32_t regs = emu_read32(emu, sl + 8);
        for (uint32_t k = 0; k < BGOFS_END; k += 2) emu_write16(emu, regs + k, (uint16_t) frand());
        for (uint32_t k = 0; k < 2; ++k) {
            uint32_t m = frand() % 4;  /* any, small, around the overflow and the clamp */
            emu_write32(emu, BGSCROLL_ACC + 4 * k,
                        m == 0 ? frand() : m == 1 ? fsmall(32) : m == 2 ? 0x80000000u + fsmall(32) : fsmall(0x2000) - 0x40000u);
        }
        return;
    }
    if (!strcmp(n, "SetBgTileEntry") || !strncmp(n, "WriteBgTile", 11)) {
        uint32_t maps = emu_read32(emu, sl + 0x28), src = 0x0203C100u;
        for (uint32_t k = 0; k < 0x200; k += 4) emu_write32(emu, src + k, frand());
        c->r[0] = frand() % 32, c->r[1] = frand() % 32, c->r[2] = frand() % 4;
        if (frand() % 16 == 0 && c->r[2] < 3) c->r[frand() % 2] += 32;  /* declined: stays in the 8 KB */
        if (n[0] == 'S') return;
        uint32_t m = frand() % 4;  /* source: scratch, ROM, or the tilemaps themselves (overlap) */
        c->r[3] = m == 0 ? 0x08000000u + 2 * (frand() % 0x8000) : m == 1 ? maps + (c->r[2] << 11) + 2 * (frand() % 64)
                                                               : src + 2 * (frand() % 32);
        c->r[4] = frand() % 16 ? 1 + frand() % 48 : frand() % 2 ? 0 : 0u - frand() % 8;
        return;
    }
    /* batch 4: a SpriteObj at FUZZ_SCRATCH + 0x600 (+ 0..0xF0 by its offset nibble) */
    if (!strncmp(n, "SpriteObj_", 10)) {
        uint32_t obj = FUZZ_SCRATCH + 0x600;
        for (uint32_t k = 0; k < 0x140; k += 4) emu_write32(emu, obj + k, frand());
        if (frand() & 1) emu_write8(emu, obj + 2, (uint8_t) (emu_read8(emu, obj + 2) & 0x0F));  /* offset 0 */
        c->r[5] = obj;
        uint32_t k = frand() % 4;
        if (strstr(n, "Get")) {
            c->r[0] = obj;
            return;
        }
        if (strstr(n, "Priority") || strstr(n, "Flip")) c->r[0] = k ? frand() % 4 : frand() % 8;
        if (strstr(n, "BankIdx")) c->r[0] = k ? frand() % 16 : frand() % 32;
        if (!strcmp(n, "SpriteObj_SetPaletteBank")) c->r[1] = k ? (frand() % 16) << 4 : frand() & 0x1FF;
        if (strstr(n, "SubOam")) c->r[0] = k ? frand() % 32 : frand() % 64;
        if (strstr(n, "Mosaic") && !strstr(n, "Get")) {
            c->r[0] = k == 0 ? 0 : frand() % 16;
            c->r[1] = frand() % 16;
            c->r[2] = k == 1 ? 0 : k == 2 ? 0x10 : frand();
        }
        if (strstr(n, "Init")) c->r[0] = k ? 0x08000000u + (frand() & 0x7FFFFCu) : 0;
        return;
    }
    /* C-3 batch 1: the grid and the battle state in place, other inputs in
     * C3_SCRATCH (spent state: nothing runs after the fuzz) */
    if (!strcmp(n, "BattleLoadFieldLayout")) {
        c->r[0] = frand() % 40;
        return;
    }
    if (!strncmp(n, "Panel", 5) || !strcmp(n, "AreaArmColStealTimer")) {
        static const uint32_t bits[10] = { 0x10, 0x20, 0x40, 0x80, 0x100, 0x20000, 0x00800000u, 0x0F000000u, 0x00200000u, 0x00400000u };
        for (uint32_t i = 0; i < 40; ++i) {
            uint32_t at = PANEL_GRID + 0x20 * i, f = 0;
            for (uint32_t k = 0; k < 3; ++k) f |= bits[frand() % 10];
            emu_write8(emu, at, (uint8_t) (frand() % 12));
            emu_write8(emu, at + 1, (uint8_t) (frand() % 2));
            emu_write32(emu, at + 4, frand() % 4 ? f : 0);
            emu_write32(emu, at + 0x14, frand() % 3 ? 0 : frand());
            emu_write32(emu, 0x020360C0u + 4 * i, frand() % 3 ? 0 : frand() % 2 ? frand() : 0x80000000u >> (frand() % 32));
        }
        uint32_t col = frand() % 4 ? 1 + frand() % 6 : fsmall(9), row = frand() % 4 ? 1 + frand() % 3 : fsmall(6);
        if (frand() % 16 == 0) col = frand();
        c->r[0] = col, c->r[1] = row;
        uint32_t req = frand() % 2 ? 0 : bits[frand() % 10], forbid = frand() % 2 ? 0 : bits[frand() % 10];
        if (!strcmp(n, "PanelMatchesMasks")) c->r[2] = req, c->r[3] = forbid;
        if (!strncmp(n, "PanelCount", 10)) c->r[0] = frand() % 16 ? frand() % 12 : frand() % 0x200, c->r[1] = frand() % 2;
        if (!strcmp(n, "PanelCollectMatching")) c->r[2] = req, c->r[3] = forbid, c->r[7] = C3_SCRATCH + 4 * (frand() % 8);
        if (!strcmp(n, "PanelFindFrontmostInRow")) c->r[0] = frand() % 2, c->r[1] = row, c->r[2] = req, c->r[3] = forbid;
        if (!strcmp(n, "AreaArmColStealTimer")) c->r[0] = 1 + frand() % 6;
        return;
    }
    if (!strncmp(n, "Battle", 6)) {
        uint32_t st = emu_read32(emu, sl + 0x18), actor = C3_SCRATCH + 0x100, ai = C3_SCRATCH + 0x200;
        for (uint32_t k = 0; k < 0x60; k += 4) emu_write32(emu, actor + k, frand()), emu_write32(emu, ai + k, frand());
        emu_write32(emu, actor + 0x54, ai);
        emu_write16(emu, st + 0x32, (uint16_t) frand());
        for (uint32_t k = 0; k < 8; ++k) emu_write8(emu, st + QUEUE_OFF + k, (uint8_t) (frand() % 2 ? 0xFF : frand() % 10));
        emu_write8(emu, actor + 0x0E, (uint8_t) (frand() % 16 ? frand() % 10 : 0xFF));
        c->r[5] = actor;
        if (!strcmp(n, "BattleInputUpdate")) {
            for (uint32_t k = 0; k < 16; k += 4) emu_write32(emu, BATTLE_INPUT + k, frand());
            c->r[0] = frand() % 2;
        } else if (!strcmp(n, "BattleInputClear")) {
            for (uint32_t k = 0; k < 16; k += 4) emu_write32(emu, BATTLE_INPUT + k, frand());
        } else if (!strcmp(n, "BattleIsNotFightingMode8")) {
            emu_write8(emu, emu_read32(emu, sl), (uint8_t) (frand() % 2 ? 8 : frand() % 16));
            emu_write8(emu, 0x0203F6D5u, (uint8_t) (frand() % 2 ? 2 : frand() % 4));
        } else if (!strcmp(n, "BattleSideFacingDir")) {
            c->r[0] = frand() % 4 ? frand() % 2 : frand() % 0x100;
        } else if (!strcmp(n, "BattleWorldToPanel")) {
            if (frand() % 4) c->r[0] = fsmall(0x100) << 16 | (frand() & 0xFFFF), c->r[1] = fsmall(0x80) << 16 | (frand() & 0xFFFF);
        } else if (!strcmp(n, "BattleActorSubHP") || !strcmp(n, "BattleActorAddHP")) {
            uint32_t k = frand() % 4;
            emu_write16(emu, actor + 0x24, (uint16_t) (k == 0 ? frand() : frand() % 2000));
            emu_write16(emu, actor + 0x26, (uint16_t) (k == 0 ? frand() : frand() % 2000));
            c->r[0] = frand() % 8 == 0 ? frand() : frand() % 4 ? frand() % 2000 : fsmall(200);
        } else if (!strncmp(n, "BattleFlags", 11)) {
            c->r[0] = frand() % 2 ? frand() & 0xFFFF : frand();
        } else if (!strcmp(n, "BattleSumHitSlots")) {
            if (frand() % 4 == 0)
                for (uint32_t k = 0; k < 5; ++k) emu_write16(emu, ai + 0x2A + 2 * k, 0xFFFF);
        }
        return;
    }
    /* batch 5: save checksum and LZ77 (streams and output in FUZZ_SCRATCH + 0xC00 ..) */
    if (strstr(n, "SaveChecksum")) {
        uint32_t ps = emu_read32(emu, sl + 0x44);
        for (int k = 0; k < 16; ++k) {
            uint32_t a = 0x02000000u + frand() % 0x73D2;
            if (a - ps >= 0x80u) emu_write8(emu, a, (uint8_t) frand());
        }
        uint32_t sum = RomSaveChecksumKey(checksum_version(emu));
        emu_write32(emu, ps + 0x34, 0);
        for (uint32_t a = 0; a < SAVE_IMAGE_LEN; ++a) sum += emu_read8(emu, 0x02000000u + a);
        uint32_t k = frand() % 4;  /* matching, off by one, anything */
        emu_write32(emu, ps + 0x34, k < 2 ? sum : k == 2 ? sum + (frand() & 1 ? 1u : ~0u) : frand());
        return;
    }
    if (!strncmp(n, "LZ77", 4)) {
        bool vram = strstr(n, "Vram") != NULL;
        uint32_t src = FUZZ_SCRATCH + 0xC00, pos = src + 4, out = 0;
        if (frand() % 16 == 0) {  /* the ROM's bracket tiles, 0x26C4 bytes */
            c->r[0] = checksum_version(emu) ? 0x086C4984u : 0x086C4E40u;
            c->r[1] = vram ? 0x06008020u : 0x0202E000u;
            return;
        }
        uint32_t size = frand() % 8 ? 1 + frand() % 0x180 : frand() % 5, min = vram ? 2 : 1;
        emu_write32(emu, src, 0x10u | size << 8);
        while (out < size) {
            uint32_t at = pos++, flags = 0;
            for (int bit = 0; bit < 8 && out < size; ++bit) {
                if (out >= min && size - out >= 3 && frand() % 2) {
                    uint32_t count = 3 + frand() % 16;
                    if (count > size - out) count = size - out;
                    uint32_t disp = min + frand() % (frand() % 2 && out - min >= 4 ? 4 : out - min + 1);
                    emu_write8(emu, pos++, (uint8_t) ((count - 3) << 4 | (disp - 1) >> 8));
                    emu_write8(emu, pos++, (uint8_t) (disp - 1));
                    flags |= 0x80u >> bit;
                    out += count;
                } else {
                    emu_write8(emu, pos++, (uint8_t) frand());
                    ++out;
                }
            }
            emu_write8(emu, at, (uint8_t) flags);
        }
        c->r[0] = src;
        c->r[1] = vram && frand() % 2 ? 0x06010000u + 2 * (frand() % 0x1000)
                                      : FUZZ_SCRATCH + 0xE00 + (vram ? 2 : 1) * (frand() % 8);
        return;
    }
    /* batch 3: lists and copies in FUZZ_SCRATCH + 0x400 .. + 0xC00 */
    uint32_t buf = FUZZ_SCRATCH + 0x400;
    if (!strcmp(n, "ZeroFillByWord")) {
        for (uint32_t k = 0; k < 0x200; k += 4) emu_write32(emu, buf + k, frand());
        c->r[0] = buf + 4 * (frand() % 16), c->r[1] = frand() % 0x180;
        return;
    }
    if (!strncmp(n, "Copy", 4)) {
        for (uint32_t k = 0; k < 0x400; k += 4) emu_write32(emu, buf + k, frand());
        uint32_t k = frand() % 4, len = 1 + frand() % 0x100;
        c->r[0] = k == 0 ? 0x08000000u + 4 * (frand() % 0x4000) : buf + 4 * (frand() % 64);
        c->r[1] = k == 1 ? c->r[0] + 4 * (frand() % 8) : k == 2 ? c->r[0] - 4 * (frand() % 8) : buf + 0x200 + 4 * (frand() % 64);
        if (k == 1 || k == 2) c->r[0] = buf + 0x100, c->r[1] = buf + 0x100 + (k == 1 ? 4 : -4) * (int32_t) (frand() % 8);
        if (n[4] == 'W') len = frand() % 0x101;
        c->r[2] = len;
        return;
    }
    if (!strcmp(n, "BcdConvert") || !strcmp(n, "BcdTime")) {
        uint32_t k = frand() % 4, lim = n[3] == 'T' ? 0x01499700u : 0x05F5E0FFu;
        c->r[0] = k == 0 ? frand() : k == 1 ? lim - 2 + frand() % 4 : k == 2 ? frand() % 1000 : frand() % lim;
        if (n[3] == 'T' && !((c->r[0] - lim) & 0x80000000u)) c->r[0] = frand() % lim;  /* the asm's overflow path crashes */
        return;
    }
    if (!strncmp(n, "Shuffle", 7) || !strncmp(n, "PickRandom", 10) || !strncmp(n, "Sort", 4) || !strncmp(n, "Weighted", 8)) {
        bool half = strstr(n, "Halfword") != NULL;
        bool sort = n[0] == 'S' && n[1] == 'o';  /* the others divide by len (or the weight sum): never 0 in the game */
        uint32_t len = frand() % 8 ? 1 + frand() % 40 : sort ? frand() % 3 : 1 + frand() % 2;
        for (uint32_t k = 0; k < 0x100; k += 4) emu_write32(emu, buf + k, frand());
        if (n[0] == 'W') {
            uint32_t z = frand() % 3;  /* zero weights, small, full bytes */
            for (uint32_t k = 0; k < len; ++k) emu_write8(emu, buf + k, (uint8_t) (z == 0 ? (frand() % 3 ? 0 : frand()) : z == 1 ? frand() % 8 : frand()));
            emu_write8(emu, buf + frand() % len, (uint8_t) (1 + frand() % 255));
        }
        if (sort && frand() % 4 == 0)
            for (uint32_t k = 0; k < len; ++k) emu_write8(emu, buf + k, (uint8_t) (frand() % 4));  /* duplicates */
        c->r[0] = n[0] == 'W' ? buf : buf + (half ? 2 : 1) * (frand() % 8);
        c->r[1] = len;
        c->r[2] = 1 + frand() % 16;  /* 0 swaps loops 2^32 times */
        uint32_t a = strstr(n, "Secondary") ? RNG2_ADDR : RNG_ADDR;
        emu_write32(emu, a, frand() % 4 ? frand() : frand() % 8);
        return;
    }
    if (!strcmp(n, "FramesToHoursMinutesSeconds")) {
        uint32_t k = frand() % 3;
        c->r[0] = k == 0 ? frand() : k == 1 ? frand() % 0x01499700u : frand() % 4000;
        return;
    }
    if (strstr(n, "RNG")) {
        uint32_t a = strstr(n, "Tertiary") ? RNG3_ADDR : strstr(n, "Secondary") ? RNG2_ADDR : RNG_ADDR;
        emu_write32(emu, a, frand() % 4 ? frand() : frand() % 8);
        return;
    }
    if (strstr(n, "EventFlag")) {
        c->r[0] = frand() % 0x4000u;
        return;
    }
    if (!strncmp(n, "WorldToScreen", 13)) {
        uint32_t cam = emu_read32(emu, sl + 0xC), pos = FUZZ_SCRATCH;
        for (int k = 0; k < 3; ++k) {
            uint32_t cv = (fsmall(0x400) << 16) | (frand() & 0xFFFF);
            emu_write32(emu, cam + 0x38 + 4u * (uint32_t) k, cv);
            emu_write32(emu, pos + 4u * (uint32_t) k, cv + (fsmall(0x140) << 16) + (frand() & 0xFFFF));
        }
        emu_write8(emu, ORTHO_FLIP_ADDR, (uint8_t) (frand() & 1));
        c->r[0] = pos;
        return;
    }
    if (!strcmp(n, "CylinderCol_TestOverlap")) {
        fuzz_cyl(emu, FUZZ_SCRATCH + 0x40);
        fuzz_cyl(emu, FUZZ_SCRATCH + 0x60);
        c->r[0] = FUZZ_SCRATCH + 0x40, c->r[1] = FUZZ_SCRATCH + 0x60;
        return;
    }
    if (!strcmp(n, "CylinderCol_Push")) {
        emu_write32(emu, CYL_COUNT, frand() % 8 ? frand() % 34 : frand());
        c->r[3] = frand() & 0xFFFF;
        return;
    }
    if (!strcmp(n, "CountBcdDigits")) {
        if (frand() & 1) {  /* a BCD value of 0..8 digits */
            uint32_t v = 0, d = frand() % 9;
            for (uint32_t k = 0; k < d; ++k) v = v << 4 | frand() % 10;
            c->r[0] = v;
        }
        return;
    }
    if (strstr(n, "Playthrough") || strstr(n, "GameTime")) {
        uint32_t ps = emu_read32(emu, sl + 0x44);
        uint32_t p = frand() % 4;
        emu_write8(emu, ps + 0x0D, (uint8_t) (p == 0 ? frand() : p == 1 ? 0x60 + frand() % 4 : frand() % 4));
        uint32_t f = frand() % 3;
        emu_write32(emu, ps + 0x2C, f == 0 ? GAME_TIME_CAP - 3 + frand() % 6 : f == 1 ? frand() : frand() % 0x100000);
        return;
    }
    if (!strncmp(n, "CompactByte", 11) || !strncmp(n, "CompactHalfword", 15)) {
        bool half = n[7] == 'H';
        uint32_t len = 1 + frand() % (half ? 12 : 24);
        for (uint32_t k = 0; k < len; ++k) {
            uint32_t v = frand() % 2 ? 0xFFFFu : frand() % 0x10000;
            if (half) emu_write16(emu, FUZZ_SCRATCH + 0x100 + 2 * k, (uint16_t) v);
            else emu_write8(emu, FUZZ_SCRATCH + 0x100 + k, (uint8_t) v);
        }
        c->r[0] = FUZZ_SCRATCH + 0x100, c->r[1] = len;
        return;
    }
    if (!strncmp(n, "IsPointIn", 9)) {
        uint32_t span = frand() % 8 ? 300 : 0x7FFF;
        for (int r = 0; r < 4; ++r) c->r[r] = fsmall(span);
        c->r[4] = frand() % 200;
        return;
    }
}

int hle_check_fuzz(Emu* emu, int n, uint32_t seed, FILE* out) {
    if (!g_have_ctx) {
        fprintf(out, "fuzz: no real call seen, so no valid sp/sl: skipped\n");
        return -1;
    }
    g_fuzzing = true;
    int stuck = 0;
    for (int i = 0; i < N_DEFS; ++i) {
        const Check* k = &g_checks[i];
        if (k->def < 0) continue;
        /* each function draws from its own stream (the seed mixed with its name),
         * so adding or moving a table row changes no other function's inputs */
        uint32_t h = seed ? seed : 0x9E3779B9u;
        for (const char* s = DEFS[i].name; *s; ++s) h = (h ^ (uint8_t) *s) * 0x01000193u;
        g_fuzz_rng = h ? h : 1u;
        for (int j = 0; j < n; ++j) {
            EmuCpu c = g_ctx;
            fuzz_setup(emu, i, &c);
            c.cpsr = frand() & 0xF0000000u;
            c.r[14] = FUZZ_TRAP + 1u;
            c.r[15] = DEFS[i].addr + k->delta;
            if (!emu_call(emu, &c, FUZZ_TRAP, 1u << 20)) ++stuck;
        }
    }
    g_fuzzing = false;
    fprintf(out, "fuzz: %d synthetic call(s) per function, seed %08X%s\n", n, (unsigned) (seed ? seed : 0x9E3779B9u),
            stuck ? " (some did not return)" : "");
    return stuck;
}
