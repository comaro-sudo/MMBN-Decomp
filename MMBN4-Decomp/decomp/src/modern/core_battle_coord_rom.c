/*
 * core_battle_coord_rom.c — ROM-traced Battle Panel <-> World Coordinate Transforms
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`, 762 ROM callers):
 *   - 0x0800AB14  BattleActorGetPanelFromWorld     (3 callers)
 *   - 0x0800AB20  BattleWorldToPanel               (21 callers; 40x24 px panels)
 *   - 0x0800AB3E  BattlePanelToWorld               (184 callers; Q16.16 panel centers)
 *   - 0x0800AB64  BattleActorSyncWorldFromPanel    (354 callers)
 *   - 0x0800AB74  BattleActorSyncPanelFromWorld    (146 callers)
 *   - 0x0800AB88 / 0x0800AB8A  BattleSideFacingDir (54 callers; side 0 -> +1, side 1 -> -1)
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 6 routines.
 */

#include "modern_api.h"

#define ROM_PANEL_WIDTH_PX   40  /* 0x28 */
#define ROM_PANEL_HEIGHT_PX  24  /* 0x18 */
#define ROM_WORLD_ORIGIN_X   ((s32)0xFF740000u) /* -140.0 in Q16.16 */
#define ROM_WORLD_ORIGIN_Y   ((s32)0xFFEC0000u) /*  -20.0 in Q16.16 */

/* 0x0800AB20: converts Q16.16 (worldX, worldY) -> 1-based panel (col, row) */
void RomBattleWorldToPanel(s32 worldX, s32 worldY, s32 *outCol, s32 *outRow) {
    s32 col = ((worldX >> 16) + 0xA0) / ROM_PANEL_WIDTH_PX;
    s32 row = ((worldY >> 16) + 0x20) / ROM_PANEL_HEIGHT_PX;

    if (outCol) {
        *outCol = col;
    }
    if (outRow) {
        *outRow = row;
    }
}

/* 0x0800AB3E: converts signed 8-bit panel (col, row) -> Q16.16 center (worldX, worldY) */
void RomBattlePanelToWorld(s8 col, s8 row, s32 *outWorldX, s32 *outWorldY) {
    s32 wx = (s32)((u32)((s32)col * ROM_PANEL_WIDTH_PX) << 16) + ROM_WORLD_ORIGIN_X;
    s32 wy = (s32)((u32)((s32)row * ROM_PANEL_HEIGHT_PX) << 16) + ROM_WORLD_ORIGIN_Y;

    if (outWorldX) {
        *outWorldX = wx;
    }
    if (outWorldY) {
        *outWorldY = wy;
    }
}

/* 0x0800AB64: updates (worldX, worldY) from (panelX, panelY) */
void RomBattleActorSyncWorldFromPanel(s8 panelX, s8 panelY, s32 *outWorldX, s32 *outWorldY) {
    RomBattlePanelToWorld(panelX, panelY, outWorldX, outWorldY);
}

/* 0x0800AB74: updates (panelX, panelY) from (worldX, worldY) */
void RomBattleActorSyncPanelFromWorld(s32 worldX, s32 worldY, u8 *outPanelX, u8 *outPanelY) {
    s32 col = 0;
    s32 row = 0;

    RomBattleWorldToPanel(worldX, worldY, &col, &row);
    if (outPanelX) {
        *outPanelX = (u8)col;
    }
    if (outPanelY) {
        *outPanelY = (u8)row;
    }
}

/* 0x0800AB8A: side 0 -> +1 (right), side 1 -> -1 (left) */
s32 RomBattleSideFacingDir(u8 side) {
    return -(((s32)side << 1) - 1);
}
