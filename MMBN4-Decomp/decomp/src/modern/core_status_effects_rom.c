/*
 * core_status_effects_rom.c — ROM-traced battle status-effect bitfields,
 * ailment timers, barrier setter, shadow timer, and hit-frame reset leaves.
 *
 * Directly translated from MMBN4 US (RS == BM):
 *   code_00.s:
 *     0x0800AE58  RomBattleStepAllTimedStatuses (5 timers: +0x10..+0x16, +0x1C;
 *                 splits out sub_080E23B2 spawn mask for caller)
 *   code_01.s:
 *     0x08012DB2  RomBattleCollSyncPanel        ([coll+8..9] = [actor+0x12..0x13])
 *     0x08012DC0  RomBattleCollDeactivate       ([coll+1] = 0)
 *     0x08012DC8  RomBattleCollSetActive        ([coll+1] = val)
 *     0x08012DCE  RomBattleBarrierSet           (BN4_BARRIER_SET, dat_080185E0)
 *     0x08012DEC  RomBattleBarrierClear         ([actor+0x50] = 0, [coll+4] = 0)
 *     0x08012F82  RomBattleSetStatusBits        ([coll+0x64] |= mask)
 *     0x08012F8C  RomBattleClearStatusBits      ([coll+0x64] &= ~mask)
 *     0x08012F96  RomBattleGetStatusBits        (return [coll+0x64])
 *     0x08012F9C  RomBattleSetAilmentBits       ([coll+0x68] |= mask)
 *     0x08012FA6  RomBattleClearAilmentBits     ([coll+0x68] &= ~mask)
 *     0x08012FB0  RomBattleGetAilmentBits       (return [coll+0x68])
 *     0x08013212  RomBattleSetStatusGiven       ([coll+0x0E] = val)
 *     0x08013218  RomBattleClearAllAilments     (clears 0xE800 / 0x8068 & timers)
 *     0x08013234  RomBattleClearStunAilment     (clears 0x0800 / 0x08 & +0x10)
 *     0x0801324A  RomBattleCheckHitStop         (if [coll+0x54]&0x10 -> [actor+0x2A]=0xFFFF)
 *     0x080133C0  RomBattleDecFlinchTimer       (if [coll+0x0B]!=0 -> --[coll+0x0B])
 *     0x08013444  RomBattleSetStatusParam       ([coll+0x74] = (hi<<8)+lo)
 *     0x08013470  RomBattleApplyPendingAilment  (applies [coll+0x0F] via dat_08018550)
 *     0x08013498  RomBattleApplyPendingAilmentGroup1 (same, only if (code>>4)==1)
 *     0x080134C4  RomBattleApplyAilmentCode     (applies explicit code via dat_08018550)
 *     0x080134EC  RomBattleClearStatusScratch   ([coll+0x6C] = [coll+0x70] = 0)
 *     0x080134F6  RomBattleStepShadowTimer      (shadow timer +0x18; returns 1 if SFX 0xB0)
 *     0x08013548  RomBattleCancelShadowOnHit    (clears +0x18 if [coll+0x54]&4)
 *     0x08013560  RomBattleClearShadowTimer     ([coll+0x18] = 0)
 *     0x08013568  RomBattleResetHitFrameState   (zeroes +0x0D,+0x0F,+0x48,+0x28..0x3B, clears 0x106)
 *     0x08013588  RomBattleZeroHitDamageSlots   (zeroes +0x28..0x3B)
 *
 * Replaces behavioural core_status_effects.c for C3-B3 hooking. All routines
 * work directly on GBA EWRAM addresses via core_ewram_rom.h.
 */

#include "core_ewram_rom.h"

/* 0x08018550: dat_08018550 timed status table (4 groups x 4 tiers) */
struct RomStatusDurEntry {
    u32 ailmentMask;
    u16 frames;
    u8  timerOff;
    u8  pad;
};

static const struct RomStatusDurEntry s_statusDurTable[4][4] = {
    /* Group 1 (code 0x10..0x13): Paralyze / Stun (+0x10) */
    {
        { 0x00000008u,   90u, 0x10u, 0u },
        { 0x00000008u,  120u, 0x10u, 0u },
        { 0x00000008u,  150u, 0x10u, 0u },
        { 0x00000008u,    4u, 0x10u, 0u }
    },
    /* Group 2 (code 0x20..0x23): Confuse / Dizzy (+0x12) */
    {
        { 0x00000080u,  480u, 0x12u, 0u },
        { 0x00000080u,  720u, 0x12u, 0u },
        { 0x00000080u,  960u, 0x12u, 0u },
        { 0x00000080u,    4u, 0x12u, 0u }
    },
    /* Group 3 (code 0x30..0x33): Status3 / Confuse-FX (+0x14) */
    {
        { 0x00000020u,  480u, 0x14u, 0u },
        { 0x00000020u,  720u, 0x14u, 0u },
        { 0x00000020u, 1200u, 0x14u, 0u },
        { 0x00000020u,    4u, 0x14u, 0u }
    },
    /* Group 4 (code 0x40..0x43): Blind (+0x16) */
    {
        { 0x00000040u,    2u, 0x16u, 0u },
        { 0x00000040u,   60u, 0x16u, 0u },
        { 0x00000040u,  120u, 0x16u, 0u },
        { 0x00000040u,    4u, 0x16u, 0u }
    }
};

/* 0x080185E0: BN4_BARRIER_KINDS (8 entries x 3 u16) */
struct RomBarrierKindEntry {
    u16 hp;
    u16 minThreshold;
    u16 duration;
};

static const struct RomBarrierKindEntry s_barrierKinds[8] = {
    {   0u,   0u, 0xFFFFu }, /* 0: None */
    {  10u,   0u, 0xFFFFu }, /* 1: Barrier */
    { 100u,   0u, 0xFFFFu }, /* 2: Barrier100 */
    { 200u,   0u, 0xFFFFu }, /* 3: Barrier200 */
    { 150u,   0u, 0xFFFFu }, /* 4: Barrier150 */
    {   1u,   0u, 0xFFFFu }, /* 5: BubbleWrap */
    {   1u, 200u, 0x0BB8u }, /* 6: LifeAura */
    {   1u, 300u, 0x0BB8u }  /* 7: BassAura300 */
};

static u32 actor_coll(const u8 *ewram, u32 actorAddr) {
    if (!ewram || !ew_ok(actorAddr, 0x60u, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, actorAddr + 0x54u);
}

/* 0x08012DB2 */
void RomStatusCollSyncPanel(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x0Cu, 4u)) {
        return;
    }
    ew_w8(ewram, coll + 8u, ew_r8(ewram, actorAddr + 0x12u));
    ew_w8(ewram, coll + 9u, ew_r8(ewram, actorAddr + 0x13u));
}

/* 0x08012DC0 */
void RomStatusCollDeactivate(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 4u, 4u)) {
        return;
    }
    ew_w8(ewram, coll + 1u, 0u);
}

/* 0x08012DC8 */
void RomStatusCollSetActive(u8 *ewram, u32 actorAddr, u8 val) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 4u, 4u)) {
        return;
    }
    ew_w8(ewram, coll + 1u, val);
}

/* 0x08012DCE: BN4_BARRIER_SET */
void RomStatusBarrierSet(u8 *ewram, u32 actorAddr, u8 kind) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x28u, 4u) || kind >= 8u) {
        return;
    }
    ew_w8(ewram, coll + 4u, kind);
    ew_w16(ewram, coll + 0x20u, s_barrierKinds[kind].hp);
    ew_w16(ewram, coll + 0x22u, s_barrierKinds[kind].minThreshold);
    ew_w16(ewram, coll + 0x24u, s_barrierKinds[kind].duration);
}

/* 0x08012DEC */
void RomStatusBarrierClear(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 8u, 4u)) {
        return;
    }
    ew_w32(ewram, actorAddr + 0x50u, 0u);
    ew_w8(ewram, coll + 4u, 0u);
}

/* 0x08012F82: BattleSetStatusBits */
void RomStatusSetBits(u8 *ewram, u32 actorAddr, u32 mask) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x68u, 4u)) {
        return;
    }
    ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) | mask);
}

/* 0x08012F8C: BattleClearStatusBits */
void RomStatusClearBits(u8 *ewram, u32 actorAddr, u32 mask) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x68u, 4u)) {
        return;
    }
    ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~mask);
}

/* 0x08012F96 */
u32 RomStatusGetBits(const u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x68u, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, coll + 0x64u);
}

/* 0x08012F9C */
void RomStatusSetAilmentBits(u8 *ewram, u32 actorAddr, u32 mask) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return;
    }
    ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) | mask);
}

/* 0x08012FA6 */
void RomStatusClearAilmentBits(u8 *ewram, u32 actorAddr, u32 mask) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return;
    }
    ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~mask);
}

/* 0x08012FB0 */
u32 RomStatusGetAilmentBits(const u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, coll + 0x68u);
}

/* 0x08013212: BN4_SET_STATUS_GIVEN */
void RomStatusSetGiven(u8 *ewram, u32 actorAddr, u8 val) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x10u, 4u)) {
        return;
    }
    ew_w8(ewram, coll + 0x0Eu, val);
}

/* 0x08013218 */
void RomStatusClearAllAilments(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return;
    }
    ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x0000E800u);
    ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00008068u);
    ew_w16(ewram, coll + 0x10u, 0u);
    ew_w16(ewram, coll + 0x12u, 0u);
    ew_w16(ewram, coll + 0x14u, 0u);
    ew_w16(ewram, coll + 0x16u, 0u);
}

/* 0x08013234 */
void RomStatusClearStunAilment(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return;
    }
    ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00000800u);
    ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000008u);
    ew_w16(ewram, coll + 0x10u, 0u);
}

/* 0x0801324A */
void RomStatusCheckHitStop(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x58u, 4u)) {
        return;
    }
    if ((ew_r32(ewram, coll + 0x54u) & 0x10u) != 0u) {
        ew_w16(ewram, actorAddr + 0x2Au, 0xFFFFu);
    }
}

/* 0x080133C0 */
void RomStatusDecFlinchTimer(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    u8 v;
    if (!ew_ok(coll, 0x0Cu, 4u)) {
        return;
    }
    v = ew_r8(ewram, coll + 0x0Bu);
    if (v != 0u) {
        ew_w8(ewram, coll + 0x0Bu, (u8)(v - 1u));
    }
}

/* 0x08013444 */
void RomStatusSetParam(u8 *ewram, u32 actorAddr, u32 lo, u32 hi) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x78u, 4u)) {
        return;
    }
    ew_w16(ewram, coll + 0x74u, (u16)((hi << 8) + lo));
}

static void apply_ailment_code_impl(u8 *ewram, u32 coll, u8 code) {
    u32 group = (u32)(code >> 4);
    u32 tier  = (u32)(code & 0x0Fu);
    const struct RomStatusDurEntry *e;

    if (code == 0u || group == 0u || group > 4u || tier >= 4u) {
        return;
    }
    e = &s_statusDurTable[group - 1u][tier];
    ew_w16(ewram, coll + (u32)e->timerOff, e->frames);
    ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) | e->ailmentMask);
}

/* 0x08013470 */
void RomStatusApplyPendingAilment(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    u8 code;
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return;
    }
    code = ew_r8(ewram, coll + 0x0Fu);
    if (code != 0u) {
        apply_ailment_code_impl(ewram, coll, code);
    }
}

/* 0x08013498 */
void RomStatusApplyPendingAilmentGroup1(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    u8 code;
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return;
    }
    code = ew_r8(ewram, coll + 0x0Fu);
    if (code != 0u && (code >> 4) == 1u) {
        apply_ailment_code_impl(ewram, coll, code);
    }
}

/* 0x080134C4: writes timer to [timerActor+0x54] (r0), ORs ailment mask into [ailmentActor+0x54] (r5) */
void RomStatusApplyAilmentCode(u8 *ewram, u32 timerActorAddr, u32 ailmentActorAddr, u8 code) {
    u32 timerColl = actor_coll(ewram, timerActorAddr);
    u32 ailColl   = actor_coll(ewram, ailmentActorAddr);
    u32 group = (u32)(code >> 4);
    u32 tier  = (u32)(code & 0x0Fu);
    const struct RomStatusDurEntry *e;

    if (code == 0u || group == 0u || group > 4u || tier >= 4u) {
        return;
    }
    if (!ew_ok(timerColl, 0x1Cu, 4u) || !ew_ok(ailColl, 0x6Cu, 4u)) {
        return;
    }
    e = &s_statusDurTable[group - 1u][tier];
    ew_w16(ewram, timerColl + (u32)e->timerOff, e->frames);
    ew_w32(ewram, ailColl + 0x68u, ew_r32(ewram, ailColl + 0x68u) | e->ailmentMask);
}

/* 0x080134EC */
void RomStatusClearScratch(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x74u, 4u)) {
        return;
    }
    ew_w32(ewram, coll + 0x6Cu, 0u);
    ew_w32(ewram, coll + 0x70u, 0u);
}

/* 0x080134F6: returns 1 if SFX 0xB0 should be played, 0 otherwise */
u32 RomStatusStepShadowTimer(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    u16 t;
    u32 playSfx = 0u;

    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return 0u;
    }
    t = ew_r16(ewram, coll + 0x18u);
    if (t == 0u && (ew_r32(ewram, coll + 0x68u) & 2u) != 0u) {
        t = 0x78u;
        ew_w16(ewram, coll + 0x18u, t);
    }
    ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~2u);

    t = ew_r16(ewram, coll + 0x18u);
    if (t == 0u) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00000202u);
        return 0u;
    }
    t = (u16)(t - 1u);
    ew_w16(ewram, coll + 0x18u, t);
    if (t > 0u) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) | 0x00000200u);
        return 0u;
    }
    if ((ew_r32(ewram, coll + 0x64u) & 2u) != 0u) {
        playSfx = 1u;
    }
    ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00000202u);
    return playSfx;
}

/* 0x08013548 */
void RomStatusCancelShadowOnHit(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x58u, 4u)) {
        return;
    }
    if (ew_r16(ewram, coll + 0x18u) != 0u && (ew_r32(ewram, coll + 0x54u) & 4u) != 0u) {
        ew_w16(ewram, coll + 0x18u, 0u);
    }
}

/* 0x08013560 */
void RomStatusClearShadowTimer(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x1Au, 4u)) {
        return;
    }
    ew_w16(ewram, coll + 0x18u, 0u);
}

/* 0x08013568 */
void RomStatusResetHitFrameState(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    u32 i;
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return;
    }
    ew_w8(ewram, coll + 0x0Du, 0u);
    ew_w8(ewram, coll + 0x0Fu, 0u);
    ew_w16(ewram, coll + 0x48u, 0u);
    for (i = 0u; i < 0x14u; i += 2u) {
        ew_w16(ewram, coll + 0x28u + i, 0u);
    }
    ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000106u);
}

/* 0x08013588 */
void RomStatusZeroHitDamageSlots(u8 *ewram, u32 actorAddr) {
    u32 coll = actor_coll(ewram, actorAddr);
    u32 i;
    if (!ew_ok(coll, 0x3Cu, 4u)) {
        return;
    }
    for (i = 0u; i < 0x14u; i += 2u) {
        ew_w16(ewram, coll + 0x28u + i, 0u);
    }
}

/* 0x0800AE58: step all 5 timed status ailments on actorAddr.
 * Splits out the two sub_080E23B2 VFX spawns into *outSpawnFxMask:
 *   bit 0: spawn VFX kind 0 (r7 = coll + 0x6C)
 *   bit 1: spawn VFX kind 1 (r7 = coll + 0x70)
 */
void RomStatusStepAllTimed(u8 *ewram, u32 actorAddr, u8 *outSpawnFxMask) {
    u32 coll = actor_coll(ewram, actorAddr);
    u32 snapAilment;
    u8 fxMask = 0u;
    s32 v;

    if (outSpawnFxMask) {
        *outSpawnFxMask = 0u;
    }
    if (!ew_ok(coll, 0x74u, 4u)) {
        return;
    }
    snapAilment = ew_r32(ewram, coll + 0x68u);

    /* 1. +0x10: Paralyze / Stun (status 0x0800, ailment 0x08) */
    v = (s32)ew_r16(ewram, coll + 0x10u) - 1;
    ew_w16(ewram, coll + 0x10u, (u16)v);
    if (v <= 0) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00000800u);
        ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000008u);
        ew_w16(ewram, coll + 0x10u, 0u);
    } else {
        if ((snapAilment & 0x08u) != 0u) {
            ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000088u);
            if (ew_r32(ewram, actorAddr + 0x5Cu) == 0u) {
                ew_w32(ewram, actorAddr + 0x5Cu, ew_r32(ewram, actorAddr + 8u));
            }
            ew_w8(ewram, actorAddr + 9u, 4u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            ew_w16(ewram, coll + 0x12u, 0u);
        }
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00008000u);
        if ((ew_r32(ewram, coll + 0x64u) & 0x00000800u) == 0u) {
            ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) | 0x00000800u);
            if (ew_r32(ewram, actorAddr + 0x5Cu) == 0u) {
                ew_w32(ewram, actorAddr + 0x5Cu, ew_r32(ewram, actorAddr + 8u));
            }
            ew_w8(ewram, actorAddr + 9u, 4u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }

    /* 2. +0x12: Confuse / Dizzy (status 0x8000, ailment 0x80, VFX slot +0x6C) */
    v = (s32)ew_r16(ewram, coll + 0x12u) - 1;
    ew_w16(ewram, coll + 0x12u, (u16)v);
    if (v <= 0) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00008000u);
        ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000080u);
        ew_w16(ewram, coll + 0x12u, 0u);
        ew_w32(ewram, coll + 0x6Cu, 0u);
    } else {
        if ((snapAilment & 0x80u) != 0u) {
            ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000088u);
            ew_w16(ewram, coll + 0x10u, 0u);
        }
        ew_w32(ewram, coll + 0x64u, (ew_r32(ewram, coll + 0x64u) | 0x00008000u) & ~0x00000800u);
        if (ew_r32(ewram, coll + 0x6Cu) == 0u) {
            fxMask |= 1u;
        }
    }

    /* 3. +0x16: Blind (status 0x4000, ailment 0x40) */
    v = (s32)ew_r16(ewram, coll + 0x16u) - 1;
    ew_w16(ewram, coll + 0x16u, (u16)v);
    if (v <= 0) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00004000u);
        ew_w16(ewram, coll + 0x16u, 0u);
    } else if ((snapAilment & 0x40u) != 0u) {
        ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000040u);
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) | 0x00004000u);
    }

    /* 4. +0x14: Status3 (status 0x2000, ailment 0x20, VFX slot +0x70) */
    v = (s32)ew_r16(ewram, coll + 0x14u) - 1;
    ew_w16(ewram, coll + 0x14u, (u16)v);
    if (v <= 0) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00002000u);
        ew_w16(ewram, coll + 0x14u, 0u);
        ew_w32(ewram, coll + 0x70u, 0u);
    } else if ((snapAilment & 0x20u) != 0u) {
        ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000020u);
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) | 0x00002000u);
        if (ew_r32(ewram, coll + 0x70u) == 0u) {
            fxMask |= 2u;
        }
    }

    /* 5. +0x1C: Mark (status 0x0008) */
    v = (s32)ew_r16(ewram, coll + 0x1Cu) - 1;
    ew_w16(ewram, coll + 0x1Cu, (u16)v);
    if (v <= 0) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00000008u);
        ew_w16(ewram, coll + 0x1Cu, 0u);
    } else {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) | 0x00000008u);
    }

    if (outSpawnFxMask) {
        *outSpawnFxMask = fxMask;
    }
}

/* 0x08012860 (RS == BM, cprep5 A3): normalize [coll+0x1E] hit-power flags:
 * clears top 2 bits (& 0x3FFF); bit 14 doubles power; bit 13 sets +0x0E=0x12, +0x0C=0. */
void RomStatusNormalizeHitPower(u8 *ewram, u32 collAddr) {
    u16 raw;
    if (!ewram || !ew_ok(collAddr, 0x20u, 4u)) {
        return;
    }
    raw = ew_r16(ewram, collAddr + 0x1Eu);
    ew_w16(ewram, collAddr + 0x1Eu, (u16)(raw & 0x3FFFu));
    if ((raw & 0x4000u) != 0u) {
        u16 v = ew_r16(ewram, collAddr + 0x1Eu);
        ew_w16(ewram, collAddr + 0x1Eu, (u16)(v + v));
    }
    if ((raw & 0x2000u) != 0u) {
        ew_w8(ewram, collAddr + 0x0Eu, 0x12u);
        ew_w8(ewram, collAddr + 0x0Cu, 0u);
    }
}

/* 0x08012EF6 (RS == BM, cprep5 A3): BN4_COLL_MASKS[region*2 + side] (table at dat_08012660) */
u32 RomStatusGetCollMask(const u8 *rom, u32 romSize, u32 masksTableAddr, u32 side, u32 region) {
    u32 addr = masksTableAddr + (region << 3) + (side << 2);
    u32 o;
    if (!rom || addr < 0x08000000u) {
        return 0u;
    }
    o = addr - 0x08000000u;
    if (o + 4u > romSize) {
        return 0u;
    }
    return (u32)rom[o] | ((u32)rom[o + 1u] << 8) | ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
}

/* 0x08012ED0 (BN4_COLL_REGION_SET, RS == BM, cprep5 A3; unblocks 6 Soul passive functions):
 * Sets [coll+0x0C]=field0C, [coll+0x1E]=[actor+0x2C], [coll+0x58]=mask(side, region1),
 * preserves ROM quirk `str r0, [r4, #0x5c]` (r4=region2; ignored when not in EWRAM),
 * then calls RomStatusNormalizeHitPower(coll). */
void RomStatusCollRegionSet(u8 *ewram, const u8 *rom, u32 romSize, u32 masksTableAddr,
                            u32 actorAddr, u32 region1, u32 region2, u8 field0C) {
    u32 coll = actor_coll(ewram, actorAddr);
    u32 side;
    u32 m1, m2;

    if (!ew_ok(coll, 0x60u, 4u)) {
        return;
    }
    ew_w8(ewram, coll + 0x0Cu, field0C);
    ew_w16(ewram, coll + 0x1Eu, ew_r16(ewram, actorAddr + 0x2Cu));
    side = (u32)ew_r8(ewram, actorAddr + 0x16u);
    m1 = RomStatusGetCollMask(rom, romSize, masksTableAddr, side, region1);
    ew_w32(ewram, coll + 0x58u, m1);
    m2 = RomStatusGetCollMask(rom, romSize, masksTableAddr, side, region2);
    /* ROM quirk at 0x08012EE8: `str r0, [r4, #0x5c]` uses r4 (= region2), not r7 (= coll). */
    if (ew_ok(region2 + 0x5Cu, 4u, 4u)) {
        ew_w32(ewram, region2 + 0x5Cu, m2);
    }
    RomStatusNormalizeHitPower(ewram, coll);
}

/* 0x08012968 (RS == BM, cprep6 A2): OR [coll+0x78] into panel-bitfield [0x020360C0 + ((row<<3)+col)*4] */
void RomStatusPanelBitOr(u8 *ewram, u32 col, u32 row, u32 collAddr) {
    u32 dst = 0x020360C0u + (((row << 3) + col) << 2);
    if (!ewram || !ew_ok(dst, 4u, 4u) || !ew_ok(collAddr + 0x78u, 4u, 4u)) {
        return;
    }
    ew_w32(ewram, dst, ew_r32(ewram, dst) | ew_r32(ewram, collAddr + 0x78u));
}

/* 0x08012980 (RS == BM, cprep6 A2): clear [coll+0x78] in panel-bitfield, return (old & mask) != 0 */
u32 RomStatusPanelBitClear(u8 *ewram, u32 col, u32 row, u32 collAddr) {
    u32 dst = 0x020360C0u + (((row << 3) + col) << 2);
    u32 oldVal, mask;
    if (!ewram || !ew_ok(dst, 4u, 4u) || !ew_ok(collAddr + 0x78u, 4u, 4u)) {
        return 0u;
    }
    oldVal = ew_r32(ewram, dst);
    mask = ew_r32(ewram, collAddr + 0x78u);
    ew_w32(ewram, dst, oldVal & ~mask);
    return ((oldVal & mask) != 0u) ? 1u : 0u;
}

static u32 st_rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    u32 o;
    if (!rom || addr < 0x08000000u) return 0u;
    o = addr - 0x08000000u;
    if (o + 4u > romSize) return 0u;
    return (u32)rom[o] | ((u32)rom[o + 1u] << 8) | ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
}

static s8 st_rom_rs8(const u8 *rom, u32 romSize, u32 addr) {
    u32 o;
    if (!rom || addr < 0x08000000u) return 0x7F;
    o = addr - 0x08000000u;
    if (o >= romSize) return 0x7F;
    return (s8)rom[o];
}

/* 0x08012894 (RS == BM, cprep6 A2): panel-shape collision registration loop.
 * Delegates sub_08009EAC (panelCheckFn) and sub_08009ADC (panelMarkFn) to caller. */
void RomStatusApplyPanelShape(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 patternsTableAddr, u32 masksTableAddr,
                              u32 collAddr,
                              RomPanelCheckFn panelCheckFn,
                              RomPanelMarkFn panelMarkFn,
                              void *ctx) {
    u8 shape;
    if (!ewram || !rom || !ew_ok(collAddr, 0x7Cu, 4u)) {
        return;
    }
    shape = ew_r8(ewram, collAddr + 1u);
    if ((shape & 0x80u) == 0u) {
        u32 patPtr = st_rom_r32(rom, romSize, patternsTableAddr + ((u32)shape << 2));
        s32 dir = (ew_r8(ewram, collAddr + 3u) == 0u) ? 1 : -1;
        u32 baseCol = (u32)ew_r8(ewram, collAddr + 8u);
        u32 baseRow = (u32)ew_r8(ewram, collAddr + 9u);
        for (;;) {
            s8 dx = st_rom_rs8(rom, romSize, patPtr);
            s8 dy;
            u32 c, r;
            if (dx == 0x7F) {
                break;
            }
            dy = st_rom_rs8(rom, romSize, patPtr + 1u);
            c = (u32)((s32)baseCol + dir * (s32)dx);
            r = (u32)((s32)baseRow + (s32)dy);
            RomStatusPanelBitOr(ewram, c, r, collAddr);
            if (panelMarkFn) {
                panelMarkFn(c, r, ctx);
            }
            patPtr += 2u;
        }
    } else {
        u32 idx = (u32)(shape & 0x7Fu) << 3;
        u32 m0 = st_rom_r32(rom, romSize, masksTableAddr + idx);
        u32 m1 = st_rom_r32(rom, romSize, masksTableAddr + idx + 4u);
        u32 r, c;
        for (r = 1u; r <= 3u; ++r) {
            for (c = 1u; c <= 6u; ++c) {
                if (!panelCheckFn || panelCheckFn(c, r, m0, m1, ctx) != 0u) {
                    RomStatusPanelBitOr(ewram, c, r, collAddr);
                    if (panelMarkFn) {
                        /* ROM quirk at 0x08012906: passes r0=r7 (row), r1=r8 */
                        panelMarkFn(c, r, ctx);
                    }
                }
            }
        }
    }
}

/* 0x08012D62 (RS == BM, cprep8 B5 — 0/254/467 calls): RomStatusBeginStep.
 * Unblocked by cprep6 A1 (ZeroFillByHalfword 0x08000918) + A2 (RomStatusApplyPanelShape 0x08012894). */
void RomStatusBeginStep(u8 *ewram, const u8 *rom, u32 romSize,
                        u32 actorAddr, u32 timeStopActive,
                        u32 patternsTableAddr, u32 masksTableAddr,
                        RomPanelCheckFn panelCheckFn, RomPanelMarkFn panelMarkFn, void *ctx)
{
    u32 coll = actor_coll(ewram, actorAddr);
    if (!ewram || !ew_ok(coll, 0x84u, 4u)) {
        return;
    }
    ew_w32(ewram, coll + 0x80u, ew_r32(ewram, coll + 0x80u) | ew_r32(ewram, coll + 0x54u));
    if (timeStopActive == 0u) {
        ew_w8(ewram, coll + 0x0Du, 0u);
        ew_w8(ewram, coll + 0x26u, 0u);
        ew_w32(ewram, coll + 0x80u, 0u);
    }
    ew_w8(ewram, coll + 0x0Fu, 0u);
    RomGbaZeroFillByHalfword(ewram, coll + 0x28u, 0x30u);
    RomStatusApplyPanelShape(ewram, rom, romSize, patternsTableAddr, masksTableAddr, coll,
                             panelCheckFn, panelMarkFn, ctx);
}

/* 0x080131E4 (RS == BM, cprep8 B5 — 0/254/467 calls): RomStatusApplyMoodDamage.
 * Unblocked by cprep6 A3 (0x08007A12 & 0x080406A4) + N3 (0x0800F4FA & 0x0800F546). */
void RomStatusApplyMoodDamage(u8 *ewram, u32 slAddr, u32 flagsBaseAddr, u32 actorAddr,
                              RomStatusMoodFn moodHitFn, RomStatusMoodFn moodDmgFn, void *ctx)
{
    u32 coll;
    u16 hit38;
    u16 dmg36;
    u32 side;

    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        return;
    }
    if (RomBattleIsBlockedByState(ewram, slAddr) != 0u) {
        return;
    }
    if (RomBattleIsDemoOrLockedFlag(ewram, flagsBaseAddr) != 0u) {
        return;
    }
    coll = actor_coll(ewram, actorAddr);
    if (!ew_ok(coll, 0x3Au, 4u)) {
        return;
    }
    side = (u32)ew_r8(ewram, actorAddr + 0x16u);
    hit38 = ew_r16(ewram, coll + 0x38u);
    if (hit38 != 0u && moodHitFn) {
        moodHitFn(side ^ 1u, (u32)hit38, ctx);
    }
    dmg36 = ew_r16(ewram, coll + 0x36u);
    if (moodDmgFn) {
        moodDmgFn(side, (u32)dmg36, ctx);
    }
}

/* 0x080133CE (RS == BM, cprep8 B5 — 0/254/467 calls): RomStatusSpawnAilmentVfx.
 * Pure early-out on elem without timer or timer == 0.
 * [CALLS UNHOOKED: sub_0800AB88, sub_08011878, VFX spawn 0x080E9988] via optional spawnFn.
 * Returns 1 if VFX spawn was needed (and invoked if spawnFn != NULL), 0 on early-out. */
u32 RomStatusSpawnAilmentVfx(const u8 *ewram, u32 actorAddr, RomStatusVfxSpawnFn spawnFn, void *ctx)
{
    static const u8 s_elemOff[8] = { 0xFFu, 0x2Eu, 0x30u, 0x32u, 0x2Cu, 0u, 0u, 0u }; /* dat_08013408 */
    u32 coll = actor_coll(ewram, actorAddr);
    u8 elem;
    u8 off;

    if (!ewram || !ew_ok(coll, 0x34u, 4u)) {
        return 0u;
    }
    elem = ew_r8(ewram, coll + 2u);
    if (elem >= 8u) {
        return 0u;
    }
    off = s_elemOff[elem];
    if (off == 0xFFu || ew_r16(ewram, coll + (u32)off) == 0u) {
        return 0u;
    }
    if (spawnFn) {
        spawnFn(actorAddr, ctx);
    }
    return 1u;
}

/* 0x08013410 (RS == BM, cprep8 B5 — 0/254/467 calls): RomStatusCheckCounterHit.
 * Pure early-out when (u32[coll + 0x54] & 0x40) == 0.
 * [CALLS UNHOOKED: HUD banner 0x080162CC, PlaySoundEffect 0x08000560] via optional callbacks.
 * Returns 1 if counter-hit branch fired, 0 on early-out. */
u32 RomStatusCheckCounterHit(u8 *ewram, u32 actorAddr,
                             RomStatusCounterBannerFn bannerFn, RomStatusPlaySfxFn sfxFn, void *ctx)
{
    u32 coll = actor_coll(ewram, actorAddr);
    u32 flags54;

    if (!ewram || !ew_ok(coll, 0x58u, 4u)) {
        return 0u;
    }
    flags54 = ew_r32(ewram, coll + 0x54u);
    if ((flags54 & 0x40u) == 0u) {
        return 0u;
    }
    ew_w8(ewram, coll + 0x0Bu, 0u);
    if (bannerFn) {
        bannerFn(ctx);
    }
    if (sfxFn) {
        sfxFn(0x10Au, ctx); /* 0xB + 0xFF */
    }
    if (ew_r16(ewram, coll + 0x28u) != 0u && (flags54 & 0x80u) != 0u) {
        if (sfxFn) {
            sfxFn(0x73u, ctx);
        }
    }
    return 1u;
}
