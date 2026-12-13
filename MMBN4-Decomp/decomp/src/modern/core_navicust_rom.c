/*
 * core_navicust_rom.c — ROM-traced NaviCust 5x5 Grid, 4-Way Rotation & Bug Compiler
 *
 * Directly translated from MMBN4 US (RS/BM) code_03.s (0x08046F68..0x0804767A):
 *   0x08046F68  NaviCustGetCell         (grid[y*5 + x]; 8/12 callers branch on CPSR Z)
 *   0x08046F78  NaviCustPlaceOnGrid     (stamps slotIdx+1 for rotated 5x5 shape at (cx,cy))
 *   0x08046FCC  NaviCustRemoveFromGrid  (clears all cells == slotIdx+1)
 *   0x08047006..0x0804706C              (4-way 5x5 shape rotation: 0, 90 CW, 180, 270 CW)
 *   0x08047344  NaviCustCompileBugs     (evaluates all 5 MMBN4 NaviCust bug rules into bugCounts[16]):
 *     0x080473D4  Rule 1: Plus parts (isPlusPart==1) touching Command Line (row 2)
 *     0x08047458  Rule 2: Regular programs (isPlusPart==0) NOT touching Command Line (row 2)
 *     0x080474CC  Rule 3: Same-color adjacency between distinct placed programs
 *     0x08047614  Rule 4: Inherent-bug programs ((progId >> 2) == 0x17, i.e. 0x5C..0x5F)
 *     0x08047644  Rule 5: Color count > 4 (5 colors: +1 to bugs 1&3; >5 colors: +2 to bugs 1&3)
 */

#include <string.h>
#include "modern_api.h"

/* 0x08046F68: NaviCustGetCell */
u8 RomNaviCustGetCell(const u8 grid[25], s32 x, s32 y) {
    if (!grid || x < 0 || x >= 5 || y < 0 || y >= 5) {
        return 0u;
    }
    return grid[y * 5 + x];
}

/* 0x08047006..0x0804706C: 4-way 5x5 shape rotation */
void RomNaviCustRotateShape5x5(const u8 src[25], u32 rot0to3, u8 dst[25]) {
    s32 r, c;
    u32 idx = 0u;

    if (!src || !dst) {
        return;
    }
    switch (rot0to3 & 3u) {
        case 0u: /* 0x08047026: identity */
            memcpy(dst, src, 25u);
            break;
        case 1u: /* 0x08047034: 90 deg CW (col 4..0, row 0..4) */
            for (c = 4; c >= 0; --c) {
                for (r = 0; r < 5; ++r) {
                    dst[r * 5 + c] = src[idx++];
                }
            }
            break;
        case 2u: /* 0x08047050: 180 deg */
            for (r = 4; r >= 0; --r) {
                for (c = 4; c >= 0; --c) {
                    dst[r * 5 + c] = src[idx++];
                }
            }
            break;
        default: /* 0x0804706C: 270 deg CW / 90 deg CCW */
            for (c = 0; c < 5; ++c) {
                for (r = 4; r >= 0; --r) {
                    dst[r * 5 + c] = src[idx++];
                }
            }
            break;
    }
}

/* 0x08046F78: NaviCustPlaceOnGrid */
void RomNaviCustPlaceOnGrid(u8 grid[25], u8 slotIdx,
                            const u8 shape5x5[25], u32 rot0to3,
                            s32 centerX, s32 centerY) {
    u8 rot[25];
    u8 tag = (u8)(slotIdx + 1u);
    s32 r, c;

    if (!grid || !shape5x5) {
        return;
    }
    RomNaviCustRotateShape5x5(shape5x5, rot0to3, rot);
    for (r = 0; r < 5; ++r) {
        s32 gy = centerY - 2 + r;
        if (gy < 0 || gy >= 5) {
            continue;
        }
        for (c = 0; c < 5; ++c) {
            s32 gx = centerX - 2 + c;
            if (gx < 0 || gx >= 5) {
                continue;
            }
            if (rot[r * 5 + c] != 0u) {
                grid[gy * 5 + gx] = tag;
            }
        }
    }
}

/* 0x08046FCC: NaviCustRemoveFromGrid */
void RomNaviCustRemoveFromGrid(u8 grid[25], u8 slotIdx) {
    u8 tag = (u8)(slotIdx + 1u);
    u32 i;

    if (!grid) {
        return;
    }
    for (i = 0u; i < 25u; ++i) {
        if (grid[i] == tag) {
            grid[i] = 0u;
        }
    }
}

static const struct RomNaviCustProgramDesc *lookup_prog(
    const struct RomNaviCustProgramDesc *table, u32 tableCount, u8 progId) {
    if (!table || progId == 0u || (u32)progId >= tableCount) {
        return 0;
    }
    return &table[progId];
}

/* 0x08047588: collect unique neighbor slot tags (1..25) when shifted by (dx, dy) */
static void collect_neighbors_shift(const u8 grid[25],
                                    const u8 rotShape[25],
                                    s32 cx, s32 cy, u8 selfTag,
                                    u8 neighbors[25], u32 *neighborCount) {
    s32 r, c;

    for (r = 0; r < 5; ++r) {
        s32 gy = cy - 2 + r;
        if (gy < 0 || gy >= 5) {
            continue;
        }
        for (c = 0; c < 5; ++c) {
            s32 gx = cx - 2 + c;
            u8 cell;
            u32 k;
            u32 seen = 0u;

            if (gx < 0 || gx >= 5 || rotShape[r * 5 + c] == 0u) {
                continue;
            }
            cell = grid[gy * 5 + gx];
            if (cell == 0u || cell == selfTag) {
                continue;
            }
            for (k = 0u; k < *neighborCount; ++k) {
                if (neighbors[k] == cell) {
                    seen = 1u;
                    break;
                }
            }
            if (seen == 0u && *neighborCount < 25u) {
                neighbors[(*neighborCount)++] = cell;
            }
        }
    }
}

/* 0x08047344: NaviCustCompileBugs */
void RomNaviCustCompileBugs(const u8 grid[25],
                            const struct RomNaviCustPlaced placed[25],
                            const struct RomNaviCustProgramDesc *progTable,
                            u32 progCount, u8 colorCount,
                            u8 outBugCounts[16]) {
    u32 i;
    s32 row2Seen[5];
    s32 row2Slots[5];

    if (!grid || !placed || !progTable || !outBugCounts) {
        return;
    }
    memset(outBugCounts, 0, 16u);

    /* Rule 1 (0x080473D4): Plus parts on Command Line (row y=2) */
    for (i = 0u; i < 5u; ++i) {
        row2Seen[i] = 0xFF;
    }
    for (i = 0u; i < 5u; ++i) {
        s32 x = 4 - (s32)i;
        u8 cell = RomNaviCustGetCell(grid, x, 2);
        u32 j;
        u32 dup = 0u;

        for (j = 0u; j < 5u; ++j) {
            if ((s32)cell == row2Seen[j]) {
                dup = 1u;
                break;
            }
        }
        if (dup != 0u || cell == 0u || cell > 25u) {
            continue;
        }
        row2Seen[i] = (s32)cell;
        {
            const struct RomNaviCustProgramDesc *p =
                lookup_prog(progTable, progCount, placed[cell - 1u].progId);
            if (p && p->isPlusPart == 1u && p->bugId < 16u) {
                outBugCounts[p->bugId] = (u8)(outBugCounts[p->bugId] + 1u);
            }
        }
    }

    /* Rule 2 (0x08047458): Solid programs (isPlusPart==0) OFF Command Line (row y=2) */
    for (i = 0u; i < 5u; ++i) {
        row2Slots[i] = (s32)RomNaviCustGetCell(grid, (s32)i, 2) - 1;
    }
    for (i = 0u; i < 25u; ++i) {
        u32 j;
        u32 onRow2 = 0u;
        const struct RomNaviCustProgramDesc *p;

        for (j = 0u; j < 5u; ++j) {
            if ((s32)i == row2Slots[j]) {
                onRow2 = 1u;
                break;
            }
        }
        if (onRow2 != 0u) {
            continue;
        }
        p = lookup_prog(progTable, progCount, placed[i].progId);
        if (p && p->isPlusPart == 0u && p->bugId < 16u) {
            outBugCounts[p->bugId] = (u8)(outBugCounts[p->bugId] + 1u);
        }
    }

    /* Rule 3 (0x080474CC): Same-color adjacency */
    for (i = 0u; i < 25u; ++i) {
        const struct RomNaviCustProgramDesc *selfP =
            lookup_prog(progTable, progCount, placed[i].progId);
        u8 rot[25];
        u8 neighbors[25];
        u32 nCount = 0u;
        u32 k;

        if (!selfP) {
            continue;
        }
        RomNaviCustRotateShape5x5(selfP->shape, placed[i].rot, rot);
        collect_neighbors_shift(grid, rot, (s32)placed[i].x - 1, (s32)placed[i].y,
                                (u8)(i + 1u), neighbors, &nCount);
        collect_neighbors_shift(grid, rot, (s32)placed[i].x + 1, (s32)placed[i].y,
                                (u8)(i + 1u), neighbors, &nCount);
        collect_neighbors_shift(grid, rot, (s32)placed[i].x, (s32)placed[i].y - 1,
                                (u8)(i + 1u), neighbors, &nCount);
        collect_neighbors_shift(grid, rot, (s32)placed[i].x, (s32)placed[i].y + 1,
                                (u8)(i + 1u), neighbors, &nCount);

        for (k = 0u; k < nCount; ++k) {
            u8 nTag = neighbors[k];
            const struct RomNaviCustProgramDesc *np;
            if (nTag == 0u || nTag > 25u || (u32)(nTag - 1u) == i) {
                continue;
            }
            np = lookup_prog(progTable, progCount, placed[nTag - 1u].progId);
            if (np && np->color == selfP->color && np->bugId < 16u) {
                outBugCounts[np->bugId] = (u8)(outBugCounts[np->bugId] + 1u);
            }
        }
    }

    /* Rule 4 (0x08047614): Inherent-bug programs ((progId >> 2) == 0x17) */
    for (i = 0u; i < 25u; ++i) {
        u8 pid = placed[i].progId;
        if (pid != 0u && ((u32)pid >> 2) == 0x17u) {
            const struct RomNaviCustProgramDesc *p = lookup_prog(progTable, progCount, pid);
            if (p && p->bugId < 16u) {
                outBugCounts[p->bugId] = (u8)(outBugCounts[p->bugId] + 1u);
            }
        }
    }

    /* Rule 5 (0x08047644): Too many colors (> 4) */
    if (colorCount == 5u) {
        outBugCounts[1] = (u8)(outBugCounts[1] + 1u);
        outBugCounts[3] = (u8)(outBugCounts[3] + 1u);
    } else if (colorCount > 5u) {
        outBugCounts[1] = (u8)(outBugCounts[1] + 2u);
        outBugCounts[3] = (u8)(outBugCounts[3] + 2u);
    }
}
