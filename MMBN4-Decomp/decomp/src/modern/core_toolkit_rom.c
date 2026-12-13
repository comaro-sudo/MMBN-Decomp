/*
 * core_toolkit_rom.c — ROM-traced Toolkit init & Save-Block Relocation engine
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`):
 *   - 0x080060CC  InitToolkit          (dat_080060E8: 16 fixed engine slots)
 *   - 0x08006128  RelocateSaveBlock    (13 ROM callers; memmove 0x3CF0 B + rebuild 23 ptrs)
 *   - 0x0800616A  RebuildSavePointers  (dat_080061AC: 23 save-slot offsets)
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 3 routines.
 */

#include <string.h>
#include "modern_api.h"

#define ROM_SAVE_BLOCK_SIZE  0x3CF0u
#define ROM_SAVE_SHIFT_MASK  0x01FCu /* 0xFE << 1: 4-byte aligned shift in 0..0x1FC */

/* dat_080060E8: 16 fixed EWRAM/IWRAM addresses copied into gToolkit[0..15] */
static const u32 sFixedToolkitAddrs[16] = {
    0x0200A7E0u, /* +0x00 MainState */
    0x0200A700u, /* +0x04 JoypadState */
    0x0200B150u, /* +0x08 Video / DISPCNT shadow */
    0x0200A380u, /* +0x0C */
    0x0200AA20u, /* +0x10 */
    0x0200A430u, /* +0x14 */
    0x02035810u, /* +0x18 Battle state */
    0x02010BC0u, /* +0x1C */
    0x0200A220u, /* +0x20 */
    0x0200A6B8u, /* +0x24 Frame counter */
    0x03000000u, /* +0x28 IWRAM buffer */
    0x0200A500u, /* +0x2C */
    0x02039A10u, /* +0x30 */
    0x0200A450u, /* +0x34 */
    0x0200A6C0u, /* +0x38 */
    0x02001460u  /* +0x3C Tournaments */
};

/* dat_080061AC: BN4_SAVE_SLOT_OFFSETS (23 relocatable save-block offsets) */
static const u32 sSaveSlotOffsets[23] = {
    0x00000000u, /*  0: +0x40 GameState */
    0x00000084u, /*  1: +0x44 ProgressState */
    0x00000118u, /*  2: +0x48 EventFlags */
    0x000004FCu, /*  3: +0x4C Folders */
    0x000005B4u, /*  4: +0x50 ChipPack */
    0x000014B8u, /*  5: +0x54 Items */
    0x0000164Cu, /*  6: +0x58 ShopStock */
    0x00002410u, /*  7: +0x5C NaviCustGrid */
    0x00002434u, /*  8: +0x60 NaviCustPlaced */
    0x00002500u, /*  9: +0x64 NaviCustBugs */
    0x00002514u, /* 10: +0x68 ActiveModCard */
    0x00002518u, /* 11: +0x6C MaxHpBonus */
    0x0000251Cu, /* 12: +0x70 ModCardSlots */
    0x0000252Cu, /* 13: +0x74 MysteryData */
    0x00002D30u, /* 14: +0x78 NaviStats */
    0x00002F34u, /* 15: +0x7C NaviAi */
    0x00003638u, /* 16: +0x80 ItemKeys */
    0x000037CCu, /* 17: +0x84 ChipKeysMirror */
    0x000039D0u, /* 18: +0x88 ChipKeys */
    0x00003BD4u, /* 19: +0x8C ZennyShadow */
    0x00003BDCu, /* 20: +0x90 BugFragShadow */
    0x00003BE4u, /* 21: +0x94 ByteShadows */
    0x00003CE8u  /* 22: +0x98 NaviStatShadow */
};

/* 0x080060CC: copies the 16 fixed GBA engine addresses into fixedAddrsOut[0..15] */
void RomToolkitInitFixedAddrs(u32 fixedAddrsOut[16]) {
    if (!fixedAddrsOut) {
        return;
    }
    memcpy(fixedAddrsOut, sFixedToolkitAddrs, sizeof(sFixedToolkitAddrs));
}

u32 RomToolkitSaveSlotOffset(u32 slotIndex) {
    if (slotIndex >= 23u) {
        return 0u;
    }
    return sSaveSlotOffsets[slotIndex];
}

/* 0x0800616A: RebuildSavePointers — computes 23 host pointers from base + (shift & 0x1FC) */
void RomToolkitRebuildSavePointers(u8 *saveRegionBase,
                                   u32 saveShift,
                                   void *savePtrsOut[23]) {
    u32 masked;
    u32 i;

    if (!saveRegionBase || !savePtrsOut) {
        return;
    }
    masked = saveShift & ROM_SAVE_SHIFT_MASK;
    for (i = 0u; i < 23u; i++) {
        savePtrsOut[i] = saveRegionBase + masked + sSaveSlotOffsets[i];
    }
}

/*
 * 0x08006128: RelocateSaveBlock
 *   saveRegionBase must have at least (0x1FC + 0x3CF0 = 0x3EEC) bytes.
 *   Moves 0x3CF0 bytes from oldShift to (rngValue & 0x1FC), updates *ioSaveShift,
 *   and rebuilds all 23 save-slot pointers in savePtrsOut[0..22].
 */
u32 RomToolkitRelocateSaveBlock(u8 *saveRegionBase,
                                u32 *ioSaveShift,
                                u32 rngValue,
                                void *savePtrsOut[23]) {
    u32 oldShift;
    u32 newShift;

    if (!saveRegionBase || !ioSaveShift || !savePtrsOut) {
        return 0u;
    }
    oldShift = (*ioSaveShift) & ROM_SAVE_SHIFT_MASK;
    newShift = rngValue & ROM_SAVE_SHIFT_MASK;
    *ioSaveShift = newShift;
    if (newShift != oldShift) {
        memmove(saveRegionBase + newShift,
                saveRegionBase + oldShift,
                ROM_SAVE_BLOCK_SIZE);
    }
    RomToolkitRebuildSavePointers(saveRegionBase, newShift, savePtrsOut);
    return newShift;
}
