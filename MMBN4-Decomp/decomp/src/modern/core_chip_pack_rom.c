/*
 * core_chip_pack_rom.c — ROM-traced ChipPack (320 x 12B) & SP/DS Navi chip power tiers
 *
 * Directly translated from MMBN4 US (RS/BM) code_01.s:
 *   0x0801913E  ChipGive           (add to pack slot, clamped at 99)
 *   0x080191E2  ChipPackTake       (0=ok, 1=empty, 2=insufficient)
 *   0x08019214  ChipPackCount      (single chipId + codeSlot 0..3)
 *   0x0801922C  ChipPackCountById  (sum of 4 code slots)
 *   0x080192A8  ChipPackInit       (zero 320 x 12B = 0xF00 bytes)
 *   0x0801949E  BN4_SP_POWER       (10 BCD deletion-time thresholds 0x1000..0x2800 -> tier 0..10)
 *   0x08019518  BN4_DS_POWER       (DarkHole count clamped at 10 -> column 10 - holes)
 */

#include <string.h>
#include "modern_api.h"

/* 0x080194F0: 10 BCD deletion-time thresholds (10.00s..28.00s in 2s steps) */
static const u32 kRomSpBcdLimits[10] = {
    0x1000u, 0x1200u, 0x1400u, 0x1600u, 0x1800u,
    0x2000u, 0x2200u, 0x2400u, 0x2600u, 0x2800u
};

/* 0x080192A8: ChipPackInit */
void RomChipPackInit(struct RomChipPack *pack) {
    if (!pack) {
        return;
    }
    memset(pack, 0, sizeof(*pack));
}

/* 0x0801913E: ChipGive (clamped at 99 per code slot) */
u32 RomChipPackGive(struct RomChipPack *pack, u32 chipId, u32 codeSlot, u8 qty) {
    u32 cur;

    if (!pack || chipId >= 320u || codeSlot >= 4u) {
        return 0u;
    }
    cur = (u32)pack->entries[chipId].counts[codeSlot] + (u32)qty;
    if (cur > 99u) {
        cur = 99u;
    }
    pack->entries[chipId].counts[codeSlot] = (u8)cur;
    return cur;
}

/* 0x080191E2: ChipPackTake (returns 0=ok, 1=already empty, 2=insufficient) */
u32 RomChipPackTake(struct RomChipPack *pack, u32 chipId, u32 codeSlot, u8 qty) {
    u8 cur;

    if (!pack || chipId >= 320u || codeSlot >= 4u) {
        return 1u;
    }
    cur = pack->entries[chipId].counts[codeSlot];
    if (cur == 0u) {
        return 1u;
    }
    if (cur < qty) {
        return 2u;
    }
    pack->entries[chipId].counts[codeSlot] = (u8)(cur - qty);
    return 0u;
}

/* 0x08019214: ChipPackCount */
u8 RomChipPackCount(const struct RomChipPack *pack, u32 chipId, u32 codeSlot) {
    if (!pack || chipId >= 320u || codeSlot >= 4u) {
        return 0u;
    }
    return pack->entries[chipId].counts[codeSlot];
}

/* 0x0801922C: ChipPackCountById */
u32 RomChipPackCountById(const struct RomChipPack *pack, u32 chipId) {
    const u8 *c;

    if (!pack || chipId >= 320u) {
        return 0u;
    }
    c = pack->entries[chipId].counts;
    return (u32)c[0] + (u32)c[1] + (u32)c[2] + (u32)c[3];
}

/* 0x0801949E: BN4_SP_POWER column lookup (0 = fastest <= 10s, 10 = slowest > 28s) */
u32 RomSpChipPowerTier(u16 bestDeletionFrames, u8 forceMidTier) {
    u32 bcd;
    u32 tier;

    if (forceMidTier != 0u) {
        return 5u;
    }
    bcd = RomBcdTime((s32)bestDeletionFrames);
    for (tier = 0u; tier < 10u; ++tier) {
        if ((s32)bcd <= (s32)kRomSpBcdLimits[tier]) {
            return tier;
        }
    }
    return 10u;
}

/* 0x08019518: BN4_DS_POWER column lookup (0 = 10+ DarkHoles, 10 = 0 DarkHoles) */
u32 RomDsChipPowerColumn(u32 totalDarkHoles) {
    if (totalDarkHoles > 10u) {
        totalDarkHoles = 10u;
    }
    return 10u - totalDarkHoles;
}
