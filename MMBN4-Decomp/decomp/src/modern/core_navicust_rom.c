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
#include "core_ewram_rom.h"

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

/* ============================================================================
 * cprep15 Part B: NaviCust apply step (0x08041974, BM +8), all 46 handlers
 *                 (0x08041B0C..0x08041E38, BM +8), and callees
 *                 (0x0804767C/84/88, 0x08042FD0, 0x08042F60, BM +8)
 * ============================================================================ */

/* 0x0804767C / 0x08047684 / 0x08047688 (BM +8): placed-slot list addresses */
u32 RomGbaNaviCustCmdLineListAddr(void) { return 0x02007878u; }
u32 RomGbaNaviCustPass2ListAddr(void)   { return 0x02007838u; }
u32 RomGbaNaviCustPass3ListAddr(void)   { return 0x02007858u; }

/* 0x0800D792 / 0x0800D78A: battle-var table at [sl + 0x78] */
static u8 nc_var_get(const u8 *ewram, u32 slAddr, u32 varIdx) {
    u32 base;
    if (!ewram || !ew_ok(slAddr + 0x78u, 4u, 4u)) { return 0u; }
    base = ew_r32(ewram, slAddr + 0x78u);
    return ew_ok(base + varIdx, 1u, 1u) ? (u8)ew_r8(ewram, base + varIdx) : 0u;
}

static void nc_var_set(u8 *ewram, u32 slAddr, u32 varIdx, u8 val) {
    u32 base;
    if (!ewram || !ew_ok(slAddr + 0x78u, 4u, 4u)) { return; }
    base = ew_r32(ewram, slAddr + 0x78u);
    if (ew_ok(base + varIdx, 1u, 1u)) {
        ew_w8(ewram, base + varIdx, val);
    }
}

static void nc_var_add_cap(u8 *ewram, u32 slAddr, u32 varIdx, u8 add, u8 cap) {
    s32 v = (s32)(u32)nc_var_get(ewram, slAddr, varIdx) + (s32)(u32)add;
    if (v > (s32)(u32)cap) { v = (s32)(u32)cap; }
    nc_var_set(ewram, slAddr, varIdx, (u8)v);
}

static void nc_hp_bonus_add(u8 *ewram, u32 slAddr, u16 add) {
    u32 hpPtr;
    if (!ewram || !ew_ok(slAddr + 0x6Cu, 4u, 4u)) { return; }
    hpPtr = ew_r32(ewram, slAddr + 0x6Cu);
    if (ew_ok(hpPtr, 2u, 2u)) {
        ew_w16(ewram, hpPtr, (u16)(ew_r16(ewram, hpPtr) + add));
    }
}

/* All 46 stock handlers in dat_08041A50 (groups 1..46, RS 0x08041B0C..0x08041E38, BM +8).
 * Every single handler is a pure EWRAM/event-flag leaf (zero sound/sprite calls). */
void RomGbaNaviCustApplyGroupHandler(u32 group, u8 *ewram, u32 slAddr, u32 flagsBaseAddr) {
    switch (group) {
    case 1u:  nc_var_set(ewram, slAddr, 0x01u, 1u); break;                  /* 0x08041B0C SprArmr */
    case 2u:  nc_var_add_cap(ewram, slAddr, 0x12u, 1u, 8u); break;          /* 0x08041B18 Custom1 */
    case 3u:  nc_var_add_cap(ewram, slAddr, 0x12u, 2u, 8u); break;          /* 0x08041B30 Custom2 */
    case 4u:  nc_var_add_cap(ewram, slAddr, 0x13u, 1u, 10u); break;         /* 0x08041B48 MegFldr1 */
    case 5u:  nc_var_add_cap(ewram, slAddr, 0x13u, 2u, 10u); break;         /* 0x08041B60 MegFldr2 */
    case 6u:  nc_var_add_cap(ewram, slAddr, 0x14u, 1u, 10u); break;         /* 0x08041B78 GigFldr1 */
    case 7u:  nc_var_set(ewram, slAddr, 0x21u, 1u); break;                  /* 0x08041B90 FstBarr */
    case 8u:  nc_var_set(ewram, slAddr, 0x0Cu, 0x25u); break;               /* 0x08041B9C Shield */
    case 9u:  nc_var_set(ewram, slAddr, 0x0Cu, 0x26u); break;               /* 0x08041BA8 Reflect */
    case 10u: nc_var_set(ewram, slAddr, 0x0Cu, 0x27u); break;               /* 0x08041BB4 AntiMagc */
    case 11u: nc_var_set(ewram, slAddr, 0x02u, 1u); break;                  /* 0x08041BC0 FlotShoe */
    case 12u: nc_var_set(ewram, slAddr, 0x03u, 1u); break;                  /* 0x08041BCC AirShoes */
    case 13u: nc_var_set(ewram, slAddr, 0x04u, 1u); break;                  /* 0x08041BD8 UnderSht */
    case 14u: nc_var_set(ewram, slAddr, 0x16u, 1u); break;                  /* 0x08041BE4 SneakRun */
    case 15u: nc_var_set(ewram, slAddr, 0x17u, 0x02u); break;               /* 0x08041BF0 OilBody */
    case 16u: nc_var_set(ewram, slAddr, 0x17u, 0x04u); break;               /* 0x08041C00 Fish */
    case 17u: nc_var_set(ewram, slAddr, 0x17u, 0x08u); break;               /* 0x08041C10 Battery */
    case 18u: nc_var_set(ewram, slAddr, 0x17u, 0x10u); break;               /* 0x08041C20 Jungle */
    case 19u: nc_var_set(ewram, slAddr, 0x19u, (u8)(nc_var_get(ewram, slAddr, 0x19u) | 2u)); break; /* 0x08041C30 Collect */
    case 20u: nc_var_set(ewram, slAddr, 0x1Cu, 1u); break;                  /* 0x08041C44 Humor */
    case 21u: /* 0x08041C50 BustPack */
        nc_var_add_cap(ewram, slAddr, 0x05u, 3u, 4u);
        nc_var_add_cap(ewram, slAddr, 0x06u, 3u, 4u);
        nc_var_add_cap(ewram, slAddr, 0x07u, 3u, 4u);
        nc_var_add_cap(ewram, slAddr, 0x0Bu, 1u, 2u);
        break;
    case 22u: /* 0x08041CA4 BodyPack */
        nc_var_set(ewram, slAddr, 0x01u, 1u);
        nc_var_set(ewram, slAddr, 0x02u, 1u);
        nc_var_set(ewram, slAddr, 0x03u, 1u);
        nc_var_set(ewram, slAddr, 0x04u, 1u);
        break;
    case 23u: /* 0x08041CB8 HubBatc */
        RomGbaEventFlagSet(ewram, flagsBaseAddr ? flagsBaseAddr : 0x02000180u, 0x0C49u);
        nc_var_set(ewram, slAddr, 0x01u, 1u);
        nc_var_add_cap(ewram, slAddr, 0x12u, 1u, 8u);
        nc_var_add_cap(ewram, slAddr, 0x13u, 1u, 10u);
        nc_var_set(ewram, slAddr, 0x21u, 1u);
        nc_var_set(ewram, slAddr, 0x0Cu, 0x25u);
        nc_var_set(ewram, slAddr, 0x02u, 1u);
        nc_var_set(ewram, slAddr, 0x03u, 1u);
        nc_var_set(ewram, slAddr, 0x04u, 1u);
        break;
    case 24u: nc_var_set(ewram, slAddr, 0x1Du, 1u); break;                  /* 0x08041CE4 BugStop */
    case 25u: nc_var_set(ewram, slAddr, 0x1Eu, 1u); break;                  /* 0x08041CF0 SoulClen */
    case 26u: nc_var_set(ewram, slAddr, 0x18u, 1u); break;                  /* 0x08041CFC Rush */
    case 27u: nc_var_set(ewram, slAddr, 0x18u, 2u); break;                  /* 0x08041D08 Beat */
    case 28u: nc_var_set(ewram, slAddr, 0x18u, 4u); break;                  /* 0x08041D14 Tango */
    case 29u: nc_var_set(ewram, slAddr, 0x0Au, 2u); break;                  /* 0x08041D20 HeatWepn */
    case 30u: nc_var_set(ewram, slAddr, 0x0Au, 3u); break;                  /* 0x08041D2C AquaWepn */
    case 31u: nc_var_set(ewram, slAddr, 0x0Au, 4u); break;                  /* 0x08041D38 ElecWepn */
    case 32u: nc_var_set(ewram, slAddr, 0x0Au, 5u); break;                  /* 0x08041D44 WoodWepn */
    case 33u: nc_var_set(ewram, slAddr, 0x0Au, 6u); break;                  /* 0x08041D50 Invisibl */
    case 34u: nc_var_add_cap(ewram, slAddr, 0x05u, 1u, 4u); break;          /* 0x08041D5C Attack+1 */
    case 35u: nc_var_add_cap(ewram, slAddr, 0x06u, 1u, 4u); break;          /* 0x08041D74 Speed+1 */
    case 36u: nc_var_add_cap(ewram, slAddr, 0x07u, 1u, 4u); break;          /* 0x08041D8C Charge+1 */
    case 37u: nc_var_set(ewram, slAddr, 0x05u, 4u); break;                  /* 0x08041DA4 AttckMAX */
    case 38u: nc_var_set(ewram, slAddr, 0x06u, 4u); break;                  /* 0x08041DB0 SpeedMAX */
    case 39u: nc_var_set(ewram, slAddr, 0x07u, 4u); break;                  /* 0x08041DBC ChargMAX */
    case 40u: nc_var_add_cap(ewram, slAddr, 0x0Bu, 1u, 2u); break;          /* 0x08041DC8 WeapLV+1 */
    case 41u: nc_hp_bonus_add(ewram, slAddr, 50u); break;                   /* 0x08041DE0 HP+50 */
    case 42u: nc_hp_bonus_add(ewram, slAddr, 100u); break;                  /* 0x08041DF0 HP+100 */
    case 43u: nc_hp_bonus_add(ewram, slAddr, 200u); break;                  /* 0x08041E00 HP+200 */
    case 44u: nc_hp_bonus_add(ewram, slAddr, 300u); break;                  /* 0x08041E10 HP+300 */
    case 45u: nc_hp_bonus_add(ewram, slAddr, 400u); break;                  /* 0x08041E24 HP+400 */
    case 46u: nc_hp_bonus_add(ewram, slAddr, 500u); break;                  /* 0x08041E38 HP+500 */
    default:  break;
    }
}

/* Maps a stock RS (or BM = RS + 8) handler GBA address from dat_08041A50 to its C handler.
 * Returns 1 if matched and executed, 0 if unknown/patched (e.g., WP-D6 StatMAX in free space). */
u32 RomGbaNaviCustApplyHandlerByAddr(u32 handlerGbaAddr, u8 *ewram, u32 slAddr,
                                     u32 flagsBaseAddr, u8 isBlueMoon) {
    static const u32 s_rsAddrs[47] = {
        0u,
        0x08041B0Cu, 0x08041B18u, 0x08041B30u, 0x08041B48u, 0x08041B60u, 0x08041B78u,
        0x08041B90u, 0x08041B9Cu, 0x08041BA8u, 0x08041BB4u, 0x08041BC0u, 0x08041BCCu,
        0x08041BD8u, 0x08041BE4u, 0x08041BF0u, 0x08041C00u, 0x08041C10u, 0x08041C20u,
        0x08041C30u, 0x08041C44u, 0x08041C50u, 0x08041CA4u, 0x08041CB8u, 0x08041CE4u,
        0x08041CF0u, 0x08041CFCu, 0x08041D08u, 0x08041D14u, 0x08041D20u, 0x08041D2Cu,
        0x08041D38u, 0x08041D44u, 0x08041D50u, 0x08041D5Cu, 0x08041D74u, 0x08041D8Cu,
        0x08041DA4u, 0x08041DB0u, 0x08041DBCu, 0x08041DC8u, 0x08041DE0u, 0x08041DF0u,
        0x08041E00u, 0x08041E10u, 0x08041E24u, 0x08041E38u
    };
    u32 norm = (handlerGbaAddr & ~1u) - (isBlueMoon ? 8u : 0u);
    u32 g;
    for (g = 1u; g <= 46u; g++) {
        if (s_rsAddrs[g] == norm) {
            RomGbaNaviCustApplyGroupHandler(g, ewram, slAddr, flagsBaseAddr);
            return 1u;
        }
    }
    return 0u;
}

/* 0x08042FD0 (BM +8): apply [[sl+0x6C]] HP bonus to [[sl+0x44]+0x16] -> [[sl+0x40]+0x22] */
void RomGbaNaviCustApplyHpBonus(u8 *ewram, u32 slAddr) {
    u32 hpPtr, pData, gs;
    u16 bonus, baseHp;
    if (!ewram || !ew_ok(slAddr + 0x40u, 0x30u, 4u)) { return; }
    hpPtr = ew_r32(ewram, slAddr + 0x6Cu);
    pData = ew_r32(ewram, slAddr + 0x44u);
    gs    = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(hpPtr, 2u, 2u) || !ew_ok(pData + 0x16u, 2u, 2u) || !ew_ok(gs + 0x22u, 2u, 2u)) {
        return;
    }
    bonus  = ew_r16(ewram, hpPtr);
    baseHp = ew_r16(ewram, pData + 0x16u);
    ew_w16(ewram, gs + 0x22u, (u16)(baseHp + bonus));
}

/* 0x08042F60 (BM +8): clear active folder's RegChip if its MB exceeds var[0x11] + [gs+0x18] */
void RomGbaNaviCustValidateRegChipMb(u8 *ewram, u32 slAddr,
                                     const struct RomChipRecord44 *chipTable, u32 chipCount) {
    u32 gs, folders, folderBase;
    u32 maxMb;
    u8 activeFolder, regSlot;
    u16 chip0;
    const struct RomChipRecord44 *rec;
    if (!ewram || !chipTable || !ew_ok(slAddr + 0x40u, 0x10u, 4u)) { return; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    folders = ew_r32(ewram, slAddr + 0x4Cu);
    if (!ew_ok(gs, 0x24u, 1u)) { return; }
    maxMb = (u32)nc_var_get(ewram, slAddr, 0x11u) + (u32)ew_r8(ewram, gs + 0x18u);
    activeFolder = (u8)ew_r8(ewram, gs + 2u);
    regSlot = (u8)ew_r8(ewram, gs + 0x1Du + activeFolder);
    if (regSlot == 0xFFu) { return; }
    folderBase = folders + (u32)activeFolder * 0x3Cu;
    if (!ew_ok(folderBase, 0x3Cu, 2u)) { return; }
    chip0 = ew_r16(ewram, folderBase);
    rec = RomGetChipRecord(chipTable, chipCount, (u16)(chip0 & 0x01FFu));
    if (rec && (u32)rec->mb > maxMb) {
        u32 slotOff = (u32)regSlot << 1;
        if (ew_ok(folderBase + slotOff, 2u, 2u)) {
            u16 swapped = ew_r16(ewram, folderBase + slotOff);
            ew_w16(ewram, folderBase + slotOff, chip0);
            ew_w16(ewram, folderBase, swapped);
        }
        ew_w8(ewram, gs + 0x1Du + activeFolder, 0xFFu);
        ew_w8(ewram, gs + 0x1Cu, 0xFFu);
    }
}

static u32 nc_rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    u32 o;
    if (!rom || addr < 0x08000000u) { return 0u; }
    o = addr - 0x08000000u;
    if (o + 4u > romSize) { return 0u; }
    return ((u32)rom[o]) | ((u32)rom[o + 1u] << 8) |
           ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
}

static u8 nc_rom_r8(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < 0x08000000u || (addr - 0x08000000u) >= romSize) { return 0u; }
    return rom[addr - 0x08000000u];
}

/* 0x08041974 (BM +8): NaviCust apply step (3 passes + pass-1 exclusivity dedupe + 0x08042FD0 + 0x08042F60).
 * Reads handler pointers dynamically from ROM `handlerTableAddr` (dat_08041A50 RS / +8 BM) so patched
 * entries (e.g. WP-D6 StatMAX at entry 40) are followed automatically. If `dispatchFn` is non-NULL,
 * every resolved handler address is dispatched through it; otherwise stock addresses run via
 * RomGbaNaviCustApplyHandlerByAddr. */
void RomGbaNaviCustApplyAll(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 slAddr, u32 flagsBaseAddr,
                            u32 handlerTableAddr, u32 progTableAddr,
                            const struct RomChipRecord44 *chipTable, u32 chipCount,
                            u8 isBlueMoon,
                            RomNaviCustDispatchAddrFn dispatchFn, void *ctx) {
    u32 placedBase;
    s32 r6;
    u32 i;
    if (!ewram || !rom || !ew_ok(slAddr + 0x60u, 4u, 4u) || !ew_ok(0x0200780Cu, 5u, 1u)) {
        return;
    }
    placedBase = ew_r32(ewram, slAddr + 0x60u);
    for (i = 0u; i < 5u; i++) {
        ew_w8(ewram, 0x0200780Cu + i, 0u);
    }

    /* Pass 1: Command Line list (0x02007878), r6 = 4 down to 0, with exclusivity dedupe */
    for (r6 = 4; r6 >= 0; r6--) {
        u8 slot = (u8)ew_r8(ewram, RomGbaNaviCustCmdLineListAddr() + (u32)r6);
        u8 progIdx, excl;
        u32 group, fnAddr;
        if (slot == 0u) { continue; }
        if (!ew_ok(placedBase + ((u32)(slot - 1u) << 3), 1u, 1u)) { continue; }
        progIdx = (u8)ew_r8(ewram, placedBase + ((u32)(slot - 1u) << 3));
        if (progIdx == 0u) { continue; }
        excl = nc_rom_r8(rom, romSize, progTableAddr + ((u32)progIdx << 4));
        if (excl != 0u) {
            int dup = 0;
            u32 r1;
            ew_w8(ewram, 0x0200780Cu + (u32)r6, excl);
            for (r1 = (u32)r6 + 1u; r1 < 5u; r1++) {
                if (ew_r8(ewram, 0x0200780Cu + r1) == excl) {
                    dup = 1;
                    break;
                }
            }
            if (dup) { continue; }
        }
        group = (u32)progIdx >> 2;
        fnAddr = nc_rom_r32(rom, romSize, handlerTableAddr + (group << 2));
        if (fnAddr != 0u) {
            if (dispatchFn) {
                dispatchFn(fnAddr, ewram, slAddr, flagsBaseAddr, ctx);
            } else {
                RomGbaNaviCustApplyHandlerByAddr(fnAddr, ewram, slAddr, flagsBaseAddr, isBlueMoon);
            }
        }
    }

    /* Pass 2 (0x02007838, 25 entries) and Pass 3 (0x02007858, 25 entries) */
    {
        u32 listAddrs[2];
        u32 pass;
        listAddrs[0] = RomGbaNaviCustPass2ListAddr();
        listAddrs[1] = RomGbaNaviCustPass3ListAddr();
        for (pass = 0u; pass < 2u; pass++) {
            for (i = 0u; i < 25u; i++) {
                u8 slot = (u8)ew_r8(ewram, listAddrs[pass] + i);
                u8 progIdx;
                u32 group, fnAddr;
                if (slot == 0u) { continue; }
                if (!ew_ok(placedBase + ((u32)(slot - 1u) << 3), 1u, 1u)) { continue; }
                progIdx = (u8)ew_r8(ewram, placedBase + ((u32)(slot - 1u) << 3));
                if (progIdx == 0u) { continue; }
                group = (u32)progIdx >> 2;
                fnAddr = nc_rom_r32(rom, romSize, handlerTableAddr + (group << 2));
                if (fnAddr != 0u) {
                    if (dispatchFn) {
                        dispatchFn(fnAddr, ewram, slAddr, flagsBaseAddr, ctx);
                    } else {
                        RomGbaNaviCustApplyHandlerByAddr(fnAddr, ewram, slAddr, flagsBaseAddr, isBlueMoon);
                    }
                }
            }
        }
    }

    RomGbaNaviCustApplyHpBonus(ewram, slAddr);
    RomGbaNaviCustValidateRegChipMb(ewram, slAddr, chipTable, chipCount);
}

/* ============================================================================
 * cprep17 Part D: ModCard var 0x12 (Custom hand size) writers & NaviCustAddBug
 *   0x080476E0 (BM +8): NaviCustAddBug(bugId=r0, delta=r1)
 *   0x08042134 (BM +8): ModCard_CustomPlus2  (+2, cap 8, + bug 3 lv 1)
 *   0x080429D8 (BM +8): ModCard_CustomPlus3  (+3, cap 8, + bug 3 lv 1)
 *   0x08042A18 (BM +8): ModCard_CustomMinus1 (-1, min 2, + bug 0xB lv 1)
 *   0x08042A38 (BM +8): ModCard_CustomMinus2 (-2, min 2, + bug 0xB lv 1)
 * All EWRAM-only leaves (zero VRAM/OAM/IO writes).
 * ============================================================================ */

void RomGbaNaviCustAddBug(u8 *ewram, u32 slAddr, u32 bugId, u32 delta) {
    u32 base;
    if (!ewram || !ew_ok(slAddr + 0x64u, 4u, 4u)) { return; }
    base = ew_r32(ewram, slAddr + 0x64u);
    if (ew_ok(base + bugId, 1u, 1u)) {
        ew_w8(ewram, base + bugId, (u8)(ew_r8(ewram, base + bugId) + delta));
    }
}

static void nc_var_sub_floor(u8 *ewram, u32 slAddr, u32 varIdx, u8 sub, u8 floorVal) {
    s32 v = (s32)(u32)nc_var_get(ewram, slAddr, varIdx) - (s32)(u32)sub;
    if (v < (s32)(u32)floorVal) { v = (s32)(u32)floorVal; }
    nc_var_set(ewram, slAddr, varIdx, (u8)v);
}

/* 0x08042134 (BM 0x0804213C): ModCard [17] Custom+2 (cap 8) + bug 3 lv 1 */
void RomGbaModCardCustomPlus2(u8 *ewram, u32 slAddr) {
    nc_var_add_cap(ewram, slAddr, 0x12u, 2u, 8u);
    RomGbaNaviCustAddBug(ewram, slAddr, 3u, 1u);
}

/* 0x080429D8 (BM 0x080429E0): ModCard [110] Custom+3 (cap 8) + bug 3 lv 1 */
void RomGbaModCardCustomPlus3(u8 *ewram, u32 slAddr) {
    nc_var_add_cap(ewram, slAddr, 0x12u, 3u, 8u);
    RomGbaNaviCustAddBug(ewram, slAddr, 3u, 1u);
}

/* 0x08042A18 (BM 0x08042A20): ModCard helper (MegaFolder+2/+3) Custom-1 (min 2) + bug 0xB lv 1 */
void RomGbaModCardCustomMinus1(u8 *ewram, u32 slAddr) {
    nc_var_sub_floor(ewram, slAddr, 0x12u, 1u, 2u);
    RomGbaNaviCustAddBug(ewram, slAddr, 0x0Bu, 1u);
}

/* 0x08042A38 (BM 0x08042A40): ModCard helper (charge shot 0x4B) Custom-2 (min 2) + bug 0xB lv 1 */
void RomGbaModCardCustomMinus2(u8 *ewram, u32 slAddr) {
    nc_var_sub_floor(ewram, slAddr, 0x12u, 2u, 2u);
    RomGbaNaviCustAddBug(ewram, slAddr, 0x0Bu, 1u);
}
