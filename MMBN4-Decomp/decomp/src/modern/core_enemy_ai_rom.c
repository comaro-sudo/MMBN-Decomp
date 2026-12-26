/*
 * core_enemy_ai_rom.c — ROM-traced shared battle AI helpers (code_00.s)
 * and reference enemy AI decision leaves (Mettaur, code_07.s).
 *
 * Prep for C4-B3 hooking, providing a clean GBA-EWRAM template for porting
 * the remaining boss/Navi/virus AI modules (Duo, Bass, Soul Navis, viruses).
 *
 * Shared AI helpers (code_00.s, RS == BM):
 *   0x0800A17A  RomAiTargetRowOrSelf      (BN4_ENEMY_PLAYER_ROW pure leaf)
 *   0x0800A192  RomAiTargetColRowOrSelf   (opponent col/row or self pure leaf)
 *   0x0800AE10  RomAiInRangeExclusiveLow  (min(a,b) < v <= max(a,b))
 *   0x0800AE30  RomAiInRangeInclusive     (inclusive range check w/ ROM quirk)
 *   0x0800BFB6  RomAiSetRequestBits       ([ai+0x44] |= mask)
 *   0x0800BFC0  RomAiClearRequestBits     (BN4_AI_REQUESTS_CLEAR: [ai+0x44] &= ~mask)
 *   0x0800BFCA  RomAiGetRequestBits       (return [ai+0x44]; also 0x0800BFD0)
 *   0x0800BFD6  RomAiGetCurrentQueuedChip (reads current chip from side queue 0x02035CB0)
 *   0x0800BFEA  RomAiQueueSlotAddr        (0x02035CB0 + side * 0x50)
 *   0x0800BFF4  RomAiOfSideAddr           (BN4_AI_OF_SIDE: 0x02035B20 + side * 0xC0)
 *   0x0800C052  RomAiKarmaPaletteTier     (karma -> 4 / 0 / 3 / 2)
 *   0x0800C09A  RomAiTakeSideData         (BN4_AI_TAKE: [actor+0x58] = AI_OF_SIDE)
 *
 * Reference Enemy AI pattern (Mettaur, code_07.s, RS addr; BM = RS + 0x0C):
 *   0x080B36E8  RomMettaurDecideState     (queue-head / guard / wait / blind / confuse / chase / attack)
 *   0x080B37C0  RomMettaurConfusedWaitStep(confused RNG attack chance & 50-frame wait timer)
 *   0x080B37F8  RomMettaurNextChaseRow    (row step toward targetRow)
 */

#include "core_ewram_rom.h"

#define AI_DATA_BASE   0x02035B20u
#define AI_DATA_STRIDE 0xC0u
#define AI_QUEUE_BASE  0x02035CB0u
#define AI_QUEUE_STRIDE 0x50u

/* 0x0800A17A: BN4_ENEMY_PLAYER_ROW (pure leaf after BN4_FIND_PLAYER) */
u8 RomAiTargetRowOrSelf(const u8 *ewram, u32 actorAddr, u32 targetActorAddr) {
    if (!ewram) {
        return 0u;
    }
    if (targetActorAddr != 0u && ew_ok(targetActorAddr + 0x13u, 1u, 1u)) {
        return ew_r8(ewram, targetActorAddr + 0x13u);
    }
    if (ew_ok(actorAddr + 0x13u, 1u, 1u)) {
        return ew_r8(ewram, actorAddr + 0x13u);
    }
    return 0u;
}

/* 0x0800A192: opponent (col, row) or self (col, row) */
void RomAiTargetColRowOrSelf(const u8 *ewram, u32 actorAddr, u32 targetActorAddr,
                             u8 *outCol, u8 *outRow) {
    u32 src = (targetActorAddr != 0u) ? targetActorAddr : actorAddr;
    u8 col = 0u, row = 0u;
    if (ewram && ew_ok(src + 0x12u, 2u, 1u)) {
        col = ew_r8(ewram, src + 0x12u);
        row = ew_r8(ewram, src + 0x13u);
    }
    if (outCol) { *outCol = col; }
    if (outRow) { *outRow = row; }
}

/* 0x0800AE10: returns 1 if min(a,b) < v <= max(a,b), else 0 */
u32 RomAiInRangeExclusiveLow(s32 a, s32 b, s32 v) {
    if (a <= b) {
        return (v > a && v <= b) ? 1u : 0u;
    }
    return (v > b && v <= a) ? 1u : 0u;
}

/* 0x0800AE30: inclusive range check (preserves asm's blt/ble asymmetry) */
u32 RomAiInRangeInclusive(s32 a, s32 b, s32 v) {
    if (a == v || b == v) {
        return 1u;
    }
    if (a <= b) {
        return (v > a && v <= b) ? 1u : 0u;
    }
    return (v >= b && v <= a) ? 1u : 0u;
}

/* 0x0800BFB6 */
void RomAiSetRequestBits(u8 *ewram, u32 actorAddr, u32 mask) {
    u32 ai;
    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        return;
    }
    ai = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(ai + 0x44u, 4u, 4u)) {
        return;
    }
    ew_w32(ewram, ai + 0x44u, ew_r32(ewram, ai + 0x44u) | mask);
}

/* 0x0800BFC0: BN4_AI_REQUESTS_CLEAR */
void RomAiClearRequestBits(u8 *ewram, u32 actorAddr, u32 mask) {
    u32 ai;
    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        return;
    }
    ai = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(ai + 0x44u, 4u, 4u)) {
        return;
    }
    ew_w32(ewram, ai + 0x44u, ew_r32(ewram, ai + 0x44u) & ~mask);
}

/* 0x0800BFCA / 0x0800BFD0 */
u32 RomAiGetRequestBits(const u8 *ewram, u32 actorAddr) {
    u32 ai;
    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        return 0u;
    }
    ai = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(ai + 0x44u, 4u, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, ai + 0x44u);
}

/* 0x0800BFEA */
u32 RomAiQueueSlotAddr(u32 side) {
    return AI_QUEUE_BASE + side * AI_QUEUE_STRIDE;
}

/* 0x0800BFD6 */
u16 RomAiGetCurrentQueuedChip(const u8 *ewram, u32 actorAddr) {
    u32 side, qAddr, idx, off;
    if (!ewram || !ew_ok(actorAddr + 0x16u, 1u, 1u)) {
        return 0u;
    }
    side = (u32)ew_r8(ewram, actorAddr + 0x16u);
    qAddr = RomAiQueueSlotAddr(side);
    if (!ew_ok(qAddr, 4u, 2u)) {
        return 0u;
    }
    idx = (u32)ew_r8(ewram, qAddr);
    off = 2u + (idx << 1);
    if (!ew_ok(qAddr + off, 2u, 2u)) {
        return 0u;
    }
    return ew_r16(ewram, qAddr + off);
}

/* 0x0800BFF4: BN4_AI_OF_SIDE */
u32 RomAiOfSideAddr(u32 side) {
    return AI_DATA_BASE + side * AI_DATA_STRIDE;
}

/* 0x0800C052: karma -> palette tier (4 if >=1000, 0 if >=500, 3 if >=470, else 2) */
u32 RomAiKarmaPaletteTier(s32 karma) {
    if (karma >= 1000) {
        return 4u;
    }
    if (karma >= 500) {
        return 0u;
    }
    if (karma >= 470) {
        return 3u;
    }
    return 2u;
}

/* 0x0800C09A: BN4_AI_TAKE */
void RomAiTakeSideData(u8 *ewram, u32 actorAddr) {
    u32 side;
    if (!ewram || !ew_ok(actorAddr + 0x16u, 1u, 1u) || !ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        return;
    }
    side = (u32)ew_r8(ewram, actorAddr + 0x16u);
    ew_w32(ewram, actorAddr + 0x58u, RomAiOfSideAddr(side));
}

/* 0x080B36E8 (RS; BM 0x080B36F4): Mettaur AI decision state.
 * Call-site invariant (verified in code_07.s:7235-7236): only reached via
 * dat_080B36DC inside sub_080B36B4, which sets r6 = r5 + 0x80. */
void RomMettaurDecideState(u8 *ewram, u32 actorAddr, u32 isQueueHead,
                           u32 statusBits, u8 targetRow) {
    u32 aiExt = actorAddr + 0x80u;
    if (!ewram || !ew_ok(actorAddr, 0x88u, 4u)) {
        return;
    }
    if (isQueueHead == 0u) {
        if (ew_r8(ewram, actorAddr + 4u) != 0u) {
            ew_w8(ewram, actorAddr + 9u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
        return;
    }
    if (ew_r8(ewram, actorAddr + 7u) == 0u) {
        ew_w8(ewram, actorAddr + 7u, 0x1Eu);
        ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return;
    }
    if ((statusBits & 0x00004000u) != 0u) {
        return; /* Blind: idle */
    }
    if ((statusBits & 0x0000A000u) != 0u) {
        ew_w8(ewram, aiExt + 0u, 8u);
        ew_w16(ewram, aiExt + 2u, 0u);
        return;
    }
    if (targetRow != ew_r8(ewram, actorAddr + 0x13u)) {
        ew_w8(ewram, aiExt + 0u, 4u);
        ew_w16(ewram, aiExt + 2u, 0u);
        return;
    }
    ew_w8(ewram, actorAddr + 9u, 9u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* 0x080B37C0 (RS; BM 0x080B37CC): Mettaur confused wait / random shockwave step.
 * Call-site invariant (verified in code_07.s:7375): only reached via
 * dat_080B3798 inside sub_080B3786 <- sub_080B36B4, where r6 = r5 + 0x80. */
void RomMettaurConfusedWaitStep(u8 *ewram, u32 actorAddr, u32 rngVal) {
    u32 aiExt = actorAddr + 0x80u;
    u16 t;
    if (!ewram || !ew_ok(actorAddr, 0x88u, 4u)) {
        return;
    }
    if (ew_r8(ewram, aiExt + 3u) == 0u) {
        ew_w8(ewram, aiExt + 3u, 1u);
        if ((rngVal & 0x0Fu) < 2u) {
            ew_w8(ewram, actorAddr + 9u, 9u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, aiExt + 0u, 0u);
            ew_w16(ewram, aiExt + 2u, 0u);
            return;
        }
        ew_w16(ewram, actorAddr + 0x20u, 0x32u);
    }
    t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, t);
    if (t == 0u) {
        ew_w8(ewram, aiExt + 0u, 0u);
        ew_w16(ewram, aiExt + 2u, 0u);
    }
}

/* 0x080B37F8 (RS; BM 0x080B3804): Mettaur row-step toward targetRow */
u8 RomMettaurNextChaseRow(u8 selfRow, u8 targetRow) {
    return (targetRow < selfRow) ? (u8)(selfRow - 1u) : (u8)(selfRow + 1u);
}

/* 0x0800B9B1 (BN4_NAVI_PALETTE_NUMBERS, 15 entries, RS == BM) */
static const u8 s_naviPaletteNumbers[15] = {
    1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 1u, 2u, 1u, 1u
};

/* 0x0800B990 (cprep3 B3 helper): BN4_NAVI_PALETTE_NUMBERS[naviId] */
u8 RomNaviGetPaletteNumber(u8 naviId) {
    return (naviId < 15u) ? s_naviPaletteNumbers[naviId] : 0u;
}

/* 0x0800C078 (cprep3 B3): special palette index (2 if naviId == 0, else sub_0800B990) */
u8 RomNaviGetSpecialPalette(u8 naviId) {
    if (naviId == 0u) {
        return 2u;
    }
    return RomNaviGetPaletteNumber(naviId);
}
