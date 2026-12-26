/*
 * ROM-Traced Battle Field Panel Layout & Step Logic (code_00.s).
 *
 * Panel IDs, flag table, and timers verified from disassembly and in-game
 * screenshots in docs/re/panel-types.md (RS & BM byte-identical):
 *   - 0x080091BC: BattleLoadFieldLayout (3 row words, low nibble = col 1)
 *   - 0x0800A3A8: BN4_PANEL_FLAGS_OF    (12-word per-type flag table, 0..0xB)
 *   - 0x08009740: BN4_PANEL_STEP        (Broken 600f -> Normal, Cracked -> Broken,
 *                                        Lava 960f -> Normal)
 */
#include "modern_api.h"

/* 0x0800A3A8: BN4_PANEL_FLAGS_OF (12 entries, types 0..0xB) */
static const u32 kRomPanelFlagsOf[12] = {
    0x00018000u, /* 0: None (gap) */
    0x00014000u, /* 1: Broken (hole) */
    0x00010010u, /* 2: Normal */
    0x00010050u, /* 3: Cracked */
    0x00010110u, /* 4: Poison */
    0x00030010u, /* 5: Metal */
    0x00010410u, /* 6: Grass */
    0x00010810u, /* 7: Ice */
    0x00011010u, /* 8: Lava */
    0x00012010u, /* 9: Holy */
    0x00010210u, /* 0xA: Sand */
    0x00010010u  /* 0xB: Dark Hole */
};

/* 0x0800A3A8: lookup base panel flags for ROM panel type 0..0xB */
u32 RomPanelBaseFlags(u8 panelType) {
    if (panelType >= 12u) {
        return 0u;
    }
    return kRomPanelFlagsOf[panelType];
}

/*
 * 0x080091BC: BattleLoadFieldLayout
 * Unpacks 3 row words (rows 1..3), peeling 6 nibbles from low nibble up
 * (column 1 = bits 0..3, column 6 = bits 20..23) into `grid[18]`.
 * Sets default ownership (cols 1..3 player = 0, cols 4..6 enemy = 1).
 */
void RomBattleLoadFieldLayout(struct BattlePanel grid[18], const u32 rowWords[3]) {
    u8 y;
    u8 x;
    for (y = 1u; y <= 3u; y++) {
        u32 word = rowWords[y - 1u];
        for (x = 1u; x <= 6u; x++) {
            struct BattlePanel *p = &grid[BattleGridIndex(x, y)];
            p->owner = (x <= 3u) ? 0u : 1u;
            p->state = (u8)(word & 0xFu);
            word >>= 4;
        }
    }
}

/*
 * 0x08009740: BN4_PANEL_STEP (timer-driven panel transitions)
 *   - ROM_PANEL_BROKEN (1): counts timer down from 0x258 (600f), reverts to ROM_PANEL_NORMAL (2)
 *   - ROM_PANEL_LAVA   (8): counts timer down from 0x3C0 (960f), reverts to ROM_PANEL_NORMAL (2)
 *   - ROM_PANEL_CRACKED(3): if `actorJustLeft` != 0, breaks to ROM_PANEL_BROKEN (1) with 600f timer
 * Returns 1 if the panel type changed this frame, 0 otherwise.
 */
u32 RomPanelStep(struct BattlePanel *panel, u16 *timer, u8 actorJustLeft) {
    if (panel->state == ROM_PANEL_NONE) {
        return 0u;
    }
    if (panel->state == ROM_PANEL_CRACKED && actorJustLeft) {
        panel->state = ROM_PANEL_BROKEN;
        *timer = 0x0258u; /* 600 frames */
        return 1u;
    }
    if (panel->state == ROM_PANEL_BROKEN || panel->state == ROM_PANEL_LAVA) {
        if (*timer > 0u) {
            (*timer)--;
            if (*timer == 0u) {
                panel->state = ROM_PANEL_NORMAL;
                return 1u;
            }
        }
    }
    return 0u;
}

/* 0x08009740 (BN4_PANEL_STEP): pure leaf step for one 0x20-byte panel cell.
 * Handles all panel paths: 0 (none), 1 (broken +0xC), 3 (cracked -> broken + SFX 0x95),
 * 8 (lava/ice +0xE), 0xA (sand +0x12 with bit-15 armed gate), and default reload
 * (+0xC = 0x258, +0xE = 0x3C0). Leaves sub_08009ADC (flag refresh) and PlaySoundEffect
 * (0x95) to the caller via *outNeedsFlagRefresh and *outPlayBreakSfx. */
u8 RomPanelStepCell(struct RomPanelStepCellState *cell,
                    u8 *outDisplayType,
                    u8 *outNeedsFlagRefresh,
                    u8 *outPlayBreakSfx)
{
    u8 disp;

    if (outNeedsFlagRefresh) {
        *outNeedsFlagRefresh = 0u;
    }
    if (outPlayBreakSfx) {
        *outPlayBreakSfx = 0u;
    }
    if (!cell || cell->type00 == 0u) {
        return 0u;
    }

    disp = cell->type00;
    if (cell->type00 == 1u) {
        cell->brokenTimer0C = (u16)(cell->brokenTimer0C - 1u);
        if (cell->brokenTimer0C == 0u) {
            cell->type00 = 2u;
            disp = 2u;
            if (outNeedsFlagRefresh) {
                *outNeedsFlagRefresh = 1u;
            }
            cell->brokenTimer0C = 0x0258u;
        } else if ((s32)(u32)cell->brokenTimer0C <= 0x3C && (cell->brokenTimer0C & 2u) != 0u) {
            disp = 2u;
        }
    } else if (cell->type00 == 3u) {
        if ((cell->flagsLast08 & 0x0F800000u) != 0u &&
            (cell->flagsLast08 & 0x00100000u) == 0u &&
            (cell->flags04 & 0x0F880080u) == 0u) {
            cell->type00 = 1u;
            if (outNeedsFlagRefresh) {
                *outNeedsFlagRefresh = 1u;
            }
            cell->brokenTimer0C = 0x0258u;
            if (outPlayBreakSfx) {
                *outPlayBreakSfx = 1u; /* SFX 0x95 */
            }
        }
    } else {
        cell->brokenTimer0C = 0x0258u;
        if (cell->type00 == 8u) {
            cell->lavaTimer0E = (u16)(cell->lavaTimer0E - 1u);
            if (cell->lavaTimer0E == 0u) {
                cell->type00 = 2u;
                disp = 2u;
                if (outNeedsFlagRefresh) {
                    *outNeedsFlagRefresh = 1u;
                }
                cell->brokenTimer0C = 0x0258u;
            } else if ((s32)(u32)cell->lavaTimer0E <= 0x3C && (cell->lavaTimer0E & 2u) != 0u) {
                disp = 2u;
            }
        } else if (cell->type00 == 0x0Au) {
            u16 st = cell->sandTimer12;
            /* ROM: lsls r0, r0, #0x11; blo -> bit 15 (0x8000) armed check */
            if ((st & 0x8000u) != 0u) {
                if ((cell->flags04 & 0x00100000u) != 0u ||
                    (cell->flags04 & 0x0F800000u) == 0u) {
                    if (outDisplayType) {
                        *outDisplayType = disp;
                    }
                    return disp;
                }
                st = (u16)(st & 0x7FFFu);
                cell->sandTimer12 = st;
            }
            if (cell->sandTimer12 == 0u ||
                (s32)(u32)(cell->sandTimer12 = (u16)(cell->sandTimer12 - 1u)) <= 0) {
                cell->type00 = 2u;
                disp = 2u;
                if (outNeedsFlagRefresh) {
                    *outNeedsFlagRefresh = 1u;
                }
            }
        } else {
            cell->lavaTimer0E = 0x03C0u;
        }
    }

    if (outDisplayType) {
        *outDisplayType = disp;
    }
    return disp;
}
