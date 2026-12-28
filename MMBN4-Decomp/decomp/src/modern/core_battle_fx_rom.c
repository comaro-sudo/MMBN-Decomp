/*
 * core_battle_fx_rom.c — ROM-traced Battle FX Jitter, RelDir, PausedBlink & HP-Bug Drain
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon:
 *   - 0x08014620  BattleJitterXZ      (`code_01.s`, 26 ROM callers; 0 CPSR-flag callers)
 *   - 0x08014646  BattleRelDirMask    (`code_01.s`, 1 caller; 4-bit dir mask)
 *   - 0x0801466A  BN4_PAUSED_BLINK    (`code_01.s`, 10 ROM callers; 0 CPSR-flag callers)
 *   - 0x0800C164  BattleHpBugDrain    (`code_00.s`, battle HP-bug periodic 1-HP drain)
 */

#include "modern_api.h"

/* 0x08014620: adds centered Q16.16 RNG jitter to *ioX and *ioZ using single StepRNG draw */
void RomBattleJitterXZ(u32 mask, s32 *ioX, s32 *ioZ, u32 *rngState) {
    u32 r;
    s32 half;
    s32 dx;
    s32 dz;

    if (!ioX || !ioZ || !rngState) {
        return;
    }
    r = StepRNG(rngState);
    half = (s32)(mask >> 1);
    dx = (s32)((u32)((s32)(r & mask) - half) << 16);
    dz = (s32)((u32)((s32)((r >> 16) & mask) - half) << 16);
    *ioX += dx;
    *ioZ += dz;
}

/* 0x08014646: 4-bit direction mask (bit 3: x0>x1, bit 2: x0<x1, bit 1: y0>y1, bit 0: y0<y1) */
u32 RomBattleRelDirMask(s32 x0, s32 y0, s32 x1, s32 y1) {
    u32 mx = (x0 > x1) ? 8u : ((x0 < x1) ? 4u : 0u);
    u32 my = (y0 > y1) ? 2u : ((y0 < y1) ? 1u : 0u);
    return mx | my;
}

/*
 * 0x0801466A: BN4_PAUSED_BLINK
 *   When (battleSpecFlags & 0x20) != 0:
 *     - if (battleClock & 1) == 0 && (appearBits & 1) == 0: clears actorFlags0 bit 0x02
 *     - otherwise: sets actorFlags0 bit 0x02
 */
void RomBattlePausedBlink(u8 *ioActorFlags0,
                          u8 battleSpecFlags,
                          u32 battleClock,
                          u32 appearBits) {
    if (!ioActorFlags0 || (battleSpecFlags & 0x20u) == 0u) {
        return;
    }
    if ((battleClock & 1u) == 0u && (appearBits & 1u) == 0u) {
        *ioActorFlags0 &= (u8)~0x02u;
    } else {
        *ioActorFlags0 |= 0x02u;
    }
}

/*
 * 0x0800C164: periodic 1-HP drain tick (NaviCust HP-drain bug; fixed cprep23 A6).
 *   Counts timer in 32 bits before storing the low byte, matching ARM7TDMI
 *   `ldrb r3; adds r3, #1; strb r3; cmp r3, r0; blt` (0xFF -> 0x100 still drains).
 *   Returns 1 if 1 HP was drained this frame, 0 otherwise.
 */
u32 RomBattleHpBugDrainStep(u16 *ioHp,
                            u8 *ioTimer,
                            u8 drainInterval,
                            u8 timeStopped) {
    u32 nextTimer;
    if (!ioHp || !ioTimer || timeStopped || *ioHp <= 1u) {
        return 0u;
    }
    if (drainInterval == 0u) {
        *ioTimer = 0u;
        return 0u;
    }
    nextTimer = (u32)(*ioTimer) + 1u;
    *ioTimer = (u8)nextTimer;
    if ((s32)nextTimer < (s32)(u32)drainInterval) {
        return 0u;
    }
    *ioTimer = 0u;
    *ioHp = (u16)(*ioHp - 1u);
    return 1u;
}
