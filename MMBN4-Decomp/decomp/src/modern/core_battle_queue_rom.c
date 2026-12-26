/*
 * core_battle_queue_rom.c — ROM-traced 2P Battle Input & 8-slot Attack Turn Queue
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s:
 *   0x08007948  BN4_TIME_STOP          (battle flags bit 0x04)
 *   0x08007954  BattleInput_Clear      (0x02037C40, 2 x 8B)
 *   0x08007964  BattleInput_Update     (held, pressed = ~prev & cur, released = prev & ~cur)
 *   0x08007990  BN4_SIDE_COUNT_DOWN    (decrement alive count for side 0/1)
 *   0x08007DC0  BattleGetBackgroundOrMode (adds 0x3C * min(playthrough, 2) unless flag bit 7)
 *   0x08007F04  BN4_QUEUE_HEAD         (slots[0] == actorId)
 *   0x08007F1C  BN4_QUEUE_ENTER        (append actorId if not present, max 8)
 *   0x08007F46  BN4_QUEUE_LEAVE        (remove actorId and compact via move_up 0x08007F6A)
 */

#include <string.h>
#include "modern_api.h"

/* 0x08007948: BN4_TIME_STOP. Returns the flag bit itself (4 or 0), as the asm's ands does. */
u32 RomBattleIsTimeStop(u32 battleFlags) {
    return battleFlags & 4u;
}

/* 0x08007954: BattleInput_Clear (2 sides at 0x02037C40) */
void RomBattleInputClear(struct RomBattleInputState sides[2]) {
    if (!sides) {
        return;
    }
    memset(sides, 0, sizeof(struct RomBattleInputState) * 2u);
}

/* 0x08007964: BattleInput_Update */
void RomBattleInputUpdate(struct RomBattleInputState sides[2], u32 side, u16 newHeld) {
    struct RomBattleInputState *s;
    u16 prev;

    if (!sides || side >= 2u) {
        return;
    }
    s = &sides[side];
    prev = s->held;
    s->held     = newHeld;
    s->pressed  = (u16)((u16)(~prev) & newHeld);
    s->released = (u16)(prev & (u16)(~newHeld));
}

/* 0x08007990: BN4_SIDE_COUNT_DOWN (asm wraps 0 -> 0xFF without clamping) */
void RomBattleSideCountDown(u8 sideAliveCount[2], u32 side) {
    if (sideAliveCount && side < 2u) {
        sideAliveCount[side] = (u8)(sideAliveCount[side] - 1u);
    }
}

/* 0x08007DC0: BattleGetBackgroundOrMode (asm caps scaled result at 0xFF) */
u32 RomBattleScaleByPlaythrough(u8 baseVal, u8 recordFlags, u8 playthrough) {
    u32 tier = (playthrough < 2u) ? (u32)playthrough : 2u;
    u32 res;

    if ((recordFlags & 0x80u) != 0u) {
        return (u32)baseVal;
    }
    res = (u32)baseVal + 0x3Cu * tier;
    return (res > 0xFFu) ? 0xFFu : res;
}

void RomBattleQueueClear(struct RomBattleTurnQueue *q) {
    if (!q) {
        return;
    }
    memset(q->slots, 0xFF, sizeof(q->slots));
}

/* 0x08007F04: BN4_QUEUE_HEAD */
u32 RomBattleQueueIsHead(const struct RomBattleTurnQueue *q, u8 actorId) {
    if (!q) {
        return 0u;
    }
    return (q->slots[0] == actorId) ? 1u : 0u;
}

/* 0x08007F1C: BN4_QUEUE_ENTER */
u32 RomBattleQueueEnter(struct RomBattleTurnQueue *q, u8 actorId) {
    u32 i;

    if (!q || actorId == 0xFFu) {
        return 0u;
    }
    for (i = 0u; i < 8u; ++i) {
        if (q->slots[i] == actorId) {
            return 0u;
        }
        if (q->slots[i] == 0xFFu) {
            q->slots[i] = actorId;
            return 1u;
        }
    }
    return 0u;
}

/* 0x08007F46 + 0x08007F6A: BN4_QUEUE_LEAVE + move_up. As the ROM does it:
 * move_up compacts slots 0..6 only, and its fill loop writes 0xFF to slot 7
 * (not to the freed slots), so slots past the last kept one keep their bytes. */
void RomBattleQueueLeave(struct RomBattleTurnQueue *q, u8 actorId) {
    u32 i;
    u32 dst = 0u;

    if (!q) {
        return;
    }
    for (i = 0u; i < 8u; ++i) {
        if (q->slots[i] == actorId) {
            q->slots[i] = 0xFFu;
        }
    }
    for (i = 0u; i < 7u; ++i) {
        if (q->slots[i] != 0xFFu) {
            q->slots[dst++] = q->slots[i];
        }
    }
    if (dst < 7u) {
        q->slots[7] = 0xFFu;
    }
}
