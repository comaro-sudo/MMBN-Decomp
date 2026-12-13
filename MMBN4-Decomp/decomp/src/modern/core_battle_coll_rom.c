/*
 * core_battle_coll_rom.c — ROM-traced Battle Collision-Data, Counter & Enemy ID Raise
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`):
 *   - 0x0800AFBC  BattleCollSetCounter      (84 ROM callers)
 *   - 0x0800AFDA  BattleCollClearTimersA    (clears status2 & 0x1FE, timers +0x28..+0x32, +0x36)
 *   - 0x0800AFF6  BattleCollClearTimersAll  (same + timer +0x34)
 *   - 0x0800B018  BattleCollSetGuardTimer   (stores +0x1C, sets status bit 0x08)
 *   - 0x0800B026  BattleCollClearGuardTimer (clears +0x1C, clears status bit 0x08)
 *   - 0x0800B036  BN4_ID_RAISE              (playthrough enemy-ID tier promotion)
 *   - 0x0800B08E  BattleCollCheckStunHit    (hits & 0x40 -> +0x0F=0x12, status2 |= 0x8000, &= ~6)
 *   - 0x0800B0CA  BattleCollCheckOppositeFlag (checks opposing player status2 & 0x2000)
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 8 routines.
 */

#include "modern_api.h"

/* 0x0800AFBC: sets collision counter byte (+0x0B) unless player actor & !isThunderDerived & battleKind < 0x46 */
void RomBattleCollSetCounter(struct RomBattleCollData *cd,
                             u8 actorKind,
                             u8 isThunderDerived,
                             u8 battleKind,
                             u8 counterVal) {
    if (!cd) {
        return;
    }
    if (actorKind == 0u && isThunderDerived != 0u && battleKind < 0x46u) {
        return;
    }
    cd->counterByte = counterVal;
}

/* 0x0800AFDA / 0x0800AFF6 */
void RomBattleCollClearTimers(struct RomBattleCollData *cd, u8 includeTimer34) {
    if (!cd) {
        return;
    }
    cd->statusBits2 &= ~0x000001FEu;
    cd->timer28 = 0u;
    cd->timer2C = 0u;
    cd->timer2E = 0u;
    cd->timer30 = 0u;
    cd->timer32 = 0u;
    if (includeTimer34) {
        cd->timer34 = 0u;
    }
    cd->timer36 = 0u;
}

/* 0x0800B018 */
void RomBattleCollSetGuardTimer(struct RomBattleCollData *cd, u16 frames) {
    if (!cd) {
        return;
    }
    cd->guardTimer1C = frames;
    cd->statusBits |= 0x08u;
}

/* 0x0800B026 */
void RomBattleCollClearGuardTimer(struct RomBattleCollData *cd) {
    if (!cd) {
        return;
    }
    cd->guardTimer1C = 0u;
    cd->statusBits &= ~0x08u;
}

/*
 * 0x0800B036: BN4_ID_RAISE
 *   Promotes an enemy ID based on playthrough (clamped to 2) and enemy record tier (+5):
 *     - Skipped if (battleSpecFlags & 0x80) != 0 or enemyId == 0.
 *     - Viruses (id < 0x80): headroom = 5 - enemyTier; add min(playthrough * 2, headroom).
 *     - Navis/Bosses (0x80 <= id < 0xE4): headroom = 2 - enemyTier; add min(playthrough, headroom).
 *     - id >= 0xE4: unchanged.
 */
u32 RomBattleIdRaise(u32 enemyId, u8 enemyTier, u8 battleSpecFlags, u8 playthrough) {
    s32 pt;
    s32 headroom;

    if ((battleSpecFlags & 0x80u) != 0u || enemyId == 0u) {
        return enemyId;
    }
    pt = (s32)playthrough;
    if (pt > 2) {
        pt = 2;
    }
    if (enemyId < 0x80u) {
        headroom = 5 - (s32)enemyTier;
        if (headroom <= 0) {
            return enemyId;
        }
        pt *= 2;
        if (pt > headroom) {
            pt = headroom;
        }
        return enemyId + (u32)pt;
    }
    if (enemyId < 0xE4u) {
        headroom = 2 - (s32)enemyTier;
        if (headroom <= 0) {
            return enemyId;
        }
        if (pt > headroom) {
            pt = headroom;
        }
        return enemyId + (u32)pt;
    }
    return enemyId;
}

/* 0x0800B08E / 0x0800B0AC */
u32 RomBattleCollCheckStunHit(struct RomBattleCollData *cd) {
    if (!cd || (cd->hitsWord54 & 0x40u) == 0u) {
        return 0u;
    }
    cd->stunTimer0F = 0x12u;
    cd->statusBits2 |= 0x00008000u;
    cd->statusBits2 &= ~0x00000006u;
    return 1u;
}

/* 0x0800B0CA: returns 0 if side != battleSide && hasPlayer && (playerStatusBits2 & 0x2000), else 1 */
u32 RomBattleCollCheckOppositeFlag(u8 side,
                                   u8 battleSide,
                                   u8 hasPlayer,
                                   u32 playerStatusBits2) {
    if ((side ^ battleSide) == 0u || !hasPlayer) {
        return 1u;
    }
    return ((playerStatusBits2 & 0x00002000u) != 0u) ? 0u : 1u;
}
