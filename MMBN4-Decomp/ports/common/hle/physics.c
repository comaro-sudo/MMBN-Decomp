/* HLE hooks: trig and trajectories (C-2 batch 2). One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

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

const HleDef hle_defs_physics[] = {
    { "Atan2_8Bit", 0x08001760u, 0, 0x1402B500u, hle_atan2_8bit, { 0x0800176Cu }, true, false },
    { "VecToCardinalDir4", 0x0800176Eu, 0, 0x1C02B500u, hle_vec_to_dir4, { 0x08001782u }, true, false },
    { "PolarToCartesian", 0x080017A8u, 0, 0x4A050040u, hle_polar_to_cartesian, { 0x080017BCu }, false, false },
    { "CardinalDirToVec", 0x080017C8u, 0, 0x4200B500u, hle_cardinal_to_vec, { 0x080017D6u, 0x080017DCu }, false, false },
    { "CalcParabolaVzAndFrames", 0x08001834u, 0, 0x4224B520u, hle_parabola_vz_frames, { 0x08001844u, 0x08001860u, 0x080018ACu }, true, false },
    { "CalcParabolaVelFromVz", 0x080018AEu, 0, 0x6807B500u, hle_parabola_vel_from_vz, { 0x080018EAu }, true, false },
    { "CalcArcVelocityByApex", 0x080018ECu, 0, 0x4647B500u, hle_arc_by_apex, { 0x08001954u }, true, false },
    { "CalcArcVelocityByFrames", 0x08001956u, 0, 0xB458B570u, hle_arc_by_frames, { 0x080019A6u }, true, false },
};
const int hle_n_physics = (int) (sizeof hle_defs_physics / sizeof hle_defs_physics[0]);

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_physics(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) emu, (void) n, (void) c, (void) sl;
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
}
