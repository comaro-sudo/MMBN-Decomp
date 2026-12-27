#include "core_ewram_rom.h"

/*
 * core_navi_boss_rom.c — ROM-traced EWRAM-only Soul Navi Bosses, Group 1 (cprep32)
 *   - GutsMan (type 0x0A, IDs 0x84..0x87, code_07.s 0x080B73C8..0x080B7720, BM = RS + 0x0C)
 *   - FireMan (type 0x0C, IDs 0x90..0x93, code_07.s 0x080B7DB4..0x080B81C0, BM = RS + 0x0C)
 *   - AquaMan (type 0x0D, IDs 0xA8..0xAB, code_07.s 0x080B820C..0x080B84F0, BM = RS + 0x0C)
 *
 * All three bosses sit on BN4_NAVI_PRESTEP (0x080135A8), BN4_NAVI_RUNNER (0x08013DB4),
 * generic Navi states 0..5 (cprep26), and BN4_SET_ACTION (0x0800C9AC).
 * Per-level table reads support optional ROM bus reads (no un-ROM-matched clamping).
 */

static u8 boss_rom_u8(const u8 *rom, u32 romSize, u32 tableAddr, u32 idx,
                      const u8 *fallback, u32 fbCount) {
    if (rom && tableAddr >= 0x08000000u) {
        u32 off = (tableAddr - 0x08000000u) + idx;
        return (off < romSize) ? rom[off] : 0u;
    }
    return (fallback && idx < fbCount) ? fallback[idx] : 0u;
}

static u16 boss_rom_u16(const u8 *rom, u32 romSize, u32 tableAddr, u32 byteOff,
                        const u16 *fallback, u32 fbCount) {
    if (rom && tableAddr >= 0x08000000u) {
        u32 off = (tableAddr - 0x08000000u) + byteOff;
        if (off + 2u <= romSize) {
            return (u16)((u16)rom[off] | ((u16)rom[off + 1u] << 8));
        }
        return 0u;
    }
    return (fallback && (byteOff >> 1) < fbCount) ? fallback[byteOff >> 1] : 0u;
}

static int boss_ai_ptrs(const u8 *ewram, u32 actorAddr, u32 *outR6, u32 *outR7) {
    u32 ai;
    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        return 0;
    }
    ai = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(ai + 0x64u, 0x30u, 4u)) {
        return 0;
    }
    *outR6 = ai + 0x64u;
    *outR7 = ai + 0x70u;
    return 1;
}

/* ============================================================================
 * 1. GutsMan (type 0x0A, IDs 0x84..0x87, HP 500/900/1300/1700, BM = RS + 0x0C)
 * ============================================================================ */

/* 0x080B73C8 (BM 0x080B73D4, BN4_GUTSMAN): GutsMan type routine ([actor+8] -> 0/4/8). */
u32 RomGbaGutsManTypeRoutine(const u8 *ewram, u32 actorAddr,
                             RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[3] = { 0x080B73ECu, 0x080B7442u, 0x08010F60u };
    u8 st;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) {
        return 0u;
    }
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) != 0u || (st >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[st >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B7442 (BM 0x080B744E): GutsMan update dispatch over BN4_GUTSMAN_STATES (0x080B7458, 11 entries). */
u32 RomGbaGutsManUpdateDispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kStates[11] = {
        0x08010D30u, 0x08010FA6u, 0x08010D4Cu, 0x08010E88u, 0x08010F08u, 0x08010FAEu,
        0x080B7484u, 0x080F0434u, 0x080F050Au, 0x080F05BAu, 0x080F069Au
    };
    u8 st;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Au, 1u)) {
        return 0u;
    }
    st = ew_r8(ewram, actorAddr + 9u);
    if (st >= 11u) {
        return 0u;
    }
    target = kStates[st];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B7718 (BM 0x080B7724): GutsMan move delay from BN4_GUTSMAN_TABLES (0x080B73AC: 50/42/36/30). */
u8 RomGbaGutsManMoveDelay(const u8 *ewram, const u8 *rom, u32 romSize,
                          u32 tableAddr, u32 actorAddr) {
    static const u8 kFb[4] = { 0x32u, 0x2Au, 0x24u, 0x1Eu };
    u32 tier;
    if (!ewram || !ew_ok(actorAddr + 4u, 1u, 1u)) {
        return 0u;
    }
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    return boss_rom_u8(rom, romSize, tableAddr, tier, kFb, 4u);
}

/* 0x080B7484 (BM 0x080B7490): GutsMan State 6 outer decision dispatcher via [r6+0] (3 entries). */
u32 RomGbaGutsManState6Dispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[3] = { 0x080B74ACu, 0x080B765Cu, 0x080B76C0u };
    u32 r6, r7, target;
    u8 idx;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    idx = ew_r8(ewram, r6 + 0u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B74AC (BM 0x080B74B8): GutsMan sub-0 decision dispatcher via [r6+1] (4 entries). */
u32 RomGbaGutsManSub0Dispatch(const u8 *ewram, u32 actorAddr,
                              RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[4] = { 0x080B74D1u, 0x080B75BDu, 0x080B75F5u, 0x080B7625u };
    u32 r6, r7, target;
    u8 idx;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    idx = ew_r8(ewram, r6 + 1u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 4u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B75BC (BM 0x080B75C8): GutsMan post-move 2-in-16 shockwave chance (action 8, dat_080B73BC). */
u32 RomGbaGutsManPostMoveShockwave(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 shockTableAddr, u32 actorAddr, u32 rngVal,
                                   RomGbaBossSetActionFn setActionFn, void *ctx) {
    static const u8 kShock[8] = { 0x14u, 1u, 0x50u, 2u, 0xA0u, 3u, 0xC8u, 3u };
    u32 r6, r7;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    ew_w8(ewram, r6 + 1u, 0u);
    if ((rngVal & 0x0Fu) < 2u) {
        u32 tier = (u32)ew_r8(ewram, actorAddr + 4u);
        u8 dmg = boss_rom_u8(rom, romSize, shockTableAddr, tier * 2u, kShock, 8u);
        u8 cnt = boss_rom_u8(rom, romSize, shockTableAddr, tier * 2u + 1u, kShock, 8u);
        ew_w16(ewram, r7 + 8u, (u16)dmg);
        ew_w8(ewram, r7 + 0x0Du, cnt);
        ew_w8(ewram, r7 + 0x0Cu, 0u);
        ew_w16(ewram, r7 + 0x0Au, 0x1Eu);
        if (setActionFn) {
            setActionFn(8u, actorAddr, ctx);
        }
        return 1u;
    }
    return 0u;
}

/* 0x080B75F4 (BM 0x080B7600): GutsMan GutsHammer action 4 setup (dmg=2*dat_080B73B0, flags=dat_080B73B4). */
void RomGbaGutsManHammerSetup(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 dmgTableAddr, u32 flagTableAddr, u32 actorAddr,
                              RomGbaBossSetActionFn setActionFn, void *ctx) {
    static const u8 kHalfDmg[4] = { 0x0Fu, 0x3Cu, 0x78u, 0x96u };
    static const u16 kFlags[4]  = { 0x00FFu, 0x0000u, 0x0001u, 0x0201u };
    u32 r6, r7, tier;
    u16 dmg, fl;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return;
    }
    ew_w8(ewram, r6 + 1u, 0u);
    ew_w8(ewram, r6 + 8u, 0u);
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    dmg = (u16)((u32)boss_rom_u8(rom, romSize, dmgTableAddr, tier, kHalfDmg, 4u) << 1);
    fl = boss_rom_u16(rom, romSize, flagTableAddr, tier << 1, kFlags, 4u);
    ew_w16(ewram, r7 + 8u, dmg);
    ew_w16(ewram, r7 + 0x0Cu, fl);
    ew_w16(ewram, r7 + 0x0Au, 0x32u);
    if (setActionFn) {
        setActionFn(4u, actorAddr, ctx);
    }
}

/* 0x080B7624 (BM 0x080B7630): GutsMan transition to Rocket Guts (sub-state 8). */
void RomGbaGutsManToRocketState(u8 *ewram, u32 actorAddr) {
    u32 r6, r7;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return;
    }
    ew_w8(ewram, r6 + 1u, 0u);
    ew_w8(ewram, r6 + 8u, 0u);
    ew_w8(ewram, r6 + 0u, 8u);
    ew_w16(ewram, r6 + 2u, 0u);
}

/* 0x080B765C (BM 0x080B7668): GutsMan GutsPunch sub-dispatcher ([r6+2] -> 7678/768E). */
u32 RomGbaGutsManPunchDispatch(const u8 *ewram, u32 actorAddr,
                               RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[2] = { 0x080B7678u, 0x080B768Eu };
    u32 r6, r7, target;
    u8 idx;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    idx = ew_r8(ewram, r6 + 2u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B7678 (BM 0x080B7684): GutsMan Punch step 0 — move to front panel (0x080F0782), action 7. */
void RomGbaGutsManPunchMove(u8 *ewram, u32 actorAddr, u32 pickerAddr,
                            RomGbaBossSetActionFn setActionFn, void *ctx) {
    u32 r6, r7;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return;
    }
    ew_w32(ewram, r7 + 0x1Cu, pickerAddr);
    ew_w8(ewram, r6 + 6u, 0u);
    if (setActionFn) {
        setActionFn(7u, actorAddr, ctx);
    }
    ew_w16(ewram, r6 + 2u, 4u);
}

/* 0x080B768E (BM 0x080B769A): GutsMan Punch step 4 — if arrived ([r7+0x1A]!=0), fire action 9. */
u32 RomGbaGutsManPunchFire(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 dmgTableAddr, u32 flagTableAddr, u32 actorAddr,
                           RomGbaBossSetActionFn setActionFn, void *ctx) {
    static const u8 kHalfDmg[4] = { 0x0Fu, 0x3Cu, 0x78u, 0x96u };
    static const u16 kFlags[4]  = { 0x00FFu, 0x0000u, 0x0001u, 0x0201u };
    u32 r6, r7, tier;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    ew_w8(ewram, r6 + 0u, 0u);
    if (ew_r8(ewram, r7 + 0x1Au) == 0u) {
        return 0u;
    }
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    ew_w16(ewram, r7 + 8u, (u16)((u32)boss_rom_u8(rom, romSize, dmgTableAddr, tier, kHalfDmg, 4u) << 1));
    ew_w16(ewram, r7 + 0x0Cu, boss_rom_u16(rom, romSize, flagTableAddr, tier << 1, kFlags, 4u));
    ew_w16(ewram, r7 + 0x0Au, 0x32u);
    if (setActionFn) {
        setActionFn(9u, actorAddr, ctx);
    }
    return 1u;
}

/* 0x080B76DC (BM 0x080B76E8) & 0x080B76F2 (BM 0x080B76FE): GutsMan Rocket Guts move & fire (action 0xA). */
u32 RomGbaGutsManRocketFire(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 rocketDmgAddr, u32 actorAddr,
                            RomGbaBossSetActionFn setActionFn, void *ctx) {
    static const u8 kDmg[4] = { 5u, 15u, 30u, 50u };
    u32 r6, r7, tier;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    ew_w8(ewram, r6 + 0u, 0u);
    if (ew_r8(ewram, r7 + 0x1Au) == 0u) {
        return 0u;
    }
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    ew_w16(ewram, r7 + 8u, (u16)boss_rom_u8(rom, romSize, rocketDmgAddr, tier, kDmg, 4u));
    ew_w16(ewram, r7 + 0x0Au, 0x8Au);
    if (setActionFn) {
        setActionFn(0x0Au, actorAddr, ctx);
    }
    return 1u;
}

/* ============================================================================
 * 2. FireMan (type 0x0C, IDs 0x90..0x93, HP 500/1000/1500/2000, BM = RS + 0x0C)
 * ============================================================================ */

/* 0x080B7DB4 (BM 0x080B7DC0, BN4_FIREMAN): FireMan type routine ([actor+8] -> 0/4/8). */
u32 RomGbaFireManTypeRoutine(const u8 *ewram, u32 actorAddr,
                             RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[3] = { 0x080B7DD4u, 0x080B7E3Eu, 0x08010F60u };
    u8 st;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) {
        return 0u;
    }
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) != 0u || (st >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[st >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B7E3E (BM 0x080B7E4A): FireMan update dispatch over BN4_FIREMAN_STATES (0x080B7E5C, 12 entries). */
u32 RomGbaFireManUpdateDispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kStates[12] = {
        0x08010D30u, 0x08010FA6u, 0x08010D4Cu, 0x080B7E8Cu, 0x080B7EA0u, 0x080B7EB4u,
        0x080B7EC8u, 0x080EDD2Eu, 0x080F1810u, 0x080F18F4u, 0x080F19D6u, 0x080F1AACu
    };
    u8 st;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Au, 1u)) {
        return 0u;
    }
    st = ew_r8(ewram, actorAddr + 9u);
    if (st >= 12u) {
        return 0u;
    }
    target = kStates[st];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B7E8C / 0x080B7EA0 / 0x080B7EB4 (BM +0x0C): FireMan states 3/4/5 companion-dismiss guard.
 * Dismisses [actor+0x74] via 0x080CC61A when [actor+guardOff]==0, then delegates to generic state. */
u32 RomGbaFireManDismissCompanionGuard(const u8 *ewram, u32 actorAddr, u32 guardOff,
                                       RomGbaBattleActorCbFn dismissFn, void *ctx) {
    if (!ewram || !ew_ok(actorAddr, 0x78u, 4u)) {
        return 0u;
    }
    if (ew_r8(ewram, actorAddr + guardOff) == 0u) {
        if (dismissFn) {
            dismissFn(ew_r32(ewram, actorAddr + 0x74u), ctx);
        }
        return 1u;
    }
    return 0u;
}

/* 0x080B81B0 (BM 0x080B81BC, BN4_FIREMAN_POST): dismisses companion if anim [actor+0x10] != [actor+0x11]. */
u32 RomGbaFireManPostStep(const u8 *ewram, u32 actorAddr,
                          RomGbaBattleActorCbFn dismissFn, void *ctx) {
    if (!ewram || !ew_ok(actorAddr, 0x78u, 4u)) {
        return 0u;
    }
    if (ew_r8(ewram, actorAddr + 0x10u) != ew_r8(ewram, actorAddr + 0x11u)) {
        if (dismissFn) {
            dismissFn(ew_r32(ewram, actorAddr + 0x74u), ctx);
        }
        return 1u;
    }
    return 0u;
}

/* 0x080B81A0 (BM 0x080B81AC): FireMan move delay (dat_080B81AC: 30/25/20/20). */
u8 RomGbaFireManMoveDelay(const u8 *ewram, const u8 *rom, u32 romSize,
                          u32 tableAddr, u32 actorAddr) {
    static const u8 kFb[4] = { 0x1Eu, 0x19u, 0x14u, 0x14u };
    u32 tier;
    if (!ewram || !ew_ok(actorAddr + 4u, 1u, 1u)) {
        return 0u;
    }
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    return boss_rom_u8(rom, romSize, tableAddr, tier, kFb, 4u);
}

/* 0x080B7EC8 (BM 0x080B7ED4): FireMan State 6 decision dispatcher ([r6+0], 5 entries). */
u32 RomGbaFireManState6Dispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[5] = {
        0x080B7EF9u, 0x080B7FC1u, 0x080B8039u, 0x080B80BDu, 0x080B812Du
    };
    u32 r6, r7, target;
    u8 idx;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    idx = ew_r8(ewram, r6 + 0u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 5u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B7EF8 (BM 0x080B7F04): FireMan decision branch when [r6+8] >= 5 (HP<=50% & tier!=0 unlock super 0xC). */
u8 RomGbaFireManDecideAttack(u8 *ewram, u32 actorAddr, u32 rngVal) {
    u32 r6, r7;
    u16 curHp, maxHp;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    curHp = ew_r16(ewram, actorAddr + 0x24u);
    maxHp = ew_r16(ewram, actorAddr + 0x26u);
    if (curHp > (maxHp >> 1)) {
        ew_w8(ewram, r6 + 8u, 0u);
        ew_w8(ewram, r6 + 0u, 4u);
        ew_w16(ewram, r6 + 2u, 0u);
        return 4u;
    }
    if (ew_r8(ewram, r6 + 9u) >= 2u) {
        ew_w8(ewram, r6 + 9u, 0u);
        ew_w8(ewram, r6 + 0u, 0x0Cu);
        ew_w16(ewram, r6 + 2u, 0u);
        return 0x0Cu;
    }
    if (ew_r8(ewram, actorAddr + 4u) != 0u) {
        ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
    }
    if ((rngVal & 0x0Fu) <= 4u) {
        ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) - 3u));
        ew_w8(ewram, r6 + 0u, 4u);
        ew_w16(ewram, r6 + 2u, 0u);
        return 4u;
    }
    ew_w8(ewram, r6 + 8u, 0u);
    ew_w8(ewram, r6 + 0u, 8u);
    ew_w16(ewram, r6 + 2u, 0u);
    return 8u;
}

/* 0x080B7FC0 (BM 0x080B7FCC): FireMan FireArm sub-dispatcher ([r6+2] -> 7FDC/8010). */
u32 RomGbaFireManSub4Dispatch(const u8 *ewram, u32 actorAddr,
                              RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[2] = { 0x080B7FDCu, 0x080B8010u };
    u32 r6, r7, target;
    u8 idx;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    idx = ew_r8(ewram, r6 + 2u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* ============================================================================
 * 3. AquaMan (type 0x0D, IDs 0xA8..0xAB, HP 500/1000/1500/1800, BM = RS + 0x0C)
 * ============================================================================ */

/* 0x080B820C (BM 0x080B8218, BN4_AQUAMAN): AquaMan type routine ([actor+8] -> 0/4/8). */
u32 RomGbaAquaManTypeRoutine(const u8 *ewram, u32 actorAddr,
                             RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[3] = { 0x080B8230u, 0x080B8292u, 0x08010F60u };
    u8 st;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) {
        return 0u;
    }
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) != 0u || (st >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[st >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B8292 (BM 0x080B829E): AquaMan update dispatch over BN4_AQUAMAN_STATES (0x080B82A8, 11 entries). */
u32 RomGbaAquaManUpdateDispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kStates[11] = {
        0x08010D30u, 0x08010FA6u, 0x08010D4Cu, 0x08010E88u, 0x08010F08u, 0x08010FAEu,
        0x080B82D4u, 0x080F4434u, 0x080F450Eu, 0x080F45ECu, 0x080F46A0u
    };
    u8 st;
    u32 target;
    if (!ewram || !ew_ok(actorAddr, 0x0Au, 1u)) {
        return 0u;
    }
    st = ew_r8(ewram, actorAddr + 9u);
    if (st >= 11u) {
        return 0u;
    }
    target = kStates[st];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B84E0 (BM 0x080B84EC): AquaMan move delay (dat_080B84EC: 60/50/40/30). */
u8 RomGbaAquaManMoveDelay(const u8 *ewram, const u8 *rom, u32 romSize,
                          u32 tableAddr, u32 actorAddr) {
    static const u8 kFb[4] = { 0x3Cu, 0x32u, 0x28u, 0x1Eu };
    u32 tier;
    if (!ewram || !ew_ok(actorAddr + 4u, 1u, 1u)) {
        return 0u;
    }
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    return boss_rom_u8(rom, romSize, tableAddr, tier, kFb, 4u);
}

/* 0x080B82D4 (BM 0x080B82E0): AquaMan State 6 decision dispatcher ([r6+0], 3 entries). */
u32 RomGbaAquaManState6Dispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[3] = { 0x080B82FCu, 0x080B83A8u, 0x080B8418u };
    u32 r6, r7, target;
    u8 idx;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    idx = ew_r8(ewram, r6 + 0u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 3u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B83A8 (BM 0x080B83B4): AquaMan sub-4 (AquaHose) dispatcher ([r6+2] -> 83C4/83F8). */
u32 RomGbaAquaManSub4Dispatch(const u8 *ewram, u32 actorAddr,
                              RomGbaBattleDispatchFn dispatchFn, void *ctx) {
    static const u32 kTable[2] = { 0x080B83C4u, 0x080B83F8u };
    u32 r6, r7, target;
    u8 idx;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return 0u;
    }
    idx = ew_r8(ewram, r6 + 2u);
    if ((idx & 3u) != 0u || (idx >> 2) >= 2u) {
        return 0u;
    }
    target = kTable[idx >> 2];
    if (dispatchFn) {
        dispatchFn(target, actorAddr, ctx);
    }
    return target;
}

/* 0x080B837C (in 0x080B82FC): AquaMan WaterBomb action 9 setup (dat_080B8204 dmg 20/80/160/200, dat_080B8208). */
void RomGbaAquaManWaterBombSetup(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 dmgTableAddr, u32 countTableAddr,
                                 u32 actorAddr, u32 isSpecialMode,
                                 RomGbaBossSetActionFn setActionFn, void *ctx) {
    static const u8 kDmg[4] = { 0x14u, 0x50u, 0xA0u, 0xC8u };
    static const u8 kCnt[4] = { 0u, 1u, 2u, 2u };
    u32 r6, r7, tier;
    u8 cnt;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return;
    }
    ew_w8(ewram, r6 + 9u, 0u);
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    cnt = boss_rom_u8(rom, romSize, countTableAddr, tier, kCnt, 4u);
    ew_w8(ewram, r7 + 0x0Cu, isSpecialMode ? 3u : cnt);
    ew_w16(ewram, r7 + 8u, (u16)boss_rom_u8(rom, romSize, dmgTableAddr, tier, kDmg, 4u));
    ew_w16(ewram, r7 + 0x0Au, 0x1Eu);
    if (setActionFn) {
        setActionFn(9u, actorAddr, ctx);
    }
}

/* 0x080B8468 (BM 0x080B8474): AquaMan Pipe/Spout action 0xA setup (dat_080B8200 dmg, BN4_PICK16_ROWS). */
void RomGbaAquaManPipeSetup(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 dmgTableAddr, u32 pick16Addr,
                            u32 actorAddr, u32 rngVal,
                            RomGbaBossSetActionFn setActionFn, void *ctx) {
    static const u8 kDmg[4] = { 0x14u, 0x50u, 0xA0u, 0xC8u };
    static const u8 kPick16[64] = {
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,
        0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,
        0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1
    };
    u32 r6, r7, tier, slot;
    if (!boss_ai_ptrs(ewram, actorAddr, &r6, &r7)) {
        return;
    }
    ew_w8(ewram, r6 + 0u, 0u);
    tier = (u32)ew_r8(ewram, actorAddr + 4u);
    slot = rngVal & 0x0Fu;
    ew_w16(ewram, r7 + 8u, (u16)boss_rom_u8(rom, romSize, dmgTableAddr, tier, kDmg, 4u));
    ew_w16(ewram, r7 + 0x0Au, 0x1Eu);
    ew_w8(ewram, r7 + 3u, boss_rom_u8(rom, romSize, pick16Addr, (tier << 4) + slot, kPick16, 64u));
    ew_w32(ewram, r7 + 0x1Cu, actorAddr + 0x6Cu);
    if (setActionFn) {
        setActionFn(0x0Au, actorAddr, ctx);
    }
}
