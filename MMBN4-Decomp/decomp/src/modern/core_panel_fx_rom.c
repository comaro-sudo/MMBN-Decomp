#include "modern_api.h"

/*
 * core_panel_fx_rom.c
 *
 * ROM-traced Panel Blink/Flash buffers (0x02037B36, 0x28 + 0x28 bytes),
 * floor predicate (BN4_ON_FLOOR), pattern panel highlighter (BN4_PANEL_PATTERN),
 * and side/type panel counter (BN4_PANEL_COUNT) from MMBN4 (RS/BM):
 *   - 0x08009E38 (sub_08009E38): RomPanelBlinkSet / BN4_PANEL_BLINK_SET (8 callers)
 *   - 0x08009E5C (sub_08009E5C): RomPanelBlinkSetBit40 (0 direct bl)
 *   - 0x08009E74 (sub_08009E74): RomPanelBlinkClearBit40 (6 callers)
 *   - 0x08009ECC (sub_08009ECC): RomActorOnFloor / BN4_ON_FLOOR (30 callers; 14 CPSR Z-flag)
 *   - 0x08009ED8 (sub_08009ED8): RomPanelIsFloor (16 callers; 14 CPSR Z-flag)
 *   - 0x08009EE4/9EF6: RomPanelHighlightPattern / BN4_PANEL_PATTERN (21 callers)
 *   - 0x08009F40 (sub_08009F40): RomPanelCountByTypeAndSide / BN4_PANEL_COUNT (4 callers)
 *
 * Total: 85 ROM callers (28 CPSR Z-flag callers on sub_08009ECC/9ED8).
 */

/* sub_08009E38 (BN4_PANEL_BLINK_SET):
 * blinkTypes[row*8 + col] = (old & 0xF0) | (panelType | 0x80)
 * blinkSides[row*8 + col] = side | 0x80 */
void RomPanelBlinkSet(u8 blinkTypes[40],
                      u8 blinkSides[40],
                      u8 col,
                      u8 row,
                      u8 panelType,
                      u8 side)
{
    u32 idx = ((u32)row << 3) + (u32)col;
    if (idx >= 40u) {
        return;
    }
    if (blinkTypes) {
        blinkTypes[idx] = (u8)((blinkTypes[idx] & 0xF0u) | (panelType | 0x80u));
    }
    if (blinkSides) {
        blinkSides[idx] = (u8)(side | 0x80u);
    }
}

/* sub_08009E5C: set bit 0x40 in blinkTypes[row*8 + col] */
void RomPanelBlinkSetBit40(u8 blinkTypes[40], u8 col, u8 row)
{
    u32 idx = ((u32)row << 3) + (u32)col;
    if (blinkTypes && idx < 40u) {
        blinkTypes[idx] |= 0x40u;
    }
}

/* sub_08009E74: clear bit 0x40 in blinkTypes[row*8 + col] */
void RomPanelBlinkClearBit40(u8 blinkTypes[40], u8 col, u8 row)
{
    u32 idx = ((u32)row << 3) + (u32)col;
    if (blinkTypes && idx < 40u) {
        blinkTypes[idx] &= (u8)~0x40u;
    }
}

/* sub_08009ED8: returns (panelFlags & 0x10) (0x10 if floor, 0 otherwise).
 * CPSR contract (14/16 callers branch on Z): Z=1 when 0, Z=0 when 0x10. */
u32 RomPanelGridIsFloor(const struct RomPanelGridCell grid[40], s32 col, s32 row)
{
    return RomPanelGridGetFlags(grid, col, row) & 0x10u;
}

/* sub_08009ECC (BN4_ON_FLOOR): check actor's own panel (+0x12, +0x13) for floor bit 0x10.
 * CPSR contract (14/30 callers branch on Z): Z=1 when 0, Z=0 when 0x10. */
u32 RomActorOnFloor(const struct RomPanelGridCell grid[40], u8 actorCol, u8 actorRow)
{
    return RomPanelGridIsFloor(grid, (s32)actorCol, (s32)actorRow);
}

/* sub_08009EF6 (BN4_PANEL_PATTERN): walk 0x7F-terminated (s8 dx, s8 dy) pattern
 * centered at (col, row) with side facing (side == 0 ? +1 : -1), highlighting each
 * panel via RomPanelHighlight (sub_08009DA0). Returns count of highlighted cells. */
u32 RomPanelHighlightPattern(u8 highlightMap[40],
                             s32 col,
                             s32 row,
                             const s8 *patternPairs,
                             u8 side)
{
    s32 dir = (side == 0u) ? 1 : -1;
    u32 count = 0u;
    u32 i = 0u;

    if (!highlightMap || !patternPairs) {
        return 0u;
    }

    while (i < 64u) {
        s8 dx = patternPairs[i * 2u];
        s8 dy;
        s32 tc;
        s32 tr;
        if ((u8)dx == 0x7Fu) {
            break;
        }
        dy = patternPairs[i * 2u + 1u];
        tc = col + (s32)dx * dir;
        tr = row + (s32)dy;
        RomPanelHighlight(highlightMap, tc, tr);
        count++;
        i++;
    }
    return count;
}

/* sub_08009F40 (BN4_PANEL_COUNT): count playable panels (col 1..6, row 1..3)
 * with cell->owner == side && cell->type == panelType. */
u32 RomPanelCountByTypeAndSide(const struct RomPanelGridCell grid[40],
                               u8 panelType,
                               u8 side)
{
    u32 count = 0u;
    s32 r;
    s32 c;

    if (!grid) {
        return 0u;
    }

    for (r = 1; r <= 3; r++) {
        for (c = 1; c <= 6; c++) {
            const struct RomPanelGridCell *cell = &grid[((u32)r << 3) + (u32)c];
            if (cell->owner == side && cell->type == panelType) {
                count++;
            }
        }
    }
    return count;
}
