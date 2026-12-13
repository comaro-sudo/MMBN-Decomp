#include "modern_api.h"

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
