/*
 * core_battle_col_rom.c — ROM-traced battle collision status, barrier, and poison/grass steps
 * NOTE (cprep9 D2): For GBA EWRAM barrier & status-bit hooks (0x08012DCE..0x08012FB0),
 * core_status_effects_rom.c (RomStatus*) is canonical; this host-struct copy stays until wrappers move.
 *
 * Directly translated from MMBN4 US (RS/BM) code_01.s:
 *   0x08012DCE  BN4_BARRIER_SET           (loads hp, auraThreshold, duration from BN4_BARRIER_KINDS)
 *   0x08012DEC  BN4_BARRIER_CLEAR
 *   0x08012DF8  BN4_BARRIER_WIND_STRIP    (bit 0x20 wind strips active barrier)
 *   0x08012F82  BattleSetStatusBits       (+0x64)
 *   0x08012F8C  BattleClearStatusBits     (+0x64)
 *   0x08012F96  BattleGetStatusBits       (+0x64)
 *   0x08012F9C  BattleSetStatusBits2      (+0x68)
 *   0x08012FA6  BattleClearStatusBits2    (+0x68)
 *   0x08012FB0  BattleGetStatusBits2      (+0x68)
 *   0x08012FB6  WoodSoulGrassHealStep     (panelType==6, form==12, healTick==0 -> +1 HP)
 *   0x08012FF2  PoisonAndGrassPanelStep   (panelType==4 every 7f +1 dmg; panelType==6 Wood +1 HP)
 */

#include <string.h>
#include "modern_api.h"

void RomBattleColClear(struct RomBattleColState *col) {
    if (!col) {
        return;
    }
    memset(col, 0, sizeof(*col));
}

/* 0x08012DCE: BN4_BARRIER_SET */
void RomBattleBarrierSet(struct RomBattleColState *col, u8 kind) {
    struct RomBarrierSpec spec;

    if (!col) {
        return;
    }
    spec = RomBarrierGetSpec(kind);
    col->barrierKind      = kind;
    col->barrierHp        = spec.hp;
    col->barrierAura      = spec.auraThreshold;
    col->barrierFrames    = spec.durationFrames;
}

/* 0x08012DEC: BN4_BARRIER_CLEAR */
void RomBattleBarrierClear(struct RomBattleColState *col) {
    if (!col) {
        return;
    }
    col->barrierKind = 0u;
    col->barrierHp   = 0u;
}

/* 0x08012DF8 (wind strip check): returns 1 if barrier was stripped by Wind (hitFlags & 0x20) */
u32 RomBattleBarrierCheckWindStrip(struct RomBattleColState *col, u32 hitFlags) {
    if (!col || col->barrierKind == 0u) {
        return 0u;
    }
    if (col->barrierKind == 4u && col->barrierHp == 0u) {
        return 0u;
    }
    if ((hitFlags & 0x20u) != 0u) {
        col->barrierKind = 0u;
        col->barrierHp   = 0u;
        return 1u;
    }
    return 0u;
}

/* 0x08012F82 / 0x08012F8C / 0x08012F96 */
void RomBattleSetStatusBits(struct RomBattleColState *col, u32 mask) {
    if (col) { col->statusBits |= mask; }
}

void RomBattleClearStatusBits(struct RomBattleColState *col, u32 mask) {
    if (col) { col->statusBits &= ~mask; }
}

u32 RomBattleGetStatusBits(const struct RomBattleColState *col) {
    return col ? col->statusBits : 0u;
}

/* 0x08012F9C / 0x08012FA6 / 0x08012FB0 */
void RomBattleSetStatusBits2(struct RomBattleColState *col, u32 mask) {
    if (col) { col->statusBits2 |= mask; }
}

void RomBattleClearStatusBits2(struct RomBattleColState *col, u32 mask) {
    if (col) { col->statusBits2 &= ~mask; }
}

u32 RomBattleGetStatusBits2(const struct RomBattleColState *col) {
    return col ? col->statusBits2 : 0u;
}

/* 0x08012FB6: WoodSoulGrassHealStep (returns 1 if +1 HP heal triggers) */
u32 RomBattleWoodSoulGrassHeal(u8 timeStopped, u8 panelType, u8 activeForm, u8 healTickTimer) {
    if (timeStopped != 0u) {
        return 0u;
    }
    if (panelType == (u8)ROM_PANEL_GRASS && activeForm == 12u && healTickTimer == 0u) {
        return 1u;
    }
    return 0u;
}

/* 0x08012FF2: PoisonAndGrassPanelStep (returns +1 if Wood-element Grass heal triggers) */
u32 RomBattlePoisonAndGrassStep(struct RomBattleColState *col,
                                u8 timeStopped, u8 actorActive,
                                u8 panelType, u8 actorElement,
                                u8 grassHealTimer) {
    if (!col || timeStopped != 0u || actorActive == 0u) {
        return 0u;
    }
    if (panelType == (u8)ROM_PANEL_POISON && (col->statusBits & 0x08000028u) == 0u) {
        s32 next = (s32)col->poisonTick - 1;
        if (next < 0) {
            col->poisonTick = 6u;
            col->pendingPoisonDmg = (u16)(col->pendingPoisonDmg + 1u);
        } else {
            col->poisonTick = (u8)next;
        }
        return 0u;
    }
    col->poisonTick = 0u;
    if (panelType == (u8)ROM_PANEL_GRASS && actorElement == 4u && grassHealTimer == 0u) {
        return 1u;
    }
    return 0u;
}
