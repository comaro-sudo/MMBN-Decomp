/*
 * core_form_rom.c — ROM-traced battle form/Soul turns, counter window, and AI attack state
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s & code_01.s:
 *   0x0800B924  ChipIdToSoulId           (pseudo-chip base 0x160 when chip[+7] == 0x0F)
 *   0x0800B93C  BattleSetSoulDuration    (BN4_FORM_FRAMES at 0x08018088)
 *   0x0800BA20  BN4_TURN_COUNT           (increment both sides' turnCount, cap 0xFF)
 *   0x0800BA3C  BattleResetSoulTurns     (BN4_FORM_TURNS at 0x080180A8)
 *   0x0800BA66  BN4_COUNTER_WINDOW       (0x10 frames when battleKind >= 0x46)
 *   0x0800BD48  BattleLoadFormLoadout    (BN4_FORM_LOADOUTS at 0x080184F0)
 *   0x0800BDAA  BN4_ATTACK_END_CLEAR     (clear +9, +0xA, +0xB, +0x30, +0x32)
 *   0x0800BFC0  BN4_AI_REQUESTS_CLEAR    (clear bitmask in AI requests)
 */

#include <string.h>
#include "modern_api.h"

/* 0x0800B924: ChipIdToSoulId (returns 0 if chipUniteClass != 0x0F) */
u32 RomChipIdToSoulId(u32 chipId, u8 chipUniteClass) {
    if (chipUniteClass != 0x0Fu || chipId < 0x160u) {
        return 0u;
    }
    return chipId - 0x160u;
}

/* 0x080180A8: BN4_FORM_TURNS (0 for Normal, 3 for forms 1..15) */
u8 RomFormGetMaxTurns(u8 form) {
    if (form == 0u || form >= 16u) {
        return 0u;
    }
    return 3u;
}

/* 0x08018088: BN4_FORM_FRAMES (0 Normal, 600 forms 1..14, 960 DarkSoul 15) */
u16 RomFormGetDurationFrames(u8 form) {
    if (form == 0u || form >= 16u) {
        return 0u;
    }
    return (form == 15u) ? 960u : 600u;
}

/* 0x0800BA20: BN4_TURN_COUNT */
void RomBattleIncrementTurnCounts(struct RomBattleAiFormState sides[2]) {
    u32 i;

    if (!sides) {
        return;
    }
    for (i = 0u; i < 2u; ++i) {
        if (sides[i].turnCount < 0xFFu) {
            sides[i].turnCount = (u8)(sides[i].turnCount + 1u);
        }
    }
}

/* 0x0800BA3C + 0x0800B93C: reset turn counter and duration frames for a form */
void RomBattleApplyFormTimers(struct RomBattleAiFormState *st, u8 form) {
    if (!st) {
        return;
    }
    st->activeForm     = form;
    st->turnCount      = 0u;
    st->maxTurns       = RomFormGetMaxTurns(form);
    st->durationFrames = RomFormGetDurationFrames(form);
}

/* 0x0800BA66: BN4_COUNTER_WINDOW */
u8 RomBattleCounterWindowFrames(u8 battleKind) {
    return (battleKind >= 0x46u) ? 0x10u : 0u;
}

/* 0x0800BD48: BattleLoadFormLoadout */
void RomBattleLoadFormLoadout(struct RomBattleAiFormState *st, u8 form,
                              const u8 formLoadout4[4],
                              u8 busterPlain, u8 busterCharge) {
    if (!st) {
        return;
    }
    if (form != 0u && formLoadout4) {
        st->loadout[0] = formLoadout4[0];
        st->loadout[1] = formLoadout4[1];
        st->loadout[2] = formLoadout4[2];
        st->loadout[3] = formLoadout4[3];
    } else {
        st->loadout[0] = 0xFFu;
        st->loadout[1] = busterPlain;
        st->loadout[2] = 0xFFu;
        st->loadout[3] = busterCharge;
    }
}

/* 0x0800BDAA: BN4_ATTACK_END_CLEAR */
void RomBattleAttackEndClear(struct RomBattleAiFormState *st) {
    if (!st) {
        return;
    }
    st->attackState   = 0u;
    st->attackSubA    = 0u;
    st->attackSubB    = 0u;
    st->attackTimerA  = 0u;
    st->attackTimerB  = 0u;
}

/* 0x0800BFC0: BN4_AI_REQUESTS_CLEAR */
void RomBattleAiRequestsClear(struct RomBattleAiFormState *st, u32 clearMask) {
    if (!st) {
        return;
    }
    st->aiRequests &= ~clearMask;
}
