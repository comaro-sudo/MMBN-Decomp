/*
 * core_panel_grid_rom.c — ROM-traced 8x5 Padded Battle Panel Grid Accessors (0x0203AC70)
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`, 200+ ROM callers):
 *   - 0x0800A3D8 / 0x08009ABC  GetPanelPtr          (105 ROM callers; 1<=col<=6, 1<=row<=3 -> (row<<3)+col)
 *   - 0x08009A78               PanelWriteFlags
 *   - 0x08009A86               PanelGetFlags        (92 ROM callers)
 *   - 0x08009A98               PanelSetFlags
 *   - 0x08009AAA               PanelClearFlags
 *   - 0x08009A38               PanelSnapshotTypesAndOwners (40 slots -> type[40], owner[40])
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 6 routines.
 */

#include "modern_api.h"

/* 0x0800A3D8 / 0x08009ABC: returns pointer to panel (col, row) in 8x5 padded grid, or NULL if OOB */
struct RomPanelGridCell *RomPanelGridGetPtr(struct RomPanelGridCell grid[40], s32 col, s32 row) {
    if (!grid) {
        return 0;
    }
    if ((u32)(col - 1) >= 6u || (u32)(row - 1) >= 3u) {
        return 0;
    }
    return &grid[((u32)row << 3) + (u32)col];
}

const struct RomPanelGridCell *RomPanelGridGetConstPtr(const struct RomPanelGridCell grid[40],
                                                   s32 col,
                                                   s32 row) {
    if (!grid) {
        return 0;
    }
    if ((u32)(col - 1) >= 6u || (u32)(row - 1) >= 3u) {
        return 0;
    }
    return &grid[((u32)row << 3) + (u32)col];
}

/* 0x08009A78: writes panel->flags (+0x04) if in bounds */
void RomPanelGridWriteFlags(struct RomPanelGridCell grid[40], s32 col, s32 row, u32 flags) {
    struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);
    if (p) {
        p->flags = flags;
    }
}

/* 0x08009A86: returns panel->flags (+0x04), or 0 if OOB */
u32 RomPanelGridGetFlags(const struct RomPanelGridCell grid[40], s32 col, s32 row) {
    const struct RomPanelGridCell *p = RomPanelGridGetConstPtr(grid, col, row);
    return p ? p->flags : 0u;
}

/* 0x08009A98: sets bits in panel->flags */
void RomPanelGridSetFlags(struct RomPanelGridCell grid[40], s32 col, s32 row, u32 mask) {
    struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);
    if (p) {
        p->flags |= mask;
    }
}

/* 0x08009AAA: clears bits in panel->flags */
void RomPanelGridClearFlags(struct RomPanelGridCell grid[40], s32 col, s32 row, u32 mask) {
    struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);
    if (p) {
        p->flags &= ~mask;
    }
}

/* 0x08009A38: snapshots all 40 panel type (+0) and owner (+1) bytes into parallel 40-byte arrays */
void RomPanelGridSnapshotTypesAndOwners(const struct RomPanelGridCell grid[40],
                                        u8 typesOut[40],
                                        u8 ownersOut[40]) {
    u32 i;

    if (!grid) {
        return;
    }
    for (i = 0u; i < 40u; i++) {
        if (typesOut) {
            typesOut[i] = grid[i].type;
        }
        if (ownersOut) {
            ownersOut[i] = grid[i].owner;
        }
    }
}
