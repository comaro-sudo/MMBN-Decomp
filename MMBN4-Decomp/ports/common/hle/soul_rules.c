/* HLE hooks: DoubleSoul rules and bonuses (batch N8, C3-B4b) and the karma
 * getter 0x0800F5A6 that one of them calls. One area of the hook table, joined
 * in registry.c; the shared helpers and the HleDef row format are in
 * hle_util.h. The C is decomp/src/modern/core_soul_rules_rom.c,
 * core_soul_bonus_rom.c, core_navi_stats_rom.c and core_karma_rom.c.
 *
 * All of these are code_00, at the same addresses in Red Sun and Blue Moon. The
 * wrappers do not call the nested hooks: they rebuild what those leave behind
 * (registers, lr and the words their pushes write below sp). */
#include "hle_util.h"

#define NAVI_STATS 0x0203BEC0u  /* sub_0800D742's table: 2 sides x 0x40 */
#define CHIP_QUEUES 0x02035CB0u /* sub_0800BFEA: 2 sides x 0x50 */
#define AI_SIDES 0x02035B20u    /* sub_0800BFF4: 2 sides x 0xC0 */
#define CHIP_TABLE 0x080197ECu
#define CHIP_IDS 0x400u         /* the table's size; the hand queue declines larger ids */
#define NAVI_BYTE_LR 0x0800D7D5u /* lr left by sub_0800D7CA: its bl to D742 */
#define NAVI_SET_LR 0x0800D7B7u  /* and by sub_0800D7AA */

_Static_assert(sizeof(struct RomChipRecord44) == 0x2C, "chip record");

/* Cycles per call: C456, D98A and F5A6 are --hle probe medians (BM battle,
 * 2026-12-26); no corpus run calls the others, so theirs are estimates from
 * their instructions. */
#define CYC_FIND_PLAYER 15
#define CYC_SYNCHRO 448
#define CYC_AUTO_BARRIER 75
#define CYC_CHIP_BONUS 45
#define CYC_COUNTER 10
#define CYC_KARMA_GET 39
#define CYC_KARMA_HELD 95
#define CYC_GUTS 180
#define CYC_BOOST_BASE 40
#define CYC_BOOST_CHIP 45
#define CYC_CHARGE_READY 14
#define CYC_CHARGE_FORM 70

static uint8_t* ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }

static bool in_ewram(uint32_t a, uint32_t len) {
    return a >= 0x02000000u && a - 0x02000000u <= 0x40000u - len && !(a & 3u);
}

/* The struct at actor+off (+0x54 collision, +0x58 AI), or 0 to decline: actor
 * and struct must be aligned EWRAM that does not overlap. */
static uint32_t sub_of(Emu* emu, uint32_t actor, uint32_t off, uint32_t len) {
    if (!in_ewram(actor, 0x60)) return 0;
    uint32_t p = emu_read32(emu, actor + off);
    if (!in_ewram(p, len)) return 0;
    if (p < actor + 0x60 && actor < p + len) return 0;
    return p;
}

/* side = [r5+0x16], as sub_0800D7CA reads it; 2 or more is declined */
static int actor_side(Emu* emu, uint32_t actor) {
    if (!in_ewram(actor, 0x60)) return -1;
    uint32_t side = emu_read8(emu, actor + 0x16);
    return side < 2 ? (int) side : -1;
}

static uint32_t stat8(Emu* emu, int side, uint32_t off) { return emu_read8(emu, NAVI_STATS + 0x40u * (uint32_t) side + off); }

static void push2(Emu* emu, uint32_t sp, uint32_t a, uint32_t b) {
    const uint32_t w[2] = { a, b };
    push_words(emu, sp, w, 2);
}

static void push3(Emu* emu, uint32_t sp, uint32_t a, uint32_t b, uint32_t c) {
    const uint32_t w[3] = { a, b, c };
    push_words(emu, sp, w, 3);
}

/* ---- core_soul_bonus_rom.c ---- */

/* 0x0800C43C: push {lr}; form 0x0F: coll+0x18 = 3 and status bit 1 */
static int hle_auto_barrier(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], sp = c->r[13], ret = c->r[14];
    int side = actor_side(emu, actor);
    uint32_t coll = sub_of(emu, actor, 0x54, 0x78);
    if (side < 0 || !coll) return -1;
    push_words(emu, sp, &ret, 1);
    push2(emu, sp - 4, c->r[6], 0x0800C445u);
    uint32_t form = stat8(emu, side, 0x24);
    u16 timer = (u16) emu_read16(emu, coll + 0x18);
    u32 status = emu_read32(emu, coll + 0x64);
    uint32_t cpsr = flags_cmp(c->cpsr, form, 0xF);
    c->r[0] = form;
    c->r[1] = NAVI_STATS;
    c->r[14] = NAVI_BYTE_LR;
    if (RomBattleApplyAutoBarrier3((u8) form, &timer, &status)) {
        emu_write16(emu, coll + 0x18, timer);
        emu_write32(emu, coll + 0x64, status);
        c->r[0] = 2;
        c->r[1] = coll;
        c->r[2] = status;
        c->r[14] = 0x0800C455u;
        cpsr = nz(cpsr, status);
    }
    if (MUTATE(user)) c->r[0] ^= 1;
    c->cpsr = cpsr;
    c->r[15] = ret;
    return CYC_AUTO_BARRIER;
}

/* 0x0800C456 BN4_FIND_PLAYER(r0 = side): push {r4, lr}; st = [sl+0x18]. Own
 * side (st+0xD): r0 = st+0x44, r1 = 0, r3 = st; else the first non-zero of
 * st+0x48.., r1 = its index, r3 = its address. Any side (cprep14 B8:
 * RomBattleFindPlayerEx takes the word). */
static int hle_find_player(Emu* emu, EmuCpu* c, void* user) {
    uint32_t side = c->r[0], ret = c->r[14];
    uint32_t st = emu_read32(emu, c->r[10] + 0x18u);
    if (!in_ewram(st, 0x54)) return -1;
    push2(emu, c->r[13], c->r[4], ret);
    uint32_t own = emu_read8(emu, st + 0xD);
    void* opp[3];
    for (int i = 0; i < 3; ++i) opp[i] = (void*) (uintptr_t) emu_read32(emu, st + 0x48 + 4u * (uint32_t) i);
    void* player = (void*) (uintptr_t) emu_read32(emu, st + 0x44);
    uint32_t r = (uint32_t) (uintptr_t) RomBattleFindPlayerEx(side, (u8) own, player, opp);
    uint32_t cpsr = c->cpsr;
    if (side == own) {
        cpsr = nz(cpsr, 0);
        c->r[1] = 0;
        c->r[3] = st;
    } else {
        int i = 0;
        while (i < 3 && !opp[i]) ++i;
        if (i == 0) cpsr = nz(flags_add(cpsr, st, 0x48), r);
        else if (i < 3) cpsr = nz(flags_cmp(cpsr, (uint32_t) i, 3), r);
        else cpsr = flags_cmp(cpsr, 3, 3);
        c->r[1] = (uint32_t) i;
        c->r[3] = st + 0x48 + 4u * (uint32_t) i;
    }
    c->r[0] = MUTATE(user) ? r ^ 4 : r;
    c->cpsr = cpsr;
    c->r[15] = ret;
    return CYC_FIND_PLAYER;
}

/* 0x0800C47A / C4C4 (r0 = chip id, r1 = soul): push {r4, lr}, {r1}; the chip
 * record; r0 = the bonus (flags of adds r0, r4, #0), r2 = soul, r1 as left by
 * the last load. Any chip id (the record's two bytes are read from the bus)
 * and any soul (cprep14 B8: the *Ex forms take the word). */
static int chip_bonus(Emu* emu, EmuCpu* c, void* user, bool proto) {
    uint32_t chip = c->r[0], soul = c->r[1], ret = c->r[14], sp = c->r[13];
    push3(emu, sp, soul, c->r[4], ret);
    uint32_t rec = CHIP_TABLE + 0x2C * chip;
    uint32_t sub = emu_read8(emu, rec + 7), f9 = emu_read8(emu, rec + 9);
    uint32_t r, r1 = CHIP_TABLE, r2 = soul;
    if (proto) {
        r = RomSoulProtoSwordBonusEx((u8) sub, (u8) f9, soul);
        if (soul == 6) {
            r1 = f9, r2 = 2;
            if (f9 & 2) {
                r2 = 1;
                if (!(f9 & 1)) r1 = sub;
            }
        }
    } else {
        r = RomSoulChipSpecialBonusEx((u8) sub, soul);
        if (soul == 9 || soul == 11 || soul == 7) r1 = sub;
    }
    c->cpsr = flags_add(c->cpsr, r, 0);
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[1] = r1;
    c->r[2] = r2;
    c->r[14] = proto ? 0x0800C4CFu : 0x0800C485u;
    c->r[15] = ret;
    return CYC_CHIP_BONUS;
}

static int hle_chip_special(Emu* e, EmuCpu* c, void* u) { return chip_bonus(e, c, u, false); }
static int hle_proto_sword(Emu* e, EmuCpu* c, void* u) { return chip_bonus(e, c, u, true); }

/* 0x0800C500 / C50A: the word at AI+0x54, incremented or cleared. Leaves. */
static int soul_counter(Emu* emu, EmuCpu* c, void* user, bool reset) {
    uint32_t ai = sub_of(emu, c->r[5], 0x58, 0x70);
    if (!ai) return -1;
    u32 v = emu_read32(emu, ai + 0x54), before = v;
    if (reset) RomBattleResetSoulCounter(&v);
    else RomBattleIncSoulCounter(&v);
    if (MUTATE(user)) v ^= 1;
    emu_write32(emu, ai + 0x54, v);
    c->r[0] = ai;
    c->r[1] = v;
    c->cpsr = reset ? nz(c->cpsr, 0) : flags_add(c->cpsr, before, 1);
    c->r[15] = c->r[14];
    return CYC_COUNTER;
}

static int hle_counter_inc(Emu* e, EmuCpu* c, void* u) { return soul_counter(e, c, u, false); }
static int hle_counter_reset(Emu* e, EmuCpu* c, void* u) { return soul_counter(e, c, u, true); }

/* ---- karma ---- */

/* 0x0800F5A6 (r0 = side): push {lr}; bl D742; r0 = the karma halfword, r1 = the
 * table, flags of D742's adds, lr = that bl's return. */
static int hle_side_karma(Emu* emu, EmuCpu* c, void* user) {
    uint32_t side = c->r[0], ret = c->r[14];
    if (side >= 2u) return -1;
    push_words(emu, c->r[13], &ret, 1);
    uint32_t v = RomBattleGetSideKarma(ewram(emu), side);
    c->r[0] = MUTATE(user) ? v ^ 1 : v;
    c->r[1] = NAVI_STATS;
    c->cpsr = flags_add(c->cpsr, 0x40u * side, NAVI_STATS);
    c->r[14] = 0x0800F5ADu;
    c->r[15] = ret;
    return CYC_KARMA_GET;
}

/* 0x0800D608 BN4_CHIP_HELD_TEST(r0 = chip, r5): push {r4, lr}; the chip record,
 * then the side's karma against 480 by the record's byte 0x15. r0 = 1 usable,
 * r1 = karma, r2 = 480. */
static int hle_karma_held(Emu* emu, EmuCpu* c, void* user) {
    uint32_t chip = c->r[0], actor = c->r[5], sp = c->r[13], ret = c->r[14];
    int side = actor_side(emu, actor);
    if (side < 0) return -1;  /* any chip id: its byte 0x15 is read from the bus */
    push2(emu, sp, c->r[4], ret);
    const uint32_t lr_f5a6 = 0x0800D617u;
    push_words(emu, sp - 8, &lr_f5a6, 1);
    uint32_t karma = RomBattleGetSideKarma(ewram(emu), (u32) side);
    uint32_t align = emu_read8(emu, CHIP_TABLE + 0x2C * chip + 0x15);
    uint32_t r = RomChipCheckKarmaHeld480((s32) karma, (u8) align);
    uint32_t cpsr = align == 0 ? flags_cmp(c->cpsr, 0, 0) : flags_cmp(c->cpsr, karma, 480);
    c->cpsr = nz(cpsr, r);
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[1] = karma;
    c->r[2] = 480;
    c->r[14] = 0x0800F5ADu;
    c->r[15] = ret;
    return CYC_KARMA_HELD;
}

/* ---- core_soul_rules_rom.c ---- */

/* 0x0800D98A: push {lr}; FullSynchro aura flag (navi stat 0x22) and Undershirt
 * (stat 0x28: status bit 0). The path that spawns the aura (bl sub_080CD276,
 * not modelled) is declined, decided before anything is written. */
static int hle_synchro_aura(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], sp = c->r[13], ret = c->r[14];
    int side = actor_side(emu, actor);
    uint32_t coll = sub_of(emu, actor, 0x54, 0x78);
    if (side < 0 || !coll) return -1;
    uint32_t navi = stat8(emu, side, 0x23), form = stat8(emu, side, 0x24);
    uint32_t version = emu_read8(emu, actor + 4), hp = emu_read16(emu, actor + 0x24) & 0xFFFFu;
    bool base = !navi && !form && !version;
    bool early = base && !hp;           /* straight to pop {pc} */
    bool emotes = base && hp;           /* calls BN4_EMOTION */
    uint32_t emotion = 0, mood = 0, anger = 0, ai = 0, aura = 0;
    if (emotes) {
        mood = stat8(emu, side, 0);
        anger = emu_read16(emu, AI_SIDES + 0xC0u * (uint32_t) side + 0x2E) & 0xFFFFu;
        emotion = RomBattleGetEmotion((u8) mood, 0, (u16) anger);
        if (emotion == 2) {
            ai = sub_of(emu, actor, 0x58, 0x70);
            if (!ai) return -1;
            aura = emu_read32(emu, ai + 0x60);
        }
    }
    u8 synchro = (u8) stat8(emu, side, 0x22);
    u32 status = emu_read32(emu, coll + 0x64);
    uint32_t shirt = stat8(emu, side, 0x28);
    if (RomEmotionCheckSynchroAura((u8) navi, (u8) form, (u8) version, (u16) hp, (u8) emotion, (u8) shirt, aura,
                                   &synchro, &status))
        return -1;

    push_words(emu, sp, &ret, 1);
    uint32_t s = sp - 4, r6 = c->r[6], r7 = c->r[7];
    push2(emu, s, r6, 0x0800D993u);
    if (!navi) push2(emu, s, r6, 0x0800D99Du);
    if (early) {
        c->r[0] = MUTATE(user) ? 1 : 0;
        c->r[1] = NAVI_STATS;
        c->cpsr = flags_cmp(c->cpsr, 0, 0);
        c->r[14] = NAVI_BYTE_LR;
        c->r[15] = ret;
        return 120;
    }
    if (emotes) {
        push3(emu, s, c->r[4], r6, 0x0800D9B3u);
        c->r[2] = mood;
        c->r[3] = anger;
    }
    bool full = emotes && emotion == 2;
    push3(emu, s, r6, r7, full ? 0x0800D9BFu : 0x0800D9D7u);
    emu_write8(emu, NAVI_STATS + 0x40u * (uint32_t) side + 0x22, synchro);
    c->r[2] = full ? 1 : 0;
    if (full) c->r[7] = ai + 0x60;
    push2(emu, s, r6, 0x0800D9DDu);

    uint32_t cpsr = set_cv(c->cpsr, 0, 0);
    c->r[0] = shirt;
    c->r[1] = NAVI_STATS;
    c->r[14] = NAVI_BYTE_LR;
    if (shirt) {
        emu_write32(emu, coll + 0x64, status);
        c->r[0] = 1;
        c->r[1] = coll;
        c->r[2] = status;
        c->r[14] = 0x0800D9E7u;
        cpsr = nz(cpsr, status);
    } else {
        cpsr = nz(cpsr, 0);
    }
    if (MUTATE(user)) c->r[0] ^= 1;
    c->cpsr = cpsr;
    c->r[15] = ret;
    return CYC_SYNCHRO;
}

/* 0x0800DA9A: push {lr}; status bits 0x60000 (literal), navi stats 1 and 4 = 1 */
static int hle_guts_passive(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], sp = c->r[13], ret = c->r[14];
    int side = actor_side(emu, actor);
    uint32_t coll = sub_of(emu, actor, 0x54, 0x78);
    if (side < 0 || !coll) return -1;
    push_words(emu, sp, &ret, 1);
    push3(emu, sp - 4, c->r[6], c->r[7], 0x0800DAABu);
    push3(emu, sp - 4, c->r[6], c->r[7], 0x0800DAB3u);
    RomGbaApplySoulPassives02(ewram(emu), actor);
    c->r[0] = NAVI_STATS + 0x40u * (uint32_t) side;
    if (MUTATE(user)) c->r[0] ^= 4;
    c->r[1] = NAVI_STATS;
    c->r[2] = 1;
    c->cpsr = flags_add(c->cpsr, 0x40u * (uint32_t) side, NAVI_STATS);
    c->r[14] = NAVI_SET_LR;
    c->r[15] = ret;
    return CYC_GUTS;
}

/* 0x0800E194 / E1CA / E208 (r0 = side): push {r4, r6, lr}; walk the side's hand
 * queue (cursor byte, chip halfwords from +2) to the 0xFFFF end, adding to the
 * damage at chip + 0x24. The C works on a copy of at most six chips, so a queue
 * whose end is not found by slot 6 is declined, as are ids of 0x400 or more. */
typedef u32 (*BoostFn)(struct RomBattleHandQueueDmg*, const struct RomChipRecord44*, u32);

static int hand_boost(Emu* emu, EmuCpu* c, void* user, BoostFn fn, uint32_t lr_queue, uint32_t lr_chip) {
    static struct RomChipRecord44 records[CHIP_IDS]; /* only the hand's records are filled */
    uint32_t side = c->r[0], ret = c->r[14];
    if (side >= 2u) return -1;
    uint32_t q = CHIP_QUEUES + 0x50u * side;
    struct RomBattleHandQueueDmg hq;
    memset(&hq, 0, sizeof hq);
    hq.cursor = (u8) emu_read8(emu, q);
    if (hq.cursor > 6) return -1;
    uint32_t k = hq.cursor, n = 0;
    for (;; ++k, ++n) {
        uint32_t id = emu_read16(emu, q + 2 + 2 * k) & 0xFFFFu;
        if (id == 0xFFFFu) break;
        if (k >= 6 || id >= CHIP_IDS) return -1;
        hq.chips[k] = (u16) id;
        hq.dmg[k] = (u16) emu_read16(emu, q + 0x26 + 2 * k);
        if (!read_src(emu, CHIP_TABLE + 0x2C * id, 0x2C, (uint8_t*) &records[id], 0x2C)) return -1;
    }
    for (uint32_t i = k; i < 6; ++i) hq.chips[i] = 0xFFFF;
    /* A full hand (cursor or terminator at slot 6): the ROM's sentinel sits right after chips[5], at +0x0E.
     * Before cprep20 the C walked to the sentinel with no slot limit (cprep14 B7) and ran past the struct
     * into the host stack (the round-2 fuzz crash, 2026-12-27). cprep20 bounds it to 6 slots; the sentinel
     * stays so the C and the asm see the same memory. */
    if (k == 6) hq.pad0E[0] = hq.pad0E[1] = 0xFF;
    push3(emu, c->r[13], c->r[4], c->r[6], ret);
    fn(&hq, records, CHIP_IDS);
    if (MUTATE(user)) {
        if (n) hq.dmg[hq.cursor] ^= 1;
        else emu_write8(emu, q + 1, (uint8_t) (emu_read8(emu, q + 1) ^ 1u));
    }
    for (uint32_t i = hq.cursor; i < k; ++i)
        if (hq.dmg[i] != (emu_read16(emu, q + 0x26 + 2 * i) & 0xFFFFu)) emu_write16(emu, q + 0x26 + 2 * i, hq.dmg[i]);
    c->r[0] = 0xFFFF;
    c->r[1] = 0xFFFF;
    if (n) c->r[2] = 2;
    c->cpsr = flags_cmp(c->cpsr, 0xFFFF, 0xFFFF);
    c->r[14] = n ? lr_chip : lr_queue;
    c->r[15] = ret;
    return (int) (CYC_BOOST_BASE + CYC_BOOST_CHIP * n);
}

static int hle_boost_null(Emu* e, EmuCpu* c, void* u) { return hand_boost(e, c, u, RomSoulBoostHandNull10, 0x0800E19Bu, 0x0800E1B1u); }
static int hle_boost_null_break(Emu* e, EmuCpu* c, void* u) { return hand_boost(e, c, u, RomSoulBoostHandNullBreak30, 0x0800E1D1u, 0x0800E1E7u); }
static int hle_boost_wind(Emu* e, EmuCpu* c, void* u) { return hand_boost(e, c, u, RomSoulBoostHandWind10, 0x0800E20Fu, 0x0800E225u); }

/* 0x0800E244: r0 = AI+5 >= 5, r3 = AI. Leaf. */
static int hle_charge_ready(Emu* emu, EmuCpu* c, void* user) {
    uint32_t ai = sub_of(emu, c->r[5], 0x58, 0x70);
    if (!ai) return -1;
    uint32_t count = emu_read8(emu, ai + 5);
    uint32_t r = RomSoulIsChargeCountReady((u8) count);
    c->cpsr = nz(flags_cmp(c->cpsr, count, 5), r);
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[3] = ai;
    c->r[15] = c->r[14];
    return CYC_CHARGE_READY;
}

/* 0x0800E256 / E26E: push {lr}; the form (navi stat 0x24); not 0 or 0x0F: arm
 * the AI's timer at +0x2C, or count AI+5 up to 5. */
static int charge_form(Emu* emu, EmuCpu* c, void* user, bool count) {
    uint32_t actor = c->r[5], sp = c->r[13], ret = c->r[14];
    int side = actor_side(emu, actor);
    uint32_t ai = sub_of(emu, actor, 0x58, 0x70);
    if (side < 0 || !ai) return -1;
    push_words(emu, sp, &ret, 1);
    push2(emu, sp - 4, c->r[6], count ? 0x0800E277u : 0x0800E25Fu);
    uint32_t form = stat8(emu, side, 0x24);
    bool active = form != 0 && form != 0x0F;
    uint32_t cpsr = flags_cmp(c->cpsr, form, form ? 0xF : 0);
    c->r[0] = form;
    c->r[1] = NAVI_STATS;
    if (count) {
        u8 n = (u8) emu_read8(emu, ai + 5), before = n;
        RomSoulIncChargeCount((u8) form, &n);
        if (MUTATE(user)) n ^= 1;
        if (n != before) emu_write8(emu, ai + 5, n);
        if (active) {
            c->r[1] = ai;
            c->r[0] = before < 5 ? before + 1u : before;
            cpsr = before < 5 ? flags_add(cpsr, before, 1) : flags_cmp(cpsr, before, 5);
        }
    } else {
        s16 timer = (s16) emu_read16(emu, ai + 0x2C), before = timer;
        RomSoulArmTimer1((u8) form, &timer);
        if (MUTATE(user)) timer ^= 2;
        if (active || timer != before) emu_write16(emu, ai + 0x2C, (uint16_t) timer);
        if (active) {
            c->r[1] = ai;
            c->r[2] = 1;
            cpsr = nz(cpsr, 1);
        }
    }
    c->cpsr = cpsr;
    c->r[14] = NAVI_BYTE_LR;
    c->r[15] = ret;
    return CYC_CHARGE_FORM;
}

static int hle_arm_timer(Emu* e, EmuCpu* c, void* u) { return charge_form(e, c, u, false); }
static int hle_inc_charge(Emu* e, EmuCpu* c, void* u) { return charge_form(e, c, u, true); }

const HleDef hle_defs_soul_rules[] = {
    { "BattleApplyAutoBarrier3", 0x0800C43Cu, 0, 0x2124B500u, hle_auto_barrier, { 0x0800C454u }, false, false },
    { "BattleFindPlayer", 0x0800C456u, 0, 0x4653B510u, hle_find_player, { 0x0800C464u, 0x0800C478u }, false, true },
    { "SoulChipSpecialBonus", 0x0800C47Au, 0, 0x2400B510u, hle_chip_special, { 0x0800C4B8u }, false, false },
    { "SoulProtoSwordBonus", 0x0800C4C4u, 0, 0x2400B510u, hle_proto_sword, { 0x0800C4F4u }, false, false },
    { "BattleIncSoulCounter", 0x0800C500u, 0, 0x6D416DA8u, hle_counter_inc, { 0x0800C508u }, false, false },
    { "BattleResetSoulCounter", 0x0800C50Au, 0, 0x21006DA8u, hle_counter_reset, { 0x0800C510u }, false, false },
    { "ChipCheckKarmaHeld480", 0x0800D608u, 0, 0xF00BB510u, hle_karma_held, { 0x0800D632u, 0x0800D636u }, false, false },
    { "EmotionCheckSynchroAura", 0x0800D98Au, 0, 0x2123B500u, hle_synchro_aura, { 0x0800D9E6u }, false, true },
    { "SoulPassivesGuts", 0x0800DA9Au, 0, 0x481FB500u, hle_guts_passive, { 0x0800DAB2u }, false, false },
    { "SoulBoostHandNull10", 0x0800E194u, 0, 0xF7FDB550u, hle_boost_null, { 0x0800E1C8u }, false, false },
    { "SoulBoostHandNullBreak30", 0x0800E1CAu, 0, 0xF7FDB550u, hle_boost_null_break, { 0x0800E206u }, false, false },
    { "SoulBoostHandWind10", 0x0800E208u, 0, 0xF7FDB550u, hle_boost_wind, { 0x0800E23Eu }, false, false },
    { "SoulIsChargeCountReady", 0x0800E244u, 0, 0x79586DABu, hle_charge_ready, { 0x0800E24Eu, 0x0800E252u }, false, false },
    { "SoulArmTimer1", 0x0800E256u, 0, 0x2124B500u, hle_arm_timer, { 0x0800E26Cu }, false, false },
    { "SoulIncChargeCount", 0x0800E26Eu, 0, 0x2124B500u, hle_inc_charge, { 0x0800E28Au }, false, false },
    { "BattleGetSideKarma", 0x0800F5A6u, 0, 0xF7FEB500u, hle_side_karma, { 0x0800F5AEu }, false, true },
};
const int hle_n_soul_rules = (int) (sizeof hle_defs_soul_rules / sizeof hle_defs_soul_rules[0]);

/* --hle-fuzz: an actor, its collision and AI structs and a battle state's player
 * slots; the navi stats, hand queues and AI timers at their fixed addresses.
 * Declined hand queues still end nearby, so the asm's walk stays in the queue. */
#define N8_SCRATCH 0x02023800u

void hle_fuzz_soul_rules(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    const uint32_t actor = N8_SCRATCH, coll = N8_SCRATCH + 0x100, ai = N8_SCRATCH + 0x200;
    for (uint32_t k = 0; k < 0x300; k += 4) emu_write32(emu, N8_SCRATCH + k, frand());
    emu_write32(emu, actor + 0x54, coll);
    emu_write32(emu, actor + 0x58, ai);
    c->r[5] = actor;
    uint32_t side = frand() % 16 ? frand() % 2 : 2;
    emu_write8(emu, actor + 0x16, (uint8_t) side);
    for (uint32_t i = 0; i < 0x80; i += 4) emu_write32(emu, NAVI_STATS + i, frand());
    static const uint8_t forms[5] = { 0, 0, 0x0F, 0x0F, 3 };
    static const uint8_t moods[8] = { 0, 1, 0x40, 0x41, 0x80, 0xFE, 0xFF, 0xFF };
    for (uint32_t s = 0; s < 2; ++s) {
        uint32_t at = NAVI_STATS + 0x40 * s;
        if (frand() % 8) emu_write8(emu, at + 0x24, forms[frand() % 5]);
        if (frand() % 4) emu_write8(emu, at + 0x23, 0);
        if (frand() % 2) emu_write8(emu, at + 0x28, 0);
        if (frand() % 2) emu_write8(emu, at, moods[frand() % 8]);
        if (frand() % 4) emu_write16(emu, at + 0x36, (uint16_t) (470 + frand() % 20));
        emu_write16(emu, AI_SIDES + 0xC0 * s + 0x2E, (uint16_t) (frand() % 4 ? 0 : frand()));
    }
    if (frand() % 4) emu_write8(emu, actor + 4, 0);
    if (frand() % 8 == 0) emu_write16(emu, actor + 0x24, 0);
    if (frand() % 2) emu_write32(emu, ai + 0x60, 0);
    if (frand() % 2) emu_write8(emu, ai + 5, (uint8_t) (frand() % 8));
    if (frand() % 4 == 0) emu_write32(emu, coll + 0x64, 0);

    uint32_t chip = frand() % 4 ? frand() % CHIP_IDS : CHIP_IDS + frand() % 0x100;  /* past the table: accepted */
    if (!strcmp(n, "SoulChipSpecialBonus") || !strcmp(n, "SoulProtoSwordBonus")) {
        static const uint32_t souls[6] = { 6, 6, 7, 9, 11, 0 };
        c->r[0] = chip;
        c->r[1] = frand() % 4 ? souls[frand() % 6] : frand() % 2 ? 0x100u + frand() % 0x100u : frand();  /* wide souls: cprep14 B8 */
    } else if (!strcmp(n, "ChipCheckKarmaHeld480")) {
        c->r[0] = chip;
    } else if (!strcmp(n, "BattleGetSideKarma")) {
        c->r[0] = side;
    } else if (!strncmp(n, "SoulBoost", 9)) {
        c->r[0] = side;
        for (uint32_t s = 0; s < 3; ++s) {
            uint32_t q = CHIP_QUEUES + 0x50 * s;
            for (uint32_t i = 0; i < 0x50; i += 4) emu_write32(emu, q + i, frand());
            uint32_t cur = frand() % 16 ? frand() % 6 : 6 + frand() % 3;
            emu_write8(emu, q, (uint8_t) cur);
            uint32_t end = cur <= 6 && frand() % 16 ? cur + frand() % (7 - cur) : 7;
            for (uint32_t i = 0; i < 9; ++i) {
                uint32_t id = frand() % 64 ? frand() % CHIP_IDS : CHIP_IDS + frand() % 0x40;
                emu_write16(emu, q + 2 + 2 * i, (uint16_t) (i == end || i == 8 ? 0xFFFF : id));
            }
        }
    } else if (!strcmp(n, "BattleFindPlayer")) {
        uint32_t st = emu_read32(emu, sl + 0x18);
        c->r[0] = frand() % 4 ? frand() % 2 : frand() % 2 ? frand() % 0x200 : frand();  /* wide sides: cprep14 B8 */
        if (in_ewram(st, 0x54)) {
            emu_write8(emu, st + 0xD, (uint8_t) (frand() % 2));
            emu_write32(emu, st + 0x44, frand());
            for (uint32_t i = 0; i < 3; ++i) emu_write32(emu, st + 0x48 + 4 * i, frand() % 2 ? 0 : frand());
        }
    }
}
