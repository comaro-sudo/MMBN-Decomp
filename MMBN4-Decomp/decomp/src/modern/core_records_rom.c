/*
 * core_records_rom.c — ROM-traced Chip/Enemy Record Accessors & Folder Entry Codec
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_01.s`, 157 ROM callers):
 *   - 0x080190D0  BN4_GET_CHIP           (142 callers; 0x2C-byte chip records at dat_080197EC)
 *   - 0x08011878  BN4_ENEMY_RECORD       (11 callers; 0x0C-byte enemy records at dat_08011888)
 *   - 0x080190E0  LoadPresetFolderToSlot (2 callers; copies 30 u16 entries + grants each chip)
 *   - 0x0801910C  ResetChipSelectHistory (1 caller; 0x100-byte 0xFF fill + count = 0)
 *   - 0x08019130  UnpackFolderEntry      (1 caller; chipId = entry & 0x1FF, code = entry >> 9)
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 5 routines.
 */

#include <string.h>
#include "modern_api.h"

/* 0x080190D0: returns pointer to chipId * 0x2C inside chipTable */
const struct RomChipRecord44 *RomGetChipRecord(const struct RomChipRecord44 *chipTable,
                                               u32 chipCount,
                                               u16 chipId) {
    if (!chipTable || (u32)chipId >= chipCount) {
        return 0;
    }
    return &chipTable[chipId];
}

/* 0x080190D0 (GBA address form, cprep4 B5): tableBaseAddr + chipId * 0x2C (no u16/count cap) */
u32 RomGbaChipRecordAddr(u32 tableBaseAddr, u32 chipId) {
    return tableBaseAddr + chipId * 0x2Cu;
}

/* 0x08011878: returns pointer to enemyId * 0x0C inside enemyTable */
const struct RomEnemyRecord12 *RomGetEnemyRecord(const struct RomEnemyRecord12 *enemyTable,
                                                 u32 enemyCount,
                                                 u16 enemyId) {
    if (!enemyTable || (u32)enemyId >= enemyCount) {
        return 0;
    }
    return &enemyTable[enemyId];
}

/* Extracts 12-bit HP (bits 0..11) and 4-bit element (bits 12..15) from RomEnemyRecord12.hpElem */
u16 RomEnemyRecordGetHP(const struct RomEnemyRecord12 *rec) {
    return rec ? (u16)(rec->hpElem & 0x0FFFu) : 0u;
}

u8 RomEnemyRecordGetElement(const struct RomEnemyRecord12 *rec) {
    return rec ? (u8)((rec->hpElem >> 12) & 0x0Fu) : 0u;
}

/* 0x08019130: unpacks u16 folder entry -> (chipId = entry & 0x1FF, code = entry >> 9) */
void RomUnpackFolderEntry(u16 packedEntry, u16 *outChipId, u8 *outCode) {
    if (outChipId) {
        *outChipId = (u16)(packedEntry & 0x01FFu);
    }
    if (outCode) {
        *outCode = (u8)(packedEntry >> 9);
    }
}

u16 RomPackFolderEntry(u16 chipId, u8 code) {
    return (u16)((chipId & 0x01FFu) | ((u16)code << 9));
}

/* 0x0801910C: fills 0x100-byte history buffer with 0xFF and resets *ioCount = 0 */
void RomResetChipSelectHistory(u8 historyBuf[0x100], u8 *ioCount) {
    if (historyBuf) {
        memset(historyBuf, 0xFF, 0x100u);
    }
    if (ioCount) {
        *ioCount = 0u;
    }
}

/* 0x080190E0: copies 30-chip preset into folderOut and invokes grantFn(chipId, code, 1) per chip */
void RomLoadPresetFolderToSlot(u16 folderOut[30],
                               const u16 presetFolder[30],
                               void (*grantFn)(u16 chipId, u8 code, u8 count, void *ctx),
                               void *ctx) {
    u32 i;

    if (!folderOut || !presetFolder) {
        return;
    }
    memcpy(folderOut, presetFolder, 30u * sizeof(u16));
    if (grantFn) {
        for (i = 0u; i < 30u; i++) {
            u16 chipId = 0u;
            u8 code = 0u;
            RomUnpackFolderEntry(folderOut[i], &chipId, &code);
            grantFn(chipId, code, 1u, ctx);
        }
    }
}
