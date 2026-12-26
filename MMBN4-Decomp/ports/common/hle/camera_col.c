/* HLE hooks: camera projection and cylinder collision (C-1, C-2 batch 1). One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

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

const HleDef hle_defs_camera_col[] = {
    { "WorldToScreen_Ortho", 0x08003578u, 0, 0x4653B5F0u, hle_world_to_screen_ortho, { 0x080035D2u, 0x080035DAu }, false, true },
    { "WorldToScreen_Iso", 0x080035E0u, 0, 0x4644B5F0u, hle_world_to_screen_iso, { 0x0800363Cu, 0x08003648u }, false, false },
    { "CylinderCol_TestOverlap", 0x08003728u, 0, 0x2600B500u, hle_cylinder_test_overlap, { 0x08003754u, 0x0800376Au, 0x08003776u, 0x0800377Au }, false, true },
    { "CylinderCol_Push", 0x0800366Cu, 0, 0x2780B500u, hle_cylinder_push, { 0x08003690u, 0x080036ACu }, false, true },
};
const int hle_n_camera_col = (int) (sizeof hle_defs_camera_col / sizeof hle_defs_camera_col[0]);

static void fuzz_cyl(Emu* emu, uint32_t p) {
    emu_write16(emu, p, (uint16_t) fsmall(64));
    emu_write16(emu, p + 2, (uint16_t) fsmall(64));
    emu_write16(emu, p + 4, (uint16_t) fsmall(64));
    emu_write8(emu, p + 6, (uint8_t) (frand() % 48));
    emu_write8(emu, p + 7, (uint8_t) (frand() % 48));
}

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_camera_col(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) emu, (void) n, (void) c, (void) sl;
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
}
