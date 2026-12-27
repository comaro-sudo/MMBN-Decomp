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
 *   NOTE (cprep9 D2): For 0x0800BFD6, 0x0800BFEA, 0x0800BFF4, and 0x0800C052,
 *   core_navi_pal_rom.c is canonical (full 32-bit side / signed s32 karma); these stay until wrappers move.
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

/* 0x0800A17A (cprep25 A5): full-bus variant — when targetActorAddr != 0, reads [target+0x13]
 * via EWRAM or readMem8Fn without falling back to actorAddr on non-EWRAM targets. */
u8 RomAiTargetRowOrSelfEx(const u8 *ewram, u32 actorAddr, u32 targetActorAddr,
                          RomGbaReadMem8Fn readMem8Fn, void *ctx) {
    if (targetActorAddr != 0u) {
        if (ewram && ew_ok(targetActorAddr + 0x13u, 1u, 1u)) {
            return ew_r8(ewram, targetActorAddr + 0x13u);
        }
        if (readMem8Fn) {
            return readMem8Fn(targetActorAddr + 0x13u, ctx);
        }
        return 0u;
    }
    if (ewram && ew_ok(actorAddr + 0x13u, 1u, 1u)) {
        return ew_r8(ewram, actorAddr + 0x13u);
    }
    if (readMem8Fn) {
        return readMem8Fn(actorAddr + 0x13u, ctx);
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

/* 0x0800C08E (RS == BM, cprep8 B1): apply navi palette from 0x0800BFFE to sprite obj (+4) via 0x08002DEC */
void RomGbaEnemyApplyNaviPalette(u8 *ewram, u32 actorAddr, u8 palIdx)
{
    u32 sprOff;
    if (!ewram || !ew_ok(actorAddr + 2u, 1u, 1u)) {
        return;
    }
    sprOff = ((u32)ew_r8(ewram, actorAddr + 2u) & 0xF0u);
    if (ew_ok(actorAddr + sprOff + 4u, 1u, 1u)) {
        ew_w8(ewram, actorAddr + sprOff + 4u, palIdx);
    }
}

/* 0x080B3878 (cprep8 B1 helper): dat_080B3860 panel walkability flags by actor side (+0x16) */
void RomEnemyMettaurPanelFlags(const u8 *ewram, u32 actorAddr, u32 *outReq, u32 *outForbid)
{
    static const u32 s_req[2]    = { 0x00000010u, 0x00000030u };
    static const u32 s_forbid[2] = { 0x0F8800A0u, 0x0F880080u };
    u32 side = (ewram && ew_ok(actorAddr + 0x16u, 1u, 1u)) ? ((u32)ew_r8(ewram, actorAddr + 0x16u) & 1u) : 0u;
    if (outReq) { *outReq = s_req[side]; }
    if (outForbid) { *outForbid = s_forbid[side]; }
}

/* 0x080B3878 (cprep25 A3): unmasked full-side ROM table read (dat_080B3860 + (side << 3)). */
void RomEnemyMettaurPanelFlagsEx(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u32 actorAddr,
                                 u32 *outReq, u32 *outForbid)
{
    u32 side = (ewram && ew_ok(actorAddr + 0x16u, 1u, 1u)) ? (u32)ew_r8(ewram, actorAddr + 0x16u) : 0u;
    u32 req = 0u, forbid = 0u;
    if (rom && tableAddr >= 0x08000000u) {
        u32 off = (tableAddr - 0x08000000u) + (side << 3);
        if (off + 8u <= romSize) {
            req = (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
                  ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
            forbid = (u32)rom[off + 4u] | ((u32)rom[off + 5u] << 8) |
                     ((u32)rom[off + 6u] << 16) | ((u32)rom[off + 7u] << 24);
        }
    } else if (side < 2u) {
        RomEnemyMettaurPanelFlags(ewram, actorAddr, &req, &forbid);
    }
    if (outReq) { *outReq = req; }
    if (outForbid) { *outForbid = forbid; }
}

/* 0x080B3824 (cprep8 B1): Mettaur random adjacent-row pick (calls GetPositiveSignedRNG & 0x08009EAC) */
u32 RomEnemyMettaurPickRandRow(const u8 *ewram, u32 actorAddr, u32 rngVal,
                               RomPanelCheckFn walkFn, void *ctx,
                               u32 *outCol, u32 *outRow)
{
    static const s8 s_deltas[4] = { 1, -1, 1, 0 }; /* dat_080B3874: 0x0001FF01 */
    u32 idx = rngVal & 1u;
    u32 req = 0u, forbid = 0u;
    u32 col, row;

    if (!ewram || !ew_ok(actorAddr + 0x14u, 1u, 1u)) {
        return 0u;
    }
    RomEnemyMettaurPanelFlags(ewram, actorAddr, &req, &forbid);
    col = (u32)ew_r8(ewram, actorAddr + 0x12u);
    row = (u32)ew_r8(ewram, actorAddr + 0x13u);

    while (idx < 4u && s_deltas[idx] != 0) {
        u32 candRow = (u32)((s32)row + (s32)s_deltas[idx]);
        idx++;
        if (walkFn && walkFn(col, candRow, req, forbid, ctx) != 0u) {
            if (outCol) { *outCol = col; }
            if (outRow) { *outRow = candRow; }
            return col;
        }
    }
    return 0u;
}

/* 0x080B3758 (cprep8 B1): Mettaur chase-player-row step [CALLS UNHOOKED: sub_080B38B0] */
void RomEnemyMettaurChaseStep(u8 *ewram, u32 actorAddr, u32 aiAddr,
                              u32 targetCol, u32 targetRow,
                              RomEnemyStepFn moveStepFn, void *ctx)
{
    if (!ewram || !ew_ok(actorAddr + 0x0Cu, 1u, 1u) || !ew_ok(aiAddr + 6u, 1u, 1u)) {
        return;
    }
    if (targetCol == 0u) {
        ew_w8(ewram, actorAddr + 9u, 9u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else {
        ew_w8(ewram, aiAddr + 4u, (u8)targetCol);
        ew_w8(ewram, aiAddr + 5u, (u8)targetRow);
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        if (moveStepFn) {
            moveStepFn(ctx);
        }
    }
    ew_w8(ewram, aiAddr + 0u, 0u);
    ew_w16(ewram, aiAddr + 2u, 0u);
}

/* 0x080B37A0 (cprep8 B1): Mettaur wander step [CALLS UNHOOKED: sub_080B38B0] */
void RomEnemyMettaurWanderStep(u8 *ewram, u32 actorAddr, u32 aiAddr,
                               u32 rngVal, RomPanelCheckFn walkFn,
                               RomEnemyStepFn moveStepFn, void *ctx)
{
    u32 c = 0u, r = 0u;
    if (!ewram || !ew_ok(actorAddr + 0x0Cu, 1u, 1u) || !ew_ok(aiAddr + 6u, 1u, 1u)) {
        return;
    }
    if (RomEnemyMettaurPickRandRow(ewram, actorAddr, rngVal, walkFn, ctx, &c, &r) != 0u) {
        ew_w8(ewram, aiAddr + 4u, (u8)c);
        ew_w8(ewram, aiAddr + 5u, (u8)r);
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        if (moveStepFn) {
            moveStepFn(ctx);
        }
    }
    ew_w16(ewram, aiAddr + 2u, 4u);
}

/* 0x080B3786 (cprep8 B1): Mettaur idle substate dispatcher (0 -> 0x080B37A0, 4 -> 0x080B37C0) */
void RomEnemyMettaurIdleDispatch(u8 *ewram, u32 actorAddr, u32 aiAddr,
                                 u32 rngVal, RomPanelCheckFn walkFn,
                                 RomEnemyStepFn moveStepFn, void *ctx)
{
    u8 sub;
    if (!ewram || !ew_ok(aiAddr + 4u, 1u, 1u) || !ew_ok(actorAddr + 0x22u, 1u, 1u)) {
        return;
    }
    sub = ew_r8(ewram, aiAddr + 2u);
    if (sub == 0u) {
        RomEnemyMettaurWanderStep(ewram, actorAddr, aiAddr, rngVal, walkFn, moveStepFn, ctx);
    } else if (sub == 4u) {
        /* 0x080B37C0: wait timer / 2-in-16 chance to attack (state 9) */
        if (ew_r8(ewram, aiAddr + 3u) == 0u) {
            ew_w8(ewram, aiAddr + 3u, 1u);
            if ((rngVal & 0x0Fu) < 2u) {
                ew_w8(ewram, actorAddr + 9u, 9u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                ew_w8(ewram, aiAddr + 0u, 0u);
                ew_w16(ewram, aiAddr + 2u, 0u);
                return;
            }
            ew_w16(ewram, actorAddr + 0x20u, 0x32u);
        }
        {
            u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                ew_w8(ewram, aiAddr + 0u, 0u);
                ew_w16(ewram, aiAddr + 2u, 0u);
            }
        }
    }
}

/* --- cprep10 Part B: Mettaur move state machine 0x080B38B0 & its leaf callees --- */

static u32 AiPanelAddr(u32 col, u32 row)
{
    if (col < 1u || col > 6u || row < 1u || row > 3u) {
        return 0u;
    }
    /* cprep25 A1: exact BN4_PANEL_PTR (0x08009ABC) formula: 0x0203AC70 + ((row*8 + col) * 0x20) */
    return 0x0203AC70u + (((row << 3) + col) << 5);
}

/* 0x080143A8 (RS == BM, cprep10 B1 / cprep25 A1): BN4_RESERVE_PANEL (pure EWRAM leaf) */
u32 RomGbaPanelReserve(u8 *ewram, u32 col, u32 row, u32 actorAddr)
{
    u32 p = AiPanelAddr(col, row);
    if (!ewram || p == 0u || !ew_ok(p, 0x20u, 4u)) {
        return 0u;
    }
    if (ew_r32(ewram, p + 0x14u) != 0u) {
        return 0u;
    }
    ew_w32(ewram, p + 0x14u, actorAddr);
    ew_w32(ewram, p + 4u, ew_r32(ewram, p + 4u) | 0x80u);
    return 1u;
}

/* 0x080143CA (RS == BM, cprep10 B2 / cprep25 A1): BN4_UNRESERVE_PANEL (pure EWRAM leaf) */
u32 RomGbaPanelUnreserve(u8 *ewram, u32 col, u32 row, u32 actorAddr)
{
    u32 p = AiPanelAddr(col, row);
    if (!ewram || p == 0u || !ew_ok(p, 0x20u, 4u)) {
        return 0u;
    }
    if (ew_r32(ewram, p + 0x14u) != actorAddr) {
        return 0u;
    }
    ew_w32(ewram, p + 0x14u, 0u);
    ew_w32(ewram, p + 4u, ew_r32(ewram, p + 4u) & ~0x80u);
    return 1u;
}

/* 0x0800AB64 (RS == BM, cprep10 B2 / cprep25 A2): ActorSnapPosToPanel via exact 0x0800AB3E formula
 * (sign-extended s8 col/row: x = (col*40 - 140)<<16, y = (row*24 - 20)<<16). */
void RomGbaActorSnapPosToPanel(u8 *ewram, u32 actorAddr)
{
    s32 col, row;
    if (!ewram || !ew_ok(actorAddr + 0x3Cu, 4u, 4u)) {
        return;
    }
    col = (s32)(s8)ew_r8(ewram, actorAddr + 0x12u);
    row = (s32)(s8)ew_r8(ewram, actorAddr + 0x13u);
    ew_w32(ewram, actorAddr + 0x34u, ((u32)(col * 40) << 16) + 0xFF740000u);
    ew_w32(ewram, actorAddr + 0x38u, ((u32)(row * 24) << 16) + 0xFFEC0000u);
}

/* 0x08012D9A (RS == BM, cprep10 B2): ActorUpdateFacingFromMove (pure EWRAM leaf via RomBattlePanelDirection) */
void RomGbaActorUpdateFacingFromMove(u8 *ewram, u32 actorAddr)
{
    u32 coll;
    u32 oldCol, oldRow, newCol, newRow;
    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        return;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll + 0x0Cu, 1u, 1u)) {
        return;
    }
    oldCol = (u32)ew_r8(ewram, coll + 8u);
    oldRow = (u32)ew_r8(ewram, coll + 9u);
    newCol = (u32)ew_r8(ewram, actorAddr + 0x12u);
    newRow = (u32)ew_r8(ewram, actorAddr + 0x13u);
    ew_w8(ewram, coll + 8u, (u8)newCol);
    ew_w8(ewram, coll + 9u, (u8)newRow);
    ew_w8(ewram, coll + 0x0Au, (u8)RomBattlePanelDirection((s32)newCol, (s32)newRow, (s32)oldCol, (s32)oldRow));
}

/* 0x080B38D4 (BM +0xC, cprep10 B1): Mettaur move Case 0 [CALLS UNHOOKED: BN4_SPAWN_EFFECT 0x080E18EE] */
void RomEnemyMettaurMoveCase0(u8 *ewram, u32 actorAddr, u32 canMove,
                              RomEnemySpawnFxFn spawnFxFn, void *ctx)
{
    u32 coll;
    u32 dstCol, dstRow;
    if (!ewram || !ew_ok(actorAddr + 0x86u, 1u, 1u)) {
        return;
    }
    if (canMove == 0u) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll + 0x64u, 4u, 4u)) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) | 0x40u);
    }
    dstCol = (u32)ew_r8(ewram, actorAddr + 0x84u);
    dstRow = (u32)ew_r8(ewram, actorAddr + 0x85u);
    ew_w8(ewram, actorAddr + 0x14u, (u8)dstCol);
    ew_w8(ewram, actorAddr + 0x15u, (u8)dstRow);
    RomGbaPanelReserve(ewram, dstCol, dstRow, actorAddr);
    if (spawnFxFn) {
        u32 x = ew_r32(ewram, actorAddr + 0x34u);
        u32 y = ew_r32(ewram, actorAddr + 0x38u);
        u32 z = ew_r32(ewram, actorAddr + 0x3Cu) + 0x00080000u;
        spawnFxFn(x, y, z, 0x15u, ctx);
    }
    ew_w16(ewram, actorAddr + 0x20u, 3u);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
}

/* 0x080B3918 (BM +0xC, cprep10 B2): Mettaur move Case 1 (pure EWRAM leaf) */
void RomEnemyMettaurMoveCase1(u8 *ewram, u32 actorAddr)
{
    u16 t;
    u32 col, row;
    if (!ewram || !ew_ok(actorAddr + 0x22u, 2u, 2u)) {
        return;
    }
    t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, t);
    if (t != 0u) {
        return;
    }
    col = (u32)ew_r8(ewram, actorAddr + 0x14u);
    row = (u32)ew_r8(ewram, actorAddr + 0x15u);
    ew_w8(ewram, actorAddr + 0x12u, (u8)col);
    ew_w8(ewram, actorAddr + 0x13u, (u8)row);
    RomGbaPanelUnreserve(ewram, col, row, actorAddr);
    RomGbaActorSnapPosToPanel(ewram, actorAddr);
    RomGbaActorUpdateFacingFromMove(ewram, actorAddr);
    ew_w16(ewram, actorAddr + 0x20u, 3u);
    ew_w16(ewram, actorAddr + 0x0Au, 8u);
}

/* 0x080B3940 (BM +0xC, cprep10 B3): Mettaur move Case 2 (pure EWRAM leaf) */
void RomEnemyMettaurMoveCase2(u8 *ewram, u32 actorAddr)
{
    static const u8 s_cooldowns[6] = { 0x28u, 0x28u, 0x1Eu, 0x1Eu, 0x14u, 0x14u }; /* dat_080B396C */
    u16 t;
    u32 coll;
    u8 tier;
    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        return;
    }
    t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, t);
    if (t != 0u) {
        return;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll + 0x64u, 4u, 4u)) {
        u32 bits = ew_r32(ewram, coll + 0x64u);
        bits = (bits & ~0x40u) | (1u << 19);
        ew_w32(ewram, coll + 0x64u, bits);
    }
    tier = ew_r8(ewram, actorAddr + 4u);
    ew_w16(ewram, actorAddr + 0x20u, (tier < 6u) ? (u16)s_cooldowns[tier] : 0u);
    ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
}

/* 0x080B3972 (BM +0xC, cprep10 B3): Mettaur move Case 3 (pure EWRAM leaf) */
void RomEnemyMettaurMoveCase3(u8 *ewram, u32 actorAddr)
{
    u16 t;
    if (!ewram || !ew_ok(actorAddr + 0x22u, 2u, 2u)) {
        return;
    }
    t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, t);
    if (t != 0u) {
        return;
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 9u, 6u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* 0x080B38B0 (BM +0xC, cprep10 B4): Mettaur 4-case move state machine dispatcher */
void RomEnemyMettaurMoveStep(u8 *ewram, u32 actorAddr, u32 canMove,
                             RomEnemySpawnFxFn spawnFxFn, void *ctx)
{
    u8 sub;
    if (!ewram || !ew_ok(actorAddr + 0x0Bu, 1u, 1u)) {
        return;
    }
    sub = ew_r8(ewram, actorAddr + 0x0Au);
    switch (sub) {
    case 0x00u: RomEnemyMettaurMoveCase0(ewram, actorAddr, canMove, spawnFxFn, ctx); break;
    case 0x04u: RomEnemyMettaurMoveCase1(ewram, actorAddr); break;
    case 0x08u: RomEnemyMettaurMoveCase2(ewram, actorAddr); break;
    case 0x0Cu: RomEnemyMettaurMoveCase3(ewram, actorAddr); break;
    default: break;
    }
}
