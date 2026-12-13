#include "modern_api.h"

/*
 * core_custom_unite_rom.c
 *
 * ROM-traced Custom Screen chip-slot backing store, deck/dark-pool compaction,
 * cursor slot scan, Unite/OK button state, Soul Unison eligibility check
 * (BN4_UNITE_CHECK), and unite-arrow animation stepper from MMBN4 (RS/BM):
 *   - 0x0801EF4C (sub_0801EF4C): RomCustomSlotReadChip (16 callers; 5 CPSR Z-flag)
 *   - 0x0801EF7C (sub_0801EF7C): RomCustomSlotConsume (2 callers)
 *   - 0x0801EFC2 (sub_0801EFC2): RomDeckShiftLeft (1 caller)
 *   - 0x0801EFE8 (sub_0801EFE8): RomDarkPoolCompact (1 caller)
 *   - 0x0801FEE4 (sub_0801FEE4): RomCustomScanActiveSlot (6 callers)
 *   - 0x0801FF14 (sub_0801FF14): RomCustomSelectButtonState (4 callers)
 *   - 0x0801FF84 (sub_0801FF84): RomCustomCheckSoulUnite / BN4_UNITE_CHECK (3 callers)
 *   - 0x08020028 (sub_08020028): RomCustomStepUniteArrowAnim (2 callers)
 *
 * Total: 35 ROM callers (5 CPSR Z-flag callers on sub_0801EF4C).
 * Zero ROM blobs committed; tile-index tables match disassembled code_01.s.
 */

/* dat_08020008 (BN4_SOUL_KINDS): chip subKind (+0x07) per Soul 0..11
 * 0:Roll(0x04), 1:Guts(0x08), 2:Wind(0x0A), 3:Search(0x07), 4:Fire(0x00),
 * 5:Thunder(0x02), 6:Proto(0x06), 7:Number(0x05), 8:Metal(0x0B),
 * 9:Junk(0x09), 10:Aqua(0x01), 11:Wood(0x03). */
static const u8 s_bn4_soul_kinds[12] = {
    0x04u, 0x08u, 0x0Au, 0x07u, 0x00u, 0x02u,
    0x06u, 0x05u, 0x0Bu, 0x09u, 0x01u, 0x03u
};

/* dat_08020018 (BN4_SOUL_FLAGS): event flag per Soul 0..11 */
static const u8 s_bn4_soul_flags_rs[12] = {
    0x17u, 0x18u, 0x19u, 0x1Au, 0x1Bu, 0x1Cu,
    0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu
};

static const u8 s_bn4_soul_flags_bm[12] = {
    0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu,
    0x1Du, 0x1Eu, 0x1Fu, 0x20u, 0x21u, 0x22u
};

/* Violet Eclipse (all 12 Souls enabled in one save) */
static const u8 s_bn4_soul_flags_ve[12] = {
    0x17u, 0x18u, 0x19u, 0x1Au, 0x1Bu, 0x1Cu,
    0x1Du, 0x1Eu, 0x1Fu, 0x20u, 0x21u, 0x22u
};

/* dat_080200C4 / D0 / DC / E8: 4 BG tile-index frames (2x3 halfwords each) */
static const u16 s_unite_arrow_tiles[4][6] = {
    { 0x905Eu, 0x905Fu, 0x9060u, 0x9061u, 0x9062u, 0x9063u },
    { 0x9064u, 0x9065u, 0x9066u, 0x9067u, 0x9068u, 0x9069u },
    { 0x906Au, 0x906Bu, 0x906Cu, 0x906Du, 0x906Eu, 0x906Fu },
    { 0x945Fu, 0x945Eu, 0x9461u, 0x9460u, 0x9463u, 0x9462u }
};

/* dat_08020078: 19-entry schedule (0..3 = frame, -1 = hold(1), -2 = end(0)) */
static const s8 s_unite_arrow_sched[19] = {
    0, 1, 3, 2, -1, 0, -1, 1, -1, -1, 3, -1, -1, 2, -1, -1, -1, 0, -2
};

/* sub_0801EF4C: read packed u16 chip for a Custom Screen slot descriptor.
 * CPSR contract (5/16 callers branch on Z):
 *   outFromDarkPool = 1 (Z=0) when (flags & 0x10) != 0 (0x0203DB70 pool)
 *   outFromDarkPool = 0 (Z=1) when (flags & 0x20) != 0 (0x02036440) or normal deck (0x0203BE80) */
u16 RomCustomSlotReadChip(const u8 *customRam,
                          u8 slotOff,
                          const u16 *deck,
                          const u16 *darkPool,
                          const u16 *extraPool,
                          u8 *outFromDarkPool)
{
    u8 entryByteOff;
    u8 flags;
    u32 idx;

    if (!customRam) {
        if (outFromDarkPool) {
            *outFromDarkPool = 0u;
        }
        return 0u;
    }

    entryByteOff = customRam[slotOff];
    flags = customRam[(u32)slotOff + 1u];
    idx = (u32)(entryByteOff >> 1);

    if ((flags & 0x10u) != 0u) {
        if (outFromDarkPool) {
            *outFromDarkPool = 1u; /* ROM: cmp r5, #0 -> Z=0 */
        }
        return darkPool ? darkPool[idx] : 0u;
    }
    if ((flags & 0x20u) != 0u) {
        if (outFromDarkPool) {
            *outFromDarkPool = 0u; /* ROM: cmp r5, r5 -> Z=1 */
        }
        return extraPool ? extraPool[idx] : 0u;
    }
    if (outFromDarkPool) {
        *outFromDarkPool = 0u; /* ROM: cmp r2, r2 -> Z=1 */
    }
    return deck ? deck[idx] : 0u;
}

/* sub_0801EFC2: shift 0xFFFF-terminated u16 deck left by 1 entry from byteOff */
void RomDeckShiftLeft(u16 *deck, u32 byteOff, u32 maxBytes)
{
    u32 dst;
    u32 src;
    u32 maxEntries;

    if (!deck || maxBytes < 2u) {
        return;
    }
    dst = byteOff >> 1;
    src = dst + 1u;
    maxEntries = maxBytes >> 1;
    if (src >= maxEntries) {
        if (dst < maxEntries) {
            deck[dst] = 0xFFFFu;
        }
        return;
    }

    for (;;) {
        u16 val = deck[src];
        deck[dst] = val;
        dst++;
        src++;
        if (src == maxEntries) {
            deck[dst] = 0xFFFFu;
            return;
        }
        if (val == 0xFFFFu) {
            return;
        }
    }
}

/* sub_0801EF7C: consume a picked Custom Screen chip slot */
void RomCustomSlotConsume(u8 *customRam,
                          u8 slotOff,
                          u16 *deck,
                          u16 *darkPool,
                          u8 *ioExtraCounter)
{
    u8 entryByteOff;
    u8 flags;
    u32 endOff;
    u32 k;

    if (!customRam) {
        return;
    }
    entryByteOff = customRam[slotOff];
    flags = customRam[(u32)slotOff + 1u];

    if ((flags & 0x10u) != 0u) {
        if (darkPool) {
            darkPool[entryByteOff >> 1] = 0u;
        }
        return;
    }
    if ((flags & 0x20u) != 0u) {
        if (ioExtraCounter) {
            *ioExtraCounter = (u8)(*ioExtraCounter + 1u);
        }
        return;
    }

    RomDeckShiftLeft(deck, entryByteOff, 0x3Cu);
    endOff = 0x20u + ((u32)customRam[0x11] << 1);
    for (k = (u32)slotOff + 2u; k < endOff; k += 2u) {
        customRam[k] = (u8)(customRam[k] - 2u);
    }
}

/* sub_0801EFE8: compact zeroed entries from 0xFFFF-terminated dark/special pool */
u32 RomDarkPoolCompact(u16 *darkPool, u32 maxEntries, u8 *ioPoolCount)
{
    u32 dst = 0u;
    u32 src = 0u;
    u32 removed = 0u;

    if (!darkPool || maxEntries == 0u) {
        return 0u;
    }

    while (src < maxEntries) {
        u16 v = darkPool[src];
        if (v == 0u) {
            src++;
            removed++;
            continue;
        }
        if (dst != src) {
            darkPool[dst] = v;
        }
        if (v == 0xFFFFu) {
            break;
        }
        dst++;
        src++;
    }

    /* ROM: if byte delta (src - dst) == 4 (2 halfwords), duplicate 0xFFFF at dst+1 */
    if ((src - dst) == 2u && (dst + 1u) < maxEntries) {
        darkPool[dst + 1u] = 0xFFFFu;
    }

    if (removed != 0u && ioPoolCount) {
        *ioPoolCount = (u8)(*ioPoolCount - (u8)removed);
    }
    return removed;
}

/* sub_0801FEE4: scan 0x0F-terminated slot order for first active slot (bit 0 at +0x21 + slot*2).
 * Returns (row << 8) | col (row 0..1, col 0..4) or 0xFFFFFFFF if none. */
u32 RomCustomScanActiveSlot(const u8 *customRam, const u8 *slotOrder)
{
    u32 i;

    if (!customRam || !slotOrder) {
        return 0xFFFFFFFFu;
    }

    for (i = 0u; i < 16u; i++) {
        u8 slot = slotOrder[i];
        if (slot == 0x0Fu) {
            return 0xFFFFFFFFu;
        }
        if ((customRam[0x21u + ((u32)slot << 1)] & 1u) != 0u) {
            u32 row = 0u;
            u32 col = (u32)slot;
            if (col >= 5u) {
                row = 1u;
                col -= 5u;
            }
            return (row << 8) | col;
        }
    }
    return 0xFFFFFFFFu;
}

/* sub_0801FF14: select Custom Screen Unite/OK button state (0, 1, or 2)
 * and optionally write 3x2 tilemap halfwords (row stride 0x0F halfwords = 0x1E bytes). */
u32 RomCustomSelectButtonState(u8 customPhase,
                               u8 uniteSoulId,
                               u16 *tilemapDst,
                               const u16 (*buttonTiles)[6])
{
    u32 variant = 2u;

    if (customPhase != 0u) {
        variant--;
        if (customPhase == 2u || uniteSoulId == 0u) {
            variant--;
        }
    }

    if (tilemapDst && buttonTiles) {
        const u16 *src = buttonTiles[variant];
        tilemapDst[0x00] = src[0];
        tilemapDst[0x01] = src[1];
        tilemapDst[0x02] = src[2];
        tilemapDst[0x0F] = src[3];
        tilemapDst[0x10] = src[4];
        tilemapDst[0x11] = src[5];
    }

    return variant;
}

/* sub_0801FF84 (BN4_UNITE_CHECK): evaluate Soul Unison eligibility for last picked chip.
 * versionMode: 0 = Red Sun, 1 = Blue Moon, 2 = Violet Eclipse (all 12 Souls).
 * Updates customRam[0x0D] (0 = none, 1..12 = soul ID) and returns it. */
u8 RomCustomCheckSoulUnite(u8 *customRam,
                           u8 aiFormLock18,
                           u8 battleStateFlag17,
                           u32 usedSoulMask,
                           u8 versionMode,
                           const u16 *deck,
                           const u16 *darkPool,
                           const u16 *extraPool,
                           const struct RomChipRecord44 *chipTable,
                           u32 chipCount,
                           u32 (*testEventFlagFn)(const void *ctx, u16 flag),
                           const void *eventFlagsCtx)
{
    u8 pickCount;
    u8 lastSlotOff;
    u16 packed;
    u16 chipId;
    const struct RomChipRecord44 *rec;
    u8 chipSubKind;
    const u8 *soulFlags;
    s32 i;
    s32 result = -1;

    if (!customRam) {
        return 0u;
    }

    /* ROM: only evaluate when customRam[+0x0C] == 1 and AI[+0x18] != 0xFF */
    if (customRam[0x0C] != 1u || aiFormLock18 == 0xFFu) {
        return customRam[0x0D];
    }

    pickCount = customRam[0x12];
    if (pickCount == 0u) {
        customRam[0x0D] = 0u;
        return 0u;
    }

    lastSlotOff = customRam[0x47u + (u32)pickCount];
    if (lastSlotOff == 0x20u && battleStateFlag17 != 0u) {
        customRam[0x0D] = 0u;
        return 0u;
    }

    packed = RomCustomSlotReadChip(customRam, lastSlotOff, deck, darkPool, extraPool, 0);
    chipId = (u16)(packed & 0x01FFu);
    rec = RomGetChipRecord(chipTable, chipCount, chipId);
    if (!rec) {
        customRam[0x0D] = 0u;
        return 0u;
    }
    chipSubKind = rec->subKind;

    if (versionMode == 1u) {
        soulFlags = s_bn4_soul_flags_bm;
    } else if (versionMode == 2u) {
        soulFlags = s_bn4_soul_flags_ve;
    } else {
        soulFlags = s_bn4_soul_flags_rs;
    }

    for (i = 11; i >= 0; i--) {
        if (s_bn4_soul_kinds[i] == chipSubKind) {
            u8 flag = soulFlags[i];
            if (flag != 0xFFu &&
                testEventFlagFn &&
                testEventFlagFn(eventFlagsCtx, (u16)flag) != 0u &&
                (usedSoulMask & (1u << (u32)i)) == 0u) {
                result = i;
            }
            break;
        }
    }

    customRam[0x0D] = (u8)(result + 1);
    return customRam[0x0D];
}

/* sub_08020028: step 19-entry Unite-arrow animation (2x3 BG tilemap block).
 * Returns next step index (step + 1) when advancing, or 0 at end (step >= 18).
 * Sets *outDidCopy = 1 when tiles were drawn and skipCopy == 0. */
u32 RomCustomStepUniteArrowAnim(u32 step,
                                u8 skipCopy,
                                u16 *tilemapDst,
                                u8 *outDidCopy)
{
    s8 entry;

    if (outDidCopy) {
        *outDidCopy = 0u;
    }
    if (step >= 19u) {
        return 0u;
    }

    entry = s_unite_arrow_sched[step];
    if (entry == -2) {
        return 0u; /* end sentinel (0) */
    }
    if (entry == -1) {
        return step + 1u; /* hold sentinel (1) */
    }

    if (tilemapDst) {
        const u16 *src = s_unite_arrow_tiles[(u32)entry];
        tilemapDst[0x00] = src[0];
        tilemapDst[0x01] = src[1];
        tilemapDst[0x0F] = src[2];
        tilemapDst[0x10] = src[3];
        tilemapDst[0x1E] = src[4];
        tilemapDst[0x1F] = src[5];
    }

    if (skipCopy != 0u) {
        return step; /* ROM early return before IwramBgCopyTilemap1 */
    }

    if (outDidCopy) {
        *outDidCopy = 1u;
    }
    return step + 1u;
}
