/* HLE hooks: BCD digits, playthrough and game time, arrays, point tests (C-2 batch 1). One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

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

const HleDef hle_defs_misc[] = {
    { "CountBcdDigits", 0x08000A94u, 0, 0x42002101u, hle_count_bcd_digits, { 0x08000AA8u }, false, true },
    { "CapIncrementGameTimeFrames", 0x08000C2Cu, 0, 0x6C5B4653u, hle_cap_increment_game_time, { 0x08000C3Eu }, false, true },
    { "GetPlaythrough", 0x08000C44u, 0, 0x6C5B4653u, hle_get_playthrough, { 0x08000C4Au }, false, true },
    { "GetPlaythroughTier", 0x08000C4Cu, 0, 0x6C5B4653u, hle_get_playthrough_tier, { 0x08000C58u }, false, false },
    { "IncPlaythrough", 0x08000C5Au, 0, 0x6C5B4653u, hle_inc_playthrough, { 0x08000C68u }, false, false },
    { "CompactByteArrayFF", 0x08000CD6u, 0, 0x1845B560u, hle_compact_bytes, { 0x08000CFAu }, false, false },
    { "CompactHalfwordArrayFFFF", 0x08000CFCu, 0, 0x184AB5E0u, hle_compact_halfwords, { 0x08000D22u }, false, false },
    { "IsPointInSquareRadius", 0x080017DEu, 0, 0x19001A80u, hle_point_in_square, { 0x080017F2u, 0x080017F6u }, false, false },
    { "IsPointInCircleRadius", 0x080017F8u, 0, 0x1AC91A80u, hle_point_in_circle, { 0x08001810u, 0x08001814u }, false, false },
};
const int hle_n_misc = (int) (sizeof hle_defs_misc / sizeof hle_defs_misc[0]);

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_misc(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) emu, (void) n, (void) c, (void) sl;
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
