/*
 * core_panel_query_rom.c — ROM-traced 6x3 Battle Panel Query & Frontier Search Engine
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s (0x08009E98..0x0800A2AA):
 *   0x08009E98  PanelInBounds              (1..6 x 1..3; 61 callers, 29 CPSR Z)
 *   0x08009EAC  PanelMatchesMasks          (flags!=0 && !(flags&forbid) && (flags&req)==req; 195 callers, 22 CPSR Z)
 *   0x08009ED8  PanelIsFloor               ((flags & 0x10) != 0; 16 callers, 14 CPSR Z)
 *   0x08009F40  BN4_PANEL_COUNT            (count panels matching type & owner)
 *   0x08009F90  PanelCountNotTypeByOwner   (count panels with owner && type != excludedType)
 *   0x08009FC4  PanelCollectMatchingExcept (y=3..1, x=6..1, packed (y<<4)|x, skipping exclX/Y)
 *   0x0800A000  PanelCollectMatching       (y=3..1, x=6..1, packed (y<<4)|x)
 *   0x0800A074  PanelCollectColExceptRow   (y=1..3 in col x, skipping exclY)
 *   0x0800A0A2  PanelCollectExceptRow      (y=1..3 skipping exclY, x=1..6)
 *   0x0800A0D8  PanelCollectCol            (y=1..3 in col x)
 *   0x0800A10E  PanelCollectRow            (x=1..6 in row y)
 *   0x0800A144  PanelCollectExceptCol      (y=1..3, x=1..6 skipping exclX)
 *   0x0800A1AE  PanelFindFrontmostInRow    (scan from x=6-5*side inward by dir, return x or 0)
 *   0x0800A1E4  PanelFindFrontmostCol      (max x for side 0 / min x for side 1 across rows 1..3)
 *   0x0800A244  BN4_FREE_PANELS            (per-row frontmost panel owned by side matching masks)
 */

#include "modern_api.h"

static u32 panel_flags_at(const struct RomPanelGrid *g, s32 x, s32 y) {
    if (!g || !RomPanelInBounds(x, y)) {
        return 0u;
    }
    return g->cells[y - 1][x - 1].flags;
}

static u8 pack_xy(s32 x, s32 y) {
    return (u8)(((u32)y << 4) | ((u32)x & 0x0Fu));
}

/* 0x08009E98: PanelInBounds (1 <= x <= 6, 1 <= y <= 3) */
u32 RomPanelInBounds(s32 x, s32 y) {
    if ((u32)(x - 1) >= 6u) {
        return 0u;
    }
    if ((u32)(y - 1) >= 3u) {
        return 0u;
    }
    return 1u;
}

/* 0x08009EAC: PanelMatchesMasks */
u32 RomPanelMatchesMasks(u32 flags, u32 reqMask, u32 forbidMask) {
    if (flags == 0u) {
        return 0u;
    }
    if ((flags & forbidMask) != 0u) {
        return 0u;
    }
    if ((flags & reqMask) != reqMask) {
        return 0u;
    }
    return 1u;
}

/* 0x08009ED8: PanelIsFloor. Returns the floor bit itself (0x10 or 0), as the asm's ands does. */
u32 RomPanelIsFloor(u32 flags) {
    return flags & 0x10u;
}

/* 0x08009F40: BN4_PANEL_COUNT */
u32 RomPanelCountByTypeOwner(const struct RomPanelGrid *g, u8 type, u8 owner) {
    s32 x, y;
    u32 count = 0u;

    if (!g) {
        return 0u;
    }
    for (y = 1; y <= 3; ++y) {
        for (x = 1; x <= 6; ++x) {
            const struct RomPanelCell *c = &g->cells[y - 1][x - 1];
            if (c->owner == owner && c->type == type) {
                count++;
            }
        }
    }
    return count;
}

/* 0x08009F90: PanelCountNotTypeByOwner */
u32 RomPanelCountNotTypeByOwner(const struct RomPanelGrid *g, u8 excludedType, u8 owner) {
    s32 x, y;
    u32 count = 0u;

    if (!g) {
        return 0u;
    }
    for (y = 3; y >= 1; --y) {
        for (x = 6; x >= 1; --x) {
            const struct RomPanelCell *c = &g->cells[y - 1][x - 1];
            if (c->owner == owner && c->type != excludedType) {
                count++;
            }
        }
    }
    return count;
}

/* 0x08009FC4: PanelCollectMatchingExcept (y=3..1, x=6..1) */
u32 RomPanelCollectMatchingExcept(const struct RomPanelGrid *g,
                                  u32 reqMask, u32 forbidMask,
                                  s32 exclX, s32 exclY,
                                  u8 outPacked[18]) {
    s32 x, y;
    u32 count = 0u;

    if (!g || !outPacked) {
        return 0u;
    }
    for (y = 3; y >= 1; --y) {
        for (x = 6; x >= 1; --x) {
            u32 f = panel_flags_at(g, x, y);
            if ((f & forbidMask) != 0u || (f & reqMask) != reqMask) {
                continue;
            }
            if (x == exclX && y == exclY) {
                continue;
            }
            outPacked[count++] = pack_xy(x, y);
        }
    }
    return count;
}

/* 0x0800A000: PanelCollectMatching (y=3..1, x=6..1) */
u32 RomPanelCollectMatching(const struct RomPanelGrid *g,
                            u32 reqMask, u32 forbidMask,
                            u8 outPacked[18]) {
    s32 x, y;
    u32 count = 0u;

    if (!g || !outPacked) {
        return 0u;
    }
    for (y = 3; y >= 1; --y) {
        for (x = 6; x >= 1; --x) {
            u32 f = panel_flags_at(g, x, y);
            if ((f & forbidMask) != 0u || (f & reqMask) != reqMask) {
                continue;
            }
            outPacked[count++] = pack_xy(x, y);
        }
    }
    return count;
}

/* 0x0800A074: PanelCollectColExceptRow */
u32 RomPanelCollectColExceptRow(const struct RomPanelGrid *g, s32 x, s32 exclY,
                                u32 reqMask, u32 forbidMask, u8 outPacked[3]) {
    s32 y;
    u32 count = 0u;

    if (!g || !outPacked) {
        return 0u;
    }
    for (y = 1; y <= 3; ++y) {
        if (y == exclY) {
            continue;
        }
        if (RomPanelMatchesMasks(panel_flags_at(g, x, y), reqMask, forbidMask)) {
            outPacked[count++] = pack_xy(x, y);
        }
    }
    return count;
}

/* 0x0800A0A2: PanelCollectExceptRow */
u32 RomPanelCollectExceptRow(const struct RomPanelGrid *g, s32 exclY,
                             u32 reqMask, u32 forbidMask, u8 outPacked[18]) {
    s32 x, y;
    u32 count = 0u;

    if (!g || !outPacked) {
        return 0u;
    }
    for (y = 1; y <= 3; ++y) {
        if (y == exclY) {
            continue;
        }
        for (x = 1; x <= 6; ++x) {
            if (RomPanelMatchesMasks(panel_flags_at(g, x, y), reqMask, forbidMask)) {
                outPacked[count++] = pack_xy(x, y);
            }
        }
    }
    return count;
}

/* 0x0800A0D8: PanelCollectCol */
u32 RomPanelCollectCol(const struct RomPanelGrid *g, s32 x,
                       u32 reqMask, u32 forbidMask, u8 outPacked[3]) {
    s32 y;
    u32 count = 0u;

    if (!g || !outPacked) {
        return 0u;
    }
    for (y = 1; y <= 3; ++y) {
        if (RomPanelMatchesMasks(panel_flags_at(g, x, y), reqMask, forbidMask)) {
            outPacked[count++] = pack_xy(x, y);
        }
    }
    return count;
}

/* 0x0800A10E: PanelCollectRow */
u32 RomPanelCollectRow(const struct RomPanelGrid *g, s32 y,
                       u32 reqMask, u32 forbidMask, u8 outPacked[6]) {
    s32 x;
    u32 count = 0u;

    if (!g || !outPacked) {
        return 0u;
    }
    for (x = 1; x <= 6; ++x) {
        if (RomPanelMatchesMasks(panel_flags_at(g, x, y), reqMask, forbidMask)) {
            outPacked[count++] = pack_xy(x, y);
        }
    }
    return count;
}

/* 0x0800A144: PanelCollectExceptCol */
u32 RomPanelCollectExceptCol(const struct RomPanelGrid *g, s32 exclX,
                             u32 reqMask, u32 forbidMask, u8 outPacked[18]) {
    s32 x, y;
    u32 count = 0u;

    if (!g || !outPacked) {
        return 0u;
    }
    for (y = 1; y <= 3; ++y) {
        for (x = 1; x <= 6; ++x) {
            if (x == exclX) {
                continue;
            }
            if (RomPanelMatchesMasks(panel_flags_at(g, x, y), reqMask, forbidMask)) {
                outPacked[count++] = pack_xy(x, y);
            }
        }
    }
    return count;
}

/* 0x0800A1AE: PanelFindFrontmostInRow (scans from x=6-5*side inward; returns x or 0) */
u32 RomPanelFindFrontmostInRow(const struct RomPanelGrid *g, u32 side, s32 y,
                               u32 reqMask, u32 forbidMask) {
    s32 step = (side == 0u) ? -1 : 1;
    s32 x = 6 - 5 * (s32)(side & 1u);

    if (!g || !RomPanelInBounds(x, y)) {
        return 0u;
    }
    while (RomPanelInBounds(x, y)) {
        if (RomPanelMatchesMasks(panel_flags_at(g, x, y), reqMask, forbidMask)) {
            return (u32)x;
        }
        x += step;
    }
    return 0u;
}

/* 0x0800A1E4: PanelFindFrontmostCol (max x for side 0, min x for side 1; 0 if none) */
u32 RomPanelFindFrontmostCol(const struct RomPanelGrid *g, u32 side,
                             u32 reqMask, u32 forbidMask) {
    u32 found[3];
    u32 count = 0u;
    s32 y;
    u32 best, i;

    if (!g) {
        return 0u;
    }
    for (y = 1; y <= 3; ++y) {
        u32 x = RomPanelFindFrontmostInRow(g, side, y, reqMask, forbidMask);
        if (x != 0u) {
            found[count++] = x;
        }
    }
    if (count == 0u) {
        return 0u;
    }
    best = found[0];
    for (i = 1u; i < count; ++i) {
        if (side == 0u) {
            if (found[i] >= best) {
                best = found[i];
            }
        } else {
            if (found[i] <= best) {
                best = found[i];
            }
        }
    }
    return best;
}

/* 0x0800A244: BN4_FREE_PANELS (per-row frontmost panel owned by side matching masks) */
u32 RomPanelCollectFrontlineOwned(const struct RomPanelGrid *g, u32 side,
                                  u32 reqMask, u32 forbidMask,
                                  u8 outPacked[3]) {
    s32 step = (side == 0u) ? -1 : 1;
    s32 startX = 6 - 5 * (s32)(side & 1u);
    s32 y;
    u32 count = 0u;

    if (!g || !outPacked) {
        return 0u;
    }
    for (y = 1; y <= 3; ++y) {
        s32 x = startX;
        while (RomPanelInBounds(x, y)) {
            const struct RomPanelCell *c = &g->cells[y - 1][x - 1];
            if (c->owner == (u8)(side & 1u)) {
                if (RomPanelMatchesMasks(c->flags, reqMask, forbidMask)) {
                    outPacked[count++] = pack_xy(x, y);
                }
                break;
            }
            x += step;
        }
    }
    return count;
}
