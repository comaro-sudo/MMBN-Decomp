#include "core_ewram_rom.h"

/*
 * core_virus_ai_rom.c — ROM-traced EWRAM-only Virus AI (cprep31)
 *
 * Covers:
 *   1. Shared virus presentation tail:
 *        - 0x08010736 (RS == BM): BN4_VIRUS_PRESENT
 *   2. Billy family (type 0x13, IDs 0x0D..0x12, #2 overall / #1 unported, in corpus forced battle;
 *      code_07.s 0x080B94E4..0x080B999A, all BM = RS + 0x0C):
 *        type routine, update, state 6 decision, state 7 wait, state 8 warp-move (4 sub-states),
 *        state 9 Thunder attack (3 sub-states) & helpers (13 functions).
 *   3. Shrimpy family (type 0x16, IDs 0x1F..0x24, #3 overall / #2 unported;
 *      code_07.s 0x080BA0AC..0x080BA400, all BM = RS + 0x0C):
 *        type routine, update, state 6 decision & move/attack pick, state 7 wait,
 *        state 8 slide-move (2 sub-states), state 9 Bubble attack (2 sub-states) (12 functions).
 */

static u32 virus_get_status_bits(const u8 *ewram, u32 actorAddr) {
    u32 coll;
    if (!ewram || !ew_ok(actorAddr + 0x54u, 4u, 4u)) {
        return 0u;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll + 0x64u, 4u, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, coll + 0x64u);
}

static void virus_set_status_bits(u8 *ewram, u32 actorAddr, u32 bits) {
    u32 coll;
    if (!ewram || !ew_ok(actorAddr + 0x54u, 4u, 4u)) {
        return;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll + 0x64u, 4u, 4u)) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) | bits);
    }
}

static void virus_clear_status_bits(u8 *ewram, u32 actorAddr, u32 bits) {
    u32 coll;
    if (!ewram || !ew_ok(actorAddr + 0x54u, 4u, 4u)) {
        return;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll + 0x64u, 4u, 4u)) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~bits);
    }
}

static u32 virus_get_ailment_bits(const u8 *ewram, u32 actorAddr) {
    u32 coll;
    if (!ewram || !ew_ok(actorAddr + 0x54u, 4u, 4u)) {
        return 0u;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll + 0x68u, 4u, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, coll + 0x68u);
}

static u32 virus_panel_reserve(u8 *ewram, u32 col, u32 row, u32 actorAddr) {
    u32 p;
    if (!ewram || col < 1u || col > 6u || row < 1u || row > 3u) {
        return 0u;
    }
    p = 0x0203AC70u + (((row << 3) + col) << 5);
    if (!ew_ok(p, 0x20u, 4u) || ew_r32(ewram, p + 0x14u) != 0u) {
        return 0u;
    }
    ew_w32(ewram, p + 0x14u, actorAddr);
    ew_w32(ewram, p + 4u, ew_r32(ewram, p + 4u) | 0x80u);
    return 1u;
}

static u32 virus_panel_unreserve(u8 *ewram, u32 col, u32 row, u32 actorAddr) {
    u32 p;
    if (!ewram || col < 1u || col > 6u || row < 1u || row > 3u) {
        return 0u;
    }
    p = 0x0203AC70u + (((row << 3) + col) << 5);
    if (!ew_ok(p, 0x20u, 4u) || ew_r32(ewram, p + 0x14u) != actorAddr) {
        return 0u;
    }
    ew_w32(ewram, p + 0x14u, 0u);
    ew_w32(ewram, p + 4u, ew_r32(ewram, p + 4u) & ~0x80u);
    return 1u;
}

static void virus_snap_pos(u8 *ewram, u32 actorAddr) {
    s32 col, row;
    if (!ewram || !ew_ok(actorAddr + 0x3Cu, 4u, 4u)) {
        return;
    }
    col = (s32)(s8)ew_r8(ewram, actorAddr + 0x12u);
    row = (s32)(s8)ew_r8(ewram, actorAddr + 0x13u);
    ew_w32(ewram, actorAddr + 0x34u, ((u32)(col * 40) << 16) + 0xFF740000u);
    ew_w32(ewram, actorAddr + 0x38u, ((u32)(row * 24) << 16) + 0xFFEC0000u);
}

/* ============================================================================
 * 1. Shared Virus Presentation Tail (code_01.s, RS == BM)
 * ============================================================================ */

/* 0x08010736 (RS == BM, BN4_VIRUS_PRESENT): shared tail of every virus type routine.
 * Updates sprite animation if active, not time-stopped, HP > 0, no freeze/stun bits (0x00100C00),
 * and ailment bit 3 (0x08) clear. Returns 1 if sprite updated, 0 if skipped. */
u32 RomGbaVirusPresent(u8 *ewram, u32 actorAddr, u32 timeStopped,
                       RomGbaVirusSetAnimFn setAnimFn,
                       RomGbaBattleActorCbFn spriteUpdateFn, void *ctx) {
    u8 reqAnim, curAnim;
    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return 0u;
    }
    if ((ew_r8(ewram, actorAddr + 0u) & 8u) != 0u) {
        return 0u;
    }
    if (timeStopped != 0u) {
        return 0u;
    }
    if (ew_r16(ewram, actorAddr + 0x24u) == 0u) {
        return 0u;
    }
    if ((virus_get_status_bits(ewram, actorAddr) & 0x00100C00u) != 0u) {
        return 0u;
    }
    if ((virus_get_ailment_bits(ewram, actorAddr) & 8u) != 0u) {
        return 0u;
    }
    reqAnim = ew_r8(ewram, actorAddr + 0x10u);
    curAnim = ew_r8(ewram, actorAddr + 0x11u);
    if (reqAnim != curAnim) {
        if (setAnimFn) {
            setAnimFn(actorAddr, reqAnim, ctx);
        }
        ew_w8(ewram, actorAddr + 0x11u, ew_r8(ewram, actorAddr + 0x10u));
    }
    if (spriteUpdateFn) {
        spriteUpdateFn(actorAddr, ctx);
    }
    return 1u;
}

/* ============================================================================
 * 2. Billy Family (type 0x13, IDs 0x0D..0x12, code_07.s 0x080B94E4..0x080B999A,
 *    all BM = RS + 0x0C)
 * ============================================================================ */

/* 0x080B94E4 (BM 0x080B94F0): Billy type routine dispatcher ([actor+8] -> 0/4/8) + BN4_VIRUS_PRESENT. */
u32 RomGbaBillyTypeRoutine(u8 *ewram, u32 actorAddr, u32 timeStopped,
                           RomGbaBattleDispatchFn dispatchFn,
                           RomGbaVirusSetAnimFn setAnimFn,
                           RomGbaBattleActorCbFn spriteUpdateFn, void *ctx) {
    static const u32 kTable[3] = { 0x080B9508u, 0x080B9568u, 0x0801052Cu };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) {
        return 0u;
    }
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) == 0u && (st >> 2) < 3u) {
        target = kTable[st >> 2];
        if (dispatchFn) {
            dispatchFn(target, actorAddr, ctx);
        }
    }
    (void)RomGbaVirusPresent(ewram, actorAddr, timeStopped, setAnimFn, spriteUpdateFn, ctx);
    return target;
}

/* 0x080B9568 (BM 0x080B9574): Billy state-4 update (prestep -> state table 0..9 -> poststep). */
u32 RomGbaBillyUpdateDispatch(const u8 *ewram, u32 actorAddr,
                              RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kStates[10] = {
        0x0800FCACu, 0x0801013Au, 0x0801014Cu, 0x08010276u, 0x080104ACu,
        0x080105BCu, 0x080B95A8u, 0x080B979Cu, 0x080B97B0u, 0x080B98A6u
    };
    u8 st;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Au, 1u)) {
        return 0u;
    }
    st = ew_r8(ewram, actorAddr + 9u);
    if (st >= 10u) {
        return 0u;
    }
    target = kStates[st];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B95A8 (BM 0x080B95B4): Billy State 6 (AI decision) outer dispatcher via [actor+0x80]. */
u32 RomGbaBillyState6Dispatch(const u8 *ewram, u32 actorAddr,
                              u32 subsysByte, u32 battleBusy,
                              RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[3] = { 0x080B95DCu, 0x080B96DCu, 0x080B96F0u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr + 0x80u, 1u, 1u)) {
        return 0u;
    }
    if (subsysByte != 0u && battleBusy != 0u) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x80u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B95DC (BM 0x080B95E8): Billy State 6 sub-0 dispatcher via [actor+0x81] (0->5F8, 4->60A). */
u32 RomGbaBillyAiSub0Dispatch(const u8 *ewram, u32 actorAddr,
                              RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[2] = { 0x080B95F8u, 0x080B960Au };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr + 0x81u, 1u, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x81u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B95F8 (BM 0x080B9604): Billy initial 40-frame wait before first move/attack. */
void RomGbaBillyAiInitWait(u8 *ewram, u32 actorAddr) {
    if (!ewram || !ew_ok(actorAddr, 0x84u, 2u)) {
        return;
    }
    ew_w8(ewram, actorAddr + 0x81u, 4u);
    ew_w16(ewram, actorAddr + 0x20u, 0x28u);
    ew_w8(ewram, actorAddr + 9u, 7u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* 0x080B969E (BM 0x080B96AA): Increments Billy move counter [actor+0x89] by 1 or 2 via RNG&1. */
u8 RomGbaBillyAdvanceMoveCount(u8 *ewram, u32 actorAddr, u32 rngVal) {
    u8 next;
    if (!ewram || !ew_ok(actorAddr + 0x89u, 1u, 1u)) {
        return 0u;
    }
    next = (u8)(ew_r8(ewram, actorAddr + 0x89u) + (rngVal & 1u) + 1u);
    ew_w8(ewram, actorAddr + 0x89u, next);
    return next;
}

/* 0x080B9720 (BM 0x080B972C): Resets Billy AI state [actor+0x80..0x83] and enters 20f wait (state 7). */
void RomGbaBillyResetToWait(u8 *ewram, u32 actorAddr) {
    if (!ewram || !ew_ok(actorAddr, 0x84u, 2u)) {
        return;
    }
    ew_w8(ewram, actorAddr + 0x80u, 0u);
    ew_w16(ewram, actorAddr + 0x82u, 0u);
    ew_w16(ewram, actorAddr + 0x20u, 0x14u);
    ew_w8(ewram, actorAddr + 9u, 7u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* 0x080B979C (BM 0x080B97A8): Billy State 7 wait timer (signed bge: returns to state 6 when < 0). */
void RomGbaBillyState7Wait(u8 *ewram, u32 actorAddr) {
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    rem = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)rem);
    if (rem < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x080B97B0 (BM 0x080B97BC): Billy State 8 (Warp Move) dispatcher (4 entries). */
u32 RomGbaBillyState8WarpDispatch(const u8 *ewram, u32 actorAddr,
                                  RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[4] = { 0x080B97D5u, 0x080B9821u, 0x080B985Fu, 0x080B988Fu };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 4u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B97D4 (BM 0x080B97E0): Billy Warp sub-state 0 (check CanMove, reserve panel, spawn warp-out FX 0x16). */
void RomGbaBillyWarpStart(u8 *ewram, u32 actorAddr, u32 canMove,
                          RomGbaBattleSpawnEffectFn spawnFxFn, void *ctx) {
    if (!ewram || !ew_ok(actorAddr, 0x88u, 4u)) {
        return;
    }
    if (canMove == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return;
    }
    virus_set_status_bits(ewram, actorAddr, 0x40u);
    {
        u8 dstCol = ew_r8(ewram, actorAddr + 0x84u);
        u8 dstRow = ew_r8(ewram, actorAddr + 0x85u);
        ew_w8(ewram, actorAddr + 0x14u, dstCol);
        ew_w8(ewram, actorAddr + 0x15u, dstRow);
        (void)virus_panel_reserve(ewram, dstCol, dstRow, actorAddr);
    }
    if (spawnFxFn) {
        u32 wx = ew_r32(ewram, actorAddr + 0x34u);
        u32 wy = ew_r32(ewram, actorAddr + 0x38u);
        u32 wz = ew_r32(ewram, actorAddr + 0x3Cu) + (0x10u << 16);
        spawnFxFn(wx, wy, wz, 0x16u, ctx);
    }
    ew_w8(ewram, actorAddr + 0x10u, 1u);
    ew_w16(ewram, actorAddr + 0x20u, 5u);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
}

/* 0x080B9820 (BM 0x080B982C): Billy Warp sub-state 4 (5f -> teleport, unreserve, snap pos, warp-in FX 0x15). */
void RomGbaBillyWarpArrive(u8 *ewram, u32 actorAddr,
                           RomGbaBattleActorCbFn updateFacingFn,
                           RomGbaBattleSpawnEffectFn spawnFxFn, void *ctx) {
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x40u, 4u)) {
        return;
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u8 col = ew_r8(ewram, actorAddr + 0x14u);
        u8 row = ew_r8(ewram, actorAddr + 0x15u);
        ew_w8(ewram, actorAddr + 0x12u, col);
        ew_w8(ewram, actorAddr + 0x13u, row);
        (void)virus_panel_unreserve(ewram, col, row, actorAddr);
        virus_snap_pos(ewram, actorAddr);
        if (updateFacingFn) {
            updateFacingFn(actorAddr, ctx);
        }
        if (spawnFxFn) {
            u32 wx = ew_r32(ewram, actorAddr + 0x34u);
            u32 wy = ew_r32(ewram, actorAddr + 0x38u);
            u32 wz = ew_r32(ewram, actorAddr + 0x3Cu) + (0x10u << 16);
            spawnFxFn(wx, wy, wz, 0x15u, ctx);
        }
        ew_w8(ewram, actorAddr + 0x10u, 3u);
        ew_w16(ewram, actorAddr + 0x20u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 8u);
    }
}

/* 0x080B985E (BM 0x080B986A): Billy Warp sub-state 8 (7f -> clear 0x40, set 0x80000, per-tier cooldown). */
void RomGbaBillyWarpCooldown(u8 *ewram, u32 actorAddr) {
    static const u8 kCooldown[6] = { 0x32u, 0x1Eu, 0x1Eu, 0x1Au, 0x1Au, 0x16u };
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u8 tier = ew_r8(ewram, actorAddr + 4u);
        virus_clear_status_bits(ewram, actorAddr, 0x40u);
        virus_set_status_bits(ewram, actorAddr, 0x80000u);
        ew_w16(ewram, actorAddr + 0x20u, (tier < 6u) ? (u16)kCooldown[tier] : 0x16u);
        ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
    }
}

/* 0x080B988E (BM 0x080B989A) & 0x080B9984 (BM 0x080B9990): Billy Warp end & Attack end (identical logic). */
void RomGbaBillyFinishToState6(u8 *ewram, u32 actorAddr) {
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 0u);
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x080B98A6 (BM 0x080B98B2): Billy State 9 (Thunder Attack) dispatcher (3 entries). */
u32 RomGbaBillyState9AttackDispatch(const u8 *ewram, u32 actorAddr,
                                    RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[3] = { 0x080B98C4u, 0x080B98F0u, 0x080B9984u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B98C4 (BM 0x080B98D0): Billy Attack sub-state 0 (30f charge -> counter flash 0x10, anim 4). */
void RomGbaBillyAttackCharge(u8 *ewram, u32 actorAddr,
                             RomGbaVirusCounterFlashFn counterFlashFn, void *ctx) {
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        if (counterFlashFn) {
            counterFlashFn(0x10u, ctx);
        }
        ew_w8(ewram, actorAddr + 0x10u, 4u);
        ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    }
}

/* 0x080B98F0 (BM 0x080B98FC): Billy Attack sub-state 4 (spawns BN4_SPAWN_THUNDER at timer==15). */
void RomGbaBillyAttackFire(u8 *ewram, u32 actorAddr,
                           RomGbaDuoAnimStatusFn animStatusFn,
                           RomGbaDuoFacingDirFn facingDirFn,
                           RomGbaDuoSpawnAttackFn spawnThunderFn, void *ctx) {
    static const u8 kDmg[6] = { 15u, 30u, 60u, 100u, 150u, 200u };
    static const u32 kParam4[6] = {
        0x00100400u, 0x00100500u, 0x00110500u, 0x00110600u, 0x00120600u, 0x00120700u
    };
    u16 t, rem;
    if (!ewram || !ew_ok(actorAddr, 0x64u, 2u)) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 0x10u) == 4u) {
        if (animStatusFn && (animStatusFn(actorAddr, ctx) & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 5u);
        }
    }
    t = ew_r16(ewram, actorAddr + 0x20u);
    if (t == 0x0Fu && spawnThunderFn) {
        u8 tier = ew_r8(ewram, actorAddr + 4u);
        u32 r6 = (0x1Eu << 16) | (u32)((tier < 6u) ? kDmg[tier] : 200u);
        u32 r4 = (tier < 6u) ? kParam4[tier] : kParam4[5];
        s32 dir = facingDirFn ? facingDirFn(actorAddr, ctx) : -1;
        u8 col = (u8)(dir + (s32)ew_r8(ewram, actorAddr + 0x12u));
        u8 row = ew_r8(ewram, actorAddr + 0x13u);
        spawnThunderFn(col, row, 3u, 0x0Au << 16, r4, r6, actorAddr + 0x60u, ctx);
    }
    rem = (u16)(t - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 6u);
        ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        ew_w16(ewram, actorAddr + 0x0Au, 8u);
    }
}

/* ============================================================================
 * 3. Shrimpy Family (type 0x16, IDs 0x1F..0x24, code_07.s 0x080BA0AC..0x080BA400,
 *    all BM = RS + 0x0C)
 * ============================================================================ */

/* 0x080BA0AC (BM 0x080BA0B8): Shrimpy type routine dispatcher + BN4_VIRUS_PRESENT. */
u32 RomGbaShrimpyTypeRoutine(u8 *ewram, u32 actorAddr, u32 timeStopped,
                             RomGbaBattleDispatchFn dispatchFn,
                             RomGbaVirusSetAnimFn setAnimFn,
                             RomGbaBattleActorCbFn spriteUpdateFn, void *ctx) {
    static const u32 kTable[3] = { 0x080BA0D0u, 0x080BA12Eu, 0x0801052Cu };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) {
        return 0u;
    }
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) == 0u && (st >> 2) < 3u) {
        target = kTable[st >> 2];
        if (dispatchFn) {
            dispatchFn(target, actorAddr, ctx);
        }
    }
    (void)RomGbaVirusPresent(ewram, actorAddr, timeStopped, setAnimFn, spriteUpdateFn, ctx);
    return target;
}

/* 0x080BA12E (BM 0x080BA13A): Shrimpy state-4 update (state table 0..9 + anim 1 end reset). */
u32 RomGbaShrimpyUpdateDispatch(u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn,
                                RomGbaDuoAnimStatusFn animStatusFn, void *ctx) {
    static const u32 kStates[10] = {
        0x0800FCACu, 0x0801013Au, 0x0801014Cu, 0x08010276u, 0x080104ACu,
        0x080105BCu, 0x080BA180u, 0x080BA2A4u, 0x080BA2B8u, 0x080BA390u
    };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x12u, 1u)) {
        return 0u;
    }
    st = ew_r8(ewram, actorAddr + 9u);
    if (st < 10u) {
        target = kStates[st];
        if (dispatchFn) {
            dispatchFn(target, actorAddr, ctx);
        }
    }
    if (ew_r8(ewram, actorAddr + 0x10u) == 1u) {
        if (animStatusFn && (animStatusFn(actorAddr, ctx) & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
        }
    }
    return target;
}

/* 0x080BA294 (BM 0x080BA2A0): Shrimpy start Bubble attack (resets move count [actor+0x89]=0, state 9). */
void RomGbaShrimpyStartAttack(u8 *ewram, u32 actorAddr) {
    if (!ewram || !ew_ok(actorAddr, 0x8Au, 2u)) {
        return;
    }
    ew_w8(ewram, actorAddr + 0x89u, 0u);
    ew_w8(ewram, actorAddr + 9u, 9u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* 0x080BA1B4 (BM 0x080BA1C0): Shrimpy AI decide: returns 1 (attack) or 0 (move) using dat_080BA1E8.
 * V1 (tier 0) uses [0,0,0,2,4,6,7,8,8]; V2..V3EX (tiers 1..5) use [0,1,2,3,4,5,6,7,8]. */
u32 RomGbaShrimpyDecideAction(u8 *ewram, u32 actorAddr, u32 rngVal) {
    static const u8 kOddsV1[9]   = { 0u, 0u, 0u, 2u, 4u, 6u, 7u, 8u, 8u };
    static const u8 kOddsHigh[9] = { 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u };
    u32 tier, moves, thresh;
    if (!ewram || !ew_ok(actorAddr, 0x8Au, 4u)) {
        return 0u;
    }
    if (ew_r32(ewram, actorAddr + 0x60u) != 0u) {
        return 0u; /* active bubble exists -> must move */
    }
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    moves = (u32)ew_r8(ewram, actorAddr + 0x89u);
    if (moves >= 9u) {
        moves = 8u;
    }
    thresh = (tier == 0u) ? (u32)kOddsV1[moves] : (u32)kOddsHigh[moves];
    if ((rngVal & 7u) < thresh) {
        RomGbaShrimpyStartAttack(ewram, actorAddr);
        return 1u;
    }
    return 0u;
}

/* 0x080BA21E (BM 0x080BA22A): Shrimpy pick next vertical panel (bounces dir [actor+7] on wall). */
u32 RomGbaShrimpyPickMove(u8 *ewram, u32 actorAddr, u32 rngVal,
                          RomPanelCheckFn walkCheckFn, void *ctx) {
    s32 dy;
    u8 col, nextRow;
    u32 canWalk;
    if (!ewram || !ew_ok(actorAddr, 0x8Au, 4u)) {
        return 0u;
    }
    dy = (ew_r8(ewram, actorAddr + 7u) == 1u) ? -1 : 1;
    col = ew_r8(ewram, actorAddr + 0x12u);
    nextRow = (u8)((s32)ew_r8(ewram, actorAddr + 0x13u) + dy);
    canWalk = walkCheckFn ? walkCheckFn(col, nextRow, 0x00000030u, 0x0F880080u, ctx) : 0u;
    if (canWalk == 0u) {
        ew_w8(ewram, actorAddr + 7u, (u8)(ew_r8(ewram, actorAddr + 7u) ^ 1u));
        ew_w16(ewram, actorAddr + 0x20u, 0x10u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else {
        ew_w8(ewram, actorAddr + 0x84u, col);
        ew_w8(ewram, actorAddr + 0x85u, nextRow);
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        if ((virus_get_status_bits(ewram, actorAddr) & 0x0000A000u) != 0u && (rngVal & 1u) == 0u) {
            return 1u; /* confused skip move-count increment */
        }
    }
    if (ew_r32(ewram, actorAddr + 0x60u) == 0u) {
        ew_w8(ewram, actorAddr + 0x89u, (u8)(ew_r8(ewram, actorAddr + 0x89u) + 1u));
    }
    return canWalk ? 1u : 0u;
}

/* 0x080BA2A4 (BM 0x080BA2B0): Shrimpy State 7 wait timer (signed bge -> state 6). */
void RomGbaShrimpyState7Wait(u8 *ewram, u32 actorAddr) {
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    rem = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)rem);
    if (rem < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x080BA2B8 (BM 0x080BA2C4): Shrimpy State 8 (Slide Move) dispatcher (2 entries). */
u32 RomGbaShrimpyState8MoveDispatch(const u8 *ewram, u32 actorAddr,
                                    RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[2] = { 0x080BA2D4u, 0x080BA34Au };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080BA34A (BM 0x080BA356): Shrimpy Slide sub-state 4 (integrates Y vel [actor+0x44] -> snap on 0). */
void RomGbaShrimpySlideStep(u8 *ewram, u32 actorAddr,
                            RomGbaBattleActorCbFn updatePanelFromPosFn,
                            RomGbaBattleActorCbFn updateFacingFn, void *ctx) {
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
    if (updatePanelFromPosFn) {
        updatePanelFromPosFn(actorAddr, ctx);
    }
    if (updateFacingFn) {
        updateFacingFn(actorAddr, ctx);
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u8 col = ew_r8(ewram, actorAddr + 0x14u);
        u8 row = ew_r8(ewram, actorAddr + 0x15u);
        ew_w8(ewram, actorAddr + 0x12u, col);
        ew_w8(ewram, actorAddr + 0x13u, row);
        (void)virus_panel_unreserve(ewram, col, row, actorAddr);
        virus_snap_pos(ewram, actorAddr);
        if (updateFacingFn) {
            updateFacingFn(actorAddr, ctx);
        }
        virus_clear_status_bits(ewram, actorAddr, 0x40u);
        virus_set_status_bits(ewram, actorAddr, 0x80000u);
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* 0x080BA2D4 (BM 0x080BA2E0): Shrimpy Slide sub-state 0 (per-tier duration & Y velocity + 1st step). */
void RomGbaShrimpySlideStart(u8 *ewram, u32 actorAddr, u32 canMove,
                             RomGbaBattleActorCbFn updatePanelFromPosFn,
                             RomGbaBattleActorCbFn updateFacingFn, void *ctx) {
    static const u8 kDur[6] = { 0x1Eu, 0x18u, 0x14u, 0x11u, 0x0Fu, 0x0Fu };
    static const u32 kVel[6] = {
        0x0000CCCDu, 0x00010000u, 0x00013333u, 0x00016666u, 0x0001999Au, 0x0001999Au
    };
    u8 dstCol, dstRow, tier;
    s32 dr;
    if (!ewram || !ew_ok(actorAddr, 0x88u, 4u)) {
        return;
    }
    if (canMove == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x10u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return;
    }
    virus_set_status_bits(ewram, actorAddr, 0x40u);
    dstCol = ew_r8(ewram, actorAddr + 0x84u);
    dstRow = ew_r8(ewram, actorAddr + 0x85u);
    ew_w8(ewram, actorAddr + 0x14u, dstCol);
    ew_w8(ewram, actorAddr + 0x15u, dstRow);
    (void)virus_panel_reserve(ewram, dstCol, dstRow, actorAddr);
    tier = ew_r8(ewram, actorAddr + 4u);
    ew_w16(ewram, actorAddr + 0x20u, (tier < 6u) ? (u16)kDur[tier] : 0x0Fu);
    dr = (s32)dstRow - (s32)ew_r8(ewram, actorAddr + 0x13u);
    ew_w32(ewram, actorAddr + 0x44u, (u32)(dr * (s32)((tier < 6u) ? kVel[tier] : kVel[5])));
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
    RomGbaShrimpySlideStep(ewram, actorAddr, updatePanelFromPosFn, updateFacingFn, ctx);
}

/* 0x080BA390 (BM 0x080BA39C): Shrimpy State 9 (Bubble Attack) dispatcher (2 entries). */
u32 RomGbaShrimpyState9AttackDispatch(const u8 *ewram, u32 actorAddr,
                                      RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[2] = { 0x080BA3ACu, 0x080BA3EEu };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080BA3AC (BM 0x080BA3B8): Shrimpy Attack sub-state 0 (spawns Bubble 0x080D2D58, dmg 30..200). */
void RomGbaShrimpyAttackSpawn(u8 *ewram, u32 actorAddr,
                              RomGbaDuoFacingDirFn facingDirFn,
                              RomGbaDuoSpawnAttackFn spawnBubbleFn,
                              RomGbaVirusCounterFlashFn counterFlashFn, void *ctx) {
    static const u8 kDmg[6] = { 30u, 60u, 90u, 120u, 150u, 200u };
    u8 tier;
    u32 r6;
    if (!ewram || !ew_ok(actorAddr, 0x64u, 2u)) {
        return;
    }
    ew_w8(ewram, actorAddr + 0x10u, 1u);
    tier = ew_r8(ewram, actorAddr + 4u);
    r6 = (0x1Eu << 16) | (u32)((tier < 6u) ? kDmg[tier] : 200u);
    if (spawnBubbleFn) {
        s32 dir = facingDirFn ? facingDirFn(actorAddr, ctx) : -1;
        u8 col = (u8)(dir + (s32)ew_r8(ewram, actorAddr + 0x12u));
        u8 row = ew_r8(ewram, actorAddr + 0x13u);
        spawnBubbleFn(col, row, 2u, 0u, tier, r6, actorAddr + 0x60u, ctx);
    }
    if (counterFlashFn) {
        counterFlashFn(0x0Au, ctx);
    }
    ew_w16(ewram, actorAddr + 0x20u, 0x0Cu);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
}

/* 0x080BA3EE (BM 0x080BA3FA): Shrimpy Attack sub-state 4 (12f cooldown -> state 6). */
void RomGbaShrimpyAttackRecover(u8 *ewram, u32 actorAddr) {
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) {
        return;
    }
    rem = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)rem);
    if (rem <= 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* ============================================================================
 * cprep31b: Virus Families Group 2 — Spikey (#4), Boomer (#5) & Billy 0x080B960A
 * (All code_07.s & code_08.s addresses have BM = RS + 0x0C)
 * ============================================================================ */

/* RS 0x080B960A / BM 0x080B9616 — Billy remaining AI selector (move vs attack threshold 7). */
u32 RomGbaBillySelectMoveOrAttack(u8 *ewram, u32 actorAddr, u32 statusBits,
                                  u8 pickedCol, u8 pickedRow,
                                  RomGbaBattleActorCbFn startMoveFn,
                                  RomGbaBattleActorCbFn startAttackFn, void *ctx) {
    u32 r6 = actorAddr + 0x80u;
    if (!ewram || !ew_ok(actorAddr, 0x8Cu, 2u)) return 0u;
    if (ew_r8(ewram, r6 + 9u) < 7u) {
        u8 col = (u8)ew_r8(ewram, actorAddr + 0x12u);
        u8 row = (u8)ew_r8(ewram, actorAddr + 0x13u);
        if ((statusBits & (1u << 0x0E)) == 0u && pickedCol != 0u) {
            col = pickedCol;
            row = pickedRow;
        }
        ew_w8(ewram, r6 + 4u, col);
        ew_w8(ewram, r6 + 5u, row);
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        if (startMoveFn) startMoveFn(actorAddr, ctx);
        return 8u;
    }
    ew_w8(ewram, actorAddr + 9u, 9u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    if (startAttackFn) startAttackFn(actorAddr, ctx);
    return 9u;
}

/* --- Spikey (#4, type 0x17, IDs 0x19..0x1E) --- */

/* RS 0x080BA404 / BM 0x080BA410 — Spikey type routine dispatcher. */
u32 RomGbaSpikeyTypeRoutine(const u8 *ewram, u32 actorAddr,
                            RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[3] = { 0x080BA428u, 0x080BA47Au, 0x0801052Cu };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 9u, 1u)) return 0u;
    idx = (u8)ew_r8(ewram, actorAddr + 8u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) return 0u;
    target = kTable[idx >> 2];
    if (dispatchFn) dispatchFn(target, actorAddr, ctx);
    return target;
}

/* RS 0x080BA47A / BM 0x080BA486 — Spikey state-4 update dispatcher (10 entries). */
u32 RomGbaSpikeyUpdateDispatch(const u8 *ewram, u32 actorAddr,
                               RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kStates[10] = {
        0x0800FCACu, 0x0801013Au, 0x0801014Cu, 0x08010276u, 0x080104ACu,
        0x080105BCu, 0x080BA4CCu, 0x080BA624u, 0x080BA638u, 0x080BA74Eu
    };
    u8 st;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Au, 1u)) return 0u;
    st = (u8)ew_r8(ewram, actorAddr + 9u);
    if (st >= 10u) return 0u;
    target = kStates[st];
    if (dispatchFn) dispatchFn(target, actorAddr, ctx);
    return target;
}

/* RS 0x080BA5BC / BM 0x080BA5C8 — BN4_SPIKEY_MOVES: sets move budget (rng&3)+4 & clears count. */
void RomGbaSpikeyResetMoves(u8 *ewram, u32 actorAddr, u32 rngVal) {
    if (!ewram || !ew_ok(actorAddr, 0x8Au, 1u)) return;
    ew_w8(ewram, actorAddr + 0x88u, (u8)((rngVal & 3u) + 4u));
    ew_w8(ewram, actorAddr + 0x89u, 0u);
}

/* RS 0x080BA500 / BM 0x080BA50C — Spikey decision: move (< budget) vs attack (>= budget). */
u32 RomGbaSpikeyShouldAttack(const u8 *ewram, u32 actorAddr) {
    if (!ewram || !ew_ok(actorAddr, 0x8Au, 1u)) return 0u;
    return (ew_r8(ewram, actorAddr + 0x89u) >= ew_r8(ewram, actorAddr + 0x88u)) ? 1u : 0u;
}

/* RS 0x080BA624 / BM 0x080BA630 — Spikey state 7 wait countdown -> state 6. */
void RomGbaSpikeyState7Wait(u8 *ewram, u32 actorAddr) {
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) return;
    rem = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)rem);
    if (rem < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BA638 / BM 0x080BA644 — Spikey state 8 (Warp Move) dispatcher (4 entries). */
u32 RomGbaSpikeyState8MoveDispatch(const u8 *ewram, u32 actorAddr,
                                   RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[4] = { 0x080BA65Cu, 0x080BA6A8u, 0x080BA6E6u, 0x080BA73Au };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) return 0u;
    idx = (u8)ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 4u) return 0u;
    target = kTable[idx >> 2];
    if (dispatchFn) dispatchFn(target, actorAddr, ctx);
    return target;
}

/* RS 0x080BA65C / BM 0x080BA668 — Spikey Warp sub-state 0 (reserve & 3f disappear). */
void RomGbaSpikeyWarpStart(u8 *ewram, u32 actorAddr, u32 canMove) {
    if (!ewram || !ew_ok(actorAddr, 0x86u, 2u)) return;
    if (canMove == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return;
    }
    virus_set_status_bits(ewram, actorAddr, 0x40u);
    {
        u8 c = (u8)ew_r8(ewram, actorAddr + 0x84u);
        u8 r = (u8)ew_r8(ewram, actorAddr + 0x85u);
        ew_w8(ewram, actorAddr + 0x14u, c);
        ew_w8(ewram, actorAddr + 0x15u, r);
        (void)virus_panel_reserve(ewram, c, r, actorAddr);
    }
    ew_w16(ewram, actorAddr + 0x20u, 3u);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
}

/* RS 0x080BA6A8 / BM 0x080BA6B4 — Spikey Warp sub-state 4 (commit panel & anim 2). */
void RomGbaSpikeyWarpCommit(u8 *ewram, u32 actorAddr,
                            RomGbaBattleActorCbFn updateFacingFn, void *ctx) {
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) return;
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u8 c = (u8)ew_r8(ewram, actorAddr + 0x14u);
        u8 r = (u8)ew_r8(ewram, actorAddr + 0x15u);
        ew_w8(ewram, actorAddr + 0x12u, c);
        ew_w8(ewram, actorAddr + 0x13u, r);
        (void)virus_panel_unreserve(ewram, c, r, actorAddr);
        virus_snap_pos(ewram, actorAddr);
        if (updateFacingFn) updateFacingFn(actorAddr, ctx);
        ew_w8(ewram, actorAddr + 0x10u, 2u);
        ew_w16(ewram, actorAddr + 0x20u, 3u);
        ew_w16(ewram, actorAddr + 0x0Au, 8u);
    }
}

/* RS 0x080BA6E6 / BM 0x080BA6F2 — Spikey Warp sub-state 8 (3 per-tier cooldown tables). */
void RomGbaSpikeyWarpCooldown(u8 *ewram, u32 actorAddr, u32 rngVal) {
    static const u8 kWait[3][6] = {
        { 0x3Cu, 0x32u, 0x2Du, 0x28u, 0x1Eu, 0x16u },
        { 0x32u, 0x28u, 0x1Eu, 0x19u, 0x18u, 0x10u },
        { 0x1Eu, 0x1Eu, 0x14u, 0x10u, 0x0Cu, 0x0Au }
    };
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) return;
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u32 row = rngVal % 3u;
        u8 tier = (u8)ew_r8(ewram, actorAddr + 4u);
        virus_clear_status_bits(ewram, actorAddr, 0x40u);
        virus_set_status_bits(ewram, actorAddr, 0x80000u);
        ew_w16(ewram, actorAddr + 0x20u, (tier < 6u) ? (u16)kWait[row][tier] : (u16)kWait[row][5]);
        ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
    }
}

/* RS 0x080BA73A / BM 0x080BA746 — Spikey Warp sub-state 0xC (wait -> state 6). */
void RomGbaSpikeyWarpFinish(u8 *ewram, u32 actorAddr) {
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) return;
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BA74E / BM 0x080BA75A — Spikey State 9 (Fireball Attack) dispatcher (4 entries). */
u32 RomGbaSpikeyState9AttackDispatch(const u8 *ewram, u32 actorAddr,
                                     RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[4] = { 0x080BA65Cu, 0x080BA770u, 0x080BA782u, 0x080BA7A4u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) return 0u;
    idx = (u8)ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 4u) return 0u;
    target = kTable[idx >> 2];
    if (dispatchFn) dispatchFn(target, actorAddr, ctx);
    return target;
}

/* RS 0x080BA7A4 / BM 0x080BA7B0 — Spikey Attack sub-state 0xC (spawns 0x080D2F70 at timer 0x3C). */
void RomGbaSpikeyAttackFire(u8 *ewram, u32 actorAddr,
                            RomGbaDuoFacingDirFn facingDirFn,
                            RomGbaDuoSpawnAttackFn spawnFireFn,
                            RomGbaVirusCounterFlashFn counterFlashFn, void *ctx) {
    static const u8 kDmg[6] = { 0x1Eu, 0x3Cu, 0x5Au, 0x78u, 0x96u, 0xC8u };
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) return;
    if (ew_r16(ewram, actorAddr + 0x20u) == 0x3Cu) {
        u8 tier = (u8)ew_r8(ewram, actorAddr + 4u);
        u32 r6 = (0x1Eu << 16) | (u32)((tier < 6u) ? kDmg[tier] : 0xC8u);
        if (counterFlashFn) counterFlashFn(0x0Au, ctx);
        if (spawnFireFn) {
            s32 dir = facingDirFn ? facingDirFn(actorAddr, ctx) : -1;
            u8 col = (u8)(dir + (s32)ew_r8(ewram, actorAddr + 0x12u));
            u8 row = (u8)ew_r8(ewram, actorAddr + 0x13u);
            spawnFireFn(col, row, 1u, 0x00170000u, tier, r6, 0u, ctx);
        }
    }
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        ew_w8(ewram, actorAddr + 0x10u, 2u);
    }
}

/* RS 0x080D2F70 / BM 0x080D2F7C — spikey_shrimpy_attacks.spawner_2 (kind-3 type 0x30). */
u32 RomGbaSpawnSpikeyFireball(u8 *ewram, u32 actorAddr,
                              u8 col, u8 row, u8 elem, u32 r3, u32 r4, u32 r6,
                              RomGbaVirusSpawn3Fn spawn3Fn, void *ctx) {
    u32 obj = spawn3Fn ? spawn3Fn(0x30u, r3, r4, ctx) : 0u;
    if (obj == 0u || !ewram || !ew_ok(obj, 0x30u, 4u)) return 0u;
    ew_w8(ewram, obj + 0x12u, col);
    ew_w8(ewram, obj + 0x13u, row);
    ew_w8(ewram, obj + 0x17u, elem);
    ew_w32(ewram, obj + 0x2Cu, r6);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actorAddr + 0x16u));
    return obj;
}

/* --- Lark (#5, type 0x18, IDs 0x25..0x2A) --- */

/* RS 0x080BA7F4 / BM 0x080BA800 — Lark type routine dispatcher. */
u32 RomGbaBoomerTypeRoutine(const u8 *ewram, u32 actorAddr,
                          RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[3] = { 0x080BA818u, 0x080BA88Eu, 0x0801052Cu };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 9u, 1u)) return 0u;
    idx = (u8)ew_r8(ewram, actorAddr + 8u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) return 0u;
    target = kTable[idx >> 2];
    if (dispatchFn) dispatchFn(target, actorAddr, ctx);
    return target;
}

/* RS 0x080BA88E / BM 0x080BA89A — Boomer state-4 update (clears dead boomerang [actor+0x60]). */
u32 RomGbaBoomerUpdateDispatch(u8 *ewram, u32 actorAddr,
                             RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kStates[10] = {
        0x0800FCACu, 0x0801013Au, 0x0801014Cu, 0x08010276u, 0x080BA91Au,
        0x080BA8DCu, 0x080BA93Au, 0x080BAB08u, 0x080BAB1Cu, 0x080BAC48u
    };
    u32 boom;
    u8 st;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x64u, 4u)) return 0u;
    boom = ew_r32(ewram, actorAddr + 0x60u);
    if (boom != 0u && ew_ok(boom, 1u, 1u) && ew_r8(ewram, boom) == 0u) {
        ew_w32(ewram, actorAddr + 0x60u, 0u);
    }
    st = (u8)ew_r8(ewram, actorAddr + 9u);
    if (st >= 10u) return 0u;
    target = kStates[st];
    if (dispatchFn) dispatchFn(target, actorAddr, ctx);
    return target;
}

/* RS 0x080BAB08 / BM 0x080BAB14 — Boomer state 7 wait countdown -> state 6. */
void RomGbaBoomerState7Wait(u8 *ewram, u32 actorAddr) {
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) return;
    rem = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)rem);
    if (rem < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BAB1C / BM 0x080BAB28 — Boomer state 8 (Slide Move) dispatcher (2 entries). */
u32 RomGbaBoomerState8MoveDispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[2] = { 0x080BAB38u, 0x080BABD8u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) return 0u;
    idx = (u8)ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) return 0u;
    target = kTable[idx >> 2];
    if (dispatchFn) dispatchFn(target, actorAddr, ctx);
    return target;
}

/* RS 0x080BABD8 / BM 0x080BABE4 — Lark Slide sub-state 4 (integrates Y vel -> snap on 0). */
void RomGbaBoomerSlideStep(u8 *ewram, u32 actorAddr,
                         RomGbaBattleActorCbFn updatePanelFromPosFn,
                         RomGbaBattleActorCbFn updateFacingFn, void *ctx) {
    u16 rem;
    if (!ewram || !ew_ok(actorAddr, 0x84u, 4u)) return;
    ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
    if (updatePanelFromPosFn) updatePanelFromPosFn(actorAddr, ctx);
    if (updateFacingFn) updateFacingFn(actorAddr, ctx);
    rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, rem);
    if (rem == 0u) {
        u8 c = (u8)ew_r8(ewram, actorAddr + 0x14u);
        u8 r = (u8)ew_r8(ewram, actorAddr + 0x15u);
        ew_w8(ewram, actorAddr + 0x12u, c);
        ew_w8(ewram, actorAddr + 0x13u, r);
        (void)virus_panel_unreserve(ewram, c, r, actorAddr);
        virus_snap_pos(ewram, actorAddr);
        if (updateFacingFn) updateFacingFn(actorAddr, ctx);
        virus_clear_status_bits(ewram, actorAddr, 0x40u);
        virus_set_status_bits(ewram, actorAddr, 0x80000u);
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BAB38 / BM 0x080BAB44 — Lark Slide sub-state 0 (normal/fast 12-entry per-tier speed). */
void RomGbaBoomerSlideStart(u8 *ewram, u32 actorAddr, u32 canMove,
                          RomGbaBattleActorCbFn updatePanelFromPosFn,
                          RomGbaBattleActorCbFn updateFacingFn, void *ctx) {
    static const u8 kDur[12] = { 0x3Cu, 0x30u, 0x28u, 0x22u, 0x1Eu, 0x18u, 0x18u, 0x18u, 0x11u, 0x0Du, 0x0Bu, 0x09u };
    static const u32 kVel[12] = {
        0x00006666u, 0x00008000u, 0x0000999Au, 0x0000B333u, 0x0000CCCDu, 0x00010000u,
        0x00010000u, 0x00010000u, 0x00016666u, 0x0001CCCDu, 0x00023333u, 0x0002999Au
    };
    u8 dstCol, dstRow;
    u32 idx;
    s32 dr;
    if (!ewram || !ew_ok(actorAddr, 0x88u, 4u)) return;
    if (canMove == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x10u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return;
    }
    virus_set_status_bits(ewram, actorAddr, 0x40u);
    dstCol = (u8)ew_r8(ewram, actorAddr + 0x84u);
    dstRow = (u8)ew_r8(ewram, actorAddr + 0x85u);
    ew_w8(ewram, actorAddr + 0x14u, dstCol);
    ew_w8(ewram, actorAddr + 0x15u, dstRow);
    (void)virus_panel_reserve(ewram, dstCol, dstRow, actorAddr);
    idx = (u32)ew_r8(ewram, actorAddr + 4u) + ((ew_r8(ewram, actorAddr + 0x81u) == 4u) ? 6u : 0u);
    if (idx >= 12u) idx = 11u;
    ew_w16(ewram, actorAddr + 0x20u, (u16)kDur[idx]);
    dr = (s32)dstRow - (s32)ew_r8(ewram, actorAddr + 0x13u);
    ew_w32(ewram, actorAddr + 0x44u, (u32)(dr * (s32)kVel[idx]));
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
    RomGbaBoomerSlideStep(ewram, actorAddr, updatePanelFromPosFn, updateFacingFn, ctx);
}

/* RS 0x080BAC48 / BM 0x080BAC54 — Boomer state 9 (Boomerang Attack) dispatcher (3 entries). */
u32 RomGbaBoomerState9AttackDispatch(const u8 *ewram, u32 actorAddr,
                                   RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[3] = { 0x080BAC68u, 0x080BACE8u, 0x080BAD20u };
    u8 idx;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Bu, 1u)) return 0u;
    idx = (u8)ew_r8(ewram, actorAddr + 0x0Au);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) return 0u;
    target = kTable[idx >> 2];
    if (dispatchFn) dispatchFn(target, actorAddr, ctx);
    return target;
}

/* RS 0x080BAC68 / BM 0x080BAC74 — Lark Attack sub-state 0 (spawns BN4_BOOMER_SPAWN 0x080D3430).
 * Preserves ROM quirk at 0x080BACAE: cooldown reads dat_080BACDC[[actor+0x81]] (0x78 or 0x46). */
void RomGbaBoomerAttackFire(u8 *ewram, u32 actorAddr,
                          RomGbaDuoFacingDirFn facingDirFn,
                          RomGbaDuoSpawnAttackFn spawnBoomerFn,
                          RomGbaVirusCounterFlashFn counterFlashFn, void *ctx) {
    static const u8 kDmg[6] = { 0x0Fu, 0x1Eu, 0x3Cu, 0x64u, 0x96u, 0xC8u };
    static const u8 kCd[12] = { 0x78u, 0x64u, 0x5Au, 0x50u, 0x46u, 0x3Cu, 0x3Cu, 0x36u, 0x30u, 0x2Au, 0x24u, 0x1Eu };
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x84u, 4u)) return;
    rem = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)rem);
    if (rem > 0) return;

    virus_clear_status_bits(ewram, actorAddr, 1u);
    {
        u8 tier = (u8)ew_r8(ewram, actorAddr + 4u);
        u8 mode = (u8)ew_r8(ewram, actorAddr + 0x81u);
        u32 r6 = (0x1Eu << 16) | (u32)((tier < 6u) ? kDmg[tier] : 0xC8u);
        u32 r4 = (u32)tier + ((mode == 4u) ? 0x300u : 0u);
        if (spawnBoomerFn) {
            s32 dir = facingDirFn ? facingDirFn(actorAddr, ctx) : -1;
            u8 col = (u8)(dir + (s32)ew_r8(ewram, actorAddr + 0x12u));
            u8 row = (u8)ew_r8(ewram, actorAddr + 0x13u);
            spawnBoomerFn(col, row, 4u, 0x00100000u, r4, r6, actorAddr + 0x60u, ctx);
        }
        if (counterFlashFn) counterFlashFn(0x10u, ctx);
        ew_w16(ewram, actorAddr + 0x20u, (mode < 12u) ? (u16)kCd[mode] : 0x1Eu);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    }
}

/* ============================================================================
 * cprep31c — Shared Helpers + Melody (#6) & VolGear (#7) (25 functions, BM = RS + 0x0C)
 * ============================================================================ */

/* RS 0x080B3C1A / BM 0x080B3C26 — BN4_METTAUR_HELD_OTHER:
 * Shared held-chip throw used by Mettaur (0x080B3926), VolGear (0x080B63EE), and Dharma (0x080B9DD4). */
void RomGbaVirusHeldChipThrow(u8 *ewram, u32 actorAddr,
                              const struct RomGbaVirusC31cCbs *cbs) {
    u8 col, row, side;
    u16 chip;
    u32 spawned = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x2Cu, 1u)) return;
    col = ew_r8(ewram, actorAddr + 0x12u);
    row = ew_r8(ewram, actorAddr + 0x13u);
    side = ew_r8(ewram, actorAddr + 0x16u);
    chip = ew_r16(ewram, actorAddr + 0x2Au);
    if (cbs && cbs->spawn_held_chip) {
        spawned = cbs->spawn_held_chip(cbs->ctx, actorAddr, col, row,
                                       (u32)col * 0x3Cu, chip);
    }
    if (cbs && cbs->register_battle_obj) {
        cbs->register_battle_obj(cbs->ctx, side, 1u, spawned);
    }
    ew_w16(ewram, actorAddr + 0x2Au, 0xFFFFu);
}

/* RS 0x080B6568 / BM 0x080B6574 — BN4_BY_NAME_RANGE:
 * Scans the 4 battle enemy slots at [toolkit+0x18]+0x48 for actors with [a+0x0F] in [minId..maxId]. */
u32 RomGbaVirusFindByNameRange(const u8 *ewram, u32 battleStateAddr,
                               u8 minId, u8 maxId, u32 *outAddrs) {
    u32 count = 0u, off;
    if (!ewram || !ew_ok(battleStateAddr + 0x48u, 0x10u, 4u)) return 0u;
    for (off = 0u; off < 0x10u; off += 4u) {
        u32 a = ew_r32(ewram, battleStateAddr + 0x48u + off);
        if (a == 0u || !ew_ok(a + 0x0Fu, 1u, 1u)) continue;
        {
            u8 nid = ew_r8(ewram, a + 0x0Fu);
            if ((s32)(u32)nid < (s32)(u32)minId || (s32)(u32)nid > (s32)(u32)maxId) continue;
            if (outAddrs) outAddrs[count] = a;
            count++;
        }
    }
    return count;
}

/* --- Rank 6: Melody (T1 0x11, IDs 0x37..0x3C, 0x080B8BB8..0x080B9294) --- */

/* RS 0x080B8BB8 / BM 0x080B8BC4 — BN4_MELODY_TYPE. */
u32 RomGbaMelodyTypeRoutine(const u8 *ewram, u32 actorAddr,
                            const struct RomGbaVirusC31cCbs *cbs) {
    static const u32 kTable[3] = { 0x080B8BDCu, 0x080B8C3Eu, 0x0801052Cu };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) return 0u;
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) == 0u && (u32)(st >> 2) < 3u) {
        target = kTable[st >> 2];
        if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    }
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080B8C3E / BM 0x080B8C4A — Melody_Update (BN4_MELODY_STATES 0x080B8C6C). */
void RomGbaMelodyUpdate(u8 *ewram, u32 actorAddr,
                        const struct RomGbaVirusC31cCbs *cbs) {
    u32 coll;
    if (!ewram || !ew_ok(actorAddr + 0x54u, 0x18u, 4u)) return;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->hit_effect) cbs->hit_effect(cbs->ctx, actorAddr);
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (coll != 0u && ew_ok(coll + 0x54u, 4u, 4u)) {
        if ((ew_r32(ewram, coll + 0x54u) & 0x0F800000u) != 0u) {
            if (cbs && cbs->hide_collision) cbs->hide_collision(cbs->ctx, actorAddr);
            ew_w32(ewram, actorAddr + 0x68u, 1u);
        }
    }
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, 0x080B8C6Cu);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080B9274 / BM 0x080B9280 — Melody_FlashTargetPanel. */
void RomGbaMelodyFlashTargetPanel(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaVirusC31cCbs *cbs) {
    s32 t;
    if (!ewram || !ew_ok(actorAddr + 0x22u, 2u, 2u)) return;
    t = (s32)(u32)ew_r16(ewram, actorAddr + 0x22u) - 1;
    if (t < 0) t = 0x0Au;
    ew_w16(ewram, actorAddr + 0x22u, (u16)t);
    if (t >= 5 && cbs && cbs->highlight_panel) {
        cbs->highlight_panel(cbs->ctx,
                             ew_r8(ewram, actorAddr + 0x84u),
                             ew_r8(ewram, actorAddr + 0x85u));
    }
}

/* RS 0x080B916C / BM 0x080B9178 — Melody_CalcJumpArc: sets z-vel, gravity, x/y velocities. */
void RomGbaMelodyCalcJumpArc(u8 *ewram, u32 actorAddr) {
    static const u32 kZVel[2] = { 0x00070000u, 0x0007C000u };
    static const u32 kGrav[2] = { 0x00005C00u, 0x00009400u };
    static const u8  kDur[2]  = { 0x28u, 0x1Cu };
    u32 idx = 0u;
    s32 dx, dy;
    if (!ewram || !ew_ok(actorAddr, 0x8Cu, 4u)) return;
    if (ew_r8(ewram, actorAddr + 0x80u) == 8u &&
        (s32)(u32)ew_r8(ewram, actorAddr + 0x82u) >= 8) {
        idx = 1u;
    }
    ew_w32(ewram, actorAddr + 0x48u, kZVel[idx]);
    ew_w32(ewram, actorAddr + 0x64u, kGrav[idx]);
    dx = ((s32)(u32)ew_r8(ewram, actorAddr + 0x84u) - (s32)(u32)ew_r8(ewram, actorAddr + 0x12u)) * 0x00280000;
    dy = ((s32)(u32)ew_r8(ewram, actorAddr + 0x85u) - (s32)(u32)ew_r8(ewram, actorAddr + 0x13u)) * 0x00180000;
    ew_w32(ewram, actorAddr + 0x40u, (u32)(dx / (s32)kDur[idx]));
    ew_w32(ewram, actorAddr + 0x44u, (u32)(dy / (s32)kDur[idx]));
}

/* RS 0x080B91D6 / BM 0x080B91E2 — Melody_UpdateAirCollision. */
void RomGbaMelodyUpdateAirCollision(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaVirusC31cCbs *cbs) {
    u32 curPacked, startPacked, coll;
    u8 col, row, dstCol, dstRow;
    int nearGround = 0;
    if (!ewram || !ew_ok(actorAddr, 0x8Cu, 4u)) return;
    col = ew_r8(ewram, actorAddr + 0x12u);
    row = ew_r8(ewram, actorAddr + 0x13u);
    curPacked = ((u32)row << 4) | (u32)col;
    startPacked = ew_r32(ewram, actorAddr + 0x60u);
    dstCol = ew_r8(ewram, actorAddr + 0x84u);
    dstRow = ew_r8(ewram, actorAddr + 0x85u);
    if (curPacked == startPacked || (col == dstCol && row == dstRow)) {
        if ((s32)(u32)ew_r16(ewram, actorAddr + 0x3Eu) < 0x18) nearGround = 1;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!nearGround) {
        ew_w32(ewram, actorAddr + 0x68u, 0u);
        if (coll != 0u && ew_ok(coll + 1u, 1u, 1u) && ew_r8(ewram, coll + 1u) != 0u) {
            if (cbs && cbs->hide_collision) cbs->hide_collision(cbs->ctx, actorAddr);
        }
    } else {
        if (coll != 0u && ew_ok(coll + 1u, 1u, 1u) && ew_r8(ewram, coll + 1u) == 0u &&
            ew_r32(ewram, actorAddr + 0x68u) == 0u) {
            if (cbs && cbs->show_collision) cbs->show_collision(cbs->ctx, actorAddr, 1u);
            if (cbs && cbs->coll_region_set) cbs->coll_region_set(cbs->ctx, actorAddr, 0x35u, 2u, 3u);
        }
    }
}

/* RS 0x080B9232 / BM 0x080B923E — Melody_PickRandomEnemyPanel. */
u8 RomGbaMelodyPickRandomEnemyPanel(const u8 *ewram, u32 actorAddr,
                                    const struct RomGbaVirusC31cCbs *cbs,
                                    u8 *outCol, u8 *outRow) {
    static const u32 kMasks[2][2] = {
        { 0x00010020u, 0x0F880080u },
        { 0x00010000u, 0x0F8800A0u }
    };
    u8 side, buf[24];
    u32 cnt;
    if (outCol) *outCol = 0u;
    if (outRow) *outRow = 0u;
    if (!ewram || !cbs || !cbs->free_panels_all) return 0u;
    side = ew_r8(ewram, actorAddr + 0x16u);
    cnt = cbs->free_panels_all(cbs->ctx, kMasks[side & 1u][0], kMasks[side & 1u][1], buf);
    if (cnt == 0u) return 0u;
    {
        u32 rng = cbs->rng ? cbs->rng(cbs->ctx) : 0u;
        u8 packed = buf[rng % cnt];
        u8 c = (u8)(packed & 7u), r = (u8)(packed >> 4);
        if (outCol) *outCol = c;
        if (outRow) *outRow = r;
        return c;
    }
}

/* RS 0x080B8F62 / BM 0x080B8F6E — Melody_JumpStart. */
u32 RomGbaMelodyJumpStart(u8 *ewram, u32 actorAddr,
                          const struct RomGbaVirusC31cCbs *cbs) {
    if (!ewram || !ew_ok(actorAddr, 0x8Cu, 4u)) return 0u;
    if (ew_r32(ewram, actorAddr + 0x6Cu) != 1u) {
        if (!cbs || !cbs->can_move || !cbs->can_move(cbs->ctx, actorAddr)) {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return 0u;
        }
    }
    if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
    if (ew_r8(ewram, actorAddr + 0x10u) != 3u) ew_w8(ewram, actorAddr + 0x10u, 1u);
    RomGbaMelodyCalcJumpArc(ewram, actorAddr);
    {
        u32 packed = ((u32)ew_r8(ewram, actorAddr + 0x13u) << 4) | (u32)ew_r8(ewram, actorAddr + 0x12u);
        ew_w32(ewram, actorAddr + 0x60u, packed);
    }
    ew_w16(ewram, actorAddr + 0x0Au, (u16)(ew_r8(ewram, actorAddr + 0x0Au) + 4u));
    return 1u;
}

/* RS 0x080B8FA8 / BM 0x080B8FB4 — Melody_JumpStep. */
u32 RomGbaMelodyJumpStep(u8 *ewram, u32 actorAddr,
                         const struct RomGbaVirusC31cCbs *cbs) {
    u8 anim;
    s32 x, y, z, vz;
    if (!ewram || !ew_ok(actorAddr, 0x8Cu, 4u)) return 0u;
    anim = ew_r8(ewram, actorAddr + 0x10u);
    if (anim >= 3u) {
        u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0x80u;
        if ((af & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, (anim == 3u) ? 4u : 1u);
        }
    } else if (anim == 1u) {
        u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0x80u;
        if ((af & 0x80u) == 0u) {
            if (ew_r32(ewram, actorAddr + 0x3Cu) == 0u) return 0u;
        } else {
            ew_w8(ewram, actorAddr + 0x10u, 2u);
            if (ew_r8(ewram, actorAddr + 9u) == 8u && cbs && cbs->play_sfx) {
                cbs->play_sfx(cbs->ctx, 0xC2u);
            }
        }
    }
    x = (s32)ew_r32(ewram, actorAddr + 0x34u) + (s32)ew_r32(ewram, actorAddr + 0x40u);
    y = (s32)ew_r32(ewram, actorAddr + 0x38u) + (s32)ew_r32(ewram, actorAddr + 0x44u);
    vz = (s32)ew_r32(ewram, actorAddr + 0x48u);
    z = (s32)ew_r32(ewram, actorAddr + 0x3Cu) + vz;
    ew_w32(ewram, actorAddr + 0x34u, (u32)x);
    ew_w32(ewram, actorAddr + 0x38u, (u32)y);
    if (z < 0) {
        u8 dc = ew_r8(ewram, actorAddr + 0x84u);
        u8 dr = ew_r8(ewram, actorAddr + 0x85u);
        u32 pf = 0u;
        ew_w32(ewram, actorAddr + 0x3Cu, 0u);
        ew_w8(ewram, actorAddr + 0x12u, dc);
        ew_w8(ewram, actorAddr + 0x13u, dr);
        if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
        if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
        if (cbs && cbs->coll_region_set) cbs->coll_region_set(cbs->ctx, actorAddr, 0x35u, 2u, 3u);
        if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x20u);
        ew_w8(ewram, actorAddr + 0x10u, 3u);
        if (cbs && cbs->panel_flags) pf = cbs->panel_flags(cbs->ctx, dc, dr);
        if (((pf & 0x20u) >> 5) != ew_r8(ewram, actorAddr + 0x16u)) {
            ew_w32(ewram, actorAddr + 0x6Cu, 1u);
        } else {
            ew_w32(ewram, actorAddr + 0x6Cu, 0u);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
        }
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return 1u;
    }
    ew_w32(ewram, actorAddr + 0x3Cu, (u32)z);
    ew_w32(ewram, actorAddr + 0x48u, (u32)(vz - (s32)ew_r32(ewram, actorAddr + 0x64u)));
    if (cbs && cbs->pos_to_panel) cbs->pos_to_panel(cbs->ctx, actorAddr);
    if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
    RomGbaMelodyUpdateAirCollision(ewram, actorAddr, cbs);
    {
        u32 coll = ew_r32(ewram, actorAddr + 0x54u);
        if (coll != 0u && ew_ok(coll + 1u, 1u, 1u) && ew_r8(ewram, coll + 1u) == 0u) {
            u32 curP = ((u32)ew_r8(ewram, actorAddr + 0x13u) << 4) | (u32)ew_r8(ewram, actorAddr + 0x12u);
            u32 stP = ew_r32(ewram, actorAddr + 0x60u);
            if (stP != 0u && curP != stP) {
                if (cbs && cbs->coll_region_set) cbs->coll_region_set(cbs->ctx, actorAddr, 0x10u, 2u, 3u);
                if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x20u);
            }
        }
    }
    return 0u;
}

/* RS 0x080B8F04 / BM 0x080B8F10 — Melody_State8Move. */
void RomGbaMelodyState8Move(u8 *ewram, u32 actorAddr,
                            const struct RomGbaVirusC31cCbs *cbs) {
    static const u8 kWait[6] = { 0x14u, 0x10u, 0x10u, 0x0Cu, 0x0Cu, 0x08u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (RomGbaMelodyJumpStart(ewram, actorAddr, cbs)) {
            u8 dc = ew_r8(ewram, actorAddr + 0x84u);
            u8 dr = ew_r8(ewram, actorAddr + 0x85u);
            ew_w8(ewram, actorAddr + 0x14u, dc);
            ew_w8(ewram, actorAddr + 0x15u, dr);
            if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, dc, dr);
        }
    } else if (sub == 4u) {
        if (RomGbaMelodyJumpStep(ewram, actorAddr, cbs)) {
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            ew_w16(ewram, actorAddr + 0x20u, (tier < 6u) ? kWait[tier] : 0u);
            if (cbs && cbs->unreserve_panel) {
                cbs->unreserve_panel(cbs->ctx, actorAddr,
                                     ew_r8(ewram, actorAddr + 0x14u),
                                     ew_r8(ewram, actorAddr + 0x15u));
            }
        }
    }
}

/* RS 0x080B90B2 / BM 0x080B90BE — Melody_State9Attack. */
void RomGbaMelodyState9Attack(u8 *ewram, u32 actorAddr,
                              const struct RomGbaVirusC31cCbs *cbs) {
    static const u8 kLandWait[6] = { 8u, 8u, 4u, 4u, 4u, 4u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        RomGbaMelodyJumpStart(ewram, actorAddr, cbs);
        if (ew_r8(ewram, actorAddr + 9u) == 7u) {
            ew_w8(ewram, actorAddr + 0x88u, 1u);
        } else {
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xC3u);
            RomGbaMelodyFlashTargetPanel(ewram, actorAddr, cbs);
        }
    } else if (sub == 4u) {
        if (RomGbaMelodyJumpStep(ewram, actorAddr, cbs)) {
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            ew_w16(ewram, actorAddr + 0x20u, (tier < 6u) ? kLandWait[tier] : 0u);
            if (cbs && cbs->check_panel &&
                !cbs->check_panel(cbs->ctx, ew_r8(ewram, actorAddr + 0x12u),
                                  ew_r8(ewram, actorAddr + 0x13u), 0x10u, 0u)) {
                if (cbs->spawn_fx) cbs->spawn_fx(cbs->ctx, actorAddr, 0x13u);
                ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x14u));
                ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x15u));
                if (cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
                if (cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
                ew_w8(ewram, actorAddr + 0x88u, 1u);
                if (cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
                ew_w8(ewram, actorAddr + 0x10u, 0u);
            }
        }
        RomGbaMelodyFlashTargetPanel(ewram, actorAddr, cbs);
    }
}

/* RS 0x080B8EBE / BM 0x080B8ECA — Melody_State7Wait. */
void RomGbaMelodyState7Wait(u8 *ewram, u32 actorAddr,
                            const struct RomGbaVirusC31cCbs *cbs) {
    s32 t;
    if (!ewram || !ew_ok(actorAddr, 0x8Cu, 4u)) return;
    if (ew_r8(ewram, actorAddr + 0x80u) == 8u &&
        (s32)(u32)ew_r8(ewram, actorAddr + 0x82u) <= 8) {
        if (ew_r16(ewram, actorAddr + 0x20u) == 5u && cbs && cbs->set_counter_window) {
            cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
        }
    } else if (ew_r8(ewram, actorAddr + 0x10u) == 3u) {
        u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
        if ((af & 0x80u) != 0u) ew_w8(ewram, actorAddr + 0x10u, 4u);
    }
    t = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080B8C98 / BM 0x080B8CA4 — Melody_State6Decision. */
void RomGbaMelodyState6Decision(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                                const struct RomGbaVirusC31cCbs *cbs) {
    static const u8 kInitWait[6] = { 0x0Au, 0x14u, 0x1Eu, 0x28u, 0x32u, 0x3Cu };
    static const u8 kDecMove[6]  = { 3u, 2u, 1u, 2u, 1u, 1u };
    static const u8 kHopCnt[6]   = { 1u, 2u, 2u, 3u, 3u, 4u };
    u8 phase;
    if (!ewram || !ew_ok(actorAddr, 0x8Cu, 4u)) return;
    phase = ew_r8(ewram, actorAddr + 0x80u);
    if (phase == 0u) {
        if (ew_r8(ewram, actorAddr + 0x81u) == 0u) {
            u32 r = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 1u) : 0u;
            u32 idx = (r << 2) + ew_r8(ewram, actorAddr + 0x0Eu);
            ew_w8(ewram, actorAddr + 0x81u, 4u);
            ew_w16(ewram, actorAddr + 0x20u, (idx < 6u) ? kInitWait[idx] : 0u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        } else {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            if ((st & 0x00005000u) != 0u) return;
            if ((s32)(u32)ew_r8(ewram, actorAddr + 0x89u) >= 2) {
                u32 allies[4], n, k;
                int busy = 0;
                n = RomGbaVirusFindByNameRange(ewram, battleStateAddr, 0x37u, 0x3Cu, allies);
                for (k = 0u; k < n; k++) {
                    if (ew_r8(ewram, allies[k] + 0x88u) != 0u) { busy = 1; break; }
                }
                if (!busy) {
                    ew_w8(ewram, actorAddr + 0x80u, 8u);
                    goto do_phase8;
                }
            }
            ew_w8(ewram, actorAddr + 0x80u, 4u);
        }
    } else if (phase == 4u) {
        u8 c = ew_r8(ewram, actorAddr + 0x12u), r = ew_r8(ewram, actorAddr + 0x13u);
        ew_w8(ewram, actorAddr + 0x89u, (u8)(ew_r8(ewram, actorAddr + 0x89u) + 1u));
        if (cbs && cbs->pick_move_panel) cbs->pick_move_panel(cbs->ctx, actorAddr, &c, &r);
        ew_w8(ewram, actorAddr + 0x84u, c);
        ew_w8(ewram, actorAddr + 0x85u, r);
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        RomGbaMelodyState8Move(ewram, actorAddr, cbs);
        ew_w8(ewram, actorAddr + 0x80u, 0u);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
    } else if (phase == 8u) {
do_phase8:
        {
            u8 sub = ew_r8(ewram, actorAddr + 0x82u);
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            if (sub == 0u) {
                u8 d = (tier < 6u) ? kDecMove[tier] : 0u;
                u8 h = (tier < 6u) ? kHopCnt[tier] : 1u;
                ew_w8(ewram, actorAddr + 0x89u, (u8)(ew_r8(ewram, actorAddr + 0x89u) - d));
                ew_w8(ewram, actorAddr + 0x88u, h);
                ew_w8(ewram, actorAddr + 0x80u, 8u);
                ew_w8(ewram, actorAddr + 0x82u, 4u);
            } else if (sub == 4u) {
                ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
                ew_w8(ewram, actorAddr + 9u, 7u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                ew_w8(ewram, actorAddr + 0x82u, 8u);
            } else if (sub == 8u) {
                u8 c = 0u, r = 0u;
                u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
                if ((st & 0x00005000u) != 0u) return;
                if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr)) {
                    ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x12u));
                    ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x13u));
                    if (cbs->reserve_panel) {
                        cbs->reserve_panel(cbs->ctx, actorAddr,
                                           ew_r8(ewram, actorAddr + 0x14u),
                                           ew_r8(ewram, actorAddr + 0x15u));
                    }
                }
                if ((st & 0x0000A000u) != 0u) {
                    if (!RomGbaMelodyPickRandomEnemyPanel(ewram, actorAddr, cbs, &c, &r)) {
                        c = ew_r8(ewram, actorAddr + 0x12u); r = ew_r8(ewram, actorAddr + 0x13u);
                    }
                } else if (cbs && cbs->enemy_player_panel) {
                    cbs->enemy_player_panel(cbs->ctx, actorAddr, &c, &r);
                }
                ew_w16(ewram, actorAddr + 0x22u, 0x0Au);
                ew_w8(ewram, actorAddr + 0x84u, c);
                ew_w8(ewram, actorAddr + 0x85u, r);
                ew_w8(ewram, actorAddr + 9u, 9u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                RomGbaMelodyState9Attack(ewram, actorAddr, cbs);
                ew_w8(ewram, actorAddr + 0x82u, 0x0Cu);
            } else if (sub == 0x0Cu) {
                u8 rem = (u8)(ew_r8(ewram, actorAddr + 0x88u) - 1u);
                ew_w8(ewram, actorAddr + 0x88u, rem);
                if (rem == 0u) {
                    u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
                    ew_w8(ewram, actorAddr + 0x80u, 0u);
                    ew_w16(ewram, actorAddr + 0x82u, 0u);
                    ew_w8(ewram, actorAddr + 0x84u, c);
                    ew_w8(ewram, actorAddr + 0x85u, r);
                    if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
                    ew_w8(ewram, actorAddr + 9u, 8u);
                    ew_w16(ewram, actorAddr + 0x0Au, 0u);
                    RomGbaMelodyState8Move(ewram, actorAddr, cbs);
                }
            }
        }
    }
}

/* --- Rank 7: VolGear (T1 0x08, IDs 0x07..0x0C, 0x080B6208..0x080B68A8) --- */

/* RS 0x080B6208 / BM 0x080B6214 — BN4_VOLGEAR_TYPE. */
u32 RomGbaVolGearTypeRoutine(const u8 *ewram, u32 actorAddr,
                             const struct RomGbaVirusC31cCbs *cbs) {
    static const u32 kTable[3] = { 0x080B622Cu, 0x080B6284u, 0x0801052Cu };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) return 0u;
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) == 0u && (u32)(st >> 2) < 3u) {
        target = kTable[st >> 2];
        if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    }
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080B6284 / BM 0x080B6290 — VolGear_Update (BN4_VOLGEAR_STATES 0x080B629C). */
void RomGbaVolGearUpdate(u8 *ewram, u32 actorAddr,
                         const struct RomGbaVirusC31cCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, 0x080B629Cu);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080B63AA / BM 0x080B63B6 — VolGear_CheckHeldChip (calls shared 0x080B3C1A on chip 0x85). */
u32 RomGbaVolGearCheckHeldChip(u8 *ewram, u32 actorAddr, u32 battleFrames,
                               const struct RomGbaVirusC31cCbs *cbs) {
    u16 raw;
    u16 chipId;
    if (!ewram || !ew_ok(actorAddr, 0x8Cu, 4u)) return 0u;
    raw = ew_r16(ewram, actorAddr + 0x2Au);
    if (raw == 0xFFFFu || (s32)battleFrames < 0x12C) return 0u;
    chipId = (u16)(raw & 0x1FFu);
    if (chipId == 0x85u) {
        RomGbaVirusHeldChipThrow(ewram, actorAddr, cbs);
        return 1u;
    } else if (chipId == 0x62u) {
        ew_w8(ewram, actorAddr + 0x80u, 4u);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
        return 1u;
    } else if (chipId == 0x8Du || chipId == 0x90u) {
        ew_w8(ewram, actorAddr + 0x80u, 8u);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
        return 1u;
    }
    return 0u;
}

/* RS 0x080B642C / BM 0x080B6438 — VolGear_PickMoveAway (avoids player's row if >=2 panels). */
void RomGbaVolGearPickMoveAway(const u8 *ewram, u32 actorAddr,
                               const struct RomGbaVirusC31cCbs *cbs,
                               u8 *outCol, u8 *outRow) {
    static const u32 kMasks[2][2] = {
        { 0x00000010u, 0x0F8800A0u },
        { 0x00000030u, 0x0F880080u }
    };
    u8 col, row, side, buf[24];
    u32 cnt = 0u;
    if (!ewram) return;
    col = ew_r8(ewram, actorAddr + 0x12u);
    row = ew_r8(ewram, actorAddr + 0x13u);
    side = ew_r8(ewram, actorAddr + 0x16u);
    if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
    if (cbs && cbs->free_panels_col) {
        cnt = cbs->free_panels_col(cbs->ctx, col, kMasks[side & 1u][0], kMasks[side & 1u][1], buf);
    }
    if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
    if (cnt == 0u) {
        if (outCol) *outCol = col;
        if (outRow) *outRow = row;
    } else if (cnt == 1u) {
        if (outCol) *outCol = (u8)(buf[0] & 7u);
        if (outRow) *outRow = (u8)(buf[0] >> 4);
    } else {
        u32 idx = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) % cnt) : 0u;
        u8 p0 = buf[idx], p1 = buf[idx ^ 1u];
        u8 pRow = (cbs && cbs->enemy_player_row) ? cbs->enemy_player_row(cbs->ctx, actorAddr) : 0u;
        u8 chosen = ((u8)(p0 >> 4) == pRow) ? p1 : p0;
        if (outCol) *outCol = (u8)(chosen & 7u);
        if (outRow) *outRow = (u8)(chosen >> 4);
    }
}

/* RS 0x080B649E / BM 0x080B64AA — VolGear_PickMoveAny. */
void RomGbaVolGearPickMoveAny(const u8 *ewram, u32 actorAddr,
                              const struct RomGbaVirusC31cCbs *cbs,
                              u8 *outCol, u8 *outRow) {
    static const u32 kMasks[2][2] = {
        { 0x00000010u, 0x0F8800A0u },
        { 0x00000030u, 0x0F880080u }
    };
    u8 col, row, side, buf[24];
    u32 cnt = 0u;
    if (!ewram) return;
    col = ew_r8(ewram, actorAddr + 0x12u);
    row = ew_r8(ewram, actorAddr + 0x13u);
    side = ew_r8(ewram, actorAddr + 0x16u);
    if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
    if (cbs && cbs->free_panels_col) {
        cnt = cbs->free_panels_col(cbs->ctx, col, kMasks[side & 1u][0], kMasks[side & 1u][1], buf);
    }
    if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
    if (cnt == 0u) {
        if (outCol) *outCol = col;
        if (outRow) *outRow = row;
    } else {
        u32 idx = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) % cnt) : 0u;
        if (outCol) *outCol = (u8)(buf[idx] & 7u);
        if (outRow) *outRow = (u8)(buf[idx] >> 4);
    }
}

/* RS 0x080B64FC / BM 0x080B6508 — VolGear_Pick3VolcanoPanels: returns 3 packed panel bytes. */
u32 RomGbaVolGearPick3VolcanoPanels(const u8 *ewram, u32 actorAddr,
                                    const struct RomGbaVirusC31cCbs *cbs) {
    static const u32 kMasks[2][2] = {
        { 0x00000030u, 0x0F800000u },
        { 0x00000010u, 0x0F800020u }
    };
    u8 buf[24];
    u8 side, p0;
    u32 cnt = 0u, st, i;
    if (!ewram) return 0u;
    for (i = 0u; i < 24u; i++) buf[i] = 0u;
    side = ew_r8(ewram, actorAddr + 0x16u);
    if (cbs && cbs->free_panels_all) {
        cnt = cbs->free_panels_all(cbs->ctx, kMasks[side & 1u][0], kMasks[side & 1u][1], buf);
    }
    if (cnt > 0u && cbs && cbs->shuffle_buf) cbs->shuffle_buf(cbs->ctx, buf, cnt);
    st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    if ((st & 0x0000A000u) != 0u) {
        p0 = buf[2];
    } else {
        u8 pc = 1u, pr = 1u;
        if (cbs && cbs->enemy_player_panel) cbs->enemy_player_panel(cbs->ctx, actorAddr, &pc, &pr);
        p0 = (u8)((pr << 4) | (pc & 7u));
    }
    return (u32)p0 | ((u32)buf[0] << 8) | ((u32)buf[1] << 16);
}

/* RS 0x080B62C8 / BM 0x080B62D4 — VolGear_State6Decision. */
void RomGbaVolGearState6Decision(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                                 u32 battleFrames, const struct RomGbaVirusC31cCbs *cbs) {
    u8 phase;
    if (!ewram || !ew_ok(actorAddr, 0x8Cu, 4u)) return;
    phase = ew_r8(ewram, actorAddr + 0x80u);
    if (phase == 0u) {
        u32 allies[4], n, k;
        int allyAtk = 0;
        n = RomGbaVirusFindByNameRange(ewram, battleStateAddr, 7u, 0x0Cu, allies);
        for (k = 0u; k < n; k++) {
            u8 st = ew_r8(ewram, allies[k] + 9u);
            if (st == 9u || st == 0x0Au) { allyAtk = 1; break; }
        }
        if (!allyAtk) {
            u8 pRow = (cbs && cbs->enemy_player_row) ? cbs->enemy_player_row(cbs->ctx, actorAddr) : 0u;
            if (pRow != ew_r8(ewram, actorAddr + 0x13u) &&
                (s32)(u32)ew_r8(ewram, actorAddr + 0x89u) >= 8) {
                if (!RomGbaVolGearCheckHeldChip(ewram, actorAddr, battleFrames, cbs)) {
                    /* sub_080B6410: odd tiers (EX) -> state 0xA Volcano; even tiers -> state 9 MagmaShot */
                    u8 nextSt = (ew_r8(ewram, actorAddr + 4u) & 1u) ? 0x0Au : 9u;
                    ew_w8(ewram, actorAddr + 9u, nextSt);
                    ew_w16(ewram, actorAddr + 0x0Au, 0u);
                }
                ew_w8(ewram, actorAddr + 0x89u, 0u);
                return;
            }
            /* ROM quirk at 0x080B6338: `ands r1, r1` (always 1) so move count increments by 2! */
            ew_w8(ewram, actorAddr + 0x89u, (u8)(ew_r8(ewram, actorAddr + 0x89u) + 2u));
        }
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else if (phase == 4u || phase == 8u) {
        ew_w16(ewram, actorAddr + 0x2Au, 0xFFFFu);
        ew_w8(ewram, actorAddr + 0x80u, 0u);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
    }
}

/* RS 0x080B6594 / BM 0x080B65A0 — VolGear_State7Wait. */
void RomGbaVolGearState7Wait(u8 *ewram, u32 actorAddr) {
    s32 t;
    if (!ewram || !ew_ok(actorAddr, 0x24u, 2u)) return;
    t = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080B65A8 / BM 0x080B65B4 — VolGear_State8Warp (5 substates). */
void RomGbaVolGearState8Warp(u8 *ewram, u32 actorAddr,
                             const struct RomGbaVirusC31cCbs *cbs) {
    static const u8 kPreWait[6]  = { 0x0Fu, 0x0Fu, 0x0Cu, 0x0Cu, 8u, 8u };
    static const u8 kPostWait[6] = { 0x14u, 0x14u, 0x10u, 0x10u, 0x0Cu, 0x0Cu };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    u8 tier = ew_r8(ewram, actorAddr + 4u);

    if (sub == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, (tier < 6u) ? kPreWait[tier] : 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            if ((st & (1u << 0x0E)) != 0u) {
                ew_w16(ewram, actorAddr + 0x20u, 0x50u);
                ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
                return;
            }
            {
                u8 c = 0u, r = 0u;
                if ((st & 0x0000A000u) != 0u) RomGbaVolGearPickMoveAny(ewram, actorAddr, cbs, &c, &r);
                else RomGbaVolGearPickMoveAway(ewram, actorAddr, cbs, &c, &r);
                ew_w8(ewram, actorAddr + 0x84u, c);
                ew_w8(ewram, actorAddr + 0x85u, r);
                if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr)) {
                    if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
                    ew_w8(ewram, actorAddr + 0x14u, c);
                    ew_w8(ewram, actorAddr + 0x15u, r);
                    if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
                    ew_w8(ewram, actorAddr + 0x10u, 1u);
                    ew_w16(ewram, actorAddr + 0x20u, 6u);
                    ew_w16(ewram, actorAddr + 0x0Au, 8u);
                } else {
                    ew_w8(ewram, actorAddr + 9u, 6u);
                    ew_w16(ewram, actorAddr + 0x0Au, 0u);
                }
            }
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs && cbs->spawn_fx) cbs->spawn_fx(cbs->ctx, actorAddr, 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 2u);
            ew_w16(ewram, actorAddr + 0x20u, 5u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u, (tier < 6u) ? kPostWait[tier] : 0x0Cu);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B67F8 / BM 0x080B6804 — VolGear_State9MagmaShot (even tiers: 0x080D02DA). */
void RomGbaVolGearState9MagmaShot(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                                  const struct RomGbaVirusC31cCbs *cbs) {
    static const u8 kDmg[6] = { 0x14u, 0x32u, 0x64u, 0x96u, 0xC8u, 0xFAu };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 3u);
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x10u) == 3u) {
            u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((af & 0x80u) != 0u) ew_w8(ewram, actorAddr + 0x10u, 4u);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 target = 0u;
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            u32 dmgWord = (0x1Eu << 16) | ((tier < 6u) ? kDmg[tier] : 0u);
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actorAddr + 0x13u);
            if ((st & 0x0000A000u) == 0u) {
                u32 oppOff = battleStateAddr + 0x44u + (((u32)ew_r8(ewram, actorAddr + 0x16u) ^ 1u) << 2);
                if (ew_ok(oppOff, 4u, 4u)) target = ew_r32(ewram, oppOff);
            }
            if (cbs && cbs->spawn_volgear_atk) {
                cbs->spawn_volgear_atk(cbs->ctx, 0x080D02DAu, actorAddr, col, row, dmgWord, (u32)(tier >> 1), target);
            }
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x10u) == 5u) {
            u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((af & 0x80u) != 0u) ew_w8(ewram, actorAddr + 0x10u, 0u);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B66E2 / BM 0x080B66EE — VolGear_State10Volcano (odd/EX tiers: 3x 0x080D00B8). */
void RomGbaVolGearState10Volcano(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaVirusC31cCbs *cbs) {
    static const u8 kDmg[6] = { 0x14u, 0x32u, 0x64u, 0x96u, 0xC8u, 0xFAu };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 3u);
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x10u) == 3u) {
            u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((af & 0x80u) != 0u) ew_w8(ewram, actorAddr + 0x10u, 4u);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 packed3 = RomGbaVolGearPick3VolcanoPanels(ewram, actorAddr, cbs);
            ew_w32(ewram, actorAddr + 0x60u, packed3);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            ew_w16(ewram, actorAddr + 0x20u, 0x28u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        u32 k;
        if ((cur & 4u) == 0u && cbs && cbs->highlight_panel) {
            for (k = 0u; k < 4u; k++) {
                u8 p = ew_r8(ewram, actorAddr + 0x60u + k);
                if (p == 0u) break;
                cbs->highlight_panel(cbs->ctx, (u8)(p & 7u), (u8)(p >> 4));
            }
        }
        cur = (u16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, cur);
        if (cur == 0u) {
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            u32 dmgWord = (0x1Eu << 16) | ((tier < 6u) ? kDmg[tier] : 0u);
            for (k = 0u; k < 4u; k++) {
                u8 p = ew_r8(ewram, actorAddr + 0x60u + k);
                if (p == 0u) break;
                if (cbs && cbs->spawn_volgear_atk) {
                    cbs->spawn_volgear_atk(cbs->ctx, 0x080D00B8u, actorAddr,
                                           (u8)(p & 7u), (u8)(p >> 4), dmgWord, 0x3C00u, 1u);
                }
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x9Du);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu || sub == 0x10u) {
        RomGbaVolGearState9MagmaShot(ewram, actorAddr, 0u, cbs);
    }
}

/* ============================================================================
 * cprep31d — Real Lark (0x080BE34C..0x080BE884) & Walla (0x080BE888..0x080BEB66)
 * All addresses RS; BM = RS + 0x0C.
 * ============================================================================ */

/* RS 0x080BE34C / BM 0x080BE358 — Lark_TypeRoutine (T1 = 0x24, enemies 0x55..0x5A). */
u32 RomGbaLarkTypeRoutine(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    static const u32 kJump[3] = { 0x080BE380u, 0x080BE3FEu, 0x0801052Cu };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    u8 cur = ew_r8(ewram, actorAddr + 0x89u);
    u8 lim = ew_r8(ewram, actorAddr + 0x88u);
    if ((s32)cur < (s32)lim) {
        ew_w8(ewram, actorAddr + 0x89u, (u8)(cur + 1u));
    }
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BE3FE / BM 0x080BE40A — Lark_Update. */
void RomGbaLarkUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, 0x080BE414u);
    if (cbs && cbs->post_update) cbs->post_update(cbs->ctx, actorAddr);
}

/* RS 0x080BE5CE / BM 0x080BE5DA — Lark_ResetHeldChip (leaf). */
void RomGbaLarkResetHeldChip(u8 *ewram, u32 actorAddr) {
    ew_w16(ewram, actorAddr + 0x2Au, 0xFFFFu);
    ew_w8(ewram, actorAddr + 0x80u, 0u);
    ew_w16(ewram, actorAddr + 0x82u, 0u);
    ew_w8(ewram, actorAddr + 9u, 6u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* RS 0x080BE650 / BM 0x080BE65C — Lark_CheckHeldChip. */
u32 RomGbaLarkCheckHeldChip(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    u16 held;
    u32 chipId;
    s32 elapsed;
    if (cbs && cbs->is_time_stopped && cbs->is_time_stopped(cbs->ctx) != 0u) return 0u;
    if (cbs && cbs->side_can_use_chip &&
        cbs->side_can_use_chip(cbs->ctx, ew_r8(ewram, actorAddr + 0x16u)) == 0u) {
        return 0u;
    }
    held = ew_r16(ewram, actorAddr + 0x2Au);
    if (held == 0xFFFFu) return 0u;
    elapsed = (cbs && cbs->battle_timer) ? cbs->battle_timer(cbs->ctx) : 0;
    if (elapsed < 0x12C) return 0u;
    chipId = (u32)(held & 0x1FFu);
    if (chipId == 0x81u) {
        ew_w8(ewram, actorAddr + 0x80u, 0x0Cu);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
        return 1u;
    }
    if (chipId == 0x8Eu) {
        ew_w8(ewram, actorAddr + 0x80u, 0x10u);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
        return 1u;
    }
    if (chipId == 0x7Bu) {
        ew_w8(ewram, actorAddr + 0x80u, 4u);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
        return 1u;
    }
    if (chipId == 0x5Fu) {
        ew_w8(ewram, actorAddr + 0x80u, 8u);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
        return 1u;
    }
    return 0u;
}

/* RS 0x080BE4D4 / BM 0x080BE4E0 — Lark_TryMove. */
void RomGbaLarkTryMove(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    static const s8 kDirDelta[8] = { 0, -1, 0, 1, -1, 0, 1, 0 };
    static const u32 kDirList[4] = { 0x080BE598u, 0x080BE59Du, 0x080BE59Du, 0x080BE5A2u };
    s32 dir = (s32)ew_r32(ewram, actorAddr + 0x64u);
    if (dir >= 0 && dir < 4) {
        u8 nc = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + (s32)kDirDelta[dir * 2]);
        u8 nr = (u8)((s32)ew_r8(ewram, actorAddr + 0x13u) + (s32)kDirDelta[dir * 2 + 1]);
        if (cbs && cbs->check_panel && cbs->check_panel(cbs->ctx, nc, nr, 0x20u, 0x0F880080u) != 0u) {
            ew_w8(ewram, actorAddr + 0x84u, nc);
            ew_w8(ewram, actorAddr + 0x85u, nr);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            RomGbaLarkState7Slide(ewram, actorAddr, cbs);
            if ((s32)ew_r32(ewram, actorAddr + 0x64u) >= 2) {
                ew_w32(ewram, actorAddr + 0x64u, 4u);
            }
            return;
        }
    }
    {
        u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        u32 listIdx = ((st & 0x0000A000u) != 0u) ? 3u : (((u32)dir >> 1) & 3u);
        u8 pc = 0u, pr = 0u;
        u32 found = (cbs && cbs->find_move_dir)
            ? cbs->find_move_dir(cbs->ctx, ew_r8(ewram, actorAddr + 0x12u),
                                 ew_r8(ewram, actorAddr + 0x13u),
                                 0x20u, 0x0F880080u, kDirList[listIdx], &pc, &pr)
            : 0u;
        if (found == 0u) {
            ew_w32(ewram, actorAddr + 0x64u, (u32)dir ^ 2u);
        } else {
            u8 curC = ew_r8(ewram, actorAddr + 0x12u);
            u8 curR = ew_r8(ewram, actorAddr + 0x13u);
            u32 newDir;
            if (pc != curC) {
                newDir = ((s32)pc < (s32)curC) ? 2u : 3u;
            } else {
                newDir = ((s32)pr < (s32)curR) ? 0u : 1u;
            }
            ew_w32(ewram, actorAddr + 0x64u, newDir);
        }
    }
}

/* RS 0x080BE47C / BM 0x080BE488 — Lark_Decision. */
void RomGbaLarkDecision(u8 *ewram, u32 actorAddr, u32 listBaseAddr,
                        const struct RomGbaVirusC31dCbs *cbs) {
    if (ew_r32(ewram, actorAddr + 0x60u) == 1u) {
        ew_w32(ewram, actorAddr + 0x60u, 0u);
    }
    if ((s32)ew_r8(ewram, actorAddr + 0x89u) < (s32)ew_r8(ewram, actorAddr + 0x88u) ||
        ew_r8(ewram, actorAddr + 0x13u) == 2u) {
        RomGbaLarkTryMove(ewram, actorAddr, cbs);
        return;
    }
    if (RomGbaLarkCheckHeldChip(ewram, actorAddr, cbs) != 0u) return;
    {
        u32 sibs[4] = { 0u, 0u, 0u, 0u };
        u32 cnt = RomGbaVirusFindByNameRange(ewram, listBaseAddr, 0x55u, 0x5Au, sibs);
        u32 i;
        for (i = 0u; i < cnt; i++) {
            if (ew_ok(sibs[i] + 0x60u, 4u, 4u) && ew_r32(ewram, sibs[i] + 0x60u) != 0u) {
                RomGbaLarkTryMove(ewram, actorAddr, cbs);
                return;
            }
        }
    }
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    RomGbaLarkState8Attack(ewram, actorAddr, cbs);
}

/* RS 0x080BE6D4 / BM 0x080BE6E0 — Lark_State7Slide (subs 0x080BE6F0, 0x080BE788). */
void RomGbaLarkState7Slide(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    static const u32 kSpeed[6] = {
        0x00008000u, 0x0000999Au, 0x0000B333u, 0x0000CCCDu, 0x0000E666u, 0x00010000u
    };
    static const u8 kDurH[6] = { 0x50u, 0x43u, 0x39u, 0x32u, 0x2Cu, 0x28u };
    static const u8 kDurV[6] = { 0x30u, 0x28u, 0x22u, 0x1Eu, 0x1Au, 0x18u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u8 tc = ew_r8(ewram, actorAddr + 0x84u);
            u8 tr = ew_r8(ewram, actorAddr + 0x85u);
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            u32 spd = (tier < 6u) ? kSpeed[tier] : 0x00010000u;
            s32 dc = (s32)tc - (s32)ew_r8(ewram, actorAddr + 0x12u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, tc);
            ew_w8(ewram, actorAddr + 0x15u, tr);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, tc, tr);
            if (dc != 0) {
                ew_w32(ewram, actorAddr + 0x40u, (u32)(dc * (s32)spd));
                ew_w32(ewram, actorAddr + 0x44u, 0u);
                ew_w16(ewram, actorAddr + 0x20u, (tier < 6u) ? kDurH[tier] : 0x28u);
            } else {
                s32 dr = (s32)tr - (s32)ew_r8(ewram, actorAddr + 0x13u);
                ew_w32(ewram, actorAddr + 0x44u, (u32)(dr * (s32)spd));
                ew_w32(ewram, actorAddr + 0x40u, 0u);
                ew_w16(ewram, actorAddr + 0x20u, (tier < 6u) ? kDurV[tier] : 0x18u);
            }
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
            RomGbaLarkState7Slide(ewram, actorAddr, cbs);
        } else {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        u16 t;
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
        if (cbs && cbs->update_panel_from_pos) cbs->update_panel_from_pos(cbs->ctx, actorAddr);
        if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u);
            u8 r = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080BE7D6 / BM 0x080BE7E2 — Lark_State8Attack (subs 0x080BE7F4, 0x080BE808, 0x080BE872). */
void RomGbaLarkState8Attack(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    static const u8 kDmg[6] = { 0x14u, 0x32u, 0x50u, 0x78u, 0xA0u, 0xC8u };
    static const u8 kParam[6] = { 0u, 0u, 1u, 1u, 2u, 2u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 1u);
        ew_w32(ewram, actorAddr + 0x60u, 1u);
        ew_w16(ewram, actorAddr + 0x20u, 0u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) + 1u);
        u32 af;
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 6u) {
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            u32 dmgWord = (0x1Eu << 16) | ((tier < 6u) ? kDmg[tier] : 0u);
            u32 param = (tier < 6u) ? kParam[tier] : 0u;
            u8 col = (u8)(ew_r8(ewram, actorAddr + 0x12u) - 1u);
            u8 row = ew_r8(ewram, actorAddr + 0x13u);
            if (cbs && cbs->spawn_atk) {
                cbs->spawn_atk(cbs->ctx, 0x080D4ADAu, actorAddr, col, row, dmgWord, param, actorAddr + 0x60u);
            }
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
        }
        af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
        if ((af & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 0x89u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Fu);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080BE888 / BM 0x080BE894 — Walla_TypeRoutine (T1 = 0x25, enemies 0x67..0x6C). */
u32 RomGbaWallaTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    static const u32 kJump[3] = { 0x080BE8ACu, 0x080BE8FEu, 0x0801052Cu };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BE8FE / BM 0x080BE90A — Walla_Update. */
void RomGbaWallaUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, 0x080BE914u);
    if (cbs && cbs->post_update) cbs->post_update(cbs->ctx, actorAddr);
}

/* RS 0x080BE9D2 / BM 0x080BE9DE — Walla_ResetHeldChip (leaf). */
void RomGbaWallaResetHeldChip(u8 *ewram, u32 actorAddr) {
    ew_w16(ewram, actorAddr + 0x2Au, 0xFFFFu);
    ew_w8(ewram, actorAddr + 0x80u, 0u);
    ew_w16(ewram, actorAddr + 0x82u, 0u);
    ew_w8(ewram, actorAddr + 9u, 6u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* RS 0x080BE9EE / BM 0x080BE9FA — Walla_CheckHeldChip. */
u32 RomGbaWallaCheckHeldChip(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    u16 held;
    u32 chipId;
    if (cbs && cbs->is_time_stopped && cbs->is_time_stopped(cbs->ctx) != 0u) return 0u;
    if (cbs && cbs->side_can_use_chip &&
        cbs->side_can_use_chip(cbs->ctx, ew_r8(ewram, actorAddr + 0x16u)) == 0u) {
        return 0u;
    }
    held = ew_r16(ewram, actorAddr + 0x2Au);
    if (held == 0xFFFFu) return 0u;
    chipId = (u32)(held & 0x1FFu);
    if (chipId == 0x6Eu || chipId == 0x70u) {
        u16 heal = (chipId == 0x6Eu) ? 0x50u : 0x96u;
        u16 hp = ew_r16(ewram, actorAddr + 0x24u);
        u16 maxHp = ew_r16(ewram, actorAddr + 0x26u);
        u16 thresh = (u16)((maxHp >> 1) + (maxHp >> 2));
        if (hp > thresh) {
            ew_w16(ewram, actorAddr + 0x22u, 0u);
            return 0u;
        }
        {
            u16 cnt = (u16)(ew_r16(ewram, actorAddr + 0x22u) + 1u);
            ew_w16(ewram, actorAddr + 0x22u, cnt);
            if (cnt < 0x3Cu) return 0u;
        }
        if (cbs && cbs->heal_actor) cbs->heal_actor(cbs->ctx, actorAddr, heal);
        if (cbs && cbs->spawn_fx) cbs->spawn_fx(cbs->ctx, actorAddr, 7u);
        if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x9Au);
        if (cbs && cbs->show_chip_name) cbs->show_chip_name(cbs->ctx, actorAddr, chipId);
        ew_w16(ewram, actorAddr + 0x2Au, 0xFFFFu);
        return 1u;
    }
    {
        s32 elapsed = (cbs && cbs->battle_timer) ? cbs->battle_timer(cbs->ctx) : 0;
        if (elapsed < 0x12C) return 0u;
        if (chipId == 0x81u) {
            ew_w8(ewram, actorAddr + 0x80u, 8u);
            ew_w16(ewram, actorAddr + 0x82u, 0u);
            return 1u;
        }
        if (elapsed < 0x1E0) return 0u;
        if (chipId == 0x7Bu) {
            ew_w8(ewram, actorAddr + 0x80u, 4u);
            ew_w16(ewram, actorAddr + 0x82u, 0u);
            return 1u;
        }
    }
    return 0u;
}

/* RS 0x080BE970 / BM 0x080BE97C — Walla_Decision. */
void RomGbaWallaDecision(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    u32 st;
    u8 pRow;
    if (RomGbaWallaCheckHeldChip(ewram, actorAddr, cbs) == 1u) return;
    st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    if ((st & 0x0000A000u) != 0u) return;
    pRow = (cbs && cbs->enemy_player_row) ? cbs->enemy_player_row(cbs->ctx, actorAddr) : 0xFFu;
    if (pRow == ew_r8(ewram, actorAddr + 0x13u)) {
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BEAB8 / BM 0x080BEAC4 — Walla_State7Attack (subs 0x080BEAD4, 0x080BEB46). */
void RomGbaWallaState7Attack(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs) {
    static const u8 kDmg[6] = { 0x14u, 0x32u, 0x50u, 0x78u, 0xA0u, 0xC8u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            ew_w16(ewram, actorAddr + 0x20u, 0u);
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xB7u);
        } else {
            u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) + 1u);
            u32 af;
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 5u && cbs && cbs->set_counter_window) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            }
            af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((af & 0x80u) != 0u) {
                u8 tier = ew_r8(ewram, actorAddr + 4u);
                u32 dmgWord = (0x1Eu << 16) | ((tier < 6u) ? kDmg[tier] : 0u);
                u8 col = ew_r8(ewram, actorAddr + 0x12u);
                u8 row = ew_r8(ewram, actorAddr + 0x13u);
                if (cbs && cbs->spawn_atk) {
                    cbs->spawn_atk(cbs->ctx, 0x080D4D06u, actorAddr, col, row, dmgWord, (u32)tier, 0u);
                    cbs->spawn_atk(cbs->ctx, 0x080D4D06u, actorAddr, col, row, dmgWord, (u32)tier + 0x100u, 0u);
                }
                ew_w16(ewram, actorAddr + 0x20u, 0x8Cu);
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
            }
        }
    } else if (sub == 4u) {
        s32 cur = (s32)ew_r16(ewram, actorAddr + 0x20u);
        s32 next;
        if (cur == 0x50) {
            ew_w8(ewram, actorAddr + 0x10u, 2u);
        }
        next = cur - 1;
        ew_w16(ewram, actorAddr + 0x20u, (u16)next);
        if (next < 0) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}


/* ============================================================================
 * cprep31e — Gaia (0x080BB158), Kilby (0x080BC3FC), Weather (0x080BCA20)
 * All addresses RS; BM = RS + 0x0C.
 * Reuses RomGbaVirusFindByNameRange (0x080B6568) in this file.
 * ============================================================================ */

static u8 v31e_rom_u8(const u8 *rom, u32 romSize, u32 romAddr, u32 idx,
                      const u8 *fallback, u32 fbLen) {
    u32 off = (romAddr - 0x08000000u) + idx;
    if (rom && off < romSize) return rom[off];
    return (idx < fbLen) ? fallback[idx] : 0u;
}

/* --- Gaia (T1 = 0x1B, enemies 0x13..0x18, RS 0x080BB158..0x080BB62A) --- */

/* RS 0x080BB158 / BM 0x080BB164 — Gaia_TypeRoutine. */
u32 RomGbaGaiaTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs) {
    static const u32 kJump[3] = { 0x080BB17Cu, 0x080BB1D6u, 0x0801052Cu };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BB1D6 / BM 0x080BB1E2 — Gaia_Update. */
void RomGbaGaiaUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, 0x080BB1ECu);
    if (cbs && cbs->post_update) cbs->post_update(cbs->ctx, actorAddr);
}

/* RS 0x080BB210 / BM 0x080BB21C — Gaia_State2Death. */
void RomGbaGaiaState2Death(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        u32 child = ew_r32(ewram, actorAddr + 0x64u);
        if (child != 0u && cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x080DCD84u, child);
    }
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x0801014Cu, actorAddr);
}

/* RS 0x080BB2DA / BM 0x080BB2E6 — Gaia_ResetHeldChip (leaf). */
void RomGbaGaiaResetHeldChip(u8 *ewram, u32 actorAddr) {
    ew_w16(ewram, actorAddr + 0x2Au, 0xFFFFu);
    ew_w8(ewram, actorAddr + 0x80u, 0u);
    ew_w16(ewram, actorAddr + 0x82u, 0u);
    ew_w8(ewram, actorAddr + 9u, 7u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* RS 0x080BB35C / BM 0x080BB368 — Gaia_CheckHeldChip. */
u32 RomGbaGaiaCheckHeldChip(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs) {
    u16 held;
    u32 chipId;
    s32 elapsed;
    if (cbs && cbs->is_time_stopped && cbs->is_time_stopped(cbs->ctx) != 0u) return 0u;
    if (cbs && cbs->side_can_use_chip &&
        cbs->side_can_use_chip(cbs->ctx, ew_r8(ewram, actorAddr + 0x16u)) == 0u) return 0u;
    held = ew_r16(ewram, actorAddr + 0x2Au);
    if (held == 0xFFFFu) return 0u;
    elapsed = (cbs && cbs->battle_timer) ? cbs->battle_timer(cbs->ctx) : 0;
    if (elapsed < 0x12C) return 0u;
    chipId = (u32)(held & 0x1FFu);
    if (chipId == 0x78u) {
        ew_w8(ewram, actorAddr + 0x80u, 8u);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
        return 1u;
    }
    if (elapsed < 0x1E0) return 0u;
    if (chipId == 0x75u) {
        ew_w8(ewram, actorAddr + 0x80u, 4u);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
        return 1u;
    }
    if (chipId == 0x7Bu) {
        ew_w8(ewram, actorAddr + 0x80u, 0x0Cu);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
        return 1u;
    }
    if (chipId == 0x61u) {
        ew_w8(ewram, actorAddr + 0x80u, 0x10u);
        ew_w16(ewram, actorAddr + 0x82u, 0u);
        return 1u;
    }
    return 0u;
}

/* RS 0x080BB27C / BM 0x080BB288 — Gaia_Decision. */
void RomGbaGaiaDecision(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                        const struct RomGbaVirusC31eCbs *cbs) {
    u32 sibs[4] = { 0u, 0u, 0u, 0u };
    u32 cnt, i;
    if (ew_r8(ewram, actorAddr + 0x89u) < 4u) {
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return;
    }
    if (RomGbaGaiaCheckHeldChip(ewram, actorAddr, cbs) != 0u) return;
    cnt = RomGbaVirusFindByNameRange(ewram, battleStateAddr, 0x13u, 0x18u, sibs);
    for (i = 0u; i < cnt; i++) {
        if (ew_ok(sibs[i] + 9u, 1u, 1u) && ew_r8(ewram, sibs[i] + 9u) == 8u) {
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
    }
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    ew_w8(ewram, actorAddr + 0x89u, 0u);
}

/* RS 0x080BB3E0 / BM 0x080BB3EC — Gaia_State7Wait. */
void RomGbaGaiaState7Wait(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                          const struct RomGbaVirusC31eCbs *cbs) {
    static const u8 kWait[6] = { 0x32u, 0x32u, 0x28u, 0x28u, 0x1Eu, 0x1Eu };
    s32 t;
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        ew_w8(ewram, actorAddr + 0x89u, (u8)(ew_r8(ewram, actorAddr + 0x89u) + 1u));
        ew_w16(ewram, actorAddr + 0x20u,
               v31e_rom_u8(rom, romSize, 0x080BB424u, ew_r8(ewram, actorAddr + 4u), kWait, 6u));
        if (ew_r8(ewram, actorAddr + 0x10u) != 1u) {
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u);
        }
    }
    t = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BB42A / BM 0x080BB436 — Gaia_State8Attack (subs 0x080BB44C..0x080BB5A8). */
void RomGbaGaiaState8Attack(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                            const struct RomGbaVirusC31eCbs *cbs) {
    static const u8 kDmg[6] = { 0x14u, 0x28u, 0x46u, 0x64u, 0x96u, 0xC8u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        s32 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        }
        ew_w8(ewram, actorAddr + 0x10u, (u8)((ew_r16(ewram, actorAddr + 0x20u) >> 1) & 1u));
        if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 1u);
        t = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        }
    } else if (sub == 4u) {
        s32 cur = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u);
        s32 next;
        if (cur == 8 && cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Eu);
        next = cur - 1;
        ew_w16(ewram, actorAddr + 0x20u, (u16)next);
        if (next < 0) {
            ew_w8(ewram, actorAddr + 0x10u, 2u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x0122u);
            ew_w16(ewram, actorAddr + 0x20u, 0x5Au);
            ew_w16(ewram, actorAddr + 0x22u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 d = ew_r16(ewram, actorAddr + 0x22u);
        u8 tier = ew_r8(ewram, actorAddr + 4u);
        u32 dmgWord = (0x32u << 16) | v31e_rom_u8(rom, romSize, 0x080BB594u, tier, kDmg, 6u);
        if (d != 0u) {
            d = (u16)(d - 1u);
            ew_w16(ewram, actorAddr + 0x22u, d);
            if (d != 0u) return;
            ew_w32(ewram, actorAddr + 0x64u, 0u);
            if (cbs && cbs->spawn_atk) {
                cbs->spawn_atk(cbs->ctx, 0x080DCD3Au, actorAddr, 0u, 0u, dmgWord, 0x1505FF01u, actorAddr + 0x64u);
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xA2u);
        }
        if (ew_r32(ewram, actorAddr + 0x60u) != 0u) {
            u16 cur = ew_r16(ewram, actorAddr + 0x20u);
            if (cur == 0x3Cu && cbs && cbs->spawn_atk) {
                u32 st = cbs->get_status ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
                u32 fn = ((st & 0x0000A000u) != 0u) ? 0x080D0740u : 0x080D06BEu;
                cbs->spawn_atk(cbs->ctx, fn, actorAddr, ew_r8(ewram, actorAddr + 0x12u),
                               ew_r8(ewram, actorAddr + 0x13u), dmgWord, 0u, 0u);
            }
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
            ew_w16(ewram, actorAddr + 0x20u, (u16)t);
            if (t < 0) {
                ew_w8(ewram, actorAddr + 0x10u, 3u);
                ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
            }
        }
    } else if (sub == 0x0Cu) {
        u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
        if ((af & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* --- Kilby (T1 = 0x1E, enemies 0x43..0x48, RS 0x080BC3FC..0x080BCA1E) --- */

/* RS 0x080BC3FC / BM 0x080BC408 — BN4_KILBY_TYPE. */
u32 RomGbaKilbyTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs) {
    static const u32 kJump[3] = { 0x080BC420u, 0x080BC478u, 0x0801052Cu };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BC478 / BM 0x080BC484 — Kilby_Update. */
void RomGbaKilbyUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, 0x080BC490u);
    if (cbs && cbs->post_update) cbs->post_update(cbs->ctx, actorAddr);
}

/* RS 0x080BC594 / BM 0x080BC5A0 — Kilby_RollMoveCount. */
void RomGbaKilbyRollMoveCount(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                              const struct RomGbaVirusC31eCbs *cbs) {
    static const u8 kBase[6] = { 3u, 3u, 3u, 3u, 2u, 2u };
    u8 tier = ew_r8(ewram, actorAddr + 4u);
    u32 mod = (tier > 1u) ? 1u : 2u;
    u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) % mod) : 0u;
    u8 base = v31e_rom_u8(rom, romSize, 0x080BC5B8u, tier, kBase, 6u);
    ew_w8(ewram, actorAddr + 0x88u, (u8)(base + rng));
}

/* RS 0x080BC4FC / BM 0x080BC508 — Kilby_Decision. */
void RomGbaKilbyDecision(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                         const struct RomGbaVirusC31eCbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x89u) >= ew_r8(ewram, actorAddr + 0x88u)) {
        u32 sibs[4] = { 0u, 0u, 0u, 0u };
        u32 cnt = RomGbaVirusFindByNameRange(ewram, battleStateAddr, 0x43u, 0x48u, sibs);
        u32 busy = 0u, i;
        for (i = 0u; i < cnt; i++) {
            if (ew_ok(sibs[i] + 9u, 1u, 1u) && ew_r8(ewram, sibs[i] + 9u) == 9u) {
                busy = 1u; break;
            }
        }
        if (busy == 0u) {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            if ((st & 0x4000u) == 0u) {
                ew_w8(ewram, actorAddr + 9u, 9u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
            return;
        }
    }
    ew_w8(ewram, actorAddr + 0x89u, (u8)(ew_r8(ewram, actorAddr + 0x89u) + 1u));
    ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
    ew_w8(ewram, actorAddr + 9u, 7u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* RS 0x080BC63C / BM 0x080BC648 — Kilby_DecelStep (pure leaf). */
void RomGbaKilbyDecelStep(u8 *ewram, u32 actorAddr) {
    static const u32 kDecX[6] = { 0x2866u, 0x2866u, 0x3F00u, 0x3F00u, 0x5A9Eu, 0xA49Au };
    static const u32 kDecY[6] = { 0x180Au, 0x180Au, 0x2599u, 0x2599u, 0x365Fu, 0x62C3u };
    u8 tier = ew_r8(ewram, actorAddr + 4u);
    s32 vx = (s32)ew_r32(ewram, actorAddr + 0x40u);
    s32 vy = (s32)ew_r32(ewram, actorAddr + 0x44u);
    if (vx != 0) {
        u32 d = (tier < 6u) ? kDecX[tier] : 0xA49Au;
        vx = (vx < 0) ? (vx + (s32)d) : (vx - (s32)d);
        ew_w32(ewram, actorAddr + 0x40u, (u32)vx);
    }
    if (vy != 0) {
        u32 d = (tier < 6u) ? kDecY[tier] : 0x62C3u;
        vy = (vy < 0) ? (vy + (s32)d) : (vy - (s32)d);
        ew_w32(ewram, actorAddr + 0x44u, (u32)vy);
    }
}

/* RS 0x080BC6AC / BM 0x080BC6B8 — Kilby_State7Wait (pure leaf). */
void RomGbaKilbyState7Wait(u8 *ewram, u32 actorAddr) {
    s32 t = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BC6C0 / BM 0x080BC6CC — Kilby_State8Slide. */
void RomGbaKilbyState8Slide(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                            const struct RomGbaVirusC31eCbs *cbs) {
    static const u32 kSpdX[6] = { 0x38000u, 0x38000u, 0x46000u, 0x46000u, 0x54000u, 0x70000u };
    static const u32 kSpdY[6] = { 0x2199Au, 0x2199Au, 0x2A000u, 0x2A000u, 0x32666u, 0x43333u };
    static const u8 kDur[6]   = { 0x14u, 0x14u, 0x10u, 0x10u, 0x0Du, 0x0Au };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u8 tc = ew_r8(ewram, actorAddr + 0x84u), tr = ew_r8(ewram, actorAddr + 0x85u);
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, tc);
            ew_w8(ewram, actorAddr + 0x15u, tr);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, tc, tr);
            ew_w16(ewram, actorAddr + 0x20u, v31e_rom_u8(rom, romSize, 0x080BC778u, tier, kDur, 6u));
            ew_w32(ewram, actorAddr + 0x60u, ew_r8(ewram, actorAddr + 0x12u));
            ew_w32(ewram, actorAddr + 0x40u, (u32)(((s32)tc - (s32)ew_r8(ewram, actorAddr + 0x12u)) * (s32)((tier < 6u) ? kSpdX[tier] : 0x70000u)));
            ew_w32(ewram, actorAddr + 0x64u, ew_r8(ewram, actorAddr + 0x13u));
            ew_w32(ewram, actorAddr + 0x44u, (u32)(((s32)tr - (s32)ew_r8(ewram, actorAddr + 0x13u)) * (s32)((tier < 6u) ? kSpdY[tier] : 0x43333u)));
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
            RomGbaKilbyState8Slide(ewram, actorAddr, rom, romSize, cbs);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        u16 t;
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
        RomGbaKilbyDecelStep(ewram, actorAddr);
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080BC7E0 / BM 0x080BC7EC — Kilby_State9Attack. */
void RomGbaKilbyState9Attack(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                             const struct RomGbaVirusC31eCbs *cbs) {
    static const u8 kCharge[6] = { 0x21u, 0x1Du, 0x1Du, 0x19u, 0x19u, 0x13u };
    static const u8 kDmg[6]    = { 0x1Eu, 0x32u, 0x46u, 0x64u, 0x96u, 0xC8u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x84u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x85u));
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            ew_w16(ewram, actorAddr + 0x20u,
                   v31e_rom_u8(rom, romSize, 0x080BC8E0u, ew_r8(ewram, actorAddr + 4u), kCharge, 6u));
            ew_w16(ewram, actorAddr + 0x22u, 5u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 2u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xCDu);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Fu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        u16 next;
        if ((cur == 0x1Bu || cur == 0x19u) && cbs && cbs->spawn_atk) {
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            u32 dmgWord = (0x1Eu << 16) | v31e_rom_u8(rom, romSize, 0x080BC97Cu, tier, kDmg, 6u);
            u8 rOff = (cur == 0x1Bu) ? 1u : 2u;
            cbs->spawn_atk(cbs->ctx, 0x080CD7E2u, actorAddr, ew_r8(ewram, actorAddr + 0x12u),
                           (u8)(ew_r8(ewram, actorAddr + 0x13u) + rOff), dmgWord, 0x04050401u, 0x14u);
        }
        next = (u16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, next);
        if (next == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Fu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    }
}

/* --- Weather (T1 = 0x1F, enemies 0x49..0x4E, RS 0x080BCA20..0x080BD094) --- */

/* RS 0x080BCA20 / BM 0x080BCA2C — Weather_TypeRoutine. */
u32 RomGbaWeatherTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs) {
    static const u32 kJump[3] = { 0x080BCA44u, 0x080BCAA4u, 0x0801052Cu };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BCAA4 / BM 0x080BCAB0 — Weather_Update. */
void RomGbaWeatherUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, 0x080BCB0Cu);
    if (cbs && cbs->post_update) cbs->post_update(cbs->ctx, actorAddr);
}

/* RS 0x080BCBA6 / BM 0x080BCBB2 — Weather_Decision. */
void RomGbaWeatherDecision(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                           const struct RomGbaVirusC31eCbs *cbs) {
    if (ew_r32(ewram, actorAddr + 0x60u) != 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 6u);
        ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        ew_w8(ewram, actorAddr + 9u, 0x0Cu);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return;
    }
    {
        u8 cnt = (u8)(ew_r8(ewram, actorAddr + 0x89u) + 1u);
        ew_w8(ewram, actorAddr + 0x89u, cnt);
        if (cnt >= 3u) {
            u32 sibs[4] = { 0u, 0u, 0u, 0u };
            u32 n = RomGbaVirusFindByNameRange(ewram, battleStateAddr, 0x49u, 0x4Eu, sibs);
            u32 busy = 0u, i;
            for (i = 0u; i < n; i++) {
                u8 st = ew_r8(ewram, sibs[i] + 9u);
                if (st == 9u || st == 0x0Bu || ew_r8(ewram, sibs[i] + 0x81u) == 8u) {
                    busy = 1u; break;
                }
            }
            if (busy == 0u) {
                ew_w8(ewram, actorAddr + 0x81u, 8u);
                ew_w8(ewram, actorAddr + 0x89u, 0u);
            }
        }
    }
    ew_w8(ewram, actorAddr + 0x84u, ew_r8(ewram, actorAddr + 0x12u));
    ew_w8(ewram, actorAddr + 0x85u, ew_r8(ewram, actorAddr + 0x13u));
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    RomGbaWeatherState8Descend(ewram, actorAddr, NULL, 0u, cbs);
}

/* RS 0x080BCD1A / BM 0x080BCD26 — Weather_State7Ascend. */
void RomGbaWeatherState7Ascend(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs) {
    s32 cur = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u);
    s32 next;
    if (cur > 5) {
        u32 vz = ew_r32(ewram, actorAddr + 0x48u);
        ew_w32(ewram, actorAddr + 0x3Cu, ew_r32(ewram, actorAddr + 0x3Cu) + vz);
        ew_w32(ewram, actorAddr + 0x48u, vz + 0x00008000u);
    } else if (cur == 5) {
        ew_w32(ewram, actorAddr + 0x3Cu, 0x00B40000u);
        if (ew_r32(ewram, actorAddr + 0x60u) != 0u) {
            ew_w32(ewram, actorAddr + 0x60u, 0u);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x14u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x15u));
        }
    }
    next = cur - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)next);
    if (next < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BCE00 / BM 0x080BCE0C — Weather_State8Descend. */
void RomGbaWeatherState8Descend(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                const struct RomGbaVirusC31eCbs *cbs) {
    static const u8 kHover[6] = { 0x3Cu, 0x36u, 0x30u, 0x2Au, 0x26u, 0x20u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->unreserve_panel) {
            cbs->unreserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
        }
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x84u), r = ew_r8(ewram, actorAddr + 0x85u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            ew_w32(ewram, actorAddr + 0x48u, 0x00010000u);
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        } else {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        u16 d = ew_r16(ewram, actorAddr + 0x20u);
        if (d != 0u) {
            ew_w16(ewram, actorAddr + 0x20u, (u16)(d - 1u));
        } else {
            s32 z = (s32)ew_r32(ewram, actorAddr + 0x3Cu) - (s32)ew_r32(ewram, actorAddr + 0x48u);
            if (z <= 0x00100000) z = 0x00100000;
            ew_w32(ewram, actorAddr + 0x3Cu, (u32)z);
            if (z == 0x00100000) {
                if (ew_r32(ewram, actorAddr + 0x60u) == 0u) {
                    if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                    if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
                }
                ew_w8(ewram, actorAddr + 0x10u, 2u);
                ew_w16(ewram, actorAddr + 0x20u,
                       v31e_rom_u8(rom, romSize, 0x080BCEE8u, ew_r8(ewram, actorAddr + 4u), kHover, 6u));
                ew_w8(ewram, actorAddr + 9u, 0x0Au);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            } else {
                ew_w32(ewram, actorAddr + 0x48u, ew_r32(ewram, actorAddr + 0x48u) + 0x00010000u);
            }
        }
    }
}

/* RS 0x080BCF60 / BM 0x080BCF6C — Weather_State9Attack. */
void RomGbaWeatherState9Attack(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                               const struct RomGbaVirusC31eCbs *cbs) {
    static const u8 kDmg[6] = { 0x14u, 0x28u, 0x50u, 0x78u, 0xA0u, 0xC8u };
    static const u8 kKinds[6][5] = {
        { 5, 5, 6, 0xFF, 0xFF },
        { 4, 5, 6, 0xFF, 0xFF },
        { 5, 5, 7, 0xFF, 0xFF },
        { 7, 7, 6, 0xFF, 0xFF },
        { 6, 4, 5, 7,    0xFF },
        { 6, 4, 5, 7,    0xFF }
    };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        ew_w8(ewram, actorAddr + 0x10u, 4u);
        ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        s32 next = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
        ew_w16(ewram, actorAddr + 0x20u, (u16)next);
        if (next < 0) {
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            u32 dmgWord = (0x1Eu << 16) | v31e_rom_u8(rom, romSize, 0x080BD034u, tier, kDmg, 6u);
            u8 idx = ew_r8(ewram, actorAddr + 0x88u);
            u8 kind;
            if (tier >= 6u) tier = 5u;
            if (idx >= 4u || kKinds[tier][idx] == 0xFFu) idx = 0u;
            kind = kKinds[tier][idx];
            ew_w8(ewram, actorAddr + 0x88u, (u8)(idx + 1u));
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            if (cbs && cbs->spawn_atk) {
                s32 dir = cbs->facing_dir ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
                cbs->spawn_atk(cbs->ctx, 0x080D3B42u, actorAddr,
                               (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir),
                               ew_r8(ewram, actorAddr + 0x13u), dmgWord, kind, 0u);
            }
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            ew_w16(ewram, actorAddr + 0x20u, 0x37u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    }
}

/* =========================================================================
 * cprep31f: Virus ranks 13-15 (MagTect, Elemperor, CirKill)
 *   - MagTect:   T1=0x26, IDs 0x31..0x36, RS 0x080BEB68..0x080BF0DF (BM +0x0C)
 *   - Elemperor: T1=0x2E, IDs 0x6D..0x72, RS 0x080C2790..0x080C2A9B (BM +0x0C)
 *   - CirKill:   T1=0x20, IDs 0x5B..0x60, RS 0x080BD094..0x080BD4AF (BM +0x0C)
 * ========================================================================= */

#define V31F_BM(rs, is_bm) ((rs) + ((is_bm) ? 0x0Cu : 0u))

static u8 v31f_tier6(const u8 *ewram, u32 actorAddr) {
    u8 t = ew_r8(ewram, actorAddr + 4u);
    return (t < 6u) ? t : 5u;
}

/* --- MagTect (T1=0x26, RS 0x080BEB68..0x080BF0DF, BM +0x0C) --- */

/* dat_080BEE64 (BM 0x080BEE70): post-slide wait frames per tier */
static const u8 kMagTectSlideWait[6] = { 30u, 26u, 22u, 18u, 14u, 10u };
/* dat_080BEFE4 (BM 0x080BEFF0): magnet shock damage per tier */
static const u8 kMagTectDmg[6] = { 30u, 50u, 80u, 120u, 160u, 200u };
/* dat_080BF0B0 (BM 0x080BF0BC): 16 (dx, dz) shake offsets */
static const s8 kMagTectShakeTbl[32] = {
    1, 0, 0, 1, -1, 0, 0, -1,
    0, 0, 1, 1, 1, -1, -1, 1,
    -1, -1, 0, 0, 1, 0, 0, 1,
    0, 0, -1, 0, 0, -1, 0, 0
};

/* RS 0x080BEB68, BM 0x080BEB74: BN4_MAGTECT_TYPE */
u32 RomGbaMagTectTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                             const struct RomGbaVirusC31fCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = V31F_BM(0x080BEB8Cu, isBlueMoon);
    if (idx == 4u) target = V31F_BM(0x080BEBE6u, isBlueMoon);
    else if (idx == 8u) target = 0x0801052Cu;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BEB8C, BM 0x080BEB98: magtect_type_routine_jump_table_0x080beb80 (Init) */
void RomGbaMagTectInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                       const struct RomGbaVirusC31fCbs *cbs) {
    u32 ok = 1u;
    if (cbs && cbs->sprite_init) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 4u, 9u, ew_r8(ewram, actorAddr + 4u));
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (ok == 0u) {
        if (cbs && cbs->delete_obj) cbs->delete_obj(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->coll_init) cbs->coll_init(cbs->ctx, actorAddr, 0x10u, 2u, 3u);
    if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x30u);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaMagTectUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080BF064, BM 0x080BF070: BN4_MAGTECT_SHAKE */
void RomGbaMagTectShake(u8 *ewram, u32 actorAddr,
                        const struct RomGbaVirusC31fCbs *cbs) {
    u32 r, idx;
    s32 dx, dz, prevX, prevZ;
    if (cbs && cbs->time_stop && cbs->time_stop(cbs->ctx) != 0u) return;
    if (cbs && cbs->can_move_third && cbs->can_move_third(cbs->ctx, actorAddr) == 0u) return;
    if ((ew_r16(ewram, actorAddr + 0x20u) & 3u) != 0u) return;
    r = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 0u;
    idx = r << 1;
    dx = (s32)kMagTectShakeTbl[idx];
    prevX = (s32)ew_r32(ewram, actorAddr + 0x64u);
    ew_w32(ewram, actorAddr + 0x64u, (u32)dx);
    ew_w16(ewram, actorAddr + 0x36u, (u16)((s32)ew_r16(ewram, actorAddr + 0x36u) + (dx - prevX)));
    dz = (s32)kMagTectShakeTbl[idx + 1u];
    prevZ = (s32)ew_r32(ewram, actorAddr + 0x68u);
    ew_w32(ewram, actorAddr + 0x68u, (u32)dz);
    ew_w16(ewram, actorAddr + 0x3Eu, (u16)((s32)ew_r16(ewram, actorAddr + 0x3Eu) + (dz - prevZ)));
}

/* RS 0x080BEBE6, BM 0x080BEBF2: magtect_moved_third.update */
void RomGbaMagTectUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                         const struct RomGbaVirusC31fCbs *cbs) {
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, V31F_BM(0x080BEC00u, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
    RomGbaMagTectShake(ewram, actorAddr, cbs);
}

/* RS 0x080BEC28 (0x080BEC5C..0x080BED2C), BM +0x0C: MagTect_Decision */
void RomGbaMagTectDecision(u8 *ewram, u32 actorAddr, u32 objListAddr,
                           const struct RomGbaVirusC31fCbs *cbs) {
    u32 ai = actorAddr + 0x80u;
    u32 tryAtk = 0u;
    if (ew_r8(ewram, ai + 9u) >= 8u) {
        u32 found[4];
        u32 n = RomGbaVirusFindByNameRange(ewram, objListAddr, 0x31u, 0x36u, found);
        u32 i, busy = 0u;
        for (i = 0u; i < n; i++) {
            if (ew_r8(ewram, found[i] + 9u) == 9u) { busy = 1u; break; }
        }
        if (busy == 0u) tryAtk = 1u;
    }
    if (tryAtk != 0u && cbs && cbs->pick_move_panel) {
        u8 pc = 0u, pr = 0u;
        if (cbs->pick_move_panel(cbs->ctx, 0x080BED2Cu, actorAddr, &pc, &pr) != 0u) {
            ew_w8(ewram, ai + 4u, pc);
            ew_w8(ewram, ai + 5u, pr);
            ew_w8(ewram, actorAddr + 9u, 9u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, ai + 9u, 0u);
            RomGbaMagTectState9MagnetAttack(ewram, actorAddr, cbs);
            return;
        }
    }
    /* sub_080BEC92: toggle vertical slide direction twice */
    {
        u32 k, ok = 0u;
        u8 col = ew_r8(ewram, actorAddr + 0x12u);
        u8 dstRow = ew_r8(ewram, actorAddr + 0x13u);
        for (k = 0u; k < 2u; k++) {
            u32 dirBit = ew_r32(ewram, actorAddr + 0x60u) ^ 1u;
            s32 dr = (s32)(dirBit << 1) - 1;
            u8 nr = (u8)((s32)ew_r8(ewram, actorAddr + 0x13u) + dr);
            ew_w32(ewram, actorAddr + 0x60u, dirBit);
            if (cbs && cbs->panel_check &&
                cbs->panel_check(cbs->ctx, actorAddr, col, nr, 0x20u, 0x0F880080u) != 0u) {
                dstRow = nr;
                ok = 1u;
                break;
            }
        }
        if (ok == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u));
        } else {
            u32 r = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 1u) : 0u;
            ew_w8(ewram, ai + 4u, col);
            ew_w8(ewram, ai + 5u, dstRow);
            ew_w8(ewram, actorAddr + 9u, 8u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            RomGbaMagTectState8Slide(ewram, actorAddr, cbs);
            ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u + r));
        }
    }
}

/* RS 0x080BED68, BM 0x080BED74: MagTect_State7_Wait */
void RomGbaMagTectState7Wait(u8 *ewram, u32 actorAddr,
                             const struct RomGbaVirusC31fCbs *cbs) {
    s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        ew_w32(ewram, actorAddr + 0x64u, 0u);
        ew_w32(ewram, actorAddr + 0x68u, 0u);
        if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
        ew_w16(ewram, actorAddr + 0x3Eu, 0u);
    }
}

/* RS 0x080BED84 (0x080BEDA0 / 0x080BEDE8), BM +0x0C: MagTect_State8_Slide */
void RomGbaMagTectState8Slide(u8 *ewram, u32 actorAddr,
                              const struct RomGbaVirusC31fCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u32 canMove = (cbs && cbs->can_move) ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (canMove == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        {
            u32 ai = actorAddr + 0x80u;
            u8 c = ew_r8(ewram, ai + 4u);
            u8 r = ew_r8(ewram, ai + 5u);
            s32 dr = (s32)r - (s32)ew_r8(ewram, actorAddr + 0x13u);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            ew_w32(ewram, actorAddr + 0x44u, (u32)(dr * 0x00054000));
            ew_w16(ewram, actorAddr + 0x20u, 8u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
            RomGbaMagTectState8Slide(ewram, actorAddr, cbs);
        }
    } else if (sub == 4u) {
        s32 vy = (s32)ew_r32(ewram, actorAddr + 0x44u);
        u16 t;
        ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + (u32)vy);
        if (vy != 0) {
            vy = (vy > 0) ? (vy - 0x00007B74) : (vy + 0x00007B74);
            ew_w32(ewram, actorAddr + 0x44u, (u32)vy);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            u16 wait = (u16)(((st & 0x0000A000u) ? 0x32u : 0u) + kMagTectSlideWait[v31f_tier6(ewram, actorAddr)]);
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x14u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x15u));
            if (cbs && cbs->unreserve_panel) {
                cbs->unreserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
            }
            ew_w32(ewram, actorAddr + 0x64u, 0u);
            ew_w32(ewram, actorAddr + 0x68u, 0u);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u, wait);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080BEE6A (0x080BEEB8..0x080BF04A), BM +0x0C: MagTect_State9_MagnetAttack */
void RomGbaMagTectState9MagnetAttack(u8 *ewram, u32 actorAddr,
                                     const struct RomGbaVirusC31fCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u32 canMove = (cbs && cbs->can_move) ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (canMove == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x12u));
        ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x13u));
        if (cbs && cbs->reserve_panel) {
            cbs->reserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u));
        }
        ew_w16(ewram, actorAddr + 0x20u, 3u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x84u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x85u));
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xF8u);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w16(ewram, actorAddr + 0x22u, 8u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t22 = (u16)(ew_r16(ewram, actorAddr + 0x22u) - 1u);
        u16 t20;
        ew_w16(ewram, actorAddr + 0x22u, t22);
        if (t22 == 0u) {
            if (cbs && cbs->spawn_atk) {
                cbs->spawn_atk(cbs->ctx, 0x080CD7E2u, actorAddr,
                               ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u),
                               0x0405FF08u, 0u, 4u);
            }
            ew_w16(ewram, actorAddr + 0x22u, 4u);
        }
        t20 = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t20);
        if (t20 == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 2u);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        u16 t;
        if (cur == 0x10u && cbs && cbs->spawn_atk) {
            s32 dir = cbs->facing_dir ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u32 dmg = 0x001E0000u + kMagTectDmg[v31f_tier6(ewram, actorAddr)];
            cbs->spawn_atk(cbs->ctx, 0x080CD7E2u, actorAddr,
                           (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir),
                           ew_r8(ewram, actorAddr + 0x13u), 0x04050301u, dmg, 3u);
            if (cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xB8u);
        }
        t = (u16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x14u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x15u));
            if (cbs && cbs->unreserve_panel) {
                cbs->unreserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
            }
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
        }
    } else if (sub == 0x14u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
    /* Trailing magnet hitbox on target panel [ai+4..5] */
    if (cbs && cbs->spawn_atk) {
        cbs->spawn_atk(cbs->ctx, 0x080CD7E2u, actorAddr,
                       ew_r8(ewram, actorAddr + 0x84u), ew_r8(ewram, actorAddr + 0x85u),
                       0x23000301u, 1u, 0u);
    }
}

/* --- Elemperor (T1=0x2E, RS 0x080C2790..0x080C2A9B, BM +0x0C) --- */

/* dat_080C2898 (BM 0x080C28A4): elemental panel heal interval frames per tier */
static const u8 kElemperorHealInt[6] = { 12u, 9u, 7u, 5u, 4u, 3u };
/* dat_080C2948 (BM 0x080C2954): panel flag bitmasks for 5 elemental panel types */
static const u16 kElemperorPanelMasks[5] = { 0x0400u, 0x0800u, 0x1000u, 0x0100u, 0x0200u };
/* dat_080C2A2C (BM 0x080C2A38): post-attack wait frames per tier */
static const u8 kElemperorWait[6] = { 80u, 70u, 60u, 50u, 40u, 30u };
/* dat_080C2A32 (BM 0x080C2A3E): attack damage per tier */
static const u8 kElemperorDmg[6] = { 30u, 60u, 90u, 120u, 160u, 200u };

/* RS 0x080C2790, BM 0x080C279C: Elemperor_TypeRoutine */
u32 RomGbaElemperorTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                               const struct RomGbaVirusC31fCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = V31F_BM(0x080C27B4u, isBlueMoon);
    if (idx == 4u) target = V31F_BM(0x080C2808u, isBlueMoon);
    else if (idx == 8u) target = 0x0801052Cu;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C27B4, BM 0x080C27C0: Elemperor_Init */
void RomGbaElemperorInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                         const struct RomGbaVirusC31fCbs *cbs) {
    u32 ok = 1u;
    if (cbs && cbs->sprite_init) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 4u, 0x13u, ew_r8(ewram, actorAddr + 4u));
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (ok == 0u) {
        if (cbs && cbs->delete_obj) cbs->delete_obj(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->coll_init) cbs->coll_init(cbs->ctx, actorAddr, 0x10u, 2u, 3u);
    if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x20u);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaElemperorUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080C286C, BM 0x080C2878: Elemperor_HealTick */
void RomGbaElemperorHealTick(u8 *ewram, u32 actorAddr,
                             const struct RomGbaVirusC31fCbs *cbs) {
    u32 coll = ew_r32(ewram, actorAddr + 0x54u);
    if (coll >= 0x02000000u && coll + 8u <= 0x02040000u) {
        ew_w8(ewram, coll + 6u, 0xFFu);
    }
    if (ew_r32(ewram, actorAddr + 0x60u) != 0u) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x22u) - 1u);
        ew_w16(ewram, actorAddr + 0x22u, (u16)t);
        if (t < 0) {
            if (cbs && cbs->heal_actor) cbs->heal_actor(cbs->ctx, actorAddr, 1u);
            ew_w16(ewram, actorAddr + 0x22u, kElemperorHealInt[v31f_tier6(ewram, actorAddr)]);
        }
    }
}

/* RS 0x080C2808, BM 0x080C2814: Elemperor_Update */
void RomGbaElemperorUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                           const struct RomGbaVirusC31fCbs *cbs) {
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (!cbs || !cbs->time_stop || cbs->time_stop(cbs->ctx) == 0u) {
        RomGbaElemperorHealTick(ewram, actorAddr, cbs);
    }
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, V31F_BM(0x080C2828u, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C2922, BM 0x080C292E: Elemperor_DetectPanelElem (returns 0..5) */
u32 RomGbaElemperorDetectPanelElem(u32 panelFlags) {
    u32 i;
    for (i = 5u; i >= 1u; i--) {
        if ((panelFlags & (u32)kElemperorPanelMasks[i - 1u]) != 0u) {
            return i;
        }
    }
    return 0u;
}

/* RS 0x080C289E (0x080C28D4 / 0x080C28E6), BM +0x0C: Elemperor_Decision */
void RomGbaElemperorDecision(u8 *ewram, u32 actorAddr, u32 objListAddr) {
    u32 ai = actorAddr + 0x80u;
    if (ew_r8(ewram, ai + 1u) == 0u) {
        ew_w8(ewram, ai + 1u, 4u);
        ew_w16(ewram, actorAddr + 0x20u, 0x5Au);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else {
        u32 found[4];
        u32 n = RomGbaVirusFindByNameRange(ewram, objListAddr, 0x6Du, 0x72u, found);
        u32 i, busy = 0u;
        for (i = 0u; i < n; i++) {
            if (ew_r8(ewram, found[i] + 9u) == 8u) { busy = 1u; break; }
        }
        if (busy == 0u) {
            ew_w8(ewram, actorAddr + 9u, 8u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C2952, BM 0x080C295E: Elemperor_State7_Wait */
void RomGbaElemperorState7Wait(u8 *ewram, u32 actorAddr, u32 curPanelFlags) {
    u32 elem = RomGbaElemperorDetectPanelElem(curPanelFlags);
    if (elem != ew_r32(ewram, actorAddr + 0x60u)) {
        ew_w32(ewram, actorAddr + 0x60u, elem);
        ew_w8(ewram, actorAddr + 9u, 9u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C297C (0x080C2998 / 0x080C29E4), BM +0x0C: Elemperor_State8_Attack */
void RomGbaElemperorState8Attack(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaVirusC31fCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u16 cur;
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            u8 pCol = 2u, pRow = 2u;
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            if (cbs && cbs->enemy_player_panel) {
                cbs->enemy_player_panel(cbs->ctx, actorAddr, &pCol, &pRow);
            }
            ew_w32(ewram, actorAddr + 0x64u, pCol);
            ew_w32(ewram, actorAddr + 0x68u, ew_r8(ewram, actorAddr + 0x13u));
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        }
        cur = ew_r16(ewram, actorAddr + 0x20u);
        if (cur == 0x14u && cbs && cbs->set_counter_window) {
            cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
        }
        t = (s16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            ew_w16(ewram, actorAddr + 0x20u, 0x23u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        }
    } else if (sub == 4u) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        u16 t;
        if (cur == 0x1Eu && cbs && cbs->spawn_atk) {
            u32 dmg = 0x001E0000u + kElemperorDmg[v31f_tier6(ewram, actorAddr)];
            cbs->spawn_atk(cbs->ctx, 0x080DC78Au, actorAddr,
                           ew_r32(ewram, actorAddr + 0x64u),
                           ew_r32(ewram, actorAddr + 0x68u),
                           ew_r32(ewram, actorAddr + 0x60u), dmg, 0u);
        }
        t = (u16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, kElemperorWait[v31f_tier6(ewram, actorAddr)]);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C2A38 (0x080C2A50), BM +0x0C: Elemperor_State9_FormChange */
void RomGbaElemperorState9FormChange(u8 *ewram, u32 actorAddr,
                                     const struct RomGbaVirusC31fCbs *cbs) {
    u32 aura = ew_r32(ewram, actorAddr + 0x6Cu);
    u32 elem = ew_r32(ewram, actorAddr + 0x60u);
    if (aura != 0u) {
        if (cbs && cbs->spawn_atk) cbs->spawn_atk(cbs->ctx, 0x080E770Cu, actorAddr, aura, 0u, 0u, 0u, 0u);
        ew_w32(ewram, actorAddr + 0x6Cu, 0u);
    }
    if (elem >= 1u && elem <= 6u) {
        if (cbs && cbs->spawn_atk) {
            u32 obj = cbs->spawn_atk(cbs->ctx, 0x080E76EAu, actorAddr, elem - 1u, actorAddr + 0x6Cu, 0u, 0u, 0u);
            ew_w32(ewram, actorAddr + 0x6Cu, obj);
        }
        if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xFCu);
        ew_w16(ewram, actorAddr + 0x22u, 1u);
    }
    ew_w8(ewram, actorAddr + 9u, 7u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* --- CirKill (T1=0x20, RS 0x080BD094..0x080BD4AF, BM +0x0C) --- */

/* dat_080BD214: CW / CCW patrol step pairs (2 x 4 x (dc, dr)) */
static const s8 kCirKillDir[16] = {
    0, 1, -1, 0, 0, -1, 1, 0,
    0, -1, -1, 0, 0, 1, 1, 0
};
/* dat_080BD2B4 / dat_080BD2D0 / dat_080BD2EC: slide velocities & step counts per tier */
static const u32 kCirKillVelX[6] = {
    0x00020000u, 0x00020000u, 0x00028000u, 0x00028000u, 0x00030000u, 0x00030000u
};
static const u32 kCirKillVelY[6] = {
    0x00013333u, 0x00013333u, 0x00018000u, 0x00018000u, 0x0001CCCDu, 0x0001CCCDu
};
static const u8 kCirKillSteps[6] = { 40u, 40u, 32u, 32u, 26u, 26u };
/* dat_080BD448: CirKill shot damage per tier */
static const u8 kCirKillDmg[6] = { 30u, 60u, 90u, 130u, 180u, 250u };

/* RS 0x080BD094, BM 0x080BD0A0: CirKill_TypeRoutine */
u32 RomGbaCirKillTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                             const struct RomGbaVirusC31fCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = V31F_BM(0x080BD0B8u, isBlueMoon);
    if (idx == 4u) target = V31F_BM(0x080BD10Cu, isBlueMoon);
    else if (idx == 8u) target = 0x0801052Cu;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BD0B8, BM 0x080BD0C4: CirKill_Init */
void RomGbaCirKillInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                       const struct RomGbaVirusC31fCbs *cbs) {
    u32 ok = 1u;
    if (cbs && cbs->sprite_init) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 4u, 0x10u, ew_r8(ewram, actorAddr + 4u));
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (ok == 0u) {
        if (cbs && cbs->delete_obj) cbs->delete_obj(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->coll_init) cbs->coll_init(cbs->ctx, actorAddr, 1u, 2u, 3u);
    if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x02000000u);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaCirKillUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080BD10C + 0x080BD12A, BM +0x0C: CirKill_Update */
void RomGbaCirKillUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                         const struct RomGbaVirusC31fCbs *cbs) {
    u32 i;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    for (i = 0u; i < 2u; i++) {
        u32 ptr = ew_r32(ewram, actorAddr + 0x64u + (i * 4u));
        if (ptr >= 0x02000000u && ptr < 0x02040000u && ew_r8(ewram, ptr) == 0u) {
            ew_w32(ewram, actorAddr + 0x64u + (i * 4u), 0u);
        }
    }
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, V31F_BM(0x080BD13Cu, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080BD476, BM 0x080BD482: CirKill_CountActiveShots */
u32 RomGbaCirKillCountActiveShots(const u8 *ewram, u32 objListAddr) {
    u32 found[4];
    u32 n = RomGbaVirusFindByNameRange(ewram, objListAddr, 0x5Bu, 0x60u, found);
    u32 i, cnt = 0u;
    for (i = 0u; i < n; i++) {
        if (ew_r32(ewram, found[i] + 0x64u) != 0u) cnt++;
        if (ew_r32(ewram, found[i] + 0x68u) != 0u) cnt++;
    }
    return cnt;
}

/* RS 0x080BD384 (0x080BD3A4 / 0x080BD44E / 0x080BD466), BM +0x0C: CirKill_ShootTick */
void RomGbaCirKillShootTick(u8 *ewram, u32 actorAddr, u32 objListAddr,
                            const struct RomGbaVirusC31fCbs *cbs) {
    u32 st60 = ew_r32(ewram, actorAddr + 0x60u);
    if (st60 == 0u) {
        u32 status = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        u8 pCol = 2u, pRow = 2u;
        if ((status & 0x0000A000u) != 0u) return;
        if (cbs && cbs->enemy_player_panel) cbs->enemy_player_panel(cbs->ctx, actorAddr, &pCol, &pRow);
        if (pRow != ew_r8(ewram, actorAddr + 0x13u)) return;
        if (RomGbaCirKillCountActiveShots(ewram, objListAddr) >= 2u) return;
        {
            u32 slotOff = (ew_r32(ewram, actorAddr + 0x64u) == 0u) ? 0x64u : 0x68u;
            u8 tier = v31f_tier6(ewram, actorAddr);
            u32 dmg = 0x001E0000u + kCirKillDmg[tier];
            u32 kind = 0x0Au + (u32)(tier >> 1);
            ew_w32(ewram, actorAddr + 0x6Cu, actorAddr + slotOff);
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            if (cbs && cbs->spawn_atk) {
                u32 obj = cbs->spawn_atk(cbs->ctx, 0x080CE80Eu, actorAddr,
                                         ew_r8(ewram, actorAddr + 0x12u),
                                         ew_r8(ewram, actorAddr + 0x13u), kind, dmg, 0u);
                ew_w32(ewram, actorAddr + slotOff, obj);
            }
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xF9u);
            ew_w32(ewram, actorAddr + 0x70u, 5u);
            ew_w32(ewram, actorAddr + 0x60u, 4u);
        }
    } else if (st60 == 4u) {
        u32 t = ew_r32(ewram, actorAddr + 0x70u) - 1u;
        ew_w32(ewram, actorAddr + 0x70u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w32(ewram, actorAddr + 0x70u, 0x32u);
            ew_w32(ewram, actorAddr + 0x60u, 8u);
        }
    } else if (st60 == 8u) {
        u32 t = ew_r32(ewram, actorAddr + 0x70u) - 1u;
        ew_w32(ewram, actorAddr + 0x70u, t);
        if (t == 0u) {
            ew_w32(ewram, actorAddr + 0x60u, 0u);
        }
    }
}

/* RS 0x080BD15C (0x080BD194), BM +0x0C: CirKill_Decision */
void RomGbaCirKillDecision(u8 *ewram, u32 actorAddr, u32 objListAddr,
                           const struct RomGbaVirusC31fCbs *cbs) {
    u32 ai = actorAddr + 0x80u;
    u32 idx = (((u32)(ew_r8(ewram, actorAddr + 4u) & 1u) << 2) + (u32)(ew_r8(ewram, ai + 9u) & 3u)) << 1;
    u8 nc = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + (s32)kCirKillDir[idx]);
    u8 nr = (u8)((s32)ew_r8(ewram, actorAddr + 0x13u) + (s32)kCirKillDir[idx + 1u]);
    u32 ok = (cbs && cbs->panel_check)
                 ? cbs->panel_check(cbs->ctx, actorAddr, nc, nr, 0x30u, 0x0B800000u) : 1u;
    if (ok == 0u) {
        ew_w8(ewram, ai + 9u, (u8)((ew_r8(ewram, ai + 9u) + 1u) & 3u));
    } else {
        ew_w16(ewram, actorAddr + 0x22u, 0u);
        ew_w8(ewram, ai + 4u, nc);
        ew_w8(ewram, ai + 5u, nr);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        RomGbaCirKillState7Slide(ewram, actorAddr, objListAddr, cbs);
    }
    RomGbaCirKillShootTick(ewram, actorAddr, objListAddr, cbs);
}

/* RS 0x080BD230 (0x080BD250 / 0x080BD2F2), BM +0x0C: CirKill_State7_Slide */
void RomGbaCirKillState7Slide(u8 *ewram, u32 actorAddr, u32 objListAddr,
                              const struct RomGbaVirusC31fCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u32 canMove = (cbs && cbs->can_move) ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (canMove == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x5Au);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        } else {
            u32 ai = actorAddr + 0x80u;
            u8 tier = v31f_tier6(ewram, actorAddr);
            u8 c = ew_r8(ewram, ai + 4u);
            u8 r = ew_r8(ewram, ai + 5u);
            s32 dc = (s32)c - (s32)ew_r8(ewram, actorAddr + 0x12u);
            s32 dr = (s32)r - (s32)ew_r8(ewram, actorAddr + 0x13u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            ew_w16(ewram, actorAddr + 0x20u, kCirKillSteps[tier]);
            ew_w32(ewram, actorAddr + 0x74u, ew_r16(ewram, actorAddr + 0x12u));
            ew_w32(ewram, actorAddr + 0x40u, (u32)(dc * (s32)kCirKillVelX[tier]));
            ew_w32(ewram, actorAddr + 0x44u, (u32)(dr * (s32)kCirKillVelY[tier]));
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        }
    } else if (sub == 4u) {
        u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        if ((st & (1u << 0x0Eu)) == 0u) {
            s32 vx = (s32)ew_r32(ewram, actorAddr + 0x40u);
            s32 vy = (s32)ew_r32(ewram, actorAddr + 0x44u);
            s16 t;
            if ((st & 0x0000A000u) != 0u) {
                ew_w16(ewram, actorAddr + 0x20u, (u16)(ew_r16(ewram, actorAddr + 0x20u) + 1u));
                vx >>= 1;
                vy >>= 1;
            }
            ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + (u32)vx);
            ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + (u32)vy);
            t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 2u);
            ew_w16(ewram, actorAddr + 0x20u, (u16)t);
            if (t < 0) {
                ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x14u));
                ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x15u));
                if (cbs && cbs->unreserve_panel) {
                    cbs->unreserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
                }
                if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
                ew_w8(ewram, actorAddr + 9u, 6u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
        }
    }
    RomGbaCirKillShootTick(ewram, actorAddr, objListAddr, cbs);
}

/* =========================================================================
 * cprep31g: Moloko (T1=0x07), Dharma (T1=0x15), Trumpy (T1=0x21)
 *   - Moloko: IDs 0x61..0x66, RS 0x080B5C84..0x080B6207, BM = RS + 0x0C
 *   - Dharma: IDs 0x3D..0x42, RS 0x080B9B44..0x080BA0AB, BM = RS + 0x0C
 *   - Trumpy: IDs 0x2B..0x30, RS 0x080BD4B0..0x080BD9BF, BM = RS + 0x0C
 * ========================================================================= */

#define C31G_BM(rs, is_bm) ((rs) + ((is_bm) ? 0x0Cu : 0u))

/* --- Moloko tables --- */
/* dat_080B5D20: initial +0x2E timer (all 30) */
static const u8 kMolokoInit2E[6] = { 30u, 30u, 30u, 30u, 30u, 30u };
/* dat_080B5DC8: breakable shell/armor HP per tier */
static const u8 kMolokoShieldHp[6] = { 1u, 4u, 8u, 12u, 16u, 20u };
/* dat_080B5EF4: row-charge X speed (Q16.16) per tier */
static const u32 kMolokoChargeSpeed[6] = {
    0x00020000u, 0x00024CCDu, 0x0002999Au, 0x0002E667u, 0x00033334u, 0x00038000u
};

/* --- Dharma tables --- */
/* dat_080B9F38 / dat_080B9F54 / dat_080B9F70: slide X/Y vel (Q16.16) & frames per tier */
static const u32 kDharmaSlideVelX[6] = {
    0x00010000u, 0x00016DB7u, 0x0001D174u, 0x000238E4u, 0x0002AAABu, 0x00035555u
};
static const u32 kDharmaSlideVelY[6] = {
    0x0000999Au, 0x0000DB6Eu, 0x00011746u, 0x00015555u, 0x0001999Au, 0x00020000u
};
static const u8 kDharmaSlideFrames[6] = { 40u, 28u, 22u, 18u, 15u, 12u };
/* dat_080BA090: Dharma puck damage per tier */
static const u8 kDharmaDmg[6] = { 15u, 30u, 60u, 100u, 150u, 200u };

/* --- Trumpy tables --- */
/* dat_080BD758: post-teleport wait frames per tier */
static const u8 kTrumpyTeleWait[6] = { 30u, 25u, 20u, 15u, 10u, 10u };
/* dat_080BD7F0: song duration frames per tier */
static const u8 kTrumpySongDur[6] = { 120u, 180u, 120u, 180u, 48u, 180u };
/* dat_080BD858: SFX repeat period per tier */
static const u8 kTrumpySfxPeriod[6] = { 64u, 64u, 64u, 64u, 255u, 64u };
/* dat_080BD85E: song SFX IDs per tier */
static const u16 kTrumpySfxIds[6] = { 0x012Au, 0x012Bu, 0x012Cu, 0x012Du, 0x012Eu, 0x012Au };

static u8 c31g_tier6(const u8 *ewram, u32 actorAddr) {
    u8 t = ew_r8(ewram, actorAddr + 4u);
    return (t < 6u) ? t : 5u;
}

/* =========================== MOLOKO (T1=0x07) =========================== */

/* RS 0x080B5C84, BM 0x080B5C90: Moloko_TypeRoutine */
u32 RomGbaMolokoTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                            const struct RomGbaVirus31gCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = C31G_BM(0x080B5CB8u, isBlueMoon);
    if (idx == 4u) target = C31G_BM(0x080B5D26u, isBlueMoon);
    else if (idx == 8u) target = C31G_BM(0x0801052Cu, isBlueMoon);
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (ew_r8(ewram, actorAddr + 0x10u) == 4u && cbs && cbs->time_stop &&
        cbs->time_stop(cbs->ctx) != 0u) {
        if (cbs->t3_sprite_step) cbs->t3_sprite_step(cbs->ctx, actorAddr);
    } else {
        if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    }
    return target;
}

/* RS 0x080B5DA8, BM 0x080B5DB4: Moloko_ResetShield */
void RomGbaMolokoResetShield(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs) {
    u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    if ((st & (1u << 15)) == 0u) {
        u8 t = c31g_tier6(ewram, actorAddr);
        ew_w32(ewram, actorAddr + 0x60u, kMolokoShieldHp[t]);
        ew_w32(ewram, actorAddr + 0x64u, ew_r8(ewram, actorAddr + 0x10u));
    }
}

/* RS 0x080B5DCE, BM 0x080B5DDA: Moloko_SetAnim */
void RomGbaMolokoSetAnim(u8 *ewram, u32 actorAddr, u8 anim) {
    if ((s32)(s8)anim <= 3) {
        anim &= (u8)~1u;
        if ((s32)ew_r32(ewram, actorAddr + 0x60u) <= 0) anim = (u8)(anim + 1u);
    }
    ew_w8(ewram, actorAddr + 0x10u, anim);
}

/* RS 0x080B5DE4, BM 0x080B5DF0: Moloko_ShieldStep */
void RomGbaMolokoShieldStep(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs) {
    u32 shield, coll;
    if (ew_r8(ewram, actorAddr + 0x10u) >= 4u) {
        u32 st = (cbs && cbs->get_anim_status) ? cbs->get_anim_status(cbs->ctx, actorAddr) : 0u;
        if ((st & 0x80u) == 0u) return;
        RomGbaMolokoSetAnim(ewram, actorAddr, (u8)ew_r32(ewram, actorAddr + 0x64u));
    }
    shield = ew_r32(ewram, actorAddr + 0x60u);
    if (shield == 0u) return;
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll, 0x2Au, 2u)) return;
    {
        u16 dmg = ew_r16(ewram, coll + 0x28u);
        s32 rem;
        if (dmg == 0u) return;
        rem = (s32)shield - (s32)dmg;
        if (rem < 0) rem = 0;
        ew_w32(ewram, actorAddr + 0x60u, (u32)rem);
        if (rem == 0) {
            ew_w32(ewram, actorAddr + 0x64u, ew_r8(ewram, actorAddr + 0x10u));
            RomGbaMolokoSetAnim(ewram, actorAddr, 4u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xC5u);
        }
        if (cbs && cbs->shield_block_hit) cbs->shield_block_hit(cbs->ctx, actorAddr); /* 0800AFDA + 08013234 */
    }
}

/* RS 0x080B5CB8, BM 0x080B5CC4: Moloko_Init */
void RomGbaMolokoInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs) {
    u8 t = c31g_tier6(ewram, actorAddr);
    if (cbs && cbs->sprite_load) cbs->sprite_load(cbs->ctx, actorAddr, 0x80u, 4u, 0x11u);
    if (cbs && cbs->sprite_pause_anim) cbs->sprite_pause_anim(cbs->ctx, actorAddr);
    ew_w16(ewram, actorAddr + 0x2Eu, kMolokoInit2E[t]);
    if (cbs && cbs->init_collision && !cbs->init_collision(cbs->ctx, actorAddr)) {
        if (cbs->object_delete) cbs->object_delete(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->setup_collision_box) cbs->setup_collision_box(cbs->ctx, actorAddr, 0x35u, 2u, 3u);
    RomGbaMolokoResetShield(ewram, actorAddr, cbs);
    RomGbaMolokoSetAnim(ewram, actorAddr, 0u);
    ew_w8(ewram, actorAddr + 0x11u, ew_r8(ewram, actorAddr + 0x10u));
    if (cbs && cbs->sprite_finish_init) cbs->sprite_finish_init(cbs->ctx, actorAddr, t);
    if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaMolokoUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080B5D26, BM 0x080B5D32: Moloko_Update */
void RomGbaMolokoUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->hit_effect) cbs->hit_effect(cbs->ctx, actorAddr);
    RomGbaMolokoShieldStep(ewram, actorAddr, cbs);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, C31G_BM(0x080B5D44u, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080B5D82, BM 0x080B5D8E: Moloko_State6_Decision */
void RomGbaMolokoState6Decision(u8 *ewram, u32 actorAddr) {
    if (ew_r8(ewram, actorAddr + 0x80u) == 0u) {
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

static void moloko_dust_tick(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs) {
    /* sub_080B60A8 + sub_080B60D0 */
    u8 c6 = (u8)(ew_r8(ewram, actorAddr + 6u) - 1u);
    u8 c7;
    ew_w8(ewram, actorAddr + 6u, c6);
    if (c6 == 0u) {
        if (cbs && cbs->spawn_world_fx) {
            cbs->spawn_world_fx(cbs->ctx, actorAddr,
                                ew_r32(ewram, actorAddr + 0x34u) + (0x14u << 16),
                                ew_r32(ewram, actorAddr + 0x38u),
                                ew_r32(ewram, actorAddr + 0x3Cu), 1u);
        }
        ew_w8(ewram, actorAddr + 6u, 0x0Eu);
    }
    c7 = (u8)(ew_r8(ewram, actorAddr + 7u) - 1u);
    ew_w8(ewram, actorAddr + 7u, c7);
    if (c7 == 0u) {
        if (cbs && cbs->spawn_world_fx) {
            cbs->spawn_world_fx(cbs->ctx, actorAddr,
                                ew_r32(ewram, actorAddr + 0x34u) + (9u << 16),
                                ew_r32(ewram, actorAddr + 0x38u),
                                ew_r32(ewram, actorAddr + 0x3Cu), 1u);
        }
        ew_w8(ewram, actorAddr + 7u, 0x0Eu);
    }
}

/* RS 0x080B61CE, BM 0x080B61DA: Moloko_HasSiblingAtPanel */
u32 RomGbaMolokoHasSiblingAtPanel(const u8 *ewram, u32 actorAddr, u32 objListAddr, u8 col, u8 row) {
    u32 buf[4];
    u32 n = RomGbaVirusFindByNameRange(ewram, objListAddr, 0x61u, 0x66u, buf);
    u32 i;
    (void)actorAddr;
    for (i = 0u; i < n && i < 4u; i++) {
        if (ew_r8(ewram, buf[i] + 0x12u) == col && ew_r8(ewram, buf[i] + 0x13u) == row) {
            return 1u;
        }
    }
    return 0u;
}

/* RS 0x080B5E64, BM 0x080B5E70: Moloko_State7_Charge */
void RomGbaMolokoState7Charge(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        /* sub_080B5E88 */
        u8 col = ew_r8(ewram, actorAddr + 0x12u);
        u8 row = ew_r8(ewram, actorAddr + 0x13u);
        RomGbaMolokoSetAnim(ewram, actorAddr, 2u);
        ew_w8(ewram, actorAddr + 0x84u, col);
        ew_w8(ewram, actorAddr + 0x14u, col);
        ew_w8(ewram, actorAddr + 0x85u, row);
        ew_w8(ewram, actorAddr + 0x15u, row);
        if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
        ew_w8(ewram, actorAddr + 6u, 1u);
        ew_w8(ewram, actorAddr + 7u, 7u);
        ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
        if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xC6u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        /* sub_080B5EBC */
        u16 t;
        moloko_dust_tick(ewram, actorAddr, cbs);
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            s32 dir = (cbs && cbs->get_facing_sign) ? cbs->get_facing_sign(cbs->ctx, actorAddr) : -1;
            u8 tier = c31g_tier6(ewram, actorAddr);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x10u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xC7u);
            ew_w16(ewram, actorAddr + 0x22u, 6u);
            ew_w32(ewram, actorAddr + 0x40u, (u32)(dir * (s32)kMolokoChargeSpeed[tier]));
        }
    } else if (sub == 8u) {
        /* sub_080B5F0C */
        u32 can_mv;
        u32 st;
        if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
        can_mv = (cbs && cbs->can_move) ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        if (can_mv == 0u || (st & (1u << 14)) != 0u) {
            moloko_dust_tick(ewram, actorAddr, cbs);
            return;
        }
        {
            u16 d22 = (u16)(ew_r16(ewram, actorAddr + 0x22u) - 1u);
            s32 vx;
            ew_w16(ewram, actorAddr + 0x22u, d22);
            if (d22 == 0u) {
                if (cbs && cbs->spawn_world_fx) {
                    cbs->spawn_world_fx(cbs->ctx, actorAddr,
                                        ew_r32(ewram, actorAddr + 0x34u) + (8u << 16),
                                        ew_r32(ewram, actorAddr + 0x38u),
                                        ew_r32(ewram, actorAddr + 0x3Cu), 1u);
                }
                ew_w16(ewram, actorAddr + 0x22u, 6u);
            }
            vx = (s32)ew_r32(ewram, actorAddr + 0x40u);
            if ((st & 0x0000A000u) != 0u) vx >>= 1;
            ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + (u32)vx);
            if (cbs && cbs->moloko_charge_step_panel) {
                u32 res = cbs->moloko_charge_step_panel(cbs->ctx, actorAddr);
                if (res == 1u) {
                    /* Blocked panel -> return to origin (State 8) */
                    ew_w8(ewram, actorAddr + 9u, 8u);
                    ew_w16(ewram, actorAddr + 0x0Au, 0u);
                    RomGbaMolokoState8Return(ewram, actorAddr, cbs);
                } else if (res == 2u) {
                    /* Offscreen wrap -> sub 0x0C */
                    ew_w16(ewram, actorAddr + 0x3Au, (u16)(ew_r16(ewram, actorAddr + 0x3Au) + 0xF0u));
                    ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + (0xF0u << 16));
                    RomGbaMolokoResetShield(ewram, actorAddr, cbs);
                    ew_w16(ewram, actorAddr + 0x20u, 0x14u);
                    ew_w16(ewram, actorAddr + 0x22u, 0x3Cu);
                    ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
                }
            }
        }
    } else if (sub == 0x0Cu) {
        /* sub_080B5FFC: wait 0x14 frames then re-enter on player's row */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w16(ewram, actorAddr + 0x3Au, (u16)(ew_r16(ewram, actorAddr + 0x3Au) - 0xF0u));
            if (cbs && cbs->moloko_pick_reenter_row && !cbs->moloko_pick_reenter_row(cbs->ctx, actorAddr)) {
                ew_w16(ewram, actorAddr + 0x3Au, (u16)(ew_r16(ewram, actorAddr + 0x3Au) + 0xF0u));
                ew_w8(ewram, actorAddr + 9u, 8u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                RomGbaMolokoState8Return(ewram, actorAddr, cbs);
                return;
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xC7u);
            ew_w16(ewram, actorAddr + 0x22u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
            RomGbaMolokoSetAnim(ewram, actorAddr, 2u);
        }
    }
}

/* RS 0x080B60E4, BM 0x080B60F0: Moloko_State8_Return */
void RomGbaMolokoState8Return(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        /* sub_080B6108 */
        if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u8 oc = ew_r8(ewram, actorAddr + 0x84u);
            u8 orow = ew_r8(ewram, actorAddr + 0x85u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs->unreserve_panel) {
                cbs->unreserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
            }
            ew_w8(ewram, actorAddr + 0x14u, oc);
            ew_w8(ewram, actorAddr + 0x15u, orow);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, oc, orow);
            if (cbs->spawn_panel_fx) cbs->spawn_panel_fx(cbs->ctx, actorAddr, oc, orow, ew_r32(ewram, actorAddr + 0x3Cu) + (8u << 16), 0x16u);
            RomGbaMolokoSetAnim(ewram, actorAddr, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        } else {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs && cbs->spawn_world_fx) {
                cbs->spawn_world_fx(cbs->ctx, actorAddr,
                                    ew_r32(ewram, actorAddr + 0x34u),
                                    ew_r32(ewram, actorAddr + 0x38u),
                                    ew_r32(ewram, actorAddr + 0x3Cu) + (8u << 16), 0x15u);
            }
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* =========================== DHARMA (T1=0x15) =========================== */

/* RS 0x080B9B44, BM 0x080B9B50: Dharma_TypeRoutine */
u32 RomGbaDharmaTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                            const struct RomGbaVirus31gCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = C31G_BM(0x080B9B68u, isBlueMoon);
    if (idx == 4u) target = C31G_BM(0x080B9BC4u, isBlueMoon);
    else if (idx == 8u) target = C31G_BM(0x0801052Cu, isBlueMoon);
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080B9B68, BM 0x080B9B74: Dharma_Init */
void RomGbaDharmaInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs) {
    u8 t = c31g_tier6(ewram, actorAddr);
    if (cbs && cbs->sprite_load) cbs->sprite_load(cbs->ctx, actorAddr, 0x80u, 4u, 0x0Bu);
    if (cbs && cbs->sprite_pause_anim) cbs->sprite_pause_anim(cbs->ctx, actorAddr);
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (cbs && cbs->sprite_finish_init) cbs->sprite_finish_init(cbs->ctx, actorAddr, t);
    if (cbs && cbs->init_collision && !cbs->init_collision(cbs->ctx, actorAddr)) {
        if (cbs->object_delete) cbs->object_delete(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->setup_collision_box) cbs->setup_collision_box(cbs->ctx, actorAddr, 1u, 2u, 3u);
    if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x02000000u);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaDharmaUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080B9BC4, BM 0x080B9BD0: Dharma_Update */
void RomGbaDharmaUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs) {
    u32 shotPtr;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    shotPtr = ew_r32(ewram, actorAddr + 0x64u);
    if ((s32)shotPtr > 1 && ew_ok(shotPtr, 1u, 1u) && ew_r8(ewram, shotPtr) == 0u) {
        ew_w32(ewram, actorAddr + 0x64u, 0u);
    }
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, C31G_BM(0x080B9BE8u, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080B9C40, BM 0x080B9C4C: Dharma_State6_Decision */
void RomGbaDharmaState6Decision(u8 *ewram, u32 actorAddr, u32 objListAddr,
                                const struct RomGbaVirus31gCbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    u8 sub = ew_r8(ewram, ai + 0u);
    if (sub == 0u) {
        if (ew_r8(ewram, ai + 1u) != 0u) return;
        if ((s32)(s8)ew_r8(ewram, ai + 9u) < 5) {
            ew_w8(ewram, ai + 0u, 8u);
            ew_w16(ewram, ai + 2u, 0u);
        } else {
            if (cbs && cbs->check_held_chip && cbs->check_held_chip(cbs->ctx, actorAddr) != 0u) {
                ew_w8(ewram, ai + 9u, 0u);
                return;
            }
            if (ew_r32(ewram, actorAddr + 0x64u) != 0u) {
                ew_w8(ewram, ai + 0u, 8u);
                ew_w16(ewram, ai + 2u, 0u);
                return;
            }
            {
                u32 buf[4];
                u32 n = RomGbaVirusFindByNameRange(ewram, objListAddr, 0x3Du, 0x42u, buf);
                u32 i;
                for (i = 0u; i < n && i < 4u; i++) {
                    if (ew_r32(ewram, buf[i] + 0x64u) != 0u) {
                        ew_w8(ewram, ai + 0u, 8u);
                        ew_w16(ewram, ai + 2u, 0u);
                        return;
                    }
                }
            }
            ew_w8(ewram, actorAddr + 9u, 9u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            ew_w32(ewram, actorAddr + 0x64u, 1u);
            ew_w8(ewram, ai + 9u, 0u);
        }
    } else if (sub == 8u) {
        /* sub_080B9D1E */
        u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        u8 do_inc = 1u;
        if ((st & 0x0000A000u) != 0u) {
            u32 r = (cbs && cbs->rng) ? cbs->rng(cbs->ctx) : 0u;
            if ((r & 1u) == 0u) do_inc = 0u;
        }
        if (do_inc) ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u));
        if ((st & (1u << 14)) == 0u && cbs && cbs->dharma_pick_slide_panel) {
            u32 p = cbs->dharma_pick_slide_panel(cbs->ctx, actorAddr);
            if (p != 0u) {
                u8 cc = ew_r8(ewram, actorAddr + 0x12u);
                u8 cr = ew_r8(ewram, actorAddr + 0x13u);
                ew_w8(ewram, ai + 4u, (u8)(p & 0xFFu));
                ew_w8(ewram, ai + 5u, (u8)((p >> 8) & 0xFFu));
                ew_w8(ewram, actorAddr + 9u, 8u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                RomGbaDharmaState8Slide(ewram, actorAddr, cbs);
                ew_w32(ewram, actorAddr + 0x60u, ((u32)cr << 4) | cc);
                ew_w8(ewram, ai + 0u, 0u);
                ew_w16(ewram, ai + 2u, 0u);
                return;
            }
        }
        ew_w16(ewram, actorAddr + 0x20u, 0x5Au);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        ew_w8(ewram, ai + 0u, 0u);
        ew_w16(ewram, ai + 2u, 0u);
    }
}

/* RS 0x080B9EA8, BM 0x080B9EB4: Dharma_State7_Wait */
void RomGbaDharmaState7Wait(u8 *ewram, u32 actorAddr) {
    s32 t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080B9EBC, BM 0x080B9EC8: Dharma_State8_Slide */
void RomGbaDharmaState8Slide(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u32 ai = actorAddr + 0x78u;
            u8 tc = ew_r8(ewram, ai + 4u);
            u8 tr = ew_r8(ewram, ai + 5u);
            u8 tier = c31g_tier6(ewram, actorAddr);
            s32 dc = (s32)tc - (s32)ew_r8(ewram, actorAddr + 0x12u);
            s32 dr = (s32)tr - (s32)ew_r8(ewram, actorAddr + 0x13u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, tc);
            ew_w8(ewram, actorAddr + 0x15u, tr);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, tc, tr);
            ew_w16(ewram, actorAddr + 0x20u, kDharmaSlideFrames[tier]);
            ew_w32(ewram, actorAddr + 0x40u, (u32)(dc * (s32)kDharmaSlideVelX[tier]));
            ew_w32(ewram, actorAddr + 0x44u, (u32)(dr * (s32)kDharmaSlideVelY[tier]));
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
            RomGbaDharmaState8Slide(ewram, actorAddr, cbs);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x5Au);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        u16 t;
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 tc = ew_r8(ewram, actorAddr + 0x14u);
            u8 tr = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, tc);
            ew_w8(ewram, actorAddr + 0x13u, tr);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, tc, tr);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 19);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B9FD4, BM 0x080B9FE0: Dharma_State9_Attack */
void RomGbaDharmaState9Attack(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            ew_w16(ewram, actorAddr + 0x20u, 0x32u);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            ew_w16(ewram, actorAddr + 0x20u, 0x15u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        }
    } else if (sub == 4u) {
        u16 t = ew_r16(ewram, actorAddr + 0x20u);
        if (t != 0u) {
            t = (u16)(t - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                u8 tier = c31g_tier6(ewram, actorAddr);
                u32 dmg_word = (0x1Eu << 16) | kDharmaDmg[tier];
                u32 r = (cbs && cbs->rng) ? cbs->rng(cbs->ctx) : 0u;
                u32 param = ((r & 1u) << 8) | tier;
                u32 shot = (cbs && cbs->spawn_dharma_puck)
                               ? cbs->spawn_dharma_puck(cbs->ctx, actorAddr,
                                                        ew_r8(ewram, actorAddr + 0x12u),
                                                        ew_r8(ewram, actorAddr + 0x13u),
                                                        param, dmg_word)
                               : 0u;
                ew_w32(ewram, actorAddr + 0x64u, shot);
                if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xCBu);
            }
        }
        if (cbs && cbs->get_anim_status && (cbs->get_anim_status(cbs->ctx, actorAddr) & 0x80u) != 0u) {
            if (ew_r8(ewram, actorAddr + 0x10u) != 2u) {
                ew_w8(ewram, actorAddr + 0x10u, 2u);
            } else {
                ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
                ew_w16(ewram, actorAddr + 0x0Au, 8u);
            }
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* =========================== TRUMPY (T1=0x21) =========================== */

/* RS 0x080BD4B0, BM 0x080BD4BC: Trumpy_TypeRoutine */
u32 RomGbaTrumpyTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                            const struct RomGbaVirus31gCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = C31G_BM(0x080BD4D4u, isBlueMoon);
    if (idx == 4u) target = C31G_BM(0x080BD530u, isBlueMoon);
    else if (idx == 8u) target = C31G_BM(0x0801052Cu, isBlueMoon);
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BD4D4, BM 0x080BD4E0: Trumpy_Init */
void RomGbaTrumpyInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs) {
    u8 t = c31g_tier6(ewram, actorAddr);
    if (cbs && cbs->sprite_load) cbs->sprite_load(cbs->ctx, actorAddr, 0x80u, 4u, 8u);
    if (cbs && cbs->sprite_pause_anim) cbs->sprite_pause_anim(cbs->ctx, actorAddr);
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (cbs && cbs->sprite_finish_init) cbs->sprite_finish_init(cbs->ctx, actorAddr, (u8)(t << 1));
    if (cbs && cbs->init_collision && !cbs->init_collision(cbs->ctx, actorAddr)) {
        if (cbs->object_delete) cbs->object_delete(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->setup_collision_box) cbs->setup_collision_box(cbs->ctx, actorAddr, 1u, 2u, 3u);
    if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x02000000u);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaTrumpyUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080BD530, BM 0x080BD53C: Trumpy_Update */
void RomGbaTrumpyUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, C31G_BM(0x080BD548u, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080BD8EC, BM 0x080BD8F8: Trumpy_FindAllies (all non-Trumpy enemies: 0x01..0x2A and 0x31..0xFC) */
u32 RomGbaTrumpyFindAllies(const u8 *ewram, u32 objListAddr, u32 *outBuf) {
    u32 n1 = RomGbaVirusFindByNameRange(ewram, objListAddr, 0x01u, 0x2Au, outBuf);
    u32 n2 = RomGbaVirusFindByNameRange(ewram, objListAddr, 0x31u, 0xFCu, outBuf + n1);
    return n1 + n2;
}

/* RS 0x080BD5A0, BM 0x080BD5AC: Trumpy_State6_Decision */
void RomGbaTrumpyState6Decision(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs) {
    u32 ai = actorAddr + 0x80u;
    u32 st;
    u8 col, row, cnt;
    if (ew_r8(ewram, ai + 0u) != 0u || ew_r8(ewram, ai + 1u) != 0u) return;
    st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    col = ew_r8(ewram, actorAddr + 0x12u);
    row = ew_r8(ewram, actorAddr + 0x13u);
    if ((st & (1u << 14)) == 0u && cbs && cbs->trumpy_pick_vert_panel) {
        u32 p = cbs->trumpy_pick_vert_panel(cbs->ctx, actorAddr);
        if (p != 0u) {
            col = (u8)(p & 0xFFu);
            row = (u8)((p >> 8) & 0xFFu);
        }
    }
    ew_w8(ewram, ai + 4u, col);
    ew_w8(ewram, ai + 5u, row);
    cnt = ew_r8(ewram, ai + 9u);
    if (cnt >= 4u) {
        ew_w8(ewram, ai + 9u, 0u);
        if ((st & 0x0000A000u) != 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        } else {
            ew_w8(ewram, actorAddr + 9u, 9u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            RomGbaTrumpyState9Song(ewram, actorAddr, 0u, cbs);
        }
    } else {
        ew_w8(ewram, ai + 9u, (u8)(cnt + 1u));
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        RomGbaTrumpyState8Teleport(ewram, actorAddr, cbs);
    }
}

/* RS 0x080BD65C, BM 0x080BD668: Trumpy_State7_Wait */
void RomGbaTrumpyState7Wait(u8 *ewram, u32 actorAddr) {
    s32 t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BD670, BM 0x080BD67C: Trumpy_State8_Teleport */
void RomGbaTrumpyState8Teleport(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u32 ai = actorAddr + 0x80u;
            u8 col = ew_r8(ewram, ai + 4u);
            u8 row = ew_r8(ewram, ai + 5u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, col);
            ew_w8(ewram, actorAddr + 0x15u, row);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Cu);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        u16 t = ew_r16(ewram, actorAddr + 0x20u);
        if (t == 3u && cbs && cbs->spawn_panel_fx) {
            cbs->spawn_panel_fx(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x84u),
                                ew_r8(ewram, actorAddr + 0x85u), 0x10u << 16, 0x16u);
        }
        t = (u16)(t - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs && cbs->spawn_world_fx) {
                cbs->spawn_world_fx(cbs->ctx, actorAddr,
                                    ew_r32(ewram, actorAddr + 0x34u),
                                    ew_r32(ewram, actorAddr + 0x38u),
                                    ew_r32(ewram, actorAddr + 0x3Cu) + (0x10u << 16), 0x15u);
            }
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 2u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Eu);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 tier = c31g_tier6(ewram, actorAddr);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 19);
            ew_w16(ewram, actorAddr + 0x20u, kTrumpyTeleWait[tier]);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080BD772, BM 0x080BD77E: Trumpy_State9_Song */
void RomGbaTrumpyState9Song(u8 *ewram, u32 actorAddr, u32 objListAddr,
                            const struct RomGbaVirus31gCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        RomGbaTrumpyState8Teleport(ewram, actorAddr, cbs);
    } else if (sub == 4u) {
        /* sub_080BD798 */
        RomGbaTrumpyState8Teleport(ewram, actorAddr, cbs);
        if (ew_r8(ewram, actorAddr + 0x0Au) == 8u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 19);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        }
    } else if (sub == 8u) {
        /* sub_080BD7BC */
        u16 t = ew_r16(ewram, actorAddr + 0x20u);
        if (t == 5u && cbs && cbs->set_counter_window) {
            cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
        }
        t = (u16)(t - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 tier = c31g_tier6(ewram, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, actorAddr + 0x20u, kTrumpySongDur[tier]);
            ew_w16(ewram, actorAddr + 0x22u, 0u);
            ew_w32(ewram, actorAddr + 0x64u, 1u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        /* sub_080BD7F6: tier-specific song effect + periodic SFX */
        u8 tier = c31g_tier6(ewram, actorAddr);
        u32 sfx_t;
        u16 t;
        if (tier == 0u || tier == 5u) {
            if (ew_r16(ewram, actorAddr + 0x20u) == 1u) {
                if (ew_r32(ewram, actorAddr + 0x60u) != 0u) {
                    ew_w32(ewram, actorAddr + 0x60u, 0u);
                    if (cbs && cbs->trumpy_allies_invinc) cbs->trumpy_allies_invinc(cbs->ctx, actorAddr, objListAddr, 0u);
                }
            } else if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
                ew_w8(ewram, actorAddr + 0x0Bu, 1u);
                ew_w32(ewram, actorAddr + 0x60u, 1u);
                if (cbs && cbs->trumpy_allies_invinc) cbs->trumpy_allies_invinc(cbs->ctx, actorAddr, objListAddr, 1u);
            }
        } else if (tier == 1u) {
            if (cbs && cbs->trumpy_status_wave) cbs->trumpy_status_wave(cbs->ctx, actorAddr, 0x23u);
        } else if (tier == 2u) {
            u16 w = (u16)(ew_r16(ewram, actorAddr + 0x22u) + 1u);
            ew_w16(ewram, actorAddr + 0x22u, w);
            if (w == 1u && cbs && cbs->camera_shake) cbs->camera_shake(cbs->ctx, 3u, 0x12u);
            if ((s32)(s16)w >= 0x16) ew_w16(ewram, actorAddr + 0x22u, 0u);
            if (cbs && cbs->trumpy_status_wave) cbs->trumpy_status_wave(cbs->ctx, actorAddr, 0x43u);
        } else if (tier == 3u) {
            if (cbs && cbs->trumpy_status_wave) cbs->trumpy_status_wave(cbs->ctx, actorAddr, 0x33u);
        } else if (tier == 4u) {
            if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u && ew_r16(ewram, actorAddr + 0x20u) == 0x19u) {
                ew_w8(ewram, actorAddr + 0x0Bu, 1u);
                if (cbs && cbs->trumpy_allies_heal) cbs->trumpy_allies_heal(cbs->ctx, actorAddr, objListAddr);
            }
        }
        sfx_t = ew_r32(ewram, actorAddr + 0x64u) - 1u;
        ew_w32(ewram, actorAddr + 0x64u, sfx_t);
        if (sfx_t == 0u) {
            ew_w32(ewram, actorAddr + 0x64u, kTrumpySfxPeriod[tier]);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, kTrumpySfxIds[tier]);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x28u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

