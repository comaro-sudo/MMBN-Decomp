/* HLE hooks: Soul and navi passives, the battle karma update, Program Advance
 * check and BN4_CHIP_ATTACK with its callees (batch N14, proposed C3-B4c).
 * One area of the hook table, joined in registry.c; the shared helpers and the
 * HleDef row format are in hle_util.h.
 *
 * Most of these call other functions, so each `s_*` below plays one ROM
 * function on the live registers and RAM: it does the memory work (through the
 * ROM-traced C), leaves r0..r3, lr and NZCV as the asm would, and writes the
 * words its pushes leave below sp. A hook is its function's `s_*`, after a
 * precondition that writes nothing; callers set lr before each call, as `bl`
 * does. No nested hook runs: the wrapper replaces the whole call tree.
 *
 * Addresses are Red Sun's. code_00 and code_01 sit at the same addresses in
 * Blue Moon; 0x0802D4D4 is 4 bytes later and 0x08047694 is 8. */
#include "hle_util.h"

#include "core_chip_hist_rom.h"

_Static_assert(sizeof(struct RomChipRecord44) == 0x2C, "chip record");

#define NAVI_STATS 0x0203BEC0u   /* 2 sides x 0x40 (sub_0800D742) */
#define AI_SIDES 0x02035B20u     /* 2 sides x 0xC0 */
#define CHIP_QUEUES 0x02035CB0u  /* 2 sides x 0x50 (sub_0800BFEA) */
#define CHIP_TABLE 0x080197ECu
#define CHIP_IDS 0x400u          /* larger ids are declined */
#define POWER_TABLE 0x08019380u  /* BN4_CHIP_POWERS */
#define COLL_MASKS 0x08012660u   /* BN4_COLL_MASKS */
#define SIDE_COUNTERS 0x0203DC80u
#define HIST_REFS 0x02037A90u
#define HIST_BUF 0x02037C60u
#define HIST_LOG 0x02039900u     /* 2 sides x 0x84 */
#define USAGE_A 0x02001BB0u
#define USAGE_B 0x02006F50u
#define EMOTION_BUF 0x02039600u
#define PA_HAND 0x02033000u
#define MOOD_LOCK_FLAG 0x1187u

/* --hle-fuzz inputs of this batch: 0x02025000..0x020253FF */
#define N14_SCRATCH 0x02025000u

typedef struct {
    Emu* e;
    EmuCpu* c;
} Sim;

static uint8_t* ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }
static uint32_t rd8(Emu* e, uint32_t a) { return emu_read8(e, a) & 0xFFu; }
static uint32_t rd16(Emu* e, uint32_t a) { return emu_read16(e, a) & 0xFFFFu; }
static uint32_t rd32(Emu* e, uint32_t a) { return emu_read32(e, a); }

static bool in_ewram(uint32_t a, uint32_t len) {
    return a >= 0x02000000u && a - 0x02000000u <= 0x40000u - len && !(a & 3u);
}
static bool overlaps(uint32_t a, uint32_t alen, uint32_t b, uint32_t blen) { return a < b + blen && b < a + alen; }
static bool in_rom(uint32_t a) { return a >= 0x08000000u && a < 0x09000000u; }

static void push(Sim* s, const uint32_t* v, int n) {
    push_words(s->e, s->c->r[13], v, n);
    s->c->r[13] -= 4u * (uint32_t) n;
}
static void pop(Sim* s, int n) { s->c->r[13] += 4u * (uint32_t) n; }
static void push_lr(Sim* s) { push(s, &s->c->r[14], 1); }

static void f_nz(Sim* s, uint32_t v) { s->c->cpsr = nz(s->c->cpsr, v); }
static void f_cv(Sim* s, int carry, int ovf) { s->c->cpsr = set_cv(s->c->cpsr, carry, ovf); }
static void f_add(Sim* s, uint32_t a, uint32_t b) { s->c->cpsr = flags_add(s->c->cpsr, a, b); }
static void f_cmp(Sim* s, uint32_t a, uint32_t b) { s->c->cpsr = flags_cmp(s->c->cpsr, a, b); }

/* the actor's struct at actor+off, or 0: both aligned EWRAM that do not
 * overlap each other or the navi stats */
static uint32_t sub_of(Emu* e, uint32_t actor, uint32_t off, uint32_t len) {
    if (!in_ewram(actor, 0x60) || overlaps(actor, 0x60, NAVI_STATS, 0x80)) return 0;
    uint32_t p = rd32(e, actor + off);
    if (!in_ewram(p, len) || overlaps(p, len, actor, 0x60) || overlaps(p, len, NAVI_STATS, 0x80)) return 0;
    return p;
}
static uint32_t coll_of(Emu* e, uint32_t actor) { return sub_of(e, actor, 0x54, 0x78); }
static uint32_t ai_of(Emu* e, uint32_t actor) { return sub_of(e, actor, 0x58, 0x70); }

/* a toolkit pointer slot, or 0 */
static uint32_t tk_ptr(Emu* e, const EmuCpu* c, uint32_t off, uint32_t len) {
    uint32_t p = rd32(e, c->r[10] + off);
    return in_ewram(p, len) ? p : 0;
}

static struct RomChipRecord44 g_records[CHIP_IDS]; /* only the records in use are filled */

static const struct RomChipRecord44* record(Emu* e, uint32_t id) {
    if (!read_src(e, CHIP_TABLE + 0x2C * id, 0x2C, (uint8_t*) &g_records[id], 0x2C)) return NULL;
    return &g_records[id];
}
static uint32_t chip8(Emu* e, uint32_t id, uint32_t off) { return rd8(e, CHIP_TABLE + 0x2C * id + off); }
static uint32_t chip_raw_power(Emu* e, uint32_t id) { return rd16(e, CHIP_TABLE + 0x2C * id + 0x1A); }

/* ---- navi stats ---- */

/* 0x0800D742 */
static void s_d742(Sim* s) {
    uint32_t off = 0x40u * s->c->r[0];
    s->c->r[0] = NAVI_STATS + off;
    s->c->r[1] = NAVI_STATS;
    f_add(s, off, NAVI_STATS);
}

/* 0x0800D7CA (r1 = offset): the actor's side's stat byte */
static void s_d7ca(Sim* s) {
    const uint32_t w[2] = { s->c->r[6], s->c->r[14] };
    uint32_t off = s->c->r[1];
    push(s, w, 2);
    s->c->r[0] = rd8(s->e, s->c->r[5] + 0x16);
    s->c->r[14] = 0x0800D7D5u;
    s_d742(s);
    s->c->r[0] = rd8(s->e, s->c->r[0] + off);
    pop(s, 2);
}

/* 0x0800D772 (r0 = side, r1 = offset) */
static void s_d772(Sim* s) {
    const uint32_t w[2] = { s->c->r[6], s->c->r[14] };
    uint32_t off = s->c->r[1];
    push(s, w, 2);
    s->c->r[14] = 0x0800D77Bu;
    s_d742(s);
    s->c->r[0] = rd8(s->e, s->c->r[0] + off);
    pop(s, 2);
}

/* 0x0800D7AA (r1 = offset, r2 = value) */
static void s_d7aa(Sim* s) {
    const uint32_t w[3] = { s->c->r[6], s->c->r[7], s->c->r[14] };
    uint32_t off = s->c->r[1], side = rd8(s->e, s->c->r[5] + 0x16);
    push(s, w, 3);
    s->c->r[0] = side;
    s->c->r[14] = 0x0800D7B7u;
    s_d742(s);
    RomGbaNaviStatSetU8(ewram(s->e), NAVI_STATS, side, off, (u8) s->c->r[2]);
    pop(s, 3);
}

static void s_set_stat(Sim* s, uint32_t off, uint32_t val, uint32_t lr) {
    s->c->r[1] = off;
    s->c->r[2] = val;
    s->c->r[14] = lr;
    s_d7aa(s);
}

/* ---- status bits (0x08012F82 / F8C) ---- */

static void s_bits(Sim* s, bool set, uint32_t lr) {
    Emu* e = s->e;
    uint32_t actor = s->c->r[5], coll = rd32(e, actor + 0x54);
    s->c->r[14] = lr;
    if (set) RomStatusSetBits(ewram(e), actor, s->c->r[0]);
    else RomStatusClearBits(ewram(e), actor, s->c->r[0]);
    s->c->r[1] = coll;
    s->c->r[2] = rd32(e, coll + 0x64);
    f_nz(s, s->c->r[2]);
}

/* ---- event flags and the mood ---- */

/* sub_080406A4: push {lr}; TestEventFlagHL(0x11, 0x87). Its own bl's return is
 * read from the ROM (code_03 is shifted in Blue Moon). */
static bool s_locked(Sim* s) {
    Emu* e = s->e;
    uint32_t site = 0x0800C976u; /* the bl to sub_080406A4 in sub_0800C974 */
    uint32_t off = ((rd16(e, site) & 0x7FFu) << 12) | ((rd16(e, site + 2) & 0x7FFu) << 1);
    if (off & 0x400000u) off |= 0xFF800000u;
    uint32_t fn = site + 4 + off;
    uint32_t at = rd32(e, s->c->r[10] + 0x48u) + (MOOD_LOCK_FLAG >> 3);
    uint32_t mask = 0x80u >> (MOOD_LOCK_FLAG & 7);
    push_lr(s);
    s->c->r[14] = (fn + 10) | 1u;
    s->c->r[0] = rd8(e, at);
    s->c->r[1] = mask;
    s->c->r[3] = at;
    f_cv(s, 0, 0);
    f_nz(s, s->c->r[0] & mask);
    pop(s, 1);
    return s->c->r[0] & mask;
}

/* 0x0800C974: r3 = 3 (locked, or the navi stat 0x23 is set) or 0 */
static void s_c974(Sim* s) {
    push_lr(s);
    s->c->r[14] = 0x0800C97Bu;
    if (s_locked(s)) {
        s->c->r[3] = 3;
    } else {
        s->c->r[1] = 0x23;
        s->c->r[14] = 0x0800C987u;
        s_d7ca(s);
        s->c->r[3] = 0;
        f_cmp(s, s->c->r[0], 0);
        f_nz(s, s->c->r[0]);
        if (s->c->r[0]) s->c->r[3] = 3, f_nz(s, 3);
    }
    pop(s, 1);
}

/* 0x0800F4DE BN4_MOOD_SET(r0 = side, r1 = mood) */
static void s_mood_set(Sim* s) {
    Emu* e = s->e;
    uint32_t side = s->c->r[0], mood = s->c->r[1];
    const uint32_t w[2] = { s->c->r[4], s->c->r[14] };
    push(s, w, 2);
    const uint32_t w2[2] = { side, mood };
    push(s, w2, 2);
    s->c->r[14] = 0x0800F4E9u;
    bool locked = s_locked(s);
    pop(s, 2);
    s->c->r[0] = side;
    s->c->r[1] = mood;
    if (!locked) {
        s->c->r[14] = 0x0800F4F1u;
        s_d742(s);
        uint32_t cur = rd8(e, s->c->r[0]);
        uint32_t v = RomMoodSet((u8) cur, (u8) mood, 0);
        if (v != cur) emu_write8(e, s->c->r[0], (uint8_t) v);
        else if (cur) emu_write8(e, s->c->r[0], (uint8_t) mood);
        s->c->r[1] = cur;
        f_nz(s, cur);
    }
    pop(s, 2);
}

/* 0x0800F49C BN4_EMOTION(r0 = side) */
static uint32_t emotion_of(Emu* e, uint32_t side) {
    uint32_t mood = rd8(e, NAVI_STATS + 0x40u * side), form = rd8(e, NAVI_STATS + 0x40u * side + 0x24);
    uint32_t anger = rd16(e, AI_SIDES + 0xC0u * side + 0x2E);
    return RomBattleGetEmotion((u8) mood, (u8) form, (u16) anger);
}

static void s_emotion(Sim* s) {
    Emu* e = s->e;
    uint32_t side = s->c->r[0];
    const uint32_t w[3] = { s->c->r[4], s->c->r[6], s->c->r[14] };
    push(s, w, 3);
    uint32_t mood = rd8(e, NAVI_STATS + 0x40u * side), form = rd8(e, NAVI_STATS + 0x40u * side + 0x24);
    uint32_t anger = rd16(e, AI_SIDES + 0xC0u * side + 0x2E);
    uint32_t r = emotion_of(e, side), r1 = 0;
    f_add(s, 0x40u * side, NAVI_STATS);
    f_add(s, 0xC0u * side, AI_SIDES);
    if (r == ROM_EMOTION_FORM) {
        f_cmp(s, form, 15);
        r1 = form;
    } else {
        f_cv(s, 1, 0);
        s->c->r[3] = anger;
        if (r == ROM_EMOTION_ANGER) f_nz(s, anger);
        else if (r == ROM_EMOTION_EVIL) f_nz(s, mood);
        else if (r == ROM_EMOTION_FULL_SYNCHRO) f_cmp(s, mood, 0xFF);
        else {
            f_cmp(s, mood, 0x41);
            if (r == ROM_EMOTION_ANXIOUS) f_nz(s, 1);
        }
    }
    s->c->r[0] = r;
    s->c->r[1] = r1;
    s->c->r[2] = mood;
    s->c->r[14] = 0x0800F4ADu;
    pop(s, 3);
}

/* ---- the collision region and the passives ---- */

/* 0x08012EF6(r0 = side, r1 = region): the BN4_COLL_MASKS word */
static uint32_t coll_mask(Emu* e, uint32_t table, uint32_t side, uint32_t region) {
    /* RomStatusGetCollMask over a two-word window of the ROM's table */
    uint8_t rom[4];
    uint32_t at = table + region * 8u + side * 4u;
    for (int i = 0; i < 4; ++i) rom[i] = (uint8_t) rd8(e, at + (uint32_t) i);
    return RomStatusGetCollMask(rom, 4, 0x08000000u, 0, 0);
}

static void s_coll_mask(Sim* s) {
    uint32_t side = s->c->r[0], region = s->c->r[1];
    uint32_t table = rd32(s->e, 0x08012F40u);
    s->c->r[0] = coll_mask(s->e, table, side, region);
    s->c->r[1] = region * 8u + side * 4u;
    s->c->r[3] = table;
    f_add(s, region * 8u, side * 4u);
}

/* BN4_COLL_MASKS as RomStatusCollRegionSet reads it: the two entries in use,
 * copied out of the ROM */
static uint8_t g_masks[0x1000];

/* 0x08012ED0 BN4_COLL_REGION_SET(r1, r2 = regions, r3 = field +0x0C) */
static void s_12ed0(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t actor = c->r[5], coll = rd32(e, actor + 0x54), r1 = c->r[1], r2 = c->r[2], r3 = c->r[3];
    uint32_t side = rd8(e, actor + 0x16), raw = rd16(e, actor + 0x2C);
    uint32_t table = rd32(e, 0x08012F40u);
    const uint32_t w[3] = { c->r[4], c->r[7], c->r[14] };
    push(s, w, 3);
    const uint32_t w2[4] = { r2, c->r[6], coll, 0x08012EF5u }; /* sub_08012860's push */
    push(s, w2, 4);
    pop(s, 4);
    for (int k = 0; k < 2; ++k) {
        uint32_t off = (k ? r2 : r1) * 8u + side * 4u;
        for (uint32_t i = 0; i < 4; ++i) g_masks[off + i] = (uint8_t) rd8(e, table + off + i);
    }
    RomStatusCollRegionSet(ewram(e), g_masks, sizeof g_masks, 0x08000000u, actor, r1, r2, (u8) r3);
    c->r[0] = raw;
    c->r[1] = r2 * 8u + side * 4u;
    c->r[3] = table;
    c->r[14] = 0x08012EF5u;
    f_cv(s, 0, 0);
    c->cpsr = nz(c->cpsr, raw << 18);
    pop(s, 3);
}

/* what 0x08012ED0 needs: see the C's difference at 0x08012860 (bits 13..15) */
static bool region_ok(Emu* e, uint32_t actor, uint32_t r1, uint32_t r2) {
    return coll_of(e, actor) && r1 <= 0xFF && r2 <= 0xFF && rd8(e, actor + 0x16) < 2 && !(rd16(e, actor + 0x2C) & 0xE000u);
}

static bool passive_ok(Emu* e, uint32_t actor) {
    return region_ok(e, actor, 1, 2) && ai_of(e, actor);
}

/* the shared body from 0x0800D91E: the decisions are RomBattleApplyNaviPassives' */
static void passives_tail(Sim* s, const struct RomNaviPassiveOut* out) {
    EmuCpu* c = s->c;
    bool air = out->statusBits & 0x20u;
    c->r[0] = 0x20;
    c->r[1] = air;
    s_bits(s, air, air ? 0x0800D92Bu : 0x0800D93Du);
    c->r[14] = air ? 0x0800D92Fu : 0x0800D941u;
    s_c974(s);
    c->r[1] = out->collRegion;
    c->r[2] = 2;
    c->r[14] = air ? 0x0800D937u : 0x0800D949u;
    s_12ed0(s);
    bool fl = out->statusBits & 0x10u;
    c->r[0] = 0x10;
    s_bits(s, fl, fl ? 0x0800D955u : 0x0800D95Bu);
    c->r[0] = 0x02000000u;
    s_bits(s, true, 0x0800D961u);
    bool guard = out->statusBits & 0x40000u;
    c->r[0] = 0x40000u;
    f_cv(s, 0, 0);
    s_bits(s, guard, guard ? 0x0800D96Fu : 0x0800D975u);
    bool armor = out->statusBits & 0x20000u;
    c->r[0] = 0x20000u;
    s_bits(s, armor, armor ? 0x0800D983u : 0x0800D989u);
}

static struct RomNaviBattleStatsTable* stats(Emu* e) {
    return (struct RomNaviBattleStatsTable*) (void*) ram_ptr(e, NAVI_STATS, sizeof(struct RomNaviBattleStatsTable));
}

/* 0x0800D906 */
static void s_d906(Sim* s, bool reset) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t actor = c->r[5], side = rd8(e, actor + 0x16), coll = rd32(e, actor + 0x54);
    struct RomNaviPassiveOut out = { rd32(e, coll + 0x64), 0, 0, 0, 0 };
    if (reset) RomBattleResetFormPassives(stats(e), side, &out);
    else RomBattleApplyNaviPassives(stats(e), side, &out);
    const uint32_t w[3] = { c->r[6], c->r[7], c->r[14] };
    push(s, w, 3);
    uint32_t r6 = NAVI_STATS + 0x40u * side, ai = rd32(e, actor + 0x58);
    c->r[0] = side;
    c->r[14] = reset ? 0x0800D8CBu : 0x0800D90Fu;
    s_d742(s);
    c->r[6] = r6;
    c->r[7] = ai;
    emu_write8(e, ai + 0x0F, out.busterAtk);
    emu_write8(e, ai + 8, out.busterSpd);
    emu_write8(e, ai, out.busterChg);
    c->r[0] = out.busterChg;
    if (reset) {
        emu_write8(e, ai + 5, 0);
        c->r[0] = 0x08000001u;
        s_bits(s, false, 0x0800D8E5u);
        c->r[0] = rd8(e, r6 + 0x28);
        f_cmp(s, c->r[0], 1);
        if (c->r[0] == 1) s_bits(s, true, 0x0800D8F3u);
        /* bl sub_0800B026: coll+0x1C = 0, clear status bit 3 */
        c->r[14] = 0x0800D8F7u;
        push_lr(s);
        c->r[1] = coll;
        emu_write16(e, coll + 0x1C, 0);
        c->r[0] = 8;
        s_bits(s, false, 0x0800B035u);
        pop(s, 1);
        c->r[0] = 0;
        f_nz(s, 0); /* ai+0x5C == 0, else declined */
    }
    passives_tail(s, &out);
    pop(s, 3);
    c->r[6] = w[0];
    c->r[7] = w[1];
}

/* 0x0800DA7E / DA9A / DAB4 / DAD8, entered from the table in 0x0800DA26 */
static void s_passive(Sim* s, uint32_t fn) {
    EmuCpu* c = s->c;
    push_lr(s);
    if (fn == 0x0800DA9Au) {
        c->r[0] = 0x60000u;
        s_bits(s, true, 0x0800DAA3u);
        s_set_stat(s, 1, 1, 0x0800DAABu);
        s_set_stat(s, 4, 1, 0x0800DAB3u);
    } else {
        if (fn == 0x0800DAD8u) {
            c->r[0] = 0x20000u;
            s_bits(s, true, 0x0800DAE1u);
            s_set_stat(s, 1, 1, 0x0800DAE9u);
        }
        c->r[0] = fn == 0x0800DAB4u ? 0x30 : 0x20;
        s_bits(s, true, fn == 0x0800DA7Eu ? 0x0800DA87u : fn == 0x0800DAB4u ? 0x0800DABDu : 0x0800DAEFu);
        c->r[1] = 0x10;
        c->r[2] = 2;
        c->r[3] = 0;
        c->r[14] = fn == 0x0800DA7Eu ? 0x0800DA91u : fn == 0x0800DAB4u ? 0x0800DAC7u : 0x0800DAF9u;
        s_12ed0(s);
        s_set_stat(s, 2, 1, fn == 0x0800DA7Eu ? 0x0800DA99u : fn == 0x0800DAB4u ? 0x0800DACFu : 0x0800DB01u);
        if (fn == 0x0800DAB4u) s_set_stat(s, 3, 1, 0x0800DAD7u);
    }
    pop(s, 1);
}

/* ---- karma ---- */

/* 0x0800F5A6(r0 = side) */
static void s_f5a6(Sim* s) {
    push_lr(s);
    s->c->r[14] = 0x0800F5ADu;
    s_d742(s);
    s->c->r[0] = rd16(s->e, s->c->r[0] + 0x36);
    pop(s, 1);
}

/* 0x08007E46: the battle mode */
static void s_7e46(Sim* s) {
    s->c->r[0] = RomBattleGetMode(ewram(s->e), s->c->r[10]);
}

/* 0x0800802A(r0 = side, r1 = index) */
static void s_802a(Sim* s) {
    uint32_t side = s->c->r[0], idx = s->c->r[1];
    s->c->r[3] = SIDE_COUNTERS + (side << 3);
    f_add(s, SIDE_COUNTERS, side << 3);
    s->c->r[0] = RomBattleSideCounterGet(ewram(s->e), side, idx);
}

/* 0x08008034(r0 = side, r1 = index, r2 = delta) */
static void s_8034(Sim* s) {
    Emu* e = s->e;
    uint32_t side = s->c->r[0], idx = s->c->r[1], delta = s->c->r[2];
    uint32_t base = SIDE_COUNTERS + (side << 3);
    uint32_t sum = rd8(e, base + idx) + delta;
    f_cmp(s, sum, 0xFF);
    if ((int32_t) sum > 0xFF) f_nz(s, 0xFF);
    s->c->r[0] = RomBattleSideCounterAddSat(ewram(e), side, idx, delta);
    s->c->r[3] = base;
}

/* 0x08047694(r0 = bug): r0 = its level (at most 3), r1 = the levels */
static void s_47694(Sim* s) {
    Emu* e = s->e;
    uint32_t id = s->c->r[0], base = rd32(e, s->c->r[10] + 0x64u), v = rd8(e, base + id);
    f_cmp(s, v, 3);
    if (v > 3) f_nz(s, 3);
    s->c->r[0] = RomGbaNaviCustBugLevel(ewram(e), s->c->r[10], id);
    s->c->r[1] = base;
}

/* 0x0802D4D4: recalculates the max HP */
static void s_d4d4(Sim* s, uint32_t delta) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t sl = c->r[10], prog = rd32(e, sl + 0x44u), gs = rd32(e, sl + 0x40u);
    const uint32_t w[4] = { c->r[4], c->r[6], c->r[7], c->r[14] };
    push(s, w, 4);
    c->r[4] = prog;
    c->r[6] = gs;
    c->r[7] = rd16(e, prog + 0x16);
    c->r[0] = 0x0A;
    c->r[14] = (0x0802D4E5u + delta);
    s_47694(s);
    uint32_t bug = c->r[0];
    uint32_t hp = rd16(e, prog + 0x16);
    if (bug) hp = (hp >> 1) ? hp >> 1 : 1;
    hp += rd16(e, rd32(e, sl + 0x6Cu));
    uint32_t old = rd16(e, gs + 0x20);
    RomGbaRecalcMaxHp(ewram(e), sl);
    c->r[2] = sl;
    c->r[3] = old;
    f_cmp(s, hp, old);
    pop(s, 4);
    c->r[4] = w[0];
    c->r[6] = w[1];
    c->r[7] = w[2];
}

/* the max HP 0x0802D4D4 computes must fit a halfword (the C truncates first) */
static bool recalc_ok(Emu* e, const EmuCpu* c, uint32_t hp_drop) {
    uint32_t prog = tk_ptr(e, c, 0x44, 0x2C), gs = tk_ptr(e, c, 0x40, 0x24), nc = tk_ptr(e, c, 0x6C, 4);
    uint32_t bugs = tk_ptr(e, c, 0x64, 0x0C);
    if (!prog || !gs || !nc || !bugs || overlaps(prog, 0x2C, gs, 0x24) || overlaps(nc, 4, prog, 0x2C) ||
        overlaps(nc, 4, gs, 0x24) || overlaps(bugs, 0x0C, prog, 0x2C) || overlaps(bugs, 0x0C, gs, 0x24))
        return false;
    uint32_t hp = (rd16(e, prog + 0x16) - hp_drop) & 0xFFFFu;
    if (rd8(e, bugs + 0x0A)) hp = (hp >> 1) ? hp >> 1 : 1;
    return hp + rd16(e, nc) <= 0xFFFF;
}

/* 0x08007DC0(r0 = encounter record): as BattleScaleByPlaythrough in custom_screen.c */
static void s_7dc0(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    push_lr(s);
    uint32_t rec = c->r[0], base = rd8(e, rec + 2), fl = rd8(e, rec + 6), r = base;
    if (fl & 0x80u) {
        c->r[1] = fl;
        c->r[2] = 0x80u;
    } else {
        uint32_t p = rd8(e, rd32(e, c->r[10] + 0x44u) + 0x0Du);
        c->r[1] = 0x3Cu * (p < 2 ? p : 2);
        c->r[2] = 0x3Cu;
        r = base + c->r[1];
        if (r > 0xFF) r = 0xFF;
    }
    c->r[0] = r;
    c->r[3] = r;
    pop(s, 1);
}

static bool enc_ok(Emu* e, uint32_t st) {
    uint32_t enc = rd32(e, st + 0x3C);
    return in_rom(enc) || in_ewram(enc, 8);
}

/* 0x0800F5BC(r0 = side): the side's karma after the battle */
static bool karma_update_ok(Emu* e, const EmuCpu* c) {
    uint32_t side = c->r[0], st = tk_ptr(e, c, 0x18, 0x60), prog = tk_ptr(e, c, 0x44, 0x2C);
    return side < 2 && st && prog && enc_ok(e, st);
}

static void s_f5bc(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t side = c->r[0], sl = c->r[10];
    const uint32_t w[2] = { c->r[4], c->r[14] };
    push(s, w, 2);
    const uint32_t frame[3] = { side, 0, 0 };
    push(s, frame, 3);
    uint32_t fp = c->r[13]; /* [fp] = side, [fp+4] = karma, [fp+8] = copy */
    c->r[14] = 0x0800F5C7u;
    s_f5a6(s);
    uint32_t karma = c->r[0];
    emu_write32(e, fp + 4, karma);
    emu_write32(e, fp + 8, karma);
    uint32_t st = rd32(e, sl + 0x18u), flags = rd8(e, rd32(e, st + 0x3C) + 6);
    struct RomKarmaUpdateInput in;
    memset(&in, 0, sizeof in);
    in.curKarma = (u16) karma;
    in.recordFlags = (u8) flags;
    in.bgOrMode = rd8(e, st + 0x0F);
    c->r[1] = flags;
    c->r[2] = 0x40;
    f_nz(s, flags & 0x40u);
    uint32_t v = karma; /* the value stored at [fp+4] */
    if (!(flags & 0x40u)) {
        c->r[14] = 0x0800F5DDu;
        s_7e46(s);
        f_cmp(s, c->r[0], 0x46);
        if (c->r[0] < 0x46) {
            c->r[0] = side;
            c->r[1] = 1;
            c->r[14] = 0x0800F5E9u;
            s_802a(s);
            in.darkAttackUsed = (u8) c->r[0];
            bool done = false;
            if (c->r[0]) {
                c->r[1] = karma >= 500 ? 500 : 470;
                v = karma >= 500 ? 480 : karma >= 470 ? karma - 10 : karma - 1;
                done = true;
            }
            if (!done) {
                c->r[0] = side;
                c->r[1] = 2;
                c->r[14] = 0x0800F617u;
                s_802a(s);
                in.darkSupportUsed = (u8) c->r[0];
                if (c->r[0]) {
                    c->r[1] = karma >= 500 ? 500 : 470;
                    v = karma >= 500 ? 480 : karma >= 470 ? karma - 4 : karma - 1;
                    done = true;
                }
            }
            if (!done) {
                c->r[0] = side;
                c->r[1] = 0x1E;
                c->r[14] = 0x0800F645u;
                s_d772(s);
                in.soulUsed = (u8) c->r[0];
                if (!c->r[0]) {
                    c->r[1] = 500;
                    if (karma >= 500) {
                        emu_write32(e, fp + 8, karma);
                        c->r[0] = side;
                        c->r[1] = 0x20;
                        c->r[14] = 0x0800F65Du;
                        s_d772(s);
                        in.lightBonusFlag = (u8) c->r[0];
                        v = karma + (c->r[0] ? 1 : 0);
                    } else {
                        c->r[1] = 300;
                        v = karma + (karma >= 300 ? 1 : 0);
                    }
                } else {
                    c->r[14] = 0x0800F67Bu;
                    s_7e46(s);
                    emu_write32(e, fp + 8, karma);
                    uint32_t prog = rd32(e, sl + 0x44u);
                    in.baseMaxHp = (u16) rd16(e, prog + 0x16);
                    uint32_t hp4 = (uint32_t) in.baseMaxHp + 4, q = hp4 / 5;
                    c->r[0] = q;
                    c->r[1] = hp4 % 5;
                    c->r[3] = q;
                    const uint32_t pushed[1] = { q };
                    push(s, pushed, 1);
                    c->r[4] = st;
                    c->r[0] = rd32(e, st + 0x3C);
                    c->r[14] = 0x0800F69Bu;
                    s_7dc0(s);
                    in.scaledBgOrMode = c->r[0];
                    c->r[1] = c->r[0];
                    c->r[0] = q;
                    pop(s, 1);
                    v = karma + (q > in.scaledBgOrMode ? 1 : 3);
                }
            }
            emu_write32(e, fp + 4, v);
        }
    }
    u32 out = RomKarmaPostBattleUpdate(&in);
    if ((int32_t) v < 0) {
        f_cmp(s, v, 0);
        f_nz(s, 0);
    } else {
        f_cmp(s, v, 1000);
        c->r[1] = 1000;
        if ((int32_t) v > 1000) f_add(s, 1000, 0);
    }
    c->r[0] = out;
    pop(s, 3);
    pop(s, 2);
    c->r[4] = w[0];
}

/* 0x0800F6C4(r0 = side): a dark chip costs 1 max HP */
static bool drain_ok(Emu* e, const EmuCpu* c) {
    uint32_t side = c->r[0], st = tk_ptr(e, c, 0x18, 0x60), prog = tk_ptr(e, c, 0x44, 0x2C);
    if (side > 0xFF || !st || !enc_ok(e, st)) return false;
    if ((rd8(e, rd32(e, st + 0x3C) + 6) & 0x40u) || rd8(e, st + 0x0F) >= 0x46) return true;
    if (!rd8(e, SIDE_COUNTERS + side * 8 + 1) && !rd8(e, SIDE_COUNTERS + side * 8 + 2)) return true;
    if (!prog) return false;
    if (rd16(e, prog + 0x2A) >= 0x1F3 || rd16(e, prog + 0x16) <= 1) return true;
    uint32_t actor = rd32(e, st + 0x44);
    return in_ewram(actor, 0x60) && !overlaps(actor, 0x60, st, 0x60) && !overlaps(actor, 0x60, prog, 0x2C) &&
           !overlaps(st, 0x60, prog, 0x2C) && recalc_ok(e, c, 1);
}

static void s_f6c4(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t side = c->r[0], sl = c->r[10];
    const uint32_t w[3] = { c->r[4], c->r[5], c->r[14] };
    push(s, w, 3);
    c->r[5] = side;
    f_cv(s, 0, 0); /* adds r5, r0, #0 */
    uint32_t st = rd32(e, sl + 0x18u), flags = rd8(e, rd32(e, st + 0x3C) + 6);
    c->r[4] = st;
    c->r[1] = flags;
    c->r[2] = 0x40;
    f_nz(s, flags & 0x40u);
    if (flags & 0x40u) goto out;
    c->r[14] = 0x0800F6DBu;
    s_7e46(s);
    uint32_t mode = c->r[0];
    f_cmp(s, mode, 0x46);
    if (mode >= 0x46) goto out;
    c->r[0] = side;
    c->r[1] = 1;
    c->r[14] = 0x0800F6E7u;
    s_802a(s);
    uint32_t atk = c->r[0], sup = 0;
    f_nz(s, atk);
    if (!atk) {
        c->r[0] = side;
        c->r[1] = 2;
        c->r[14] = 0x0800F6F3u;
        s_802a(s);
        sup = c->r[0];
        f_nz(s, sup);
        if (!sup) goto out;
    }
    uint32_t prog = rd32(e, sl + 0x44u);
    uint32_t drained = rd16(e, prog + 0x2A), base = rd16(e, prog + 0x16);
    c->r[3] = prog;
    c->r[1] = drained;
    c->r[2] = 0x1F3;
    f_cmp(s, drained, 0x1F3);
    if (drained >= 0x1F3) goto out;
    c->r[0] = base;
    f_cmp(s, base, 1);
    if (base <= 1) goto out;
    u16 hp = (u16) base, dr = (u16) drained;
    if (!RomDarkChipDrainMaxHp(&hp, &dr, (u8) flags, mode, (u8) atk, (u8) sup)) goto out;
    emu_write16(e, prog + 0x16, hp);
    emu_write16(e, prog + 0x2A, dr);
    c->r[0] = hp;
    c->r[1] = dr;
    f_add(s, drained, 1);
    c->r[14] = 0x0800F717u;
    s_d4d4(s, emu_read16(e, 0x0802D4D6u) == 0x4652u ? 0 : 4);
    uint32_t gs = rd32(e, sl + 0x40u), max = rd16(e, gs + 0x22), actor = rd32(e, rd32(e, sl + 0x18u) + 0x44);
    c->r[3] = gs;
    c->r[0] = max;
    c->r[2] = actor;
    emu_write16(e, actor + 0x26, (uint16_t) max);
    uint32_t cur = rd16(e, st + 0x34);
    c->r[1] = cur;
    f_cmp(s, cur, max);
    if (cur > max) {
        emu_write16(e, actor + 0x24, (uint16_t) max);
        emu_write16(e, st + 0x34, (uint16_t) max);
    }
out:
    pop(s, 3);
    c->r[4] = w[0];
    c->r[5] = w[1];
}

/* ---- BN4_FIND_PLAYER and BN4_CHIP_POWER ---- */

/* 0x0800C456(r0 = side): as soul_rules.c's BattleFindPlayer (batch N8) */
static void s_find_player(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t side = c->r[0];
    const uint32_t w[2] = { c->r[4], c->r[14] };
    push(s, w, 2);
    uint32_t st = rd32(e, c->r[10] + 0x18u), own = rd8(e, st + 0xD);
    void* opp[3];
    for (int i = 0; i < 3; ++i) opp[i] = (void*) (uintptr_t) rd32(e, st + 0x48 + 4u * (uint32_t) i);
    void* player = (void*) (uintptr_t) rd32(e, st + 0x44);
    uint32_t r = (uint32_t) (uintptr_t) RomBattleFindPlayer((u8) side, (u8) own, player, opp);
    if (side == own) {
        f_nz(s, 0);
        c->r[1] = 0;
        c->r[3] = st;
    } else {
        int i = 0;
        while (i < 3 && !opp[i]) ++i;
        if (i == 0) f_add(s, st, 0x48), f_nz(s, r);
        else if (i < 3) f_cmp(s, (uint32_t) i, 3), f_nz(s, r);
        else f_cmp(s, 3, 3);
        c->r[1] = (uint32_t) i;
        c->r[3] = st + 0x48 + 4u * (uint32_t) i;
    }
    c->r[0] = r;
    pop(s, 2);
}

enum {
    POW_MAXHP500 = 0x0801944C,
    POW_MISSING = 0x080195AE,
    POW_COUNTER1 = 0x080195CE,
    POW_COUNTER2 = 0x08019606,
    POW_HPMOD = 0x0801963E,
    POW_HALFHP = 0x08019654,
};

/* The handler of a power of 1000 or more that the wrapper models, or 0 (the
 * SP, deletion-time and hole-panel handlers stay in the asm). */
static uint32_t power_handler(Emu* e, const EmuCpu* c, uint32_t id, uint32_t side) {
    uint32_t idx = chip_raw_power(e, id) - 1000;
    if (idx > 50 || side > 1) return 0;
    uint32_t h = rd32(e, POWER_TABLE + 4 * idx);
    uint32_t st = tk_ptr(e, c, 0x18, 0x60);
    if (h == POW_COUNTER1 || h == POW_COUNTER2) return h;
    if (!st || (h != POW_MAXHP500 && h != POW_MISSING && h != POW_HPMOD && h != POW_HALFHP)) return 0;
    /* every actor the handler can read, and a player where it needs one */
    for (uint32_t i = 0; i < 4; ++i) {
        uint32_t a = rd32(e, st + 0x44 + 4 * i);
        if (a && !in_ewram(a, 0x60)) return 0;
    }
    uint32_t mode = rd8(e, st + 0x0F);
    if ((h == POW_MAXHP500 || h == POW_HALFHP) && mode >= 0x46) {
        uint32_t want = side ^ 1u, own = rd8(e, st + 0xD);
        uint32_t found = want == own ? rd32(e, st + 0x44) : (rd32(e, st + 0x48) | rd32(e, st + 0x4C) | rd32(e, st + 0x50));
        if (!found) return 0; /* the asm would read the BIOS */
    }
    return h;
}

static bool power_ok(Emu* e, const EmuCpu* c, uint32_t id, uint32_t side) {
    if (id == 0xFFFF) return true;
    if (id >= CHIP_IDS || side > 0xFF) return false;
    return chip_raw_power(e, id) < 1000 || power_handler(e, c, id, side);
}

/* the handlers, with the C's values */
static void s_power_handler(Sim* s, uint32_t h) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t sl = c->r[10], side = c->r[1];
    u8* ew = ewram(e);
    switch (h) {
    case POW_MAXHP500: {
        const uint32_t w[2] = { c->r[4], c->r[14] };
        push(s, w, 2);
        c->r[4] = side;
        c->r[14] = 0x08019455u;
        s_7e46(s);
        f_cmp(s, c->r[0], 0x46);
        if (c->r[0] < 0x46) {
            uint32_t st = rd32(e, sl + 0x18u), best = 0;
            int32_t n = 3 - (int32_t) (2 * side);
            uint32_t at = st + 0x48, r2 = 0;
            do {
                r2 = rd32(e, at);
                if (r2) {
                    r2 = rd16(e, r2 + 0x24);
                    if (r2 >= best) best = r2;
                }
                at += 4;
            } while (--n > 0);
            uint32_t v = RomGbaChipPower_MaxHp500(ew, sl, side, 0);
            f_add(s, v, 0);
            c->r[0] = v;
            c->r[1] = (uint32_t) n;
            c->r[2] = 500;
            c->r[3] = best > 500 ? 500 : best;
        } else {
            c->r[0] = 1u ^ side;
            c->r[14] = 0x08019491u;
            s_find_player(s);
            uint32_t opp = c->r[0], hp = rd16(e, opp + 0x24);
            f_cmp(s, hp, 500);
            if (hp > 500) f_add(s, 500, 0);
            c->r[0] = RomGbaChipPower_MaxHp500(ew, sl, side, opp);
            c->r[1] = 500;
        }
        pop(s, 2);
        c->r[4] = w[0];
        break;
    }
    case POW_MISSING: {
        const uint32_t w[3] = { c->r[6], c->r[7], c->r[14] };
        push(s, w, 3);
        c->r[6] = c->r[0];
        c->r[7] = side;
        c->r[0] = side;
        f_add(s, side, 0);
        c->r[14] = 0x080195BBu;
        s_find_player(s);
        uint32_t p = c->r[0];
        f_nz(s, p);
        if (p) {
            uint32_t hp = rd16(e, p + 0x24), max = rd16(e, p + 0x26), diff = max - hp;
            c->r[1] = 999;
            f_cmp(s, diff, 999);
            if ((int32_t) diff > 999) f_add(s, 999, 0);
            c->r[0] = RomGbaChipPower_MissingHp(ew, p);
        }
        pop(s, 3);
        c->r[6] = w[0];
        c->r[7] = w[1];
        break;
    }
    case POW_COUNTER1:
    case POW_COUNTER2: {
        uint32_t base = h == POW_COUNTER1 ? 100 : 200, r0 = c->r[0];
        push_lr(s);
        const uint32_t w[2] = { r0, side };
        push(s, w, 2);
        c->r[14] = h == POW_COUNTER1 ? 0x080195D7u : 0x0801960Fu;
        bool locked = s_locked(s);
        pop(s, 2);
        c->r[0] = r0;
        c->r[1] = side;
        u32 v = RomGbaChipPower_CounterTier(ew, sl, side, base);
        if (locked) {
            v = base + 200;
            f_add(s, 200, base == 100 ? 100 : 200);
        } else {
            uint32_t rec = 0x0203BE70u + side * 8;
            int32_t n = (int16_t) rd16(e, rec + 2);
            v = base + (n <= 9 ? 0 : (uint32_t) ((n > 100 ? 100 : n) / 10) * 40);
            c->r[2] = side * 8;
            c->r[3] = rec;
            c->r[1] = (uint32_t) n;
            f_cmp(s, (uint32_t) n, 9);
            if (n > 9) {
                uint32_t m = (uint32_t) (n > 100 ? 100 : n);
                c->r[1] = 40;
                c->r[3] = m / 10;
                f_add(s, m / 10 * 40, base);
            }
        }
        c->r[0] = v;
        pop(s, 1);
        break;
    }
    case POW_HPMOD: {
        push_lr(s);
        c->r[0] = side;
        f_add(s, side, 0);
        c->r[14] = 0x08019647u;
        s_find_player(s);
        uint32_t p = c->r[0];
        f_nz(s, p);
        if (p) {
            uint32_t hp = rd16(e, p + 0x24);
            c->r[0] = RomGbaChipPower_HpMod100(ew, p);
            c->r[1] = hp % 100;
            c->r[3] = hp / 100;
            f_add(s, hp % 100, 0);
        }
        pop(s, 1);
        break;
    }
    case POW_HALFHP: {
        const uint32_t w[2] = { c->r[4], c->r[14] };
        push(s, w, 2);
        c->r[4] = side;
        c->r[14] = 0x0801965Du;
        s_7e46(s);
        f_cmp(s, c->r[0], 0x46);
        uint32_t opp = 0, best = 0;
        bool have = true;
        if (c->r[0] < 0x46) {
            uint32_t st = rd32(e, sl + 0x18u), r3 = 0;
            for (uint32_t i = 0; i < 3; ++i) {
                r3 = rd32(e, st + 0x48 + 4 * i);
                if (r3) {
                    r3 = rd16(e, r3 + 0x26);
                    if (r3 >= best) best = r3;
                }
            }
            c->r[2] = st + 0x54;
            c->r[3] = r3;
        } else {
            c->r[0] = 1u ^ side;
            c->r[14] = 0x0801968Bu;
            s_find_player(s);
            opp = c->r[0];
            f_nz(s, opp);
            have = opp != 0;
            if (have) best = rd16(e, opp + 0x26);
        }
        if (have) {
            c->r[1] = 999;
            f_cmp(s, best >> 1, 999);
            if ((best >> 1) > 999) f_add(s, 999, 0);
        }
        c->r[0] = RomGbaChipPower_HalfMaxHp(ew, sl, opp);
        pop(s, 2);
        c->r[4] = w[0];
        break;
    }
    default:
        break;
    }
}

/* 0x08019348 BN4_CHIP_POWER(r0 = chip, r1 = side) */
static void s_19348(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t id = c->r[0], side = c->r[1];
    const uint32_t w[3] = { c->r[4], c->r[7], c->r[14] };
    push(s, w, 3);
    c->r[7] = id;
    c->r[4] = side;
    c->r[2] = 0xFFFF;
    f_cmp(s, id, 0xFFFF);
    if (id == 0xFFFF) {
        c->r[0] = 0;
        f_nz(s, 0);
    } else {
        uint32_t raw = chip_raw_power(e, id);
        c->r[14] = 0x08019359u;
        c->r[1] = CHIP_TABLE;
        c->r[0] = raw;
        c->r[2] = 1000;
        f_cmp(s, raw, 1000);
        if (raw >= 1000) {
            uint32_t h = rd32(e, POWER_TABLE + 4 * (raw - 1000));
            c->r[2] = h;
            c->r[0] = id;
            c->r[1] = side;
            f_add(s, side, 0);
            c->r[14] = 0x08019372u;
            s_power_handler(s, h);
        }
    }
    pop(s, 3);
    c->r[4] = w[0];
    c->r[7] = w[1];
}

/* ---- BN4_CHIP_ATTACK's callees ---- */

/* 0x080190D0 */
static void s_getchip(Sim* s) {
    uint32_t off = 0x2Cu * s->c->r[0];
    s->c->r[0] = CHIP_TABLE + off;
    s->c->r[1] = CHIP_TABLE;
    s->c->r[2] = 0x2C;
    f_add(s, off, CHIP_TABLE);
}

/* 0x0800C47A / C4C4 (r0 = chip, r1 = form): batch N8's C (soul_rules.c) */
static void s_bonus(Sim* s, bool charge) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t id = c->r[0], soul = c->r[1];
    const uint32_t w[2] = { c->r[4], c->r[14] };
    push(s, w, 2);
    const uint32_t w2[1] = { soul };
    push(s, w2, 1);
    pop(s, 1);
    uint32_t sub = chip8(e, id, 7), f9 = chip8(e, id, 9), r, r1 = CHIP_TABLE, r2 = soul;
    if (charge) {
        r = RomSoulProtoSwordBonus((u8) sub, (u8) f9, (u8) soul);
        if (soul == 6) {
            r1 = f9, r2 = 2;
            if (f9 & 2) {
                r2 = 1;
                if (!(f9 & 1)) r1 = sub;
            }
        }
    } else {
        r = RomSoulChipSpecialBonus((u8) sub, (u8) soul);
        if (soul == 9 || soul == 11 || soul == 7) r1 = sub;
    }
    f_add(s, r, 0);
    c->r[0] = r;
    c->r[1] = r1;
    c->r[2] = r2;
    c->r[14] = charge ? 0x0800C4CFu : 0x0800C485u;
    pop(s, 2);
}

/* 0x0800ECE6 / ECF2 (r0 = chip, r1 = count): a usage table's entry */
static void s_usage_add(Sim* s, uint32_t table) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t off = c->r[0] << 1, at = table + off, old = rd16(e, at);
    c->r[0] = off;
    c->r[2] = table;
    c->r[3] = old + c->r[1];
    f_add(s, old, c->r[1]);
    emu_write16(e, at, (uint16_t) c->r[3]);
}

/* 0x0800EC68 (r0 = chip, r1 = hand flag, r2 = hand count) */
static void s_ec68(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t id = c->r[0], f44 = c->r[1], f3e = c->r[2], actor = c->r[5], sl = c->r[10];
    const uint32_t w[4] = { c->r[4], c->r[6], c->r[7], c->r[14] };
    push(s, w, 4);
    uint32_t own = rd8(e, rd32(e, sl + 0x18u) + 0x0D), side = rd8(e, actor + 0x16);
    c->r[2] = own ^ side;
    c->r[3] = side;
    f_cv(s, 0, 0); /* adds r7, r2, #0 */
    f_nz(s, own ^ side);
    if (own == side) {
        const uint32_t w2[1] = { f44 };
        push(s, w2, 1);
        pop(s, 1);
        uint32_t lib = chip8(e, id, 0x0E), cls = chip8(e, id, 8);
        const struct RomChipRecord44* rec = record(e, id);
        c->r[14] = 0x0800EC81u;
        c->r[0] = id;
        s_getchip(s);
        c->r[1] = f44;
        c->r[2] = 4;
        f_nz(s, lib & 4);
        if (lib & 4) {
            uint32_t delta = cls <= 1 ? ((int32_t) f3e <= 1 ? 1 : 3) : 1;
            bool both = cls <= 2 || cls == 4;
            uint32_t a1 = USAGE_A + (id << 1), old2 = rd16(e, USAGE_B + (id << 1)), old1 = rd16(e, a1);
            RomGbaChipUsageRecord(ewram(e), sl, actor, (u16) id, (u8) f44, (u8) f3e, rec - id, CHIP_IDS);
            f_cv(s, 0, 0);
            if (both) {
                c->r[0] = id << 1;
                c->r[1] = delta;
                c->r[2] = USAGE_B;
                c->r[3] = old2 + delta;
                f_add(s, old2, delta);
                c->r[14] = 0x0800ECE5u;
            } else {
                c->r[2] = cls;
                c->r[3] = old1;
                f_cmp(s, cls, 4);
                c->r[14] = 0x0800ECB3u;
                c->r[0] = CHIP_TABLE + 0x2C * id;
                c->r[1] = CHIP_TABLE;
            }
        }
    }
    pop(s, 4);
}

/* 0x0800ED46: files the combo history and empties it */
static bool flush_ok(Emu* e, uint32_t actor) {
    uint32_t side = rd8(e, actor + 0x16);
    if (side > 1) return false;
    if (rd8(e, HIST_BUF + 16 * side) < 2) return true;
    struct RomChipHistPlan p;
    RomGbaChipHistFlushPlan(ewram(e), actor, &p);
    if (p.none) return true;
    uint32_t w = p.sel >> 2;
    return p.written[w + 2] && p.written[w + 3];
}

static void s_ed46(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t actor = c->r[5], side = rd8(e, actor + 0x16);
    uint32_t hist = HIST_BUF + 16 * side, log = HIST_LOG + 0x84 * side;
    uint8_t* ew = ewram(e);
    const uint32_t w[4] = { c->r[4], c->r[6], c->r[7], c->r[14] };
    push(s, w, 4);
    c->r[13] -= 32;
    uint32_t fp = c->r[13], cnt = rd8(e, hist);
    c->r[0] = cnt;
    c->r[1] = 0x84;
    f_cmp(s, cnt, 2);
    if (cnt >= 2) {
        struct RomChipHistPlan p;
        RomGbaChipHistFlushPlan(ew, actor, &p);
        for (uint32_t i = 0; i < 8; ++i)
            if (p.written[i]) emu_write32(e, fp + 4 * i, p.local[i]);
        for (uint32_t i = 0; i < 2; ++i)
            if (p.written[i * 4 + 3]) c->r[3] = p.local[i * 4 + 1];
        if (p.none) {
            c->r[1] = 0xFF;
            c->r[2] = 0;
            f_cv(s, 1, 0);
        } else {
            c->r[2] = fp + p.sel;
            RomGbaChipHistFlushSelect(ew, actor, &p);
            c->r[14] = 0x0800EDF3u;
            uint32_t prod = (uint32_t) (int32_t) (int8_t) rd8(e, hist + 2);
            c->r[1] = prod;
            uint32_t n = rd8(e, log);
            f_cmp(s, n, 8);
            if (n < 8) {
                c->r[0] = hist + 2;
                c->r[1] = log + 4 + 16 * n;
                c->r[2] = 0x0C;
                /* bl CopyHalfwords(r0, r1, 12) */
                c->r[14] = 0x0800EE13u;
                const uint32_t q[5] = { c->r[0], c->r[1], c->r[2], c->r[3], c->r[14] };
                push(s, q, 5);
                for (uint32_t i = 0; i < 12; i += 2) emu_write16(e, c->r[1] + i, (uint16_t) rd16(e, c->r[0] + i));
                pop(s, 5);
                c->r[14] = 0x0800098Fu;
                uint32_t n2 = rd8(e, log);
                emu_write8(e, log, (uint8_t) (n2 + 1));
                f_add(s, n2, 1);
            }
        }
    }
    RomGbaChipHistFlushReset(ew, actor);
    c->r[0] = 0xFFFFFFFFu;
    f_nz(s, 0xFFFFFFFFu);
    c->r[13] += 32;
    pop(s, 4);
}

/* 0x0800ECFE (r0 = chip): the chip's place in the combo history */
static void hist_flush_cb(void* ctx) {
    Sim* s = ctx;
    s_ed46(s);
}

static bool combo_ok(Emu* e, uint32_t actor, uint32_t id) {
    uint32_t side = rd8(e, actor + 0x16);
    if (side > 1 || id >= CHIP_IDS) return false;
    uint32_t hist = HIST_BUF + 16 * side;
    bool flush = !(chip8(e, id, 0x0E) & 4) || (rd8(e, hist) && rd16(e, actor + 0x12) != rd16(e, hist + 2));
    return !flush || flush_ok(e, actor);
}

static void s_ecfe(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t id = c->r[0], actor = c->r[5], side = rd8(e, actor + 0x16), hist = HIST_BUF + 16 * side;
    const struct RomChipRecord44* rec = record(e, id);
    const uint32_t w[3] = { c->r[6], c->r[7], c->r[14] };
    push(s, w, 3);
    c->r[6] = id;
    c->r[14] = 0x0800ED07u;
    s_getchip(s);
    bool tracked = chip8(e, id, 0x0E) & 4;
    c->r[1] = chip8(e, id, 0x0E);
    c->r[2] = 4;
    f_nz(s, c->r[1] & 4);
    uint32_t cnt = rd8(e, hist), tile = rd16(e, actor + 0x12);
    f_cv(s, 0, 0);
    if (tracked) {
        c->r[7] = hist;
        c->r[0] = cnt;
        if (cnt && tile != rd16(e, hist + 2)) c->r[14] = 0x0800ED2Bu;
    } else {
        c->r[14] = 0x0800ED45u;
    }
    RomGbaChipComboHistPush(ewram(e), actor, (u16) id, rec - id, CHIP_IDS, hist_flush_cb, s);
    if (tracked) {
        uint32_t n = (rd8(e, hist) - 1) & 0xFF; /* the count before this push */
        c->r[0] = 0x1E;
        c->r[1] = 2 * n + 4;
        f_add(s, n, 1);
        f_nz(s, 0x1E);
    }
    pop(s, 3);
    c->r[6] = w[0];
    c->r[7] = w[1];
}

/* 0x0800C67E: clears the emotion history buffer (the C's writes; the pushes
 * are those of ZeroFillByWord) */
static void c67e_stack(Sim* s) {
    EmuCpu* c = s->c;
    push_lr(s);
    c->r[0] = EMOTION_BUF;
    c->r[1] = 0x300;
    c->r[14] = 0x0800C68Bu;
    const uint32_t q[5] = { c->r[0], c->r[1], c->r[2], c->r[3], c->r[14] };
    push(s, q, 5);
    const uint32_t zero[1] = { 0 };
    push(s, zero, 1);
    pop(s, 6);
    c->r[14] = 0x0800094Fu;
    pop(s, 1);
    c->r[0] = 0xB3;
    c->r[1] = EMOTION_BUF + 0x180;
    f_cv(s, 0, 0);
    f_nz(s, 0xB3);
}

static void s_c67e(Sim* s) {
    c67e_stack(s);
    RomGbaResetEmotionHistBuf(ewram(s->e));
}

/* 0x0800C5EA: ends anger. RomGbaClearAngerState does the writes and calls
 * back for the mood. */
static void anger_mood_cb(u32 side, u32 mood, void* ctx) {
    Sim* s = ctx;
    s->c->r[0] = side;
    s->c->r[1] = mood;
    s->c->r[14] = 0x0800C60Du;
    s_mood_set(s);
}

static void s_c5ea(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t actor = c->r[5], coll = rd32(e, actor + 0x54);
    push_lr(s);
    c->r[0] = 1u << 21;
    f_cv(s, 0, 0);
    uint32_t after = rd32(e, coll + 0x64) & ~(1u << 21);
    c->r[1] = coll;
    c->r[2] = after;
    f_nz(s, after);
    c->r[14] = 0x0800C5F9u;
    c67e_stack(s);
    c->r[14] = 0x0800C5F9u;
    RomGbaClearAngerState(ewram(e), actor, anger_mood_cb, s);
    pop(s, 1);
}

static bool anger_ok(Emu* e, uint32_t actor) {
    uint32_t coll = coll_of(e, actor), ai = ai_of(e, actor);
    return coll && ai && rd8(e, actor + 0x16) < 2 && !overlaps(coll, 0x78, EMOTION_BUF, 0x300) &&
           !overlaps(ai, 0x70, EMOTION_BUF, 0x300) && !overlaps(actor, 0x60, EMOTION_BUF, 0x300) && !overlaps(ai, 0x70, coll, 0x78);
}

/* ---- BN4_CHIP_ATTACK ---- */

static bool attack_ok(Emu* e, const EmuCpu* c) {
    uint32_t actor = c->r[5], atk = c->r[7], use = c->r[0] & 0xFF;
    uint32_t coll = coll_of(e, actor), ai = ai_of(e, actor), st = tk_ptr(e, c, 0x18, 0x60);
    if (!coll || !ai || !st || !anger_ok(e, actor) || !in_ewram(atk, 0x18) || !enc_ok(e, st)) return false;
    uint32_t side = rd8(e, actor + 0x16);
    if (side > 1) return false;
    if (overlaps(atk, 0x18, CHIP_QUEUES, 0xA0) || overlaps(atk, 0x18, NAVI_STATS, 0x80) || overlaps(atk, 0x18, actor, 0x60) ||
        overlaps(atk, 0x18, coll, 0x78) || overlaps(atk, 0x18, ai + 0x2C, 4) || overlaps(atk, 0x18, st, 0x60) ||
        overlaps(st, 0x60, coll, 0x78) || overlaps(st, 0x60, ai, 0x70))
        return false;
    uint32_t q = CHIP_QUEUES + 0x50 * side, cur = rd8(e, q);
    if (cur > 5) return false;
    uint32_t id = rd16(e, q + 2 + 2 * cur);
    if (id >= CHIP_IDS) return false;
    if (id == 0xBC && !power_ok(e, c, id, side)) return false;
    /* the two PlaySoundEffect paths stay in the asm */
    uint32_t form = rd8(e, NAVI_STATS + 0x40 * side + 0x24);
    if (use && (RomSoulChipSpecialBonus((u8) chip8(e, id, 7), (u8) form) & 0x8000u)) return false;
    if ((chip8(e, id, 9) & 2) && emotion_of(e, side) == ROM_EMOTION_FULL_SYNCHRO) return false;
    return combo_ok(e, actor, id);
}

/* 0x0800D4B4 (r0 = use flag, r5 = actor, r7 = the attack struct). The order of
 * the calls is RomGbaChipAttackResolve's; its hand address and encounter test
 * differ from the ROM (see the batch report), so the body is composed here. */
static void s_d4b4(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t actor = c->r[5], atk = c->r[7], sl = c->r[10];
    const uint32_t w[4] = { c->r[4], c->r[6], c->r[7], c->r[14] };
    push(s, w, 4);
    const uint32_t r8 = c->r[8], r9 = c->r[9];
    const uint32_t w2[2] = { r8, r9 };
    push(s, w2, 2);
    emu_write8(e, atk + 4, (uint8_t) c->r[0]);
    uint32_t side = rd8(e, actor + 0x16);
    uint32_t hand = CHIP_QUEUES + 0x50 * side;
    f_add(s, 0x50 * side, CHIP_QUEUES);
    c->r[6] = hand;
    uint32_t cur = rd8(e, hand), slot = hand + 2 + 2 * cur, id = rd16(e, slot);
    c->r[9] = cur;
    c->r[4] = slot;
    c->r[0] = id;
    c->r[1] = CHIP_QUEUES;
    c->r[14] = 0x0800D4C5u;
    emu_write16(e, atk + 0x14, (uint16_t) id);
    f_cmp(s, id, 0xBC);
    if (id == 0xBC) {
        c->r[1] = rd8(e, actor + 0x16);
        c->r[14] = 0x0800D4DFu;
        s_19348(s);
    } else {
        c->r[0] = rd16(e, slot + 0x0C);
    }
    emu_write16(e, atk + 8, (uint16_t) c->r[0]);
    c->r[0] = rd16(e, slot + 0x18);
    c->r[1] = rd16(e, slot + 0x24);
    f_add(s, c->r[0], c->r[1]);
    c->r[0] += c->r[1];
    emu_write16(e, atk + 6, (uint16_t) c->r[0]);
    c->r[0] = rd16(e, atk + 0x14);
    c->r[1] = rd8(e, hand + cur + 0x44);
    c->r[2] = rd8(e, hand + cur + 0x3E);
    c->r[14] = 0x0800D4FFu;
    s_ec68(s);
    c->r[0] = rd16(e, atk + 0x14);
    c->r[14] = 0x0800D505u;
    s_getchip(s);
    uint32_t rec = c->r[0];
    c->r[8] = slot;
    c->r[4] = rec;
    emu_write16(e, atk + 0x0A, (uint16_t) rd8(e, rec + 0x0A));
    emu_write8(e, atk + 2, (uint8_t) rd8(e, rec + 4));
    emu_write8(e, atk + 3, (uint8_t) rd8(e, rec + 0x0C));
    emu_write32(e, atk + 0x0C, rd32(e, rec + 0x10));
    emu_write8(e, atk + 5, (uint8_t) rd8(e, rec + 0x14));
    c->r[1] = 0x24;
    c->r[14] = 0x0800D523u;
    s_d7ca(s);
    c->r[1] = c->r[0];
    f_add(s, c->r[0], 0);
    c->r[0] = rd16(e, atk + 0x14);
    c->r[2] = rd8(e, atk + 4);
    f_nz(s, c->r[2]);
    if (c->r[2]) {
        c->r[14] = 0x0800D531u;
        s_bonus(s, false);
        c->r[2] = 0x8000u;
        f_nz(s, c->r[0] & 0x8000u);
    } else {
        c->r[14] = 0x0800D549u;
        s_bonus(s, true);
    }
    c->r[1] = rd16(e, atk + 8);
    f_add(s, c->r[1], c->r[0]);
    c->r[1] += c->r[0];
    emu_write16(e, atk + 8, (uint16_t) c->r[1]);
    c->r[0] = rd16(e, atk + 0x14);
    c->r[14] = 0x0800D555u;
    s_getchip(s);
    c->r[1] = rd8(e, c->r[0] + 9);
    c->r[2] = 2;
    f_nz(s, c->r[1] & 2);
    if (c->r[1] & 2) {
        c->r[0] = rd8(e, actor + 0x16);
        c->r[14] = 0x0800D563u;
        s_emotion(s);
        uint32_t emo = c->r[0];
        f_cmp(s, emo, 3);
        if (emo == ROM_EMOTION_ANGER) {
            c->r[14] = 0x0800D581u;
            s_c5ea(s);
            c->r[1] = rd16(e, atk + 8) | 0x8000u;
            c->r[2] = 0x8000u;
            f_nz(s, c->r[1]);
            emu_write16(e, atk + 8, (uint16_t) c->r[1]);
        }
    }
    uint32_t f9 = rd8(e, rec + 9);
    c->r[0] = f9;
    c->r[1] = 4;
    f_nz(s, f9 & 4);
    if (f9 & 4) {
        c->r[0] = rd8(e, actor + 0x16);
        c->r[1] = 6;
        c->r[2] = 1;
        c->r[14] = 0x0800D59Bu;
        s_8034(s);
    }
    uint32_t hflag = rd8(e, hand + cur + 0x44);
    c->r[1] = hflag;
    c->r[2] = 2;
    f_nz(s, hflag & 2);
    if (!(hflag & 2)) {
        f9 = rd8(e, rec + 9);
        c->r[0] = f9 >> 6;
        f_cv(s, (f9 >> 5) & 1, !!(c->cpsr & EMU_CPSR_V));
        f_nz(s, f9 >> 6);
        if (f9 & 0x20) {
            uint32_t sd = rd8(e, actor + 0x16);
            /* bl sub_08008020(side, 2, 1) */
            c->r[14] = 0x0800D5B7u;
            c->r[0] = sd << 3;
            c->r[1] = 2;
            c->r[2] = 1;
            c->r[3] = SIDE_COUNTERS + (sd << 3);
            f_add(s, SIDE_COUNTERS, sd << 3);
            emu_write8(e, c->r[3] + 2, 1);
            uint32_t st = rd32(e, sl + 0x18u), ef = rd8(e, rd32(e, st + 0x3C) + 6);
            c->r[0] = ef;
            c->r[1] = 0x40;
            f_nz(s, ef & 0x40);
            if (!(ef & 0x40)) {
                c->r[0] = rd8(e, actor + 0x16);
                c->r[1] = 0;
                c->r[14] = 0x0800D5CDu;
                s_mood_set(s);
                c->r[14] = 0x0800D5D1u;
                s_c5ea(s);
            }
        }
    }
    c->r[0] = rd16(e, atk + 0x14);
    c->r[14] = 0x0800D5D7u;
    s_ecfe(s);
    c->r[0] = rd8(e, actor + 0x16);
    c->r[14] = 0x0800D5DDu;
    s_f5a6(s);
    uint32_t karma = c->r[0], align = rd8(e, rec + 0x15);
    u8 failed = 0;
    u8 fam = RomChipCheckKarmaUse470((s32) karma, (u8) align, (u8) rd8(e, rec + 0x0B), &failed);
    if (!align) f_cmp(s, 0, 0);
    else f_cmp(s, karma, 470);
    if (failed) {
        emu_write8(e, atk + 3, 4);
        f_nz(s, 0x20);
    }
    c->r[0] = fam;
    c->r[1] = r8;
    c->r[2] = r9;
    c->r[8] = r8;
    c->r[9] = r9;
    pop(s, 2);
    pop(s, 4);
    c->r[4] = w[0];
    c->r[6] = w[1];
    c->r[7] = w[2];
}

/* ---- the Program Advance check ---- */

/* 0x0801F4E4: unlocks the advance in r5+0x3E */
static void s_63b4(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t id = c->r[0];
    const uint32_t w[8] = { c->r[1], c->r[2], c->r[3], c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push(s, w, 8);
    /* the key is the immediate of `movs r2, #key`: 0x64 Red Sun, 0x47 Blue Moon.
     * RomGbaWriteChipKey's isBlueMoon picks 0x47 since Gemini's cprep23 A1 fix
     * (before it the C had the two keys swapped and this passed key == 0x64) */
    uint32_t key = rd8(e, 0x080063C0u);
    uint32_t byte = rd8(e, 0x02000670u + id);
    RomGbaWriteChipKey(ewram(e), c->r[10], id, key == 0x47u);
    f_nz(s, byte ^ key);
    pop(s, 8);
}

static bool key_ok(Emu* e, const EmuCpu* c, uint32_t id) {
    uint32_t keys = rd32(e, c->r[10] + 0x84u);
    return id < CHIP_IDS && keys >= 0x02000000u && keys + id < 0x02040000u && in_ewram(keys & ~3u, 4);
}

static bool unlock_ok(Emu* e, const EmuCpu* c, uint32_t id) {
    uint32_t flags = rd32(e, c->r[10] + 0x48u);
    return RomPaLibraryEventFlag((u16) id) != 0xFFFFu && key_ok(e, c, id) && in_ewram(flags & ~3u, 0x400);
}

static void s_1f4e4(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    push_lr(s);
    uint32_t id = rd16(e, c->r[5] + 0x3E);
    c->r[0] = id;
    c->r[14] = 0x0801F4EDu;
    s_63b4(s);
    id = rd16(e, c->r[5] + 0x3E);
    uint32_t flag = RomPaLibraryEventFlag((u16) id);
    /* bl SetEventFlag(flag) */
    uint32_t at = rd32(e, c->r[10] + 0x48u) + (flag >> 3), mask = 0x80u >> (flag & 7);
    uint32_t v = rd8(e, at) | mask;
    emu_write8(e, at, (uint8_t) v);
    c->r[0] = v;
    c->r[1] = mask;
    c->r[3] = at;
    c->r[14] = 0x0801F4FFu;
    f_cv(s, 0, 0);
    f_nz(s, v);
    pop(s, 1);
}

static bool recipe_at(Emu* e, uint32_t at, struct RomPaRecipe* r) {
    if ((at & 1u) || !in_rom(at)) return false;
    r->count = (u8) rd8(e, at);
    r->kind = (u8) rd8(e, at + 1);
    r->resultChipId = (u16) rd16(e, at + 2);
    for (uint32_t i = 0; i < 5; ++i) r->chipIds[i] = (u16) rd16(e, at + 4 + 2 * i);
    return r->count == 3; /* every recipe of both versions takes 3 chips */
}

/* The first recipe that matches the hand from each place, with RomPaCheckRow /
 * Listed; false if the preconditions fail. Writes nothing. */
static bool pa_ok(Emu* e, const EmuCpu* c) {
    uint32_t actor = c->r[5], st = tk_ptr(e, c, 0x18, 0x60);
    if (!in_ewram(actor, 0x60) || overlaps(actor, 0x60, PA_HAND, 0x60) || !st) return false;
    uint32_t count = rd8(e, actor + 0x12), term = 0;
    while (term < 6 && rd16(e, PA_HAND + 2 * term) != 0xFFFF) ++term;
    if (term == 6 || count > 5) return false;
    u16 ids[8], codes[8];
    for (uint32_t i = 0; i < 8; ++i) {
        uint32_t v = rd16(e, PA_HAND + 2 * i);
        ids[i] = (u16) (i < term ? v & 0x1FF : v);
        codes[i] = (u16) (i < term ? v >> 9 : rd16(e, PA_HAND + 0x30 + 2 * i));
    }
    uint32_t list = rd32(e, 0x0801F4E0u);
    uint32_t pos = 0;
    for (uint32_t rest = count; rest >= 3; --rest, ++pos) {
        for (uint32_t k = 0; k < 128; ++k) {
            uint32_t at = rd32(e, list + 4 * k);
            if (!at) break;
            struct RomPaRecipe r;
            if (!recipe_at(e, at, &r)) return false;
            if (rest < r.count) continue;
            if (r.kind ? !RomPaCheckListed(ids + pos, &r) : !RomPaCheckRow(ids + pos, codes + pos, &r)) continue;
            uint32_t id = r.resultChipId;
            return unlock_ok(e, c, id) && chip_raw_power(e, id) < 1000;
        }
    }
    return true;
}

/* 0x0801F46A / F4B2: r3 = recipe, r4 = place in the hand. The registers as
 * the hooks in custom_screen.c rebuild them; returns the C's answer. */
static uint32_t s_match(Sim* s, const struct RomPaRecipe* r, uint32_t list_at) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t r4 = c->r[4];
    u16 ids[5], codes[5];
    for (uint32_t i = 0; i < 5; ++i) ids[i] = (u16) rd16(e, r4 + 2 * i), codes[i] = (u16) rd16(e, r4 + 0x30 + 2 * i);
    uint32_t i = 0, r1 = 0, r2 = 0;
    if (r->kind) {
        const uint32_t w[3] = { c->r[3], list_at, 0x0801F3D9u };
        push(s, w, 3);
        for (; i < r->count; ++i)
            if (ids[i] != r->chipIds[i]) break;
        r1 = ids[i < r->count ? i : i - 1];
        r2 = 2 * i;
        pop(s, 3);
        c->r[0] = RomPaCheckListed(ids, r);
        c->r[14] = 0x0801F3D9u;
    } else {
        const uint32_t w[3] = { list_at, c->r[7], 0x0801F3D3u };
        push(s, w, 3);
        bool star = false;
        for (; i < r->count; ++i, r2 += 2) {
            if (ids[i] != r->chipIds[0]) {
                r1 = ids[i];
                break;
            }
            int32_t base = codes[0];
            if (base == 0x1A) base = codes[1] ? codes[1] - 1 : 0;
            r1 = (uint32_t) (codes[i] - base) << 1;
            if (r1 != r2) {
                if (codes[i] != 0x1Au || star) break;
                star = true;
            }
        }
        pop(s, 3);
        c->r[0] = RomPaCheckRow(ids, codes, r);
        c->r[14] = 0x0801F3D3u;
    }
    c->r[1] = r1;
    c->r[2] = r2;
    return c->r[0];
}

/* 0x0801F390 BN4_PA_CHECK */
static void s_f390(Sim* s) {
    Emu* e = s->e;
    EmuCpu* c = s->c;
    uint32_t actor = c->r[5], sl = c->r[10];
    const uint32_t w[4] = { c->r[4], c->r[6], c->r[7], c->r[14] };
    push(s, w, 4);
    uint32_t off = 0;
    for (;; off += 2) {
        uint32_t v = rd16(e, PA_HAND + off);
        emu_write16(e, actor + 0x34 + off, (uint16_t) v);
        c->r[0] = v;
        if (v == 0xFFFF) break;
        c->r[1] = v >> 9;
        emu_write16(e, PA_HAND + off, (uint16_t) (v & 0x1FF));
        emu_write16(e, PA_HAND + 0x30 + off, (uint16_t) (v >> 9));
    }
    c->r[2] = 0xFFFF;
    c->r[3] = off;
    uint32_t rest = rd8(e, actor + 0x12), r4 = PA_HAND, list = rd32(e, 0x0801F4E0u), result = 0;
    while (rest >= 3) {
        uint32_t list_at = list, at = rd32(e, list);
        while (at) {
            struct RomPaRecipe r;
            recipe_at(e, at, &r);
            c->r[3] = at;
            c->r[4] = r4;
            c->r[7] = rest;
            c->r[2] = r.count;
            if (rest >= r.count && s_match(s, &r, list_at)) {
                uint32_t start = (rd8(e, actor + 0x12) - rest) & 0xFF;
                emu_write8(e, actor + 0x1B, (uint8_t) start);
                emu_write8(e, actor + 0x1C, r.count);
                emu_write16(e, r4, r.resultChipId);
                emu_write16(e, actor + 0x3E, r.resultChipId);
                c->r[0] = r.resultChipId;
                const uint32_t w2[2] = { c->r[0], c->r[3] };
                push(s, w2, 2);
                c->r[1] = rd8(e, rd32(e, sl + 0x18u) + 0x0D);
                c->r[14] = 0x0801F3F9u;
                c->r[6] = list_at;
                s_19348(s);
                emu_write16(e, r4 + 0x0C, (uint16_t) c->r[0]);
                pop(s, 2);
                emu_write16(e, r4 + 0x24, (uint16_t) chip8(e, r.resultChipId, 7));
                emu_write16(e, r4 + 0x3C, 0);
                RomGbaPaCollapse(ewram(e), r4, rest, r.count, rd8(e, actor + 0x1B));
                /* the registers the asm's loop leaves, which 0x080063B4 pushes */
                c->r[1] = 0xFFFFFFFFu;
                c->r[2] = 0;
                c->r[3] = r4 + 2 * r.count + 2 * rest;
                c->r[4] = r4 + 2 + 2 * rest;
                c->r[6] = list_at;
                c->r[7] = 0u - (start + r.count);
                c->r[14] = 0x0801F453u;
                s_1f4e4(s);
                result = 1;
                goto out;
            }
            list_at += 4;
            at = rd32(e, list_at);
        }
        c->r[3] = 0;
        r4 += 2;
        --rest;
    }
out:
    c->r[0] = result;
    f_nz(s, result);
    if (!result) f_cv(s, 0, 0);
    pop(s, 4);
    c->r[4] = w[0];
    c->r[6] = w[1];
    c->r[7] = w[2];
}

/* ---- the hooks ---- */

#define HOOK_BODY(cond, cycles, mutate, body)        \
    EmuCpu* c = cpu;                                 \
    Sim sim = { emu, cpu }, *s = &sim;               \
    uint32_t ret = c->r[14];                         \
    if (!(cond)) return -1;                          \
    body;                                            \
    if (MUTATE(user)) { mutate; }                    \
    (void) s;                                        \
    c->r[15] = ret;                                  \
    return cycles

#define HOOK(name, cond, cycles, mutate, ...)                                     \
    static int name(Emu* emu, EmuCpu* cpu, void* user) {                          \
        HOOK_BODY(cond, cycles, mutate, __VA_ARGS__);                             \
    }

static void flip(Emu* e, uint32_t a) { emu_write8(e, a, (uint8_t) (emu_read8(e, a) ^ 1u)); }

/* cycles: --hle probe medians where a corpus run reaches the function, else
 * estimates from the instruction counts (docs/tests/hle-c3-b4c.md) */

HOOK(hle_coll_mask, c->r[0] <= 0xFF && c->r[1] <= 0xFF, 28, c->r[0] ^= 1, s_coll_mask(s))
HOOK(hle_region_set, region_ok(emu, c->r[5], c->r[1], c->r[2]), 168, flip(emu, rd32(emu, c->r[5] + 0x54) + 0x58),
     s_12ed0(s))
HOOK(hle_reset_passives, passive_ok(emu, c->r[5]) && !rd32(emu, rd32(emu, c->r[5] + 0x58) + 0x5C), 776,
     flip(emu, rd32(emu, c->r[5] + 0x58) + 8), s_d906(s, true))
HOOK(hle_navi_passives, passive_ok(emu, c->r[5]), 720, flip(emu, rd32(emu, c->r[5] + 0x58) + 8), s_d906(s, false))

static bool soul_table_ok(Emu* e, const EmuCpu* c) {
    uint32_t actor = c->r[5];
    if (!region_ok(e, actor, 0x10, 2)) return false;
    return rd8(e, NAVI_STATS + 0x40 * rd8(e, actor + 0x16) + 0x23) <= 12;
}

/* 0x0800DA26: clears SuperArmor, then the passive of the navi (stat 0x23) */
static void s_da26(Sim* s) {
    EmuCpu* c = s->c;
    const uint32_t w[3] = { c->r[4], c->r[6], c->r[14] };
    push(s, w, 3);
    c->r[0] = 0x20000u;
    s_bits(s, false, 0x0800DA2Fu);
    c->r[1] = 0x23;
    c->r[14] = 0x0800DA35u;
    s_d7ca(s);
    uint32_t id = c->r[0], fn = rd32(s->e, 0x0800DA48u + 4 * id) & ~1u;
    c->r[6] = id << 2;
    f_cv(s, 0, 0);
    f_nz(s, id << 2);
    c->r[1] = rd32(s->e, 0x0800DA48u + 4 * id);
    c->r[14] = 0x0800DA40u;
    if (fn != 0x0800DA7Cu) s_passive(s, fn);
    pop(s, 3);
    c->r[4] = w[0];
    c->r[6] = w[1];
}

HOOK(hle_soul_passives, soul_table_ok(emu, c), 450, c->r[0] ^= 1, s_da26(s))
HOOK(hle_passive_air, region_ok(emu, c->r[5], 0x10, 2), 300, c->r[0] ^= 1, s_passive(s, 0x0800DA7Eu))
HOOK(hle_passive_shoes, region_ok(emu, c->r[5], 0x10, 2), 350, c->r[0] ^= 1, s_passive(s, 0x0800DAB4u))
HOOK(hle_passive_armor, region_ok(emu, c->r[5], 0x10, 2), 390, c->r[0] ^= 1, s_passive(s, 0x0800DAD8u))

HOOK(hle_battle_mode, tk_ptr(emu, c, 0x18, 0x60), 6, c->r[0] ^= 1, s_7e46(s))
HOOK(hle_counter_get, c->r[0] <= 0xFF && c->r[1] <= 0xFF, 14, c->r[0] ^= 1, s_802a(s))
HOOK(hle_counter_add, c->r[0] <= 0xFF && c->r[1] <= 0xFF && !((int32_t) c->r[2] > 0x7FFFFF00), 22,
     c->r[0] ^= 1, s_8034(s))
HOOK(hle_chip_key, key_ok(emu, c, c->r[0]), 28, flip(emu, rd32(emu, c->r[10] + 0x84u) + c->r[0]), s_63b4(s))
HOOK(hle_pa_unlock, in_ewram(c->r[5], 0x60) && unlock_ok(emu, c, rd16(emu, c->r[5] + 0x3E)), 95, c->r[0] ^= 1,
     s_1f4e4(s))
HOOK(hle_pa_check, pa_ok(emu, c), 1200, c->r[0] ^= 1, s_f390(s))
HOOK(hle_karma_update, karma_update_ok(emu, c), 150, c->r[0] ^= 1, s_f5bc(s))
HOOK(hle_dark_drain, drain_ok(emu, c), 80, c->r[0] ^= 1, s_f6c4(s))
HOOK(hle_recalc_hp, recalc_ok(emu, c, 0), 60, flip(emu, rd32(emu, c->r[10] + 0x40u) + 0x22),
     s_d4d4(s, emu_read16(emu, 0x0802D4D6u) == 0x4652u ? 0 : 4))
HOOK(hle_bug_level, c->r[0] <= 0xFF && tk_ptr(emu, c, 0x64, 0x100), 16, c->r[0] ^= 1, s_47694(s))

static int hle_navi_palette(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], ret = c->r[14];
    if (!in_ewram(actor, 0x100)) return -1;
    uint32_t side = rd8(emu, actor + 0x16);
    if (side > 1 || overlaps(actor, 0x100, NAVI_STATS, 0x80)) return -1;
    uint32_t stat = NAVI_STATS + 0x40 * side;
    if (rd8(emu, stat + 0x23)) return -1; /* a Soul navi's palette (sub_0800B95E) */
    Sim sim = { emu, c }, *s = &sim;
    push_lr(s);
    c->r[14] = 0x0800C095u;
    /* bl sub_0800BFFE: RomNaviGetBasePaletteIndex */
    const uint32_t w[2] = { c->r[4], c->r[14] };
    push(s, w, 2);
    c->r[1] = 0x23;
    c->r[14] = 0x0800C007u;
    s_d7ca(s);
    uint32_t alt = rd8(emu, actor + 4), form = 0, mood = 0;
    bool colour = true;
    if (!alt) {
        c->r[1] = 0x24;
        c->r[14] = 0x0800C019u;
        s_d7ca(s);
        form = c->r[0];
        if (form != 0x0F) {
            if (form) {
                colour = false;
            } else {
                c->r[1] = 0;
                c->r[14] = 0x0800C029u;
                s_d7ca(s);
                mood = c->r[0];
                if (mood != 0xFF) {
                    c->r[0] = rd8(emu, actor + 0x16);
                    c->r[14] = 0x0800C035u;
                    s_f5a6(s);
                    /* bl sub_0800C052: push {r4, lr} */
                    const uint32_t q[2] = { 4, 0x0800C039u };
                    push(s, q, 2);
                    pop(s, 2);
                    uint32_t k = c->r[0];
                    c->r[0] = RomKarmaToPaletteIndex((s32) k);
                    c->r[1] = k >= 1000 ? 1000 : k >= 500 ? 500 : 470;
                    c->r[14] = 0x0800C039u;
                }
            }
        }
    }
    int32_t karma = (int32_t) rd16(emu, stat + 0x36);
    uint32_t tone = rd8(emu, stat + 0x27);
    u32 pal = RomNaviGetBasePaletteIndex((u8) alt, (u8) form, (u8) mood, karma, (u8) tone);
    if (colour) {
        c->r[1] = 0x27;
        c->r[14] = 0x0800C041u;
        s_d7ca(s);
        c->r[1] = 5;
    }
    f_add(s, pal, 0);
    c->r[0] = pal;
    pop(s, 2);
    c->r[4] = w[0];
    uint32_t spr = rd8(emu, actor + 2) & 0xF0u;
    RomGbaEnemyApplyNaviPalette(ewram(emu), actor, (u8) pal);
    c->r[3] = actor + spr;
    f_add(s, spr, actor);
    if (MUTATE(user)) flip(emu, actor + spr + 4);
    c->r[14] = 0x0800C099u;
    pop(s, 1);
    c->r[15] = ret;
    return 450;
}

static int hle_stub_zero(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    c->r[0] = RomSoulStubReturnZero();
    c->cpsr = nz(c->cpsr, 0);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = c->r[14];
    return 4;
}

/* 0x08007F6A: compacts the 7-byte battle queue */
static int hle_queue_move_up(Emu* emu, EmuCpu* c, void* user) {
    uint32_t st = tk_ptr(emu, c, 0x18, 0x64), ret = c->r[14];
    if (!st) return -1;
    uint32_t base = st + 0x58, r0 = 0, n = 0;
    for (uint32_t i = 0; i < 7; ++i) {
        r0 = rd8(emu, base + i);
        if (r0 != 0xFF) ++n;
    }
    const uint32_t w[2] = { c->r[4], ret };
    push_words(emu, c->r[13], w, 2);
    RomGbaBattleQueueMoveUp(ewram(emu), c->r[10]);
    if (n < 7) r0 = 0xFF;
    else r0 = rd8(emu, base + 6);
    if (MUTATE(user)) flip(emu, base);
    c->r[0] = r0;
    c->r[1] = base + 7;
    c->r[3] = base + 7;
    c->cpsr = flags_cmp(c->cpsr, 7, 7);
    c->r[15] = ret;
    return 296;
}

HOOK(hle_c5ea, anger_ok(emu, c->r[5]), 2500, flip(emu, rd32(emu, c->r[5] + 0x58) + 1), s_c5ea(s))
HOOK(hle_c67e, true, 2324, flip(emu, EMOTION_BUF), s_c67e(s))

static bool usage_ok(Emu* e, const EmuCpu* c) {
    uint32_t actor = c->r[5];
    return c->r[0] < CHIP_IDS && c->r[2] <= 0xFF && in_ewram(actor, 0x60) && tk_ptr(e, c, 0x18, 0x60);
}
HOOK(hle_usage_record, usage_ok(emu, c), 110, flip(emu, USAGE_B + 2 * (c->r[0] & 0x1FF)), s_ec68(s))
HOOK(hle_usage_add_a, c->r[0] < CHIP_IDS, 12, c->r[3] ^= 1, s_usage_add(s, USAGE_A))
HOOK(hle_usage_add_b, c->r[0] < CHIP_IDS, 12, c->r[3] ^= 1, s_usage_add(s, USAGE_B))
HOOK(hle_combo_push, in_ewram(c->r[5], 0x60) && combo_ok(emu, c->r[5], c->r[0]), 80,
     flip(emu, HIST_BUF + 16 * rd8(emu, c->r[5] + 0x16) + 1), s_ecfe(s))
HOOK(hle_combo_flush, in_ewram(c->r[5], 0x60) && flush_ok(emu, c->r[5]), 120, c->r[0] ^= 1, s_ed46(s))
HOOK(hle_chip_power, power_ok(emu, c, c->r[0], c->r[1]), 79, c->r[0] ^= 1, s_19348(s))
HOOK(hle_chip_attack, attack_ok(emu, c), 800, flip(emu, c->r[7] + 8), s_d4b4(s))

#define ROW(name, addr, delta, first, fn, req, exit) { name, addr##u, delta, first##u, fn, { exit##u }, false, req }

const HleDef hle_defs_soul_battle[] = {
    ROW("StatusCollMask", 0x08012EF6, 0, 0x4B110080, hle_coll_mask, true, 0x08012F00),
    ROW("StatusCollRegionSet", 0x08012ED0, 0, 0x6D6FB590, hle_region_set, true, 0x08012EF4),
    ROW("BattleResetFormPassives", 0x0800D8C2, 0, 0x7DA8B5C0, hle_reset_passives, true, 0x0800D988),
    ROW("BattleApplyNaviPassives", 0x0800D906, 0, 0x7DA8B5C0, hle_navi_passives, false, 0x0800D988),
    ROW("BattleApplySoulPassives", 0x0800DA26, 0, 0x483BB550, hle_soul_passives, false, 0x0800DA40),
    ROW("SoulPassiveAirShoes", 0x0800DA7E, 0, 0x2020B500, hle_passive_air, false, 0x0800DA98),
    ROW("SoulPassiveShoes", 0x0800DAB4, 0, 0x2030B500, hle_passive_shoes, false, 0x0800DAD6),
    ROW("SoulPassiveArmorShoes", 0x0800DAD8, 0, 0x480FB500, hle_passive_armor, false, 0x0800DB00),
    ROW("BattleGetMode", 0x08007E46, 0, 0x69804650, hle_battle_mode, true, 0x08007E4C),
    ROW("BattleSideCounterGet", 0x0800802A, 0, 0x00C04B5F, hle_counter_get, false, 0x08008032),
    ROW("BattleSideCounterAddSat", 0x08008034, 0, 0x00C04B5D, hle_counter_add, false, 0x08008046),
    { "WriteChipKey", 0x080063B4u, 0, 0x4D0BB5FEu, hle_chip_key, { 0x080063C6u }, false, true },
    ROW("PaUnlock", 0x0801F4E4, 0, 0x8FE8B500, hle_pa_unlock, false, 0x0801F4FE),
    { "PaCheck", 0x0801F390u, 0, 0x4C51B5D0u, hle_pa_check, { 0x0801F454u, 0x0801F468u }, false, false },
    { "KarmaPostBattle", 0x0800F5BCu, 0, 0xB083B510u, hle_karma_update, { 0x0800F6C2u }, true, false },
    ROW("DarkChipDrainMaxHp", 0x0800F6C4, 0, 0x1C05B530, hle_dark_drain, false, 0x0800F72E),
    ROW("RecalcMaxHp", 0x0802D4D4, 4, 0x4652B5D0, hle_recalc_hp, false, 0x0802D504),
    ROW("NaviCustBugLevel", 0x08047694, 8, 0x6E494651, hle_bug_level, true, 0x080476A0),
    ROW("NaviApplyPalette", 0x0800C08E, 0, 0xF7FFB500, hle_navi_palette, true, 0x0800C098),
    ROW("SoulStubReturnZero", 0x0800E240, 0, 0x46F72000, hle_stub_zero, false, 0x0800E242),
    ROW("BattleQueueMoveUp", 0x08007F6A, 0, 0x4653B510, hle_queue_move_up, true, 0x08007F98),
    { "ClearAngerState", 0x0800C5EAu, 0, 0x2001B500u, hle_c5ea, { 0x0800C60Cu }, true, false },
    { "ResetEmotionHistBuf", 0x0800C67Eu, 0, 0x48C4B500u, hle_c67e, { 0x0800C696u }, true, true },
    ROW("ChipUsageRecord", 0x0800EC68, 0, 0x1C06B5D0, hle_usage_record, false, 0x0800ECE4),
    ROW("ChipUsageAddA", 0x0800ECE6, 0, 0x4AA10040, hle_usage_add_a, false, 0x0800ECF0),
    ROW("ChipUsageAddB", 0x0800ECF2, 0, 0x4A9F0040, hle_usage_add_b, false, 0x0800ECFC),
    { "ChipComboHistPush", 0x0800ECFEu, 0, 0x1C06B5C0u, hle_combo_push, { 0x0800ED3Eu, 0x0800ED44u }, true, false },
    { "ChipComboHistFlush", 0x0800ED46u, 0, 0xB088B5D0u, hle_combo_flush, { 0x0800EE2Cu }, true, false },
    { "ChipPower", 0x08019348u, 0, 0x1C07B590u, hle_chip_power, { 0x08019372u, 0x08019376u }, true, true },
    { "ChipAttack", 0x0800D4B4u, 0, 0x4641B5D0u, hle_chip_attack, { 0x0800D606u }, true, false },
};
const int hle_n_soul_battle = (int) (sizeof hle_defs_soul_battle / sizeof hle_defs_soul_battle[0]);

/* ---- --hle-fuzz inputs ---- */

#define F_TK (N14_SCRATCH + 0x000u)     /* a copy of the toolkit, 0xA0 bytes */
#define F_ENC (N14_SCRATCH + 0x0A0u)    /* the encounter record */
#define F_ATK (N14_SCRATCH + 0x0B0u)    /* BN4_CHIP_ATTACK's out struct */
#define F_NC (N14_SCRATCH + 0x0C8u)
#define F_BUGS (N14_SCRATCH + 0x0CCu)
#define F_ST (N14_SCRATCH + 0x100u)     /* battle state, to +0x70 */
#define F_ACTOR (N14_SCRATCH + 0x170u)  /* 0x100 bytes */
#define F_COLL (N14_SCRATCH + 0x270u)   /* 0x78 */
#define F_AI (N14_SCRATCH + 0x2E8u)     /* 0x70 */
#define F_PROG (N14_SCRATCH + 0x358u)   /* 0x30 */
#define F_GS (N14_SCRATCH + 0x388u)     /* 0x24 */
#define F_PLAYERS (N14_SCRATCH + 0x3ACu) /* two 0x28-byte "actors": hp at +0x24 */

static void fill(Emu* e, uint32_t at, uint32_t len) {
    for (uint32_t i = 0; i < len; ++i) emu_write8(e, at + i, (uint8_t) frand());
}
static void w8(Emu* e, uint32_t a, uint32_t v) { emu_write8(e, a, (uint8_t) v); }
static void w16(Emu* e, uint32_t a, uint32_t v) { emu_write16(e, a, (uint16_t) v); }
static void w32(Emu* e, uint32_t a, uint32_t v) { emu_write32(e, a, v); }
static uint32_t one_of(const uint32_t* v, uint32_t n) { return v[frand() % n]; }

static uint32_t near(uint32_t at) { return frand() % 2 ? at + frand() % 5 - 2 : frand() % 1200; }

/* a chip whose power is below 1000, or (rarely) one the handlers compute */
static uint32_t fuzz_chip(Emu* e) {
    static uint32_t special[64], n;
    if (!n)
        for (uint32_t id = 1; id < CHIP_IDS && n < 64; ++id) {
            uint32_t p = chip_raw_power(e, id), idx = p - 1000;
            if (p < 1000 || idx > 50) continue;
            uint32_t h = rd32(e, POWER_TABLE + 4 * idx);
            if (h == POW_MAXHP500 || h == POW_MISSING || h == POW_COUNTER1 || h == POW_COUNTER2 || h == POW_HPMOD ||
                h == POW_HALFHP)
                special[n++] = id;
        }
    return n && frand() % 3 == 0 ? special[frand() % n] : 1 + frand() % 0x13F;
}

/* a chip whose raw record has bit `mask` at `off` */
static uint32_t chip_with(Emu* e, uint32_t off, uint32_t mask) {
    for (int k = 0; k < 64; ++k) {
        uint32_t id = 1 + frand() % 0x13F;
        if (chip8(e, id, off) & mask) return id;
    }
    return 1 + frand() % 0x13F;
}

static void fuzz_history(Emu* e, uint32_t side, uint32_t actor) {
    uint32_t hist = HIST_BUF + 16 * side, refs = HIST_REFS + 12 * side;
    fill(e, hist, 16);
    w8(e, hist, frand() % 6);
    w16(e, hist + 2, frand() % 3 ? 0x0101 * (frand() % 3) + 1 : rd16(e, actor + 0x12));
    for (uint32_t i = 0; i < 12; ++i) w8(e, refs + i, frand() % 3 ? frand() % 7 : 0xFF);
    w8(e, HIST_LOG + 0x84 * side, frand() % 4 ? frand() % 8 : 7 + frand() % 3);
}

/* the toolkit stand-in, the battle state, the actor and what hangs off them */
static void fuzz_base(Emu* e, EmuCpu* c, uint32_t sl) {
    uint32_t side = frand() & 1;
    for (uint32_t i = 0; i < 0xA0; i += 4) w32(e, F_TK + i, rd32(e, sl + i));
    w32(e, F_TK + 0x18, F_ST);
    w32(e, F_TK + 0x40, F_GS);
    w32(e, F_TK + 0x44, F_PROG);
    w32(e, F_TK + 0x64, F_BUGS);
    w32(e, F_TK + 0x6C, F_NC);
    fill(e, F_ENC, 8);
    fill(e, F_ATK, 0x18);
    fill(e, F_NC, 4);
    w16(e, F_NC, frand() % 1200);
    fill(e, F_BUGS, 0x10);
    w8(e, F_BUGS + 0x0A, frand() % 3 ? 0 : frand() % 6);
    fill(e, F_ST, 0x70);
    w32(e, F_ST + 0x3C, F_ENC);
    w8(e, F_ST + 0x0D, frand() & 1);
    w8(e, F_ST + 0x0F, frand() % 3 ? frand() % 0x46 : 0x46 + frand() % 0x20);
    w32(e, F_ST + 0x44, F_ACTOR);
    for (uint32_t i = 0; i < 3; ++i) w32(e, F_ST + 0x48 + 4 * i, frand() % 3 ? F_PLAYERS + 0x28 * (frand() & 1) : 0);
    for (uint32_t i = 0; i < 2; ++i) {
        fill(e, F_PLAYERS + 0x28 * i, 0x28);
        w16(e, F_PLAYERS + 0x28 * i + 0x24, near(500));
        w16(e, F_PLAYERS + 0x28 * i + 0x26, near(1998));
    }
    fill(e, F_ACTOR, 0x100);
    w8(e, F_ACTOR + 4, frand() % 4 ? 0 : 1);
    w16(e, F_ACTOR + 0x12, 0x0101 * (frand() % 3) + 1);
    w8(e, F_ACTOR + 0x16, side);
    w16(e, F_ACTOR + 0x24, near(500));
    w16(e, F_ACTOR + 0x26, near(1998));
    w16(e, F_ACTOR + 0x2C, frand() & 0x1FFF);
    w32(e, F_ACTOR + 0x54, F_COLL);
    w32(e, F_ACTOR + 0x58, F_AI);
    fill(e, F_COLL, 0x78);
    fill(e, F_AI, 0x70);
    if (frand() % 3) w32(e, F_AI + 0x5C, 0);
    w16(e, F_AI + 0x2E, frand() % 3 ? 0 : frand());
    fill(e, F_PROG, 0x30);
    w16(e, F_PROG + 0x14, near(500));
    w16(e, F_PROG + 0x16, frand() % 8 ? near(1000) : frand() % 3);
    w16(e, F_PROG + 0x2A, frand() % 4 ? frand() % 0x1F0 : 0x1F2 + frand() % 4);
    fill(e, F_GS, 0x24);
    w16(e, F_GS + 0x20, near(1000));
    for (uint32_t s = 0; s < 2; ++s) {
        uint32_t st = NAVI_STATS + 0x40 * s;
        static const uint32_t forms[] = { 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
        static const uint32_t moods[] = { 0, 1, 0x40, 0x41, 0x80, 0xFF };
        fill(e, st, 0x40);
        w8(e, st, one_of(moods, 6));
        w8(e, st + 0x23, frand() % 13);
        w8(e, st + 0x24, one_of(forms, 17));
        w8(e, st + 0x28, frand() % 3);
        w8(e, st + 0x1E, frand() % 3 ? 0 : frand());
        w8(e, st + 0x20, frand() % 2 ? 0 : frand());
        w16(e, st + 0x36, frand() % 3 ? near(500) : near(470));
        w16(e, AI_SIDES + 0xC0 * s + 0x2E, frand() % 3 ? 0 : frand());
        for (uint32_t i = 0; i < 8; ++i)
            w8(e, SIDE_COUNTERS + 8 * s + i, frand() % 2 ? 0 : frand() % 2 ? frand() : 0xFE + frand() % 2);
        w16(e, 0x0203BE70u + 8 * s + 2, frand() % 2 ? frand() % 130 : frand());
    }
    uint32_t flags = rd32(e, sl + 0x48);
    w8(e, flags + (MOOD_LOCK_FLAG >> 3), frand() % 3 ? 0 : frand());
    c->r[10] = F_TK;
    c->r[5] = F_ACTOR;
    c->r[0] = side;
}

/* a hand in BN4_PA_HAND, usually with one of the recipes in it */
static void fuzz_pa(Emu* e) {
    uint32_t list = rd32(e, 0x0801F4E0u), n = 0, count = frand() % 4 ? 3 + frand() % 3 : frand() % 6;
    while (n < 128 && rd32(e, list + 4 * n)) ++n;
    fill(e, PA_HAND, 0x60);
    w8(e, F_ACTOR + 0x12, count);
    for (uint32_t i = 0; i < 6; ++i) w16(e, PA_HAND + 2 * i, (frand() % 0x13F + 1) | (frand() % 27) << 9);
    if (count >= 3 && n && frand() % 4) {
        uint32_t at = rd32(e, list + 4 * (frand() % n)), pos = frand() % (count - 2);
        uint32_t code = frand() % 24, star = frand() % 4 ? 8 : frand() % 3, kind = rd8(e, at + 1);
        for (uint32_t i = 0; i < 3; ++i) {
            uint32_t id = rd16(e, at + 4 + 2 * (kind ? i : 0)), k = i == star ? 0x1A : code + i;
            if (frand() % 24 == 0) k = frand() % 27;
            w16(e, PA_HAND + 2 * (pos + i), (id & 0x1FF) | k << 9);
        }
    }
    w16(e, PA_HAND + 2 * count, 0xFFFF);
}

static void fuzz_hand_queue(Emu* e, uint32_t side, uint32_t id) {
    uint32_t q = CHIP_QUEUES + 0x50 * side, cur = frand() % 6, slot = q + 2 + 2 * cur;
    fill(e, q, 0x50);
    w8(e, q, cur);
    w16(e, slot, id);
    w8(e, q + cur + 0x3E, frand() % 4);
    w8(e, q + cur + 0x44, frand() % 4 ? frand() & 1 : frand());
}

void hle_fuzz_soul_battle(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    fuzz_base(emu, c, sl);
    uint32_t side = c->r[0];
    if (!strcmp(n, "StatusCollMask")) {
        c->r[0] = side;
        c->r[1] = frand() % 0x20;
    } else if (!strcmp(n, "StatusCollRegionSet")) {
        c->r[1] = frand() % 0x20;
        c->r[2] = frand() % 0x20;
        c->r[3] = frand();
        if (frand() % 16 == 0) w16(emu, F_ACTOR + 0x2C, frand());
    } else if (!strcmp(n, "BattleGetMode")) {
        c->r[0] = frand();
    } else if (!strcmp(n, "BattleSideCounterGet") || !strcmp(n, "BattleSideCounterAddSat")) {
        c->r[0] = frand() % 2;
        c->r[1] = frand() % 8;
        c->r[2] = frand() % 4 ? frand() % 8 : frand() % 2 ? frand() % 0x200 : (uint32_t) -(int32_t) (frand() % 4);
    } else if (!strcmp(n, "WriteChipKey")) {
        c->r[0] = frand() % CHIP_IDS;
    } else if (!strcmp(n, "PaUnlock")) {
        w16(emu, F_ACTOR + 0x3E, 0x140 + frand() % 0x20);
    } else if (!strcmp(n, "PaCheck")) {
        fuzz_pa(emu);
    } else if (!strcmp(n, "KarmaPostBattle") || !strcmp(n, "DarkChipDrainMaxHp")) {
        if (frand() % 3) w8(emu, F_ENC + 6, rd8(emu, F_ENC + 6) & ~0x40u);
        if (frand() % 2) w16(emu, F_ST + 0x34, near(1000));
    } else if (!strcmp(n, "NaviCustBugLevel")) {
        c->r[0] = frand() % 0x10;
    } else if (!strcmp(n, "NaviApplyPalette")) {
        for (uint32_t s = 0; s < 2; ++s) {
            if (frand() % 16) w8(emu, NAVI_STATS + 0x40 * s + 0x23, 0);
            if (frand() % 3 == 0) w8(emu, NAVI_STATS + 0x40 * s + 0x24, frand() % 2 ? 0 : 15);
        }
    } else if (!strcmp(n, "BattleQueueMoveUp")) {
        for (uint32_t i = 0; i < 7; ++i) w8(emu, F_ST + 0x58 + i, frand() % 3 ? frand() : 0xFF);
    } else if (!strcmp(n, "ChipUsageRecord")) {
        c->r[0] = frand() % 2 ? chip_with(emu, 0x0E, 4) : 1 + frand() % 0x13F;
        c->r[1] = frand() % 4;
        c->r[2] = frand() % 8;
    } else if (!strncmp(n, "ChipUsageAdd", 12)) {
        c->r[0] = frand() % CHIP_IDS;
        c->r[1] = frand() % 8 ? frand() % 4 : frand();
    } else if (!strcmp(n, "ChipComboHistPush")) {
        fuzz_history(emu, side, F_ACTOR);
        c->r[0] = frand() % 2 ? chip_with(emu, 0x0E, 4) : 1 + frand() % 0x13F;
    } else if (!strcmp(n, "ChipComboHistFlush")) {
        fuzz_history(emu, side, F_ACTOR);
    } else if (!strcmp(n, "ChipPower")) {
        c->r[0] = frand() % 16 ? fuzz_chip(emu) : 0xFFFF;
        c->r[1] = frand() & 1;
    } else if (!strcmp(n, "ChipAttack")) {
        uint32_t id = frand() % 8 == 0 ? 0xBC : frand() % 3 == 0 ? chip_with(emu, 9, 2 | 4 | 0x20) : 1 + frand() % 0x13F;
        fuzz_history(emu, side, F_ACTOR);
        fuzz_hand_queue(emu, side, id);
        if (frand() % 2) w8(emu, NAVI_STATS + 0x40 * side + 0x24, frand() % 2 ? 0 : 5 + frand() % 8);
        c->r[0] = frand() & 1;
        c->r[5] = F_ACTOR;
        c->r[7] = F_ATK;
    }
}
