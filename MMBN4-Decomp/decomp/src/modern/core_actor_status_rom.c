/*
 * core_actor_status_rom.c — ROM-traced battle actor HP, CanMove, Direction, Invisibility, Elements
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s:
 *   0x0800AB92  BattleActorSubHP         (HP subtract clamped at 0)
 *   0x0800AD2A  BN4_CAN_MOVE             (status mask 0x5040 + Sand/Hold check)
 *   0x0800AD54  BN4_CAN_MOVE_KIN         (status mask 0x1040 + Sand/Hold check)
 *   0x0800AD7E  BN4_CAN_MOVE_THIRD       (status mask 0x105040 + Sand/Hold check)
 *   0x0800AECA  BN4_CONFUSE_STEP         (confusion timer countdown)
 *   0x0800AF90  BN4_DIRECTION            (panel-to-panel screen direction 0..4)
 *   0x0800C0DA  BN4_INVISIBLE_STEP       (invis timer, 0xFFFF infinite, SFX 0xB0)
 *   0x0800C110  BN4_INVISIBLE_HIT        (clear invis timer if hitsMask != 0)
 *   0x0800C126  BN4_HIDE                 (set invis timer, status bit 4, clear draw bit 2)
 *   0x0800C13C  BN4_SHOW                 (clear invis timer & status bit 4)
 *   0x0800C964  BN4_FORM_ELEMENTS        (16-byte form element lookup)
 */

#include "modern_api.h"

/* 0x0800C964: BN4_FORM_ELEMENTS (0=Null, 1=Fire, 2=Aqua, 3=Elec, 4=Wood) */
static const u8 kRomFormElements[16] = {
    0u, 0u, 0u, 0u, 0u, 1u, 3u, 0u,
    0u, 0u, 0u, 2u, 4u, 0u, 0u, 0u
};

/* 0x0800AB92 / 0x0800AB9E: BattleActorSubHP / BattleMegaManSubHP */
s16 RomBattleSubHpClamped(s16 hp, s32 damage) {
    /* The asm reads the HP with ldrh (unsigned) and clamps on subs/bge, a
     * signed compare; a negative damage adds (stored as 16 bits). */
    u32 cur = (u16)hp;

    return ((s32)cur >= damage) ? (s16)(u16)(cur - (u32)damage) : 0;
}

/* 0x0800AD2A / 0x0800AD54 / 0x0800AD7E: BN4_CAN_MOVE variants */
u32 RomBattleCanMove(u32 statusFlags, u32 blockMask, u8 onHoldingPanel, u8 isFloating) {
    if ((statusFlags & blockMask) != 0u) {
        return 0u;
    }
    if (onHoldingPanel != 0u && isFloating == 0u) {
        return 0u;
    }
    return 1u;
}

/* 0x0800AECA: BN4_CONFUSE_STEP (returns 1 if still confused, 0 if expired) */
u32 RomBattleConfuseStep(u16 *confuseTimer, u32 *statusFlags, u32 confuseBit) {
    if (!confuseTimer || !statusFlags) {
        return 0u;
    }
    if (*confuseTimer == 0u) {
        *statusFlags &= ~confuseBit;
        return 0u;
    }
    *confuseTimer = (u16)(*confuseTimer - 1u);
    if (*confuseTimer == 0u) {
        *statusFlags &= ~confuseBit;
        return 0u;
    }
    return 1u;
}

/* 0x0800AF90: BN4_DIRECTION (0=same, 1=up, 2=down, 3=left, 4=right).
 * Matches ARM7TDMI `subs r0, r0, r2; bgt; blt` (signed comparison N==V / N!=V,
 * immune to 32-bit subtraction overflow; fixed cprep13 B2). */
u32 RomBattlePanelDirection(s32 dstCol, s32 dstRow, s32 srcCol, s32 srcRow) {
    if (dstCol > srcCol) {
        return 4u;
    }
    if (dstCol < srcCol) {
        return 3u;
    }
    if (dstRow > srcRow) {
        return 2u;
    }
    if (dstRow < srcRow) {
        return 1u;
    }
    return 0u;
}

/* 0x0800C126: BN4_HIDE */
void RomBattleActorHide(u16 *invisTimer, u32 *statusFlags, u8 *objFlags, u16 frames) {
    if (invisTimer)  { *invisTimer  = frames; }
    if (statusFlags) { *statusFlags |= 4u; }
    if (objFlags)    { *objFlags    = (u8)(*objFlags & (u8)(~2u)); }
}

/* 0x0800C13C: BN4_SHOW */
void RomBattleActorShow(u16 *invisTimer, u32 *statusFlags) {
    if (invisTimer)  { *invisTimer  = 0u; }
    if (statusFlags) { *statusFlags &= ~4u; }
}

/* 0x0800C110: BN4_INVISIBLE_HIT */
void RomBattleActorInvisOnHit(u16 *invisTimer, u32 hitsMask) {
    if (invisTimer && *invisTimer != 0u && hitsMask != 0u) {
        *invisTimer = 0u;
    }
}

/* 0x0800C0DA: BN4_INVISIBLE_STEP (returns 1 if timer just hit 0 -> play SFX 0xB0) */
u32 RomBattleActorInvisStep(u16 *invisTimer, u32 *statusFlags, u32 cancelMask) {
    u32 endedSfx = 0u;

    if (!invisTimer || !statusFlags) {
        return 0u;
    }
    if (*invisTimer != 0xFFFFu) {
        if (*invisTimer == 0u) {
            *statusFlags &= ~4u;
            return 0u;
        }
        *invisTimer = (u16)(*invisTimer - 1u);
        if (*invisTimer == 0u) {
            endedSfx = 1u;
        }
    }
    if ((*statusFlags & cancelMask) != 0u) {
        *statusFlags &= ~4u;
    } else {
        *statusFlags |= 4u;
    }
    return endedSfx;
}

/* 0x0800C964: BN4_FORM_ELEMENTS */
u8 RomFormGetElement(u8 form) {
    return (form < 16u) ? kRomFormElements[form] : 0u;
}
