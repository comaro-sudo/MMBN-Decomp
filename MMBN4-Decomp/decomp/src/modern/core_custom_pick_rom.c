/*
 * core_custom_pick_rom.c — ROM-traced Custom Screen Chip Selection & Refill Rules
 *
 * Directly translated from MMBN4 US (RS/BM) code_01.s (0x0801F9E0..0x0802033C):
 *   0x0801F9E0  CustomRecomputeSelectable (same-ID, same-code, '*'=0x1A wildcard,
 *                                          0x1B DarkChip non-wildcard, kind-15 Soul ignored;
 *                                          sets/clears bit 0x04 grey-out on 10 hand slots)
 *   0x080202A4  CustomComputeRefillCount  (min(customSize, deckRem) - pickedCount, -1 if RegChip slot reserved)
 *   0x08020306  BN4_PICK_GATE             (0x1FF passes; invalid chip returns sentinel 0x3784)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across sub_080202A4, sub_080202D6, sub_08020306.
 */

#include "modern_api.h"

/* 0x0801F9E0: CustomRecomputeSelectable
 * Evaluates which of the 10 Custom Screen hand slots (flags bit 0x04 = greyed out,
 * bit 0x08 = special button/untouched) remain selectable given the currently picked chips.
 */
void RomCustomRecomputeSelectable(const u16 *pickedChips, const u8 *pickedIsSoul,
                                  u32 pickCount,
                                  const u16 handChips[10], u8 handFlags[10]) {
    u32 idState = 0u;      /* 0 = all picked share firstId, 1 = mixed IDs, 2 = no non-Soul picked */
    u32 codeMismatch = 0u; /* 0 = all picked share a code (modulo '*'), 1 = mixed codes */
    u16 firstId = 0u;
    u16 lockedCode = 0u;
    u32 haveFirst = 0u;
    u32 i;

    if (!handChips || !handFlags) {
        return;
    }

    if (pickedChips && pickCount > 0u) {
        for (i = pickCount; i > 0u; --i) {
            u32 idx = i - 1u;
            u16 packed = pickedChips[idx];
            u16 cid = (u16)(packed & 0x01FFu);
            u16 ccode = (u16)(packed >> 9);

            if (pickedIsSoul && pickedIsSoul[idx] != 0u) {
                continue; /* 0x0801FACC: skip kind-15 Soul pseudo-chips */
            }
            if (haveFirst == 0u) {
                firstId = cid;
                lockedCode = ccode;
                haveFirst = 1u;
            } else {
                if (cid != firstId) {
                    idState = 1u;
                }
                if (lockedCode == 0x1Au) {
                    lockedCode = ccode;
                }
                if (ccode != 0x1Au && ccode != lockedCode) {
                    codeMismatch = 1u;
                }
            }
        }
    }
    if (haveFirst == 0u) {
        idState = 2u;
    }

    for (i = 0u; i < 10u; ++i) {
        u8 fl = handFlags[i];
        u16 cand = handChips[i];
        u16 candId = (u16)(cand & 0x01FFu);
        u16 candCode = (u16)(cand >> 9);
        u32 ok = 0u;

        if ((fl & 0x08u) != 0u) {
            continue; /* OK/ADD button slot untouched */
        }
        fl = (u8)(fl & ~0x04u);

        if (idState == 2u) {
            ok = 1u;
        } else if (idState == 0u && candId == firstId) {
            ok = 1u;
        } else if (codeMismatch == 0u) {
            if (candCode == 0x1Bu || lockedCode == 0x1Bu) {
                if (candCode == lockedCode) {
                    ok = 1u;
                }
            } else if (candCode == 0x1Au || lockedCode == 0x1Au || candCode == lockedCode) {
                ok = 1u;
            }
        }

        if (ok == 0u) {
            fl = (u8)(fl | 0x04u);
        }
        handFlags[i] = fl;
    }
}

/* 0x080202A4: CustomComputeRefillCount */
u32 RomCustomComputeRefillCount(u8 customHandSize, u8 deckRemaining, u8 pickedCount,
                                u8 hasRegChip, u8 slot0Picked, u8 *outRegChipLocked) {
    u32 avail = (deckRemaining < customHandSize) ? (u32)deckRemaining : (u32)customHandSize;
    u32 count;

    if (outRegChipLocked) {
        *outRegChipLocked = 0u;
    }
    if (avail <= (u32)pickedCount) {
        return 0u;
    }
    count = avail - (u32)pickedCount;
    if (hasRegChip != 0u && slot0Picked == 0u) {
        if (outRegChipLocked) {
            *outRegChipLocked = 1u;
        }
        count -= 1u;
    }
    return count;
}

/* 0x08020306: BN4_PICK_GATE (0x1FF passes; refused chip returns 0x3784) */
u16 RomCustomPickGate(u16 packedChip, u32 gatePassed, u32 fallbackValid) {
    if (packedChip == 0x01FFu) {
        return packedChip;
    }
    if (gatePassed != 0u || fallbackValid != 0u) {
        return packedChip;
    }
    return 0x3784u;
}
