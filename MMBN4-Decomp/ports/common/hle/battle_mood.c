/* HLE hooks, batch N15 part 1 (2026-12-28): the battle-side leaves of cprep21-22
 * (core_karma_rom.c, core_status_effects_rom.c) that need no callback, and the
 * small composites whose callees are hooked already. All RS == BM.
 *
 * Leaves: NaviCustClearMoodVar0 0x0800F59C, BattleCountEnemiesInIdRange
 * 0x08007CE6, BattleSetSideFlag 0x08008020, BattleGetSideFlagByte 0x08007EE2.
 * Composites (callees through hle_call, the data effect through the C):
 * BattleAddSideDamageTaken 0x0800C75C, BattleAccumOppHits3A 0x08013288,
 * BattleAngerRedFlashStep 0x0800C6A6. (BattleCheckSoulUniteReq 0x0800B8B0 waits for a
 * C fix: the asm tests [[actor+0x58]+0x44] & 0x1000, the C the AI record word +0.)
 *
 * Every hook declines (the asm runs) when a byte it touches is outside EWRAM,
 * where the C does nothing. Cycles: --hle probe medians for the two the corpus
 * reaches (GetSideFlagByte, AngerRedFlashStep), estimates from the instruction
 * counts for the rest. Results: docs/tests/hle-n15.md. */
#include "hle_util.h"

#include "modern_api.h"

#define SIDE_FLAGS 0x0203DC80u  /* sub_08008020's table: 8 bytes per side */
#define AI_SIDES   0x02035B20u  /* sub_0800BFF4: 0xC0 per side */
#define N15_SCRATCH 0x02023800u

static uint8_t* ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }

/* len bytes at a inside EWRAM, a aligned to align */
static bool ew(uint32_t a, uint32_t len, uint32_t align) {
    return a >= 0x02000000u && a < 0x02040000u && len <= 0x02040000u - a && !(a & (align - 1u));
}

/* ---- leaves ---- */

/* 0x0800F59C: mov r0, sl; ldr r0, [r0, #0x78]; movs r1, #0; strb r1, [r0]; mov pc, lr */
static int hle_clear_mood_var0(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sl = c->r[10];
    if (!ew(sl + 0x78u, 4, 4)) return -1;
    uint32_t p = emu_read32(emu, sl + 0x78u);
    if (!ew(p, 1, 1)) return -1;
    RomGbaNaviCustClearMoodVar0(ewram(emu), sl);
    if (MUTATE(user)) emu_write8(emu, p, 1);
    c->r[0] = p;
    c->r[1] = 0;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 9;
}

/* 0x08007CE6 (r1 = min, r2 = max): push {r4-r7, lr}; counts the 4 actors of
 * [sl+0x18]+0x48 whose id byte +0x0F is in [min, max] (signed). r0 = count,
 * r3 = 0x10, flags of adds r0, r4, #0. */
static int hle_count_enemies(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sl = c->r[10], sp = c->r[13];
    if (!ew(sl + 0x18u, 4, 4)) return -1;
    uint32_t bs = emu_read32(emu, sl + 0x18u);
    if (!ew(bs + 0x48u, 16, 4)) return -1;
    for (uint32_t i = 0; i < 4; ++i) {
        uint32_t a = emu_read32(emu, bs + 0x48u + 4 * i);
        if (a && !ew(a + 0x0Fu, 1, 1)) return -1;
    }
    const uint32_t w[5] = { c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, w, 5);
    u32 n = RomGbaBattleCountEnemiesInIdRange(ewram(emu), sl, (s32) c->r[1], (s32) c->r[2]);
    if (MUTATE(user)) n ^= 1;
    c->r[0] = n;
    c->r[3] = 0x10;
    c->cpsr = flags_add(c->cpsr, n, 0);
    c->r[15] = c->r[14];
    return 120;
}

/* 0x08008020 (r0 = side, r1 = index, r2 = value): r3 = 0x0203DC80 + side * 8;
 * strb r2, [r3, r1]. Flags of adds r3, r3, r0. */
static int hle_set_side_flag(Emu* emu, EmuCpu* c, void* user) {
    uint32_t off = c->r[0] << 3, base = SIDE_FLAGS + off, at = base + c->r[1];
    if (!ew(at, 1, 1)) return -1;
    RomGbaBattleSetSideFlag(ewram(emu), c->r[0], c->r[1], (u8) c->r[2]);
    if (MUTATE(user)) emu_write8(emu, at, (uint8_t) (c->r[2] ^ 1u));
    c->r[0] = off;
    c->r[3] = base;
    c->cpsr = flags_add(c->cpsr, SIDE_FLAGS, off);
    c->r[15] = c->r[14];
    return 14;
}

/* 0x08007EE2 (r0 = side): r3 = [sl+0x18]; r0 = byte [r3 + side + 0x14] */
static int hle_side_flag_byte(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sl = c->r[10], side = c->r[0];
    if (!ew(sl + 0x18u, 4, 4)) return -1;
    uint32_t bs = emu_read32(emu, sl + 0x18u);
    if (!ew(bs + side + 0x14u, 1, 1) || !ew(bs, 1, 1)) return -1;
    u32 v = RomGbaBattleGetSideFlagByte(ewram(emu), sl, side);
    c->r[0] = MUTATE(user) ? v ^ 1u : v;
    c->r[3] = bs;
    c->cpsr = flags_add(c->cpsr, side, 0x14);
    c->r[15] = c->r[14];
    return 8;  /* --hle probe median, BM battle and RS forced */
}

/* ---- composites ---- */

static uint32_t nr8(HleNest* n, uint32_t a) { return emu_read8(n->emu, a); }
static uint32_t nr16(HleNest* n, uint32_t a) { return emu_read16(n->emu, a); }
static uint32_t nr32(HleNest* n, uint32_t a) { return emu_read32(n->emu, a); }
static bool need(HleNest* n, bool ok) {
    if (!ok) n->fail = true;
    return ok;
}

/* 0x0800C75C (r0 = damage, r5 = actor): the side's AI record +6 += damage,
 * clamped to 0xFFFF (signed compare). */
static void b_add_side_damage(HleNest* n) {
    uint32_t actor = n->c.r[5], dmg = n->c.r[0];
    if (!need(n, ew(actor, 0x17, 1))) return;
    hle_push(n, 1u << 4, true);
    n->c.r[4] = dmg;
    hle_adds(n, dmg, 0);
    n->c.r[0] = nr8(n, actor + 0x16u);
    hle_call(n, "BattleAiOfSide", 0x0800C762u);
    if (n->fail) return;
    uint32_t ai = n->c.r[0];
    if (!need(n, ew(ai + 6u, 2, 2) && ai == AI_SIDES + nr8(n, actor + 0x16u) * 0xC0u)) return;
    uint32_t hw = nr16(n, ai + 6u), r1 = hw + dmg;
    hle_adds(n, hw, dmg);
    hle_cmp(n, r1, 0xFFFFu);
    if ((int32_t) r1 > 0xFFFF) {
        r1 = 0xFFFFu;
        hle_adds(n, 0xFFFFu, 0);
    }
    RomGbaBattleAddSideDamageTaken(ewram(n->emu), actor, dmg);
    n->c.r[1] = r1;
    n->c.r[2] = 0xFFFFu;
    hle_pop(n, 1u << 4, true);
}

/* 0x08013288 (r5 = actor): the other side's AI record +0x13 += the collision
 * record's (+0x54) halfword +0x3A. */
static void b_accum_opp_hits(HleNest* n) {
    uint32_t actor = n->c.r[5];
    if (!need(n, ew(actor, 0x58, 4))) return;
    uint32_t coll = nr32(n, actor + 0x54u), opp = nr8(n, actor + 0x16u) ^ 1u;
    if (!need(n, ew(coll + 0x3Au, 2, 2) && ew(AI_SIDES + opp * 0xC0u + 0x13u, 1, 1))) return;
    hle_push(n, 1u << 4, true);
    n->c.r[0] = opp;
    n->c.r[1] = 1;
    hle_nz(n, opp);
    hle_call(n, "BattleAiOfSide", 0x08013290u);
    if (n->fail) return;
    uint32_t ai = n->c.r[0];
    if (!need(n, ai == AI_SIDES + opp * 0xC0u)) return;
    n->c.r[4] = ai;
    hle_adds(n, ai, 0);
    uint32_t hits = nr16(n, coll + 0x3Au), cur = nr8(n, ai + 0x13u);
    RomGbaBattleAccumOppHits3A(ewram(n->emu), actor);
    n->c.r[3] = coll;
    n->c.r[0] = hits;
    n->c.r[1] = cur + hits;
    hle_adds(n, cur, hits);
    hle_pop(n, 1u << 4, true);
}

/* 0x0800C6A6 (r5 = actor): if the AI record's (+0x58) halfword +0x2E is set,
 * SpriteObj_SetFlashColor(0x0F). */
static void b_anger_red_flash(HleNest* n) {
    uint32_t actor = n->c.r[5];
    if (!need(n, ew(actor, 0x5C, 4))) return;
    uint32_t aux = nr32(n, actor + 0x58u);
    if (!need(n, ew(aux + 0x2Eu, 2, 2))) return;
    hle_push(n, 0, true);
    uint32_t v = nr16(n, aux + 0x2Eu);
    n->c.r[0] = v;
    hle_nz(n, v);
    if (v) {
        n->c.r[0] = 0x0Fu;
        hle_call(n, "SpriteObj_SetFlashColor", 0x0800C6B2u);
        if (n->fail) return;
        RomGbaBattleAngerRedFlashStep(ewram(n->emu), actor);  /* the same store again, from the C */
    }
    hle_pop(n, 0, true);
}

HLE_FIXED(hle_add_side_damage, b_add_side_damage, 60, false)
HLE_FIXED(hle_accum_opp_hits, b_accum_opp_hits, 60, false)
HLE_BODY(hle_anger_red_flash, b_anger_red_flash, 16, false)  /* probe: 16 without the call */

const HleDef hle_defs_battle_mood[] = {
    { "NaviCustClearMoodVar0", 0x0800F59Cu, 0, 0x6F804650u, hle_clear_mood_var0, { 0x0800F5A4u }, false, false },
    { "BattleCountEnemiesInIdRange", 0x08007CE6u, 0, 0x4656B5F0u, hle_count_enemies, { 0x08007D0Cu }, false, false },
    { "BattleSetSideFlag", 0x08008020u, 0, 0x00C04B60u, hle_set_side_flag, { 0x08008028u }, false, false },
    { "BattleGetSideFlagByte", 0x08007EE2u, 0, 0x699B4653u, hle_side_flag_byte, { 0x08007EEAu }, false, true },
    { "BattleAddSideDamageTaken", 0x0800C75Cu, 0, 0x1C04B510u, hle_add_side_damage, { 0x0800C774u }, false, false },
    { "BattleAccumOppHits3A", 0x08013288u, 0, 0x7DA8B510u, hle_accum_opp_hits, { 0x080132A0u }, false, false },
    { "BattleAngerRedFlashStep", 0x0800C6A6u, 0, 0x6DA8B500u, hle_anger_red_flash, { 0x0800C6B6u }, false, true },
};
const int hle_n_battle_mood = (int) (sizeof hle_defs_battle_mood / sizeof hle_defs_battle_mood[0]);

/* --hle-fuzz: an actor with collision (+0x54) and AI (+0x58) records in the
 * scratch, both sides' AI records and the side flags randomised. */
void hle_fuzz_battle_mood(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    const uint32_t actor = N15_SCRATCH, coll = N15_SCRATCH + 0x100, aux = N15_SCRATCH + 0x200;
    for (uint32_t k = 0; k < 0x300; k += 4) emu_write32(emu, N15_SCRATCH + k, frand());
    emu_write32(emu, actor + 0x54, coll);
    emu_write32(emu, actor + 0x58, aux);
    uint32_t side = frand() % 16 ? frand() % 2 : 2 + frand() % 2;
    emu_write8(emu, actor + 0x16, (uint8_t) side);
    c->r[5] = actor;
    for (uint32_t s = 0; s < 2; ++s) {
        uint32_t ai = AI_SIDES + 0xC0 * s;
        emu_write32(emu, ai, frand() % 2 ? frand() & ~0x1000u : frand() | 0x1000u);
        emu_write16(emu, ai + 6, (uint16_t) (frand() % 4 ? frand() % 0x100 : 0xFF00u + frand() % 0x100));
        emu_write8(emu, ai + 0x13, (uint8_t) frand());
    }
    if (!strcmp(n, "BattleCountEnemiesInIdRange")) {
        uint32_t bs = emu_read32(emu, sl + 0x18);
        if (ew(bs + 0x48u, 16, 4))
            for (uint32_t i = 0; i < 4; ++i) {
                uint32_t a = frand() % 3 ? N15_SCRATCH + 0x40 * i : 0;
                emu_write32(emu, bs + 0x48 + 4 * i, a);
                if (a) emu_write8(emu, a + 0x0F, (uint8_t) (frand() % 4 ? 0x40 + frand() % 0x20 : frand()));
            }
        c->r[1] = frand() % 4 ? 0x40 + frand() % 0x10 : fsmall(0x100);
        c->r[2] = frand() % 4 ? 0x48 + frand() % 0x10 : fsmall(0x100);
    } else if (!strcmp(n, "BattleSetSideFlag")) {
        c->r[0] = frand() % 8 ? frand() % 2 : frand() % 0x100;
        c->r[1] = frand() % 8 ? frand() % 8 : frand() % 0x400;
        c->r[2] = frand();
    } else if (!strcmp(n, "BattleGetSideFlagByte")) {
        uint32_t bs = emu_read32(emu, sl + 0x18);
        c->r[0] = frand() % 8 ? frand() % 2 : frand() % 0x100;
        if (ew(bs + 0x14u, 2, 1)) emu_write16(emu, bs + 0x14, (uint16_t) frand());
    } else if (!strcmp(n, "BattleAddSideDamageTaken")) {
        c->r[0] = frand() % 4 ? frand() % 0x200 : frand() % 2 ? 0x10000u - frand() % 0x100 : frand();
    } else if (!strcmp(n, "BattleAccumOppHits3A")) {
        emu_write16(emu, coll + 0x3A, (uint16_t) (frand() % 4 ? frand() % 8 : frand()));
    } else if (!strcmp(n, "BattleAngerRedFlashStep")) {
        emu_write16(emu, aux + 0x2E, (uint16_t) (frand() % 2 ? 0 : frand()));
    } else if (!strcmp(n, "NaviCustClearMoodVar0")) {
        if (ew(sl + 0x78u, 4, 4) && frand() % 4 == 0) emu_write32(emu, sl + 0x78, N15_SCRATCH + 0x2F0 + frand() % 8);
    }
}
