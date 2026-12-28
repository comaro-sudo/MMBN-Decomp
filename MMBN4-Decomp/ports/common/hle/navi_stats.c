/* HLE hooks: Navi stat accessors, emotion / mood / karma and two address helpers
 * (C-3 batch 4a, "N3" in plan/decomp/07-batch-survey.md). One area of the hook
 * table, joined in registry.c; the shared helpers and the HleDef row format are
 * in hle_util.h.
 *
 * Not hooked: sub_0800DA7C is a single `mov pc, lr`, so entry and return are the
 * same instruction (as NullCallback_BgScroll, see docs/tests/hle-c4.md). */
#include "hle_util.h"

/* core_karma_record_rom.c */
void RomEmotionRecordArm(u8* rec, u16 value, u32 word);

_Static_assert(sizeof(struct RomNaviBattleStatsTable) == 0x80, "stats table");
_Static_assert(sizeof(struct RomChipRecord44) == 0x2C, "chip record");

#define NAVI_STATS 0x0203BEC0u   /* sub_0800D742's table: 2 sides x 0x40 */
#define NAVI_STATS_B 0x0203BCC0u /* sub_0800D74C's */
#define EMOTION_RECORDS 0x0203C030u
#define CHIP_QUEUES 0x02035CB0u
#define AI_SIDES 0x02035B20u
#define CHIP_TABLE 0x080197ECu
#define CHIP_IDS 0x400u          /* the table's size; the fuzz also sends larger ids */
#define MOOD_LOCK_FLAG 0x1187u   /* sub_080406A4 */

/* --hle-fuzz inputs of this batch: 0x02022800..0x02022BFF */
#define N3_SCRATCH 0x02022800u

/* Cycles per call: --hle probe medians of the asm (BM battle, RS forced and RS
 * walk, 2026-12-26; docs/tests/hle-c3-b4a.md). No run reaches the setters by
 * side, table B, the record, the locked mood path or the mood writers other than
 * subtract: those are estimates from the measured neighbours. */
#define CYC_ADDR 17
#define CYC_SET 43          /* estimate */
#define CYC_SET_ACTOR 45    /* NaviByteSet; the halfword one is not reached */
#define CYC_GET 41
#define CYC_GET_ACTOR 43
#define CYC_GET16_TOOLKIT 6
#define CYC_SIDE_ADDR 17
#define CYC_RECORD 25       /* estimate */
#define CYC_EMOTION 130
#define CYC_MOOD_LOCKED 95  /* estimate */
#define CYC_MOOD 132        /* MoodSubClamped1 */
#define CYC_KARMA 46
#define CYC_KARMA_DIV 176
#define CYC_CHIP 17

static uint8_t* ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }
/* [addr, addr + len) inside EWRAM: the cprep4 C (RomGbaNaviStat*) reads and writes only there */
static bool ew_in(uint32_t addr, uint32_t len) { return addr >= 0x02000000u && addr <= 0x02040000u - len; }

static uint32_t side_off(uint32_t side) { return (uint32_t) offsetof(struct RomNaviBattleStatsTable, side[1]) * side; }

/* sub_0800D742 / D74C: r0 = base + 0x40 * side, r1 = base, the flags of the adds. */
static void stats_addr(EmuCpu* c, uint32_t side, uint32_t base) {
    c->r[0] = base + side_off(side);
    c->r[1] = base;
    c->cpsr = flags_add(c->cpsr, side_off(side), base);
}

/* 0x0800D742: r0 = side. Leaf. */
static int hle_navi_stats_addr(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    uint32_t side = c->r[0];  /* any side: an address only */
    stats_addr(c, side, NAVI_STATS);
    if (MUTATE(user)) c->r[0] ^= 4;
    c->r[15] = c->r[14];
    return CYC_ADDR;
}

/* The stat setters: D756 (r0 = side, byte), D764 (side, halfword), D7AA and D7BA
 * (side = [r5+0x16]); r1 = offset, r2 = value. push {r6, r7, lr}, bl D742, store.
 * Any side and offset (cprep4's RomGbaNaviStat*: base + 0x40 * side + offset; a
 * halfword store aligns, as strh does). Declines a target outside EWRAM, where
 * the C does nothing and the asm stores anyway. */
static int stat_set(Emu* emu, EmuCpu* c, void* user, bool from_actor, bool half, uint32_t bl_ret) {
    uint32_t side = from_actor ? emu_read8(emu, c->r[5] + 0x16u) : c->r[0];
    uint32_t off = c->r[1], val = c->r[2], ret = c->r[14];
    uint32_t at = RomGbaNaviStatAddr(NAVI_STATS, side, off);
    uint8_t* ew = ewram(emu);
    if (!ew || !(half ? ew_in(at & ~1u, 2) : ew_in(at, 1))) return -1;
    const uint32_t w[3] = { c->r[6], c->r[7], ret };
    push_words(emu, c->r[13], w, 3);
    if (MUTATE(user)) val ^= 1;
    if (half) RomGbaNaviStatSetU16(ew, NAVI_STATS, side, off, (u16) val);
    else RomGbaNaviStatSetU8(ew, NAVI_STATS, side, off, (u8) val);
    stats_addr(c, side, NAVI_STATS);
    c->r[14] = bl_ret;
    c->r[15] = ret;
    return from_actor ? CYC_SET_ACTOR : CYC_SET;
}

static int hle_navi_set_u8(Emu* e, EmuCpu* c, void* u) { return stat_set(e, c, u, false, false, 0x0800D761u); }
static int hle_navi_set_u16(Emu* e, EmuCpu* c, void* u) { return stat_set(e, c, u, false, true, 0x0800D76Fu); }
static int hle_navi_byte_set(Emu* e, EmuCpu* c, void* u) { return stat_set(e, c, u, true, false, 0x0800D7B7u); }
static int hle_navi_half_set(Emu* e, EmuCpu* c, void* u) { return stat_set(e, c, u, true, true, 0x0800D7C7u); }

/* The stat getters: D772, D77E (r0 = side), D7CA, D7D8 (side = [r5+0x16]) and
 * D82A (r0 = side, table B): push, bl D742 or D74C, load. r1 = offset on entry. */
static int stat_get(Emu* emu, EmuCpu* c, void* user, bool from_actor, bool half, uint32_t base, uint32_t saved_reg,
                    uint32_t bl_ret) {
    uint32_t side = from_actor ? emu_read8(emu, c->r[5] + 0x16u) : c->r[0];
    uint32_t off = c->r[1], ret = c->r[14];
    uint32_t at = RomGbaNaviStatAddr(base, side, off);
    uint8_t* ew = ewram(emu);
    if (!ew || !(half ? ew_in(at & ~1u, 2) : ew_in(at, 1))) return -1;  /* the asm reads anywhere */
    const uint32_t w[2] = { c->r[saved_reg], ret };
    push_words(emu, c->r[13], w, 2);
    uint32_t v = half ? RomGbaNaviStatGetU16(ew, base, side, off) : RomGbaNaviStatGetU8(ew, base, side, off);
    stats_addr(c, side, base);
    c->r[0] = MUTATE(user) ? v ^ 1 : v;
    c->r[14] = bl_ret;
    c->r[15] = ret;
    return from_actor ? CYC_GET_ACTOR : CYC_GET;
}

static int hle_navi_byte_side(Emu* e, EmuCpu* c, void* u) { return stat_get(e, c, u, false, false, NAVI_STATS, 6, 0x0800D77Bu); }
static int hle_navi_half_side(Emu* e, EmuCpu* c, void* u) { return stat_get(e, c, u, false, true, NAVI_STATS, 6, 0x0800D787u); }
static int hle_navi_byte(Emu* e, EmuCpu* c, void* u) { return stat_get(e, c, u, true, false, NAVI_STATS, 6, 0x0800D7D5u); }
static int hle_navi_half(Emu* e, EmuCpu* c, void* u) { return stat_get(e, c, u, true, true, NAVI_STATS, 6, 0x0800D7E3u); }
static int hle_navi_half_b(Emu* e, EmuCpu* c, void* u) { return stat_get(e, c, u, false, true, NAVI_STATS_B, 4, 0x0800D833u); }

/* 0x0800D7A2 GetNaviStat16(r0 = offset): r3 = [sl+0x78], r0 = the halfword (an
 * odd address rotates, as ldrh does). Declines a halfword outside EWRAM. */
static int hle_get_navi_stat16(Emu* emu, EmuCpu* c, void* user) {
    uint32_t off = c->r[0];
    uint32_t base = emu_read32(emu, c->r[10] + 0x78u);
    uint8_t* ew = ewram(emu);
    if (!ew || !ew_in((base + off) & ~1u, 2)) return -1;
    uint32_t v = RomGbaNaviStatGetU16(ew, base, 0, off);
    c->r[0] = MUTATE(user) ? v ^ 1 : v;
    c->r[3] = base;
    c->r[15] = c->r[14];
    return CYC_GET16_TOOLKIT;
}

/* 0x0800BFEA (r0 = side): 0x02035CB0 + side * 0x50; 0x0800BFF4 BN4_AI_OF_SIDE:
 * 0x02035B20 + side * 0xC0. Leaves: r1 = the base, the flags of the adds. */
static int side_address(EmuCpu* c, void* user, uint32_t base, u32 (*fn)(u32)) {
    uint32_t side = c->r[0];
    uint32_t addr = fn(side);
    c->cpsr = flags_add(c->cpsr, addr - base, base);
    c->r[0] = MUTATE(user) ? addr ^ 4 : addr;
    c->r[1] = base;
    c->r[15] = c->r[14];
    return CYC_SIDE_ADDR;
}

static int hle_chip_queue_addr(Emu* e, EmuCpu* c, void* u) { (void) e; return side_address(c, u, CHIP_QUEUES, RomBattleChipQueueAddr); }
static int hle_ai_of_side(Emu* e, EmuCpu* c, void* u) { (void) e; return side_address(c, u, AI_SIDES, RomBattleAiAddrOfSide); }

/* 0x0800F480 (r0 = value, r1 = word, r5): arms the side's emotion record. Leaf. */
static int hle_emotion_record_arm(Emu* emu, EmuCpu* c, void* user) {
    uint32_t side = emu_read8(emu, c->r[5] + 0x16u);  /* any side: the record only has to be in RAM */
    uint32_t at = EMOTION_RECORDS + side * 0x10u;
    uint8_t* rec = ram_ptr(emu, at, 12);
    if (!rec) return -1;
    RomEmotionRecordArm(rec, (u16) c->r[0], c->r[1]);
    if (MUTATE(user)) rec[4] ^= 1;
    c->r[0] = 0;
    c->r[2] = side * 0x10u;
    c->r[3] = at;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), 0);
    c->r[15] = c->r[14];
    return CYC_RECORD;
}

/* 0x0800F49C BN4_EMOTION(r0 = side): push {r4, r6, lr}; stats and AI data of the
 * side; r0 = emotion, r2 = the mood byte, r1 = the form (0 if 0 or 0x0F), r3 =
 * the anger timer once read; the flags of the test that decided. */
int hle_battle_emotion(Emu* emu, EmuCpu* c, void* user) {
    uint32_t side = c->r[0], ret = c->r[14];
    uint8_t* ew = ewram(emu);
    uint32_t anger_at = RomBattleAiAddrOfSide(side) + 0x2Eu;
    /* any side whose bytes are in EWRAM (the asm reads them anywhere) */
    if (!ew || !ew_in(RomGbaNaviStatAddr(NAVI_STATS, side, 0), 0x25) || !ew_in(anger_at & ~1u, 2)) return -1;
    const uint32_t w[3] = { c->r[4], c->r[6], ret };
    push_words(emu, c->r[13], w, 3);
    uint32_t mood = RomGbaNaviStatGetU8(ew, NAVI_STATS, side, 0);
    uint32_t form = RomGbaNaviStatGetU8(ew, NAVI_STATS, side, 0x24);
    uint32_t anger = emu_read16(emu, anger_at);
    u32 r = RomBattleGetEmotion((u8) mood, (u8) form, (u16) anger);
    uint32_t cpsr = c->cpsr, r1 = 0;
    if (r == ROM_EMOTION_FORM) {
        cpsr = flags_cmp(cpsr, form, 15);
        r1 = form;
    } else {
        cpsr = set_cv(cpsr, 1, 0);
        c->r[3] = anger;
        if (r == ROM_EMOTION_ANGER) cpsr = nz(cpsr, anger);
        else if (r == ROM_EMOTION_EVIL) cpsr = nz(cpsr, mood);
        else if (r == ROM_EMOTION_FULL_SYNCHRO) cpsr = flags_cmp(cpsr, mood, 0xFF);
        else {
            cpsr = flags_cmp(cpsr, mood, 0x41);
            if (r == ROM_EMOTION_ANXIOUS) cpsr = nz(cpsr, 1);
        }
    }
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[1] = r1;
    c->r[2] = mood;
    c->cpsr = cpsr;
    c->r[14] = 0x0800F4ADu;
    c->r[15] = ret;
    return CYC_EMOTION;
}

/* The target of the Thumb `bl` at site. */
static uint32_t bl_target(Emu* emu, uint32_t site) {
    uint32_t off = ((emu_read16(emu, site) & 0x7FFu) << 12) | ((emu_read16(emu, site + 2) & 0x7FFu) << 1);
    if (off & 0x400000u) off |= 0xFF800000u;
    return site + 4 + off;
}

/* The mood writers, BN4_MOOD_SET (F4DE) and add-to-FF (F4FA), add-to-FE (F51E),
 * subtract-to-1 (F546): r0 = side, r1 = mood or delta. push {r4, lr}, {r0, r1};
 * bl sub_080406A4 (TestEventFlag 0x1187: a set flag leaves the mood alone); pop;
 * bl D742; the stats byte 0. Any delta (the C takes the word, cprep4) and any
 * side whose mood byte is in EWRAM. */
typedef enum { MOOD_SET, MOOD_ADD_FF, MOOD_ADD_FE, MOOD_SUB } MoodOp;

static int mood_write(Emu* emu, EmuCpu* c, void* user, MoodOp op, uint32_t bl_test, uint32_t ret_stats) {
    uint32_t side = c->r[0], arg = c->r[1], ret = c->r[14], sp = c->r[13];
    uint32_t mood_at = RomGbaNaviStatAddr(NAVI_STATS, side, 0);
    uint8_t* ew = ewram(emu);
    if (!ew || !ew_in(mood_at, 1)) return -1;
    uint32_t flags = emu_read32(emu, c->r[10] + 0x48u), at = flags + (MOOD_LOCK_FLAG >> 3);
    if (!ram_ptr(emu, at, 1)) return -1;
    const uint32_t w[5] = { bl_test + 5, side, arg, c->r[4], ret };
    push_words(emu, sp, w, 5);
    bool locked = emu_read8(emu, at) & (0x80u >> (MOOD_LOCK_FLAG & 7));
    /* TestEventFlag's flags: C = 0 and V = 0, Z from the bit */
    uint32_t cpsr = nz(set_cv(c->cpsr, 0, 0), locked ? 1 : 0);
    c->r[3] = at;
    if (locked) {
        c->r[14] = (bl_target(emu, bl_test) + 10) | 1u;  /* left by sub_080406A4's own bl */
        if (MUTATE(user)) c->r[0] ^= 1;
        c->cpsr = cpsr;
        c->r[15] = ret;
        return CYC_MOOD_LOCKED;
    }
    stats_addr(c, side, NAVI_STATS);
    u8 cur = RomGbaNaviStatGetU8(ew, NAVI_STATS, side, 0), v = cur;
    bool store = false;
    cpsr = nz(c->cpsr, cur);  /* tst r1, r1 */
    switch (op) {
    case MOOD_SET:
        v = RomMoodSet(cur, (u8) arg, 0);
        store = cur != 0;
        break;
    case MOOD_ADD_FF:
        v = RomMoodAddClampedFF(cur, arg, 0);
        store = true;
        if (cur) {
            cpsr = flags_cmp(cpsr, cur + arg, 0xFF);
            if ((int32_t) (cur + arg) > 0xFF) cpsr = nz(cpsr, 0xFF);  /* bgt: signed */
        }
        break;
    case MOOD_ADD_FE:
        v = RomMoodAddClampedFE(cur, arg, 0);
        if (cur == 0xFF) {
            cpsr = flags_cmp(cpsr, 0xFF, 0xFF);
        } else if (cur) {
            store = true;
            cpsr = flags_cmp(cpsr, cur + arg, 0xFE);
            if ((int32_t) (cur + arg) > 0xFE) cpsr = nz(cpsr, 0xFE);  /* signed */
        } else {
            store = true;
            cpsr = nz(flags_cmp(cpsr, 0, 0xFF), 0);
        }
        break;
    case MOOD_SUB:
        v = RomMoodSubClamped1(cur, arg, 0);
        if (cur) {
            store = true;
            uint32_t diff = (uint32_t) cur - arg;
            cpsr = flags_cmp(cpsr, diff, 1);
            if ((int32_t) diff < 1) cpsr = nz(cpsr, 1);
        }
        break;
    }
    if (MUTATE(user)) v ^= 1, store = true;
    if (store) RomGbaNaviStatSetU8(ew, NAVI_STATS, side, 0, v);
    /* r1: the 32-bit sum or difference the asm computed, or the clamp it moved in
     * (only the low byte is stored); the mood itself when the writer skipped */
    uint32_t r1 = v;
    if (op == MOOD_SET) r1 = cur;
    else if (op == MOOD_ADD_FF && cur) r1 = (int32_t) (cur + arg) > 0xFF ? 0xFFu : cur + arg;
    else if (op == MOOD_ADD_FE && cur && cur != 0xFF) r1 = (int32_t) (cur + arg) > 0xFE ? 0xFEu : cur + arg;
    else if (op == MOOD_SUB && cur) r1 = (int32_t) (cur - arg) < 1 ? 1u : cur - arg;
    if (MUTATE(user)) r1 = v;
    c->r[1] = r1;
    c->r[14] = ret_stats;
    c->cpsr = cpsr;
    c->r[15] = ret;
    return CYC_MOOD;
}

static int hle_mood_set(Emu* e, EmuCpu* c, void* u) { return mood_write(e, c, u, MOOD_SET, 0x0800F4E4u, 0x0800F4F1u); }
static int hle_mood_add_ff(Emu* e, EmuCpu* c, void* u) { return mood_write(e, c, u, MOOD_ADD_FF, 0x0800F4FEu, 0x0800F50Du); }
static int hle_mood_add_fe(Emu* e, EmuCpu* c, void* u) { return mood_write(e, c, u, MOOD_ADD_FE, 0x0800F522u, 0x0800F531u); }
static int hle_mood_sub(Emu* e, EmuCpu* c, void* u) { return mood_write(e, c, u, MOOD_SUB, 0x0800F54Au, 0x0800F559u); }

/* 0x0800F56A (r0 = karma, r1 = mode): push {lr}; r0 = the initial mood byte, r1,
 * r2 = karma and r3 as the compares (or BIOS Div) leave them. */
static int hle_karma_to_mood(Emu* emu, EmuCpu* c, void* user) {
    uint32_t karma = c->r[0], mode = c->r[1], ret = c->r[14];
    const uint32_t w[1] = { ret };
    push_words(emu, c->r[13], w, 1);
    u32 r = RomKarmaToInitialMood((s32) karma, mode);
    int cycles = CYC_KARMA;
    c->r[2] = karma;
    c->r[3] = mode;
    if ((int32_t) karma < 470) {
        c->r[1] = 470;
        c->cpsr = flags_cmp(c->cpsr, karma, 470);
    } else if (mode == 1) {
        c->r[1] = 0xFA;
        c->cpsr = flags_cmp(c->cpsr, mode, 1);
    } else if ((int32_t) karma >= 1000) {
        c->r[1] = 1000;
        c->cpsr = flags_cmp(c->cpsr, karma, 1000);
    } else {
        uint32_t q = karma / 20u;
        c->r[1] = karma % 20u;
        c->r[3] = q;
        c->cpsr = flags_add(c->cpsr, q, 0x80);
        cycles = CYC_KARMA_DIV;
    }
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[15] = ret;
    return cycles;
}

/* 0x080190D0 BN4_GET_CHIP(r0 = chip id): r0 = the 0x2C-byte record's address,
 * r1 = the table, r2 = 0x2C, the flags of the adds. Leaf. */
static int hle_get_chip(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    uint32_t id = c->r[0];
    uint32_t off = RomGbaChipRecordAddr(CHIP_TABLE, id) - CHIP_TABLE;  /* any id: an address only (cprep4) */
    c->cpsr = flags_add(c->cpsr, off, CHIP_TABLE);
    c->r[0] = CHIP_TABLE + off;
    if (MUTATE(user)) c->r[0] ^= 4;
    c->r[1] = CHIP_TABLE;
    c->r[2] = 0x2C;
    c->r[15] = c->r[14];
    return CYC_CHIP;
}

const HleDef hle_defs_navi_stats[] = {
    { "NaviStatsAddr", 0x0800D742u, 0, 0x43482140u, hle_navi_stats_addr, { 0x0800D74Au }, false, true },
    { "NaviStatSetU8", 0x0800D756u, 0, 0x1C0EB5C0u, hle_navi_set_u8, { 0x0800D762u }, false, false },
    { "NaviStatSetU16", 0x0800D764u, 0, 0x1C0EB5C0u, hle_navi_set_u16, { 0x0800D770u }, false, false },
    { "NaviByteSide", 0x0800D772u, 0, 0x1C0EB540u, hle_navi_byte_side, { 0x0800D77Cu }, false, true },
    { "NaviHalfSide", 0x0800D77Eu, 0, 0x1C0EB540u, hle_navi_half_side, { 0x0800D788u }, false, true },
    { "GetNaviStat16", 0x0800D7A2u, 0, 0x6F9B4653u, hle_get_navi_stat16, { 0x0800D7A8u }, false, true },
    { "NaviByteSet", 0x0800D7AAu, 0, 0x7DA8B5C0u, hle_navi_byte_set, { 0x0800D7B8u }, false, true },
    { "NaviHalfSet", 0x0800D7BAu, 0, 0x7DA8B5C0u, hle_navi_half_set, { 0x0800D7C8u }, false, false },
    { "NaviByte", 0x0800D7CAu, 0, 0x7DA8B540u, hle_navi_byte, { 0x0800D7D6u }, false, true },
    { "NaviHalf", 0x0800D7D8u, 0, 0x7DA8B540u, hle_navi_half, { 0x0800D7E4u }, false, true },
    { "NaviHalfTableB", 0x0800D82Au, 0, 0x1C0CB510u, hle_navi_half_b, { 0x0800D834u }, false, false },
    { "BattleChipQueueAddr", 0x0800BFEAu, 0, 0x43482150u, hle_chip_queue_addr, { 0x0800BFF2u }, false, true },
    { "BattleAiOfSide", 0x0800BFF4u, 0, 0x434821C0u, hle_ai_of_side, { 0x0800BFFCu }, false, true },
    { "EmotionRecordArm", 0x0800F480u, 0, 0x23107DAAu, hle_emotion_record_arm, { 0x0800F494u }, false, false },
    { "BattleGetEmotion", 0x0800F49Cu, 0, 0x1C04B550u, hle_battle_emotion, { 0x0800F4DCu }, false, true },
    { "MoodSet", 0x0800F4DEu, 0, 0x1C0CB510u, hle_mood_set, { 0x0800F4F8u }, false, false },
    { "MoodAddClampedFF", 0x0800F4FAu, 0, 0xB403B510u, hle_mood_add_ff, { 0x0800F51Cu }, false, false },
    { "MoodAddClampedFE", 0x0800F51Eu, 0, 0xB403B510u, hle_mood_add_fe, { 0x0800F544u }, false, false },
    { "MoodSubClamped1", 0x0800F546u, 0, 0xB403B510u, hle_mood_sub, { 0x0800F568u }, false, true },
    { "KarmaToInitialMood", 0x0800F56Au, 0, 0x1C0BB500u, hle_karma_to_mood, { 0x0800F59Au }, true, true },
    { "GetChipRecord", 0x080190D0u, 0, 0x222C4902u, hle_get_chip, { 0x080190D8u }, false, true },
};
const int hle_n_navi_stats = (int) (sizeof hle_defs_navi_stats / sizeof hle_defs_navi_stats[0]);

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. Some
 * inputs are out of range on purpose (declined), but only by so much that the
 * asm's own stores stay near the tables. */
void hle_fuzz_navi_stats(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    uint32_t side = frand() % 4 ? frand() % 2 : 2 + frand() % 2;  /* sides 2, 3: declined before cprep4 */
    c->r[5] = N3_SCRATCH + 0x100u;
    emu_write8(emu, c->r[5] + 0x16u, side);
    uint32_t off = frand() % 4 ? frand() % 0x40u : 0x40u + frand() % 0x10u;
    if (strstr(n, "Half") || strstr(n, "U16")) off = frand() % 8 ? off & ~1u : off | 1u;
    for (uint32_t i = 0; i < 0x80; i += 4) emu_write32(emu, NAVI_STATS + i, frand());
    for (uint32_t i = 0; i < 0x80; i += 4) emu_write32(emu, NAVI_STATS_B + i, frand());

    if (!strcmp(n, "GetNaviStat16")) {
        uint32_t base = emu_read32(emu, sl + 0x78u);
        c->r[0] = frand() % 4 ? frand() % 0x80u & ~1u : frand() % 0x90u;
        if (ram_ptr(emu, base, 0x90))
            for (uint32_t i = 0; i < 0x80; i += 4) emu_write32(emu, base + i, frand());
        return;
    }
    if (!strncmp(n, "Navi", 4)) {
        c->r[0] = side;
        c->r[1] = off;
        return;
    }
    if (!strcmp(n, "BattleChipQueueAddr") || !strcmp(n, "BattleAiOfSide")) {
        c->r[0] = frand() % 8 ? frand() % 0x100u : 0x100u + frand() % 0x1000u;
        return;
    }
    if (!strcmp(n, "EmotionRecordArm")) {
        for (uint32_t i = 0; i < 0x20; i += 4) emu_write32(emu, EMOTION_RECORDS + i, frand());
        return;
    }
    if (!strcmp(n, "BattleGetEmotion") || !strncmp(n, "Mood", 4)) {
        static const uint8_t moods[8] = { 0, 1, 0x40, 0x41, 0x80, 0xFD, 0xFE, 0xFF };
        static const uint8_t forms[4] = { 0, 0, 0x0F, 3 };
        uint32_t s = side < 2 ? side : 0;
        emu_write8(emu, NAVI_STATS + s * 0x40u, frand() % 2 ? moods[frand() % 8] : frand() & 0xFF);
        emu_write8(emu, NAVI_STATS + s * 0x40u + 0x24u, frand() % 4 ? forms[frand() % 4] : frand() & 0xFF);
        emu_write16(emu, AI_SIDES + s * 0xC0u + 0x2Eu, frand() % 4 ? 0 : frand() & 0xFFFF);
        c->r[0] = side;
        c->r[1] = frand() % 4 ? frand() % 0x100u : frand() % 2 ? 0x100u + frand() % 0x100u : frand();  /* wide deltas */
        uint32_t at = emu_read32(emu, sl + 0x48u) + (MOOD_LOCK_FLAG >> 3);
        if (ram_ptr(emu, at, 1)) {
            uint32_t b = emu_read8(emu, at);
            emu_write8(emu, at, frand() % 4 ? b & ~1u : b | 1u);
        }
        return;
    }
    if (!strcmp(n, "KarmaToInitialMood")) {
        static const uint32_t edges[10] = { 0, 249, 250, 469, 470, 499, 999, 1000, 0xFFFFFFFFu, 0x80000000u };
        c->r[0] = frand() % 3 ? frand() % 1100u : edges[frand() % 10];
        c->r[1] = frand() % 3;
        return;
    }
    if (!strcmp(n, "GetChipRecord")) {
        c->r[0] = frand() % 4 ? frand() % CHIP_IDS : frand() % 2 ? CHIP_IDS + frand() % 0x10000u : frand();
        return;
    }
}
