/*
 * core_battle_pause_rom.c — ROM-traced Battle Pause, START Poll & IWRAM Draw-Cmd Queue
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`, 0x080078AC..0x08007944):
 *   - 0x080078AC  DrawCmdQueuePush       (0x03003260, 16-byte entries, count at 0x03002038)
 *   - 0x080078CC  DrawCmdQueueClear      (5 callers)
 *   - 0x080078D8  BattlePauseSet         (5 callers; gameState[+9] = 1)
 *   - 0x080078E2  BattlePauseClear       (2 callers; gameState[+9] = 0)
 *   - 0x080078EC  BN4_PAUSE_BYTE         (14 callers; returns gameState[+9])
 *   - 0x080078F4  BattlePollPauseTrigger (returns 0/1 for side pressing START, else 0xFF)
 *   - 0x0800792C  BattleSidePressedStart (checks input[side] & 8)
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all routines.
 */

#include "modern_api.h"

/* 0x080078CC: clears IWRAM draw-command queue count */
void RomDrawCmdQueueClear(struct RomDrawCmdQueue *q) {
    if (!q) {
        return;
    }
    q->count = 0u;
}

/* 0x080078AC: pushes 4-word (16-byte) draw command onto queue */
u32 RomDrawCmdQueuePush(struct RomDrawCmdQueue *q, u32 w0, u32 w1, u32 w2, u32 w3) {
    u32 idx;

    if (!q || q->count >= ROM_DRAW_CMD_QUEUE_CAP) {
        return 0u;
    }
    idx = q->count;
    q->entries[idx].w[0] = w0;
    q->entries[idx].w[1] = w1;
    q->entries[idx].w[2] = w2;
    q->entries[idx].w[3] = w3;
    q->count = idx + 1u;
    return 1u;
}

/* 0x080078D8 / 0x080078E2 / 0x080078EC */
void RomBattlePauseSet(u8 *pauseByte) {
    if (pauseByte) {
        *pauseByte = 1u;
    }
}

void RomBattlePauseClear(u8 *pauseByte) {
    if (pauseByte) {
        *pauseByte = 0u;
    }
}

u8 RomBattlePauseGet(const u8 *pauseByte) {
    return pauseByte ? *pauseByte : 0u;
}

/* 0x0800792C: checks side (0 or 1) input edge word for START bit (0x08) */
u32 RomBattleSidePressedStart(u8 side, const u16 sideInputEdge[2]) {
    if (!sideInputEdge || side >= 2u) {
        return 0u;
    }
    return ((sideInputEdge[side] & 0x0008u) != 0u) ? 1u : 0u;
}

/* 0x080078F4: returns 0 (P1) or 1 (P2) if START pressed while unlocked & not time-stopped, else 0xFF */
u32 RomBattlePollPauseTrigger(u8 isLocked, u8 timeStopped, const u16 sideInputEdge[2]) {
    if (isLocked || timeStopped || !sideInputEdge) {
        return 0xFFu;
    }
    if ((sideInputEdge[0] & 0x0008u) != 0u) {
        return 0u;
    }
    if ((sideInputEdge[1] & 0x0008u) != 0u) {
        return 1u;
    }
    return 0xFFu;
}
