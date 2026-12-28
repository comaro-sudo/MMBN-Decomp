#include "core_ewram_rom.h"

/*
 * core_turn_transition_rom.c
 *
 * ROM-traced Form Turn-Start / Expiry (DoubleSoul & DarkSoul), Hand-Queue
 * advance, clear-panel-ahead distance lookup, and Battle / Tournament Bracket
 * mode transitions from MMBN4 (RS/BM):
 *   - 0x0800B658 (sub_0800B658): RomFormTurnStart / BN4_FORM_TURN_START
 *   - 0x0800B6DC (sub_0800B6DC): RomBattleCountClearPanelsAhead (2 callers)
 *   - 0x0800B7AC (sub_0800B7AC): RomHandQueueAdvance (5 callers)
 *   - 0x08005490 (sub_08005490): RomStartBattleTransition / BN4_START_BATTLE
 *   - 0x08005792 (sub_08005792): RomOpenBracketTransition / BN4_OPEN_BRACKET (4 callers)
 *   - 0x080057C8 (sub_080057C8): RomOpenFreeBracketTransition / BN4_OPEN_FREE_BRACKET (2 callers)
 *
 * Total: 15 direct ROM callers, 0 CPSR-flag callers.
 * Zero incrom blobs committed (lookup table passed by caller).
 */

/* sub_0800B658 (BN4_FORM_TURN_START):
 * Evaluates pending DoubleSoul activation or DoubleSoul/DarkSoul expiry at turn start.
 * Updates *ioPendingForm10 (0..12, 0=revert, 0xFF=none), decrements *ioDarkSoulFrames2C
 * when in DarkSoul (form 0x0F), and sets AI request 0x40 on form expiry. */
u8 RomFormTurnStart(u8 timeStopped,
                    u32 statusBits,
                    const struct RomBattleHandQueue *handQueue,
                    const struct RomChipRecord44 *chipTable,
                    u32 chipCount,
                    u8 curNaviForm24,
                    u8 turnsUsed18,
                    u8 maxTurns19,
                    s16 *ioDarkSoulFrames2C,
                    u8 *ioPendingForm10,
                    u32 *ioAiRequests)
{
    u16 nextChip;

    if (!ioPendingForm10) {
        return 0xFFu;
    }
    if (timeStopped != 0u) {
        return *ioPendingForm10;
    }
    if ((statusBits & (1u << 16)) != 0u) {
        *ioPendingForm10 = 0xFFu;
        return 0xFFu;
    }

    /* Check if next hand chip is a Soul pseudo-chip (subKind == 0x0F) */
    if (handQueue && handQueue->cursor < 6u) {
        nextChip = handQueue->chips[handQueue->cursor];
        if (nextChip != 0xFFFFu) {
            const struct RomChipRecord44 *rec = RomGetChipRecord(chipTable, chipCount, nextChip);
            if (rec && rec->subKind == 0x0Fu) {
                u32 soulId = RomChipIdToSoulId((u32)nextChip, rec->subKind);
                *ioPendingForm10 = (u8)soulId;
                return *ioPendingForm10;
            }
        }
    }

    /* Check active form expiry */
    if (curNaviForm24 == 0u) {
        *ioPendingForm10 = 0xFFu;
        return 0xFFu;
    }

    if (curNaviForm24 == 0x0Fu) {
        /* DarkSoul: frame countdown at AI[+0x2C] */
        if (ioDarkSoulFrames2C && *ioDarkSoulFrames2C > 0) {
            (*ioDarkSoulFrames2C)--;
            if (*ioDarkSoulFrames2C <= 0) {
                *ioPendingForm10 = 0u;
                RomAiRequestsSet(ioAiRequests, 0x40u);
                return 0u;
            }
        }
        *ioPendingForm10 = 0xFFu;
        return 0xFFu;
    }

    /* DoubleSoul: turn counter AI[+0x18] >= maxTurns AI[+0x19] (unless 0xFF = infinite) */
    if (turnsUsed18 != 0xFFu && turnsUsed18 >= maxTurns19) {
        *ioPendingForm10 = 0u;
        RomAiRequestsSet(ioAiRequests, 0x40u);
        return 0u;
    }

    *ioPendingForm10 = 0xFFu;
    return 0xFFu;
}

/* sub_0800B7AC: advance hand queue cursor if < 5 and current entry != 0xFFFF */
u8 RomHandQueueAdvance(struct RomBattleHandQueue *handQueue)
{
    if (!handQueue) {
        return 0u;
    }
    if (handQueue->cursor < 5u && handQueue->chips[handQueue->cursor] != 0xFFFFu) {
        handQueue->cursor++;
        return 1u;
    }
    return 0u;
}

/* sub_0800B6DC: count clear panels ahead from (col, row) in side-facing direction
 * until panelFlags == 0 or (panelFlags & 0x0F880080) != 0, clamp to 5, and return
 * lookupTable[rowIdx * 6 + dist] (or dist itself if lookupTable == NULL). */
u8 RomBattleCountClearPanelsAhead(const struct RomPanelGridCell grid[40],
                                  s32 col,
                                  s32 row,
                                  u8 side,
                                  u32 rowIdx,
                                  const u8 *lookupTable)
{
    s32 dir = RomBattleSideFacingDir(side);
    u32 dist = 0u;

    while (dist < 6u) {
        u32 flags = RomPanelGridGetFlags(grid, col, row);
        if (flags == 0u || (flags & 0x0F880080u) != 0u) {
            break;
        }
        dist++;
        col += dir;
    }
    if (dist > 5u) {
        dist = 5u;
    }
    return lookupTable ? lookupTable[rowIdx * 6u + dist] : (u8)dist;
}

/* sub_08005490 (BN4_START_BATTLE): transition GameState to Battle mode (8).
 * Returns bitmask of side-effects requested: bit 0 = start fade (0x2C, 0x10),
 * bit 1 = clear cutscene/script (0x25), bit 2 = stop music & play battle SFX 0x78. */
u8 RomStartBattleTransition(struct RomGameTransitionState *gs,
                            u32 battleRecordId,
                            u8 flags,
                            u8 param0B,
                            u8 saveLastRecord,
                            u8 param0F,
                            const struct RomPlayerOverworldPos *playerPos)
{
    u8 fxMask = 0x04u; /* always stops BGM & plays SFX 0x78 */

    if (!gs) {
        return 0u;
    }
    gs->field0F = param0F;
    gs->battleRecord2C = battleRecordId;
    if (saveLastRecord != 0u) {
        gs->lastBattleRecord38 = battleRecordId;
    }
    gs->field0B = param0B;
    gs->mode00 = 8u; /* Battle mode */

    if ((flags & 0x02u) == 0u) {
        fxMask |= 0x01u; /* ScreenFadeStart(0x2C, 0x10) */
    }
    if ((flags & 0x01u) != 0u && playerPos) {
        gs->savedPos = *playerPos;
    }
    if ((flags & 0x80u) != 0u) {
        gs->field34 = 0u;
        fxMask |= 0x02u; /* sub_08003516(0x25) */
    }
    return fxMask;
}

/* sub_08005792 (BN4_OPEN_BRACKET): open story/link tournament bracket (mode 0x1C) */
void RomOpenBracketTransition(struct RomGameTransitionState *gs,
                              u8 enteredFlags[16],
                              struct RomBracketLaunchParams *bracket,
                              u8 tournamentId,
                              u8 scriptWaits,
                              u8 scriptArg,
                              const struct RomPlayerOverworldPos *playerPos)
{
    if (enteredFlags && tournamentId < 16u) {
        enteredFlags[tournamentId] = 1u;
    }
    if (bracket) {
        bracket->tournamentId05 = tournamentId;
        bracket->scriptWaits06 = scriptWaits;
        bracket->scriptArg07 = scriptArg;
    }
    if (gs) {
        if (playerPos) {
            gs->savedPos = *playerPos;
        }
        gs->mode00 = 0x1Cu; /* BN4_GAMESTATE_TO_BRACKET */
    }
}

/* sub_080057C8 (BN4_OPEN_FREE_BRACKET): scan 7 x 2B Free Tournament slots (0x020014F0).
 * Returns 1 if an entrant was found and mode 0x2C was armed, 0 if list is empty. */
u32 RomOpenFreeBracketTransition(struct RomGameTransitionState *gs,
                                 u8 enteredFlags[16],
                                 struct RomBracketLaunchParams *bracket,
                                 const u8 freeEntrants[14],
                                 const struct RomPlayerOverworldPos *playerPos)
{
    u32 i;
    u8 foundEntrant = 0xFFu;

    if (!freeEntrants) {
        return 0u;
    }
    for (i = 0u; i < 7u; i++) {
        u8 ent = freeEntrants[i * 2u];
        if (ent != 0xFFu) {
            foundEntrant = ent;
            break;
        }
    }
    if (foundEntrant == 0xFFu) {
        return 0u;
    }

    if (enteredFlags && foundEntrant < 16u) {
        enteredFlags[foundEntrant] = 1u;
    }
    if (bracket) {
        bracket->tournamentId05 = 3u;
        bracket->scriptWaits06 = 0u;
        bracket->scriptArg07 = 3u;
    }
    if (gs) {
        if (playerPos) {
            gs->savedPos = *playerPos;
        }
        gs->mode00 = 0x2Cu; /* BN4_GAMESTATE_TO_FREE */
    }
    return 1u;
}

/* ============================================================================
 * cprep58 Part A: Scene-change requests (0x080054EE..0x08005774, RS == BM)
 *                 and Story-battle table lookups (0x08007BEC, 0x08007BF6, RS == BM)
 * ============================================================================ */

/* 0x080054EE (RS == BM): battle/scene request with fade + stop sound + SFX 0x78.
 * Note: in the ROM, bit 1 of r1 (flags) branches to _080055F8 (inside warp);
 * in C we guard that path (no callers set bit 1) and run the normal path when (r1 & 2) == 0. */
void RomGbaSceneReq54EECb(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4,
                          const struct RomGbaSceneReqCalls *calls, void *ctx)
{
    u32 gs;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) { return; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs, 0x30u, 4u)) { return; }
    ew_w8(ewram, gs + 0x0Fu, (u8)(r4 & 0xFFu));
    ew_w32(ewram, gs + 0x2Cu, r0);
    if (r3 != 0u && ew_ok(slAddr + 0x44u, 4u, 4u)) {
        u32 prog = ew_r32(ewram, slAddr + 0x44u);
        if (ew_ok(prog + 0x38u, 4u, 4u)) {
            ew_w32(ewram, prog + 0x38u, r0);
        }
    }
    ew_w8(ewram, gs + 0x0Bu, (u8)(r2 & 0xFFu));
    if ((r1 & 2u) != 0u) {
        return;
    }
    if (calls && calls->screenFadeStart) { calls->screenFadeStart(ctx, 4u, 0x10u); }
    if (calls && calls->stopAllSound)    { calls->stopAllSound(ctx); }
    if (calls && calls->playSfx)         { calls->playSfx(ctx, 0x78u); }
}

/* 0x08005520 (RS == BM): battle/scene request without fade (stop sound + SFX 0x78). */
void RomGbaSceneReq5520Cb(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4,
                          const struct RomGbaSceneReqCalls *calls, void *ctx)
{
    u32 gs;
    (void)r1;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) { return; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs, 0x30u, 4u)) { return; }
    ew_w8(ewram, gs + 0x0Fu, (u8)(r4 & 0xFFu));
    ew_w32(ewram, gs + 0x2Cu, r0);
    if (r3 != 0u && ew_ok(slAddr + 0x44u, 4u, 4u)) {
        u32 prog = ew_r32(ewram, slAddr + 0x44u);
        if (ew_ok(prog + 0x38u, 4u, 4u)) {
            ew_w32(ewram, prog + 0x38u, r0);
        }
    }
    ew_w8(ewram, gs + 0x0Bu, (u8)(r2 & 0xFFu));
    if (calls && calls->stopAllSound) { calls->stopAllSound(ctx); }
    if (calls && calls->playSfx)      { calls->playSfx(ctx, 0x78u); }
}

/* 0x08005544 (RS == BM): thin wrapper setting r4 = 0xFF then calling BN4_START_BATTLE (0x08005490). */
void RomGbaStartBattleDefaultFCb(u32 r0, u32 r1, u32 r2, u32 r3,
                                 void (*startBattleFn)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4),
                                 void *ctx)
{
    if (startBattleFn) {
        startBattleFn(ctx, r0, r1, r2, r3, 0xFFu);
    }
}

/* 0x0800554E (RS == BM): thin wrapper setting r0=0x0200B480, r3=0, r4=0xFF -> 0x080054EE. */
void RomGbaSceneReq554ECb(u8 *ewram, u32 slAddr, u32 r1, u32 r2,
                          const struct RomGbaSceneReqCalls *calls, void *ctx)
{
    RomGbaSceneReq54EECb(ewram, slAddr, 0x0200B480u, r1, r2, 0u, 0xFFu, calls, ctx);
}

/* 0x0800555C (RS == BM): thin wrapper forwarding directly to 0x080054EE. */
void RomGbaSceneReq555CCb(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4,
                          const struct RomGbaSceneReqCalls *calls, void *ctx)
{
    RomGbaSceneReq54EECb(ewram, slAddr, r0, r1, r2, r3, r4, calls, ctx);
}

/* 0x08005564 (RS == BM): thin wrapper setting r0=0x0200B480, r3=0, r4=0xFF -> 0x08005520. */
void RomGbaSceneReq5564Cb(u8 *ewram, u32 slAddr, u32 r1, u32 r2,
                          const struct RomGbaSceneReqCalls *calls, void *ctx)
{
    RomGbaSceneReq5520Cb(ewram, slAddr, 0x0200B480u, r1, r2, 0u, 0xFFu, calls, ctx);
}

/* 0x08005572 (RS == BM): where_bn4_plays.warp (callback form). */
void RomGbaWarpCb(u8 *ewram, u32 slAddr, u32 mode,
                  const struct RomGbaWarpCalls *calls, void *ctx)
{
    u32 gs, warpBuf, sl8;
    u32 dstX, dstY, dstZ, dstFacing, dstMap16;

    if (!ewram || !ew_ok(slAddr, 0x48u, 4u)) { return; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs, 0x70u, 4u)) { return; }

    ew_w32(ewram, gs + 0x34u, 0u);
    if (calls && calls->objectDeleteKindsByMask) {
        calls->objectDeleteKindsByMask(ctx, 0x25u);
    }
    if (calls && calls->clearEventFlagHL) {
        calls->clearEventFlagHL(ctx, 0x11u, 0x61u);
    }

    warpBuf = ew_r32(ewram, slAddr + 0x14u);
    if (ew_ok(warpBuf, 0x18u, 4u)) {
        u32 listPtr = ew_r32(ewram, warpBuf + 0x14u);
        u32 idx1 = (u32)ew_r8(ewram, warpBuf + 0x12u);
        u32 src = listPtr + (u32)((s32)idx1 - 1) * 0x10u;
        if (calls && calls->copyWarpEntry16) {
            calls->copyWarpEntry16(ctx, src, warpBuf);
        }
    }

    if (calls && calls->onLeaveMap) {
        calls->onLeaveMap(ctx, (u32)ew_r8(ewram, gs + 4u), (u32)ew_r8(ewram, gs + 5u));
    }

    sl8 = ew_r32(ewram, slAddr + 8u);
    if (ew_ok(sl8, 2u, 2u)) {
        ew_w16(ewram, sl8, 0x0040u);
    }

    /* Save current RW/CW position when crossing domain bit 0x80 and flag (0x11, 0x7B) is clear */
    if (!calls || !calls->testEventFlagHL || calls->testEventFlagHL(ctx, 0x11u, 0x7Bu) == 0u) {
        if (ew_ok(warpBuf, 0x18u, 4u)) {
            u8 destGroup = ew_r8(ewram, warpBuf);
            u8 curGroup = ew_r8(ewram, gs + 4u);
            if (((destGroup ^ curGroup) & 0x80u) != 0u) {
                u32 saveOff = ((destGroup & 0x80u) != 0u) ? 0x48u : 0x5Cu;
                u32 pl = ew_r32(ewram, gs + 0x28u);
                if (ew_ok(pl, 0x30u, 4u)) {
                    ew_w32(ewram, gs + saveOff + 0x00u, ew_r32(ewram, pl + 0x24u));
                    ew_w32(ewram, gs + saveOff + 0x04u, ew_r32(ewram, pl + 0x28u));
                    ew_w32(ewram, gs + saveOff + 0x08u, ew_r32(ewram, pl + 0x2Cu));
                    ew_w32(ewram, gs + saveOff + 0x0Cu, (u32)ew_r8(ewram, pl + 0x10u));
                    ew_w32(ewram, gs + saveOff + 0x10u,
                           ((u32)ew_r8(ewram, gs + 5u) << 8) | (u32)curGroup);
                }
            }
        }
    }

    if (calls && calls->clearEventFlagHL) {
        calls->clearEventFlagHL(ctx, 0x11u, 0x7Bu);
    }

    if (mode == 1u) {
        dstX = ew_r32(ewram, gs + 0x48u);
        dstY = ew_r32(ewram, gs + 0x4Cu);
        dstZ = ew_r32(ewram, gs + 0x50u);
        dstFacing = ew_r32(ewram, gs + 0x54u);
        dstMap16 = ew_r32(ewram, gs + 0x58u);
    } else if (mode == 2u) {
        dstX = ew_r32(ewram, gs + 0x5Cu);
        dstY = ew_r32(ewram, gs + 0x60u);
        dstZ = ew_r32(ewram, gs + 0x64u);
        dstFacing = ew_r32(ewram, gs + 0x68u);
        dstMap16 = ew_r32(ewram, gs + 0x6Cu);
    } else {
        dstX = dstY = dstZ = dstFacing = dstMap16 = 0u;
        if (ew_ok(warpBuf, 0x14u, 4u)) {
            ew_w8(ewram, warpBuf + 0x10u, 2u);
            dstX = ew_r32(ewram, warpBuf + 0x04u);
            dstY = ew_r32(ewram, warpBuf + 0x08u);
            dstZ = ew_r32(ewram, warpBuf + 0x0Cu);
            dstFacing = (u32)ew_r8(ewram, warpBuf + 0x03u);
            dstMap16 = (u32)ew_r16(ewram, warpBuf + 0x00u);
        }
    }

    ew_w32(ewram, gs + 0x38u, dstX);
    ew_w32(ewram, gs + 0x3Cu, dstY);
    ew_w32(ewram, gs + 0x40u, dstZ);
    ew_w32(ewram, gs + 0x44u, dstFacing);
    ew_w8(ewram, gs + 0x00u, 0u);
    ew_w8(ewram, gs + 0x0Du, ew_r8(ewram, gs + 5u));
    ew_w8(ewram, gs + 0x0Cu, ew_r8(ewram, gs + 4u));
    ew_w8(ewram, gs + 0x04u, (u8)(dstMap16 & 0xFFu));
    ew_w8(ewram, gs + 0x05u, (u8)((dstMap16 >> 8) & 0xFFu));

    if (ew_ok(slAddr + 0x44u, 4u, 4u)) {
        u32 prog = ew_r32(ewram, slAddr + 0x44u);
        if (ew_ok(prog + 0x26u, 4u, 2u)) {
            ew_w16(ewram, prog + 0x26u, 0u);
            ew_w16(ewram, prog + 0x28u, 0u);
        }
    }
}

/* 0x08005664 (RS == BM): where_bn4_plays.warp_2 (queue warp request) */
void RomGbaWarpRequest(u8 *ewram, u32 slAddr, u32 listPtr, u32 entryIdx)
{
    u32 warpBuf;
    if (!ewram || !ew_ok(slAddr + 0x14u, 4u, 4u)) { return; }
    warpBuf = ew_r32(ewram, slAddr + 0x14u);
    if (!ew_ok(warpBuf, 0x18u, 4u)) { return; }
    ew_w8(ewram, warpBuf + 0x10u, 1u);
    ew_w8(ewram, warpBuf + 0x12u, (u8)((entryIdx + 1u) & 0xFFu));
    ew_w32(ewram, warpBuf + 0x14u, listPtr);
}

/* 0x08005674 (RS == BM): returns [warpBuf + 0x10] (nonzero when warp pending) */
u32 RomGbaWarpIsPending(const u8 *ewram, u32 slAddr)
{
    u32 warpBuf;
    if (!ewram || !ew_ok(slAddr + 0x14u, 4u, 4u)) { return 0u; }
    warpBuf = ew_r32(ewram, slAddr + 0x14u);
    if (!ew_ok(warpBuf + 0x10u, 1u, 1u)) { return 0u; }
    return (u32)ew_r8(ewram, warpBuf + 0x10u);
}

static void scene_teardown_common(u8 *ewram, u32 slAddr, u8 mainMode,
                                  const struct RomGbaSceneTeardownCalls *calls, void *ctx)
{
    u32 mainPtr, sl8;
    if (ew_ok(slAddr, 4u, 4u)) {
        mainPtr = ew_r32(ewram, slAddr);
        if (ew_ok(mainPtr, 1u, 1u)) { ew_w8(ewram, mainPtr, mainMode); }
    }
    if (calls) {
        if (calls->resetHBlankVBlank) { calls->resetHBlankVBlank(ctx); }
        if (calls->sub08002028)       { calls->sub08002028(ctx); }
        if (calls->sub08002554)       { calls->sub08002554(ctx); }
        if (calls->sub0800264E)       { calls->sub0800264E(ctx); }
        if (calls->sub08003856)       { calls->sub08003856(ctx); }
        if (calls->sub08001D80)       { calls->sub08001D80(ctx); }
        if (calls->sub08035130)       { calls->sub08035130(ctx); }
    }
    if (ew_ok(slAddr + 8u, 4u, 4u)) {
        sl8 = ew_r32(ewram, slAddr + 8u);
        if (ew_ok(sl8, 0x1Cu, 2u)) {
            ew_w16(ewram, sl8 + 0x00u, 0x0040u);
            ew_w16(ewram, sl8 + 0x10u, 0u);
            ew_w16(ewram, sl8 + 0x12u, 0u);
            ew_w16(ewram, sl8 + 0x14u, 0u);
            ew_w16(ewram, sl8 + 0x16u, 0u);
            ew_w16(ewram, sl8 + 0x18u, 0u);
            ew_w16(ewram, sl8 + 0x1Au, 0u);
        }
    }
}

/* 0x0800567E (RS == BM): scene change to mainMode 0x18 (calls sub_08048AE4 + 7 teardowns) */
void RomGbaSceneChangeMode18Cb(u8 *ewram, u32 slAddr,
                               const struct RomGbaSceneTeardownCalls *calls, void *ctx)
{
    if (!ewram) { return; }
    if (calls && calls->preHook) { calls->preHook(ctx); }
    scene_teardown_common(ewram, slAddr, 0x18u, calls, ctx);
}

/* 0x080056C0 (RS == BM): scene change to mainMode 0x10 (gs+0x34=0, DeleteKinds(0x25), 0x0802D094 + 7 teardowns) */
void RomGbaSceneChangeMode10Cb(u8 *ewram, u32 slAddr,
                               const struct RomGbaSceneTeardownCalls *calls, void *ctx)
{
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) { return; }
    {
        u32 gs = ew_r32(ewram, slAddr + 0x40u);
        if (ew_ok(gs + 0x34u, 4u, 4u)) { ew_w32(ewram, gs + 0x34u, 0u); }
    }
    if (calls && calls->objectDeleteKindsByMask) { calls->objectDeleteKindsByMask(ctx, 0x25u); }
    if (calls && calls->preHook)                 { calls->preHook(ctx); }
    scene_teardown_common(ewram, slAddr, 0x10u, calls, ctx);
}

/* 0x08005710 (RS == BM): scene change to mainMode 0x14 (gs+0x34=0, DeleteKinds(0x25), 0x0802D76C + 7 teardowns) */
void RomGbaSceneChangeMode14Cb(u8 *ewram, u32 slAddr,
                               const struct RomGbaSceneTeardownCalls *calls, void *ctx)
{
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) { return; }
    {
        u32 gs = ew_r32(ewram, slAddr + 0x40u);
        if (ew_ok(gs + 0x34u, 4u, 4u)) { ew_w32(ewram, gs + 0x34u, 0u); }
    }
    if (calls && calls->objectDeleteKindsByMask) { calls->objectDeleteKindsByMask(ctx, 0x25u); }
    if (calls && calls->preHook)                 { calls->preHook(ctx); }
    scene_teardown_common(ewram, slAddr, 0x14u, calls, ctx);
}

/* 0x08005760 (RS == BM): store [0x0200A140+8]=r0, [0x0200A140+3]=r1, [gs]=0x10 */
void RomGbaSceneReq5760(u8 *ewram, u32 slAddr, u32 r0, u32 r1)
{
    u32 gs;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u) || !ew_ok(0x0200A140u, 0x0Cu, 4u)) { return; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs, 1u, 1u)) { return; }
    ew_w32(ewram, 0x0200A140u + 8u, r0);
    ew_w8(ewram, 0x0200A140u + 3u, (u8)(r1 & 0xFFu));
    ew_w8(ewram, gs, 0x10u);
}

/* 0x08005774 (RS == BM): save player pos/facing to [gs+0x38..0x44], set [gs]=0x18 */
void RomGbaSceneReq5774(u8 *ewram, u32 slAddr)
{
    u32 gs, pl;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) { return; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs, 0x48u, 4u)) { return; }
    pl = ew_r32(ewram, gs + 0x28u);
    if (!ew_ok(pl, 0x30u, 4u)) { return; }
    ew_w32(ewram, gs + 0x38u, ew_r32(ewram, pl + 0x24u));
    ew_w32(ewram, gs + 0x3Cu, ew_r32(ewram, pl + 0x28u));
    ew_w32(ewram, gs + 0x40u, ew_r32(ewram, pl + 0x2Cu));
    ew_w32(ewram, gs + 0x44u, (u32)ew_r8(ewram, pl + 0x10u));
    ew_w8(ewram, gs, 0x18u);
}

/* 0x08007BEC (RS == BM): BN4_STORY_BATTLE (base + 12 * idx) */
u32 RomStoryBattleEntryAddr(u32 tableBaseAddr, u32 idx)
{
    return tableBaseAddr + idx * 12u;
}

/* 0x08007BF6 (RS == BM): sibling story-battle table lookup (base + 12 * idx) */
u32 RomStoryBattleEntryAddrAlt(u32 tableBaseAddr, u32 idx)
{
    return tableBaseAddr + idx * 12u;
}
