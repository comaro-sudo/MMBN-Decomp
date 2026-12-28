/* HLE hooks, batch N15 part 1 (2026-12-28): the battle-side leaves of cprep21-22
 * (core_karma_rom.c, core_status_effects_rom.c) that need no callback, and the
 * small composites whose callees are hooked already. All RS == BM.
 *
 * Leaves: NaviCustClearMoodVar0 0x0800F59C, BattleCountEnemiesInIdRange
 * 0x08007CE6, BattleSetSideFlag 0x08008020, BattleGetSideFlagByte 0x08007EE2.
 * Composites (callees through hle_call, the data effect through the C):
 * BattleAddSideDamageTaken 0x0800C75C, BattleAccumOppHits3A 0x08013288,
 * BattleAngerRedFlashStep 0x0800C6A6. (BattleCheckSoulUniteReq 0x0800B8B0 waited for a
 * C fix, cprep49: the asm tests [[actor+0x58]+0x44] & 0x1000; hooked in part 2.)
 *
 * Every hook declines (the asm runs) when a byte it touches is outside EWRAM,
 * where the C does nothing. Cycles: --hle probe medians for the two the corpus
 * reaches (GetSideFlagByte, AngerRedFlashStep), estimates from the instruction
 * counts for the rest. Results: docs/tests/hle-n15.md.
 *
 * Part 2 (2026-12-28): leaves GetClock 0x08007BE4, BattlePickCloserPanelXY
 * 0x0800EEA2; composites BattleJitterXZ 0x08014620, BattleDarkSoulBlueFlashStep
 * 0x0800BB18, BattleRecordHitPanelPos 0x0800EE4C, BattleCheckDarkSoulAutoFlag
 * 0x0800EBC8, BattleActorUpdateDrawVis 0x080117B6. The C runs where its stores repeat the asm's: after the body, or
 * at the first store while it still reads the state the asm read.
 *
 * Part 3 (2026-12-28, on cprep52's fixed C): TimeFreezeSlotGet 0x080090FE,
 * TimeFreezeSetActiveSide 0x08008B74, BattleCanCounterDimChip 0x08009086,
 * BattleRegisterDimChipObj 0x080090D2, BattleCheckIcePanelSlide 0x0801335A.
 * Not hooked: the bug drain, anger step and
 * time-stop jitter, whose counter stores would run twice. */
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

/* ---- N15 part 2 (2026-12-28): leaves ---- */

/* 0x08007BE4: mov r0, sl; ldr r0, [r0, #0x18]; ldr r0, [r0, #0x40]; mov pc, lr */
static int hle_get_clock(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sl = c->r[10];
    if (!ew(sl + 0x18u, 4, 4)) return -1;
    uint32_t bs = emu_read32(emu, sl + 0x18u);
    if (!ew(bs + 0x40u, 4, 4)) return -1;
    u32 v = RomBattleGetClock((const u32*) (void*) ram_ptr(emu, bs + 0x40u, 4));
    c->r[0] = MUTATE(user) ? v ^ 1u : v;
    c->r[15] = c->r[14];
    return 10;
}

/* 0x0800EEA2 (r0 = ref, r1 = A, r2 = B; bytes x, y): sub sp, #0x20 holds
 * |dxA| |dyA| A.x A.y |dxB| |dyB| B.x B.y; A wins on a smaller |dy|, then on a
 * smaller |dx|. r0, r1 = the winner, r2 = sp - 0x20 + (0 or 0x10), r3 = |dyB|,
 * flags of the last cmp run, then N and Z of movs r2, #0x10 when B wins. */
static int hle_pick_closer(Emu* emu, EmuCpu* c, void* user) {
    uint32_t ref = c->r[0], pa = c->r[1], pb = c->r[2], sp = c->r[13];
    if (!ew(ref, 2, 1) || !ew(pa, 2, 1) || !ew(pb, 2, 1)) return -1;
    uint32_t rx = emu_read8(emu, ref), ry = emu_read8(emu, ref + 1);
    uint32_t ax = emu_read8(emu, pa), ay = emu_read8(emu, pa + 1);
    uint32_t bx = emu_read8(emu, pb), by = emu_read8(emu, pb + 1);
    int32_t dxa = (int32_t) ax - (int32_t) rx, dya = (int32_t) ay - (int32_t) ry;
    int32_t dxb = (int32_t) bx - (int32_t) rx, dyb = (int32_t) by - (int32_t) ry;
    if (dxa < 0) dxa = -dxa;
    if (dya < 0) dya = -dya;
    if (dxb < 0) dxb = -dxb;
    if (dyb < 0) dyb = -dyb;
    const uint32_t w[8] = { (uint32_t) dxa, (uint32_t) dya, ax, ay, (uint32_t) dxb, (uint32_t) dyb, bx, by };
    push_words(emu, sp, w, 8);
    uint32_t cpsr = flags_cmp(c->cpsr, (uint32_t) dya, (uint32_t) dyb), off;
    if (dya < dyb) off = 0;
    else if (dya > dyb) off = 0x10;
    else {
        cpsr = flags_cmp(cpsr, (uint32_t) dxa, (uint32_t) dxb);
        off = dxa < dxb ? 0 : 0x10;
    }
    if (off) cpsr = nz(cpsr, 0x10);  /* movs r2, #0x10 */
    u8 ox = 0, oy = 0;
    RomGbaBattlePickCloserPanelXY((u8) rx, (u8) ry, (u8) ax, (u8) ay, (u8) bx, (u8) by, &ox, &oy);
    c->r[0] = MUTATE(user) ? ox ^ 1u : ox;
    c->r[1] = oy;
    c->r[2] = sp - 0x20u + off;
    c->r[3] = (uint32_t) dyb;
    c->cpsr = cpsr;
    c->r[15] = c->r[14];
    return 50;
}

/* ---- N15 part 2: composites ---- */

/* 0x08014620 (r0 = mask, r1 = x, r3 = z, Q16.16): one GetRNG draw;
 * x += ((rng & mask) - mask/2) << 16, z += (((rng >> 16) & mask) - mask/2) << 16.
 * r0 = mask >> 1, flags of the last adds. The values come from the C, run on
 * the RNG state GetRNG stepped. */
static void b_jitter_xz(HleNest* n) {
    hle_push(n, (1u << 4) | (1u << 6) | (1u << 7), true);
    hle_push(n, 0xFu, false);
    uint32_t mask = n->c.r[0], x = n->c.r[1], z = n->c.r[3];
    u32 st = emu_read32(n->emu, RNG_ADDR);
    hle_call(n, "GetRNG", 0x08014624u);
    if (n->fail) return;
    uint32_t rng = n->c.r[0];
    s32 cx = (s32) x, cz = (s32) z;
    RomBattleJitterXZ(mask, &cx, &cz, &st);
    if (!need(n, st == rng)) return;
    hle_pop(n, 0xFu, false);
    uint32_t half = mask >> 1;
    uint32_t dz = (((rng >> 16) & mask) - half) << 16;
    n->c.r[4] = ((rng & mask) - half) << 16;
    n->c.r[6] = half;
    n->c.r[7] = dz;
    n->c.r[0] = half;
    n->c.r[1] = (uint32_t) cx;
    n->c.r[3] = (uint32_t) cz;
    hle_adds(n, z, dz);
    hle_pop(n, (1u << 4) | (1u << 6) | (1u << 7), true);
}

/* 0x0800BB18 (r5 = actor): when 0 < s16 [[actor+0x58]+0x2C] <= 90 (the ble
 * after a tst reads the V flag it finds), SpriteObj_SetFlashColor(wave[clock
 * & 15] << 10). The C makes the store first, the call makes it again. */
static void b_dark_blue_flash(HleNest* n) {
    uint32_t actor = n->c.r[5];
    if (!need(n, ew(actor, 0x5C, 4))) return;
    uint32_t aux = nr32(n, actor + 0x58u);
    if (!need(n, ew(aux + 0x2Cu, 2, 2))) return;
    hle_push(n, 0, true);
    uint32_t t = (uint32_t) (int32_t) (int16_t) nr16(n, aux + 0x2Cu);
    n->c.r[3] = aux;
    n->c.r[0] = t;
    hle_nz(n, t);
    if (!cond_le(n->c.cpsr)) {
        hle_cmp(n, t, 0x5Au);
        if ((int32_t) t <= 0x5A) {
            hle_call(n, "GetClock", 0x0800BB28u);
            if (n->fail) return;
            uint32_t idx = n->c.r[0] & 0xFu;
            uint32_t col = (uint32_t) emu_read8(n->emu, 0x0800BB40u + idx) << 10;
            n->c.r[1] = 0x0800BB40u;
            n->c.r[0] = col;
            n->c.cpsr = set_cv(nz(n->c.cpsr, col), 0, !!(n->c.cpsr & EMU_CPSR_V));
            RomGbaBattleDarkSoulBlueFlashStep(ewram(n->emu), n->c.r[10], actor);
            hle_call(n, "SpriteObj_SetFlashColor", 0x0800BB36u);
            if (n->fail) return;
        }
    }
    hle_pop(n, 0, true);
}

#define HIT_SLOTS 0x02037A90u  /* 0xC per side */
#define HIT_REFS  0x02037C60u  /* 0x10 per side */

/* 0x0800EE4C (r5 = actor): for the other side, slot byte [refs] = 0 sets the
 * 12-byte slot record to -1; otherwise record pair slot-1 becomes the actor's
 * panel (+0x12) when it is 0xFF, else PickCloserPanelXY(ref + 2, pair, actor
 * panel). The C runs after on the stored state (it writes the same bytes). */
static void b_record_hit_panel(HleNest* n) {
    uint32_t actor = n->c.r[5];
    if (!need(n, ew(actor, 0x17, 1))) return;
    hle_push(n, (1u << 4) | (1u << 6) | (1u << 7), true);
    uint32_t opp = nr8(n, actor + 0x16u) ^ 1u;
    uint32_t r6 = HIT_SLOTS + opp * 0xCu, r7 = HIT_REFS + opp * 0x10u;
    if (!need(n, ew(r6, 0xC, 4) && ew(r7, 4, 1))) return;
    n->c.r[6] = r6;
    n->c.r[7] = r7;
    n->c.r[1] = 0x10;
    hle_adds(n, opp * 0x10u, HIT_REFS);
    uint32_t slot = nr8(n, r7);
    n->c.r[0] = slot;
    hle_nz(n, slot);
    if (!slot) {
        n->c.r[0] = 0xFFFFFFFFu;
        hle_nz(n, 0xFFFFFFFFu);
        for (uint32_t k = 0; k < 0xC; k += 4) emu_write32(n->emu, r6 + k, 0xFFFFFFFFu);
    } else {
        uint32_t two = (slot - 1u) * 2u, r4 = r6 + two;
        if (!need(n, ew(r4, 2, 1))) return;
        n->c.r[4] = r4;
        hle_adds(n, r6, two);
        uint32_t b = nr8(n, r4);
        n->c.r[2] = b;
        hle_cmp(n, b, 0xFFu);
        if (b == 0xFFu) {
            n->c.r[0] = nr8(n, actor + 0x12u);
            n->c.r[1] = nr8(n, actor + 0x13u);
        } else {
            n->c.r[0] = r7 + 2u;
            n->c.r[1] = r4;
            n->c.r[2] = actor + 0x12u;
            hle_adds(n, 0x12u, actor);
            hle_call(n, "BattlePickCloserPanelXY", 0x0800EE86u);
            if (n->fail) return;
        }
        emu_write8(n->emu, r4, (uint8_t) n->c.r[0]);
        emu_write8(n->emu, r4 + 1u, (uint8_t) n->c.r[1]);
    }
    RomGbaBattleRecordHitPanelPos(ewram(n->emu), actor);
    hle_pop(n, (1u << 4) | (1u << 6) | (1u << 7), true);
}

/* 0x0800EBC8 (r5 = actor): arms the DarkSoul flag (side flag 1 and [aux+0x1B])
 * when [aux+0x1B] = 0, the emotion is 5 (Evil), Navi bytes 0x26 and 0x23 are 0
 * and no enemy id 0xE0..0xE3 is up. r0 = 1 when armed. The C runs at the first
 * store, or at the end when nothing is stored, each time on the state it reads. */
static void b_dark_auto_flag(HleNest* n) {
    uint32_t actor = n->c.r[5];
    if (!need(n, ew(actor, 0x5C, 4))) return;
    uint32_t aux = nr32(n, actor + 0x58u);
    if (!need(n, ew(aux + 0x1Bu, 1, 1))) return;
    hle_push(n, (1u << 6) | (1u << 7), true);
    n->c.r[7] = 0;
    n->c.r[6] = aux;
    uint32_t f = nr8(n, aux + 0x1Bu);
    n->c.r[1] = f;
    hle_nz(n, f);
    bool arm = false;
    if (!f) {
        n->c.r[0] = nr8(n, actor + 0x16u);
        hle_call(n, "BattleGetEmotion", 0x0800EBD6u);
        if (n->fail) return;
        hle_cmp(n, n->c.r[0], 5);
        if (n->c.r[0] == 5) {
            n->c.r[1] = 0x26;
            hle_nz(n, 0x26);
            hle_call(n, "NaviByte", 0x0800EBE0u);
            if (n->fail) return;
            hle_cmp(n, n->c.r[0], 0);
            if (!n->c.r[0]) {
                n->c.r[1] = 0x23;
                hle_nz(n, 0x23);
                hle_call(n, "NaviByte", 0x0800EBEAu);
                if (n->fail) return;
                hle_cmp(n, n->c.r[0], 0);
                if (!n->c.r[0]) {
                    n->c.r[1] = 0xE0;
                    n->c.r[2] = 0xE3;
                    hle_nz(n, 0xE3);
                    hle_call(n, "BattleCountEnemiesInIdRange", 0x0800EBF6u);
                    if (n->fail) return;
                    hle_nz(n, n->c.r[0]);
                    arm = !n->c.r[0];
                }
            }
        }
    }
    if (arm) {
        RomGbaBattleCheckDarkSoulAutoFlag(ewram(n->emu), n->c.r[10], actor);
        n->c.r[0] = nr8(n, actor + 0x16u);
        n->c.r[1] = 1;
        n->c.r[2] = 1;
        hle_nz(n, 1);
        hle_call(n, "BattleSetSideFlag", 0x0800EC04u);
        if (n->fail) return;
        n->c.r[1] = nr32(n, actor + 0x58u);
        n->c.r[0] = 1;
        n->c.r[7] = 1;
    } else {
        RomGbaBattleCheckDarkSoulAutoFlag(ewram(n->emu), n->c.r[10], actor);
    }
    n->c.r[0] = n->c.r[7];
    hle_adds(n, n->c.r[7], 0);
    hle_pop(n, (1u << 6) | (1u << 7), true);
}

/* 0x080117B6 (r5 = actor): [actor] |= 2 when time is not stopped; then, when
 * the battle state's byte 0x0D differs from the actor's side, [actor] &= ~2
 * if the other side's player has status bit 0x2000. The C runs after (its
 * stores repeat the same bits). */
static void b_update_draw_vis(HleNest* n) {
    uint32_t actor = n->c.r[5], sl = n->c.r[10];
    if (!need(n, ew(actor, 0x17, 1) && ew(sl + 0x18u, 4, 4))) return;
    hle_push(n, 0, true);
    hle_call(n, "BattleIsTimeStop", 0x080117B8u);
    if (n->fail) return;
    if (n->c.cpsr & EMU_CPSR_Z) {
        uint32_t b = nr8(n, actor) | 2u;
        n->c.r[0] = b;
        n->c.r[1] = 2;
        hle_nz(n, b);
        emu_write8(n->emu, actor, (uint8_t) b);
    }
    uint32_t bs = nr32(n, sl + 0x18u);
    if (!need(n, ew(bs + 0xDu, 1, 1))) return;
    uint32_t side = nr8(n, actor + 0x16u), d = nr8(n, bs + 0xDu) ^ side;
    n->c.r[0] = d;
    n->c.r[1] = side;
    hle_nz(n, d);
    if (d) {
        n->c.r[0] = side ^ 1u;
        n->c.r[1] = 1;
        hle_nz(n, side ^ 1u);
        hle_call(n, "BattleFindPlayer", 0x080117D8u);
        if (n->fail) return;
        uint32_t opp = n->c.r[0];
        hle_nz(n, opp);
        if (opp) {
            hle_push(n, 1u << 5, false);
            n->c.r[5] = opp;
            hle_adds(n, opp, 0);
            hle_call(n, "StatusGetBits", 0x080117E4u);
            if (n->fail) return;
            n->c.r[1] = 0x2000u;
            hle_nz(n, n->c.r[0] & 0x2000u);
            hle_pop(n, 1u << 5, false);
            if (n->c.r[0] & 0x2000u) {
                uint32_t b = nr8(n, actor) & ~2u;
                n->c.r[0] = b;
                n->c.r[1] = 2;
                hle_nz(n, b);
                emu_write8(n->emu, actor, (uint8_t) b);
            }
        }
    }
    RomGbaBattleActorUpdateDrawVis(ewram(n->emu), sl, actor);
    hle_pop(n, 0, true);
}

/* 0x0800B8B0 (r5 = actor): r0 = 0 with status bit 0x10000; else, with
 * [[actor+0x58]+0x44] & 0x1000 (AiGetRequestBits2), [aux+0x10] = 0x0F and
 * r0 = 1; else r0 = 1 when [aux+0x10] is neither 0xFF nor 0. The C (fixed in
 * cprep49) runs at the store, or at the end, and gives r0. */
static void b_soul_unite_req(HleNest* n) {
    uint32_t actor = n->c.r[5];
    if (!need(n, ew(actor, 0x5C, 4))) return;
    uint32_t aux = nr32(n, actor + 0x58u);
    if (!need(n, ew(aux, 0x48, 4))) return;
    hle_push(n, 0, true);
    hle_call(n, "StatusGetBits", 0x0800B8B2u);
    if (n->fail) return;
    n->c.r[1] = 0x10000u;
    n->c.cpsr = set_cv(nz(n->c.cpsr, n->c.r[0] & 0x10000u), 0, !!(n->c.cpsr & EMU_CPSR_V));  /* lsls #16: C = 0 */
    u32 res = 0;
    if (!(n->c.r[0] & 0x10000u)) {
        hle_call(n, "AiGetRequestBits2", 0x0800B8BEu);
        if (n->fail) return;
        n->c.r[3] = aux;
        n->c.r[1] = 0x1000u;
        hle_nz(n, n->c.r[0] & 0x1000u);
        if (n->c.r[0] & 0x1000u) {
            hle_nz(n, 0xFu);
            res = RomGbaBattleCheckSoulUniteReq(ewram(n->emu), actor);  /* the store */
        } else {
            uint32_t f = nr8(n, aux + 0x10u);
            n->c.r[1] = f;
            hle_cmp(n, f, 0xFFu);
            if (f != 0xFFu) hle_cmp(n, f, 0);
            res = RomGbaBattleCheckSoulUniteReq(ewram(n->emu), actor);
        }
    } else {
        res = RomGbaBattleCheckSoulUniteReq(ewram(n->emu), actor);
    }
    n->c.r[0] = res;
    hle_nz(n, res);
    hle_pop(n, 0, true);
}

#define TF_SLOTS 0x0203BF90u  /* the time-freeze records: 0x50 per side */

/* 0x080090FE (r0 = side): movs r1, #0x50; muls r0, r1, r0; ldr r1, =0x0203BF90; adds r0, r0, r1 */
static int hle_tf_slot(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    uint32_t off = c->r[0] * 0x50u;
    u32 a = RomTimeFreezeSlotGet(c->r[0]);
    c->r[0] = MUTATE(user) ? a ^ 1u : a;
    c->r[1] = TF_SLOTS;
    c->cpsr = flags_add(c->cpsr, off, TF_SLOTS);
    c->r[15] = c->r[14];
    return 8;
}

/* 0x08008B74 (r0 = side): byte 0 of both records = side. The C makes the stores,
 * the two TimeFreezeSlotGet calls the asm's again. */
static void b_tf_set_active(HleNest* n) {
    uint32_t side = n->c.r[0];
    hle_push(n, 1u << 4, true);
    n->c.r[4] = side;
    hle_adds(n, side, 0);
    RomTimeFreezeSetActiveSide(ewram(n->emu), (u8) side);
    for (uint32_t s = 0; s < 2; ++s) {
        n->c.r[0] = s;
        hle_nz(n, s);
        hle_call(n, "TimeFreezeSlotGet", s ? 0x08008B82u : 0x08008B7Au);
        if (n->fail) return;
        emu_write8(n->emu, n->c.r[0], (uint8_t) side);
    }
    hle_pop(n, 1u << 4, true);
}

/* 0x08009086 (r5 = actor): r0 = 1 when the actor's record state (+1) is 0 or 3
 * and the other side's record has +2 = 0 and state 2. r0 from the C. */
static void b_can_counter_dim(HleNest* n) {
    uint32_t actor = n->c.r[5];
    if (!need(n, ew(actor, 0x17, 1))) return;
    uint32_t side = nr8(n, actor + 0x16u);
    if (!need(n, ew(TF_SLOTS + side * 0x50u, 4, 1) && ew(TF_SLOTS + (side ^ 1u) * 0x50u, 4, 1))) return;
    hle_push(n, 0, true);
    n->c.r[0] = side;
    hle_call(n, "TimeFreezeSlotGet", 0x0800908Au);
    if (n->fail) return;
    uint32_t st = nr8(n, n->c.r[0] + 1u);
    n->c.r[2] = st;
    hle_cmp(n, st, 0);
    if (st) hle_cmp(n, st, 3);
    if (st == 0 || st == 3) {
        n->c.r[0] = side ^ 1u;
        n->c.r[1] = 1;
        hle_nz(n, side ^ 1u);
        hle_call(n, "TimeFreezeSlotGet", 0x080090A0u);
        if (n->fail) return;
        uint32_t b2 = nr8(n, n->c.r[0] + 2u);
        n->c.r[2] = b2;
        hle_nz(n, b2);
        if (!b2) {
            uint32_t s1 = nr8(n, n->c.r[0] + 1u);
            n->c.r[2] = s1;
            hle_cmp(n, s1, 2);
        }
    }
    u32 res = RomGbaBattleCanCounterDimChip(ewram(n->emu), actor);
    n->c.r[0] = res;
    hle_nz(n, res);
    hle_pop(n, 0, true);
}

/* 0x080090D2 (r0 = side, r1 = byte +2, r2 = the chip object, r5 = actor):
 * TimeFreezeSetActiveSide(side); a previous object in the record (+8) gets
 * [+8] = 8 and [+0xB] = 4; then +2 = r1, +8 = r2, +0xC = actor, +1 = 1. The C
 * runs first, on the state the asm reads; the body keeps the old object it
 * read before, since the C replaced it. */
static void b_register_dim(HleNest* n) {
    uint32_t side = n->c.r[0], rec = TF_SLOTS + side * 0x50u;
    if (!need(n, ew(rec, 0x10, 4))) return;
    uint32_t old = nr32(n, rec + 8u);
    if (!need(n, !old || ew(old, 0xC, 4))) return;
    RomGbaBattleRegisterDimChipObj(ewram(n->emu), n->c.r[5], side, (u8) n->c.r[1], n->c.r[2]);
    hle_push(n, 1u << 4, true);
    hle_push(n, 0x7u, false);
    hle_call(n, "TimeFreezeSetActiveSide", 0x080090D6u);
    if (n->fail) return;
    hle_pop(n, 0x7u, false);
    hle_push(n, 0x6u, false);
    hle_call(n, "TimeFreezeSlotGet", 0x080090DEu);
    if (n->fail) return;
    n->c.r[3] = old;
    hle_nz(n, old);
    hle_pop(n, 0x6u, false);
    if (old) {
        emu_write32(n->emu, old + 8u, 8);
        emu_write8(n->emu, old + 0xBu, 4);
    }
    emu_write8(n->emu, rec + 2u, (uint8_t) n->c.r[1]);
    emu_write32(n->emu, rec + 8u, n->c.r[2]);
    emu_write32(n->emu, rec + 0xCu, n->c.r[5]);
    emu_write8(n->emu, rec + 1u, 1);
    n->c.r[1] = 1;
    hle_nz(n, 1);
    hle_pop(n, 1u << 4, true);
}

/* 0x0801335A (r5 = actor, r7 = collision +0x54): on status bit 0x80000 (cleared
 * here), an Ice panel (7) under the actor, no Aqua (+2 != 2), none of status
 * 0x24 and status 0x02000000: [coll+0x0D] |= table[side * 5 + dir +0x0A]. The
 * C (panel base fixed in cprep52) runs just before the clear, on the state it reads
 * (its stores repeat). */
static void b_ice_panel_slide(HleNest* n) {
    uint32_t actor = n->c.r[5];
    if (!need(n, ew(actor, 0x58, 4))) return;
    uint32_t coll = nr32(n, actor + 0x54u);
    if (!need(n, ew(coll, 0x6C, 4))) return;
    hle_push(n, 1u << 7, true);
    n->c.r[7] = coll;
    hle_call(n, "StatusGetBits", 0x0801335Eu);
    if (n->fail) return;
    n->c.r[1] = 0x80000u;
    n->c.cpsr = set_cv(nz(n->c.cpsr, n->c.r[0] & 0x80000u), 0, !!(n->c.cpsr & EMU_CPSR_V));  /* lsls #19: C = 0 */
    if (n->c.r[0] & 0x80000u) {
        uint32_t side = nr8(n, actor + 0x16u), dir = nr8(n, coll + 0x0Au);
        if (!need(n, side * 5u + dir < 12u)) return;
        RomGbaBattleCheckIcePanelSlide(ewram(n->emu), actor);
        n->c.r[0] = 0x80000u;
        hle_adds(n, 0x80000u, 0);
        hle_call(n, "StatusClearBits", 0x0801336Cu);
        if (n->fail) return;
        n->c.r[0] = nr8(n, coll + 8u);
        n->c.r[1] = nr8(n, coll + 9u);
        hle_call(n, "PanelGetPtrCall", 0x08013374u);
        if (n->fail) return;
        uint32_t p = n->c.r[0];
        hle_nz(n, p);
        if (p) {
            if (!need(n, ew(p, 1, 1))) return;
            uint32_t t = nr8(n, p);
            n->c.r[1] = t;
            hle_cmp(n, t, 7);
            if (t == 7) {
                uint32_t aq = nr8(n, coll + 2u);
                n->c.r[0] = aq;
                hle_cmp(n, aq, 2);
                if (aq != 2) {
                    hle_call(n, "StatusGetBits", 0x08013388u);
                    if (n->fail) return;
                    uint32_t st = n->c.r[0];
                    n->c.r[1] = 0x24;
                    hle_nz(n, st & 0x24u);
                    if (!(st & 0x24u)) {
                        n->c.r[1] = 0x02000000u;
                        hle_nz(n, st & 0x02000000u);
                        if (st & 0x02000000u) {
                            uint32_t m = side * 5u, tab = 0x080133B4u + m;
                            hle_adds(n, 0x080133B4u, m);
                            uint32_t bits = emu_read8(n->emu, tab + dir);
                            uint32_t v = nr8(n, coll + 0x0Du) | bits;
                            n->c.r[0] = bits;
                            n->c.r[1] = v;
                            hle_nz(n, v);
                            emu_write8(n->emu, coll + 0x0Du, (uint8_t) v);
                        }
                    }
                }
            }
        }
    }
    hle_pop(n, 1u << 7, true);
}

HLE_BODY(hle_jitter_xz, b_jitter_xz, 30, false)
HLE_BODY(hle_soul_unite_req, b_soul_unite_req, 20, true)
HLE_BODY(hle_tf_set_active, b_tf_set_active, 12, false)
HLE_BODY(hle_can_counter_dim, b_can_counter_dim, 20, false)
HLE_BODY(hle_register_dim, b_register_dim, 30, true)
HLE_BODY(hle_ice_panel_slide, b_ice_panel_slide, 30, true)
HLE_BODY(hle_dark_blue_flash, b_dark_blue_flash, 18, true)  /* probe: 18 without the calls */
HLE_BODY(hle_record_hit_panel, b_record_hit_panel, 40, false)
HLE_BODY(hle_dark_auto_flag, b_dark_auto_flag, 24, true)
HLE_BODY(hle_update_draw_vis, b_update_draw_vis, 30, true)

HLE_FIXED(hle_add_side_damage, b_add_side_damage, 60, false)
HLE_FIXED(hle_accum_opp_hits, b_accum_opp_hits, 60, false)
HLE_BODY(hle_anger_red_flash, b_anger_red_flash, 16, false)  /* probe: 16 without the call */

/* 0x0800C560 BattleStepAngerMode (r5 = actor, r4 = [actor+0x58] pushed): the
 * cprep53 callback form makes the decisions and the +0x2E stores; each callback
 * sets r0/r1 as the asm has them at its bl and runs the callee's hook. `last`
 * tells the three StatusClearAilmentBits sites apart and finds the exits that
 * end on the function's own flags. */
enum { AM_NONE, AM_NAVI, AM_EMO, AM_GET, AM_AIL, AM_CLR_AIL, AM_SET, AM_MOOD, AM_CLR_AIL9, AM_CALM, AM_CLR };
typedef struct { HleNest* n; int last; uint32_t t0; } AngerCtx;

/* movs/lsls (C = 0 here) or tst: N and Z of v, C = 0, V kept */
static void lsl_nz(HleNest* n, uint32_t v) { n->c.cpsr = set_cv(nz(n->c.cpsr, v), 0, !!(n->c.cpsr & EMU_CPSR_V)); }

static u8 am_navi(void* x, u32 actor, u8 off) {
    AngerCtx* a = x;
    (void) actor;
    if (a->last != AM_NONE) hle_cmp(a->n, a->n->c.r[0], 0);
    a->n->c.r[1] = off;
    hle_nz(a->n, off);
    hle_call(a->n, "NaviByte", a->last == AM_NONE ? 0x0800C566u : 0x0800C570u);
    a->last = AM_NAVI;
    return (u8) a->n->c.r[0];
}
static u8 am_emotion(void* x, u8 side) {
    AngerCtx* a = x;
    hle_cmp(a->n, a->n->c.r[0], 0);
    a->n->c.r[0] = side;
    hle_call(a->n, "BattleGetEmotion", 0x0800C57Au);
    a->last = AM_EMO;
    return (u8) a->n->c.r[0];
}
static u32 am_get(void* x, u32 actor) {
    AngerCtx* a = x;
    (void) actor;
    hle_cmp(a->n, a->n->c.r[0], 5);
    a->n->c.r[0] = 0;  /* ldrb r0, [r5, #4], 0 on this path; tst */
    hle_nz(a->n, 0);
    hle_call(a->n, "StatusGetBits", 0x0800C588u);
    a->last = AM_GET;
    return a->n->c.r[0];
}
static u32 am_get_ail(void* x, u32 actor) {
    AngerCtx* a = x;
    (void) actor;
    a->n->c.r[1] = 0x200000u;
    lsl_nz(a->n, a->n->c.r[0] & 0x200000u);
    hle_call(a->n, "StatusGetAilmentBits", 0x0800C594u);
    a->last = AM_AIL;
    return a->n->c.r[0];
}
static void am_clr_ail(void* x, u32 actor, u32 mask) {
    AngerCtx* a = x;
    (void) actor;
    uint32_t bl = 0x0800C5DCu;
    int site = AM_CLR_AIL;
    if (a->last == AM_AIL) bl = 0x0800C5A2u, a->n->c.r[1] = 0x200u;
    else if (a->last == AM_GET) bl = 0x0800C5C2u, a->n->c.r[1] = 0x200000u, site = AM_CLR_AIL9;
    a->n->c.r[0] = mask;
    if (bl == 0x0800C5A2u) hle_adds(a->n, mask, 0);
    else lsl_nz(a->n, mask);
    hle_call(a->n, "StatusClearAilmentBits", bl);
    a->last = site;
}
static void am_set(void* x, u32 actor, u32 mask) {
    AngerCtx* a = x;
    (void) actor;
    a->n->c.r[0] = mask;
    lsl_nz(a->n, mask);
    hle_call(a->n, "StatusSetBits", 0x0800C5AAu);
    a->last = AM_SET;
}
static void am_mood(void* x, u8 side, u8 mood) {
    AngerCtx* a = x;
    a->n->c.r[0] = side, a->n->c.r[1] = mood;
    lsl_nz(a->n, mood);
    hle_call(a->n, "MoodSet", 0x0800C5B8u);
    a->last = AM_MOOD;
}
static void am_calm(void* x, u32 actor) {
    AngerCtx* a = x;
    (void) actor;
    a->n->c.r[0] = 0;  /* the +0x2E it read was 0 (tst), or 1 (subs) */
    if (a->t0) hle_cmp(a->n, a->t0, 1);
    else hle_nz(a->n, 0);
    hle_call(a->n, "ClearAngerState", 0x0800C5D2u);
    a->last = AM_CALM;
}
static void am_clr(void* x, u32 actor, u32 mask) {
    AngerCtx* a = x;
    (void) actor;
    a->n->c.r[0] = mask;
    lsl_nz(a->n, mask);
    hle_call(a->n, "StatusClearBits", 0x0800C5E4u);
    a->last = AM_CLR;
}

static void b_step_anger(HleNest* n) {
    uint32_t actor = n->c.r[5];
    if (!need(n, ew(actor, 0x5C, 4))) return;
    uint32_t aux = nr32(n, actor + 0x58u);
    if (!need(n, ew(aux, 0x30, 2))) return;
    hle_push(n, 1u << 4, true);
    n->c.r[4] = aux;
    static const struct RomGbaBattleStepAngerModeCalls calls = {
        am_navi, am_emotion, am_get, am_get_ail, am_clr_ail, am_set, am_mood, am_calm, am_clr,
    };
    uint32_t t0 = nr16(n, aux + 0x2Eu);
    AngerCtx a = { n, AM_NONE, t0 };
    RomGbaBattleStepAngerModeCb(ewram(n->emu), actor, &calls, &a);
    if (n->fail) return;
    if (a.last == AM_AIL) {         /* tst r0, r1 (0x200); beq: lsls #9 left C = 0 */
        n->c.r[1] = 0x200u;
        n->c.cpsr = set_cv(nz(n->c.cpsr, n->c.r[0] & 0x200u), 0, !!(n->c.cpsr & EMU_CPSR_V));
    } else if (a.last == AM_CLR_AIL9) {  /* ldrh; subs r0, #1; strh; bgt */
        n->c.r[0] = t0 - 1u;
        hle_cmp(n, t0, 1);
    }
    hle_pop(n, 1u << 4, true);
}

/* 0x0800C194 BattleSideBugDrainStep (r0 = side): push {r4-r6, lr}. The cprep54
 * callback form makes the timer stores ([aux+4]; the early paths store to
 * side + 4, outside RAM, which the C skips); the callbacks set r4-r6 as the asm
 * does and run the callees' hooks; the exits that end on the function's own
 * flags are rebuilt from `last`. */
enum { BD_NONE, BD_FLAG, BD_NAVI, BD_FIND, BD_SUB };
typedef struct { HleNest* n; int last; uint32_t r3; } DrainCtx;

static u8 bd_flag(void* x, u32 side) {
    DrainCtx* d = x;
    d->n->c.r[0] = side;
    hle_call(d->n, "BattleGetSideFlagByte", 0x0800C198u);
    d->n->c.r[1] = 1;
    d->last = BD_FLAG;
    return (u8) d->n->c.r[0];
}
static u8 bd_navi(void* x, u32 side, u8 off) {
    DrainCtx* d = x;
    hle_adds(d->n, side, 0);
    d->n->c.r[0] = side, d->n->c.r[1] = off;
    hle_nz(d->n, off);
    hle_call(d->n, "NaviByteSide", 0x0800C1A6u);
    d->n->c.r[6] = d->n->c.r[0];
    hle_adds(d->n, d->n->c.r[0], 0);
    d->last = BD_NAVI;
    return (u8) d->n->c.r[0];
}
static u32 bd_find(void* x, u32 side) {
    DrainCtx* d = x;
    HleNest* n = d->n;
    n->c.r[0] = side;
    hle_adds(n, side, 0);
    hle_call(n, "BattleFindPlayer", 0x0800C1B0u);
    uint32_t actor = n->c.r[0];
    n->c.r[5] = actor;
    hle_adds(n, actor, 0);
    d->last = BD_FIND;
    if (n->fail || !actor) return actor;
    if (!ew(actor, 0x5C, 4)) { n->fail = true; return actor; }
    uint32_t aux = nr32(n, actor + 0x58u), hp = nr16(n, actor + 0x24u);
    n->c.r[4] = aux, n->c.r[0] = hp;
    hle_cmp(n, hp, 1);
    if ((int32_t) hp > 1) {
        if (!ew(aux, 5, 1)) { n->fail = true; return actor; }
        d->r3 = nr8(n, aux + 4u) + 1u;
        n->c.r[3] = d->r3;
        hle_cmp(n, d->r3, n->c.r[6]);
    }
    return actor;
}
static void bd_sub(void* x, u32 actor, u32 amount) {
    DrainCtx* d = x;
    (void) actor;
    d->n->c.r[0] = amount;
    hle_nz(d->n, amount);
    hle_call(d->n, "BattleActorSubHP", 0x0800C1CCu);
    d->last = BD_SUB;
}

static void b_bug_drain(HleNest* n) {
    uint32_t side = n->c.r[0];
    hle_push(n, 0x70u, true);
    n->c.r[4] = side;
    hle_adds(n, side, 0);
    static const struct RomGbaBattleSideBugDrainStepCalls calls = { bd_flag, bd_navi, bd_find, bd_sub };
    DrainCtx d = { n, BD_NONE, 0 };
    RomGbaBattleSideBugDrainStepCb(ewram(n->emu), side, &calls, &d);
    if (n->fail) return;
    if (d.last == BD_FLAG || d.last == BD_NAVI || d.last == BD_SUB) {  /* movs r0, #0; strb */
        if (d.last == BD_FLAG) n->c.cpsr = nz(n->c.cpsr, n->c.r[0] & 1u);
        n->c.r[0] = 0;
        hle_nz(n, 0);
    }
    hle_pop(n, 0x70u, true);
}

/* 0x080117FC BattleActorTimeStopJitterStep (r5 = actor): push {lr}. The cprep54
 * callback form makes the stores; the jitter callback passes r1-r3 as the asm
 * does and takes back r1 and r3 (r2 = +0x38 must come back unchanged, as the C
 * stores it). */
typedef struct { HleNest* n; bool jit; } JitCtx;

static void tj_vis(void* x, u32 actor) {
    JitCtx* j = x;
    (void) actor;
    hle_call(j->n, "BattleActorUpdateDrawVis", 0x080117FEu);
}
static void tj_jitter(void* x, u32 mask, s32* io_x, s32* io_z) {
    JitCtx* j = x;
    HleNest* n = j->n;
    uint32_t y = nr32(n, n->c.r[5] + 0x38u);
    n->c.r[0] = mask, n->c.r[1] = (uint32_t) *io_x, n->c.r[2] = y, n->c.r[3] = (uint32_t) *io_z;
    hle_call(n, "BattleJitterXZ", 0x0801183Au);
    if (n->c.r[2] != y) n->fail = true;
    *io_x = (s32) n->c.r[1], *io_z = (s32) n->c.r[3];
    j->jit = true;
}

static void b_time_stop_jitter(HleNest* n) {
    uint32_t actor = n->c.r[5];
    if (!need(n, ew(actor, 0x58, 4))) return;
    uint32_t coll = nr32(n, actor + 0x54u);
    if (!need(n, ew(coll, 0x2A, 2))) return;
    hle_push(n, 0, true);
    static const struct RomGbaBattleActorTimeStopJitterStepCalls calls = { tj_vis, tj_jitter };
    JitCtx j = { n, false };
    RomGbaBattleActorTimeStopJitterStepCb(ewram(n->emu), actor, &calls, &j);
    if (n->fail) return;
    if (j.jit) {
        n->c.r[0] = actor + 0x40u;  /* movs r0, #0x34; adds r0, r0, r5; stm r0!, {r1-r3} */
        hle_adds(n, 0x34u, actor);
    } else {
        n->c.r[0] = nr16(n, actor + 0x32u);
        n->c.r[1] = nr16(n, coll + 0x28u);
        hle_nz(n, 0);
    }
    hle_pop(n, 0, true);
}

HLE_BODY(hle_step_anger, b_step_anger, 30, true)  /* estimate */
HLE_BODY(hle_bug_drain, b_bug_drain, 30, true)  /* estimate */
HLE_BODY(hle_time_stop_jitter, b_time_stop_jitter, 40, true)  /* estimate */

const HleDef hle_defs_battle_mood[] = {
    { "NaviCustClearMoodVar0", 0x0800F59Cu, 0, 0x6F804650u, hle_clear_mood_var0, { 0x0800F5A4u }, false, false },
    { "BattleCountEnemiesInIdRange", 0x08007CE6u, 0, 0x4656B5F0u, hle_count_enemies, { 0x08007D0Cu }, false, false },
    { "BattleSetSideFlag", 0x08008020u, 0, 0x00C04B60u, hle_set_side_flag, { 0x08008028u }, false, false },
    { "BattleGetSideFlagByte", 0x08007EE2u, 0, 0x699B4653u, hle_side_flag_byte, { 0x08007EEAu }, false, true },
    { "BattleAddSideDamageTaken", 0x0800C75Cu, 0, 0x1C04B510u, hle_add_side_damage, { 0x0800C774u }, false, false },
    { "BattleAccumOppHits3A", 0x08013288u, 0, 0x7DA8B510u, hle_accum_opp_hits, { 0x080132A0u }, false, false },
    { "BattleAngerRedFlashStep", 0x0800C6A6u, 0, 0x6DA8B500u, hle_anger_red_flash, { 0x0800C6B6u }, false, true },
    { "GetClock", 0x08007BE4u, 0, 0x69804650u, hle_get_clock, { 0x08007BEAu }, false, false },
    { "BattlePickCloserPanelXY", 0x0800EEA2u, 0, 0x780BB088u, hle_pick_closer, { 0x0800EF06u }, false, false },
    { "BattleJitterXZ", 0x08014620u, 0, 0xB40FB5D0u, hle_jitter_xz, { 0x08014644u }, false, false },
    { "BattleDarkSoulBlueFlashStep", 0x0800BB18u, 0, 0x6DABB500u, hle_dark_blue_flash, { 0x0800BB3Au }, false, false },
    { "BattleRecordHitPanelPos", 0x0800EE4Cu, 0, 0x7DA8B5D0u, hle_record_hit_panel, { 0x0800EE94u, 0x0800EEA0u }, false, false },
    { "BattleCheckDarkSoulAutoFlag", 0x0800EBC8u, 0, 0x2700B5C0u, hle_dark_auto_flag, { 0x0800EC12u }, false, false },
    { "BattleCheckSoulUniteReq", 0x0800B8B0u, 0, 0xF007B500u, hle_soul_unite_req, { 0x0800B8DCu, 0x0800B8E0u }, false, false },
    { "TimeFreezeSlotGet", 0x080090FEu, 0, 0x43482150u, hle_tf_slot, { 0x08009106u }, false, false },
    { "TimeFreezeSetActiveSide", 0x08008B74u, 0, 0x1C04B510u, hle_tf_set_active, { 0x08008B88u }, false, false },
    { "BattleCanCounterDimChip", 0x08009086u, 0, 0x7DA8B500u, hle_can_counter_dim, { 0x080090B2u, 0x080090B6u }, false, false },
    { "BattleRegisterDimChipObj", 0x080090D2u, 0, 0xB407B510u, hle_register_dim, { 0x080090FCu }, false, false },
    { "BattleCheckIcePanelSlide", 0x0801335Au, 0, 0x6D6FB580u, hle_ice_panel_slide, { 0x080133ACu }, false, false },
    { "BattleActorUpdateDrawVis", 0x080117B6u, 0, 0xF7F6B500u, hle_update_draw_vis, { 0x080117FAu }, false, false },
    { "BattleStepAngerMode", 0x0800C560u, 0, 0x6DACB510u, hle_step_anger, { 0x0800C5E8u }, true, false },  /* bios: ClearAngerState */
    { "BattleSideBugDrainStep", 0x0800C194u, 0, 0x1C04B570u, hle_bug_drain, { 0x0800C1D4u }, false, false },
    { "BattleActorTimeStopJitterStep", 0x080117FCu, 0, 0xF7FFB500u, hle_time_stop_jitter, { 0x0801184Eu }, false, false },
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
    } else if (!strcmp(n, "BattleCheckSoulUniteReq")) {
        uint32_t st = frand();
        if (frand() % 2) st &= ~0x10000u;
        emu_write32(emu, coll + 0x64, st);
        emu_write32(emu, aux + 0x44, frand() % 2 ? frand() & ~0x1000u : frand() | 0x1000u);
        emu_write8(emu, aux + 0x10, (uint8_t) (frand() % 3 ? frand() % 2 ? 0xFF : 0 : frand()));
        for (uint32_t s = 0; s < 2; ++s)  /* the AI record word the old C read: disagree with aux+0x44 */
            emu_write32(emu, AI_SIDES + 0xC0 * s, emu_read32(emu, aux + 0x44) ^ 0x1000u);
    } else if (!strcmp(n, "TimeFreezeSlotGet") || !strcmp(n, "TimeFreezeSetActiveSide")) {
        c->r[0] = frand() % 4 ? frand() % 2 : frand();
    } else if (!strcmp(n, "BattleCanCounterDimChip") || !strcmp(n, "BattleRegisterDimChipObj")) {
        for (uint32_t s = 0; s < 2; ++s) {
            uint32_t rec = TF_SLOTS + 0x50 * s;
            emu_write8(emu, rec + 1, (uint8_t) (frand() % 5));
            emu_write8(emu, rec + 2, (uint8_t) (frand() % 3 ? 0 : frand()));
            emu_write32(emu, rec + 8, frand() % 2 ? 0 : N15_SCRATCH + 0x280);
        }
        c->r[0] = frand() % 8 ? frand() % 2 : frand() % 4;
        c->r[1] = frand();
        c->r[2] = frand();
    } else if (!strcmp(n, "BattleCheckIcePanelSlide")) {
        uint32_t st = frand();
        if (frand() % 4) st |= 0x80000u;
        if (frand() % 2) st = (st | 0x02000000u) & ~0x24u;
        emu_write32(emu, coll + 0x64, st);
        emu_write8(emu, coll + 8, (uint8_t) (frand() % 8 ? frand() % 8 : frand()));
        emu_write8(emu, coll + 9, (uint8_t) (frand() % 8 ? frand() % 5 : frand()));
        emu_write8(emu, coll + 2, (uint8_t) (frand() % 4));
        emu_write8(emu, coll + 0x0A, (uint8_t) (frand() % 8 ? frand() % 7 : frand()));
        uint32_t col = emu_read8(emu, coll + 8), row = emu_read8(emu, coll + 9);
        if (col < 8 && row < 8 && frand() % 2) emu_write8(emu, 0x0203AC70u + (row * 8 + col) * 0x20u, 7);  /* GetPanelPtr's grid */
    } else if (!strcmp(n, "BattleAngerRedFlashStep")) {
        emu_write16(emu, aux + 0x2E, (uint16_t) (frand() % 2 ? 0 : frand()));
    } else if (!strcmp(n, "NaviCustClearMoodVar0")) {
        if (ew(sl + 0x78u, 4, 4) && frand() % 4 == 0) emu_write32(emu, sl + 0x78, N15_SCRATCH + 0x2F0 + frand() % 8);
    } else if (!strcmp(n, "GetClock")) {
        uint32_t bs = emu_read32(emu, sl + 0x18);
        if (ew(bs + 0x40u, 4, 4) && frand() % 2) emu_write32(emu, bs + 0x40, frand());
    } else if (!strcmp(n, "BattlePickCloserPanelXY")) {
        for (uint32_t k = 0; k < 6; ++k) emu_write8(emu, N15_SCRATCH + 0x2C0 + k, (uint8_t) (frand() % 8 ? frand() % 8 : frand()));
        c->r[0] = N15_SCRATCH + 0x2C0;
        c->r[1] = N15_SCRATCH + 0x2C2;
        c->r[2] = N15_SCRATCH + 0x2C4;
    } else if (!strcmp(n, "BattleJitterXZ")) {
        static const uint32_t masks[] = { 1, 3, 7, 0xF, 0x1F };
        c->r[0] = frand() % 4 ? masks[frand() % 5] : frand();
        c->r[1] = frand();
        c->r[2] = frand();
        c->r[3] = frand();
    } else if (!strcmp(n, "BattleDarkSoulBlueFlashStep")) {
        emu_write16(emu, aux + 0x2C, (uint16_t) (frand() % 4 ? frand() % 0x70 - 8 : frand()));
        emu_write8(emu, actor + 2, (uint8_t) (frand() % 4 ? 0x60 + frand() % 0x10 : frand()));
        if (frand() % 2) c->cpsr ^= EMU_CPSR_V;
    } else if (!strcmp(n, "BattleRecordHitPanelPos")) {
        for (uint32_t k = 0; k < 0x18; ++k) emu_write8(emu, HIT_SLOTS + k, (uint8_t) (frand() % 3 ? frand() % 8 : 0xFF));
        for (uint32_t s = 0; s < 2; ++s) {
            emu_write8(emu, HIT_REFS + 0x10 * s, (uint8_t) (frand() % 4 ? frand() % 7 : frand()));
            emu_write8(emu, HIT_REFS + 0x10 * s + 2, (uint8_t) (frand() % 8));
            emu_write8(emu, HIT_REFS + 0x10 * s + 3, (uint8_t) (frand() % 8));
        }
        emu_write8(emu, actor + 0x12, (uint8_t) (frand() % 8));
        emu_write8(emu, actor + 0x13, (uint8_t) (frand() % 8));
    } else if (!strcmp(n, "BattleCheckDarkSoulAutoFlag")) {
        emu_write8(emu, aux + 0x1B, (uint8_t) (frand() % 3 ? 0 : frand()));
        if (side < 2) {
            uint32_t navi = 0x0203BEC0u + side * 0x40u;
            if (frand() % 2) emu_write8(emu, navi + 0x26, (uint8_t) (frand() % 3 ? 0 : frand()));
            if (frand() % 2) emu_write8(emu, navi + 0x23, (uint8_t) (frand() % 3 ? 0 : frand()));
            if (frand() % 2) emu_write8(emu, navi, (uint8_t) frand());
        }
    } else if (!strcmp(n, "BattleStepAngerMode")) {
        emu_write8(emu, actor + 4, (uint8_t) (frand() % 4 ? 0 : frand()));
        uint32_t st = frand(), ail = frand();
        if (frand() % 2) st ^= 0x200000u;
        if (frand() % 2) ail ^= 0x200u;
        emu_write32(emu, coll + 0x64, st);
        emu_write32(emu, coll + 0x68, ail);
        emu_write16(emu, aux + 0x2E, (uint16_t) (frand() % 3 ? frand() % 4 : frand()));
        if (side < 2) {
            uint32_t navi = 0x0203BEC0u + side * 0x40u;
            for (uint32_t k = 0x23; k <= 0x24; ++k)
                if (frand() % 2) emu_write8(emu, navi + k, (uint8_t) (frand() % 4 ? 0 : frand()));
        }
    } else if (!strcmp(n, "BattleSideBugDrainStep")) {
        uint32_t bs = emu_read32(emu, sl + 0x18);
        c->r[0] = frand() % 8 ? frand() % 2 : frand() % 4;
        if (ew(bs + 0x14u, 2, 1)) emu_write16(emu, bs + 0x14, (uint16_t) (frand() % 2 ? 0x0101u : frand()));
        for (uint32_t s = 0; s < 2; ++s)
            if (frand() % 2) emu_write8(emu, 0x0203BEC0u + s * 0x40u + 0x0F, (uint8_t) (frand() % 3 ? 1 + frand() % 4 : frand() % 2 ? 0 : frand()));
    } else if (!strcmp(n, "BattleActorTimeStopJitterStep")) {
        uint32_t bs = emu_read32(emu, sl + 0x18);
        if (ew(bs + 0xDu, 1, 1) && frand() % 2) emu_write8(emu, bs + 0xD, (uint8_t) (frand() % 4 ? frand() % 2 : frand()));
        emu_write8(emu, actor + 0x18, (uint8_t) (frand() % 2 ? 0 : frand()));
        emu_write8(emu, actor + 0x19, (uint8_t) (frand() % 3 ? frand() % 3 : frand()));
        emu_write16(emu, coll + 0x28, (uint16_t) (frand() % 2 ? 0 : frand()));
    } else if (!strcmp(n, "BattleActorUpdateDrawVis")) {
        uint32_t bs = emu_read32(emu, sl + 0x18);
        if (ew(bs + 0xDu, 1, 1) && frand() % 2) emu_write8(emu, bs + 0xD, (uint8_t) (frand() % 4 ? frand() % 2 : frand()));
    }
}
