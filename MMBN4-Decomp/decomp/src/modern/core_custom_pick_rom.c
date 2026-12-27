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

#include "core_ewram_rom.h"

/* 0x0801F9E0 (D4): CustomRecomputeSelectable with uninitialized stack locals for 5 picks.
 * When pickCount == 5, ROM sets [sp+8] = 4 and jumps directly to _0801FA5E without writing
 * [sp+4] (initSp04) or [sp+0xC] (initSp0C). */
void RomCustomRecomputeSelectableEx(const u16 *pickedChips, const u8 *pickedIsSoul,
                                    u32 pickCount,
                                    const u16 handChips[10], u8 handFlags[10],
                                    u32 initSp04, u32 initSp0C) {
    u32 idState = 4u;
    u32 codeMismatch = initSp0C;
    u16 firstId = 0u;
    u32 lockedCode = initSp04;
    u32 haveFirst = 0u;
    u32 i;

    if (!handChips || !handFlags) {
        return;
    }

    if (pickCount != 5u) {
        idState = 2u;
        if (pickedChips && pickCount > 0u) {
            idState = 0u;
            codeMismatch = 0u;
            for (i = pickCount; i > 0u; --i) {
                u32 idx = i - 1u;
                u16 packed = pickedChips[idx];
                u16 cid = (u16)(packed & 0x01FFu);
                u32 ccode = (u32)(packed >> 9);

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
            if (haveFirst == 0u) {
                idState = 2u;
            }
        }
    }

    for (i = 0u; i < 10u; ++i) {
        u8 fl = handFlags[i];
        u16 cand = handChips[i];
        u16 candId = (u16)(cand & 0x01FFu);
        u32 candCode = (u32)(cand >> 9);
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

/* 0x0801F9E0: CustomRecomputeSelectable (default stack locals = 0) */
void RomCustomRecomputeSelectable(const u16 *pickedChips, const u8 *pickedIsSoul,
                                  u32 pickCount,
                                  const u16 handChips[10], u8 handFlags[10]) {
    RomCustomRecomputeSelectableEx(pickedChips, pickedIsSoul, pickCount, handChips, handFlags, 0u, 0u);
}

/* 0x080202A4 (D6): CustomComputeRefillCount (goes negative when pickedCount > avail) */
u32 RomCustomComputeRefillCount(u8 customHandSize, u8 deckRemaining, u8 pickedCount,
                                u8 hasRegChip, u8 slot0Picked, u8 *outRegChipLocked) {
    u32 avail = (deckRemaining < customHandSize) ? (u32)deckRemaining : (u32)customHandSize;
    s32 count = (s32)avail - (s32)pickedCount;

    if (outRegChipLocked) {
        *outRegChipLocked = 0u;
    }
    if (count == 0) {
        return 0u;
    }
    if (hasRegChip != 0u && slot0Picked == 0u) {
        if (outRegChipLocked) {
            *outRegChipLocked = 1u;
        }
        count -= 1;
    }
    return (u32)count;
}

/* 0x080085F4 (RS == BM, D8): callee of BN4_PICK_GATE (0x08020306).
 * Pure EWRAM/ROM leaf combining sub_08007E46, sub_08022DB0/08007A8C, BN4_GET_CHIP,
 * RomGbaNaviStatGetU8 (0x0800D772), and sub_0800642C/080063C8 (SAVE_XOR_KEY_1: 0x64 RS / 0x47 BM).
 * Returns r6 ((mode >= 0x46) | (u16[st+0x32] & 0x10)); sets *outGatePassed = 1 (CPSR Z=1) or 0 (Z=0). */
u32 RomGbaPickGateCheck(const u8 *ewram,
                        u32 slAddr,
                        u16 packedChip,
                        const struct RomChipRecord44 *chipTable,
                        u32 chipCount,
                        u8 isBlueMoon,
                        u32 *outGatePassed) {
    u32 r6 = 0u;
    u32 stAddr = 0u;
    u32 code = (u32)(packedChip >> 9);
    u32 chipId = (u32)(packedChip & 0x01FFu);
    const struct RomChipRecord44 *rec = RomGetChipRecord(chipTable, chipCount, (u16)chipId);
    u32 passed = 1u;

    if (ewram && ew_ok(slAddr + 0x18u, 4u, 4u)) {
        stAddr = ew_r32(ewram, slAddr + 0x18u);
        if (ew_ok(stAddr + 0x0Fu, 1u, 1u) && (s32)(u32)ew_r8(ewram, stAddr + 0x0Fu) >= 0x46) {
            r6 = 1u;
        }
        if (ew_ok(stAddr + 0x32u, 2u, 2u)) {
            r6 |= ((u32)ew_r16(ewram, stAddr + 0x32u) & 0x10u);
        }
    }

    if (code != 0x1Bu && rec) {
        u8 chipClass = rec->chipClass;
        if (chipClass == 1u || chipClass == 2u) {
            u32 side = (ewram && ew_ok(stAddr + 0x0Du, 1u, 1u)) ? (u32)ew_r8(ewram, stAddr + 0x0Du) : 0u;
            s32 limit = (s32)RomGbaNaviStatGetU8(ewram, 0x0203BEC0u, side, 0x12u + (u32)chipClass);
            s32 used = (ewram && ew_ok(0x02037BD8u + (u32)chipClass, 1u, 1u))
                           ? (s32)(u32)ew_r8(ewram, 0x02037BD8u + (u32)chipClass)
                           : 0;
            if (used > limit) {
                passed = 0u;
            }
        }
    }

    if (passed != 0u) {
        u32 checkCode = (code == 0x1Bu || chipId >= 0x160u) ? 0xFFu : code;
        u8 xorKey = (isBlueMoon != 0u) ? 0x47u : 0x64u;
        u32 keyBuf = (ewram && ew_ok(slAddr + 0x84u, 4u, 4u)) ? ew_r32(ewram, slAddr + 0x84u) : 0u;
        u8 b1 = (ewram && ew_ok(0x02000670u + chipId, 1u, 1u)) ? (u8)(ew_r8(ewram, 0x02000670u + chipId) ^ xorKey) : 0u;
        u8 b2 = (ewram && ew_ok(keyBuf + chipId, 1u, 1u)) ? ew_r8(ewram, keyBuf + chipId) : 0u;
        if (b1 != b2) {
            passed = 0u;
        } else if (checkCode != 0xFFu) {
            if (!rec ||
                (rec->codes[0] != checkCode && rec->codes[1] != checkCode &&
                 rec->codes[2] != checkCode && rec->codes[3] != checkCode)) {
                passed = 0u;
            }
        }
    }

    if (outGatePassed) {
        *outGatePassed = passed;
    }
    return r6;
}

/* 0x08008592 (RS == BM, cprep10 Part D): callee of 0x080202D6 (icon gate).
 * Identical to 0x080085F4 except skips chip-code check and passes automatically when chipId >= 0x160. */
u32 RomGbaPickGateCheckIcon(const u8 *ewram,
                            u32 slAddr,
                            u16 packedChip,
                            const struct RomChipRecord44 *chipTable,
                            u32 chipCount,
                            u8 isBlueMoon,
                            u32 *outGatePassed) {
    u32 r6 = 0u;
    u32 stAddr = 0u;
    u32 code = (u32)(packedChip >> 9);
    u32 chipId = (u32)(packedChip & 0x01FFu);
    const struct RomChipRecord44 *rec = RomGetChipRecord(chipTable, chipCount, (u16)chipId);
    u32 passed = 1u;

    if (ewram && ew_ok(slAddr + 0x18u, 4u, 4u)) {
        stAddr = ew_r32(ewram, slAddr + 0x18u);
        if (ew_ok(stAddr + 0x0Fu, 1u, 1u) && (s32)(u32)ew_r8(ewram, stAddr + 0x0Fu) >= 0x46) {
            r6 = 1u;
        }
        if (ew_ok(stAddr + 0x32u, 2u, 2u)) {
            r6 |= ((u32)ew_r16(ewram, stAddr + 0x32u) & 0x10u);
        }
    }

    if (code != 0x1Bu && rec) {
        u8 chipClass = rec->chipClass;
        if (chipClass == 1u || chipClass == 2u) {
            u32 side = (ewram && ew_ok(stAddr + 0x0Du, 1u, 1u)) ? (u32)ew_r8(ewram, stAddr + 0x0Du) : 0u;
            s32 limit = (s32)RomGbaNaviStatGetU8(ewram, 0x0203BEC0u, side, 0x12u + (u32)chipClass);
            s32 used = (ewram && ew_ok(0x02037BD8u + (u32)chipClass, 1u, 1u))
                           ? (s32)(u32)ew_r8(ewram, 0x02037BD8u + (u32)chipClass)
                           : 0;
            if (used > limit) {
                /* cprep25 A6 (V): asm does `movs r0,#0; cmp r0,#1; b _080085EE` where `cmp r0,r0`
                 * overwrites CPSR to Z=1 (pass!), then `pop {r0}` restores r6 into r0. */
                if (outGatePassed) {
                    *outGatePassed = 1u;
                }
                return r6;
            }
        }
    }

    if (passed != 0u && chipId < 0x160u) {
        u8 xorKey = (isBlueMoon != 0u) ? 0x47u : 0x64u;
        u32 keyBuf = (ewram && ew_ok(slAddr + 0x84u, 4u, 4u)) ? ew_r32(ewram, slAddr + 0x84u) : 0u;
        u8 b1 = (ewram && ew_ok(0x02000670u + chipId, 1u, 1u)) ? (u8)(ew_r8(ewram, 0x02000670u + chipId) ^ xorKey) : 0u;
        u8 b2 = (ewram && ew_ok(keyBuf + chipId, 1u, 1u)) ? ew_r8(ewram, keyBuf + chipId) : 0u;
        if (b1 != b2) {
            passed = 0u;
        }
    }

    if (outGatePassed) {
        *outGatePassed = passed;
    }
    return r6;
}

/* 0x080202D6 (RS == BM, cprep10 Part D — 0/15/15 calls): icon-only pick gate */
u16 RomGbaCustomIconGate(const u8 *ewram, u32 slAddr, u32 customAddr,
                         u16 packedChip,
                         const struct RomChipRecord44 *chipTable, u32 chipCount,
                         u8 isBlueMoon) {
    u32 passed = 0u;
    u32 r6;
    if (packedChip == 0x01FFu) {
        return packedChip;
    }
    r6 = RomGbaPickGateCheckIcon(ewram, slAddr, packedChip, chipTable, chipCount, isBlueMoon, &passed);
    if (passed != 0u) {
        return packedChip;
    }
    if (r6 != 0u && ewram && ew_ok(customAddr, 0x38u, 4u)) {
        u32 row = (u32)ew_r8(ewram, customAddr + 0x0Bu);
        u32 col = (u32)ew_r8(ewram, customAddr + 0x0Au);
        u32 slotOff = 0x20u + ((row * 5u + col) << 1);
        if ((ew_r8(ewram, customAddr + slotOff + 1u) & 0x10u) != 0u) {
            return packedChip;
        }
    }
    return 0x3784u;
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
