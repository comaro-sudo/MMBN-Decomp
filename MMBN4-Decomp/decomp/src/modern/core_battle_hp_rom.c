/*
 * core_battle_hp_rom.c — ROM-traced Battle HP Heal, Incoming Hit-Slot Sum & Hit-Taken
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s` & `code_07.s`):
 *   - 0x0800ABBA  BattleActorAddHP          (13 ROM callers; clamps to maxHp)
 *   - 0x0800AC20  BattleSumHitSlots         (2 callers; sums 5 u16 slots +0x2A..+0x32 -> +0x28)
 *   - 0x0800AC3A / 0x0800AC72  BattleSumHitSlotsHolyPanel (9 callers; Holy Panel halves ceil)
 *   - 0x080CDCE4  BN4_HIT_TAKEN             (22 callers; subtracts hit sum, returns -1/0/1)
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 5 routines.
 */

#include "modern_api.h"

/* 0x0800ABBA: adds amount to *ioHp, clamped to maxHp */
u16 RomBattleActorAddHP(u16 *ioHp, u16 maxHp, s32 amount) {
    u32 v;

    if (!ioHp) {
        return 0u;
    }
    v = (u32)(*ioHp) + (u32)amount;
    if ((s32)v > (s32)maxHp) { /* cmp/ble: signed */
        v = (u32)maxHp;
    }
    *ioHp = (u16)v;
    return (u16)v;
}

/* 0x0800AC20: sums 5 incoming hit-damage slots into totalOut */
u32 RomBattleSumHitSlots(const u16 hitSlots[5], u16 *outTotal) {
    u32 sum = 0u;
    u32 i;

    if (!hitSlots) {
        if (outTotal) {
            *outTotal = 0u;
        }
        return 0u;
    }
    for (i = 0u; i < 5u; i++) {
        sum += (u32)hitSlots[i];
    }
    if (outTotal) {
        *outTotal = (u16)sum;
    }
    return sum; /* r0: the full sum; only the stored copy is cut to 16 bits */
}

/*
 * 0x0800AC3A / 0x0800AC72: sums 5 incoming hit slots; if panelType == 9 (Holy Panel),
 * halves each slot rounding up ((dmg + 1) >> 1) in-place before summing.
 */
u16 RomBattleSumHitSlotsHolyPanel(u16 hitSlots[5], u8 panelType, u16 *outTotal) {
    u32 shift = (panelType == 9u) ? 1u : 0u;
    u32 sum = 0u;
    u32 i;

    if (!hitSlots) {
        if (outTotal) {
            *outTotal = 0u;
        }
        return 0u;
    }
    for (i = 0u; i < 5u; i++) {
        u32 d = ((u32)hitSlots[i] + shift) >> shift;
        hitSlots[i] = (u16)d;
        sum += d;
    }
    if (outTotal) {
        *outTotal = (u16)sum;
    }
    return (u16)sum;
}

/*
 * 0x080CDCE4: BN4_HIT_TAKEN
 *   - Sums hitSlots[0..4] -> totalDmg.
 *   - If dryRun == 0: subtracts totalDmg from *ioHp; returns -1 if <= 0 (deleted).
 *   - Otherwise (survived or dryRun != 0):
 *       *outFlashWhite = (totalDmg > 0) ? 1 : 0;
 *       returns 1 if (dryRun != 0 && totalDmg > 0), else 0.
 */
s32 RomBattleHitTaken(s16 *ioHp,
                      const u16 hitSlots[5],
                      u8 dryRun,
                      u8 *outFlashWhite,
                      u16 *outTotalDmg) {
    u16 dmg = RomBattleSumHitSlots(hitSlots, outTotalDmg);

    if (outFlashWhite) {
        *outFlashWhite = 0u;
    }
    if (dryRun == 0u) {
        if (!ioHp) {
            return -1;
        }
        *ioHp = (s16)((s32)(*ioHp) - (s32)dmg);
        if (*ioHp <= 0) {
            return -1;
        }
    }
    if (dmg != 0u) {
        if (outFlashWhite) {
            *outFlashWhite = 1u;
        }
        if (dryRun != 0u) {
            return 1;
        }
    }
    return 0;
}
