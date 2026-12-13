/*
 * core_mystery_data_rom.c — ROM-traced Mystery Data Save Slots, GMD Rolling & NG+ Advance
 *
 * Directly translated from MMBN4 US (RS/BM) code_06.s (0x080ADD8C..0x080AE048):
 *   0x080ADD8C  MysteryDataInitState        (zeroes 1024 x 2B slots for flags 0x0D00..0x10FF)
 *   0x080ADDEC  MysteryDataRollGreen        (weighted placement & content rolls via RomWeightedRandomIndex)
 *   0x080ADE38  MysteryDataSetSlot          (writes placementIdx, contentIdx)
 *   0x080ADE48  MysteryDataGetSlot          (indexes (flag - 0x0D00) * 2)
 *   0x080ADEB2  MysteryDataNextIndices      (types 1/3: +1 if flagSet clamped; types 2/4: min(playthrough, count-1))
 *   0x080ADF5C  MysteryDataGetContentTable  (type 5 GMD: +min(playthrough, 2) * 0x44 bytes)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across all 9 routines.
 */

#include <string.h>
#include "modern_api.h"

/* 0x080ADD8C: MysteryDataInitState */
void RomMysteryDataInitState(struct RomMysteryDataSaveState *st) {
    if (!st) {
        return;
    }
    memset(st->slots, 0, sizeof(st->slots));
}

/* 0x080ADE38: MysteryDataSetSlot */
void RomMysteryDataSetSlot(struct RomMysteryDataSaveState *st, u16 flag,
                           u8 placementIdx, u8 contentIdx) {
    if (!st || flag < 0x0D00u || flag >= 0x1100u) {
        return;
    }
    st->slots[flag - 0x0D00u][0] = placementIdx;
    st->slots[flag - 0x0D00u][1] = contentIdx;
}

/* 0x080ADE48: MysteryDataGetSlot */
void RomMysteryDataGetSlot(const struct RomMysteryDataSaveState *st, u16 flag,
                           u8 *outPlacementIdx, u8 *outContentIdx) {
    if (!st || flag < 0x0D00u || flag >= 0x1100u) {
        if (outPlacementIdx) *outPlacementIdx = 0u;
        if (outContentIdx) *outContentIdx = 0u;
        return;
    }
    if (outPlacementIdx) *outPlacementIdx = st->slots[flag - 0x0D00u][0];
    if (outContentIdx) *outContentIdx = st->slots[flag - 0x0D00u][1];
}

/* 0x080ADF5C: MysteryDataGetContentTable byte offset (0x44 * min(playthrough, 2) for type 5) */
u32 RomMysteryDataContentByteOffset(u8 mdType, u32 playthrough) {
    u32 tier;

    if (mdType != 5u) {
        return 0u;
    }
    tier = (playthrough <= 2u) ? playthrough : 2u;
    return tier * 0x44u;
}

/* 0x080ADDEC: MysteryDataRollGreen */
void RomMysteryDataRollGreen(const struct RomMysteryDataPlacement *placements,
                             const struct RomMysteryDataContent *contents,
                             u32 *rngState,
                             u8 *outPlacementIdx, u8 *outContentIdx) {
    u8 pWeights[32];
    u8 cWeights[32];
    s32 pCount = 0;
    s32 cCount = 0;
    u32 pIdx = 0u;
    u32 cIdx = 0u;

    if (placements) {
        while (pCount < 32 && placements[pCount].active != 0u) {
            pWeights[pCount] = placements[pCount].weight;
            pCount++;
        }
        if (pCount > 0) {
            pIdx = RomWeightedRandomIndex(pWeights, pCount, rngState);
        }
    }
    if (contents) {
        while (cCount < 32 && contents[cCount].kind != 0u) {
            cWeights[cCount] = contents[cCount].weight;
            cCount++;
        }
        if (cCount > 0) {
            cIdx = RomWeightedRandomIndex(cWeights, cCount, rngState);
        }
    }
    if (outPlacementIdx) *outPlacementIdx = (u8)pIdx;
    if (outContentIdx) *outContentIdx = (u8)cIdx;
}

/* 0x080ADEB2: MysteryDataNextIndices */
void RomMysteryDataNextIndices(const struct RomMysteryDataSaveState *st,
                               u8 mdType, u16 flag, u8 flagSet,
                               u32 playthrough,
                               u32 placementCount, u32 contentCount,
                               u8 *outPlacementIdx, u8 *outContentIdx) {
    u8 curP = 0u, curC = 0u;
    u32 nextP, nextC;

    RomMysteryDataGetSlot(st, flag, &curP, &curC);

    if (mdType == 2u || mdType == 4u) {
        nextP = (placementCount > 0u && playthrough >= placementCount)
                    ? (placementCount - 1u) : playthrough;
        nextC = (contentCount > 0u && playthrough >= contentCount)
                    ? (contentCount - 1u) : playthrough;
    } else {
        /* Types 1 & 3 (and default): advance +1 only if collected (flagSet != 0) */
        if (flagSet == 0u) {
            nextP = (u32)curP;
            nextC = (u32)curC;
        } else {
            nextP = (u32)curP + 1u;
            if (placementCount > 0u && nextP >= placementCount) {
                nextP = placementCount - 1u;
            }
            nextC = (u32)curC + 1u;
            if (contentCount > 0u && nextC >= contentCount) {
                nextC = contentCount - 1u;
            }
        }
    }

    if (outPlacementIdx) *outPlacementIdx = (u8)nextP;
    if (outContentIdx) *outContentIdx = (u8)nextC;
}
