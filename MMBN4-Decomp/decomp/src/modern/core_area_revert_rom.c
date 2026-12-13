/*
 * core_area_revert_rom.c — ROM-traced AreaGrab / Panel-Ownership Reversion & Blink Engine
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`, 0x08009870..0x08009A37):
 *   - 0x08009870  BattleAreaRevertStep
 *   - 0x08009A30  Default column owners (RS == BM: {0, 0, 0, 0, 1, 1, 1, 0})
 *   - 0x0203BF44  6 x 4-byte column steal timers + revert-ready counts
 *   - 0x02037B0E  40-byte display-owner buffer (flashed by (blinkTimer & 4) >> 2)
 */

#include "modern_api.h"

#define ROM_AREA_BLOCK_MASK    0x0F880080u
#define ROM_AREA_BLINK_FRAMES  0x5Au /* 90 frames */

/* dat_08009A30: verified RS == BM */
static const u8 sDefaultColOwner[8] = { 0u, 0u, 0u, 0u, 1u, 1u, 1u, 0u };

static u16 read_blink_timer(const struct RomPanelGridCell *p) {
    /* panel[+0x10] = rest[+0x08] */
    return (u16)((u16)p->rest[8] | ((u16)p->rest[9] << 8));
}

static void write_blink_timer(struct RomPanelGridCell *p, u16 v) {
    p->rest[8] = (u8)(v & 0xFFu);
    p->rest[9] = (u8)(v >> 8);
}

u8 RomAreaDefaultOwnerForCol(s32 col) {
    if (col < 0 || col >= 8) {
        return 0u;
    }
    return sDefaultColOwner[col];
}

/*
 * 0x08009870: steps AreaGrab column timers, reverts unblocked stolen columns
 * inward (6->4 for enemy half, 1->3 for player half), sets 90-frame blink timers
 * on reverted panels, and updates displayOwners[40] with 4-frame flash toggle.
 * Returns total number of panels reverted this frame.
 */
u32 RomBattleAreaRevertStep(struct RomPanelGridCell grid[40],
                            struct RomAreaColTimer colTimers[6],
                            u8 displayOwners[40]) {
    u32 reverted = 0u;
    s32 col;
    s32 row;

    if (!grid || !colTimers || !displayOwners) {
        return 0u;
    }

    /* Pass 1: decrement column timers & count revert-ready rows per column (1..6) */
    for (col = 1; col <= 6; col++) {
        struct RomAreaColTimer *ct = &colTimers[col - 1];
        u8 defOwner = sDefaultColOwner[col];
        u8 ready = 0u;

        if (ct->stealTimer != 0u) {
            ct->stealTimer = (u16)(ct->stealTimer - 1u);
        }
        for (row = 1; row <= 3; row++) {
            struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);
            if (!p) {
                continue;
            }
            if (p->owner == defOwner ||
                (ct->stealTimer == 0u && (p->flags & ROM_AREA_BLOCK_MASK) == 0u)) {
                ready++;
            }
        }
        ct->revertReadyCount = ready;
    }

    /* Pass 2: enemy half inward (col 6 -> 4) */
    {
        u8 blocked = 0u;
        for (col = 6; col >= 4; col--) {
            u8 ready = colTimers[col - 1].revertReadyCount;
            u8 defOwner = sDefaultColOwner[col];
            for (row = 1; row <= 3; row++) {
                struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);
                u8 outOwner;
                if (!p) {
                    continue;
                }
                if (!blocked && ready != 3u) {
                    blocked = 1u;
                }
                if (!blocked && p->owner != defOwner) {
                    p->owner = defOwner;
                    write_blink_timer(p, ROM_AREA_BLINK_FRAMES);
                    outOwner = defOwner;
                    reverted++;
                } else {
                    outOwner = p->owner;
                }
                displayOwners[((u32)row << 3) + (u32)col] = outOwner;
            }
        }
    }

    /* Pass 3: player half inward (col 1 -> 3) */
    {
        u8 blocked = 0u;
        for (col = 1; col <= 3; col++) {
            u8 ready = colTimers[col - 1].revertReadyCount;
            u8 defOwner = sDefaultColOwner[col];
            for (row = 1; row <= 3; row++) {
                struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);
                u8 outOwner;
                if (!p) {
                    continue;
                }
                if (!blocked && ready != 3u) {
                    blocked = 1u;
                }
                if (!blocked && p->owner != defOwner) {
                    p->owner = defOwner;
                    write_blink_timer(p, ROM_AREA_BLINK_FRAMES);
                    outOwner = defOwner;
                    reverted++;
                } else {
                    outOwner = p->owner;
                }
                displayOwners[((u32)row << 3) + (u32)col] = outOwner;
            }
        }
    }

    /* Pass 4: step 90-frame blink timers & XOR displayOwners by (timer & 4) >> 2 */
    for (row = 1; row <= 3; row++) {
        for (col = 1; col <= 6; col++) {
            struct RomPanelGridCell *p = RomPanelGridGetPtr(grid, col, row);
            u16 blink;
            if (!p) {
                continue;
            }
            blink = read_blink_timer(p);
            if (blink != 0u) {
                blink = (u16)(blink - 1u);
                write_blink_timer(p, blink);
                displayOwners[((u32)row << 3) + (u32)col] ^= (u8)((blink & 4u) >> 2);
            }
        }
    }

    return reverted;
}
