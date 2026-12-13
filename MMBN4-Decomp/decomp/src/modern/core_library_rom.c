/*
 * core_library_rom.c — ROM-traced Chip Library counters & Completion Stars
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon:
 *   - 0x080373A8  GetLibraryCountStandard (code_03.s)
 *   - 0x080373F0  GetLibraryCountMega     (code_03.s)
 *   - 0x08037450  GetLibraryCountGiga     (code_03.s)
 *   - 0x080374B0  GetLibraryCountSecret   (code_03.s)
 *   - 0x080374F0  GetLibraryCountPA       (code_03.s)
 *   - 0x08000D28  GetCompletionStars      (code_00.s)
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 6 routines.
 *   GetCompletionStars returns (count, bitmask) in (r0, r1).
 */

#include "modern_api.h"

#define ROM_LIB_CHIP_FLAG_BASE  0x16C0u
#define ROM_LIB_CHIP_MAX_ID     0x013Fu /* 0..=319 (320 chip entries) */
#define ROM_LIB_PA_FLAG_BASE    0x1800u
#define ROM_LIB_PA_COUNT        30u     /* 0x1E */

#define ROM_CHIP_FLAG9_LISTED   0x40u   /* chip[+0x09] bit 6: shown in Library */
#define ROM_CHIP_FLAG16_SECRET  0x01u   /* chip[+0x16] bit 0: Secret chip */
#define ROM_CHIP_FLAG16_RS_ONLY 0x04u   /* chip[+0x16] bit 2: excluded in BM */
#define ROM_CHIP_FLAG16_BM_ONLY 0x08u   /* chip[+0x16] bit 3: excluded in RS */

static u32 library_version_allows(u8 flags16, u8 versionIndex) {
    if (versionIndex != 0u) {
        return (flags16 & ROM_CHIP_FLAG16_RS_ONLY) == 0u ? 1u : 0u;
    }
    return (flags16 & ROM_CHIP_FLAG16_BM_ONLY) == 0u ? 1u : 0u;
}

void RomLibraryMarkChip(struct RomEventFlags *ef, u16 chipId) {
    if (!ef || chipId > ROM_LIB_CHIP_MAX_ID) {
        return;
    }
    RomEventFlagSet(ef, ROM_LIB_CHIP_FLAG_BASE + (u32)chipId);
}

u32 RomLibraryHasChip(const struct RomEventFlags *ef, u16 chipId) {
    if (!ef || chipId > ROM_LIB_CHIP_MAX_ID) {
        return 0u;
    }
    return RomEventFlagTest(ef, ROM_LIB_CHIP_FLAG_BASE + (u32)chipId);
}

/* 0x080373A8: GetLibraryCountStandard */
u32 RomLibraryCountStandard(const struct RomEventFlags *ef,
                            const struct RomLibraryChipMeta *chips,
                            u32 chipCount) {
    u32 count = 0u;
    u32 limit;
    u32 id;

    if (!ef || !chips) {
        return 0u;
    }
    limit = chipCount <= (ROM_LIB_CHIP_MAX_ID + 1u) ? chipCount : (ROM_LIB_CHIP_MAX_ID + 1u);
    for (id = 0u; id < limit; id++) {
        if (!RomEventFlagTest(ef, ROM_LIB_CHIP_FLAG_BASE + id)) {
            continue;
        }
        if ((chips[id].flags09 & ROM_CHIP_FLAG9_LISTED) == 0u) {
            continue;
        }
        if ((chips[id].flags16 & ROM_CHIP_FLAG16_SECRET) != 0u) {
            continue;
        }
        if (chips[id].chipClass != 0u) {
            continue;
        }
        count++;
    }
    return count;
}

/* 0x080373F0: GetLibraryCountMega */
u32 RomLibraryCountMega(const struct RomEventFlags *ef,
                        const struct RomLibraryChipMeta *chips,
                        u32 chipCount,
                        u8 versionIndex) {
    u32 count = 0u;
    u32 limit;
    u32 id;

    if (!ef || !chips) {
        return 0u;
    }
    limit = chipCount <= (ROM_LIB_CHIP_MAX_ID + 1u) ? chipCount : (ROM_LIB_CHIP_MAX_ID + 1u);
    for (id = 0u; id < limit; id++) {
        if (!RomEventFlagTest(ef, ROM_LIB_CHIP_FLAG_BASE + id)) {
            continue;
        }
        if ((chips[id].flags09 & ROM_CHIP_FLAG9_LISTED) == 0u) {
            continue;
        }
        if ((chips[id].flags16 & ROM_CHIP_FLAG16_SECRET) != 0u) {
            continue;
        }
        if (!library_version_allows(chips[id].flags16, versionIndex)) {
            continue;
        }
        if (chips[id].chipClass != 1u) {
            continue;
        }
        count++;
    }
    return count;
}

/* 0x08037450: GetLibraryCountGiga */
u32 RomLibraryCountGiga(const struct RomEventFlags *ef,
                        const struct RomLibraryChipMeta *chips,
                        u32 chipCount,
                        u8 versionIndex) {
    u32 count = 0u;
    u32 limit;
    u32 id;

    if (!ef || !chips) {
        return 0u;
    }
    limit = chipCount <= (ROM_LIB_CHIP_MAX_ID + 1u) ? chipCount : (ROM_LIB_CHIP_MAX_ID + 1u);
    for (id = 0u; id < limit; id++) {
        if (!RomEventFlagTest(ef, ROM_LIB_CHIP_FLAG_BASE + id)) {
            continue;
        }
        if ((chips[id].flags09 & ROM_CHIP_FLAG9_LISTED) == 0u) {
            continue;
        }
        if ((chips[id].flags16 & ROM_CHIP_FLAG16_SECRET) != 0u) {
            continue;
        }
        if (!library_version_allows(chips[id].flags16, versionIndex)) {
            continue;
        }
        if (chips[id].chipClass != 2u) {
            continue;
        }
        count++;
    }
    return count;
}

/* 0x080374B0: GetLibraryCountSecret */
u32 RomLibraryCountSecret(const struct RomEventFlags *ef,
                          const struct RomLibraryChipMeta *chips,
                          u32 chipCount) {
    u32 count = 0u;
    u32 limit;
    u32 id;

    if (!ef || !chips) {
        return 0u;
    }
    limit = chipCount <= (ROM_LIB_CHIP_MAX_ID + 1u) ? chipCount : (ROM_LIB_CHIP_MAX_ID + 1u);
    for (id = 0u; id < limit; id++) {
        if (!RomEventFlagTest(ef, ROM_LIB_CHIP_FLAG_BASE + id)) {
            continue;
        }
        if ((chips[id].flags09 & ROM_CHIP_FLAG9_LISTED) == 0u) {
            continue;
        }
        if ((chips[id].flags16 & ROM_CHIP_FLAG16_SECRET) == 0u) {
            continue;
        }
        count++;
    }
    return count;
}

/* 0x080374F0: GetLibraryCountPA */
u32 RomLibraryCountPA(const struct RomEventFlags *ef) {
    u32 count = 0u;
    u32 i;

    if (!ef) {
        return 0u;
    }
    for (i = 0u; i < ROM_LIB_PA_COUNT; i++) {
        if (RomEventFlagTest(ef, ROM_LIB_PA_FLAG_BASE + i)) {
            count++;
        }
    }
    return count;
}

/*
 * 0x08000D28: GetCompletionStars
 *   soulFlags: 0-terminated u16 array (vanilla BN4_STAR_SOUL_FLAGS at 0x08000DB4:
 *              RS = {0x17..0x1C, 0}, BM = {0x1D..0x22, 0}; requiredSouls = 6,
 *              or 12 for Violet Eclipse).
 */
void RomGetCompletionStars(const struct RomEventFlags *ef,
                           const struct RomLibraryChipMeta *chips,
                           u32 chipCount,
                           u8 versionIndex,
                           const u16 *soulFlags,
                           u32 requiredSouls,
                           struct RomCompletionStars *outStars) {
    u32 count = 0u;
    u32 mask = 0u;

    if (!outStars) {
        return;
    }
    outStars->count = 0u;
    outStars->mask = 0u;
    if (!ef) {
        return;
    }

    /* Bit 0x80: Story clear (flag 0x0500 = (5, 0)) */
    if (RomEventFlagTest(ef, 0x0500u)) {
        count++;
        mask |= 0x80u;
    }

    /* Bit 0x40: All Souls (BN4_STAR_SOUL_FLAGS, vanilla exact == 6) */
    if (soulFlags) {
        u32 ownedSouls = 0u;
        u32 i = 0u;
        while (soulFlags[i] != 0u) {
            if (RomEventFlagTest(ef, (u32)soulFlags[i])) {
                ownedSouls++;
            }
            i++;
        }
        if (ownedSouls == requiredSouls) {
            count++;
            mask |= 0x40u;
        }
    }

    /* Bit 0x20: Standard Library == 150 (0x96) */
    if (RomLibraryCountStandard(ef, chips, chipCount) == 150u) {
        count++;
        mask |= 0x20u;
    }

    /* Bit 0x10: Mega Library == 60 (0x3C) */
    if (RomLibraryCountMega(ef, chips, chipCount, versionIndex) == 60u) {
        count++;
        mask |= 0x10u;
    }

    /* Bit 0x08: Giga Library == 5 */
    if (RomLibraryCountGiga(ef, chips, chipCount, versionIndex) == 5u) {
        count++;
        mask |= 0x08u;
    }

    /* Bit 0x04: P.A. Library == 30 (0x1E) */
    if (RomLibraryCountPA(ef) == 30u) {
        count++;
        mask |= 0x04u;
    }

    /* Bit 0x02: BassXX / postgame (flag 0x006F = (0, 0x6F)) */
    if (RomEventFlagTest(ef, 0x006Fu)) {
        count++;
        mask |= 0x02u;
    }

    outStars->count = count;
    outStars->mask = mask;
}
