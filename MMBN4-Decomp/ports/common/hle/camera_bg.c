/* HLE hooks: camera shake, appear bits, BG tiles and scroll (C-4 batch 1). One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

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
 * one entry. INT32_MIN is declined: subs wraps it and the asm loops on. */
static int bg_tile_wrap(Emu* emu, EmuCpu* c, void* user, bool col) {
    uint32_t x = c->r[0], y = c->r[1], bg = c->r[2], src = c->r[3], base, sp = c->r[13];
    int32_t n = (int32_t) c->r[4];
    Tilemaps maps = tilemaps_ptr(emu, c, &base);
    static uint8_t buf[0x1000];
    if (!maps || x > 31 || y > 31 || bg > 3 || n == INT32_MIN || n > (int32_t) (sizeof buf / 2) || (src & 1)) return -1;
    uint32_t done = n > 0 ? (uint32_t) n : 1u;  /* entries written */
    uint32_t len = 2u * done;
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
    if (col) c->r[0] = 0x1F, c->r[1] = (y + done) & 31u;
    else c->r[0] = (x + done) & 31u, c->r[1] = 0x1F;
    c->r[2] = bg << 11;
    c->r[3] = src + len;
    c->r[4] = (uint32_t) n - done;  /* 0, or count - 1 when count <= 0 */
    c->cpsr = set_cv(nz(c->cpsr, c->r[4]), 1, 0);  /* cmp r4, #0 */
    c->r[15] = pushed[2];
    return 30 + 30 * (int) done;
}
static int hle_bg_tile_row(Emu* e, EmuCpu* c, void* u) { return bg_tile_wrap(e, c, u, false); }
static int hle_bg_tile_col(Emu* e, EmuCpu* c, void* u) { return bg_tile_wrap(e, c, u, true); }

const HleDef hle_defs_camera_bg[] = {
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
};
const int hle_n_camera_bg = (int) (sizeof hle_defs_camera_bg / sizeof hle_defs_camera_bg[0]);

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_camera_bg(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) emu, (void) n, (void) c, (void) sl;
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
}
