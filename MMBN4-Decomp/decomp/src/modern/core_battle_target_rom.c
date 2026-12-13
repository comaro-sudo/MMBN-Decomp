/*
 * core_battle_target_rom.c — ROM-traced AI & Chip Panel Targeting Helpers
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s (0x0800F734..0x0800FC94):
 *   0x0800F734  BN4_RANDOM_PANEL       (53 callers; dat_0800F770 masks)
 *   0x0800F83C  PickRandomRelPattern   (25 callers; signed (dx,dy) list terminated by dx==0x7F)
 *   0x0800F8AC  PickRandomAbsList      (unsigned (x,y) list terminated by x==0x7F)
 *   0x0800FA0C  PickRandomPanelNearestEnemyRow (dat_0800FA7C + dat_0800FA84)
 *   0x0800FA94  PickRandomAdjVertical  (dat_0800FAC8 {(0,-1),(0,+1)} + dat_0800FAB8)
 *   0x0800FAD0  BN4_RANDOM_FREE_PANEL  (via RomPanelCollectFrontlineOwned)
 *   0x0800FAF6  PickRandomEnemyPanel   (dat_0800FB2C: 0x00200000 / 0x00400000)
 *   0x0800FC48  BN4_ROW_PANEL_ACROSS   (dat_0800FC84 -> fallback dat_0800FC94)
 *
 * All 10 mask tables verified byte-identical between RS and BM US ROMs.
 */

#include "modern_api.h"

/* 0x0800F770 / 0x0800FA84 / 0x0800FAB8: walkable-own-panel masks [side][req, forbid] */
static const u32 s_walkableMasks[2][2] = {
    { 0x00000010u, 0x0F8800A0u },
    { 0x00000030u, 0x0F880080u }
};

/* 0x0800FA7C: enemy-presence flags by actor side */
static const u32 s_enemyDetectMask[2] = { 0x04000000u, 0x08000000u };

/* 0x0800FB2C: enemy-occupied panel masks [side][req, forbid] */
static const u32 s_enemyPanelMasks[2][2] = {
    { 0x00200000u, 0x00000000u },
    { 0x00400000u, 0x00000000u }
};

/* 0x0800FC84 / 0x0800FC94: BN4_ROW_PANEL_ACROSS primary & fallback masks */
static const u32 s_rowAcrossPrimary[2][2] = {
    { 0x00200020u, 0x00000000u },
    { 0x00400000u, 0x00000020u }
};
static const u32 s_rowAcrossFallback[2][2] = {
    { 0x00000020u, 0x00000000u },
    { 0x00000000u, 0x00000020u }
};

/* 0x0800FAC8: vertical neighbor offsets {(0,-1), (0,+1), terminator 0x7F} */
static const s8 s_verticalOffsets[6] = { 0, -1, 0, 1, 0x7F, 0 };

static void unpack_xy(u8 packed, s32 *outX, s32 *outY) {
    if (outX) {
        *outX = (s32)(packed & 0x07u);
    }
    if (outY) {
        *outY = (s32)((packed >> 4) & 0x0Fu);
    }
}

static u32 panel_flags_checked(const struct RomPanelGrid *g, s32 x, s32 y) {
    if (!g || !RomPanelInBounds(x, y)) {
        return 0u;
    }
    return g->cells[y - 1][x - 1].flags;
}

/* 0x0800F734: BN4_RANDOM_PANEL (falls back to curX, curY if no candidate) */
u32 RomBattlePickRandomPanel(const struct RomPanelGrid *g, u32 side,
                             s32 curX, s32 curY, u32 rngVal,
                             s32 *outX, s32 *outY) {
    u8 buf[18];
    u32 s = side & 1u;
    u32 count = RomPanelCollectMatchingExcept(g, s_walkableMasks[s][0],
                                              s_walkableMasks[s][1],
                                              curX, curY, buf);
    if (count == 0u) {
        if (outX) *outX = curX;
        if (outY) *outY = curY;
        return 0u;
    }
    unpack_xy(buf[rngVal % count], outX, outY);
    return count;
}

/* 0x0800F83C / 0x0800F922: PickRandomRelPattern (dx scaled by side dir; returns candidate count) */
u32 RomBattlePickRandomRelPattern(const struct RomPanelGrid *g, u32 side,
                                  s32 originX, s32 originY,
                                  const s8 *relPairs,
                                  u32 reqMask, u32 forbidMask,
                                  u32 rngVal, s32 *outX, s32 *outY) {
    u8 buf[18];
    u32 count = 0u;
    s32 dir = ((side & 1u) == 0u) ? 1 : -1;
    u32 idx = 0u;

    if (!g || !relPairs) {
        return 0u;
    }
    while (relPairs[idx] != 0x7F && count < 18u) {
        s32 x = originX + dir * (s32)relPairs[idx];
        s32 y = originY + (s32)relPairs[idx + 1u];
        if (RomPanelMatchesMasks(panel_flags_checked(g, x, y), reqMask, forbidMask)) {
            buf[count++] = (u8)(((u32)y << 4) | ((u32)x & 0x0Fu));
        }
        idx += 2u;
    }
    if (count == 0u) {
        return 0u;
    }
    unpack_xy(buf[rngVal % count], outX, outY);
    return count;
}

/* 0x0800F8AC: PickRandomAbsList (unsigned (x,y) pairs terminated by x==0x7F) */
u32 RomBattlePickRandomAbsList(const struct RomPanelGrid *g,
                               const u8 *absPairs,
                               u32 reqMask, u32 forbidMask,
                               u32 rngVal, s32 *outX, s32 *outY) {
    u8 buf[18];
    u32 count = 0u;
    u32 idx = 0u;

    if (!g || !absPairs) {
        return 0u;
    }
    while (absPairs[idx] != 0x7Fu && count < 18u) {
        s32 x = (s32)absPairs[idx];
        s32 y = (s32)absPairs[idx + 1u];
        if (RomPanelMatchesMasks(panel_flags_checked(g, x, y), reqMask, forbidMask)) {
            buf[count++] = (u8)(((u32)y << 4) | ((u32)x & 0x0Fu));
        }
        idx += 2u;
    }
    if (count == 0u) {
        return 0u;
    }
    unpack_xy(buf[rngVal % count], outX, outY);
    return count;
}

/* 0x0800FA0C: PickRandomPanelNearestEnemyRow */
u32 RomBattlePickPanelNearestEnemyRow(const struct RomPanelGrid *g, u32 side,
                                      s32 curX, s32 curY, u32 rngVal,
                                      s32 *outX, s32 *outY) {
    u8 enemies[18];
    u8 rowBuf[6];
    u32 s = side & 1u;
    u32 enemyCount;
    u32 i;
    s32 bestDist = 6;
    s32 bestRow = curY;
    u32 rowCount;

    enemyCount = RomPanelCollectMatchingExcept(g, s_enemyDetectMask[s], 0u,
                                               curX, curY, enemies);
    if (enemyCount == 0u) {
        return 0u;
    }
    for (i = 0u; i < enemyCount; ++i) {
        s32 ey = (s32)((enemies[i] >> 4) & 0x0Fu);
        s32 dist = curY - ey;
        if (dist < 0) {
            dist = -dist;
        }
        if (dist < bestDist) {
            bestDist = dist;
            bestRow = ey;
        }
    }
    rowCount = RomPanelCollectRow(g, bestRow, s_walkableMasks[s][0],
                                  s_walkableMasks[s][1], rowBuf);
    if (rowCount == 0u) {
        return 0u;
    }
    unpack_xy(rowBuf[rngVal % rowCount], outX, outY);
    return rowCount;
}

/* 0x0800FA94: PickRandomAdjVertical */
u32 RomBattlePickRandomAdjVertical(const struct RomPanelGrid *g, u32 side,
                                   s32 curX, s32 curY, u32 rngVal,
                                   s32 *outX, s32 *outY) {
    u32 s = side & 1u;
    return RomBattlePickRandomRelPattern(g, s, curX, curY, s_verticalOffsets,
                                         s_walkableMasks[s][0], s_walkableMasks[s][1],
                                         rngVal, outX, outY);
}

/* 0x0800FAD0: BN4_RANDOM_FREE_PANEL */
u32 RomBattlePickRandomFreePanel(const struct RomPanelGrid *g, u32 side,
                                 u32 reqMask, u32 forbidMask,
                                 u32 rngVal, s32 *outX, s32 *outY) {
    u8 buf[3];
    u32 count = RomPanelCollectFrontlineOwned(g, side, reqMask, forbidMask, buf);
    if (count == 0u) {
        return 0u;
    }
    unpack_xy(buf[rngVal % count], outX, outY);
    return count;
}

/* 0x0800FAF6: PickRandomEnemyPanel */
u32 RomBattlePickRandomEnemyPanel(const struct RomPanelGrid *g, u32 side,
                                  u32 rngVal, s32 *outX, s32 *outY) {
    u8 buf[18];
    u32 s = side & 1u;
    u32 count = RomPanelCollectMatching(g, s_enemyPanelMasks[s][0],
                                        s_enemyPanelMasks[s][1], buf);
    if (count == 0u) {
        return 0u;
    }
    unpack_xy(buf[rngVal % count], outX, outY);
    return count;
}

/* 0x0800FC48: BN4_ROW_PANEL_ACROSS (returns column x on enemy side in row y, or 0) */
u32 RomBattleRowPanelAcross(const struct RomPanelGrid *g, u32 side, s32 y) {
    u32 s = side & 1u;
    u32 opp = s ^ 1u;
    u32 x = RomPanelFindFrontmostInRow(g, opp, y,
                                       s_rowAcrossPrimary[s][0],
                                       s_rowAcrossPrimary[s][1]);
    if (x != 0u) {
        return x;
    }
    return RomPanelFindFrontmostInRow(g, opp, y,
                                      s_rowAcrossFallback[s][0],
                                      s_rowAcrossFallback[s][1]);
}
