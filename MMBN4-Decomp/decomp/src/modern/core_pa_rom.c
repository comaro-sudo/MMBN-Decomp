/*
 * core_pa_rom.c — ROM-traced Custom Screen Program Advance Matcher
 *
 * Directly translated from MMBN4 US (RS/BM) code_01.s (0x0801F390..0x0801F547):
 *   0x0801F390  BN4_PA_CHECK         (splits packed id|code<<9, scans start=0..n-3, collapses match)
 *   0x0801F46A  BN4_PA_CHECK_ROW     (sequential code PA; code 0x1A '*' allowed at most once,
 *                                     leading '*' infers base = max(code[1]-1, 0))
 *   0x0801F4B2  BN4_PA_CHECK_LISTED  (exact ordered chip-ID sequence, codes ignored)
 *   0x0801F4E4  PA library flag      (event flag 0x1800 + (resultChipId - 0x140) for 0x140..0x15F)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across BN4_PA_CHECK, BN4_PA_CHECK_ROW, BN4_PA_CHECK_LISTED.
 */

#include "core_ewram_rom.h"

/* 0x0801F46A: BN4_PA_CHECK_ROW */
u32 RomPaCheckRow(const u16 *chipIds, const u16 *chipCodes,
                  const struct RomPaRecipe *recipe) {
    u32 i;
    u32 starUsed = 0u;

    if (!chipIds || !chipCodes || !recipe || recipe->count < 2u || recipe->count > 5u) {
        return 0u;
    }
    for (i = 0u; i < (u32)recipe->count; ++i) {
        u16 code;
        s32 base;

        if (chipIds[i] != recipe->chipIds[0]) {
            return 0u;
        }
        code = chipCodes[i];
        base = (s32)chipCodes[0];
        if (base == 0x1A) {
            base = (s32)chipCodes[1] - 1;
            if (base < 0) {
                base = 0;
            }
        }
        if ((s32)code - base != (s32)i) {
            if (code != 0x1Au || starUsed != 0u) {
                return 0u;
            }
            starUsed = 1u;
        }
    }
    return 1u;
}

/* 0x0801F4B2: BN4_PA_CHECK_LISTED */
u32 RomPaCheckListed(const u16 *chipIds, const struct RomPaRecipe *recipe) {
    u32 i;

    if (!chipIds || !recipe || recipe->count == 0u || recipe->count > 5u) {
        return 0u;
    }
    for (i = 0u; i < (u32)recipe->count; ++i) {
        if (chipIds[i] != recipe->chipIds[i]) {
            return 0u;
        }
    }
    return 1u;
}

/* 0x0801F4E4: PA library event flag (0x1800..0x181F), or 0xFFFF if out of range */
u16 RomPaLibraryEventFlag(u16 paChipId) {
    if (paChipId < 0x140u || paChipId >= 0x160u) {
        return 0xFFFFu;
    }
    return (u16)(0x1800u + (paChipId - 0x140u));
}

/* 0x0801F390: BN4_PA_CHECK */
u32 RomPaCheckHand(const u16 *packedHand, u32 handCount,
                   const struct RomPaRecipe *recipes, u32 recipeCount,
                   struct RomPaMatch *outMatch) {
    u16 ids[5];
    u16 codes[5];
    u32 n = 0u;
    u32 start;

    if (!packedHand || !recipes || !outMatch) {
        return 0u;
    }
    if (handCount > 5u) {
        handCount = 5u;
    }
    while (n < handCount && packedHand[n] != 0xFFFFu) {
        ids[n]   = (u16)(packedHand[n] & 0x01FFu);
        codes[n] = (u16)(packedHand[n] >> 9);
        n++;
    }
    if (n < 3u) {
        return 0u;
    }

    for (start = 0u; n - start >= 3u; ++start) {
        u32 rem = n - start;
        u32 r;

        for (r = 0u; r < recipeCount; ++r) {
            const struct RomPaRecipe *rec = &recipes[r];
            u32 matched;

            if (rem < (u32)rec->count) {
                continue;
            }
            if (rec->kind == 0u) {
                matched = RomPaCheckRow(&ids[start], &codes[start], rec);
            } else {
                matched = RomPaCheckListed(&ids[start], rec);
            }
            if (matched != 0u) {
                u32 dst = 0u;
                u32 i;

                outMatch->matchStart    = (u8)start;
                outMatch->matchLen      = rec->count;
                outMatch->resultChipId  = rec->resultChipId;
                outMatch->libraryFlag   = RomPaLibraryEventFlag(rec->resultChipId);

                for (i = 0u; i < start; ++i) {
                    outMatch->collapsedIds[dst++] = ids[i];
                }
                outMatch->collapsedIds[dst++] = rec->resultChipId;
                for (i = start + (u32)rec->count; i < n; ++i) {
                    outMatch->collapsedIds[dst++] = ids[i];
                }
                outMatch->collapsedCount = (u8)dst;
                while (dst < 5u) {
                    outMatch->collapsedIds[dst++] = 0xFFFFu;
                }
                return 1u;
            }
        }
    }
    return 0u;
}

/* 0x080063B4 (RS == BM, cprep8 A3): WriteChipKey (pure EWRAM leaf; unblocks 0x0801F4E4).
 * SAVE_XOR_KEY_1 is 0x47 in Red Sun and 0x64 in Blue Moon. */
void RomGbaWriteChipKey(u8 *ewram, u32 slAddr, u32 chipId, u8 isBlueMoon)
{
    u32 keyBuf;
    u8 xorKey = (isBlueMoon != 0u) ? 0x64u : 0x47u;
    if (!ewram || !ew_ok(slAddr + 0x84u, 4u, 4u)) {
        return;
    }
    keyBuf = ew_r32(ewram, slAddr + 0x84u);
    if (!ew_ok(0x02000670u + chipId, 1u, 1u) || !ew_ok(keyBuf + chipId, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, keyBuf + chipId, (u8)(ew_r8(ewram, 0x02000670u + chipId) ^ xorKey));
}
