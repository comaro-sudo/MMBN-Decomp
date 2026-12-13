/*
 * core_panel_mut_rom.c — ROM-traced Battle Panel Mutation, Highlight & AreaGrab Timer Arm
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`, 0x08009C4C..0x08009E36):
 *   - 0x08009C4C / 0x08009CAC  PanelBreakOrCrack        (with/without Metal guard 0x20000)
 *   - 0x08009D68               PanelMakePoison          (type 4, flags |= 0x114)
 *   - 0x08009DA0               BN4_HIGHLIGHT_PANEL      (46 ROM callers; 0x02037ABE)
 *   - 0x08009DC4               BN4_SET_PANEL_TYPE       (type != 0 -> type, timer12 = 0xBE)
 *   - 0x08009DE6               PanelSetTypeIfNormal     (type == 2 -> newType)
 *   - 0x08009E00               PanelSetOwner            (type != 0 -> owner, blinkTimer = 0)
 *   - 0x08009E22               AreaArmColStealTimer     (sets colTimers[col-1].stealTimer = 1800)
 */

#include "modern_api.h"

#define ROM_PANEL_AREAGRAB_FRAMES 0x0708u /* 1800 frames (30s at 60fps) */
#define ROM_PANEL_TYPE_TIMER      0x00BEu /* 190 frames */

/* 0x08009C4C (respectMetal=1) / 0x08009CAC (respectMetal=0) */
u32 RomPanelBreakOrCrack(struct RomPanelGridCell grid[40],
                         s32 col,
                         s32 row,
                         u8 respectMetal) {
    struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);
    u32 f;

    if (!p) {
        return 0u;
    }
    f = p->flags;
    if ((f & 0x00000010u) == 0u) {
        return 0u;
    }
    if (respectMetal && (f & 0x00020000u) != 0u) {
        return 0u;
    }
    if ((f & 0x0F8A0080u) == 0u) {
        p->flags = (f & ~0x00023F5Fu) + 1u;
        p->type = 1u; /* Broken */
    } else {
        p->flags = ((f | 0x40u) & ~0x00023F0Fu) + 3u;
        p->type = 3u; /* Cracked */
    }
    return 1u;
}

/* 0x08009D68: converts floor panel to Poison (type 4) */
u32 RomPanelMakePoison(struct RomPanelGridCell grid[40], s32 col, s32 row) {
    struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);

    if (!p || (p->flags & 0x00000010u) == 0u) {
        return 0u;
    }
    p->flags = (p->flags & ~0x00023F5Fu) | 0x00000114u;
    p->type = 4u;
    return 1u;
}

/* 0x08009DA0: BN4_HIGHLIGHT_PANEL (46 ROM callers) */
void RomPanelHighlight(u8 highlightMap[40], s32 col, s32 row) {
    if (!highlightMap || !RomPanelInBounds(col, row)) {
        return;
    }
    highlightMap[((u32)row << 3) + (u32)col] = 1u;
}

/* 0x08009DC4: BN4_SET_PANEL_TYPE — sets type and arms timer12 = 0xBE if type != 0 */
u32 RomPanelSetType(struct RomPanelGridCell grid[40], s32 col, s32 row, u8 newType) {
    struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);

    if (!p || p->type == 0u) {
        return 0u;
    }
    p->type = newType;
    /* panel[+0x12] = rest[+0x0A..+0x0B] */
    p->rest[10] = (u8)(ROM_PANEL_TYPE_TIMER & 0xFFu);
    p->rest[11] = (u8)(ROM_PANEL_TYPE_TIMER >> 8);
    return 1u;
}

/* 0x08009DE6: changes panel type only if currently Normal (type == 2) */
u32 RomPanelSetTypeIfNormal(struct RomPanelGridCell grid[40], s32 col, s32 row, u8 newType) {
    struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);

    if (!p || p->type != 2u) {
        return 0u;
    }
    p->type = newType;
    return 1u;
}

/* 0x08009E00: sets panel owner & clears 90-frame blink timer if type != 0 */
u32 RomPanelSetOwner(struct RomPanelGridCell grid[40], s32 col, s32 row, u8 newOwner) {
    struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);

    if (!p || p->type == 0u) {
        return 0u;
    }
    p->owner = newOwner;
    p->rest[8] = 0u;
    p->rest[9] = 0u;
    return 1u;
}

/* 0x08009E22: arms AreaGrab steal timer for column (1..6) to 1800 frames (0x0708) */
void RomAreaArmColStealTimer(struct RomAreaColTimer colTimers[6], s32 col) {
    if (!colTimers || col < 1 || col > 6) {
        return;
    }
    colTimers[col - 1].stealTimer = ROM_PANEL_AREAGRAB_FRAMES;
}
