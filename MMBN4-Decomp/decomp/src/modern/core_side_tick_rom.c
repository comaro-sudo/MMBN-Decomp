#include "core_ewram_rom.h"

/*
 * core_side_tick_rom.c
 *
 * ROM-traced Side Record (0x020374B0, 2 x 0x1B0 bytes), Plus-Chip element
 * timers, per-frame Player Tick, Marking status, and HUD Plus-Icon selector
 * from MMBN4 (RS/BM):
 *   - 0x08022D8A (sub_08022D8A): RomSideRecordGet / BN4_SIDE_RECORD (33 callers)
 *   - 0x08022D96 (sub_08022D96): RomSideRecordReset (3 callers)
 *   - 0x08022E20 (sub_08022E20): RomSideRecordsInitAll (1 caller)
 *   - 0x08022E3C (sub_08022E3C): RomPlayerTickStep / BN4_PLAYER_TICK (1 caller)
 *   - 0x08022F0C (sub_08022F0C): RomSideLookupThreshold0170 (1 caller)
 *   - 0x08022F1C (sub_08022F1C): RomSideSetModeTimer480 (dispatch)
 *   - 0x08022F2C (sub_08022F2C): RomSideClearMode (3 callers)
 *   - 0x08022F40 (sub_08022F40): RomSideClearModeIf3 (dispatch)
 *   - 0x08022F5A (sub_08022F5A): RomSideActivateMarking / BN4_MARKING (dispatch)
 *   - 0x08022F6A (sub_08022F6A): RomSideSetFlag0F (dispatch)
 *   - 0x08014CC0 (sub_08014CC0): RomHudSelectPlusIcon / BN4_HUD_PLUS_ICON (dispatch)
 *
 * Total: 42 direct ROM callers + dispatch entries, 0 CPSR-flag callers.
 */

/* 0x08022D68 (BM 0x08022D6C, cprep5 B3, fixed cprep13 B1): subtract `amount` from
 * [BN4_SIDE_RECORD(side)+0x28], clamped at 0 via ARM7TDMI `subs; bge` (signed compare
 * (s32)cur >= amount, wrapping u32 subtract, zero signed-overflow UB). Works for any
 * `side` whose record lies in EWRAM (including side >= 2). Returns resulting u16. */
u16 RomGbaSideRecordSubHp28(u8 *ewram, u32 side, s32 amount) {
    u32 addr = 0x020374B0u + side * 0x1B0u + 0x28u;
    u32 cur;
    u32 res;
    if (!ewram || !ew_ok(addr, 2u, 2u)) {
        return 0u;
    }
    cur = ew_r16(ewram, addr);
    res = ((s32)cur >= amount) ? (cur - (u32)amount) : 0u;
    ew_w16(ewram, addr, (u16)res);
    return (u16)res;
}

/* 0x08022D68 (BM 0x08022D6C, cprep13 B1): full 32-bit r0 result variant */
u32 RomGbaSideRecordSubHp28Ex(u8 *ewram, u32 side, u32 amount, u32 *outRecAddr) {
    u32 rec = 0x020374B0u + side * 0x1B0u;
    u32 addr = rec + 0x28u;
    u32 cur;
    u32 res;
    if (outRecAddr) {
        *outRecAddr = rec;
    }
    if (!ewram || !ew_ok(addr, 2u, 2u)) {
        return 0u;
    }
    cur = ew_r16(ewram, addr);
    res = ((s32)cur >= (s32)amount) ? (cur - amount) : 0u;
    ew_w16(ewram, addr, (u16)res);
    return res;
}

/* sub_08022D8A (BN4_SIDE_RECORD): 0x020374B0 + side * 0x1B0 */
struct RomSideRecord *RomSideRecordGet(struct RomSideRecord sides[2], u8 side)
{
    if (!sides || side >= 2u) {
        return 0;
    }
    return &sides[side];
}

/* sub_08022D96: initialize/reset one side's record */
void RomSideRecordReset(struct RomSideRecord *rec)
{
    if (!rec) {
        return;
    }
    rec->field03 = 0u;
    rec->field2A = 0u;
    rec->word18 = 0xFFFFFFFFu;
    rec->word1C = 0xFFFFFFFFu;
    rec->word20 = 0xFFFFFFFFu;
    rec->timer02 = 0xB4u; /* 180 frames */
}

/* sub_08022E20: zero both side records (0x360 B) and report whether
 * battle flag 0x10 should be set (when naviStat26 == 2). */
u8 RomSideRecordsInitAll(struct RomSideRecord sides[2], u8 naviStat26)
{
    u32 i;
    if (sides) {
        for (i = 0u; i < 2u; i++) {
            sides[i].active00 = 0u;
            sides[i].timer02 = 0u;
            sides[i].field03 = 0u;
            sides[i].mode0B = 0u;
            sides[i].flag0F = 0u;
            sides[i].markingTimer16 = 0u;
            sides[i].word18 = 0u;
            sides[i].word1C = 0u;
            sides[i].word20 = 0u;
            sides[i].field28 = 0u;
            sides[i].field2A = 0u;
            sides[i].timer2E = 0u;
            sides[i].timer3A = 0u;
            sides[i].timer3C = 0u;
        }
    }
    return (naviStat26 == 2u) ? 0x10u : 0u;
}

/* sub_08022E3C (BN4_PLAYER_TICK): step per-frame Plus-chip element timers,
 * active side-record timers, Marking guard pulse, and AI timers.
 * Returns 1 if Marking pulsed RomBattleCollSetGuardTimer(2) this frame. */
u8 RomPlayerTickStep(u8 timeStopped,
                     struct RomPlayerAiTimers *ai,
                     struct RomSideRecord *sideRec,
                     struct RomBattleCollData *collData)
{
    u32 i;
    u8 markingPulsed = 0u;

    if (timeStopped != 0u) {
        return 0u;
    }

    /* AI +0x3C..+0x42: four u16 element Plus-chip timers */
    if (ai) {
        for (i = 0u; i < 4u; i++) {
            if (ai->plusTimers[i] != 0u) {
                ai->plusTimers[i]--;
            }
        }
    }

    /* Side record timers (only when sideRec->active00 != 0) */
    if (sideRec && sideRec->active00 != 0u) {
        if (sideRec->timer2E != 0u) {
            sideRec->timer2E--;
        }
        if (sideRec->timer3A != 0u) {
            sideRec->timer3A--;
        }
        if (sideRec->timer3C != 0u) {
            sideRec->timer3C--;
        }
        if (sideRec->markingTimer16 != 0u) {
            sideRec->markingTimer16--;
            markingPulsed = 1u;
            if (collData) {
                RomBattleCollSetGuardTimer(collData, 2u);
            }
        }
    }

    /* AI +0x3A (u16) and +0x1A (u8) */
    if (ai) {
        if (ai->timer3A != 0u) {
            ai->timer3A--;
        }
        if (ai->timer1A != 0u) {
            ai->timer1A--;
        }
    }

    return markingPulsed;
}

/* sub_08022F0C: read table[idx], clamping values >= 0x170 to 0 */
u16 RomSideLookupThreshold0170(const u16 *table, u32 tableLen, u32 idx)
{
    u16 v;
    if (!table || idx >= tableLen) {
        return 0u;
    }
    v = table[idx];
    return (v < 0x0170u) ? v : 0u;
}

/* sub_08022F1C: set mode0B and arm timer2E = 0x1E0 (480 frames) */
void RomSideSetModeTimer480(struct RomSideRecord *rec, u8 modeVal)
{
    if (!rec) {
        return;
    }
    rec->mode0B = modeVal;
    rec->timer2E = 0x01E0u;
}

/* sub_08022F2C: clear mode0B = 0xFF, timer2E = 0, flag0F = 0 */
void RomSideClearMode(struct RomSideRecord *rec)
{
    if (!rec) {
        return;
    }
    rec->mode0B = 0xFFu;
    rec->timer2E = 0u;
    rec->flag0F = 0u;
}

/* sub_08022F40: clear mode only when mode0B == 3 */
void RomSideClearModeIf3(struct RomSideRecord *rec)
{
    if (!rec || rec->mode0B != 3u) {
        return;
    }
    rec->flag0F = 0u;
    rec->timer2E = 0u;
    rec->mode0B = 0xFFu;
}

/* sub_08022F5A (BN4_MARKING): arm markingTimer16 = 600 (0x96 << 2) */
void RomSideActivateMarking(struct RomSideRecord *rec)
{
    if (!rec) {
        return;
    }
    rec->markingTimer16 = 600u;
}

/* sub_08022F6A: set flag0F = 1 */
void RomSideSetFlag0F(struct RomSideRecord *rec)
{
    if (!rec) {
        return;
    }
    rec->flag0F = 1u;
}

/* sub_08014CC0 (BN4_HUD_PLUS_ICON): scan plusTimers[0..3] for first nonzero.
 * Writes (idx * 4) into *outHudSlotByte (0, 4, 8, 12, or 16 = none).
 * Returns active element index 0..3, or 0xFF if none running. */
u8 RomHudSelectPlusIcon(const u16 plusTimers[4], u8 *outHudSlotByte)
{
    u32 i;
    if (!plusTimers) {
        if (outHudSlotByte) {
            *outHudSlotByte = 0x10u;
        }
        return 0xFFu;
    }
    for (i = 0u; i < 4u; i++) {
        if (plusTimers[i] != 0u) {
            if (outHudSlotByte) {
                *outHudSlotByte = (u8)(i << 2);
            }
            return (u8)i;
        }
    }
    if (outHudSlotByte) {
        *outHudSlotByte = 0x10u;
    }
    return 0xFFu;
}
