/*
 * core_damage_rom.c — ROM-traced Elemental Weakness, Panel Bonus, Barrier/Aura & Lava Step
 *
 * Directly translated from MMBN4 US (RS/BM) code_01.s (0x08012C94..0x080131E2):
 *   0x08012C94  ElemWeaknessShift    (5x5 matrix dat_08012CA4: Aqua>Fire>Wood>Elec>Aqua; RS == BM)
 *   0x08012CC0  EmotionDamageScaleQ4 (dat_08012CEC: 0x18 for Full Synchro on counter-eligible hit, else 0x10)
 *   0x08012CF2  PanelElemBonusDamage (Fire on Grass=6 or Elec on Ice=7 adds +basePower)
 *   0x08012DF8  BarrierStepAndAbsorb (wind strip 0x20, timer tick, kind-4 180f->150HP regen,
 *                                     0x08012E60 BN4_ELEM_DAMAGES_SUM, HolyPanel=9 (dmg+1)>>1,
 *                                     minThreshold check, barrier break)
 *   0x0801309E  LavaPanelStep        (50 << weakness(defElem, FIRE); FireSoul form==5 heals 50 HP)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across all audited routines.
 */

#include "modern_api.h"

/* 0x08012CA4: 5x5 elemental weakness shift table [defenderElem][attackerElem] (RS == BM) */
static const u8 s_elemWeakness[5][5] = {
    { 0u, 0u, 0u, 0u, 0u }, /* 0 = None */
    { 0u, 0u, 1u, 0u, 0u }, /* 1 = Fire (weak to Aqua) */
    { 0u, 0u, 0u, 1u, 0u }, /* 2 = Aqua (weak to Elec) */
    { 0u, 0u, 0u, 0u, 1u }, /* 3 = Elec (weak to Wood) */
    { 0u, 1u, 0u, 0u, 0u }  /* 4 = Wood (weak to Fire) */
};

/* 0x08012CEC: Q4 damage multiplier by BN4_EMOTION (0x10 = 1.0x, 0x18 = 1.5x) */
static const u8 s_emotionMultQ4[6] = {
    0x10u, 0x10u, 0x18u, 0x10u, 0x10u, 0x10u
};

/* 0x08012C94: returns 1 if defenderElem is weak to attackerElem (2x = << 1), else 0 */
u32 RomElemWeaknessShift(u8 defenderElem, u8 attackerElem) {
    if (defenderElem >= 5u || attackerElem >= 5u) {
        return 0u;
    }
    return (u32)s_elemWeakness[defenderElem][attackerElem];
}

/* 0x08012C94 (cprep13 B3): unbounded ROM/bus read at 0x08012CA4 + defenderElem*5 + attackerElem,
 * matching asm `movs r2,#5; muls r0,r2,r0; adds r0,r0,r1; ldrb r0,[r1,r0]` for any 32-bit inputs. */
u32 RomGbaElemWeaknessShiftEx(const u8 *rom, u32 romSize,
                              u32 defenderElem, u32 attackerElem,
                              RomGbaBusRead8Fn busRead8, void *ctx) {
    u32 addr = 0x08012CA4u + defenderElem * 5u + attackerElem;
    if (busRead8) {
        return (u32)busRead8(addr, ctx);
    }
    if (rom && addr >= 0x08000000u && (addr - 0x08000000u) < romSize) {
        return (u32)rom[addr - 0x08000000u];
    }
    if (defenderElem < 5u && attackerElem < 5u) {
        return (u32)s_elemWeakness[defenderElem][attackerElem];
    }
    return 0u;
}

/* 0x08012CC0: EmotionDamageScaleQ4 (returns 0x10 or 0x18) */
u32 RomEmotionDamageScaleQ4(u8 defenderCounterFlag, u8 attackerChipFlags, u32 attackerEmotion) {
    if (defenderCounterFlag != 0u && (attackerChipFlags & 0x7Fu) != 0u && attackerEmotion < 6u) {
        return (u32)s_emotionMultQ4[attackerEmotion];
    }
    return 0x10u;
}

/* 0x08012CF2: PanelElemBonusDamage (Fire on Grass=6, Elec on Ice=7) */
u16 RomPanelElemBonusDamage(u8 panelType, u8 attackElem, u16 basePower) {
    if (attackElem == 1u && panelType == 6u) {
        return basePower;
    }
    if (attackElem == 3u && panelType == 7u) {
        return basePower;
    }
    return 0u;
}

/* 0x08012E60: BN4_ELEM_DAMAGES_SUM + HolyPanel (type 9) halving */
u32 RomSumElemDamages(const u16 elemDmg[5], u8 panelType) {
    u32 total;

    if (!elemDmg) {
        return 0u;
    }
    total = (u32)elemDmg[0] + (u32)elemDmg[1] + (u32)elemDmg[2] +
            (u32)elemDmg[3] + (u32)elemDmg[4];
    if (panelType == 9u) {
        total = (total + 1u) >> 1;
    }
    return total;
}

/* 0x08012DF8: BarrierStepAndAbsorb -> returns 1 if barrier absorbed incoming hits, 0 if none active */
u32 RomBarrierStepAndAbsorb(struct RomBarrierState *b, u32 hitBits,
                            const u16 elemDmg[5], u8 panelType, u8 timeStop) {
    u32 total;

    if (!b || b->kind == 0u) {
        return 0u;
    }

    /* Wind strip (hitBits & 0x20): ignored if kind==4 is currently depleted/regenerating */
    if ((hitBits & 0x20u) != 0u) {
        if (b->kind != 4u || b->hp != 0u) {
            b->kind = 0u;
            b->hp = 0u;
        }
    }

    /* Kind 4 (regenerating aura) when depleted: count up to 180 frames -> restore 150 HP */
    if (b->kind == 4u && b->hp == 0u) {
        if (timeStop == 0u) {
            b->timer = (u16)(b->timer + 1u);
            if (b->timer >= 0xB4u) {
                b->hp = 0x96u;
            }
        }
        return 0u;
    }

    /* Non-regenerating barrier timer tick */
    if (b->kind != 4u && timeStop == 0u && b->timer != 0xFFFFu) {
        if (b->timer > 1u) {
            b->timer = (u16)(b->timer - 1u);
        } else {
            b->timer = 0u;
            b->kind = 0u;
        }
    }

    /* 0x08012E60: sum incoming elemental damage & test against minThreshold */
    total = RomSumElemDamages(elemDmg, panelType);
    if (total >= (u32)b->minThreshold) {
        if ((u32)b->hp > total) {
            b->hp = (u16)((u32)b->hp - total);
        } else {
            if (b->kind != 4u) {
                b->kind = 0u;
            }
            b->timer = 0u;
            b->hp = 0u;
        }
    }
    return 1u;
}

/* 0x0801309E / 0x08013128: LavaPanelStep
 * Returns >0 for damage dealt (50 or 100), <0 for HP healed (-50 for FireSoul form==5), 0 for no trigger.
 * Sets *outResetPanelToNormal = 1 whenever the lava panel is consumed.
 */
s32 RomLavaPanelStep(u8 panelType, u8 actorActive, u8 actorElem, u8 formId,
                     u32 statusBits, u8 timeStop, u8 *outResetPanelToNormal) {
    if (outResetPanelToNormal) {
        *outResetPanelToNormal = 0u;
    }
    if (panelType != 8u) {
        return 0;
    }
    if (formId == 5u) { /* FireSoul heals 50 HP & consumes lava panel */
        if (outResetPanelToNormal) {
            *outResetPanelToNormal = 1u;
        }
        return -50;
    }
    if (timeStop != 0u || actorActive == 0u || actorElem == 1u) {
        return 0;
    }
    /* AirShoes (0x20) or statusBits & 0x0206 (invincible/etc.) immune */
    if ((statusBits & 0x00000226u) != 0u) {
        return 0;
    }
    if (outResetPanelToNormal) {
        *outResetPanelToNormal = 1u;
    }
    /* statusBits & 0x09 (e.g. barrier/guard): still consumes lava panel, 0 damage */
    if ((statusBits & 0x00000009u) != 0u) {
        return 0;
    }
    return (s32)(50u << RomElemWeaknessShift(actorElem, 1u));
}
