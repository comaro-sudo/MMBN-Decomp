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
 * cprep31b: Virus Families Group 2 — Spikey (#4), Lark (#5) & Billy 0x080B960A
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
u32 RomGbaLarkTypeRoutine(const u8 *ewram, u32 actorAddr,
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

/* RS 0x080BA88E / BM 0x080BA89A — Lark state-4 update (clears dead boomerang [actor+0x60]). */
u32 RomGbaLarkUpdateDispatch(u8 *ewram, u32 actorAddr,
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

/* RS 0x080BAB08 / BM 0x080BAB14 — Lark state 7 wait countdown -> state 6. */
void RomGbaLarkState7Wait(u8 *ewram, u32 actorAddr) {
    s32 rem;
    if (!ewram || !ew_ok(actorAddr, 0x22u, 2u)) return;
    rem = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)rem);
    if (rem < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BAB1C / BM 0x080BAB28 — Lark state 8 (Slide Move) dispatcher (2 entries). */
u32 RomGbaLarkState8MoveDispatch(const u8 *ewram, u32 actorAddr,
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
void RomGbaLarkSlideStep(u8 *ewram, u32 actorAddr,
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
void RomGbaLarkSlideStart(u8 *ewram, u32 actorAddr, u32 canMove,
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
    RomGbaLarkSlideStep(ewram, actorAddr, updatePanelFromPosFn, updateFacingFn, ctx);
}

/* RS 0x080BAC48 / BM 0x080BAC54 — Lark state 9 (Boomerang Attack) dispatcher (3 entries). */
u32 RomGbaLarkState9AttackDispatch(const u8 *ewram, u32 actorAddr,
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
void RomGbaLarkAttackFire(u8 *ewram, u32 actorAddr,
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
