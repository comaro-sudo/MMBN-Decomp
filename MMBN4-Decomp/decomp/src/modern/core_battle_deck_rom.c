/*
 * core_battle_deck_rom.c — ROM-traced Battle Deck init/shuffle & battle helpers
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`):
 *   - 0x08007AE8  BattleInitDeck            (BN4_BATTLE_DECK 0x0203BE80, regular chip + anti-Giga reroll)
 *   - 0x08007B92  BattleDeckHasGigaInTop15  (checks first 15 chips for chipClass == 2)
 *   - 0x08007CE6  BattleCountActorsInColRange
 *   - 0x08007D3E  BattleCheckFleeOrPauseInput
 *   - 0x08007DC0  BattleGetBackgroundOrMode
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 5 routines.
 */

#include <string.h>
#include "modern_api.h"

/* 0x08007B92: returns 1 if any of the first 15 chips in deck[0..14] is a Giga chip (class == 2) */
u32 RomBattleDeckHasGigaInTop15(const u16 deck[30],
                                const u8 *chipClasses,
                                u32 chipCount) {
    u32 i;

    if (!deck || !chipClasses) {
        return 0u;
    }
    for (i = 0u; i < 15u; i++) {
        u32 chipId = (u32)(deck[i] & 0x01FFu);
        if (chipId < chipCount && chipClasses[chipId] == 2u) {
            return 1u;
        }
    }
    return 0u;
}

/*
 * 0x08007AE8: copies srcFolder[0..29] into deckOut[0..29].
 * If shouldShuffle != 0:
 *   - When activeRegularChip != 0xFF, preserves deckOut[0] (sets *outHasRegular = 1)
 *     and shuffles deckOut[1..29] via RomShuffleHalfwordList(deck+1, 29, 29).
 *   - Otherwise shuffles deckOut[0..29] via RomShuffleHalfwordList(deck, 30, 30).
 *   - Rerolls if RomBattleDeckHasGigaInTop15 returns 1, preserving the exact ROM loop
 *     bound (r4 < 3, with the ROM's `movs r4, #1` reset inside the regular-chip branch).
 */
u32 RomBattleDeckInitAndShuffle(u16 deckOut[30],
                                const u16 srcFolder[30],
                                u8 shouldShuffle,
                                u8 activeRegularChip,
                                const u8 *chipClasses,
                                u32 chipCount,
                                u32 *rngState,
                                u8 *outHasRegular) {
    u32 attempts = 0u;

    if (!deckOut || !srcFolder) {
        return 0u;
    }
    memcpy(deckOut, srcFolder, 30u * sizeof(u16));
    if (outHasRegular) {
        *outHasRegular = 0u;
    }
    if (!shouldShuffle || !rngState) {
        return 0u;
    }

    {
        u32 r4 = 0u;
        do {
            u16 *shuffleBase = deckOut;
            s32 shuffleLen = 30;
            u32 shuffleSwaps = 30u;

            if (activeRegularChip != 0xFFu) {
                if (outHasRegular) {
                    *outHasRegular = 1u;
                }
                r4 = 1u;
                shuffleBase = deckOut + 1;
                shuffleLen = 29;
                shuffleSwaps = 29u;
            }
            RomShuffleHalfwordList(shuffleBase, shuffleLen, shuffleSwaps, rngState);
            attempts++;
            if (!RomBattleDeckHasGigaInTop15(shuffleBase, chipClasses, chipCount)) {
                break;
            }
            r4++;
        } while (r4 < 3u);
    }
    return attempts;
}

/* 0x08007CE6: counts active actors (up to 4) whose column is in [minCol, maxCol] */
u32 RomBattleCountActorsInColRange(const u8 *actorCols,
                                   const u8 *actorActive,
                                   u32 actorCount,
                                   u8 minCol,
                                   u8 maxCol) {
    u32 count = 0u;
    u32 limit;
    u32 i;

    if (!actorCols || !actorActive) {
        return 0u;
    }
    limit = actorCount <= 4u ? actorCount : 4u;
    for (i = 0u; i < limit; i++) {
        if (!actorActive[i]) {
            continue;
        }
        if (actorCols[i] >= minCol && actorCols[i] <= maxCol) {
            count++;
        }
    }
    return count;
}

/* 0x08007D3E: checks battle side (0 or 1) input halfword for bit 0x80 (L) or 0x40 (R) */
u32 RomBattleCheckFleeOrPauseInput(u8 side, u16 sideInputWord) {
    u32 shift = (u32)side << 1;

    if ((sideInputWord & 0x80u) != 0u) {
        return 1u << shift;
    }
    if ((sideInputWord & 0x40u) != 0u) {
        return 2u << shift;
    }
    return 0u;
}

/* 0x08007DC0: computes battle background/mode scaled by min(playthrough, 2) * 0x3C unless flags & 0x80 */
u8 RomBattleGetBackgroundOrMode(u8 specBg, u8 specFlags, u8 playthrough) {
    u32 res = (u32)specBg;

    if ((specFlags & 0x80u) == 0u) {
        u32 pt = (u32)playthrough;
        if (pt > 2u) {
            pt = 2u;
        }
        res += pt * 0x3Cu;
        if (res > 0xFFu) {
            res = 0xFFu;
        }
    }
    return (u8)res;
}
