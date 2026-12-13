/*
 * core_folder_rom.c — ROM-traced Folder regular-chip rotation, pack sync & UI commit
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_02.s`):
 *   - 0x0802EF88  FoldersPromoteAllRegularChips
 *   - 0x0802EFB4  FolderPromoteRegularToTop
 *   - 0x0802EFE0  FoldersRestoreAllRegularChips
 *   - 0x0802F00C  FolderRestoreRegularFromTop
 *   - 0x08030698  FolderBackupAndDeductPack
 *   - 0x08030754  DebugGiveAllChips
 *   - 0x080307D4  FolderCommitFromUiEntries
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 7 routines.
 */

#include <string.h>
#include "modern_api.h"

/* 0x0802EFB4: rotates folder[0..regIdx] right by 1 so folder[regIdx] moves to folder[0] */
void RomFolderPromoteRegularToTop(u16 folder[30], u8 regIdx) {
    u16 saved;
    u32 i;

    if (!folder || regIdx == 0u || regIdx >= 30u) {
        return;
    }
    saved = folder[regIdx];
    for (i = (u32)regIdx; i > 0u; i--) {
        folder[i] = folder[i - 1u];
    }
    folder[0] = saved;
}

/* 0x0802F00C: inverse of 0x0802EFB4 — rotates folder[0..regIdx] left by 1 so folder[0] returns to regIdx */
void RomFolderRestoreRegularFromTop(u16 folder[30], u8 regIdx) {
    u16 saved;
    u32 i;

    if (!folder || regIdx == 0u || regIdx >= 30u) {
        return;
    }
    saved = folder[0];
    for (i = 0u; i < (u32)regIdx; i++) {
        folder[i] = folder[i + 1u];
    }
    folder[regIdx] = saved;
}

/* 0x0802EF88: promotes regular chips across folders 0, 1, 2 when regularSlot[f] != 0xFF */
void RomFoldersPromoteAllRegularChips(u16 folders[3][30], const u8 regularSlot[3]) {
    u32 f;

    if (!folders || !regularSlot) {
        return;
    }
    for (f = 0u; f < 3u; f++) {
        if (regularSlot[f] != 0xFFu) {
            RomFolderPromoteRegularToTop(folders[f], regularSlot[f]);
        }
    }
}

/* 0x0802EFE0: restores regular chips across folders 0, 1, 2 when regularSlot[f] != 0xFF */
void RomFoldersRestoreAllRegularChips(u16 folders[3][30], const u8 regularSlot[3]) {
    u32 f;

    if (!folders || !regularSlot) {
        return;
    }
    for (f = 0u; f < 3u; f++) {
        if (regularSlot[f] != 0xFFu) {
            RomFolderRestoreRegularFromTop(folders[f], regularSlot[f]);
        }
    }
}

/*
 * 0x08030698: copies 0xF00-byte pack (320 * 12 B) into backupOut (if non-NULL),
 * then deducts 1 from pack[chipId][codeSlot] for every entry across folderCount * 30 slots.
 * Folder entry layout: u16 = chipId (bits 0..8) | (code << 9).
 */
void RomFolderBackupAndDeductPack(u8 pack[320][12],
                                  u8 backupOut[320][12],
                                  const u16 *foldersFlat,
                                  u8 folderCount,
                                  const u8 chipCodes[][4],
                                  u32 chipCount) {
    u32 totalSlots;
    u32 idx;

    if (!pack || !foldersFlat || !chipCodes) {
        return;
    }
    if (backupOut) {
        memcpy(backupOut, pack, 320u * 12u);
    }
    totalSlots = (u32)folderCount * 30u;
    for (idx = 0u; idx < totalSlots; idx++) {
        u16 entry = foldersFlat[idx];
        u32 chipId = (u32)(entry & 0x01FFu);
        u8 code = (u8)(entry >> 9);
        u32 slot;

        if (chipId >= chipCount || chipId >= 320u) {
            continue;
        }
        for (slot = 0u; slot < 4u; slot++) {
            if (chipCodes[chipId][slot] == code) {
                pack[chipId][slot] = (u8)(pack[chipId][slot] - 1u);
                break;
            }
        }
    }
}

/*
 * 0x08030754: walks chipId = maxId (0x138) down to 1; for Library-listed chips
 * matching the version (or Secret bit 0x01), invokes giveFn(chipId, code, 30)
 * for each valid code slot 3..0 (code != 0xFF).
 */
u32 RomDebugGiveAllChips(const struct RomLibraryChipMeta *meta,
                         const u8 chipCodes[][4],
                         u32 chipCount,
                         u8 versionIndex,
                         void (*giveFn)(u16 chipId, u8 code, u8 count, void *ctx),
                         void *ctx) {
    u32 granted = 0u;
    u32 id;

    if (!meta || !chipCodes || !giveFn || chipCount <= 1u) {
        return 0u;
    }
    id = chipCount - 1u;
    if (id > 0x0138u) {
        id = 0x0138u;
    }
    while (id >= 1u) {
        u8 f09 = meta[id].flags09;
        u8 f16 = meta[id].flags16;
        u32 allowed = 0u;

        if ((f09 & 0x40u) != 0u) {
            if ((f16 & 0x01u) != 0u) {
                allowed = 1u;
            } else {
                u8 exclBit = versionIndex != 0u ? 0x04u : 0x08u;
                allowed = (f16 & exclBit) == 0u ? 1u : 0u;
            }
        }
        if (allowed) {
            s32 slot;
            for (slot = 3; slot >= 0; slot--) {
                u8 code = chipCodes[id][slot];
                if (code != 0xFFu) {
                    giveFn((u16)id, code, 0x1Eu, ctx);
                    granted++;
                }
            }
        }
        id--;
    }
    return granted;
}

/* 0x080307D4: commits 30 UI entries (0x20-byte stride, u16 at +0) back into folder[0..29] */
void RomFolderCommitFromUiEntries(u16 folder[30], const u8 uiEntries[30][0x20]) {
    u32 i;

    if (!folder || !uiEntries) {
        return;
    }
    for (i = 0u; i < 30u; i++) {
        u16 lo = (u16)uiEntries[i][0];
        u16 hi = (u16)uiEntries[i][1];
        folder[i] = (u16)(lo | (u16)(hi << 8));
    }
}
