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

/* 0x08012860 (RS == BM, cprep5 A3, fixed cprep23 A3): normalize [coll+0x1E] hit-power flags:
 * clears top 2 bits (& 0x3FFF); bit 15 (0x8000) doubles power; bit 14 (0x4000) sets +0x0E=0x12, +0x0C=0. */
void RomStatusNormalizeHitPower(u8 *ewram, u32 collAddr) {
    u16 raw;
    if (!ewram || !ew_ok(collAddr, 0x20u, 4u)) {
        return;
    }
    raw = ew_r16(ewram, collAddr + 0x1Eu);
    ew_w16(ewram, collAddr + 0x1Eu, (u16)(raw & 0x3FFFu));
    if ((raw & 0x8000u) != 0u) {
        u16 v = ew_r16(ewram, collAddr + 0x1Eu);
        ew_w16(ewram, collAddr + 0x1Eu, (u16)(v + v));
    }
    if ((raw & 0x4000u) != 0u) {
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

/* 0x08012980 (RS == BM, cprep6 A2 / cprep25 A7): clear [coll+0x78] in panel-bitfield.
 * Returns the OLD word left in r0 by the asm (CPSR Z reflects (oldVal & mask) == 0). */
u32 RomStatusPanelBitClear(u8 *ewram, u32 col, u32 row, u32 collAddr) {
    u32 dst = 0x020360C0u + (((row << 3) + col) << 2);
    u32 oldVal, mask;
    if (!ewram || !ew_ok(dst, 4u, 4u) || !ew_ok(collAddr + 0x78u, 4u, 4u)) {
        return 0u;
    }
    oldVal = ew_r32(ewram, dst);
    mask = ew_r32(ewram, collAddr + 0x78u);
    ew_w32(ewram, dst, oldVal & ~mask);
    return oldVal;
}

/* 0x08012980 (cprep25 A7): also reports Z-derived wasSet ((oldVal & mask) != 0). */
u32 RomStatusPanelBitClearEx(u8 *ewram, u32 col, u32 row, u32 collAddr, u32 *outWasSet) {
    u32 dst = 0x020360C0u + (((row << 3) + col) << 2);
    u32 oldVal, mask;
    if (!ewram || !ew_ok(dst, 4u, 4u) || !ew_ok(collAddr + 0x78u, 4u, 4u)) {
        if (outWasSet) *outWasSet = 0u;
        return 0u;
    }
    oldVal = ew_r32(ewram, dst);
    mask = ew_r32(ewram, collAddr + 0x78u);
    ew_w32(ewram, dst, oldVal & ~mask);
    if (outWasSet) {
        *outWasSet = ((oldVal & mask) != 0u) ? 1u : 0u;
    }
    return oldVal;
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
                        /* ROM quirk at 0x08012906: passes r0=r7 (row), r1=r8 (see RomStatusApplyPanelShapeEx). */
                        panelMarkFn(c, r, ctx);
                    }
                }
            }
        }
    }
}

/* 0x08012894 (cprep25 A8): exact r8 in/out variant — mask path calls 0x08009ADC with (r0=row, r1=caller_r8),
 * and both paths return with *ioR8 = collAddr (matching asm's `push {r0}; ...; pop {r0}; mov r8, r0`). */
void RomStatusApplyPanelShapeEx(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 patternsTableAddr, u32 masksTableAddr,
                                u32 collAddr, u32 *ioR8,
                                RomPanelCheckFn panelCheckFn,
                                RomPanelMarkFn panelMarkFn,
                                void *ctx) {
    u8 shape;
    u32 callerR8 = ioR8 ? *ioR8 : 0u;
    if (!ewram || !rom || !ew_ok(collAddr, 0x7Cu, 4u)) {
        return;
    }
    shape = ew_r8(ewram, collAddr + 1u);
    if ((shape & 0x80u) == 0u) {
        u32 patPtr = st_rom_r32(rom, romSize, patternsTableAddr + ((u32)shape << 2));
        s32 dir = (ew_r8(ewram, collAddr + 3u) == 0u) ? 1 : -1;
        u32 baseCol = (u32)ew_r8(ewram, collAddr + 8u);
        u32 baseRow = (u32)ew_r8(ewram, collAddr + 9u);
        u32 guard;
        for (guard = 0u; guard < 64u; ++guard) {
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
                        /* Exact asm at 0x08012906: r0 = r7 (row), r1 = r8 (caller's r8). */
                        panelMarkFn(r, callerR8, ctx);
                    }
                }
            }
        }
    }
    if (ioR8) {
        *ioR8 = collAddr;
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

/* ============================================================================
 * cprep22: Hit & damage application leaves + callers of BattleActorSubHP
 *   0x08007EE2  (RS == BM)  RomGbaBattleGetSideFlagByte
 *   0x0800C194  (RS == BM)  RomGbaBattleSideBugDrainStep
 *   0x08010278  (RS == BM)  RomGbaBattleActorKnockbackDispatch
 *   0x080115A2  (RS == BM)  RomGbaBattleActorFreezeCrushDispatch
 *   0x080116EA  (RS == BM)  RomGbaBattleActorBubbleTrapDispatch
 *   0x080117B6  (RS == BM)  RomGbaBattleActorUpdateDrawVis
 *   0x080117FC  (RS == BM)  RomGbaBattleActorTimeStopJitterStep
 *   0x08014058  (RS == BM)  RomGbaBattleEnemyHitAndRunNormal
 *   0x0801416C  (RS == BM)  RomGbaBattleEnemyHitAndRunStopAll
 *   0x0801427A  (RS == BM)  RomGbaBattleEnemyHitAndRunBoss
 *   0x080E387A  (BM 0x080E3886)  RomGbaBattleSpawnPanelCrackFx
 *   0x080E4568  (BM 0x080E4574)  RomGbaBattlePanelChangerSpawn
 *   0x080E53D0  (BM 0x080E53DC)  RomGbaBattlePanelDamageApplyStep
 * ============================================================================ */

static u32 cprep22_battle_state(const u8 *ewram, u32 slAddr)
{
    if (!ewram || !ew_ok(slAddr, 0x1Cu, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, slAddr + 0x18u);
}

/* 0x08007948: BN4_TIME_STOP -> ([battleState + 0x32] & 4) */
static u32 cprep22_time_stop(const u8 *ewram, u32 slAddr)
{
    u32 bs = cprep22_battle_state(ewram, slAddr);
    if (!ew_ok(bs, 0x34u, 2u)) {
        return 0u;
    }
    return (u32)(ew_r16(ewram, bs + 0x32u) & 4u);
}

/* 0x0800C456: BN4_FIND_PLAYER (3-slot search on opponent side) */
static u32 cprep22_find_player(const u8 *ewram, u32 slAddr, u32 side)
{
    u32 bs = cprep22_battle_state(ewram, slAddr);
    u32 i;

    if (!ew_ok(bs, 0x54u, 4u)) {
        return 0u;
    }
    if (((u32)ew_r8(ewram, bs + 0x0Du) ^ side) == 0u) {
        return ew_r32(ewram, bs + 0x44u);
    }
    for (i = 0u; i < 3u; ++i) {
        u32 p = ew_r32(ewram, bs + 0x48u + i * 4u);
        if (p != 0u) {
            return p;
        }
    }
    return 0u;
}

/* 0x0800AB92: BattleActorSubHP (clamps at 0 via signed compare, returns remaining HP) */
static u16 cprep22_actor_sub_hp(u8 *ewram, u32 actorAddr, u32 dmg)
{
    u32 cur;
    s32 rem;

    if (!ewram || !ew_ok(actorAddr, 0x26u, 2u)) {
        return 0u;
    }
    cur = (u32)ew_r16(ewram, actorAddr + 0x24u);
    rem = (s32)cur - (s32)dmg;
    if (rem < 0) {
        rem = 0;
    }
    ew_w16(ewram, actorAddr + 0x24u, (u16)(u32)rem);
    return (u16)(u32)rem;
}

/* 0x08001B00: GetRNG (EWRAM 0x02001790, xor 0x873CA9E5) */
static u32 cprep22_get_rng(u8 *ewram)
{
    u32 s;
    if (!ewram || !ew_ok(0x02001790u, 0u, 4u)) {
        return 0u;
    }
    s = ew_r32(ewram, 0x02001790u);
    s = (((s << 1) | (s >> 31)) + 1u) ^ 0x873CA9E5u;
    ew_w32(ewram, 0x02001790u, s);
    return s;
}

/* 0x08002E1C: SpriteObj_SetPaletteBankMax */
static void cprep22_sprite_set_pal_max(u8 *ewram, u32 actorAddr)
{
    u32 sp;
    u8 v;
    if (!ewram || !ew_ok(actorAddr, 3u, 1u)) {
        return;
    }
    sp = actorAddr + ((u32)ew_r8(ewram, actorAddr + 2u) & 0xF0u);
    if (!ew_ok(sp, 0x16u, 1u)) {
        return;
    }
    v = (u8)((ew_r8(ewram, sp + 0x15u) & 0x0Fu) | 0xF0u);
    ew_w8(ewram, sp + 0x15u, v);
}

/* 0x08002F3A: SpriteObj_ClearFlashColor */
static void cprep22_sprite_clear_flash(u8 *ewram, u32 actorAddr)
{
    u32 sp;
    if (!ewram || !ew_ok(actorAddr, 3u, 1u)) {
        return;
    }
    sp = actorAddr + ((u32)ew_r8(ewram, actorAddr + 2u) & 0xF0u);
    if (!ew_ok(sp, 8u, 2u)) {
        return;
    }
    ew_w16(ewram, sp + 6u, 0u);
}

/* 0x08007EE2 (RS == BM, 9 lines): reads battleState[0x14 + side]. */
u8 RomGbaBattleGetSideFlagByte(const u8 *ewram, u32 slAddr, u32 side)
{
    u32 bs = cprep22_battle_state(ewram, slAddr);
    u32 off = side + 0x14u;
    if (!ew_ok(bs, off, 1u)) {
        return 0u;
    }
    return ew_r8(ewram, bs + off);
}

/* 0x0800C194 (RS == BM, 35 lines): per-side periodic 1-HP bug drain (NaviByte +0x0F,
 * timer at aux58+4).
 * ROM quirk: on early branch when sideFlag bit 0 == 0 or drainInterval == 0, asm jumps
 * to `_0800C1D0` while r4 still holds `side` (0 or 1, BIOS ROM), so `strb 0, [r4, #4]`
 * is a hardware no-op. `ew_ok` naturally preserves that no-op for non-EWRAM r4.
 * Returns 1 if 1 HP was drained, 0 otherwise. */
u32 RomGbaBattleSideBugDrainStep(u8 *ewram, u32 slAddr, u32 side)
{
    u32 r4 = side;
    u32 r6;
    u32 actorAddr;
    u32 hp;
    u32 r3;
    u32 naviAddr;

    if (!ewram) {
        return 0u;
    }
    if ((RomGbaBattleGetSideFlagByte(ewram, slAddr, side) & 1u) == 0u) {
        if (ew_ok(r4, 4u, 1u)) {
            ew_w8(ewram, r4 + 4u, 0u);
        }
        return 0u;
    }
    /* 0x0800D772 (BN4_NAVI_BYTE_SIDE): 0x0203BEC0 + side*0x40 + 0x0F */
    naviAddr = 0x0203BEC0u + side * 0x40u;
    if (!ew_ok(naviAddr, 0x0Fu, 1u)) {
        return 0u;
    }
    r6 = (u32)ew_r8(ewram, naviAddr + 0x0Fu);
    if (r6 == 0u) {
        if (ew_ok(r4, 4u, 1u)) {
            ew_w8(ewram, r4 + 4u, 0u);
        }
        return 0u;
    }
    actorAddr = cprep22_find_player(ewram, slAddr, side);
    if (actorAddr == 0u || !ew_ok(actorAddr, 0x5Cu, 4u)) {
        return 0u;
    }
    r4 = ew_r32(ewram, actorAddr + 0x58u);
    hp = (u32)ew_r16(ewram, actorAddr + 0x24u);
    if ((s32)hp <= 1) {
        return 0u;
    }
    if (!ew_ok(r4, 4u, 1u)) {
        return 0u;
    }
    r3 = (u32)ew_r8(ewram, r4 + 4u) + 1u;
    ew_w8(ewram, r4 + 4u, (u8)r3);
    if ((s32)r3 < (s32)r6) {
        return 0u;
    }
    cprep22_actor_sub_hp(ewram, actorAddr, 1u);
    ew_w8(ewram, r4 + 4u, 0u);
    return 1u;
}

/* 0x08010278 (RS == BM, 18 lines): knockback sub-state dispatcher via [actor+0x1F]
 * into dat_0801028C ({0x08010294, 0x080102FC}). Returns dispatched ROM address or 0. */
u32 RomGbaBattleActorKnockbackDispatch(const u8 *ewram, u32 actorAddr,
                                       RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[2] = { 0x08010294u, 0x080102FCu };
    u8 idx;
    u32 target;

    if (!ewram || !ew_ok(actorAddr, 0x20u, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x1Fu);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080115A2 (RS == BM, 22 lines): freeze/crush sub-state dispatcher via [actor+0x18]
 * into dat_080115B4 (6 Thumb entries). Returns dispatched ROM address or 0. */
u32 RomGbaBattleActorFreezeCrushDispatch(const u8 *ewram, u32 actorAddr,
                                         RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[6] = {
        0x080115CDu, 0x08011625u, 0x08011643u,
        0x08011657u, 0x0801169Bu, 0x080116E9u
    };
    u8 idx;
    u32 target;

    if (!ewram || !ew_ok(actorAddr, 0x19u, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x18u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 6u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080116EA (RS == BM, 17 lines): bubble-trap sub-state dispatcher via [actor+0x18]
 * into dat_080116FC ({0x08011704, 0x08011746}). Returns dispatched ROM address or 0. */
u32 RomGbaBattleActorBubbleTrapDispatch(const u8 *ewram, u32 actorAddr,
                                        RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[2] = { 0x08011704u, 0x08011746u };
    u8 idx;
    u32 target;

    if (!ewram || !ew_ok(actorAddr, 0x19u, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x18u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080117B6 (RS == BM, 38 lines): updates actor draw visibility bit 1 ([actor+0] & 2)
 * based on BN4_TIME_STOP and opposing player's status bit 0x2000 (blind/hide). */
void RomGbaBattleActorUpdateDrawVis(u8 *ewram, u32 slAddr, u32 actorAddr)
{
    u32 bs;
    u8 side;
    u32 opp;

    if (!ewram || !ew_ok(actorAddr, 0x17u, 1u)) {
        return;
    }
    if (cprep22_time_stop(ewram, slAddr) == 0u) {
        ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) | 2u));
    }
    bs = cprep22_battle_state(ewram, slAddr);
    if (!ew_ok(bs, 0x0Eu, 1u)) {
        return;
    }
    side = ew_r8(ewram, actorAddr + 0x16u);
    if ((u32)(ew_r8(ewram, bs + 0x0Du) ^ side) == 0u) {
        return;
    }
    opp = cprep22_find_player(ewram, slAddr, (u32)(side ^ 1u));
    if (opp == 0u) {
        return;
    }
    if ((RomStatusGetBits(ewram, opp) & 0x2000u) != 0u) {
        ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) & (u8)(~2u)));
    }
}

/* 0x080117FC (RS == BM, 68 lines): time-stop hit-jitter step.
 * Calls 0x080117B6, saves base (x16, z16) on first frame, arms 30-frame jitter on
 * pending damage [coll+0x28] != 0, and applies 0x08014620 (mask=3) using GetRNG. */
void RomGbaBattleActorTimeStopJitterStep(u8 *ewram, u32 slAddr, u32 actorAddr)
{
    u32 coll;
    u8 timer;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    RomGbaBattleActorUpdateDrawVis(ewram, slAddr, actorAddr);
    if (ew_r8(ewram, actorAddr + 0x18u) == 0u) {
        ew_w16(ewram, actorAddr + 0x30u, ew_r16(ewram, actorAddr + 0x36u));
        ew_w16(ewram, actorAddr + 0x32u, ew_r16(ewram, actorAddr + 0x3Eu));
        ew_w8(ewram, actorAddr + 0x19u, 0u);
        ew_w8(ewram, actorAddr + 0x18u, 4u);
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll, 0x2Au, 2u) && ew_r16(ewram, coll + 0x28u) != 0u) {
        ew_w8(ewram, actorAddr + 0x19u, 0x1Eu);
    }
    timer = ew_r8(ewram, actorAddr + 0x19u);
    if (timer != 0u) {
        u32 r;
        u32 r1;
        u32 r2;
        u32 r3;
        ew_w8(ewram, actorAddr + 0x19u, (u8)(timer - 1u));
        r1 = (u32)ew_r16(ewram, actorAddr + 0x30u) << 16;
        r2 = ew_r32(ewram, actorAddr + 0x38u);
        r3 = (u32)ew_r16(ewram, actorAddr + 0x32u) << 16;
        r = cprep22_get_rng(ewram);
        r1 += ((r & 3u) - 1u) << 16;
        r3 += (((r >> 16) & 3u) - 1u) << 16;
        ew_w32(ewram, actorAddr + 0x34u, r1);
        ew_w32(ewram, actorAddr + 0x38u, r2);
        ew_w32(ewram, actorAddr + 0x3Cu, r3);
    } else {
        ew_w16(ewram, actorAddr + 0x36u, ew_r16(ewram, actorAddr + 0x30u));
        ew_w16(ewram, actorAddr + 0x3Eu, ew_r16(ewram, actorAddr + 0x32u));
    }
}

/* 0x080E387A (RS 0x080E387A, BM 0x080E3886, 10 lines): spawns kind-4 obj 0x14 (panel crack FX). */
u32 RomGbaBattleSpawnPanelCrackFx(u32 xQ16, u32 yQ16, u32 zQ16, u32 variantR4,
                                  RomGbaBattleSpawnObj4Fn spawnObj4Fn, void *ctx)
{
    if (!spawnObj4Fn) {
        return 0u;
    }
    return spawnObj4Fn(0x14u, xQ16, yQ16, zQ16, variantR4, ctx);
}

/* 0x080E4568 (RS 0x080E4568, BM 0x080E4574, 18 lines, BN4_PANEL_CHANGER_SPAWN):
 * Spawns kind-4 obj 0x1F and initializes col (+0x12), row (+0x13), side (+0x16),
 * and clear-byte pointer (+0x4C). */
u32 RomGbaBattlePanelChangerSpawn(u8 *ewram, u32 actorAddr,
                                  u8 col, u8 row, u32 clearPtrR3, u32 kindR4,
                                  RomGbaBattleSpawnObj4Fn spawnObj4Fn, void *ctx)
{
    u32 obj;
    if (!ewram || !spawnObj4Fn || !ew_ok(actorAddr, 0x17u, 1u)) {
        return 0u;
    }
    obj = spawnObj4Fn(0x1Fu, 0u, 0u, 0u, kindR4, ctx);
    if (obj != 0u && ew_ok(obj, 0x50u, 4u)) {
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actorAddr + 0x16u));
        ew_w32(ewram, obj + 0x4Cu, clearPtrR3);
    }
    return obj;
}

/* 0x080E53D0 (RS 0x080E53D0, BM 0x080E53DC, 52 lines): applies panel-attack damage
 * [obj+0x2C] to target [obj+0x4C] via BattleActorSubHP, spawns 2 crack FX + panel changer,
 * and advances state to 0x0C once [obj+5] clears. */
void RomGbaBattlePanelDamageApplyStep(u8 *ewram, u32 objAddr,
                                      RomGbaBattleSpawnObj4Fn spawnObj4Fn, void *ctx)
{
    if (!ewram || !ew_ok(objAddr, 0x50u, 4u)) {
        return;
    }
    if (ew_r8(ewram, objAddr + 0x0Bu) == 0u) {
        u32 dmg = (u32)ew_r16(ewram, objAddr + 0x2Cu);
        u32 targetAddr = ew_r32(ewram, objAddr + 0x4Cu);
        u8 col = ew_r8(ewram, objAddr + 0x12u);
        u8 row = ew_r8(ewram, objAddr + 0x13u);
        /* 0x0800AB3E: panel-to-world Q16.16 */
        u32 wx = (u32)((s32)(s8)col * 0x28) * 0x10000u + 0xFF740000u;
        u32 wy = (u32)((s32)(s8)row * 0x18) * 0x10000u + 0xFFEC0000u;

        ew_w16(ewram, objAddr + 0x20u, 0x3Cu);
        cprep22_actor_sub_hp(ewram, targetAddr, dmg);
        RomGbaBattleSpawnPanelCrackFx(wx + 0x00100000u, wy, 0u, 1u, spawnObj4Fn, ctx);
        RomGbaBattleSpawnPanelCrackFx(wx - 0x00100000u, wy, 0u, 1u, spawnObj4Fn, ctx);
        RomGbaBattlePanelChangerSpawn(ewram, objAddr, col, row, objAddr + 5u, 8u, spawnObj4Fn, ctx);
        ew_w8(ewram, objAddr + 5u, 1u);
        ew_w8(ewram, objAddr + 0x0Bu, 4u);
    }
    if (ew_r8(ewram, objAddr + 5u) == 0u) {
        ew_w8(ewram, objAddr + 9u, 0x0Cu);
        ew_w16(ewram, objAddr + 0x0Au, 0u);
    }
}

/* Shared implementation for the three sibling enemy hit-and-run wrappers:
 *   0x08014058: killMask = 0x00800002, allowState0InTimeStop = 1
 *   0x0801416C: killMask = 0x0C800002, allowState0InTimeStop = 0
 *   0x0801427A: killMask = 0x0C800002, allowState0InTimeStop = 1
 * Returns: 0 = ran state table, 1 = freeze/crush, 2 = bubble trap, 3 = time-stop jitter. */
static u32 battle_enemy_hit_and_run_impl(u8 *ewram, u32 slAddr, u32 actorAddr,
                                         u32 stateTableAddr, u32 killMask,
                                         u8 allowState0InTimeStop,
                                         RomStatusPlaySfxFn sfxFn,
                                         RomGbaBattleActorCbFn freezeCrushFn,
                                         RomGbaBattleActorCbFn bubbleTrapFn,
                                         RomGbaBattleStateDispatchFn runStateFn,
                                         void *ctx)
{
    u32 coll;
    u16 dmg;
    u32 markDead = 0u;
    u32 goRunState = 0u;

    if (!ewram || !ew_ok(actorAddr, 0x60u, 4u)) {
        return 0u;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return 0u;
    }

    dmg = ew_r16(ewram, coll + 0x28u);
    if (dmg != 0u) {
        u16 rem;
        cprep22_sprite_set_pal_max(ewram, actorAddr);
        if (sfxFn) {
            sfxFn(0xC8u, ctx);
        }
        rem = cprep22_actor_sub_hp(ewram, actorAddr, (u32)dmg);
        if (rem == 0u) {
            markDead = 1u;
        }
    }
    if (!markDead) {
        if ((ew_r32(ewram, coll + 0x54u) & killMask) != 0u ||
            ew_r16(ewram, actorAddr + 0x24u) == 0u) {
            markDead = 1u;
        }
    }
    if (markDead) {
        RomStatusSetAilmentBits(ewram, actorAddr, 1u);
    }

    if ((RomStatusGetBits(ewram, actorAddr) & 0x100u) != 0u) {
        goRunState = 1u;
    } else if ((RomStatusGetAilmentBits(ewram, actorAddr) & 1u) != 0u) {
        RomStatusClearAilmentBits(ewram, actorAddr, 1u);
        RomStatusSetBits(ewram, actorAddr, 0x100u);
        ew_w8(ewram, actorAddr + 9u, 2u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        goRunState = 1u;
    } else if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x00000C00u) != 0u) {
        ew_w8(ewram, actorAddr + 0x18u, 0u);
        if (freezeCrushFn) {
            freezeCrushFn(actorAddr, ctx);
        }
        return 1u;
    } else if ((RomStatusGetBits(ewram, actorAddr) & 0x04000000u) != 0u) {
        if (freezeCrushFn) {
            freezeCrushFn(actorAddr, ctx);
        }
        return 1u;
    } else if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x00006000u) != 0u) {
        ew_w8(ewram, actorAddr + 0x18u, 0u);
        if (bubbleTrapFn) {
            bubbleTrapFn(actorAddr, ctx);
        }
        return 2u;
    } else if ((RomStatusGetBits(ewram, actorAddr) & 0x30000000u) != 0u) {
        if (bubbleTrapFn) {
            bubbleTrapFn(actorAddr, ctx);
        }
        return 2u;
    } else if (cprep22_time_stop(ewram, slAddr) != 0u) {
        if (allowState0InTimeStop && ew_r8(ewram, actorAddr + 9u) == 0u) {
            goRunState = 1u;
        } else {
            RomGbaBattleActorTimeStopJitterStep(ewram, slAddr, actorAddr);
            return 3u;
        }
    }

    if (!goRunState) {
        ew_w8(ewram, actorAddr + 0x18u, 0u);
        if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x100u) != 0u) {
            RomStatusClearAilmentBits(ewram, actorAddr, 0x100u);
            if (ew_r32(ewram, actorAddr + 0x5Cu) == 0u) {
                ew_w32(ewram, actorAddr + 0x5Cu, ew_r32(ewram, actorAddr + 8u));
            }
            ew_w8(ewram, actorAddr + 9u, 5u);
            ew_w8(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, actorAddr + 0x0Du, 0u);
        } else if ((RomStatusGetBits(ewram, actorAddr) & 0x00100000u) != 0u) {
            ew_w8(ewram, actorAddr + 9u, 5u);
        } else {
            ew_w8(ewram, actorAddr + 0x0Du, 0u);
        }
    }

    cprep22_sprite_clear_flash(ewram, actorAddr);
    RomGbaBattleActorUpdateDrawVis(ewram, slAddr, actorAddr);
    if (runStateFn) {
        runStateFn(stateTableAddr, ew_r8(ewram, actorAddr + 9u), actorAddr, ctx);
    }
    return 0u;
}

/* 0x08014058 (RS == BM, 137 lines): killMask 0x00800002, allows state 0 during time stop. */
u32 RomGbaBattleEnemyHitAndRunNormal(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                                     RomStatusPlaySfxFn sfxFn,
                                     RomGbaBattleActorCbFn freezeCrushFn,
                                     RomGbaBattleActorCbFn bubbleTrapFn,
                                     RomGbaBattleStateDispatchFn runStateFn,
                                     void *ctx)
{
    return battle_enemy_hit_and_run_impl(ewram, slAddr, actorAddr, stateTableAddr,
                                         0x00800002u, 1u,
                                         sfxFn, freezeCrushFn, bubbleTrapFn, runStateFn, ctx);
}

/* 0x0801416C (RS == BM, 134 lines): killMask 0x0C800002, blocks all states during time stop. */
u32 RomGbaBattleEnemyHitAndRunStopAll(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                                      RomStatusPlaySfxFn sfxFn,
                                      RomGbaBattleActorCbFn freezeCrushFn,
                                      RomGbaBattleActorCbFn bubbleTrapFn,
                                      RomGbaBattleStateDispatchFn runStateFn,
                                      void *ctx)
{
    return battle_enemy_hit_and_run_impl(ewram, slAddr, actorAddr, stateTableAddr,
                                         0x0C800002u, 0u,
                                         sfxFn, freezeCrushFn, bubbleTrapFn, runStateFn, ctx);
}

/* 0x0801427A (RS == BM, 150 lines): killMask 0x0C800002, allows state 0 during time stop. */
u32 RomGbaBattleEnemyHitAndRunBoss(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                                   RomStatusPlaySfxFn sfxFn,
                                   RomGbaBattleActorCbFn freezeCrushFn,
                                   RomGbaBattleActorCbFn bubbleTrapFn,
                                   RomGbaBattleStateDispatchFn runStateFn,
                                   void *ctx)
{
    return battle_enemy_hit_and_run_impl(ewram, slAddr, actorAddr, stateTableAddr,
                                         0x0C800002u, 1u,
                                         sfxFn, freezeCrushFn, bubbleTrapFn, runStateFn, ctx);
}

/* ============================================================================
 * cprep24: Battle runner callees + BN4_STATE_RUNNER / BN4_NAVI_RUNNER / BN4_ACTOR_RUN
 *   0x0800EEA2  (RS == BM)       RomGbaBattlePickCloserPanelXY
 *   0x0800EE4C  (RS == BM)       RomGbaBattleRecordHitPanelPos
 *   0x08010F00  (RS == BM)       RomGbaBattleNaviKnockbackDispatch
 *   0x080103BC  (RS == BM)       RomGbaBattleActorPoisonFlashStep
 *   0x08010408  (RS == BM)       RomGbaBattleActorStunFlashStep
 *   0x08010576  (RS == BM)       RomGbaBattleActorCounterFlashStep
 *   0x080104DC  (RS == BM)       RomGbaBattleActorTimeStopJitterOnly
 *   0x08010430  (RS == BM)       RomGbaBattleActorUpdateVisAndBlind
 *   0x080E65C2  (BM 0x080E65CE)  RomGbaBattleSpawnHideFx
 *   0x080E65DA  (BM 0x080E65E6)  RomGbaBattleDeleteHideFx
 *   0x0800C0A6  (RS == BM)       RomGbaBattleHideStep
 *   0x08013C48  (RS == BM)       RomGbaBattleStateRunner
 *   0x08013DB4  (RS == BM)       RomGbaBattleNaviRunner
 *   0x08013F3E  (RS == BM)       RomGbaBattleActorRun
 * ============================================================================ */

/* 0x08002F22: SpriteObj_SetFlashColor (pure EWRAM write to [sp + 6]) */
static void cprep24_sprite_set_flash(u8 *ewram, u32 actorAddr, u16 color)
{
    u32 sp;
    if (!ewram || !ew_ok(actorAddr, 3u, 1u)) {
        return;
    }
    sp = actorAddr + ((u32)ew_r8(ewram, actorAddr + 2u) & 0xF0u);
    if (!ew_ok(sp, 8u, 2u)) {
        return;
    }
    ew_w16(ewram, sp + 6u, color);
}

/* 0x08007BE4: BattleGetFrameClock */
static u32 cprep24_frame_clock(const u8 *ewram, u32 slAddr)
{
    u32 bs = cprep22_battle_state(ewram, slAddr);
    if (!ew_ok(bs, 0x44u, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, bs + 0x40u);
}

/* 0x08007A12: BattleIsNotActive */
static u32 cprep24_battle_not_active(const u8 *ewram, u32 slAddr)
{
    u32 bs = cprep22_battle_state(ewram, slAddr);
    if (!ew_ok(bs, 0x14u, 1u)) {
        return 1u;
    }
    if (ew_r8(ewram, bs + 0x12u) != 0u &&
        ew_r8(ewram, bs + 0x13u) != 0u &&
        ew_r8(ewram, bs + 0x0Bu) == 0u) {
        return 0u;
    }
    return 1u;
}

/* 0x0800C0DA: BN4_INVISIBLE_STEP (coll+0x1A timer, 0xFFFF infinite, cancelMask 0x00400000, SFX 0xB0) */
static void cprep24_invisible_step(u8 *ewram, u32 actorAddr, RomStatusPlaySfxFn sfxFn, void *ctx)
{
    u32 coll = actor_coll(ewram, actorAddr);
    u32 t;

    if (!ewram || !ew_ok(coll, 0x6Cu, 4u)) {
        return;
    }
    t = (u32)ew_r16(ewram, coll + 0x1Au);
    if (t != 0xFFFFu) {
        s32 next = (s32)t - 1;
        if (next < 0) {
            RomStatusClearBits(ewram, actorAddr, 4u);
            return;
        }
        ew_w16(ewram, coll + 0x1Au, (u16)(u32)next);
        if (next == 0 && sfxFn) {
            sfxFn(0xB0u, ctx);
        }
    }
    if ((RomStatusGetBits(ewram, actorAddr) & 0x00400000u) != 0u) {
        RomStatusClearBits(ewram, actorAddr, 4u);
    } else {
        RomStatusSetBits(ewram, actorAddr, 4u);
    }
}

/* 0x0800EEA2 (RS == BM): compares (|yA-yRef|, |xA-xRef|) vs (|yB-yRef|, |xB-xRef|).
 * Picks A if dyA < dyB, or (dyA == dyB && dxA < dxB); otherwise picks B. */
void RomGbaBattlePickCloserPanelXY(u8 refX, u8 refY,
                                   u8 candAX, u8 candAY,
                                   u8 candBX, u8 candBY,
                                   u8 *outX, u8 *outY)
{
    s32 dxA = (s32)candAX - (s32)refX;
    s32 dyA = (s32)candAY - (s32)refY;
    s32 dxB = (s32)candBX - (s32)refX;
    s32 dyB = (s32)candBY - (s32)refY;
    u32 pickB = 0u;

    if (dxA < 0) { dxA = -dxA; }
    if (dyA < 0) { dyA = -dyA; }
    if (dxB < 0) { dxB = -dxB; }
    if (dyB < 0) { dyB = -dyB; }

    if (dyA > dyB || (dyA == dyB && dxA >= dxB)) {
        pickB = 1u;
    }
    if (outX) { *outX = pickB ? candBX : candAX; }
    if (outY) { *outY = pickB ? candBY : candAY; }
}

/* 0x0800EE4C (RS == BM, 49 lines): records/updates closest hit panel in 0x02037A90
 * using slot index & ref pos from 0x02037C60 (indexed by opponent side = side ^ 1). */
void RomGbaBattleRecordHitPanelPos(u8 *ewram, u32 actorAddr)
{
    u32 opp;
    u32 r6;
    u32 r7;
    u8 slot;

    if (!ewram || !ew_ok(actorAddr, 0x17u, 1u)) {
        return;
    }
    opp = (u32)(ew_r8(ewram, actorAddr + 0x16u) ^ 1u);
    r6 = 0x02037A90u + opp * 0x0Cu;
    r7 = 0x02037C60u + opp * 0x10u;
    if (!ew_ok(r6, 0x0Cu, 4u) || !ew_ok(r7, 4u, 1u)) {
        return;
    }
    slot = ew_r8(ewram, r7);
    if (slot == 0u) {
        ew_w32(ewram, r6, 0xFFFFFFFFu);
        ew_w32(ewram, r6 + 4u, 0xFFFFFFFFu);
        ew_w32(ewram, r6 + 8u, 0xFFFFFFFFu);
        return;
    }
    {
        u32 r4 = r6 + (u32)(slot - 1u) * 2u;
        u8 outX = ew_r8(ewram, actorAddr + 0x12u);
        u8 outY = ew_r8(ewram, actorAddr + 0x13u);
        if (!ew_ok(r4, 2u, 1u)) {
            return;
        }
        if (ew_r8(ewram, r4) != 0xFFu) {
            RomGbaBattlePickCloserPanelXY(ew_r8(ewram, r7 + 2u), ew_r8(ewram, r7 + 3u),
                                          ew_r8(ewram, r4), ew_r8(ewram, r4 + 1u),
                                          outX, outY,
                                          &outX, &outY);
        }
        ew_w8(ewram, r4, outX);
        ew_w8(ewram, r4 + 1u, outY);
    }
}

/* 0x08010F00 (RS == BM, 7 lines): thin wrapper calling 0x08010278. */
u32 RomGbaBattleNaviKnockbackDispatch(const u8 *ewram, u32 actorAddr,
                                      RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    return RomGbaBattleActorKnockbackDispatch(ewram, actorAddr, dispatchFn, ctx);
}

/* 0x080103BC (RS == BM, 29 lines): poison/green triangle-wave flash when state!=0 && status&8. */
void RomGbaBattleActorPoisonFlashStep(u8 *ewram, u32 slAddr, u32 actorAddr)
{
    static const u8 kWave[32] = {
        0x00u, 0x02u, 0x04u, 0x06u, 0x08u, 0x0Au, 0x0Cu, 0x0Eu,
        0x10u, 0x12u, 0x14u, 0x16u, 0x18u, 0x1Au, 0x1Cu, 0x1Eu,
        0x1Eu, 0x1Cu, 0x1Au, 0x18u, 0x16u, 0x14u, 0x12u, 0x10u,
        0x0Eu, 0x0Cu, 0x0Au, 0x08u, 0x06u, 0x04u, 0x02u, 0x00u
    };
    u32 idx;

    if (!ewram || !ew_ok(actorAddr, 0x0Au, 1u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 9u) == 0u) {
        return;
    }
    if ((RomStatusGetBits(ewram, actorAddr) & 8u) == 0u) {
        return;
    }
    idx = cprep24_frame_clock(ewram, slAddr) & 0x1Fu;
    cprep24_sprite_set_flash(ewram, actorAddr, (u16)((u32)kWave[idx] << 5));
}

/* 0x08010408 (RS == BM, 23 lines): stun/yellow toggle flash (0x0000 / 0x03FF) when status&0x800. */
void RomGbaBattleActorStunFlashStep(u8 *ewram, u32 slAddr, u32 actorAddr)
{
    static const u16 kColors[2] = { 0x0000u, 0x03FFu };
    u32 idx;

    if (!ewram) {
        return;
    }
    if ((RomStatusGetBits(ewram, actorAddr) & 0x800u) == 0u) {
        return;
    }
    idx = (cprep24_frame_clock(ewram, slAddr) & 2u) >> 1;
    cprep24_sprite_set_flash(ewram, actorAddr, kColors[idx]);
}

/* 0x08010576 (RS == BM, 37 lines): counter-window red flash (0x0000 / 0x001F) when
 * battle active, opponent side, player has NaviByte +0x22 != 0, and [coll+0x0B] != 0. */
void RomGbaBattleActorCounterFlashStep(u8 *ewram, u32 slAddr, u32 actorAddr)
{
    static const u16 kColors[2] = { 0x0000u, 0x001Fu };
    u32 bs;
    u8 side;
    u32 naviAddr;
    u32 coll;
    u32 idx;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    if (cprep24_battle_not_active(ewram, slAddr) != 0u) {
        return;
    }
    bs = cprep22_battle_state(ewram, slAddr);
    if (!ew_ok(bs, 0x0Eu, 1u)) {
        return;
    }
    side = ew_r8(ewram, actorAddr + 0x16u);
    if ((u32)(ew_r8(ewram, bs + 0x0Du) ^ side) == 0u) {
        return;
    }
    naviAddr = 0x0203BEC0u + (u32)(side ^ 1u) * 0x40u;
    if (!ew_ok(naviAddr, 0x23u, 1u) || ew_r8(ewram, naviAddr + 0x22u) == 0u) {
        return;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll, 0x0Cu, 1u) || ew_r8(ewram, coll + 0x0Bu) == 0u) {
        return;
    }
    idx = (cprep24_frame_clock(ewram, slAddr) & 2u) >> 1;
    cprep24_sprite_set_flash(ewram, actorAddr, kColors[idx]);
}

/* 0x080104DC (RS == BM, 47 lines): time-stop hit-jitter step (same as 0x080117FC without 0x080117B6). */
void RomGbaBattleActorTimeStopJitterOnly(u8 *ewram, u32 actorAddr)
{
    u32 coll;
    u8 timer;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x18u) == 0u) {
        ew_w16(ewram, actorAddr + 0x30u, ew_r16(ewram, actorAddr + 0x36u));
        ew_w16(ewram, actorAddr + 0x32u, ew_r16(ewram, actorAddr + 0x3Eu));
        ew_w8(ewram, actorAddr + 0x19u, 0u);
        ew_w8(ewram, actorAddr + 0x18u, 4u);
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll, 0x2Au, 2u) && ew_r16(ewram, coll + 0x28u) != 0u) {
        ew_w8(ewram, actorAddr + 0x19u, 0x1Eu);
    }
    timer = ew_r8(ewram, actorAddr + 0x19u);
    if (timer != 0u) {
        u32 r;
        u32 r1;
        u32 r2;
        u32 r3;
        ew_w8(ewram, actorAddr + 0x19u, (u8)(timer - 1u));
        r1 = (u32)ew_r16(ewram, actorAddr + 0x30u) << 16;
        r2 = ew_r32(ewram, actorAddr + 0x38u);
        r3 = (u32)ew_r16(ewram, actorAddr + 0x32u) << 16;
        r = cprep22_get_rng(ewram);
        r1 += ((r & 3u) - 1u) << 16;
        r3 += (((r >> 16) & 3u) - 1u) << 16;
        ew_w32(ewram, actorAddr + 0x34u, r1);
        ew_w32(ewram, actorAddr + 0x38u, r2);
        ew_w32(ewram, actorAddr + 0x3Cu, r3);
    } else {
        ew_w16(ewram, actorAddr + 0x36u, ew_r16(ewram, actorAddr + 0x30u));
        ew_w16(ewram, actorAddr + 0x3Eu, ew_r16(ewram, actorAddr + 0x32u));
    }
}

/* 0x08010430 (RS == BM, 63 lines): updates draw vis bit 1 ([actor+0]&2) from BN4_TIME_STOP,
 * invuln blink ([coll+0x18]&2), and blind (0x2000), calling 0x08015E78/0x08015B9E on local side. */
void RomGbaBattleActorUpdateVisAndBlind(u8 *ewram, u32 slAddr, u32 actorAddr,
                                        RomGbaBattleBitMaskFn blindClearFn,
                                        RomGbaBattleBitMaskFn blindSetFn,
                                        void *ctx)
{
    u32 st;
    u32 bs;
    u8 side;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    if (cprep22_time_stop(ewram, slAddr) == 0u) {
        ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) | 2u));
    }
    st = RomStatusGetBits(ewram, actorAddr);
    if ((st & 0x100u) != 0u) {
        return;
    }
    if ((st & 0x202u) != 0u) {
        u32 coll = ew_r32(ewram, actorAddr + 0x54u);
        if (ew_ok(coll, 0x1Au, 2u)) {
            /* lsrs r0, r0, #2; bhs -> skips clear when bit 1 (0x02) is set */
            if ((ew_r16(ewram, coll + 0x18u) & 2u) == 0u) {
                ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) & (u8)(~2u)));
            }
        }
    }
    bs = cprep22_battle_state(ewram, slAddr);
    if (!ew_ok(bs, 0x0Eu, 1u)) {
        return;
    }
    side = ew_r8(ewram, actorAddr + 0x16u);
    if ((u32)(ew_r8(ewram, bs + 0x0Du) ^ side) != 0u) {
        u32 opp = cprep22_find_player(ewram, slAddr, (u32)(side ^ 1u));
        if (opp != 0u && (RomStatusGetBits(ewram, opp) & 0x2000u) != 0u) {
            ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) & (u8)(~2u)));
        }
    } else {
        if (blindClearFn) {
            blindClearFn(4u, ctx);
        }
        if ((RomStatusGetBits(ewram, actorAddr) & 0x2000u) != 0u) {
            if (blindSetFn) {
                blindSetFn(4u, ctx);
            }
        }
    }
}

/* 0x080E65C2 (RS 0x080E65C2, BM 0x080E65CE): spawns kind-4 obj 0x3E for BN4_HIDE_STEP. */
u32 RomGbaBattleSpawnHideFx(u8 *ewram, u32 actorAddr,
                            RomGbaBattleSpawnObj4Fn spawnObj4Fn, void *ctx)
{
    u32 obj;
    if (!ewram || !spawnObj4Fn || !ew_ok(actorAddr, 0x17u, 1u)) {
        return 0u;
    }
    obj = spawnObj4Fn(0x3Eu, 0u, 0u, 0u, 0u, ctx);
    if (obj != 0u && ew_ok(obj, 0x50u, 4u)) {
        ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actorAddr + 0x16u));
        ew_w32(ewram, obj + 0x4Cu, actorAddr);
    }
    return obj;
}

/* 0x080E65DA (RS 0x080E65DA, BM 0x080E65E6): marks hide FX object for deletion ([obj+8] = 8). */
void RomGbaBattleDeleteHideFx(u8 *ewram, u32 fxObjAddr)
{
    if (!ewram || !ew_ok(fxObjAddr, 0x0Cu, 4u)) {
        return;
    }
    ew_w32(ewram, fxObjAddr + 8u, 8u);
}

/* 0x0800C0A6 (RS == BM, 29 lines, BN4_HIDE_STEP): hides actor & manages hide FX at [coll+0x7C]. */
void RomGbaBattleHideStep(u8 *ewram, u32 actorAddr,
                          RomGbaBattleSpawnObj4Fn spawnObj4Fn, void *ctx)
{
    u32 coll;
    u32 fx;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll, 0x80u, 4u)) {
        return;
    }
    if ((RomStatusGetBits(ewram, actorAddr) & 4u) != 0u) {
        ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) & (u8)(~2u)));
        if (ew_r32(ewram, coll + 0x7Cu) == 0u) {
            fx = RomGbaBattleSpawnHideFx(ewram, actorAddr, spawnObj4Fn, ctx);
            ew_w32(ewram, coll + 0x7Cu, fx);
        }
    } else {
        fx = ew_r32(ewram, coll + 0x7Cu);
        if (fx != 0u) {
            RomGbaBattleDeleteHideFx(ewram, fx);
            ew_w32(ewram, coll + 0x7Cu, 0u);
        }
    }
}

/* Shared implementation for 0x08013C48 (BN4_STATE_RUNNER, isNavi=0) and
 * 0x08013DB4 (BN4_NAVI_RUNNER, isNavi=1).
 * Returns 0 if stateTable[state] was dispatched, 3 if time-stop jitter ran instead. */
static u32 battle_state_or_navi_runner_impl(u8 *ewram, u32 slAddr, u32 actorAddr,
                                            u32 stateTableAddr, u8 isNavi,
                                            const struct RomGbaBattleRunnerCbs *cbs,
                                            u8 *outTimedFxMask,
                                            void *ctx)
{
    u32 coll;
    u16 dmg;
    u32 markDead = 0u;
    u32 skipToPost = 0u;
    RomStatusPlaySfxFn sfxFn = cbs ? cbs->sfxFn : 0;

    if (outTimedFxMask) {
        *outTimedFxMask = 0u;
    }
    if (!ewram || !ew_ok(actorAddr, 0x60u, 4u)) {
        return 0u;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll, 0x80u, 4u)) {
        return 0u;
    }

    /* 1. Weakness VFX & Counter-hit banner */
    RomStatusSpawnAilmentVfx(ewram, actorAddr, cbs ? cbs->ailmentVfxFn : 0, ctx);
    RomStatusCheckCounterHit(ewram, actorAddr, cbs ? cbs->counterBannerFn : 0, sfxFn, ctx);

    /* 2. Pending hit damage ([coll+0x28]) & poison/DOT damage ([coll+0x34]) */
    dmg = ew_r16(ewram, coll + 0x28u);
    if (dmg != 0u) {
        u16 rem;
        cprep22_sprite_set_pal_max(ewram, actorAddr);
        if (sfxFn) {
            sfxFn(0x6Du, ctx);
        }
        RomGbaBattleRecordHitPanelPos(ewram, actorAddr);
        RomStatusClearShadowTimer(ewram, actorAddr);
        rem = cprep22_actor_sub_hp(ewram, actorAddr, (u32)dmg);
        if (rem == 0u) {
            markDead = 1u;
        }
    }
    if (!markDead) {
        u16 dot = ew_r16(ewram, coll + 0x34u);
        cprep22_actor_sub_hp(ewram, actorAddr, (u32)dot);
        if (ew_r16(ewram, actorAddr + 0x24u) == 0u) {
            markDead = 1u;
        }
    }
    if (markDead) {
        RomStatusSetAilmentBits(ewram, actorAddr, 1u);
    }

    /* 3. Hit mood delta (0x080131E4) */
    RomStatusApplyMoodDamage(ewram, slAddr,
                             cbs ? cbs->flagsBaseAddr : 0u,
                             actorAddr,
                             cbs ? cbs->moodHitFn : 0,
                             cbs ? cbs->moodDmgFn : 0,
                             ctx);

    /* 4. Death check & time-stop gate */
    if ((RomStatusGetBits(ewram, actorAddr) & 0x100u) != 0u) {
        skipToPost = 1u;
    } else if ((RomStatusGetAilmentBits(ewram, actorAddr) & 1u) != 0u) {
        RomStatusClearAilmentBits(ewram, actorAddr, 1u);
        RomStatusSetBits(ewram, actorAddr, 0x100u);
        ew_w8(ewram, actorAddr + 9u, 2u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        skipToPost = 1u;
    } else if (cprep22_time_stop(ewram, slAddr) != 0u) {
        skipToPost = 1u;
    }

    /* 5. Active frame (not dead, not time-stopped) */
    if (!skipToPost) {
        ew_w8(ewram, actorAddr + 0x18u, 0u);

        if (isNavi) {
            if (RomStatusStepShadowTimer(ewram, actorAddr) != 0u && sfxFn) {
                sfxFn(0xB0u, ctx);
            }
        }

        /* Knockback sub-state dispatch */
        if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x10u) != 0u) {
            RomStatusClearAilmentBits(ewram, actorAddr, 0x10u);
            RomGbaBattleActorKnockbackDispatch(ewram, actorAddr,
                                               cbs ? cbs->knockbackDispatchFn : 0, ctx);
        } else if ((RomStatusGetBits(ewram, actorAddr) & 0x1000u) != 0u) {
            RomGbaBattleActorKnockbackDispatch(ewram, actorAddr,
                                               cbs ? cbs->knockbackDispatchFn : 0, ctx);
        } else {
            ew_w8(ewram, actorAddr + 0x1Fu, 0u);
        }

        /* Stun/freeze/flinch state transitions */
        if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x100u) != 0u) {
            RomStatusClearAilmentBits(ewram, actorAddr, 0x100u);
            if (!isNavi) {
                if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x8000u) == 0u) {
                    RomStatusClearStunAilment(ewram, actorAddr);
                }
                RomStatusClearAilmentBits(ewram, actorAddr, 0x8000u);
                if (ew_r32(ewram, actorAddr + 0x5Cu) == 0u) {
                    ew_w32(ewram, actorAddr + 0x5Cu, ew_r32(ewram, actorAddr + 8u));
                }
            } else {
                if (ew_r32(ewram, actorAddr + 0x5Cu) == 0u) {
                    ew_w32(ewram, actorAddr + 0x5Cu, ew_r32(ewram, actorAddr + 8u));
                }
                if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x8000u) == 0u) {
                    RomStatusClearStunAilment(ewram, actorAddr);
                }
                RomStatusClearAilmentBits(ewram, actorAddr, 0x8000u);
            }
            ew_w8(ewram, actorAddr + 9u, 5u);
            ew_w8(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, actorAddr + 0x0Du, 0u);
        } else if ((RomStatusGetBits(ewram, actorAddr) & 0x00100000u) != 0u) {
            ew_w8(ewram, actorAddr + 9u, 5u);
        } else {
            ew_w8(ewram, actorAddr + 0x0Du, 0u);
            if (!isNavi) {
                /* STATE_RUNNER: invuln/blink timer at [coll+0x18] */
                u16 t18 = ew_r16(ewram, coll + 0x18u);
                if (t18 != 0u) {
                    s32 next = (s32)t18 - 1;
                    ew_w16(ewram, coll + 0x18u, (u16)(u32)next);
                    if (next > 0) {
                        RomStatusSetBits(ewram, actorAddr, 0x200u);
                    } else {
                        RomStatusClearBits(ewram, actorAddr, 0x202u);
                    }
                } else {
                    RomStatusClearBits(ewram, actorAddr, 0x202u);
                }
                RomStatusStepAllTimed(ewram, actorAddr, outTimedFxMask);
            } else {
                /* NAVI_RUNNER: ailment bit 4 -> flinch state 3, timed statuses, invisible step */
                if ((RomStatusGetAilmentBits(ewram, actorAddr) & 4u) != 0u) {
                    RomStatusClearAilmentBits(ewram, actorAddr, 4u);
                    if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x8000u) == 0u) {
                        RomStatusClearStunAilment(ewram, actorAddr);
                    }
                    RomStatusClearAilmentBits(ewram, actorAddr, 0x8000u);
                    ew_w8(ewram, actorAddr + 9u, 3u);
                    ew_w16(ewram, actorAddr + 0x0Au, 0u);
                }
                RomStatusStepAllTimed(ewram, actorAddr, outTimedFxMask);
                cprep24_invisible_step(ewram, actorAddr, sfxFn, ctx);
            }
        }
    }

    /* 6. Post-step flash & visibility */
    cprep22_sprite_clear_flash(ewram, actorAddr);
    RomStatusClearAilmentBits(ewram, actorAddr, 0x8000u);
    RomGbaBattleActorPoisonFlashStep(ewram, slAddr, actorAddr);
    RomGbaBattleActorStunFlashStep(ewram, slAddr, actorAddr);
    RomGbaBattleActorUpdateVisAndBlind(ewram, slAddr, actorAddr,
                                       cbs ? cbs->blindClearFn : 0,
                                       cbs ? cbs->blindSetFn : 0,
                                       ctx);
    RomGbaBattleActorCounterFlashStep(ewram, slAddr, actorAddr);
    if (isNavi) {
        RomGbaBattleHideStep(ewram, actorAddr, cbs ? cbs->spawnObj4Fn : 0, ctx);
    }

    /* 7. Dispatch stateTable[state] (if dead or not time-stopped), else time-stop jitter */
    if ((RomStatusGetBits(ewram, actorAddr) & 0x100u) != 0u ||
        cprep22_time_stop(ewram, slAddr) == 0u) {
        if (cbs && cbs->runStateFn) {
            cbs->runStateFn(stateTableAddr, ew_r8(ewram, actorAddr + 9u), actorAddr, ctx);
        }
        return 0u;
    }
    RomGbaBattleActorTimeStopJitterOnly(ewram, actorAddr);
    return 3u;
}

/* 0x08013C48 (RS == BM, 166 lines, BN4_STATE_RUNNER) */
u32 RomGbaBattleStateRunner(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                            const struct RomGbaBattleRunnerCbs *cbs,
                            u8 *outTimedFxMask, void *ctx)
{
    return battle_state_or_navi_runner_impl(ewram, slAddr, actorAddr, stateTableAddr,
                                            0u, cbs, outTimedFxMask, ctx);
}

/* 0x08013DB4 (RS == BM, 174 lines, BN4_NAVI_RUNNER) */
u32 RomGbaBattleNaviRunner(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                           const struct RomGbaBattleRunnerCbs *cbs,
                           u8 *outTimedFxMask, void *ctx)
{
    return battle_state_or_navi_runner_impl(ewram, slAddr, actorAddr, stateTableAddr,
                                            1u, cbs, outTimedFxMask, ctx);
}

/* 0x08013F3E (RS == BM, 140 lines, BN4_ACTOR_RUN): identical logic to 0x0801427A
 * (killMask 0x0C800002, allows state 0 during BN4_TIME_STOP). */
u32 RomGbaBattleActorRun(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                         RomStatusPlaySfxFn sfxFn,
                         RomGbaBattleActorCbFn freezeCrushFn,
                         RomGbaBattleActorCbFn bubbleTrapFn,
                         RomGbaBattleStateDispatchFn runStateFn,
                         void *ctx)
{
    return battle_enemy_hit_and_run_impl(ewram, slAddr, actorAddr, stateTableAddr,
                                         0x0C800002u, 1u,
                                         sfxFn, freezeCrushFn, bubbleTrapFn, runStateFn, ctx);
}

/* ============================================================================
 * cprep26: AI framework leaves + Generic Navi States 0-5 & DuoDeletionState
 *   0x080079C6  (RS == BM)       RomGbaBattleSideAliveCountDec
 *   0x0800ACA6  (RS == BM)       RomGbaBattleActorGetSide
 *   0x080124C8  (RS == BM)       RomGbaBattleCollFreeRecord
 *   0x08022218  (BM 0x0802221C)  RomGbaBattleSharedDamageClearActor
 *   0x0801052C  (RS == BM)       RomGbaBattleActorCleanupAndDelete
 *   0x08010D30  (RS == BM)       RomGbaBattleNaviState0Appear
 *   0x08010D4C  (RS == BM)       RomGbaBattleNaviState2DeletionDispatch
 *   0x08010D68  (RS == BM)       RomGbaBattleNaviDeletionInit
 *   0x08010D96  (RS == BM)       RomGbaBattleNaviDeletionStep
 *   0x08010DF8  (RS == BM)       RomGbaBattleDuoDeletionDispatch (DuoDeletionState; WP-D2 hooks table)
 *   0x08010E18  (RS == BM)       RomGbaBattleDuoDeletionFlashStep
 *   0x08010E62  (RS == BM)       RomGbaBattleDuoDeletionFadeWait
 *   0x08010E88  (RS == BM)       RomGbaBattleNaviState3Flinch
 *   0x08010F08  (RS == BM)       RomGbaBattleNaviState4StunHold
 *   0x08010F60  (RS == BM)       RomGbaBattleNaviDeleteWithFlag
 *   0x08010FA6  (RS == BM)       RomGbaBattleNaviState1IdleWrapper
 *   0x08010FAE  (RS == BM)       RomGbaBattleNaviState5FreezeDispatch
 * ============================================================================ */

/* 0x08002FAE: SpriteObj_SetFlip (pure EWRAM) */
static void cprep26_sprite_set_flip(u8 *ewram, u32 actorAddr, u32 flip)
{
    u32 sp;
    u8 v13;
    u8 v16;

    if (!ewram || !ew_ok(actorAddr, 3u, 1u)) {
        return;
    }
    sp = actorAddr + ((u32)ew_r8(ewram, actorAddr + 2u) & 0xF0u);
    if (!ew_ok(sp, 0x17u, 1u)) {
        return;
    }
    v13 = (u8)((ew_r8(ewram, sp + 0x13u) & (u8)(~0x30u)) | (u8)((flip << 4) & 0xFFu));
    ew_w8(ewram, sp + 0x13u, v13);
    v16 = (u8)((ew_r8(ewram, sp + 0x16u) & (u8)(~0x30u)) | (v13 & 0x30u));
    ew_w8(ewram, sp + 0x16u, v16);
}

/* 0x0800C13C: BN4_SHOW (zeroes [coll+0x1A] and clears status bit 4) */
static void cprep26_show(u8 *ewram, u32 actorAddr)
{
    u32 coll = actor_coll(ewram, actorAddr);
    if (ew_ok(coll, 0x1Cu, 2u)) {
        ew_w16(ewram, coll + 0x1Au, 0u);
    }
    RomStatusClearBits(ewram, actorAddr, 4u);
}

/* 0x0800BDAA: BN4_ATTACK_END_CLEAR */
static void cprep26_attack_end_clear(u8 *ewram, u32 actorAddr)
{
    u32 aux;
    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) {
        return;
    }
    aux = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(aux, 0x34u, 2u)) {
        return;
    }
    ew_w8(ewram, aux + 9u, 0u);
    ew_w8(ewram, aux + 0x0Au, 0u);
    ew_w16(ewram, aux + 0x30u, 0u);
    ew_w8(ewram, aux + 0x0Bu, 0u);
    ew_w16(ewram, aux + 0x32u, 0u);
}

/* 0x0800AB64: sync world (x, y) at [actor+0x34/+0x38] from (col, row) at [actor+0x12/+0x13] */
static void cprep26_sync_world_xy(u8 *ewram, u32 actorAddr)
{
    u8 col;
    u8 row;
    u32 wx;
    u32 wy;
    if (!ewram || !ew_ok(actorAddr, 0x3Cu, 4u)) {
        return;
    }
    col = ew_r8(ewram, actorAddr + 0x12u);
    row = ew_r8(ewram, actorAddr + 0x13u);
    wx = (u32)((s32)(s8)col * 0x28) * 0x10000u + 0xFF740000u;
    wy = (u32)((s32)(s8)row * 0x18) * 0x10000u + 0xFFEC0000u;
    ew_w32(ewram, actorAddr + 0x34u, wx);
    ew_w32(ewram, actorAddr + 0x38u, wy);
}

/* 0x08012D9A: sync coll (col, row) and compute BN4_DIRECTION into [coll+0x0A] */
static void cprep26_coll_sync_dir(u8 *ewram, u32 actorAddr)
{
    u32 coll = actor_coll(ewram, actorAddr);
    s32 oldCol;
    s32 oldRow;
    s32 newCol;
    s32 newRow;
    u8 dir = 0u;

    if (!ewram || !ew_ok(actorAddr, 0x14u, 1u) || !ew_ok(coll, 0x0Bu, 1u)) {
        return;
    }
    oldCol = (s32)ew_r8(ewram, coll + 8u);
    oldRow = (s32)ew_r8(ewram, coll + 9u);
    newCol = (s32)ew_r8(ewram, actorAddr + 0x12u);
    newRow = (s32)ew_r8(ewram, actorAddr + 0x13u);
    ew_w8(ewram, coll + 8u, (u8)newCol);
    ew_w8(ewram, coll + 9u, (u8)newRow);
    if (newCol > oldCol)      { dir = 4u; }
    else if (newCol < oldCol) { dir = 3u; }
    else if (newRow > oldRow) { dir = 2u; }
    else if (newRow < oldRow) { dir = 1u; }
    ew_w8(ewram, coll + 0x0Au, dir);
}

/* 0x080143CA: unreserve panel (col, row) if reserved by actorAddr */
static u32 cprep26_unreserve_panel(u8 *ewram, u32 actorAddr, u8 col, u8 row)
{
    u32 pAddr;
    if (!ewram || col < 1u || col > 6u || row < 1u || row > 3u) {
        return 0u;
    }
    pAddr = 0x0203AC70u + (((u32)row << 3) + (u32)col) * 0x20u;
    if (!ew_ok(pAddr, 0x18u, 4u)) {
        return 0u;
    }
    if (ew_r32(ewram, pAddr + 0x14u) != actorAddr) {
        return 0u;
    }
    ew_w32(ewram, pAddr + 0x14u, 0u);
    ew_w32(ewram, pAddr + 4u, ew_r32(ewram, pAddr + 4u) & ~0x80u);
    return 1u;
}

/* 0x080079C6 (RS == BM): decrements u8 [battleState + 0x12 + actor->side] (wraps mod 256). */
void RomGbaBattleSideAliveCountDec(u8 *ewram, u32 slAddr, u32 actorAddr)
{
    u32 bs = cprep22_battle_state(ewram, slAddr);
    u32 off;

    if (!ewram || !ew_ok(actorAddr, 0x17u, 1u)) {
        return;
    }
    off = (u32)ew_r8(ewram, actorAddr + 0x16u) + 0x12u;
    if (!ew_ok(bs, off, 1u)) {
        return;
    }
    ew_w8(ewram, bs + off, (u8)(ew_r8(ewram, bs + off) - 1u));
}

/* 0x0800ACA6 (RS == BM): returns actor's side byte [actor+0x16]. */
u8 RomGbaBattleActorGetSide(const u8 *ewram, u32 actorAddr)
{
    if (!ewram || !ew_ok(actorAddr, 0x17u, 1u)) {
        return 0u;
    }
    return ew_r8(ewram, actorAddr + 0x16u);
}

/* 0x080124C8 (RS == BM): frees collision record ([coll]=0, clears bit [coll+0x78] in 0x020364AC). */
void RomGbaBattleCollFreeRecord(u8 *ewram, u32 collAddr)
{
    u32 bit;
    if (!ewram || collAddr == 0u || !ew_ok(collAddr, 0x7Cu, 4u)) {
        return;
    }
    ew_w8(ewram, collAddr, 0u);
    bit = ew_r32(ewram, collAddr + 0x78u);
    if (ew_ok(0x020364ACu, 0u, 4u)) {
        ew_w32(ewram, 0x020364ACu, ew_r32(ewram, 0x020364ACu) & ~bit);
    }
}

/* 0x08022218 (RS 0x08022218, BM 0x0802221C): clears actor ptr from shared-damage slot 0x0203C050. */
void RomGbaBattleSharedDamageClearActor(u8 *ewram, u32 actorAddr)
{
    u32 slot;
    if (!ewram || !ew_ok(actorAddr, 0x17u, 1u)) {
        return;
    }
    slot = 0x0203C050u + (ew_r8(ewram, actorAddr + 0x16u) ? 0x0Cu : 0u);
    if (!ew_ok(slot, 0x0Cu, 4u)) {
        return;
    }
    if (ew_r32(ewram, slot + 8u) == actorAddr) {
        ew_w32(ewram, slot + 8u, 0u);
    }
}

/* 0x0801052C (RS == BM): frees coll record, unlinks summoned child from parent if [actor+5]!=0,
 * calls Object_Delete, and decrements BN4_SIDE_COUNT_DOWN when [actor+5]==0. */
void RomGbaBattleActorCleanupAndDelete(u8 *ewram, u32 slAddr, u32 actorAddr,
                                       RomGbaBattleActorCbFn deleteObjFn, void *ctx)
{
    if (!ewram || !ew_ok(actorAddr, 0x80u, 4u)) {
        return;
    }
    RomGbaBattleCollFreeRecord(ewram, ew_r32(ewram, actorAddr + 0x54u));
    if (ew_r8(ewram, actorAddr + 5u) != 0u) {
        u32 parent = ew_r32(ewram, actorAddr + 0x78u);
        if (parent != 0u && ew_ok(parent, 0x6Cu, 4u)) {
            u32 childIdx = ew_r32(ewram, actorAddr + 0x7Cu);
            u32 slotOff = 0x60u + (childIdx << 2);
            ew_w32(ewram, parent + 0x68u, ew_r32(ewram, parent + 0x68u) - 1u);
            if (ew_ok(parent, slotOff + 4u, 4u)) {
                ew_w32(ewram, parent + slotOff, 0u);
            }
        }
        if (deleteObjFn) {
            deleteObjFn(actorAddr, ctx);
        }
    } else {
        u32 bs;
        u32 off;
        if (deleteObjFn) {
            deleteObjFn(actorAddr, ctx);
        }
        /* 0x08007990: BN4_SIDE_COUNT_DOWN */
        bs = cprep22_battle_state(ewram, slAddr);
        off = (u32)ew_r8(ewram, actorAddr + 0x16u) + 4u;
        if (ew_ok(bs, off, 1u)) {
            ew_w8(ewram, bs + off, (u8)(ew_r8(ewram, bs + off) - 1u));
        }
    }
}

/* 0x08010D30 (RS == BM): Generic Navi State 0 (Appear).
 * Dispatches 0x0800FCDE if [[battleState+0x3C]+6] & 0x20, else 0x0800FE00 (BN4_APPEAR). */
u32 RomGbaBattleNaviState0Appear(const u8 *ewram, u32 slAddr, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    u32 bs = cprep22_battle_state(ewram, slAddr);
    u32 rec;
    u32 target = 0x0800FE00u;

    if (!ewram || !ew_ok(bs, 0x40u, 4u)) {
        return 0u;
    }
    rec = ew_r32(ewram, bs + 0x3Cu);
    if (ew_ok(rec, 7u, 1u) && (ew_r8(ewram, rec + 6u) & 0x20u) != 0u) {
        target = 0x0800FCDEu;
    }
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x08010D4C (RS == BM): Generic Navi State 2 (Deletion) dispatcher via [actor+0x0A]
 * into dat_08010D60 ({0x08010D68, 0x08010D96}). */
u32 RomGbaBattleNaviState2DeletionDispatch(const u8 *ewram, u32 actorAddr,
                                           RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[2] = { 0x08010D68u, 0x08010D96u };
    u8 idx;
    u32 target;

    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x08010D68 (RS == BM): Generic Navi & Duo deletion sub-state 0 (init). Pure EWRAM. */
void RomGbaBattleNaviDeletionInit(u8 *ewram, u32 slAddr, u32 actorAddr)
{
    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) {
        return;
    }
    RomGbaBattleSideAliveCountDec(ewram, slAddr, actorAddr);
    RomStatusCollDeactivate(ewram, actorAddr);
    RomStatusClearScratch(ewram, actorAddr);
    cprep26_show(ewram, actorAddr);
    cprep26_attack_end_clear(ewram, actorAddr);
    ew_w16(ewram, actorAddr + 0x2Au, 0xFFFFu);
    cprep26_sprite_set_flip(ewram, actorAddr, (u32)RomGbaBattleActorGetSide(ewram, actorAddr));
    RomStatusBarrierClear(ewram, actorAddr);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
}

/* 0x08010D96 (RS == BM): Generic Navi deletion sub-state 4 (90-frame flash + explosions). */
void RomGbaBattleNaviDeletionStep(u8 *ewram, u32 slAddr, u32 actorAddr,
                                  RomGbaBattleExplosionsFn explosionsFn,
                                  RomGbaBattleSpawnEffectFn spawnEffectFn,
                                  void *ctx)
{
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x50u, 4u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        u32 fxAddr = 0u;
        if (cprep22_time_stop(ewram, slAddr) != 0u) {
            return;
        }
        ew_w8(ewram, actorAddr + 0x18u, 0u);
        ew_w32(ewram, actorAddr + 0x4Cu, 0u);
        ew_w8(ewram, actorAddr + 0x10u, 2u);
        if (explosionsFn) {
            explosionsFn(actorAddr, 1u, ctx);
        }
        if (spawnEffectFn) {
            u32 x = ew_r32(ewram, actorAddr + 0x34u);
            u32 y = ew_r32(ewram, actorAddr + 0x38u);
            u32 z = ew_r32(ewram, actorAddr + 0x3Cu) + 0x00200000u;
            fxAddr = spawnEffectFn(x, y, z, 3u, ctx);
        }
        if (fxAddr != 0u && ew_ok(fxAddr, 0x22u, 2u)) {
            ew_w16(ewram, fxAddr + 0x20u, 0x5Au);
        }
        ew_w16(ewram, actorAddr + 0x20u, 0x5Au);
        ew_w8(ewram, actorAddr + 0x0Bu, 4u);
    }
    rem = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)(u32)rem);
    if (rem < 0) {
        RomGbaBattleSharedDamageClearActor(ewram, actorAddr);
        cprep26_unreserve_panel(ewram, actorAddr,
                                ew_r8(ewram, actorAddr + 0x14u),
                                ew_r8(ewram, actorAddr + 0x15u));
        ew_w32(ewram, actorAddr + 8u, 8u);
    } else if (((u32)rem & 2u) != 0u) {
        cprep22_sprite_set_pal_max(ewram, actorAddr);
    }
}

/* 0x08010DF8 (RS == BM, DuoDeletionState; WP-D2 hooks its table entry):
 * dispatches [actor+0x0A] via dat_08010E0C ({0x08010D68, 0x08010E18, 0x08010E62}). */
u32 RomGbaBattleDuoDeletionDispatch(const u8 *ewram, u32 actorAddr,
                                    RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[3] = { 0x08010D68u, 0x08010E18u, 0x08010E62u };
    u8 idx;
    u32 target;

    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x08010E18 (RS == BM): Duo deletion sub-state 4 (90-frame flash, then white fade + sub-state 8). */
void RomGbaBattleDuoDeletionFlashStep(u8 *ewram, u32 slAddr, u32 actorAddr,
                                      RomGbaBattleExplosionsFn explosionsFn,
                                      RomGbaBattleFadeStartFn fadeStartFn,
                                      void *ctx)
{
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        if (cprep22_time_stop(ewram, slAddr) != 0u) {
            return;
        }
        ew_w8(ewram, actorAddr + 0x18u, 0u);
        ew_w8(ewram, actorAddr + 0x10u, 2u);
        if (explosionsFn) {
            explosionsFn(actorAddr, 1u, ctx);
        }
        ew_w16(ewram, actorAddr + 0x20u, 0x5Au);
        ew_w8(ewram, actorAddr + 0x0Bu, 4u);
    }
    rem = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)(u32)rem);
    if (rem < 0) {
        if (fadeStartFn) {
            fadeStartFn(4u, 4u, ctx);
        }
        if (explosionsFn) {
            explosionsFn(actorAddr, 1u, ctx);
        }
        ew_w16(ewram, actorAddr + 0x0Au, 8u);
    } else if (((u32)rem & 2u) != 0u) {
        cprep22_sprite_set_pal_max(ewram, actorAddr);
    }
}

/* 0x08010E62 (RS == BM): Duo deletion sub-state 8 (waits for fade, then finishes deletion). */
void RomGbaBattleDuoDeletionFadeWait(u8 *ewram, u32 actorAddr,
                                     RomGbaBattleFadeBusyFn fadeBusyFn,
                                     void *ctx)
{
    u32 busy;
    if (!ewram || !ew_ok(actorAddr, 0x18u, 4u)) {
        return;
    }
    busy = fadeBusyFn ? fadeBusyFn(ctx) : 0u;
    if (busy == 0u) {
        RomGbaBattleSharedDamageClearActor(ewram, actorAddr);
        cprep26_unreserve_panel(ewram, actorAddr,
                                ew_r8(ewram, actorAddr + 0x14u),
                                ew_r8(ewram, actorAddr + 0x15u));
        ew_w32(ewram, actorAddr + 8u, 8u);
    } else if ((busy & 2u) != 0u) {
        cprep22_sprite_set_pal_max(ewram, actorAddr);
    }
}

/* 0x08010E88 (RS == BM): Generic Navi State 3 (Flinch, 23 frames -> state 6). Pure EWRAM. */
void RomGbaBattleNaviState3Flinch(u8 *ewram, u32 actorAddr)
{
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        RomStatusSetBits(ewram, actorAddr, 0x400u);
        RomStatusClearBits(ewram, actorAddr, 0x00100040u);
        cprep26_show(ewram, actorAddr);
        RomStatusClearStunAilment(ewram, actorAddr);
        if ((RomStatusGetBits(ewram, actorAddr) & 0x1000u) == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            cprep26_unreserve_panel(ewram, actorAddr, col, row);
            cprep26_sync_world_xy(ewram, actorAddr);
            cprep26_coll_sync_dir(ewram, actorAddr);
        }
        ew_w8(ewram, actorAddr + 0x10u, 1u);
        ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
        ew_w32(ewram, actorAddr + 0x4Cu, 0u);
        cprep26_sprite_set_flip(ewram, actorAddr, (u32)RomGbaBattleActorGetSide(ewram, actorAddr));
        ew_w16(ewram, actorAddr + 0x20u, 0x17u);
        ew_w8(ewram, actorAddr + 0x0Bu, 4u);
    }
    rem = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)(u32)rem);
    if (rem < 0) {
        RomStatusClearBits(ewram, actorAddr, 0x400u);
        ew_w8(ewram, actorAddr + 0x10u, 0u);
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x08010F08 (RS == BM): Generic Navi State 4 (Stun/Paralyze hold -> state 6). Pure EWRAM. */
void RomGbaBattleNaviState4StunHold(u8 *ewram, u32 actorAddr)
{
    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        u8 col = ew_r8(ewram, actorAddr + 0x14u);
        u8 row = ew_r8(ewram, actorAddr + 0x15u);
        RomStatusClearBits(ewram, actorAddr, 0x00100040u);
        cprep26_show(ewram, actorAddr);
        ew_w8(ewram, actorAddr + 0x12u, col);
        ew_w8(ewram, actorAddr + 0x13u, row);
        cprep26_unreserve_panel(ewram, actorAddr, col, row);
        cprep26_sync_world_xy(ewram, actorAddr);
        cprep26_coll_sync_dir(ewram, actorAddr);
        ew_w8(ewram, actorAddr + 0x10u, 2u);
        ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
        cprep26_sprite_set_flip(ewram, actorAddr, (u32)RomGbaBattleActorGetSide(ewram, actorAddr));
        ew_w32(ewram, actorAddr + 0x4Cu, 0u);
        ew_w8(ewram, actorAddr + 0x0Bu, 4u);
    }
    if ((RomStatusGetBits(ewram, actorAddr) & 0x800u) == 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 0u);
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x08010F60 (RS == BM): sets boss-defeat event flag via dat_08010F90, then cleans up & deletes. */
void RomGbaBattleNaviDeleteWithFlag(u8 *ewram, u32 slAddr, u32 actorAddr,
                                    RomGbaBattleGetBossFlagIdxFn getBossIdxFn,
                                    RomGbaBattleSetEventFlagFn setEventFlagFn,
                                    RomGbaBattleActorCbFn deleteObjFn,
                                    void *ctx)
{
    static const u8 kFlagTable[22] = {
        0x85u, 0x86u, 0x87u, 0x88u, 0x89u, 0x8Au, 0x8Bu, 0x8Cu, 0x8Du, 0x8Eu, 0x8Fu,
        0x90u, 0x91u, 0x97u, 0x93u, 0x95u, 0x92u, 0x98u, 0x96u, 0x94u, 0xFFu, 0x99u
    };
    if (!ewram || !ew_ok(actorAddr, 0x80u, 4u)) {
        return;
    }
    if (getBossIdxFn) {
        u32 idx = getBossIdxFn(actorAddr, ctx);
        if (idx != 0xFFu && idx < 22u && kFlagTable[idx] != 0xFFu && setEventFlagFn) {
            setEventFlagFn((u32)kFlagTable[idx], ctx);
        }
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 5u, 0u);
        ew_w8(ewram, actorAddr + 0x0Bu, 4u);
    }
    RomGbaBattleActorCleanupAndDelete(ewram, slAddr, actorAddr, deleteObjFn, ctx);
}

/* 0x08010FA6 (RS == BM): Generic Navi State 1 thin wrapper calling 0x0801013A. */
u32 RomGbaBattleNaviState1IdleWrapper(u32 actorAddr,
                                      RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    if (dispatchFn) {
        dispatchFn(0x0801013Au, actorAddr, ctx);
    }
    return 0x0801013Au;
}

/* 0x08010FAE (RS == BM): Generic Navi State 5 (Freeze/Bubble) dispatcher via [actor+0x0D]
 * into dat_08010FC0 ({0x08010FCC, 0x08011058, 0x0801111A}). */
u32 RomGbaBattleNaviState5FreezeDispatch(const u8 *ewram, u32 actorAddr,
                                         RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[3] = { 0x08010FCCu, 0x08011058u, 0x0801111Au };
    u8 idx;
    u32 target;

    if (!ewram || !ew_ok(actorAddr, 0x0Eu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Du);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* ============================================================================
 * cprep27: Duo 1 — Frame, Decision, Wait & 5-Stage Move State Machine
 *   (code_07.s, all BM = RS + 0x0C)
 *   0x080C0538 (BM 0x080C0544)  RomGbaDuoState1Idle
 *   0x080C0548 (BM 0x080C0554)  RomGbaDuoState4StunHold
 *   0x080C0568 (BM 0x080C0574)  RomGbaDuoState6DecisionDispatch
 *   0x080C0584 (BM 0x080C0590)  RomGbaDuoDecisionPhaseDispatch
 *   0x080C06A4 (BM 0x080C06B0)  RomGbaDuoRoll6In16
 *   0x080C05A0 (BM 0x080C05AC)  RomGbaDuoDecisionChooseAction
 *   0x080C0640 (BM 0x080C064C)  RomGbaDuoDecisionFollowUp
 *   0x080C0658 (BM 0x080C0664)  RomGbaDuoStartMove
 *   0x080C092C (BM 0x080C0938)  RomGbaDuoState7WaitTimer
 *   0x080C0986 (BM 0x080C0992)  RomGbaDuoState8MoveDispatch
 *   0x080C09AC (BM 0x080C09B8)  RomGbaDuoMoveInit
 *   0x080C09F0 (BM 0x080C09FC)  RomGbaDuoMoveRise
 *   0x080C0A38 (BM 0x080C0A44)  RomGbaDuoMoveSlide
 *   0x080C0A70 (BM 0x080C0A7C)  RomGbaDuoMoveDrop
 *   0x080C0ABC (BM 0x080C0AC8)  RomGbaDuoMoveLandWait
 * ============================================================================ */

/* 0x080143A8: BN4_RESERVE_PANEL (EWRAM) */
static u32 cprep27_reserve_panel(u8 *ewram, u32 actorAddr, u8 col, u8 row)
{
    u32 pAddr;
    if (!ewram || col < 1u || col > 6u || row < 1u || row > 3u) {
        return 0u;
    }
    pAddr = 0x0203AC70u + (((u32)row << 3) + (u32)col) * 0x20u;
    if (!ew_ok(pAddr, 0x18u, 4u) || ew_r32(ewram, pAddr + 0x14u) != 0u) {
        return 0u;
    }
    ew_w32(ewram, pAddr + 0x14u, actorAddr);
    ew_w32(ewram, pAddr + 4u, ew_r32(ewram, pAddr + 4u) | 0x80u);
    return 1u;
}

/* 0x080C0538 (BM 0x080C0544): Duo State 1 (Idle) */
u32 RomGbaDuoState1Idle(u8 *ewram, u32 actorAddr,
                        RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    if (!ewram || !ew_ok(actorAddr, 0x12u, 1u)) {
        return 0u;
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
    return RomGbaBattleNaviState1IdleWrapper(actorAddr, dispatchFn, ctx);
}

/* 0x080C0548 (BM 0x080C0554): Duo State 4 (Stun hold; redirects to state 0x0F on recovery) */
void RomGbaDuoState4StunHold(u8 *ewram, u32 actorAddr)
{
    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        ew_w32(ewram, actorAddr + 0x3Cu, 0u);
    }
    RomGbaBattleNaviState4StunHold(ewram, actorAddr);
    if (ew_r8(ewram, actorAddr + 9u) != 4u) {
        ew_w8(ewram, actorAddr + 9u, 0x0Fu);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x080C0568 (BM 0x080C0574): Duo State 6 dispatcher via [actor+0x80] into dat_080C0580 */
u32 RomGbaDuoState6DecisionDispatch(const u8 *ewram, u32 actorAddr,
                                    RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    u8 idx;
    if (!ewram || !ew_ok(actorAddr, 0x81u, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x80u);
    if (idx != 0u) {
        return 0u;
    }
    if (dispatchFn) {
        dispatchFn(0x080C0585u, actorAddr, ctx);
    }
    return 0x080C0585u;
}

/* 0x080C0584 (BM 0x080C0590): Duo decision sub-dispatcher via [actor+0x81] into dat_080C0598 */
u32 RomGbaDuoDecisionPhaseDispatch(const u8 *ewram, u32 actorAddr,
                                   RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[2] = { 0x080C05A0u, 0x080C0640u };
    u8 idx;
    u32 target;

    if (!ewram || !ew_ok(actorAddr, 0x82u, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x81u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080C06A4 (BM 0x080C06B0): rolls 6/16 (returns 1 if (GetPositiveSignedRNG & 0xF) >= 10, else 0). */
u32 RomGbaDuoRoll6In16(u8 *ewram)
{
    u32 r = cprep22_get_rng(ewram) & 0x7FFFFFFFu;
    return ((r & 0x0Fu) >= 0x0Au) ? 1u : 0u;
}

/* 0x080C05A0 (BM 0x080C05AC): Duo main decision state (HP<=half phase switch, move vs attack).
 * Reads curHP [actor+0x24] and maxHP [actor+0x26] (WP-D6 StatMAX awareness). */
void RomGbaDuoDecisionChooseAction(u8 *ewram, u32 actorAddr,
                                   RomGbaDuoPhaseInitFn phaseInitFn,
                                   RomGbaBattleActorCbFn startMoveFn,
                                   void *ctx)
{
    u32 r6;
    if (!ewram || !ew_ok(actorAddr, 0x8Cu, 1u)) {
        return;
    }
    r6 = actorAddr + 0x80u;
    if (ew_r16(ewram, actorAddr + 0x6Eu) == 0u) {
        u16 curHp = ew_r16(ewram, actorAddr + 0x24u);
        u16 halfMax = (u16)(ew_r16(ewram, actorAddr + 0x26u) >> 1);
        if ((s32)curHp <= (s32)halfMax && phaseInitFn) {
            phaseInitFn(actorAddr, 1u, ctx);
        }
    }
    if (ew_r8(ewram, r6 + 9u) < 3u) {
        if (ew_r8(ewram, r6 + 8u) < 2u) {
            if (startMoveFn) {
                startMoveFn(actorAddr, ctx);
            }
            return;
        }
        ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
        ew_w8(ewram, r6 + 8u, 0u);
        ew_w8(ewram, r6 + 1u, 4u);
        if (ew_r8(ewram, actorAddr + 0x13u) == 2u && RomGbaDuoRoll6In16(ewram) == 1u) {
            ew_w8(ewram, actorAddr + 9u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        ew_w8(ewram, actorAddr + 9u, 9u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return;
    }
    ew_w8(ewram, r6 + 9u, 0u);
    if (ew_r8(ewram, r6 + 0x0Au) < 2u) {
        ew_w8(ewram, actorAddr + 9u, 0x0Du);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        ew_w8(ewram, r6 + 0x0Au, (u8)(ew_r8(ewram, r6 + 0x0Au) + 1u));
        return;
    }
    ew_w8(ewram, r6 + 0x0Au, 0u);
    {
        u16 curHp = ew_r16(ewram, actorAddr + 0x24u);
        u16 halfMax = (u16)(ew_r16(ewram, actorAddr + 0x26u) >> 1);
        if ((s32)curHp <= (s32)halfMax && RomGbaDuoRoll6In16(ewram) != 1u) {
            ew_w8(ewram, actorAddr + 9u, 0x0Eu);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
    }
    ew_w8(ewram, actorAddr + 9u, 0x0Cu);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* 0x080C0640 (BM 0x080C064C): Duo follow-up decision (rolls 6/16 -> state 0x0B, resets [r6+1]=0). */
void RomGbaDuoDecisionFollowUp(u8 *ewram, u32 actorAddr)
{
    if (!ewram || !ew_ok(actorAddr, 0x82u, 1u)) {
        return;
    }
    if (RomGbaDuoRoll6In16(ewram) != 0u) {
        ew_w8(ewram, actorAddr + 9u, 0x0Bu);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
    ew_w8(ewram, actorAddr + 0x81u, 0u);
}

/* 0x080C0658 (BM 0x080C0664): starts Duo move (advances [r6+8] by (rng&1)+1, picks target panel, enters state 8). */
void RomGbaDuoStartMove(u8 *ewram, u32 actorAddr,
                        RomGbaDuoPickMovePanelFn pickPanelFn,
                        RomGbaBattleActorCbFn moveStepFn,
                        void *ctx)
{
    u32 r6;
    u32 r;
    u8 dstCol;
    u8 dstRow;

    if (!ewram || !ew_ok(actorAddr, 0x89u, 1u)) {
        return;
    }
    r6 = actorAddr + 0x80u;
    r = cprep22_get_rng(ewram) & 0x7FFFFFFFu;
    ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) + (u8)((r & 1u) + 1u)));
    dstCol = ew_r8(ewram, actorAddr + 0x12u);
    dstRow = ew_r8(ewram, actorAddr + 0x13u);
    if (pickPanelFn) {
        u8 pc = 0u, pr = 0u;
        if (pickPanelFn(dstCol, dstRow, &pc, &pr, ctx) != 0u && pc != 0u) {
            dstCol = pc;
            dstRow = pr;
        }
    }
    ew_w8(ewram, r6 + 4u, dstCol);
    ew_w8(ewram, r6 + 5u, dstRow);
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    if (moveStepFn) {
        moveStepFn(actorAddr, ctx);
    }
}

/* 0x080C092C (BM 0x080C0938): Duo State 7 (Wait timer -> state 6). */
void RomGbaDuoState7WaitTimer(u8 *ewram, u32 actorAddr)
{
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    rem = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)(u32)rem);
    if (rem < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x080C0986 (BM 0x080C0992): Duo State 8 (Move) dispatcher via [actor+0x0A] into dat_080C0998 (5 entries). */
u32 RomGbaDuoState8MoveDispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[5] = {
        0x080C09ADu, 0x080C09F1u, 0x080C0A39u, 0x080C0A71u, 0x080C0ABDu
    };
    u8 idx;
    u32 target;

    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 5u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080C09AC (BM 0x080C09B8): Duo Move sub-state 0 (init vy/vz or fallback to state 7 wait). */
void RomGbaDuoMoveInit(u8 *ewram, u32 actorAddr, u8 canMove)
{
    if (!ewram || !ew_ok(actorAddr, 0x86u, 1u)) {
        return;
    }
    if (canMove != 0u) {
        s32 dRow = (s32)ew_r8(ewram, actorAddr + 0x85u) - (s32)ew_r8(ewram, actorAddr + 0x13u);
        RomStatusSetBits(ewram, actorAddr, 0x40u);
        ew_w32(ewram, actorAddr + 0x44u, (u32)(dRow * 0x0000999A));
        ew_w32(ewram, actorAddr + 0x48u, 0x00018000u);
        ew_w16(ewram, actorAddr + 0x20u, 0x0Cu);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else {
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x080C09F0 (BM 0x080C09FC): Duo Move sub-state 4 (rise for 12f, reserve target, deactivate coll). */
void RomGbaDuoMoveRise(u8 *ewram, u32 actorAddr,
                       RomGbaBattleActorCbFn syncPanelFromWorldFn,
                       RomGbaBattleActorCbFn releaseAuxObjFn,
                       void *ctx)
{
    u32 vzHalf;
    u16 rem;

    if (!ewram || !ew_ok(actorAddr, 0x86u, 1u)) {
        return;
    }
    vzHalf = ew_r32(ewram, actorAddr + 0x48u) >> 1;
    ew_w32(ewram, actorAddr + 0x3Cu, ew_r32(ewram, actorAddr + 0x3Cu) + vzHalf);
    if (syncPanelFromWorldFn) {
        syncPanelFromWorldFn(actorAddr, ctx);
    }
    cprep26_coll_sync_dir(ewram, actorAddr);
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u8 col = ew_r8(ewram, actorAddr + 0x84u);
        u8 row = ew_r8(ewram, actorAddr + 0x85u);
        u32 auxObj = ew_r32(ewram, actorAddr + 0x4Cu);
        ew_w8(ewram, actorAddr + 0x14u, col);
        ew_w8(ewram, actorAddr + 0x15u, row);
        cprep27_reserve_panel(ewram, actorAddr, col, row);
        RomStatusCollDeactivate(ewram, actorAddr);
        if (releaseAuxObjFn) {
            releaseAuxObjFn(auxObj, ctx);
        }
        ew_w32(ewram, actorAddr + 0x4Cu, 0u);
        ew_w16(ewram, actorAddr + 0x20u, 0x28u);
        ew_w16(ewram, actorAddr + 0x0Au, 8u);
    }
}

/* 0x080C0A38 (BM 0x080C0A44): Duo Move sub-state 8 (slide 40f, snap panel, unreserve). */
void RomGbaDuoMoveSlide(u8 *ewram, u32 actorAddr,
                        RomGbaBattleActorCbFn syncPanelFromWorldFn,
                        void *ctx)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
    if (syncPanelFromWorldFn) {
        syncPanelFromWorldFn(actorAddr, ctx);
    }
    cprep26_coll_sync_dir(ewram, actorAddr);
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u8 col = ew_r8(ewram, actorAddr + 0x14u);
        u8 row = ew_r8(ewram, actorAddr + 0x15u);
        ew_w8(ewram, actorAddr + 0x12u, col);
        ew_w8(ewram, actorAddr + 0x13u, row);
        cprep26_unreserve_panel(ewram, actorAddr, col, row);
        cprep26_sync_world_xy(ewram, actorAddr);
        cprep26_coll_sync_dir(ewram, actorAddr);
        ew_w16(ewram, actorAddr + 0x20u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
    }
}

/* 0x080C0A70 (BM 0x080C0A7C): Duo Move sub-state 0x0C (drop 6f, reactivate coll, shake, SFX 0x151). */
void RomGbaDuoMoveDrop(u8 *ewram, u32 actorAddr,
                       RomGbaBattleActorCbFn syncPanelFromWorldFn,
                       RomGbaBattleActorCbFn spawnAuraFn,
                       RomGbaDuoCamShakeFn camShakeFn,
                       RomStatusPlaySfxFn sfxFn,
                       void *ctx)
{
    static const u8 kLandWait[4] = { 0x0Au, 0x0Au, 0x0Au, 0x0Au }; /* dat_080C0AB8 */
    u16 rem;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    ew_w32(ewram, actorAddr + 0x3Cu, ew_r32(ewram, actorAddr + 0x3Cu) - ew_r32(ewram, actorAddr + 0x48u));
    if (syncPanelFromWorldFn) {
        syncPanelFromWorldFn(actorAddr, ctx);
    }
    cprep26_coll_sync_dir(ewram, actorAddr);
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u8 form = ew_r8(ewram, actorAddr + 4u);
        RomStatusCollSetActive(ewram, actorAddr, 1u);
        if (spawnAuraFn) {
            spawnAuraFn(actorAddr, ctx);
        }
        if (camShakeFn) {
            camShakeFn(1u, 0x14u, ctx);
        }
        if (sfxFn) {
            sfxFn(0x151u, ctx); /* 0x52 + 0xFF */
        }
        ew_w16(ewram, actorAddr + 0x20u, (u16)kLandWait[form & 3u]);
        ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
    }
}

/* 0x080C0ABC (BM 0x080C0AC8): Duo Move sub-state 0x10 (land wait -> clear 0x40, set 0x80000, state 6). */
void RomGbaDuoMoveLandWait(u8 *ewram, u32 actorAddr)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        RomStatusClearBits(ewram, actorAddr, 0x40u);
        RomStatusSetBits(ewram, actorAddr, 0x00080000u);
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* ============================================================================
 * cprep28: Duo 2 — Attack State Dispatchers, Panel Highlighters, Waiters & Recoil
 *   (code_07.s 0x080C0740..0x080C11F4, all BM = RS + 0x0C)
 * ============================================================================ */

/* 0x080C0740 (BM 0x080C074C): reads u16 pair ([actor+0x74], [actor+0x76]) and highlights 2x2 via 0x080C0748. */
void RomGbaDuoHighlight2x2(u8 col, u8 row, RomGbaDuoHighlightPanelFn hlFn, void *ctx)
{
    if (!hlFn) {
        return;
    }
    hlFn(col, row, ctx);
    hlFn((u8)(col + 1u), row, ctx);
    hlFn((u8)(col + 1u), (u8)(row + 1u), ctx);
    hlFn(col, (u8)(row + 1u), ctx);
}

/* 0x080C0740 (BM 0x080C074C): entry point reading (col, row) from [actor+0x74/+0x76] and falling into 0x080C0748. */
void RomGbaDuoHighlightStored2x2(const u8 *ewram, u32 actorAddr, RomGbaDuoHighlightPanelFn hlFn, void *ctx)
{
    if (!ewram || !ew_ok(actorAddr, 0x78u, 2u)) {
        return;
    }
    RomGbaDuoHighlight2x2((u8)ew_r16(ewram, actorAddr + 0x74u),
                          (u8)ew_r16(ewram, actorAddr + 0x76u),
                          hlFn, ctx);
}

/* 0x080C0770 (BM 0x080C077C): highlights 2x3 column block (col..col+1, row=1..3). */
void RomGbaDuoHighlight2x3(u8 col, RomGbaDuoHighlightPanelFn hlFn, void *ctx)
{
    if (!hlFn) {
        return;
    }
    hlFn(col, 1u, ctx);
    hlFn((u8)(col + 1u), 1u, ctx);
    hlFn(col, 2u, ctx);
    hlFn((u8)(col + 1u), 2u, ctx);
    hlFn(col, 3u, ctx);
    hlFn((u8)(col + 1u), 3u, ctx);
}

/* 0x080C0AE4 (BM 0x080C0AF0): Duo State 0x0A (Meteor Knuckle) dispatcher via [actor+0x0A] (4 entries). */
u32 RomGbaDuoStateAMeteorDispatch(const u8 *ewram, u32 actorAddr,
                                  RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[4] = { 0x080C0B09u, 0x080C0B5Fu, 0x080C0BA5u, 0x080C0BB9u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 4u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080C0BA4 (BM 0x080C0BB0): Meteor Knuckle wait sub-state 8 -> 0x1E frames, sub-state 0x0C. */
void RomGbaDuoMeteorWait(u8 *ewram, u32 actorAddr)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
    }
}

/* 0x080C0C1C (BM 0x080C0C28): Duo State 0x0E (Giant Fist / Crack) dispatcher via [actor+0x0A] (3 entries). */
u32 RomGbaDuoStateEFistDispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[3] = { 0x080C0C3Cu, 0x080C0C62u, 0x080C0D4Eu };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080C0DAC (BM 0x080C0DB8): Duo State 0x0B (Hand Strike) dispatcher via [actor+0x0A] (5 entries). */
u32 RomGbaDuoStateBHandDispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[5] = {
        0x080C0DD5u, 0x080C0E47u, 0x080C0E79u, 0x080C0EE5u, 0x080C0F07u
    };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 5u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080C0E46 (BM 0x080C0E52): Hand Strike sub-state 4 wait (0x43f; chains sub-state 8 if HP<=half, else 0x10). */
void RomGbaDuoHandWait1(u8 *ewram, u32 actorAddr)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x28u, 2u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        ew_w16(ewram, actorAddr + 0x20u, 0x43u);
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u16 curHp = ew_r16(ewram, actorAddr + 0x24u);
        u16 halfMax = (u16)(ew_r16(ewram, actorAddr + 0x26u) >> 1);
        if ((s32)curHp <= (s32)halfMax) {
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x24u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    }
}

/* 0x080C0EE4 (BM 0x080C0EF0): Hand Strike sub-state 0x0C wait (0x43f -> 0x24f, sub-state 0x10). */
void RomGbaDuoHandWait2(u8 *ewram, u32 actorAddr)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        ew_w16(ewram, actorAddr + 0x20u, 0x43u);
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x24u);
        ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
    }
}

/* 0x080C0F34 (BM 0x080C0F40): Duo State 0x0D (Column Sweep) dispatcher via [actor+0x0A] (4 entries). */
u32 RomGbaDuoStateDSweepDispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[4] = { 0x080C0F59u, 0x080C0F9Fu, 0x080C0FD5u, 0x080C0F07u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 4u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080C0FD4 (BM 0x080C0FE0): Column Sweep sub-state 8 wait (0x36f -> 0x2Ef, sub-state 0x0C). */
void RomGbaDuoSweepWait(u8 *ewram, u32 actorAddr)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        ew_w16(ewram, actorAddr + 0x20u, 0x36u);
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x2Eu);
        ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
    }
}

/* 0x080C0FF6 (BM 0x080C1002): Duo State 0x0C (Laser) dispatcher via [actor+0x0A] (4 entries). */
u32 RomGbaDuoStateCLaserDispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[4] = { 0x080C1019u, 0x080C1075u, 0x080C10F5u, 0x080C0F07u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 4u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080C10F4 (BM 0x080C1100): Laser sub-state 8 wait -> 0x88f, sub-state 0x0C. */
void RomGbaDuoLaserWait(u8 *ewram, u32 actorAddr)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x88u);
        ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
    }
}

/* 0x080C1106 (BM 0x080C1112): Duo State 9 (Elemental Barrage) dispatcher via [actor+0x0A] (2 entries). */
u32 RomGbaDuoState9BarrageDispatch(const u8 *ewram, u32 actorAddr,
                                   RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[2] = { 0x080C1120u, 0x080C1130u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080C1130 (BM 0x080C113C): Elemental Barrage step (calls 0x080C0856; advances pattern +0x6C on code 4). */
void RomGbaDuoBarrageStep(u8 *ewram, u32 actorAddr,
                          RomGbaDuoBarrageNextFn barrageNextFn, void *ctx)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x70u, 2u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        u32 nextCode;
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        nextCode = barrageNextFn ? barrageNextFn(actorAddr, ctx) : 4u;
        if (nextCode == 4u) {
            u16 pat = (u16)(ew_r16(ewram, actorAddr + 0x6Cu) + 4u);
            if ((s32)pat >= 12) {
                pat = 0u;
            }
            ew_w16(ewram, actorAddr + 0x6Cu, pat);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 0u);
    }
}

/* 0x080C1120 (BM 0x080C112C): Elemental Barrage init (+0x22=0, +0x0A=4, calls BarrageStep). */
void RomGbaDuoBarrageInit(u8 *ewram, u32 actorAddr,
                          RomGbaDuoBarrageNextFn barrageNextFn, void *ctx)
{
    if (!ewram || !ew_ok(actorAddr, 0x24u, 2u)) {
        return;
    }
    ew_w16(ewram, actorAddr + 0x22u, 0u);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
    RomGbaDuoBarrageStep(ewram, actorAddr, barrageNextFn, ctx);
}

/* 0x080C1172 (BM 0x080C117E): sets recoil mode [actor+0x7C] and vx [actor+0x40] from {0x8000, 0x5555}. */
void RomGbaDuoRecoilInit(u8 *ewram, u32 actorAddr, u32 mode)
{
    static const u32 kSpeeds[2] = { 0x00008000u, 0x00005555u };
    if (!ewram || !ew_ok(actorAddr, 0x80u, 4u) || mode >= 2u) {
        return;
    }
    ew_w32(ewram, actorAddr + 0x7Cu, mode);
    ew_w32(ewram, actorAddr + 0x40u, kSpeeds[mode]);
}

/* 0x080C11B0 (BM 0x080C11BC): recoil back-step (8 frames, x -= facing * vx, then mode = 2). */
void RomGbaDuoRecoilBack(u8 *ewram, u32 actorAddr)
{
    s32 facing;
    u32 vx;
    u32 cnt;
    if (!ewram || !ew_ok(actorAddr, 0x80u, 4u)) {
        return;
    }
    facing = 1 - 2 * (s32)ew_r8(ewram, actorAddr + 0x16u);
    vx = ew_r32(ewram, actorAddr + 0x40u);
    ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) - (u32)(facing * (s32)vx));
    cnt = (u32)ew_r8(ewram, actorAddr + 0x7Du) + 1u;
    ew_w8(ewram, actorAddr + 0x7Du, (u8)cnt);
    if ((s32)cnt >= 8) {
        ew_w8(ewram, actorAddr + 0x7Cu, 2u);
    }
}

/* 0x080C11D0 (BM 0x080C11DC): recoil return-step (12 frames, x += facing * vx, snaps world XY, mode = 2). */
void RomGbaDuoRecoilReturn(u8 *ewram, u32 actorAddr)
{
    s32 facing;
    u32 vx;
    u32 cnt;
    if (!ewram || !ew_ok(actorAddr, 0x80u, 4u)) {
        return;
    }
    facing = 1 - 2 * (s32)ew_r8(ewram, actorAddr + 0x16u);
    vx = ew_r32(ewram, actorAddr + 0x40u);
    ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + (u32)(facing * (s32)vx));
    cnt = (u32)ew_r8(ewram, actorAddr + 0x7Du) + 1u;
    ew_w8(ewram, actorAddr + 0x7Du, (u8)cnt);
    if ((s32)cnt >= 12) {
        cprep26_sync_world_xy(ewram, actorAddr);
        ew_w8(ewram, actorAddr + 0x7Cu, 2u);
    }
}

/* 0x080C118C (BM 0x080C1198): recoil state dispatcher via [actor+0x7C] (0=Back, 1=Return, 2=Noop). */
void RomGbaDuoRecoilStep(u8 *ewram, u32 actorAddr)
{
    u8 mode;
    if (!ewram || !ew_ok(actorAddr, 0x80u, 4u)) {
        return;
    }
    mode = ew_r8(ewram, actorAddr + 0x7Cu);
    if (mode == 0u) {
        RomGbaDuoRecoilBack(ewram, actorAddr);
    } else if (mode == 1u) {
        RomGbaDuoRecoilReturn(ewram, actorAddr);
    }
}

/* ============================================================================
 * cprep23 Part B: Deferred Callers & Callees (code_00.s & code_01.s, all RS == BM)
 *   0x08008BB6  RomGbaBattleSpawnCounterChipFx
 *   0x08009086  RomGbaBattleCanCounterDimChip
 *   0x080090D2  RomGbaBattleRegisterDimChipObj
 *   0x0800C75C  RomGbaBattleAddSideDamageTaken
 *   0x0800B8B0  RomGbaBattleCheckSoulUniteReq
 *   0x0800C6A6  RomGbaBattleAngerRedFlashStep
 *   0x0800BB18  RomGbaBattleDarkSoulBlueFlashStep
 *   0x0800BD88  RomGbaBattleEnsureAttackAuraFx
 *   0x0800B0F6  RomGbaBattleCheckGuardHitFx
 *   0x08013288  RomGbaBattleAccumOppHits3A
 *   0x080132E6  RomGbaBattleCheckHolyPanelBreak
 *   0x0801335A  RomGbaBattleCheckIcePanelSlide
 *   0x08010C38  RomGbaBattleMegaManTimeStopStep
 *   0x08013A48  RomGbaBattleMegaManApplyHit     (BattleMegaManApplyHit)
 *   0x080135A8  RomGbaBattleNaviPrestep         (BN4_NAVI_PRESTEP)
 * ============================================================================ */

/* 0x08008BB6 (RS == BM): spawns dim-chip counter FX (kind 0x22) above side's field center. */
void RomGbaBattleSpawnCounterChipFx(u32 side, RomGbaBattleSpawnEffectFn spawnEffectFn, void *ctx)
{
    u32 col = (side ^ 1u) * 3u + 2u;
    u32 wx = (u32)((s32)(s8)col * 0x28) * 0x10000u + 0xFF740000u;
    u32 wy = (u32)(4 * 0x18) * 0x10000u + 0xFFEC0000u;
    if (spawnEffectFn) {
        spawnEffectFn(wx, wy, 0x00780000u, 0x22u, ctx);
    }
}

/* 0x08009086 (RS == BM): checks dim-chip counter-interrupt eligibility in 0x0203BF90 (2 x 0x50 B). */
u32 RomGbaBattleCanCounterDimChip(const u8 *ewram, u32 actorAddr)
{
    u32 side;
    u32 myRec;
    u32 oppRec;
    u8 mySt;

    if (!ewram || !ew_ok(actorAddr, 0x17u, 1u)) {
        return 0u;
    }
    side = (u32)ew_r8(ewram, actorAddr + 0x16u);
    myRec = 0x0203BF90u + side * 0x50u;
    oppRec = 0x0203BF90u + (side ^ 1u) * 0x50u;
    if (!ew_ok(myRec, 4u, 1u) || !ew_ok(oppRec, 4u, 1u)) {
        return 0u;
    }
    mySt = ew_r8(ewram, myRec + 1u);
    if (mySt != 0u && mySt != 3u) {
        return 0u;
    }
    if (ew_r8(ewram, oppRec + 2u) == 0u && ew_r8(ewram, oppRec + 1u) == 2u) {
        return 1u;
    }
    return 0u;
}

/* 0x080090D2 (RS == BM): registers dim-chip object in 0x0203BF90 + side*0x50, retiring any previous one. */
void RomGbaBattleRegisterDimChipObj(u8 *ewram, u32 actorAddr, u32 side, u8 flag2, u32 chipObjAddr)
{
    u32 rec;
    u32 oldObj;

    if (!ewram || !ew_ok(0x0203BF90u, 0xA0u, 4u)) {
        return;
    }
    /* 0x08008B74: stores `side` into byte 0 of both side records */
    ew_w8(ewram, 0x0203BF90u, (u8)side);
    ew_w8(ewram, 0x0203BF90u + 0x50u, (u8)side);

    rec = 0x0203BF90u + side * 0x50u;
    if (!ew_ok(rec, 0x10u, 4u)) {
        return;
    }
    oldObj = ew_r32(ewram, rec + 8u);
    if (oldObj != 0u && ew_ok(oldObj, 0x0Cu, 4u)) {
        ew_w32(ewram, oldObj + 8u, 8u);
        ew_w8(ewram, oldObj + 0x0Bu, 4u);
    }
    ew_w8(ewram, rec + 2u, flag2);
    ew_w32(ewram, rec + 8u, chipObjAddr);
    ew_w32(ewram, rec + 0x0Cu, actorAddr);
    ew_w8(ewram, rec + 1u, 1u);
}

/* 0x0800C75C (RS == BM): adds hit damage to AI record [0x02035B20 + side*0xC0 + 6], clamped at 0xFFFF. */
void RomGbaBattleAddSideDamageTaken(u8 *ewram, u32 actorAddr, u32 dmg)
{
    u32 aiAddr;
    u32 total;

    if (!ewram || !ew_ok(actorAddr, 0x17u, 1u)) {
        return;
    }
    aiAddr = 0x02035B20u + (u32)ew_r8(ewram, actorAddr + 0x16u) * 0xC0u;
    if (!ew_ok(aiAddr, 8u, 2u)) {
        return;
    }
    total = (u32)ew_r16(ewram, aiAddr + 6u) + dmg;
    if ((s32)total > 0xFFFF) {
        total = 0xFFFFu;
    }
    ew_w16(ewram, aiAddr + 6u, (u16)total);
}

/* 0x0800B8B0 (RS == BM): checks whether Soul Unison / form transform should trigger this frame. */
u32 RomGbaBattleCheckSoulUniteReq(u8 *ewram, u32 actorAddr)
{
    u32 aux;
    u8 formReq;

    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) {
        return 0u;
    }
    if ((RomStatusGetBits(ewram, actorAddr) & 0x00010000u) != 0u) {
        return 0u;
    }
    aux = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(aux, 0x48u, 4u)) {
        return 0u;
    }
    /* 0x0800BFD0 (AiGetRequestBits2): reads [[actor+0x58] + 0x44] */
    if ((ew_r32(ewram, aux + 0x44u) & 0x1000u) != 0u) {
        ew_w8(ewram, aux + 0x10u, 0x0Fu);
        return 1u;
    }
    formReq = ew_r8(ewram, aux + 0x10u);
    if (formReq == 0xFFu || formReq == 0u) {
        return 0u;
    }
    return 1u;
}

/* 0x0800C6A6 (RS == BM): red flash (0x000F) while Anger timer [aux58+0x2E] != 0. */
void RomGbaBattleAngerRedFlashStep(u8 *ewram, u32 actorAddr)
{
    u32 aux;
    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) {
        return;
    }
    aux = ew_r32(ewram, actorAddr + 0x58u);
    if (ew_ok(aux, 0x30u, 2u) && ew_r16(ewram, aux + 0x2Eu) != 0u) {
        cprep24_sprite_set_flash(ewram, actorAddr, 0x000Fu);
    }
}

/* 0x0800BB18 (RS == BM): DarkSoul blue triangle-wave flash when 0 < s16[aux58+0x2C] <= 90. */
void RomGbaBattleDarkSoulBlueFlashStep(u8 *ewram, u32 slAddr, u32 actorAddr)
{
    static const u8 kWave[16] = {
        0x04u, 0x08u, 0x0Cu, 0x10u, 0x14u, 0x18u, 0x1Cu, 0x1Fu,
        0x1Fu, 0x1Cu, 0x18u, 0x14u, 0x10u, 0x0Cu, 0x08u, 0x04u
    };
    u32 aux;
    s16 t;
    u32 idx;

    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) {
        return;
    }
    aux = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(aux, 0x2Eu, 2u)) {
        return;
    }
    t = (s16)ew_r16(ewram, aux + 0x2Cu);
    if (t <= 0 || t > 0x5A) {
        return;
    }
    idx = cprep24_frame_clock(ewram, slAddr) & 0x0Fu;
    cprep24_sprite_set_flash(ewram, actorAddr, (u16)((u32)kWave[idx] << 10));
}

/* 0x0800BD88 (RS == BM): spawns attack aura FX via 0x080E228E into [aux58+0x58] when +0x0A or +0x0B != 0. */
void RomGbaBattleEnsureAttackAuraFx(u8 *ewram, u32 actorAddr,
                                    RomGbaBattleSpawnObjRetFn spawnAuraFxFn, void *ctx)
{
    u32 aux;
    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) {
        return;
    }
    aux = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(aux, 0x5Cu, 4u)) {
        return;
    }
    if (ew_r32(ewram, aux + 0x58u) != 0u) {
        return;
    }
    if (ew_r8(ewram, aux + 0x0Au) != 0u || ew_r8(ewram, aux + 0x0Bu) != 0u) {
        u32 fx = spawnAuraFxFn ? spawnAuraFxFn(actorAddr, ctx) : 0u;
        ew_w32(ewram, aux + 0x58u, fx);
    }
}

/* 0x0800B0F6 (RS == BM): guard/shield hit SFX 0x6E + jittered VFX spawn (0x080E2140, kind 8) when [coll+0x54]&0x20000. */
u32 RomGbaBattleCheckGuardHitFx(u8 *ewram, u32 actorAddr,
                                RomStatusPlaySfxFn sfxFn,
                                RomGbaBattleSpawnEffectFn spawnGuardVfxFn,
                                void *ctx)
{
    u32 coll;
    u32 x, y, z, r;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return 0u;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll, 0x58u, 4u)) {
        return 0u;
    }
    if ((ew_r32(ewram, coll + 0x54u) & 0x00020000u) == 0u) {
        return 0u;
    }
    if (sfxFn) {
        sfxFn(0x6Eu, ctx);
    }
    x = ew_r32(ewram, actorAddr + 0x34u);
    y = ew_r32(ewram, actorAddr + 0x38u);
    z = ew_r32(ewram, actorAddr + 0x3Cu) + 0x00100000u;
    r = cprep22_get_rng(ewram);
    x += ((r & 0x0Fu) - 7u) << 16;
    z += (((r >> 16) & 0x0Fu) - 7u) << 16;
    if (spawnGuardVfxFn) {
        spawnGuardVfxFn(x, y, z, 8u, ctx);
    }
    return 1u;
}

/* 0x08013288 (RS == BM): adds [coll+0x3A] to opponent AI byte [0x02035B20 + (side^1)*0xC0 + 0x13]. */
void RomGbaBattleAccumOppHits3A(u8 *ewram, u32 actorAddr)
{
    u32 opp;
    u32 aiAddr;
    u32 coll;
    u8 v;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    opp = (u32)(ew_r8(ewram, actorAddr + 0x16u) ^ 1u);
    aiAddr = 0x02035B20u + opp * 0xC0u;
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(aiAddr, 0x14u, 1u) || !ew_ok(coll, 0x3Cu, 2u)) {
        return;
    }
    v = (u8)((u32)ew_r8(ewram, aiAddr + 0x13u) + (u32)ew_r16(ewram, coll + 0x3Au));
    ew_w8(ewram, aiAddr + 0x13u, v);
}

/* 0x080132E6 (RS == BM): breaks Holy panel (9 -> 2) under dark-karma actor (karma <= 499, naviByte+0x26 != 2). */
u32 RomGbaBattleCheckHolyPanelBreak(u8 *ewram, u32 actorAddr,
                                    RomGbaBattleSetPanelTypeFn setPanelFn, void *ctx)
{
    u8 side;
    u32 naviAddr;
    u8 col, row;
    u32 pAddr;
    u32 karmaAddr;
    s32 karma;

    if (!ewram || !ew_ok(actorAddr, 0x17u, 1u)) {
        return 0u;
    }
    side = ew_r8(ewram, actorAddr + 0x16u);
    naviAddr = 0x0203BEC0u + (u32)side * 0x40u;
    if (!ew_ok(naviAddr, 0x27u, 1u) || ew_r8(ewram, naviAddr + 0x26u) == 2u) {
        return 0u;
    }
    col = ew_r8(ewram, actorAddr + 0x12u);
    row = ew_r8(ewram, actorAddr + 0x13u);
    if (col < 1u || col > 6u || row < 1u || row > 3u) {
        return 0u;
    }
    pAddr = 0x0203AC70u + (((u32)row << 3) + (u32)col) * 0x20u;
    if (!ew_ok(pAddr, 1u, 1u) || ew_r8(ewram, pAddr) != 9u) {
        return 0u;
    }
    /* 0x0800F5A6: karma at 0x0203BEC0 + side*0x40 + 0x02 (u16) */
    karmaAddr = 0x0203BEC0u + (u32)side * 0x40u + 2u;
    karma = ew_ok(karmaAddr, 2u, 2u) ? (s32)ew_r16(ewram, karmaAddr) : 0;
    if (karma > 0x1F3) {
        return 0u;
    }
    if (setPanelFn) {
        setPanelFn(col, row, 2u, ctx);
    } else {
        ew_w8(ewram, pAddr, 2u);
    }
    return 1u;
}

/* 0x0801335A (RS == BM): triggers ice-panel slide direction bits in [coll+0x0D] when landing on Ice panel (7). */
u32 RomGbaBattleCheckIcePanelSlide(u8 *ewram, u32 actorAddr)
{
    static const u8 kSlideTbl[2][6] = {
        { 0x00u, 0x40u, 0x80u, 0x20u, 0x10u, 0x00u },
        { 0x40u, 0x80u, 0x10u, 0x20u, 0x00u, 0x00u }
    };
    u32 coll;
    u32 st;
    u8 col, row, side, dir, bits;
    u32 pAddr;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return 0u;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return 0u;
    }
    if ((RomStatusGetBits(ewram, actorAddr) & 0x00080000u) == 0u) {
        return 0u;
    }
    RomStatusClearBits(ewram, actorAddr, 0x00080000u);
    col = ew_r8(ewram, coll + 8u);
    row = ew_r8(ewram, coll + 9u);
    if (col < 1u || col > 6u || row < 1u || row > 3u) {
        return 0u;
    }
    pAddr = 0x0203AC70u + (((u32)row << 3) + (u32)col) * 0x20u;
    if (!ew_ok(pAddr, 1u, 1u) || ew_r8(ewram, pAddr) != 7u) {
        return 0u;
    }
    if (ew_r8(ewram, coll + 2u) == 2u) { /* Aqua immune */
        return 0u;
    }
    st = RomStatusGetBits(ewram, actorAddr);
    if ((st & 0x24u) != 0u || (st & 0x02000000u) == 0u) {
        return 0u;
    }
    side = ew_r8(ewram, actorAddr + 0x16u);
    dir = ew_r8(ewram, coll + 0x0Au);
    /* asm computes side*5 + dir into dat_080133B4 (12-byte table) */
    {
        u32 idx = (u32)side * 5u + (u32)dir;
        bits = (idx < 12u) ? kSlideTbl[idx / 6u][idx % 6u] : 0u;
    }
    ew_w8(ewram, coll + 0x0Du, (u8)(ew_r8(ewram, coll + 0x0Du) | bits));
    return 1u;
}

/* 0x08010C38 (RS == BM, 122 lines): MegaMan time-stop step — checks counter-dim chip interrupt
 * (mode >= 0x46, AI req 0x800, dim-chip counter eligible), invokes chip routine via callback,
 * then runs time-stop hit-jitter (identical to 0x080104DC). */
void RomGbaBattleMegaManTimeStopStep(u8 *ewram, u32 slAddr, u32 actorAddr,
                                     const struct RomGbaMegaManTimeStopCbs *cbs, void *ctx)
{
    u32 bs;
    u8 mode;
    u32 side;
    u32 aux;

    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) {
        return;
    }
    bs = cprep22_battle_state(ewram, slAddr);
    mode = ew_ok(bs, 0x10u, 1u) ? ew_r8(ewram, bs + 0x0Fu) : 0u;
    side = (u32)ew_r8(ewram, actorAddr + 0x16u);
    aux = ew_r32(ewram, actorAddr + 0x58u);

    /* 0x0800BFD0 (read) & 0x0800BFC0 (clear): [[actor+0x58] + 0x44] bit 0x800 */
    if ((s32)(u32)mode >= 0x46 && ew_ok(aux, 0x48u, 4u) && (ew_r32(ewram, aux + 0x44u) & 0x800u) != 0u) {
        if (RomGbaBattleCanCounterDimChip(ewram, actorAddr) != 0u) {
            u32 handAddr = 0x02035CB0u + side * 0x50u;
            u32 cur = ew_ok(handAddr, 1u, 1u) ? (u32)ew_r8(ewram, handAddr) : 0u;
            u16 chipId = ew_ok(handAddr + 2u + (cur << 1), 2u, 2u)
                             ? ew_r16(ewram, handAddr + 2u + (cur << 1))
                             : 0xFFFFu;
            if (chipId != 0xFFFFu && cbs && cbs->canFireDimChipFn &&
                cbs->canFireDimChipFn(chipId, actorAddr, ctx) != 0u) {
                u32 chipObj = cbs->runDimChipRoutineFn ? cbs->runDimChipRoutineFn(chipId, actorAddr, ctx) : 0u;
                RomGbaBattleRegisterDimChipObj(ewram, actorAddr, side, 0u, chipObj);
                RomGbaBattleSpawnCounterChipFx(side, cbs->spawnEffectFn, ctx);
                if (cbs->afterDimChipB7ACFn) {
                    cbs->afterDimChipB7ACFn(actorAddr, ctx);
                }
            }
        }
        ew_w32(ewram, aux + 0x44u, ew_r32(ewram, aux + 0x44u) & ~0x800u);
    }

    RomGbaBattleActorTimeStopJitterOnly(ewram, actorAddr);
}

/* 0x08013A48 (RS == BM, 227 lines, BattleMegaManApplyHit): MegaMan's main per-frame hit-apply & runner.
 * Returns 0 if stateTable[state] ran, 3 if 0x08010C38 time-stop step ran instead. */
u32 RomGbaBattleMegaManApplyHit(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                                const struct RomGbaMegaManApplyHitCbs *cbs,
                                u8 *outTimedFxMask, void *ctx)
{
    u32 coll;
    u32 aux;
    u32 dmg;
    u32 markDead = 0u;
    u32 skipToPost = 0u;
    RomStatusPlaySfxFn sfxFn = cbs ? cbs->runner.sfxFn : 0;

    if (outTimedFxMask) {
        *outTimedFxMask = 0u;
    }
    if (!ewram || !ew_ok(actorAddr, 0x60u, 4u)) {
        return 0u;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    aux  = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(coll, 0x80u, 4u) || !ew_ok(aux, 0x78u, 4u)) {
        return 0u;
    }

    /* 1. Weakness VFX & Counter-hit banner */
    RomStatusSpawnAilmentVfx(ewram, actorAddr, cbs ? cbs->runner.ailmentVfxFn : 0, ctx);
    RomStatusCheckCounterHit(ewram, actorAddr, cbs ? cbs->runner.counterBannerFn : 0, sfxFn, ctx);

    /* 2. Pending hit damage ([coll+0x28]) with UnderShirt (status 0x40000) clamp */
    dmg = (u32)ew_r16(ewram, coll + 0x28u);
    if (dmg != 0u) {
        u16 curHp;
        u16 rem;
        RomGbaBattleAddSideDamageTaken(ewram, actorAddr, dmg);
        curHp = ew_r16(ewram, actorAddr + 0x24u);
        if (curHp != 1u && (RomStatusGetBits(ewram, actorAddr) & 0x00040000u) != 0u && (s32)curHp <= (s32)dmg) {
            dmg = (u32)curHp - 1u;
        }
        rem = cprep22_actor_sub_hp(ewram, actorAddr, dmg);
        if (rem == 0u) {
            markDead = 1u;
        } else {
            u32 naviAddr = 0x0203BEC0u + (u32)ew_r8(ewram, actorAddr + 0x16u) * 0x40u;
            u8 sfxByte = ew_ok(naviAddr, 0x27u, 1u) ? ew_r8(ewram, naviAddr + 0x26u) : 0u;
            cprep22_sprite_set_pal_max(ewram, actorAddr);
            if (sfxFn) {
                sfxFn((sfxByte == 1u) ? 0x6Du : 0x6Bu, ctx);
            }
            RomGbaBattleRecordHitPanelPos(ewram, actorAddr);
        }
    }
    if (!markDead) {
        u16 dot = ew_r16(ewram, coll + 0x34u);
        cprep22_actor_sub_hp(ewram, actorAddr, (u32)dot);
        if (ew_r16(ewram, actorAddr + 0x24u) == 0u) {
            markDead = 1u;
        }
    }
    if (markDead) {
        if (cbs && cbs->checkDarkSoulAutoFn && cbs->checkDarkSoulAutoFn(actorAddr, ctx) != 0u) {
            /* 0x0800BFB6: sets [[actor+0x58] + 0x44] |= 0x1000 */
            ew_w32(ewram, aux + 0x44u, ew_r32(ewram, aux + 0x44u) | 0x1000u);
            ew_w16(ewram, actorAddr + 0x24u, 1u);
        } else {
            RomStatusSetAilmentBits(ewram, actorAddr, 1u);
        }
    }

    /* 3. Hit mood delta */
    RomStatusApplyMoodDamage(ewram, slAddr,
                             cbs ? cbs->runner.flagsBaseAddr : 0u,
                             actorAddr,
                             cbs ? cbs->runner.moodHitFn : 0,
                             cbs ? cbs->runner.moodDmgFn : 0,
                             ctx);

    /* 4. Death / transform / time-stop gate */
    if ((RomStatusGetBits(ewram, actorAddr) & 0x100u) != 0u) {
        skipToPost = 1u;
    } else if ((RomStatusGetAilmentBits(ewram, actorAddr) & 1u) != 0u) {
        RomStatusClearAilmentBits(ewram, actorAddr, 1u);
        RomStatusSetBits(ewram, actorAddr, 0x100u);
        ew_w8(ewram, actorAddr + 9u, 2u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        ew_w16(ewram, aux + 0x70u, 0u);
        skipToPost = 1u;
    } else if ((RomStatusGetBits(ewram, actorAddr) & 0x00010000u) != 0u) {
        if (cbs && cbs->runner.runStateFn) {
            cbs->runner.runStateFn(stateTableAddr, ew_r8(ewram, actorAddr + 9u), actorAddr, ctx);
        }
        return 0u;
    } else if (cprep22_time_stop(ewram, slAddr) != 0u) {
        skipToPost = 1u;
    }

    /* 5. Active frame */
    if (!skipToPost) {
        ew_w8(ewram, actorAddr + 0x18u, 0u);
        if (RomGbaBattleCheckSoulUniteReq(ewram, actorAddr) != 0u) {
            ew_w8(ewram, aux + 0x75u, 2u);
            ew_w8(ewram, actorAddr + 9u, 0x0Du);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            ew_w16(ewram, aux + 0x70u, 0u);
            if (cbs && cbs->runner.runStateFn) {
                cbs->runner.runStateFn(stateTableAddr, ew_r8(ewram, actorAddr + 9u), actorAddr, ctx);
            }
            return 0u;
        }
        if (RomStatusStepShadowTimer(ewram, actorAddr) != 0u && sfxFn) {
            sfxFn(0xB0u, ctx);
        }
        if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x10u) != 0u) {
            RomStatusClearAilmentBits(ewram, actorAddr, 0x10u);
            RomGbaBattleActorKnockbackDispatch(ewram, actorAddr,
                                               cbs ? cbs->runner.knockbackDispatchFn : 0, ctx);
        } else if ((RomStatusGetBits(ewram, actorAddr) & 0x1000u) != 0u) {
            RomGbaBattleActorKnockbackDispatch(ewram, actorAddr,
                                               cbs ? cbs->runner.knockbackDispatchFn : 0, ctx);
        } else {
            ew_w8(ewram, actorAddr + 0x1Fu, 0u);
        }

        if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x100u) != 0u) {
            RomStatusClearAilmentBits(ewram, actorAddr, 0x100u);
            if (ew_r32(ewram, actorAddr + 0x5Cu) == 0u) {
                ew_w32(ewram, actorAddr + 0x5Cu, ew_r32(ewram, actorAddr + 8u));
            }
            if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x8000u) == 0u) {
                RomStatusClearStunAilment(ewram, actorAddr);
            }
            RomStatusClearAilmentBits(ewram, actorAddr, 0x8000u);
            ew_w8(ewram, actorAddr + 9u, 5u);
            ew_w8(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, actorAddr + 0x0Du, 0u);
        } else if ((RomStatusGetBits(ewram, actorAddr) & 0x00100000u) != 0u) {
            ew_w8(ewram, actorAddr + 9u, 5u);
        } else {
            ew_w8(ewram, actorAddr + 0x0Du, 0u);
            if ((RomStatusGetAilmentBits(ewram, actorAddr) & 4u) != 0u) {
                RomStatusClearAilmentBits(ewram, actorAddr, 4u);
                if ((RomStatusGetAilmentBits(ewram, actorAddr) & 0x8000u) == 0u) {
                    RomStatusClearStunAilment(ewram, actorAddr);
                }
                RomStatusClearAilmentBits(ewram, actorAddr, 0x8000u);
                ew_w8(ewram, actorAddr + 9u, 3u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                ew_w16(ewram, aux + 0x70u, 0u);
            }
            RomStatusStepAllTimed(ewram, actorAddr, outTimedFxMask);
            cprep24_invisible_step(ewram, actorAddr, sfxFn, ctx);
            if (cbs && cbs->stepAngerModeFn) {
                cbs->stepAngerModeFn(actorAddr, ctx);
            }
        }
    }

    /* 6. Post-step flashes, aura & hide */
    cprep22_sprite_clear_flash(ewram, actorAddr);
    RomStatusClearAilmentBits(ewram, actorAddr, 0x8000u);
    RomGbaBattleAngerRedFlashStep(ewram, actorAddr);
    RomGbaBattleActorPoisonFlashStep(ewram, slAddr, actorAddr);
    RomGbaBattleActorStunFlashStep(ewram, slAddr, actorAddr);
    RomGbaBattleActorUpdateVisAndBlind(ewram, slAddr, actorAddr,
                                       cbs ? cbs->runner.blindClearFn : 0,
                                       cbs ? cbs->runner.blindSetFn : 0,
                                       ctx);
    RomGbaBattleActorCounterFlashStep(ewram, slAddr, actorAddr);
    RomGbaBattleDarkSoulBlueFlashStep(ewram, slAddr, actorAddr);
    RomGbaBattleEnsureAttackAuraFx(ewram, actorAddr, cbs ? cbs->spawnAttackAuraFn : 0, ctx);
    RomGbaBattleHideStep(ewram, actorAddr, cbs ? cbs->runner.spawnObj4Fn : 0, ctx);

    /* 7. Dispatch stateTable[state] or time-stop step 0x08010C38 */
    if ((RomStatusGetBits(ewram, actorAddr) & 0x100u) != 0u ||
        cprep22_time_stop(ewram, slAddr) == 0u) {
        if (cbs && cbs->runner.runStateFn) {
            cbs->runner.runStateFn(stateTableAddr, ew_r8(ewram, actorAddr + 9u), actorAddr, ctx);
        }
        return 0u;
    }
    RomGbaBattleMegaManTimeStopStep(ewram, slAddr, actorAddr, cbs ? &cbs->timeStop : 0, ctx);
    return 3u;
}

/* 0x080135A8 (RS == BM, 77 lines, BN4_NAVI_PRESTEP): Navi pre-frame collision, panel & status prep. */
void RomGbaBattleNaviPrestep(u8 *ewram, u32 slAddr, u32 actorAddr,
                             const struct RomGbaNaviPrestepCbs *cbs, void *ctx)
{
    u32 bs;
    u32 coll;
    u8 hitFlags0D;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    bs = cprep22_battle_state(ewram, slAddr);
    if (!ew_ok(bs, 0x34u, 2u) || (ew_r16(ewram, bs + 0x32u) & 1u) == 0u) {
        return;
    }
    /* 0x08002E44: SpriteObj_ClearPaletteBank */
    {
        u32 sp = actorAddr + ((u32)ew_r8(ewram, actorAddr + 2u) & 0xF0u);
        if (ew_ok(sp, 0x16u, 1u)) {
            ew_w8(ewram, sp + 0x15u, (u8)(ew_r8(ewram, sp + 0x15u) & 0x0Fu));
        }
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll, 0x6Cu, 4u)) {
        return;
    }
    if (cbs && cbs->collScan129FCFn) {
        cbs->collScan129FCFn(actorAddr, ctx);
    }
    if (cprep24_battle_not_active(ewram, slAddr) != 0u) {
        return;
    }
    if ((RomStatusGetBits(ewram, actorAddr) & 0x100u) != 0u) {
        return;
    }
    if (cbs && cbs->panelDamage1309EFn) { cbs->panelDamage1309EFn(actorAddr, ctx); }
    if (cbs && cbs->barrierStep12DF8Fn) { cbs->barrierStep12DF8Fn(actorAddr, ctx); }
    if (cbs && cbs->poisonGrass12FF2Fn) { cbs->poisonGrass12FF2Fn(actorAddr, ctx); }
    RomGbaBattleCheckHolyPanelBreak(ewram, actorAddr, cbs ? cbs->setPanelTypeFn : 0, ctx);
    RomGbaBattleCheckIcePanelSlide(ewram, actorAddr);

    hitFlags0D = ew_r8(ewram, coll + 0x0Du);
    if ((RomStatusGetBits(ewram, actorAddr) & 0x00020000u) == 0u && (hitFlags0D & 1u) != 0u) {
        RomStatusSetAilmentBits(ewram, actorAddr, 4u);
    }
    if ((hitFlags0D & 2u) != 0u) {
        RomStatusSetAilmentBits(ewram, actorAddr, 2u);
    }
    if ((hitFlags0D & 0xFCu) != 0u) {
        if ((hitFlags0D & 1u) != 0u) {
            RomStatusSetAilmentBits(ewram, actorAddr, 0x100u);
            RomStatusClearAilmentBits(ewram, actorAddr, 4u);
        } else if ((RomStatusGetBits(ewram, actorAddr) & 0x00100040u) == 0u) {
            RomStatusSetAilmentBits(ewram, actorAddr, 0x10u);
        }
    }

    /* 0x0800B08E: counter-hit stun setup ([coll+0x54]&0x40 -> +0x0F=0x12, ailment|=0x8000, &=~6) */
    if ((ew_r32(ewram, coll + 0x54u) & 0x40u) != 0u) {
        ew_w8(ewram, coll + 0x0Fu, 0x12u);
        RomStatusSetAilmentBits(ewram, actorAddr, 0x8000u);
        RomStatusClearAilmentBits(ewram, actorAddr, 6u);
    }

    RomStatusApplyPendingAilment(ewram, actorAddr);
    RomStatusCheckHitStop(ewram, actorAddr);
    RomGbaBattleAccumOppHits3A(ewram, actorAddr);
    if (cbs && cbs->sumDamageAC3AFn) { cbs->sumDamageAC3AFn(actorAddr, ctx); }
    RomStatusDecFlinchTimer(ewram, actorAddr);
    /* 0x0800C110: BN4_INVISIBLE_HIT ([coll+0x54]&0x8000? clears +0x1A if [coll+0x54]&mask) */
    if (cbs && cbs->invisHitC110Fn) { cbs->invisHitC110Fn(actorAddr, ctx); }
    RomStatusCancelShadowOnHit(ewram, actorAddr);
    RomGbaBattleCheckGuardHitFx(ewram, actorAddr,
                                cbs ? cbs->sfxFn : 0,
                                cbs ? cbs->spawnGuardVfxFn : 0,
                                ctx);
}

/* ============================================================================
 * cprep30: Virus Appear Engine, Summoned Appear, Enemy Record & Battle Spawn
 *   0x0800FCDE  (RS == BM)       RomGbaBattleAppearAltDispatch
 *   0x0800FE00  (RS == BM)       RomGbaBattleAppearDispatch         (BN4_APPEAR)
 *   0x0800FE20  (RS == BM)       RomGbaBattleAppearPlainWait
 *   0x0800FE92  (RS == BM)       RomGbaBattleAppearPlainFadeIn
 *   0x0800FED6  (RS == BM)       RomGbaBattleAppearPlainDone
 *   0x0800FF26  (RS == BM)       RomGbaBattleAppearWarpDispatch
 *   0x0800FF44  (RS == BM)       RomGbaBattleAppearWarpInit
 *   0x0801002A  (RS == BM)       RomGbaBattleSummonedAppearDispatch (BN4_SUMMONED_APPEAR)
 *   0x080100C0  (RS == BM)       RomGbaBattleSummonedAppearFlashOut
 *   0x0801010E  (RS == BM)       RomGbaBattleSummonedAppearDone
 *   0x0801013A  (RS == BM)       RomGbaBattleActorState1Idle
 *   0x08011878  (RS == BM)       RomGbaBattleEnemyRecordAddr        (BN4_ENEMY_RECORD)
 *   0x080067B4  (RS == BM)       RomGbaBattleSpawnEnemy             (BattleSpawnEnemy)
 *   0x080F00F4  (BM 0x080F0100)  RomGbaBattleSummonEnemy            (BN4_SPAWN_ENEMY)
 * ============================================================================ */

/* 0x0800FCDE (RS == BM): alt appear dispatcher via [actor+0x0A] into dat_0800FCF0 (3 entries). */
u32 RomGbaBattleAppearAltDispatch(const u8 *ewram, u32 actorAddr,
                                  RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[3] = { 0x0800FCFCu, 0x0800FD80u, 0x0800FDB0u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x0800FE00 (RS == BM, BN4_APPEAR): plain appear dispatcher via [actor+0x0A] into dat_0800FE14 (3 entries). */
u32 RomGbaBattleAppearDispatch(const u8 *ewram, u32 actorAddr,
                               RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[3] = { 0x0800FE20u, 0x0800FE92u, 0x0800FED6u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x0800FE20 (RS == BM): plain appear sub-state 0 (queue push/wait -> SFX 0xB0, sub-state 4). */
void RomGbaBattleAppearPlainWait(u8 *ewram, u32 slAddr, u32 actorAddr,
                                 u32 introFlags19C0, u32 isQueueHead7F04,
                                 RomGbaBattleActorCbFn queuePush7F1CFn,
                                 RomStatusPlaySfxFn sfxFn,
                                 RomGbaBattleSpriteAlphaFn setAlpha2CE6Fn,
                                 void *ctx)
{
    u32 bs;
    u8 mode;

    if (!ewram || !ew_ok(actorAddr, 0x24u, 2u)) {
        return;
    }
    bs = cprep22_battle_state(ewram, slAddr);
    mode = ew_ok(bs, 0x10u, 1u) ? ew_r8(ewram, bs + 0x0Fu) : 0u;

    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        if (mode != 0x44u && ew_ok(bs, 0x0Eu, 1u)) {
            if ((u32)(ew_r8(ewram, actorAddr + 0x16u) ^ ew_r8(ewram, bs + 0x0Du)) == 0u) {
                ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) | 2u));
                ew_w16(ewram, actorAddr + 0x0Au, 8u);
                return;
            }
            if (queuePush7F1CFn) {
                queuePush7F1CFn(actorAddr, ctx);
            }
        }
        ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) & (u8)(~2u)));
        return;
    }

    if ((introFlags19C0 & 1u) != 0u && (mode == 0x44u || isQueueHead7F04 != 0u)) {
        if (sfxFn) {
            sfxFn(0xB0u, ctx);
        }
        ew_w16(ewram, actorAddr + 0x20u, 2u);
        ew_w16(ewram, actorAddr + 0x22u, 0x10u);
        if (setAlpha2CE6Fn) {
            setAlpha2CE6Fn(actorAddr, 0u, ctx);
        }
        ew_w8(ewram, actorAddr + 0x0Au, 4u);
        return;
    }
    ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) & (u8)(~2u)));
}

/* 0x0800FE92 (RS == BM): plain appear sub-state 4 (16-step alpha fade-in -> queue pop -> sub-state 8). */
void RomGbaBattleAppearPlainFadeIn(u8 *ewram, u32 actorAddr,
                                   RomGbaBattleSpriteAlphaFn setMosaic2F48Fn,
                                   RomGbaBattleSpriteAlphaFn setAlpha2CE6Fn,
                                   RomGbaBattleActorCbFn finishBlendFn,
                                   void *ctx)
{
    u16 t;
    u16 step;

    if (!ewram || !ew_ok(actorAddr, 0x24u, 2u)) {
        return;
    }
    t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, t);
    if (t != 0u) {
        return;
    }
    ew_w16(ewram, actorAddr + 0x20u, 2u);
    step = (u16)(ew_r16(ewram, actorAddr + 0x22u) - 1u);
    ew_w16(ewram, actorAddr + 0x22u, step);
    if (step != 0u) {
        if (setMosaic2F48Fn) {
            setMosaic2F48Fn(actorAddr, (u32)step, ctx);
        }
        if (setAlpha2CE6Fn) {
            setAlpha2CE6Fn(actorAddr, (u32)(0x10u - step), ctx);
        }
        ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) | 2u));
        return;
    }
    if (finishBlendFn) {
        finishBlendFn(actorAddr, ctx);
    }
    ew_w16(ewram, actorAddr + 0x0Au, 8u);
}

/* 0x0800FED6 (RS == BM): plain appear sub-state 8 (waits for introFlags&2, registers HP bar -> state 1). */
void RomGbaBattleAppearPlainDone(u8 *ewram, u32 slAddr, u32 actorAddr,
                                 u32 introFlags19C0,
                                 RomGbaBattleHpBarRegFn regHpBar15ABCFn, void *ctx)
{
    u32 bs;
    u8 mode;
    u32 doReg = 0u;

    if (!ewram || !ew_ok(actorAddr, 0x17u, 1u) || (introFlags19C0 & 2u) == 0u) {
        return;
    }
    bs = cprep22_battle_state(ewram, slAddr);
    mode = ew_ok(bs, 0x10u, 1u) ? ew_r8(ewram, bs + 0x0Fu) : 0u;
    if (mode == 0x44u) {
        doReg = 1u;
    } else if (ew_ok(bs, 0x0Eu, 1u) && (u32)(ew_r8(ewram, actorAddr + 0x16u) ^ ew_r8(ewram, bs + 0x0Du)) != 0u) {
        if ((s32)(u32)mode < 0x46) {
            doReg = 1u;
        } else if (ew_ok(0x0203BEC0u + 0x2Au, 1u, 1u) && ew_ok(0x0203BF00u + 0x2Au, 1u, 1u) &&
                   ew_r8(ewram, 0x0203BEC0u + 0x2Au) != 0u && ew_r8(ewram, 0x0203BF00u + 0x2Au) != 0u) {
            doReg = 1u;
        }
    }
    if (doReg != 0u && regHpBar15ABCFn) {
        regHpBar15ABCFn(actorAddr, 0u, 0u, ctx);
    }
    ew_w8(ewram, actorAddr + 9u, 1u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* 0x0800FF26 (RS == BM): warp appear dispatcher via [actor+0x0A] into dat_0800FF38 (3 entries). */
u32 RomGbaBattleAppearWarpDispatch(const u8 *ewram, u32 actorAddr,
                                   RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[3] = { 0x0800FF44u, 0x0800FF9Cu, 0x0800FFF0u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x0800FF44 (RS == BM): warp appear sub-state 0 (reserves panel, deactivates coll, white flash, FX kind 7). */
void RomGbaBattleAppearWarpInit(u8 *ewram, u32 actorAddr,
                                RomStatusPlaySfxFn sfxFn,
                                RomGbaBattleSpawnEffectFn spawnEffectFn,
                                void *ctx)
{
    u8 col, row;
    u32 coll;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) & (u8)(~2u)));
    col = ew_r8(ewram, actorAddr + 0x12u);
    row = ew_r8(ewram, actorAddr + 0x13u);
    ew_w8(ewram, actorAddr + 0x14u, col);
    ew_w8(ewram, actorAddr + 0x15u, row);
    cprep27_reserve_panel(ewram, actorAddr, col, row);
    RomStatusCollDeactivate(ewram, actorAddr);
    ew_w8(ewram, actorAddr + 0x0Bu, 4u);
    if (sfxFn) {
        sfxFn(0xB0u, ctx);
    }
    ew_w16(ewram, actorAddr + 0x20u, 0x14u);
    ew_w16(ewram, actorAddr + 0x22u, 0x1Eu);
    cprep24_sprite_set_flash(ewram, actorAddr, 0x7FFFu);
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll, 0x1Cu, 2u)) {
        ew_w16(ewram, coll + 0x18u, 0xFFFFu); /* 0x0800B018(0xFFFF) */
    }
    if (spawnEffectFn) {
        spawnEffectFn(ew_r32(ewram, actorAddr + 0x34u),
                      ew_r32(ewram, actorAddr + 0x38u),
                      ew_r32(ewram, actorAddr + 0x3Cu),
                      7u, ctx);
    }
    ew_w8(ewram, actorAddr + 0x0Au, 4u);
}

/* 0x0801002A (RS == BM, BN4_SUMMONED_APPEAR): summoned appear dispatcher via [actor+0x0A] (3 entries). */
u32 RomGbaBattleSummonedAppearDispatch(const u8 *ewram, u32 actorAddr,
                                       RomGbaBattleDispatchFn dispatchFn, void *ctx)
{
    static const u32 kTable[3] = { 0x08010048u, 0x080100C0u, 0x0801010Eu };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080100C0 (RS == BM): summoned appear sub-state 4 (30f white flash fade-out + sparkle FX 0x2E). */
void RomGbaBattleSummonedAppearFlashOut(u8 *ewram, u32 actorAddr,
                                        RomGbaBattleSpawnEffectFn spawnEffectFn, void *ctx)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x40u, 4u)) {
        return;
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x22u) - 1u);
    ew_w16(ewram, actorAddr + 0x22u, rem);
    if (rem == 0u) {
        cprep22_sprite_clear_flash(ewram, actorAddr);
        ew_w16(ewram, actorAddr + 0x0Au, 8u);
        return;
    }
    if ((rem & 2u) != 0u) {
        u32 r = cprep22_get_rng(ewram) & 0x7FFFFFFFu;
        u32 kind = ((r & 3u) << 8) + 0x2Eu;
        u32 x = ew_r32(ewram, actorAddr + 0x34u);
        u32 y = ew_r32(ewram, actorAddr + 0x38u);
        u32 z = ew_r32(ewram, actorAddr + 0x3Cu);
        u32 r2 = cprep22_get_rng(ewram);
        x += ((r2 & 7u) - 3u) << 16;
        z += (((r2 >> 16) & 7u) - 3u) << 16;
        if (spawnEffectFn) {
            spawnEffectFn(x, y, z, kind, ctx);
        }
    }
    {
        u16 col15 = (u16)(((u32)rem << 10) + ((u32)rem << 5) + (u32)rem);
        cprep24_sprite_set_flash(ewram, actorAddr, col15);
    }
    ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) | 2u));
}

/* 0x0801010E (RS == BM): summoned appear sub-state 8 (registers HP bar, clears guard -> state 1). */
void RomGbaBattleSummonedAppearDone(u8 *ewram, u32 slAddr, u32 actorAddr,
                                    RomGbaBattleHpBarRegFn regHpBar15ABCFn, void *ctx)
{
    u32 bs;
    u8 mode;
    u32 coll;

    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    bs = cprep22_battle_state(ewram, slAddr);
    mode = ew_ok(bs, 0x10u, 1u) ? ew_r8(ewram, bs + 0x0Fu) : 0u;
    if (mode == 0x44u ||
        (ew_ok(bs, 0x0Eu, 1u) && (u32)(ew_r8(ewram, actorAddr + 0x16u) ^ ew_r8(ewram, bs + 0x0Du)) != 0u)) {
        if (regHpBar15ABCFn) {
            regHpBar15ABCFn(actorAddr, 0u, 1u, ctx);
        }
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll, 0x1Cu, 2u)) {
        ew_w16(ewram, coll + 0x18u, 0u); /* 0x0800B026 */
    }
    ew_w8(ewram, actorAddr + 9u, 1u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* 0x0801013A (RS == BM): Generic actor State 1 (Idle): clears bit 4 of [actor+0], sets state 6, sub-state 0. */
void RomGbaBattleActorState1Idle(u8 *ewram, u32 actorAddr)
{
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 2u)) {
        return;
    }
    ew_w8(ewram, actorAddr, (u8)(ew_r8(ewram, actorAddr) & (u8)(~4u)));
    ew_w8(ewram, actorAddr + 9u, 6u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* 0x08011878 (RS == BM, BN4_ENEMY_RECORD): returns ROM address of 12-byte enemy stat record. */
u32 RomGbaBattleEnemyRecordAddr(u32 enemyStatsTableAddr, u32 enemyId)
{
    return enemyStatsTableAddr + enemyId * 12u;
}

/* 0x080067B4 (RS == BM, BattleSpawnEnemy): spawns battle enemy from 4-byte encounter entry [specAddr]
 * and 12-byte ROM enemy stats table at enemyStatsTableAddr (0x08011888). Returns spawned actor addr or 0. */
u32 RomGbaBattleSpawnEnemy(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 battleStateAddr, u32 specAddr,
                           u32 enemyStatsTableAddr,
                           RomGbaBattleIdRaiseFn idRaiseB036Fn,
                           RomGbaBattleSpawnObj1Fn spawnObj1Fn,
                           void *ctx)
{
    u32 enemyId;
    u32 recOff;
    u16 hpElem;
    u16 hp;
    u8 elem;
    u8 objType;
    u8 subParam;
    u16 atk;
    u8 col, row, sideSpec;
    u32 wx, wy;
    u32 act;

    if (!ewram || !rom || !spawnObj1Fn || !ew_ok(battleStateAddr, 0x68u, 4u) || !ew_ok(specAddr, 4u, 1u)) {
        return 0u;
    }
    enemyId = (u32)ew_r8(ewram, specAddr);
    if (idRaiseB036Fn) {
        enemyId = idRaiseB036Fn(enemyId, ctx);
    }
    recOff = RomGbaBattleEnemyRecordAddr(enemyStatsTableAddr, enemyId) - 0x08000000u;
    if (enemyStatsTableAddr < 0x08000000u || recOff + 12u > romSize) {
        return 0u;
    }
    hpElem   = (u16)((u32)rom[recOff] | ((u32)rom[recOff + 1u] << 8));
    hp       = (u16)(hpElem & 0x0FFFu);
    elem     = (u8)(hpElem >> 12);
    objType  = rom[recOff + 2u];
    subParam = rom[recOff + 5u];
    atk      = (u16)((u32)rom[recOff + 10u] | ((u32)rom[recOff + 11u] << 8));

    col = ew_r8(ewram, specAddr + 1u);
    row = ew_r8(ewram, specAddr + 2u);
    wx = (u32)((s32)(s8)col * 0x28) * 0x10000u + 0xFF740000u;
    wy = (u32)((s32)(s8)row * 0x18) * 0x10000u + 0xFFEC0000u;

    act = spawnObj1Fn(objType, wx, wy, 0u, (u32)subParam, ctx);
    if (act == 0u || !ew_ok(act, 0x30u, 4u)) {
        return 0u;
    }
    ew_w8(ewram, act, (u8)(ew_r8(ewram, act) | 4u));
    ew_w8(ewram, act + 0x0Fu, (u8)enemyId);
    {
        u8 idx7 = ew_r8(ewram, battleStateAddr + 7u);
        if (ew_ok(battleStateAddr, 0x60u + (u32)idx7, 1u)) {
            ew_w8(ewram, battleStateAddr + 0x60u + (u32)idx7, (u8)enemyId);
        }
        ew_w8(ewram, battleStateAddr + 7u, (u8)(idx7 + 1u));
    }
    {
        u8 idx9 = ew_r8(ewram, battleStateAddr + 9u);
        ew_w8(ewram, act + 0x0Eu, idx9);
        ew_w8(ewram, battleStateAddr + 9u, (u8)(idx9 + 1u));
    }
    ew_w16(ewram, act + 0x24u, hp);
    ew_w16(ewram, act + 0x26u, hp);
    ew_w8(ewram, act + 0x17u, elem);
    ew_w16(ewram, act + 0x2Cu, atk);
    ew_w16(ewram, act + 0x2Eu, 0x0Au);
    ew_w8(ewram, act + 0x12u, col);
    ew_w8(ewram, act + 0x13u, row);
    ew_w8(ewram, act + 0x14u, col);
    ew_w8(ewram, act + 0x15u, row);
    ew_w16(ewram, act + 0x2Au, 0xFFFFu);

    sideSpec = ew_r8(ewram, specAddr + 3u);
    if (sideSpec == 8u) {
        ew_w8(ewram, act + 0x16u, 0u);
        ew_w8(ewram, battleStateAddr + 4u, (u8)(ew_r8(ewram, battleStateAddr + 4u) + 1u));
        ew_w32(ewram, battleStateAddr + 0x44u, act);
    } else {
        u8 cnt = ew_r8(ewram, battleStateAddr + 5u);
        ew_w8(ewram, act + 0x16u, 1u);
        ew_w8(ewram, battleStateAddr + 5u, (u8)(cnt + 1u));
        if (ew_ok(battleStateAddr, 0x48u + ((u32)cnt << 2) + 4u, 4u)) {
            ew_w32(ewram, battleStateAddr + 0x48u + ((u32)cnt << 2), act);
        }
    }
    return act;
}

/* 0x080F00F4 (BM 0x080F0100, BN4_SPAWN_ENEMY): summons an enemy onto a random free panel.
 * Returns spawned actor addr or 0 if no free panels / spawn failed. */
u32 RomGbaBattleSummonEnemy(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 slAddr, u32 summonerAddr, u32 enemyId,
                            u32 enemyStatsTableAddr,
                            RomGbaBattleFreePanelsFn freePanelsFn,
                            RomGbaBattleSpawnObj1Fn spawnObj1Fn,
                            RomStatusPlaySfxFn sfxFn,
                            void *ctx)
{
    u8 panels[18];
    u32 count;
    u32 pick;
    u8 packed, col, row;
    u32 recOff;
    u16 hpElem, hp, atk;
    u8 elem, objType, subParam;
    u32 wx, wy, act, bs;

    if (!ewram || !rom || !freePanelsFn || !spawnObj1Fn || !ew_ok(summonerAddr, 0x17u, 1u)) {
        return 0u;
    }
    count = freePanelsFn(ew_r8(ewram, summonerAddr + 0x16u), panels, 18u, ctx);
    if (count == 0u || count > 18u) {
        return 0u;
    }
    pick = (cprep22_get_rng(ewram) & 0x7FFFFFFFu) % count;
    packed = panels[pick];
    col = (u8)(packed & 7u);
    row = (u8)(packed >> 4);

    recOff = RomGbaBattleEnemyRecordAddr(enemyStatsTableAddr, enemyId) - 0x08000000u;
    if (enemyStatsTableAddr < 0x08000000u || recOff + 12u > romSize) {
        return 0u;
    }
    hpElem   = (u16)((u32)rom[recOff] | ((u32)rom[recOff + 1u] << 8));
    hp       = (u16)(hpElem & 0x0FFFu);
    elem     = (u8)(hpElem >> 12);
    objType  = rom[recOff + 2u];
    subParam = rom[recOff + 5u];
    atk      = (u16)((u32)rom[recOff + 10u] | ((u32)rom[recOff + 11u] << 8));

    wx = (u32)((s32)(s8)col * 0x28) * 0x10000u + 0xFF740000u;
    wy = (u32)((s32)(s8)row * 0x18) * 0x10000u + 0xFFEC0000u;
    act = spawnObj1Fn(objType, wx, wy, 0u, 0x200u + (u32)subParam, ctx);
    if (act == 0u || !ew_ok(act, 0x7Cu, 4u)) {
        return 0u;
    }
    ew_w8(ewram, act + 0x0Fu, (u8)enemyId);
    bs = cprep22_battle_state(ewram, slAddr);
    if (ew_ok(bs, 0x0Au, 1u)) {
        u8 idx9 = ew_r8(ewram, bs + 9u);
        ew_w8(ewram, act + 0x0Eu, idx9);
        ew_w8(ewram, bs + 9u, (u8)(idx9 + 1u));
    }
    ew_w16(ewram, act + 0x24u, hp);
    ew_w16(ewram, act + 0x26u, hp);
    ew_w8(ewram, act + 0x17u, elem);
    ew_w16(ewram, act + 0x2Cu, atk);
    ew_w16(ewram, act + 0x2Eu, 0x0Au);
    ew_w8(ewram, act + 0x12u, col);
    ew_w8(ewram, act + 0x13u, row);
    ew_w8(ewram, act + 0x14u, col);
    ew_w8(ewram, act + 0x15u, row);
    ew_w8(ewram, act + 0x16u, ew_r8(ewram, summonerAddr + 0x16u));
    ew_w16(ewram, act + 0x2Au, 0xFFFFu);
    ew_w32(ewram, act + 0x78u, 0u);
    if (sfxFn) {
        sfxFn(0xCEu, ctx);
    }
    return act;
}

/* ============================================================================
 * cprep29: Duo 3 — Attack Spawners, Remaining Attack Sub-States, 4 Forms &
 *          Small Spawned-Object Helpers (code_07.s 0x080C06B8..0x080C10E8,
 *          0x080CD6E0..0x080CD710; code_08.s 0x080D9A70..0x080D9AC4; all BM = RS + 0x0C)
 * ============================================================================ */

/* 0x080D9A70 (BM 0x080D9A7C): Duo side/hand helper object -> retract state 4. */
void RomGbaDuoHandRetract(u8 *ewram, u32 handObjAddr)
{
    if (!ewram || !ew_ok(handObjAddr, 0x4Cu, 4u)) {
        return;
    }
    ew_w16(ewram, handObjAddr + 0x20u, 0x10u);
    ew_w32(ewram, handObjAddr + 0x40u, 0x00058000u);
    ew_w32(ewram, handObjAddr + 0x48u, 0x00018000u);
    ew_w8(ewram, handObjAddr + 9u, 4u);
    ew_w16(ewram, handObjAddr + 0x0Au, 0u);
}

/* 0x080D9A90 (BM 0x080D9A9C): Duo side/hand helper object -> return state 8. */
void RomGbaDuoHandReturnObj(u8 *ewram, u32 handObjAddr)
{
    if (!ewram || !ew_ok(handObjAddr, 0x4Cu, 4u)) {
        return;
    }
    ew_w8(ewram, handObjAddr + 0u, (u8)(ew_r8(ewram, handObjAddr + 0u) | 2u));
    ew_w16(ewram, handObjAddr + 0x20u, 0x0Cu);
    ew_w32(ewram, handObjAddr + 0x40u, 0x0007C000u);
    ew_w32(ewram, handObjAddr + 0x48u, 0xFFFE0000u);
    ew_w8(ewram, handObjAddr + 9u, 8u);
    ew_w16(ewram, handObjAddr + 0x0Au, 0u);
}

/* 0x080D9AB8 (BM 0x080D9AC4): Duo side/hand helper object -> anim 3, reset cur anim. */
void RomGbaDuoHandSetAnim3(u8 *ewram, u32 handObjAddr)
{
    if (!ewram || !ew_ok(handObjAddr, 0x12u, 1u)) {
        return;
    }
    ew_w8(ewram, handObjAddr + 0x10u, 3u);
    ew_w8(ewram, handObjAddr + 0x11u, 0xFFu);
}

/* 0x080CD708 (BM 0x080CD714): Dismisses Duo chest/shield arm object by setting [arm+8]=8. */
void RomGbaDuoArmDismiss(u8 *ewram, u32 armAddr)
{
    if (!ewram || armAddr == 0u || !ew_ok(armAddr + 8u, 4u, 4u)) {
        return;
    }
    ew_w32(ewram, armAddr + 8u, 8u);
}

/* 0x080CD6E0 (BM 0x080CD6EC, BN4_ARM_SPAWN): Spawns Type-3 0x02 chest/shield arm object. */
u32 RomGbaDuoArmSpawn(u8 *ewram, u32 parentAddr, u32 slotPtrAddr, u32 r4Param,
                      RomGbaDuoSpawnObj3Fn spawnObj3Fn, void *ctx)
{
    u32 arm;
    if (!ewram || !spawnObj3Fn || !ew_ok(parentAddr, 0x18u, 2u) ||
        !ew_ok(slotPtrAddr, 4u, 4u)) {
        return 0u;
    }
    arm = spawnObj3Fn(2u, r4Param, ctx);
    if (arm != 0u && ew_ok(arm, 0x64u, 4u)) {
        ew_w32(ewram, arm + 0x4Cu, parentAddr);
        ew_w32(ewram, arm + 0x60u, slotPtrAddr);
        ew_w16(ewram, arm + 0x12u, ew_r16(ewram, parentAddr + 0x12u));
        ew_w8(ewram, arm + 0x16u, ew_r8(ewram, parentAddr + 0x16u));
        ew_w8(ewram, arm + 0u, (u8)(ew_r8(ewram, arm + 0u) | 0x10u));
    }
    ew_w32(ewram, slotPtrAddr, arm);
    return arm;
}

/* 0x080C06B8 (BM 0x080C06C4): Duo per-phase/per-form attack pattern shuffle.
 * Preserves the exact ARM7TDMI unaligned LDR rotation quirk on dat_080C0720 (stride 3 into 4-byte rows). */
void RomGbaDuoPatternShuffle(u8 *ewram, u32 actorAddr, u32 phase,
                             RomGbaDuoShuffleBytesFn shuffleFn, void *ctx)
{
    static const u32 kPatternWords[8] = {
        0x04040003u, 0x04040403u, 0x04020100u, 0x04040300u,
        0x04010003u, 0x04030003u, 0x04010300u, 0x04000303u
    };
    static const u8 kRowBytes[32] = {
        0x00u, 0x04u, 0x08u, 0x00u,
        0x00u, 0x08u, 0x10u, 0x00u,
        0x00u, 0x08u, 0x18u, 0x00u,
        0x10u, 0x14u, 0x18u, 0x00u,
        0x04u, 0x08u, 0x0Cu, 0x00u,
        0x08u, 0x0Cu, 0x10u, 0x00u,
        0x10u, 0x18u, 0x1Cu, 0x00u,
        0x14u, 0x18u, 0x1Cu, 0x00u
    };
    u32 tier, off, aligned, rot, word, i;
    u8 buf[4];

    if (!ewram || !ew_ok(actorAddr, 0x6Eu, 2u)) {
        return;
    }
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    off = ((phase << 2) + tier) * 3u;
    aligned = off & ~3u;
    if (aligned + 4u > 32u) {
        return;
    }
    word = (u32)kRowBytes[aligned] |
           ((u32)kRowBytes[aligned + 1u] << 8) |
           ((u32)kRowBytes[aligned + 2u] << 16) |
           ((u32)kRowBytes[aligned + 3u] << 24);
    rot = (off & 3u) * 8u;
    if (rot != 0u) {
        word = (word >> rot) | (word << (32u - rot));
    }
    buf[0] = (u8)(word & 0xFFu);
    buf[1] = (u8)((word >> 8) & 0xFFu);
    buf[2] = (u8)((word >> 16) & 0xFFu);
    buf[3] = (u8)((word >> 24) & 0xFFu);
    if (shuffleFn) {
        shuffleFn(buf, 3u, 6u, ctx);
    }
    for (i = 0u; i < 3u; ++i) {
        u32 idx = (u32)buf[i] >> 2;
        u32 val = (idx < 8u) ? kPatternWords[idx] : 0u;
        ew_w32(ewram, actorAddr + 0x60u + i * 4u, val);
    }
    ew_w16(ewram, actorAddr + 0x6Cu, 0u);
}

/* 0x080C07B0 (BM 0x080C07BC): Column Sweep spawner (calls 0x080D9E9A with tier damage 100/200/300/400). */
u32 RomGbaDuoSweepSpawn(const u8 *ewram, u32 actorAddr, u32 sweepIdx,
                        RomGbaDuoSpawnAttackFn spawnSweepFn, void *ctx)
{
    static const u16 kDmg[4] = { 100u, 200u, 300u, 400u };
    u32 tier, r6;
    if (!ewram || !ew_ok(actorAddr, 8u, 1u)) {
        return 0u;
    }
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    r6 = (0x28u << 16) + (u32)((tier < 4u) ? kDmg[tier] : 0u);
    if (spawnSweepFn) {
        return spawnSweepFn(1u, 0u, 0u, 0u, sweepIdx, r6, 0u, ctx);
    }
    return 0u;
}

/* 0x080C07E0 (BM 0x080C07EC): Spawns effect at actor panel world pos minus dx with fxType + 0x100. */
u32 RomGbaDuoSpawnFxOffset(const u8 *ewram, u32 actorAddr, u32 dx, u32 z, u32 fxType,
                           RomGbaDuoPanelToWorldFn panelToWorldFn,
                           RomGbaBattleSpawnEffectFn spawnFxFn, void *ctx)
{
    u32 wx = 0u, wy = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x14u, 1u)) {
        return 0u;
    }
    if (panelToWorldFn) {
        panelToWorldFn(ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u), &wx, &wy, ctx);
    }
    if (spawnFxFn) {
        return spawnFxFn(wx - dx, wy, z, fxType + 0x100u, ctx);
    }
    return 0u;
}

/* 0x080C0804 (BM 0x080C0810): Cracks up to 6 solid non-broken panels in front of Duo (dat_080C0848). */
void RomGbaDuoCrackFrontPanels(const u8 *ewram, u32 actorAddr,
                               RomGbaDuoFacingDirFn facingDirFn,
                               RomGbaDuoPanelFlagsFn panelFlagsFn,
                               RomGbaDuoPanelCoordCbFn crackPanelFn, void *ctx)
{
    static const u8 kOffsets[6][2] = {
        { 0u, 0u }, { 1u, 0u }, { 0u, 1u }, { 1u, 1u }, { 0u, 2u }, { 1u, 2u }
    };
    s32 dir, baseCol, baseRow;
    u32 i;
    if (!ewram || !ew_ok(actorAddr, 0x14u, 1u)) {
        return;
    }
    dir = facingDirFn ? facingDirFn(actorAddr, ctx) : -1;
    baseCol = dir * 3 + (s32)ew_r8(ewram, actorAddr + 0x12u);
    baseRow = (s32)ew_r8(ewram, actorAddr + 0x13u) - 1;
    for (i = 0u; i < 6u; ++i) {
        u8 col = (u8)(baseCol + (s32)kOffsets[i][0]);
        u8 row = (u8)(baseRow + (s32)kOffsets[i][1]);
        u32 flags = panelFlagsFn ? panelFlagsFn(col, row, ctx) : 0u;
        if ((flags & 0x10u) != 0u && (flags & 0x40u) == 0u) {
            if (crackPanelFn) {
                crackPanelFn(col, row, ctx);
            }
        }
    }
}

/* 0x080C0908 (BM 0x080C0914): Pure leaf computing barrage projectile params (damage 50/100/150/200). */
u32 RomGbaDuoBarrageParamInit(const u8 *ewram, u32 actorAddr, u8 *outCol, u8 *outRow)
{
    static const u16 kDmg[4] = { 50u, 100u, 150u, 200u };
    u32 tier;
    if (!ewram || !ew_ok(actorAddr, 0x14u, 1u)) {
        if (outCol) *outCol = 0u;
        if (outRow) *outRow = 0u;
        return 0u;
    }
    if (outCol) *outCol = ew_r8(ewram, actorAddr + 0x12u);
    if (outRow) *outRow = ew_r8(ewram, actorAddr + 0x13u);
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    return (0x14u << 16) + (u32)((tier < 4u) ? kDmg[tier] : 0u);
}

/* 0x080C0856 (BM 0x080C0862): Fires next Elemental Barrage projectile (codes 0..4) and returns next code. */
u8 RomGbaDuoBarrageFireStep(u8 *ewram, u32 actorAddr,
                            RomGbaDuoPlayerRowFn playerRowFn,
                            RomGbaDuoShuffleBytesFn shuffleFn,
                            RomGbaDuoSpawnAttackFn spawnMissileFn,
                            RomGbaDuoSpawnAttackFn spawnWaveFn,
                            RomGbaBattleSpawnEffectFn spawnFxFn, void *ctx)
{
    u32 baseIdx, stepIdx, pos, code;
    u8 col, row;
    u32 r6;

    if (!ewram || !ew_ok(actorAddr, 0x76u, 2u)) {
        return 0u;
    }
    baseIdx = (u32)ew_r16(ewram, actorAddr + 0x6Cu);
    stepIdx = (u32)ew_r16(ewram, actorAddr + 0x22u);
    pos = baseIdx + stepIdx;
    if (pos >= 12u) {
        return 0u;
    }
    code = (u32)ew_r8(ewram, actorAddr + 0x60u + pos);
    if (code != 4u) {
        r6 = RomGbaDuoBarrageParamInit(ewram, actorAddr, &col, &row);
        if (code == 0u) {
            u32 prow = playerRowFn ? (u32)playerRowFn(actorAddr, ctx) : 2u;
            u32 r2 = prow + 1u;
            u32 r3 = prow + 2u;
            if (r2 >= 4u) r2 -= 3u;
            if (r3 >= 4u) r3 -= 3u;
            ew_w8(ewram, actorAddr + 0x74u, (u8)r2);
            ew_w8(ewram, actorAddr + 0x75u, (u8)r3);
            if (spawnMissileFn) {
                spawnMissileFn(col, row, 0u, 0u, prow, r6, 0u, ctx);
            }
        } else if (code == 1u) {
            u8 pair[2];
            pair[0] = ew_r8(ewram, actorAddr + 0x74u);
            pair[1] = ew_r8(ewram, actorAddr + 0x75u);
            if (shuffleFn) {
                shuffleFn(pair, 2u, 4u, ctx);
            }
            ew_w8(ewram, actorAddr + 0x74u, pair[0]);
            ew_w8(ewram, actorAddr + 0x75u, pair[1]);
            if (spawnMissileFn) {
                spawnMissileFn(col, row, 0u, 0u, (u32)pair[0], r6, 0u, ctx);
            }
        } else if (code == 2u) {
            if (spawnMissileFn) {
                spawnMissileFn(col, row, 0u, 0u, (u32)ew_r8(ewram, actorAddr + 0x75u), r6, 0u, ctx);
            }
        } else if (code == 3u) {
            u8 arow = ew_r8(ewram, actorAddr + 0x13u);
            u32 dir;
            if (arow == 2u) {
                dir = cprep22_get_rng(ewram) & 1u;
            } else if (arow == 3u) {
                dir = 0u;
            } else {
                dir = 1u;
            }
            if (spawnWaveFn) {
                u32 r4 = (dir << 8) + (u32)ew_r8(ewram, actorAddr + 4u);
                spawnWaveFn(col, row, 0u, 0u, r4, r6, 0u, ctx);
            }
        }
        if (spawnFxFn && ew_ok(actorAddr + 0x34u, 12u, 4u)) {
            u32 wx = ew_r32(ewram, actorAddr + 0x34u);
            u32 wy = ew_r32(ewram, actorAddr + 0x38u);
            u32 wz = ew_r32(ewram, actorAddr + 0x3Cu) + (0x12u << 16);
            spawnFxFn(wx, wy, wz, 2u, ctx);
        }
    }
    stepIdx = (u16)(stepIdx + 1u);
    ew_w16(ewram, actorAddr + 0x22u, (u16)stepIdx);
    pos = baseIdx + stepIdx;
    return (pos < 12u) ? ew_r8(ewram, actorAddr + 0x60u + pos) : 0u;
}

/* 0x080C0B08 (BM 0x080C0B14): Meteor Knuckle sub-state 0 init (Omega tier==3 uses +0x0A FX variant). */
void RomGbaDuoMeteorInit(u8 *ewram, u32 actorAddr,
                         RomGbaDuoPanelToWorldFn panelToWorldFn,
                         RomGbaBattleSpawnEffectFn spawnFxFn,
                         RomStatusPlaySfxFn sfxFn,
                         RomGbaDuoToggleVisFn hideFn, void *ctx)
{
    u32 wx = 0u, wy = 0u, r4 = 0u, fx;
    if (!ewram || !ew_ok(actorAddr, 0x50u, 4u)) {
        return;
    }
    if (panelToWorldFn) {
        panelToWorldFn(ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u), &wx, &wy, ctx);
    }
    if (ew_r8(ewram, actorAddr + 4u) == 3u) {
        r4 = 0x0Au;
    }
    r4 = ((r4 << 8) + 1u) << 8;
    r4 += 0x4Cu;
    fx = spawnFxFn ? spawnFxFn(wx, wy, 0u, r4, ctx) : 0u;
    if (fx != 0u && ew_ok(fx, 0x22u, 2u)) {
        ew_w16(ewram, fx + 0x20u, 0xD6u);
        ew_w8(ewram, fx + 0u, (u8)(ew_r8(ewram, fx + 0u) & ~0x10u));
    }
    if (sfxFn) {
        sfxFn(0xA0u, ctx);
    }
    if (hideFn) {
        hideFn(0u, actorAddr, ctx);
    }
    RomGbaDuoArmDismiss(ewram, ew_r32(ewram, actorAddr + 0x4Cu));
    ew_w32(ewram, actorAddr + 0x4Cu, 0u);
    ew_w16(ewram, actorAddr + 0x20u, 0x32u);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
}

/* 0x080C0B5E (BM 0x080C0B6A): Meteor Knuckle sub-state 4 spawn (damage 100/200/300/400, r4=tier). */
void RomGbaDuoMeteorSpawn(u8 *ewram, u32 actorAddr,
                          RomGbaDuoFacingDirFn facingDirFn,
                          RomGbaDuoSpawnAttackFn spawnMeteorFn, void *ctx)
{
    static const u16 kDmg[4] = { 100u, 200u, 300u, 400u };
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        s32 dir = facingDirFn ? facingDirFn(actorAddr, ctx) : -1;
        u8 col = (u8)(dir + (s32)ew_r8(ewram, actorAddr + 0x12u));
        u8 row = ew_r8(ewram, actorAddr + 0x13u);
        u32 tier = (u32)ew_r8(ewram, actorAddr + 4u);
        u32 r6 = (0x1Eu << 16) + (u32)((tier < 4u) ? kDmg[tier] : 0u);
        if (spawnMeteorFn) {
            spawnMeteorFn(col, row, 0u, 0u, tier, r6, 0u, ctx);
        }
        ew_w16(ewram, actorAddr + 0x20u, 0x96u);
        ew_w16(ewram, actorAddr + 0x0Au, 8u);
    }
}

/* 0x080C0BB8 (BM 0x080C0BC4): Meteor Knuckle sub-state 0x0C return (Omega uses +0x0A FX & 0x33 arm). */
void RomGbaDuoMeteorFinish(u8 *ewram, u32 actorAddr,
                           RomGbaDuoPanelToWorldFn panelToWorldFn,
                           RomGbaBattleSpawnEffectFn spawnFxFn,
                           RomGbaDuoToggleVisFn showFn,
                           RomGbaDuoSpawnObj3Fn spawnObj3Fn, void *ctx)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x50u, 4u)) {
        return;
    }
    if (ew_r16(ewram, actorAddr + 0x20u) == 0x11u) {
        u32 wx = 0u, wy = 0u, tier = (u32)ew_r8(ewram, actorAddr + 4u);
        u32 r4 = (tier == 3u) ? 0x0Au : 0u;
        u32 fx, armParam;
        if (panelToWorldFn) {
            panelToWorldFn(ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u), &wx, &wy, ctx);
        }
        r4 = (((r4 << 8) + 1u) << 8) + 0x4Du;
        fx = spawnFxFn ? spawnFxFn(wx, wy, 0u, r4, ctx) : 0u;
        if (fx != 0u && ew_ok(fx, 1u, 1u)) {
            ew_w8(ewram, fx + 0u, (u8)(ew_r8(ewram, fx + 0u) & ~0x10u));
        }
        if (showFn) {
            showFn(1u, actorAddr, ctx);
        }
        armParam = (0x1Au << 8) | ((tier == 3u) ? 0x33u : 0x29u);
        (void)RomGbaDuoArmSpawn(ewram, actorAddr, actorAddr + 0x4Cu, armParam, spawnObj3Fn, ctx);
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x080C0C3C (BM 0x080C0C48): Giant Fist sub-state 0 init. */
void RomGbaDuoFistInit(u8 *ewram, u32 actorAddr, RomStatusPlaySfxFn sfxFn, void *ctx)
{
    if (!ewram || !ew_ok(actorAddr, 0x74u, 4u)) {
        return;
    }
    ew_w8(ewram, actorAddr + 0x0Bu, 1u);
    ew_w8(ewram, actorAddr + 0x10u, 1u);
    RomGbaDuoHandSetAnim3(ewram, ew_r32(ewram, actorAddr + 0x70u));
    if (sfxFn) {
        sfxFn(0x155u, ctx);
    }
    ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
    ew_w16(ewram, actorAddr + 0x22u, 0u);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
}

/* 0x080C0C62 (BM 0x080C0C6E): Giant Fist sub-state 4 windup, impact spawn & panel crack. */
void RomGbaDuoFistStep(u8 *ewram, u32 actorAddr,
                       RomGbaDuoPanelToWorldFn panelToWorldFn,
                       RomGbaBattleSpawnEffectFn spawnFxFn,
                       RomGbaDuoFacingDirFn facingDirFn,
                       RomGbaDuoSpawnAttackFn spawnFistFn,
                       RomGbaDuoPanelFlagsFn panelFlagsFn,
                       RomGbaDuoPanelCoordCbFn crackPanelFn,
                       RomGbaDuoCamShakeFn camShakeFn, void *ctx)
{
    static const u16 kDmg[4] = { 100u, 200u, 300u, 400u };
    static const u16 kSeq[5][3] = {
        { 0x004Eu, 0x0004u, 0x0030u },
        { 0x004Eu, 0x0016u, 0x0029u },
        { 0x004Fu, 0x0027u, 0x0018u },
        { 0x004Fu, 0x0043u, 0x000Bu },
        { 0x0050u, 0x0060u, 0xFFF8u }
    };
    u16 rem, idx;
    u32 step, fxId, dx, z, fx;

    if (!ewram || !ew_ok(actorAddr, 0x78u, 4u)) {
        return;
    }
    RomGbaDuoHandSetAnim3(ewram, ew_r32(ewram, actorAddr + 0x70u));
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem != 0u) {
        return;
    }
    idx = ew_r16(ewram, actorAddr + 0x22u);
    step = (u32)(idx / 6u);
    if (step >= 5u) {
        return;
    }
    fxId = (u32)kSeq[step][0];
    dx = (u32)kSeq[step][1] << 16;
    z = (u32)kSeq[step][2] << 16;
    ew_w16(ewram, actorAddr + 0x22u, (u16)(idx + 6u));
    fx = RomGbaDuoSpawnFxOffset(ewram, actorAddr, dx, z, fxId, panelToWorldFn, spawnFxFn, ctx);
    if (fxId != 0x50u) {
        ew_w16(ewram, actorAddr + 0x20u, 3u);
        return;
    }
    if (fx != 0u && ew_ok(fx + 0x20u, 2u, 2u)) {
        ew_w16(ewram, fx + 0x20u, 0x28u);
    }
    {
        s32 dir = facingDirFn ? facingDirFn(actorAddr, ctx) : -1;
        u8 col = (u8)(dir * 2 + (s32)ew_r8(ewram, actorAddr + 0x12u));
        u8 row = ew_r8(ewram, actorAddr + 0x13u);
        u32 tier = (u32)ew_r8(ewram, actorAddr + 4u);
        u32 r6 = (0x32u << 16) + (u32)((tier < 4u) ? kDmg[tier] : 0u);
        u32 f1, f2;
        if (spawnFistFn) {
            spawnFistFn(col, row, 0u, 0x10u << 16, 0x0B050002u, r6, 3u, ctx);
        }
        f1 = panelFlagsFn ? panelFlagsFn(col, row, ctx) : 0u;
        f2 = ((f1 & 0x10u) == 0u && panelFlagsFn) ? panelFlagsFn((u8)(dir + (s32)col), row, ctx) : 0u;
        if ((f1 & 0x10u) != 0u || (f2 & 0x10u) != 0u) {
            ew_w32(ewram, actorAddr + 0x74u, 1u);
            RomGbaDuoCrackFrontPanels(ewram, actorAddr, facingDirFn, panelFlagsFn, crackPanelFn, ctx);
            if (camShakeFn) {
                camShakeFn(2u, 0x20u, ctx);
            }
            (void)RomGbaDuoSpawnFxOffset(ewram, actorAddr, 0x64u << 16, 0u, 0x53u, panelToWorldFn, spawnFxFn, ctx);
        } else {
            ew_w32(ewram, actorAddr + 0x74u, 0u);
        }
    }
    ew_w8(ewram, actorAddr + 0x10u, 2u);
    ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
    ew_w16(ewram, actorAddr + 0x0Au, 8u);
}

/* 0x080C0D4E (BM 0x080C0D5A): Giant Fist sub-state 8 recovery & shockwave FX. */
void RomGbaDuoFistRecover(u8 *ewram, u32 actorAddr,
                          RomGbaDuoAnimStatusFn animStatusFn,
                          RomGbaDuoPanelToWorldFn panelToWorldFn,
                          RomGbaBattleSpawnEffectFn spawnFxFn, void *ctx)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x78u, 4u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x10u) == 2u) {
        RomGbaDuoHandSetAnim3(ewram, ew_r32(ewram, actorAddr + 0x70u));
        if (animStatusFn && (animStatusFn(actorAddr, ctx) & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
        }
    }
    if (ew_r32(ewram, actorAddr + 0x74u) != 0u) {
        u16 t = ew_r16(ewram, actorAddr + 0x20u);
        if (t == 0x36u) {
            u32 fx = RomGbaDuoSpawnFxOffset(ewram, actorAddr, 0x64u << 16, 0u, 0x54u, panelToWorldFn, spawnFxFn, ctx);
            if (fx != 0u && ew_ok(fx + 0x20u, 2u, 2u)) {
                ew_w16(ewram, fx + 0x20u, 0x14u);
            }
        } else if (t == 0x22u) {
            (void)RomGbaDuoSpawnFxOffset(ewram, actorAddr, 0x64u << 16, 0u, 0x55u, panelToWorldFn, spawnFxFn, ctx);
        }
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x080C0DD4 (BM 0x080C0DE0): Hand Strike sub-state 0 (aim 1st hand, highlight 2x2, spawn). */
void RomGbaDuoHandAim1(u8 *ewram, u32 actorAddr,
                       RomGbaDuoPickTargetFn pickTargetFn,
                       RomGbaDuoHighlightPanelFn hlFn,
                       RomGbaDuoSpawnAttackFn spawnHandFn, void *ctx)
{
    static const u16 kDmg[4] = { 100u, 200u, 300u, 400u };
    u16 t, rem;
    if (!ewram || !ew_ok(actorAddr, 0x78u, 4u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        u16 col = 1u, row = 1u;
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        RomGbaDuoHandRetract(ewram, ew_r32(ewram, actorAddr + 0x70u));
        ew_w16(ewram, actorAddr + 0x20u, 0x2Eu);
        if (pickTargetFn) {
            pickTargetFn(actorAddr, &col, &row, ctx);
        }
        if ((s16)col >= 4) {
            col = 3u;
        }
        ew_w16(ewram, actorAddr + 0x74u, col);
        ew_w16(ewram, actorAddr + 0x76u, row);
        RomGbaDuoRecoilInit(ewram, actorAddr, 0u);
    }
    t = ew_r16(ewram, actorAddr + 0x20u);
    if ((s32)t <= 0x1E && (t & 4u) == 0u) {
        RomGbaDuoHighlightStored2x2(ewram, actorAddr, hlFn, ctx);
    }
    RomGbaDuoRecoilStep(ewram, actorAddr);
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u32 tier = (u32)ew_r8(ewram, actorAddr + 4u);
        u32 r6 = (0x28u << 16) + (u32)((tier < 4u) ? kDmg[tier] : 0u);
        if (spawnHandFn) {
            spawnHandFn((u8)ew_r16(ewram, actorAddr + 0x74u),
                        (u8)ew_r16(ewram, actorAddr + 0x76u),
                        0u, 0x78u << 16, 1u, r6, 0u, ctx);
        }
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    }
}

/* 0x080C0E78 (BM 0x080C0E84): Hand Strike sub-state 8 (<=50% HP 2nd hand aim & spawn). */
void RomGbaDuoHandAim2(u8 *ewram, u32 actorAddr,
                       RomGbaDuoPickTargetFn pickTargetFn,
                       RomGbaDuoHighlightPanelFn hlFn,
                       RomGbaDuoSpawnAttackFn spawnHandFn, void *ctx)
{
    static const u16 kDmg[4] = { 100u, 200u, 300u, 400u };
    u16 t, rem;
    if (!ewram || !ew_ok(actorAddr, 0x78u, 2u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        u16 col = 1u, row = 1u;
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        if (pickTargetFn) {
            pickTargetFn(actorAddr, &col, &row, ctx);
        }
        if ((s16)col >= 4) {
            col = 3u;
        }
        ew_w16(ewram, actorAddr + 0x74u, col);
        ew_w16(ewram, actorAddr + 0x76u, row);
    }
    t = ew_r16(ewram, actorAddr + 0x20u);
    if ((t & 4u) == 0u) {
        RomGbaDuoHighlightStored2x2(ewram, actorAddr, hlFn, ctx);
    }
    rem = (u16)(t - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u32 tier = (u32)ew_r8(ewram, actorAddr + 4u);
        u32 r6 = (0x28u << 16) + (u32)((tier < 4u) ? kDmg[tier] : 0u);
        if (spawnHandFn) {
            spawnHandFn((u8)ew_r16(ewram, actorAddr + 0x74u),
                        (u8)ew_r16(ewram, actorAddr + 0x76u),
                        0u, 0x78u << 16, 0u, r6, 0u, ctx);
        }
        ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
    }
}

/* 0x080C0F06 (BM 0x080C0F12): Shared return sub-state for Hand Strike, Column Sweep & Laser. */
void RomGbaDuoHandReturn(u8 *ewram, u32 actorAddr)
{
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x74u, 4u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        RomGbaDuoHandReturnObj(ewram, ew_r32(ewram, actorAddr + 0x70u));
        RomGbaDuoRecoilInit(ewram, actorAddr, 1u);
    }
    RomGbaDuoRecoilStep(ewram, actorAddr);
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x080C0F58 (BM 0x080C0F64): Column Sweep sub-state 0 (cols 1-2 highlight & spawn sweep 0). */
void RomGbaDuoSweepAim1(u8 *ewram, u32 actorAddr,
                        RomGbaDuoHighlightPanelFn hlFn,
                        RomGbaDuoSpawnAttackFn spawnSweepFn, void *ctx)
{
    u16 t, rem;
    if (!ewram || !ew_ok(actorAddr, 0x74u, 4u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        RomGbaDuoHandRetract(ewram, ew_r32(ewram, actorAddr + 0x70u));
        RomGbaDuoRecoilInit(ewram, actorAddr, 0u);
        ew_w16(ewram, actorAddr + 0x20u, 0x2Eu);
    }
    t = ew_r16(ewram, actorAddr + 0x20u);
    if ((s32)t <= 0x1E && (t & 4u) == 0u) {
        RomGbaDuoHighlight2x3(1u, hlFn, ctx);
    }
    RomGbaDuoRecoilStep(ewram, actorAddr);
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        (void)RomGbaDuoSweepSpawn(ewram, actorAddr, 0u, spawnSweepFn, ctx);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    }
}

/* 0x080C0F9E (BM 0x080C0FAA): Column Sweep sub-state 4 (cols 2-3 highlight & spawn sweep 1). */
void RomGbaDuoSweepAim2(u8 *ewram, u32 actorAddr,
                        RomGbaDuoHighlightPanelFn hlFn,
                        RomGbaDuoSpawnAttackFn spawnSweepFn, void *ctx)
{
    u16 t, rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        ew_w16(ewram, actorAddr + 0x20u, 0x36u);
    }
    t = ew_r16(ewram, actorAddr + 0x20u);
    if ((s32)t <= 0x1E && (t & 4u) == 0u) {
        RomGbaDuoHighlight2x3(2u, hlFn, ctx);
    }
    rem = (u16)(t - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        (void)RomGbaDuoSweepSpawn(ewram, actorAddr, 1u, spawnSweepFn, ctx);
        ew_w16(ewram, actorAddr + 0x0Au, 8u);
    }
}

/* 0x080C1018 (BM 0x080C1024): Laser sub-state 0 (retract hand, copy & shuffle 9 player panels). */
void RomGbaDuoLaserInit(u8 *ewram, u32 actorAddr,
                        RomGbaDuoShuffleBytesFn shuffleFn, void *ctx)
{
    static const u8 kPanels[9] = { 0x11u, 0x12u, 0x13u, 0x21u, 0x22u, 0x23u, 0x31u, 0x32u, 0x33u };
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x80u, 4u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        RomGbaDuoHandRetract(ewram, ew_r32(ewram, actorAddr + 0x70u));
        RomGbaDuoRecoilInit(ewram, actorAddr, 0u);
        ew_w16(ewram, actorAddr + 0x20u, 0x2Eu);
    }
    RomGbaDuoRecoilStep(ewram, actorAddr);
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u8 buf[9];
        u32 i;
        for (i = 0u; i < 9u; ++i) {
            buf[i] = kPanels[i];
        }
        if (shuffleFn) {
            shuffleFn(buf, 9u, 0x10u, ctx);
        }
        for (i = 0u; i < 9u; ++i) {
            ew_w8(ewram, actorAddr + 0x74u + i, buf[i]);
        }
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
        ew_w16(ewram, actorAddr + 0x22u, 0u);
    }
}

/* 0x080C1074 (BM 0x080C1080): Laser sub-state 4 (highlights & fires 9 sequential lasers). */
void RomGbaDuoLaserFireStep(u8 *ewram, u32 actorAddr,
                            RomGbaDuoHighlightPanelFn hlFn,
                            RomGbaDuoSpawnAttackFn spawnLaserFn, void *ctx)
{
    static const u16 kDmg[4] = { 100u, 200u, 300u, 400u };
    u16 t, rem, idx;
    if (!ewram || !ew_ok(actorAddr, 0x80u, 2u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
    }
    t = ew_r16(ewram, actorAddr + 0x20u);
    idx = ew_r16(ewram, actorAddr + 0x22u);
    if ((t & 4u) == 0u && idx < 9u && hlFn) {
        u8 packed = ew_r8(ewram, actorAddr + 0x74u + idx);
        hlFn((u8)(packed & 7u), (u8)(packed >> 4), ctx);
    }
    rem = (u16)(t - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        if (idx < 9u && spawnLaserFn) {
            u8 packed = ew_r8(ewram, actorAddr + 0x74u + idx);
            u32 tier = (u32)ew_r8(ewram, actorAddr + 4u);
            u32 r6 = (0x28u << 16) + (u32)((tier < 4u) ? kDmg[tier] : 0u);
            spawnLaserFn((u8)(packed & 7u), (u8)(packed >> 4), 0u, 0x78u << 16,
                         (u32)(idx & 1u), r6, 0u, ctx);
        }
        idx = (u16)(idx + 1u);
        ew_w16(ewram, actorAddr + 0x22u, idx);
        if (idx == 9u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x18u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        } else {
            ew_w8(ewram, actorAddr + 0x0Bu, 0u);
        }
    }
}

/* ============================================================================
 * cprep54: Callback forms of BattleSideBugDrainStep (0x0800C194) and
 *          BattleActorTimeStopJitterStep (0x080117FC) for HLE hooking.
 * ============================================================================ */

/* RS/BM 0x0800C194: BattleSideBugDrainStep (callback form).
 * Callees in asm order: BattleGetSideFlagByte (0x08007EE2), NaviByteSide (0x0800D772, 0x0F),
 * BattleFindPlayer (0x0800C456), BattleActorSubHP (0x0800AB92, 1).
 * Preserves ROM quirk where early branches jump to `strb 0, [r4, #4]` with r4 == side. */
u32 RomGbaBattleSideBugDrainStepCb(u8 *ewram, u32 side,
                                   const struct RomGbaBattleSideBugDrainStepCalls *calls,
                                   void *ctx)
{
    u32 r4 = side;
    u32 r6;
    u32 actorAddr;
    u32 hp;
    u32 r3;

    if (!ewram || !calls) {
        return 0u;
    }
    if (!calls->battleGetSideFlagByte || (calls->battleGetSideFlagByte(ctx, side) & 1u) == 0u) {
        if (ew_ok(r4, 4u, 1u)) {
            ew_w8(ewram, r4 + 4u, 0u);
        }
        return 0u;
    }
    r6 = calls->naviByteSide ? (u32)calls->naviByteSide(ctx, side, 0x0Fu) : 0u;
    if (r6 == 0u) {
        if (ew_ok(r4, 4u, 1u)) {
            ew_w8(ewram, r4 + 4u, 0u);
        }
        return 0u;
    }
    actorAddr = calls->battleFindPlayer ? calls->battleFindPlayer(ctx, side) : 0u;
    if (actorAddr == 0u || !ew_ok(actorAddr, 0x5Cu, 4u)) {
        return 0u;
    }
    r4 = ew_r32(ewram, actorAddr + 0x58u);
    hp = (u32)ew_r16(ewram, actorAddr + 0x24u);
    if ((s32)hp <= 1) {
        return 0u;
    }
    if (!ew_ok(r4, 4u, 1u)) {
        return 0u;
    }
    r3 = (u32)ew_r8(ewram, r4 + 4u) + 1u;
    ew_w8(ewram, r4 + 4u, (u8)r3);
    if ((s32)r3 < (s32)r6) {
        return 0u;
    }
    if (calls->battleActorSubHP) {
        calls->battleActorSubHP(ctx, actorAddr, 1u);
    }
    ew_w8(ewram, r4 + 4u, 0u);
    return 1u;
}

/* RS/BM 0x080117FC: BattleActorTimeStopJitterStep (callback form).
 * Callees in asm order: BattleActorUpdateDrawVis (0x080117B6), BattleJitterXZ (0x08014620, mask=3). */
void RomGbaBattleActorTimeStopJitterStepCb(u8 *ewram, u32 actorAddr,
                                           const struct RomGbaBattleActorTimeStopJitterStepCalls *calls,
                                           void *ctx)
{
    u32 coll;
    u8 timer;

    if (!ewram || !calls || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    if (calls->updateDrawVis) {
        calls->updateDrawVis(ctx, actorAddr);
    }
    if (ew_r8(ewram, actorAddr + 0x18u) == 0u) {
        ew_w16(ewram, actorAddr + 0x30u, ew_r16(ewram, actorAddr + 0x36u));
        ew_w16(ewram, actorAddr + 0x32u, ew_r16(ewram, actorAddr + 0x3Eu));
        ew_w8(ewram, actorAddr + 0x19u, 0u);
        ew_w8(ewram, actorAddr + 0x18u, 4u);
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll, 0x2Au, 2u) && ew_r16(ewram, coll + 0x28u) != 0u) {
        ew_w8(ewram, actorAddr + 0x19u, 0x1Eu);
    }
    timer = ew_r8(ewram, actorAddr + 0x19u);
    if (timer != 0u) {
        s32 x, z;
        u32 y;
        ew_w8(ewram, actorAddr + 0x19u, (u8)(timer - 1u));
        x = (s32)((u32)ew_r16(ewram, actorAddr + 0x30u) << 16);
        y = ew_r32(ewram, actorAddr + 0x38u);
        z = (s32)((u32)ew_r16(ewram, actorAddr + 0x32u) << 16);
        if (calls->battleJitterXZ) {
            calls->battleJitterXZ(ctx, 3u, &x, &z);
        }
        ew_w32(ewram, actorAddr + 0x34u, (u32)x);
        ew_w32(ewram, actorAddr + 0x38u, y);
        ew_w32(ewram, actorAddr + 0x3Cu, (u32)z);
    } else {
        ew_w16(ewram, actorAddr + 0x36u, ew_r16(ewram, actorAddr + 0x30u));
        ew_w16(ewram, actorAddr + 0x3Eu, ew_r16(ewram, actorAddr + 0x32u));
    }
}
