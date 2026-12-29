/*
 * core_actor_helper_rom.c — ROM-traced EWRAM/callback C for battle actor helpers
 * (cprep92, 21 functions).
 *
 * RS/BM addresses are identical for all 21 functions (0x0800AFB0..0x0800F910).
 */

#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static inline int rom_ok(u32 addr, u32 len, u32 romSize) {
    return addr >= ROM_BASE && len <= romSize && (addr - ROM_BASE) <= romSize - len;
}
static inline u32 rom_r8(const u8 *rom, u32 a) { return rom[a - ROM_BASE]; }
static inline u32 rom_r16(const u8 *rom, u32 a) {
    return rom_r8(rom, a) | (rom_r8(rom, a + 1u) << 8);
}
static inline u32 rom_r32(const u8 *rom, u32 a) {
    return rom_r16(rom, a) | (rom_r16(rom, a + 2u) << 16);
}

/* 0x0800AFB0 (RS/BM): BN4_DIRECTION_TO
 * Stores result of 0x0800AF90 into [[r5+0x54]+0xA]. Returns r0. */
u32 RomGbaActorSetDirectionCb(u8 *ewram,
                              u32 arg0,
                              u32 actorAddr,
                              const struct RomGbaActorSetDirectionCalls *calls,
                              void *ctx) {
    u32 dir = 0u;
    if (calls && calls->computeDirection) {
        dir = calls->computeDirection(ctx, arg0, actorAddr);
    }
    if (ewram && ew_ok(actorAddr + 0x54u, 4u, 4u)) {
        u32 p54 = ew_r32(ewram, actorAddr + 0x54u);
        if (ew_ok(p54 + 0x0Au, 1u, 1u)) {
            ew_w8(ewram, p54 + 0x0Au, dir);
        }
    }
    return dir;
}

/* 0x0800B28E (RS/BM): ActorTimedStatusTick */
void RomGbaActorTimedStatusTickCb(u8 *ewram,
                                  u32 actorAddr,
                                  const struct RomGbaActorTimedStatusTickCalls *calls,
                                  void *ctx) {
    u32 timer;
    if (!ewram) return;
    if (calls && calls->isBattlePaused && calls->isBattlePaused(ctx) != 0u) {
        if (calls->onExpire) calls->onExpire(ctx, actorAddr);
        if (ew_ok(actorAddr + 0x24u, 2u, 2u)) ew_w16(ewram, actorAddr + 0x24u, 0u);
        return;
    }
    if (calls && calls->checkBattleInactive && calls->checkBattleInactive(ctx) != 0u) {
        return;
    }
    if (!ew_ok(actorAddr + 0x20u, 2u, 2u)) return;
    timer = (u32)(ew_r16(ewram, actorAddr + 0x20u) - 1u) & 0xFFFFu;
    ew_w16(ewram, actorAddr + 0x20u, timer);
    if (timer == 0u) {
        if (calls && calls->onExpire) calls->onExpire(ctx, actorAddr);
        if (ew_ok(actorAddr + 0x24u, 2u, 2u)) ew_w16(ewram, actorAddr + 0x24u, 0u);
        return;
    }
    if (timer <= 0xB4u && ((timer & 2u) != 0u)) {
        if (ew_ok(actorAddr, 1u, 1u)) {
            ew_w8(ewram, actorAddr, ew_r8(ewram, actorAddr) & ~2u);
        }
    }
}

/* 0x0800B4B0 (RS/BM): ActorPickAutoDodgePanel
 * dirTableAddr = 0x0800B540, flipTableAddr = 0x0800B550.
 * Returns col in r0 (or 0 on failure) and *outR1 = row. */
u32 RomGbaActorPickAutoDodgePanelCb(const u8 *ewram,
                                    const u8 *rom,
                                    u32 romSize,
                                    u32 dirTableAddr,
                                    u32 flipTableAddr,
                                    u32 actorAddr,
                                    const struct RomGbaActorPickAutoDodgeCalls *calls,
                                    void *ctx,
                                    u32 *outR1) {
    u32 st, idx = 0u, foundFromPad = 0u, found = 0u;
    u32 side, off, col, row;
    s32 dx, dy;

    if (!ewram || !rom || !calls) return 0u;
    if (calls->getActorVar && calls->getActorVar(ctx, actorAddr, 0x26u) != 0u) {
        return 0u;
    }
    st = calls->getActorStatusFlags ? calls->getActorStatusFlags(ctx, actorAddr) : 0u;
    if ((st & 0x1000u) == 0u && ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        u32 p58 = ew_r32(ewram, actorAddr + 0x58u);
        if (ew_ok(p58 + 0x1Cu, 2u, 2u)) {
            u32 pad = ew_r16(ewram, p58 + 0x1Cu) >> 4;
            s32 k = 3;
            while (k >= 0) {
                u32 carry = pad & 1u;
                pad >>= 1;
                if (carry != 0u) {
                    idx = (u32)k;
                    foundFromPad = 1u;
                    break;
                }
                k--;
            }
        }
    }

    if (foundFromPad) {
        u32 st2 = calls->getActorStatusFlags ? calls->getActorStatusFlags(ctx, actorAddr) : 0u;
        if ((st2 & 0x8000u) != 0u && rom_ok(flipTableAddr + idx, 1u, romSize)) {
            idx = rom_r8(rom, flipTableAddr + idx);
        }
        found = 1u;
    } else {
        u32 v = calls->getActorVar ? calls->getActorVar(ctx, actorAddr, 0x0Du) : 0u;
        if (v != 0u && v != 0xFFu) {
            u32 pad = v >> 4;
            s32 k = 3;
            while (k >= 0) {
                u32 carry = pad & 1u;
                pad >>= 1;
                if (carry != 0u) {
                    idx = (u32)k;
                    found = 1u;
                    break;
                }
                k--;
            }
        }
    }

    if (!found) return 0u;
    if (!ew_ok(actorAddr + 0x12u, 5u, 1u)) return 0u;
    side = ew_r8(ewram, actorAddr + 0x16u);
    off = (side << 3) + (idx << 1);
    if (!rom_ok(dirTableAddr + off, 2u, romSize)) return 0u;
    dx = (s32)(s8)rom_r8(rom, dirTableAddr + off);
    dy = (s32)(s8)rom_r8(rom, dirTableAddr + off + 1u);
    col = (u32)((s32)ew_r8(ewram, actorAddr + 0x12u) + dx);
    row = (u32)((s32)ew_r8(ewram, actorAddr + 0x13u) + dy);
    if (!calls->tryMoveOwnSide || calls->tryMoveOwnSide(ctx, col, row, actorAddr) == 0u) {
        return 0u;
    }
    if (outR1) *outR1 = row;
    return col;
}

/* 0x0800B590 (RS/BM): ActorSpawnEffectAheadAndClaim */
void RomGbaActorSpawnEffectAheadAndClaimCb(const u8 *ewram,
                                           u32 arg0,
                                           u32 arg1,
                                           u32 arg3,
                                           u32 actorAddr,
                                           const struct RomGbaActorSpawnEffectAheadCalls *calls,
                                           void *ctx) {
    s32 dir = 0;
    u32 col, row, val = 0u;
    if (!ewram || !ew_ok(actorAddr + 0x12u, 5u, 1u)) return;
    if (calls && calls->getActorFacingDir) {
        dir = (s32)calls->getActorFacingDir(ctx, actorAddr);
    }
    col = (u32)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
    row = ew_r8(ewram, actorAddr + 0x13u);
    if (calls && calls->spawnEffectAhead) {
        calls->spawnEffectAhead(ctx, col, row, arg3, arg0, arg1, actorAddr);
    }
    if (calls && calls->getSideVar) {
        val = calls->getSideVar(ctx, ew_r8(ewram, actorAddr + 0x16u), 6u);
    }
    if (calls && calls->claimPanel) {
        calls->claimPanel(ctx, col, row, val, actorAddr);
    }
}

/* 0x0800B5DA (RS/BM): ActorDispatchChargeKind
 * tableAddr = 0x0800B604. */
u32 RomGbaActorDispatchChargeKindCb(const u8 *rom,
                                    u32 romSize,
                                    u32 tableAddr,
                                    u32 arg0,
                                    u32 actorAddr,
                                    const struct RomGbaActorDispatchChargeKindCalls *calls,
                                    void *ctx) {
    u32 kind = 0u;
    if (!calls) return 0u;
    if (calls->getActorVar) {
        kind = calls->getActorVar(ctx, actorAddr, 0x23u);
    }
    if (kind == 0u) {
        return calls->sub_080CC614 ? calls->sub_080CC614(ctx, arg0, actorAddr) : 0u;
    }
    if (rom && rom_ok(tableAddr + (kind << 2), 4u, romSize) && calls->indirectFn) {
        u32 target = rom_r32(rom, tableAddr + (kind << 2));
        return calls->indirectFn(ctx, target, arg0, actorAddr);
    }
    return 0u;
}

/* 0x0800B7E8 (RS/BM): ActorRespawnAuraObject
 * companionsTableAddr = 0x08018068. */
void RomGbaActorRespawnAuraObjectCb(u8 *ewram,
                                    const u8 *rom,
                                    u32 romSize,
                                    u32 companionsTableAddr,
                                    u32 actorAddr,
                                    const struct RomGbaActorRespawnAuraCalls *calls,
                                    void *ctx) {
    u32 p58, oldObj, form = 0u, compId;
    if (!ewram || !rom || !ew_ok(actorAddr + 0x58u, 4u, 4u)) return;
    p58 = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(p58 + 0x48u, 4u, 4u)) return;
    oldObj = ew_r32(ewram, p58 + 0x48u);
    if (oldObj != 0u) {
        if (calls && calls->deleteObj) calls->deleteObj(ctx, oldObj);
        ew_w32(ewram, p58 + 0x48u, 0u);
    }
    if (calls && calls->getActorVar) {
        form = calls->getActorVar(ctx, actorAddr, 0x24u);
    }
    if (!rom_ok(companionsTableAddr + (form << 1), 2u, romSize)) return;
    compId = rom_r16(rom, companionsTableAddr + (form << 1));
    if (compId != 0u && calls && calls->spawnCompanion) {
        ew_w32(ewram, p58 + 0x48u, calls->spawnCompanion(ctx, compId, actorAddr));
    }
}

/* 0x0800B812 (RS/BM): ActorSpawnStatusObject
 * companionsTableAddr = 0x08018068, handlerTableAddr = 0x0800B850. */
void RomGbaActorSpawnStatusObjectCb(u8 *ewram,
                                    const u8 *rom,
                                    u32 romSize,
                                    u32 companionsTableAddr,
                                    u32 handlerTableAddr,
                                    u32 actorAddr,
                                    u32 outSlotAddr,
                                    const struct RomGbaActorSpawnStatusObjCalls *calls,
                                    void *ctx) {
    u32 kind = 0u;
    if (!ewram || !rom || !calls) return;
    if (calls->getActorVar) {
        kind = calls->getActorVar(ctx, actorAddr, 0x23u);
    }
    if (kind == 0u) {
        u32 form = 0u, compId;
        if (ew_ok(outSlotAddr, 4u, 4u)) ew_w32(ewram, outSlotAddr, 0u);
        if (calls->getActorVar) form = calls->getActorVar(ctx, actorAddr, 0x24u);
        if (rom_ok(companionsTableAddr + (form << 1), 2u, romSize)) {
            compId = rom_r16(rom, companionsTableAddr + (form << 1));
            if (compId != 0u && calls->spawnCompanion) {
                u32 obj = calls->spawnCompanion(ctx, compId + 0x10000u, actorAddr);
                if (ew_ok(outSlotAddr, 4u, 4u)) ew_w32(ewram, outSlotAddr, obj);
            }
        }
    } else {
        if (rom_ok(handlerTableAddr + (kind << 2), 4u, romSize) && calls->indirectFn) {
            u32 target = rom_r32(rom, handlerTableAddr + (kind << 2));
            calls->indirectFn(ctx, target, actorAddr, outSlotAddr);
        }
    }
}

/* 0x0800BA78 (RS/BM): ActorInputSample */
void RomGbaActorInputSampleCb(u8 *ewram,
                              u32 side,
                              const struct RomGbaActorInputSampleCalls *calls,
                              void *ctx) {
    u32 rec, cur, prev;
    if (!ewram || !calls || !calls->getSideInputRec) return;
    rec = calls->getSideInputRec(ctx, side);
    if (!ew_ok(rec + 0x1Cu, 0x10u, 2u)) return;
    if (calls->isBattlePaused && calls->isBattlePaused(ctx) != 0u) {
        ew_w16(ewram, rec + 0x1Cu, 0u);
        ew_w16(ewram, rec + 0x22u, 0u);
        ew_w16(ewram, rec + 0x1Eu, 0u);
        ew_w16(ewram, rec + 0x20u, 0u);
        return;
    }
    cur = ew_ok(0x02037C40u + side * 8u + 2u, 2u, 2u)
        ? ew_r16(ewram, 0x02037C40u + side * 8u + 2u) : 0u;
    prev = ew_r16(ewram, rec + 0x1Cu);
    ew_w16(ewram, rec + 0x22u, prev);
    ew_w16(ewram, rec + 0x1Cu, cur);
    ew_w16(ewram, rec + 0x1Eu, (~prev) & cur);
    ew_w16(ewram, rec + 0x20u, (~cur) & prev);

    if ((calls->sub_08007E46 && calls->sub_08007E46(ctx) == 0x44u) ||
        !(calls->checkBattleInactive && calls->checkBattleInactive(ctx) != 0u)) {
        ew_w16(ewram, rec + 0x2Au, 0u);
        ew_w16(ewram, rec + 0x24u, 0u);
        ew_w16(ewram, rec + 0x26u, 0u);
        ew_w16(ewram, rec + 0x28u, 0u);
    } else {
        u32 prev2 = ew_r16(ewram, rec + 0x24u);
        ew_w16(ewram, rec + 0x2Au, prev2);
        ew_w16(ewram, rec + 0x24u, cur);
        ew_w16(ewram, rec + 0x26u, (~prev2) & cur);
        ew_w16(ewram, rec + 0x28u, (~cur) & prev2);
    }
}

/* 0x0800C1D6 (RS/BM): ActorFlags4CTest */
u32 RomGbaActorFlags4CTest(const u8 *ewram, u32 slAddr, u32 mask, u32 side) {
    u32 bt, actor, p58;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) return 0u;
    bt = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(bt + 0x44u + (side << 2), 4u, 4u)) return 0u;
    actor = ew_r32(ewram, bt + 0x44u + (side << 2));
    if (!ew_ok(actor + 0x58u, 4u, 4u)) return 0u;
    p58 = ew_r32(ewram, actor + 0x58u);
    if (!ew_ok(p58 + 0x4Cu, 4u, 4u)) return 0u;
    return mask & ew_r32(ewram, p58 + 0x4Cu);
}

/* 0x0800C1E8 (RS/BM): ActorFlags4CSet
 * Returns new value (left in r1; r0 preserved as mask). */
u32 RomGbaActorFlags4CSet(u8 *ewram, u32 mask, u32 actorAddr) {
    u32 p58, val;
    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) return 0u;
    p58 = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(p58 + 0x4Cu, 4u, 4u)) return 0u;
    val = ew_r32(ewram, p58 + 0x4Cu) | mask;
    ew_w32(ewram, p58 + 0x4Cu, val);
    return val;
}

/* 0x0800C780 (RS/BM): ActorStartHitReaction */
void RomGbaActorStartHitReactionCb(u8 *ewram,
                                   u32 reactionFlags,
                                   u32 actorAddr,
                                   const struct RomGbaActorStartHitReactionCalls *calls,
                                   void *ctx) {
    u32 row0 = 0u, row1 = 0u, row2 = 0u;
    u32 p58, rec, state;
    if (!ewram) return;
    if (ew_ok(actorAddr + 0x4Cu, 4u, 4u)) ew_w32(ewram, actorAddr + 0x4Cu, 0u);
    if (calls && calls->clearFlags4C) calls->clearFlags4C(ctx, 0x10u, actorAddr);
    if (calls && calls->sub_08015B9E) calls->sub_08015B9E(ctx, 0x10u);
    if (calls && calls->readNaviAttackRow && ew_ok(actorAddr + 0x16u, 1u, 1u)) {
        calls->readNaviAttackRow(ctx, ew_r8(ewram, actorAddr + 0x16u), &row0, &row1, &row2);
    }
    if (ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        p58 = ew_r32(ewram, actorAddr + 0x58u);
        rec = p58 + 0x70u;
        if (ew_ok(rec, 0x16u, 2u)) {
            ew_w32(ewram, rec + 8u, row1);
            ew_w16(ewram, rec + 6u, row2);
            ew_w16(ewram, rec + 0x14u, row0);
            ew_w8(ewram, rec + 2u, 0u);
        }
    }
    if (calls && calls->sub_08007EFA && ew_ok(actorAddr + 0x16u, 1u, 1u)) {
        if (calls->sub_08007EFA(ctx, ew_r8(ewram, actorAddr + 0x16u)) != 0u &&
            ew_ok(actorAddr + 0x58u, 4u, 4u)) {
            rec = ew_r32(ewram, actorAddr + 0x58u) + 0x70u;
            if (ew_ok(rec, 0x16u, 2u)) {
                u32 id14 = ew_r16(ewram, rec + 0x14u);
                if (id14 != 0u && calls->sub_080164B4) {
                    calls->sub_080164B4(ctx, id14, ew_r16(ewram, rec + 8u), ew_r16(ewram, rec + 6u), 1u);
                }
            }
        }
    }
    state = ((reactionFlags & 0x200u) != 0u) ? 0x38u : 0x39u;
    if (calls && calls->sub_0800C9AC) {
        calls->sub_0800C9AC(ctx, state, actorAddr);
    }
}

/* 0x0800D3FE (RS/BM): ActorRecord70Enter (+ shared body 0x0800D408 BN4_CHIP_ATTACK)
 * Returns chip byte +0xB in r0. */
u32 RomGbaActorRecord70EnterCb(u8 *ewram,
                               const u8 *rom,
                               u32 romSize,
                               u32 chipId,
                               u32 actorAddr,
                               const struct RomGbaActorRecord70EnterCalls *calls,
                               void *ctx) {
    u32 rec, chipAddr, b4;
    if (!ewram || !rom || !calls || !calls->getChipRecord) return 0u;
    if (!ew_ok(actorAddr + 0x58u, 4u, 4u)) return 0u;
    rec = ew_r32(ewram, actorAddr + 0x58u) + 0x70u;
    if (!ew_ok(rec, 0x16u, 4u)) return 0u;
    ew_w16(ewram, rec + 0x14u, chipId);
    chipAddr = calls->getChipRecord(ctx, chipId);
    if (!rom_ok(chipAddr, 0x1Cu, romSize)) return 0u;
    ew_w32(ewram, rec + 0x0Cu, rom_r32(rom, chipAddr + 0x10u));
    ew_w32(ewram, rec + 0x08u, (rom_r8(rom, chipAddr + 0x0Au) << 16) + rom_r16(rom, chipAddr + 0x1Au));
    ew_w8(ewram, rec + 0x05u, rom_r8(rom, chipAddr + 0x14u));
    ew_w16(ewram, rec + 0x06u, 0u);
    ew_w8(ewram, rec + 0x03u, rom_r8(rom, chipAddr + 0x0Cu));
    b4 = rom_r8(rom, chipAddr + 0x04u);
    ew_w8(ewram, rec + 0x02u, b4);
    ew_w8(ewram, rec + 0x04u, b4);
    return rom_r8(rom, chipAddr + 0x0Bu);
}

/* 0x0800E05C (RS/BM): BN4_FORM_STATE
 * formEntersTableAddr = 0x0800E0A0. */
void RomGbaActorEnterFormCb(const u8 *ewram,
                            const u8 *rom,
                            u32 romSize,
                            u32 formEntersTableAddr,
                            u32 actorAddr,
                            const struct RomGbaActorEnterFormCalls *calls,
                            void *ctx) {
    u32 slot = 0u, form = 0u;
    if (!ewram || !rom || !calls) return;
    if (calls->sub_0800D8C2) calls->sub_0800D8C2(ctx, actorAddr);
    if (calls->getSideSlot && ew_ok(actorAddr + 0x16u, 1u, 1u)) {
        slot = calls->getSideSlot(ctx, ew_r8(ewram, actorAddr + 0x16u));
    }
    if (calls->zeroFill0918) calls->zeroFill0918(ctx, slot + 0x26u, 0x0Cu);
    if (calls->getActorVar) form = calls->getActorVar(ctx, actorAddr, 0x24u);
    if (rom_ok(formEntersTableAddr + (form << 2), 4u, romSize) && calls->indirectFn) {
        u32 target = rom_r32(rom, formEntersTableAddr + (form << 2));
        calls->indirectFn(ctx, target, actorAddr);
    }
    if (calls->sub_0800BA3C) calls->sub_0800BA3C(ctx, form, actorAddr);
    if (calls->sub_0800BDAA) calls->sub_0800BDAA(ctx, actorAddr);
    if (calls->sub_0800BD48) calls->sub_0800BD48(ctx, actorAddr);
    if (calls->sub_0800BCF4) calls->sub_0800BCF4(ctx, actorAddr);
    if (calls->sub_0800C93C) calls->sub_0800C93C(ctx, actorAddr);
}

/* 0x0800E9A0 (RS/BM): SideSlotAddress */
u32 RomGbaSideSlotAddress(const u8 *ewram, u32 index, u32 actorAddr) {
    u32 side;
    if (!ewram || !ew_ok(actorAddr + 0x16u, 1u, 1u)) return 0u;
    side = ew_r8(ewram, actorAddr + 0x16u);
    return 0x020358B0u + side * 0xE0u + 0x58u + index * 0x10u;
}

/* 0x0800E9B4 (RS/BM): SideRecordReshuffle */
void RomGbaSideRecordReshuffleCb(u8 *ewram,
                                 u32 actorAddr,
                                 const struct RomGbaSideRecordReshuffleCalls *calls,
                                 void *ctx) {
    u32 side, rec, saved, cnt, cnt2;
    if (!ewram || !ew_ok(actorAddr + 0x16u, 1u, 1u)) return;
    side = ew_r8(ewram, actorAddr + 0x16u);
    rec = 0x020358B0u + side * 0xE0u;
    if (!ew_ok(rec, 0x58u, 4u)) return;
    saved = ew_r16(ewram, rec);
    ew_w16(ewram, rec, 0xFFFFu);
    cnt = ew_r32(ewram, rec + 0x54u);
    if (calls && calls->sub_08000CFC) {
        calls->sub_08000CFC(ctx, rec, cnt);
    }
    cnt2 = ew_r32(ewram, rec + 0x54u);
    if (cnt2 >= 1u && ew_ok(rec + (cnt2 - 1u) * 2u, 2u, 2u)) {
        ew_w16(ewram, rec + (cnt2 - 1u) * 2u, saved);
    }
    if (ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        u32 p58 = ew_r32(ewram, actorAddr + 0x58u);
        if (ew_ok(p58 + 0x50u, 4u, 4u)) {
            u32 q = ew_r32(ewram, p58 + 0x50u);
            if (ew_ok(q + 4u, 1u, 1u)) ew_w8(ewram, q + 4u, 0u);
        }
    }
}

/* 0x0800EAC6 (RS/BM): ActorClearQueueBlock */
void RomGbaActorClearQueueBlockCb(const u8 *ewram,
                                  u32 actorAddr,
                                  const struct RomGbaActorClearQueueBlockCalls *calls,
                                  void *ctx) {
    u32 p58, q;
    if (!ewram || !calls || !calls->zeroFill0958) return;
    if (!ew_ok(actorAddr + 0x58u, 4u, 4u)) return;
    p58 = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(p58 + 0x50u, 4u, 4u)) return;
    q = ew_r32(ewram, p58 + 0x50u);
    calls->zeroFill0958(ctx, q, 0x40u);
}

/* 0x0800EB1E (RS/BM): ActorLoadChipIntoRecord70 */
void RomGbaActorLoadChipIntoRecord70Cb(u8 *ewram,
                                       const u8 *rom,
                                       u32 romSize,
                                       u32 chipId,
                                       u32 actorAddr,
                                       const struct RomGbaActorLoadChipRec70Calls *calls,
                                       void *ctx) {
    u32 rec, chipAddr, pwr = 0u;
    if (!ewram || !rom || !calls || !calls->getChipRecord) return;
    if (!ew_ok(actorAddr + 0x58u, 4u, 4u) || !ew_ok(actorAddr + 0x16u, 1u, 1u)) return;
    rec = ew_r32(ewram, actorAddr + 0x58u) + 0x70u;
    if (!ew_ok(rec, 0x16u, 4u)) return;
    ew_w16(ewram, rec + 0x14u, chipId);
    chipAddr = calls->getChipRecord(ctx, chipId);
    if (!rom_ok(chipAddr, 0x1Cu, romSize)) return;
    ew_w16(ewram, rec + 0x0Au, rom_r8(rom, chipAddr + 0x0Au));
    ew_w16(ewram, rec + 0x02u, rom_r16(rom, chipAddr + 0x04u));
    ew_w16(ewram, rec + 0x06u, 0u);
    ew_w32(ewram, rec + 0x0Cu, rom_r32(rom, chipAddr + 0x10u));
    ew_w8(ewram, rec + 0x03u, rom_r8(rom, chipAddr + 0x0Cu));
    ew_w16(ewram, rec + 0x00u, 0u);
    ew_w8(ewram, rec + 0x04u, 0u);
    if (calls->getChipPower) {
        pwr = calls->getChipPower(ctx, ew_r16(ewram, rec + 0x14u), ew_r8(ewram, actorAddr + 0x16u));
    }
    ew_w16(ewram, rec + 0x08u, pwr);
    ew_w8(ewram, rec + 0x05u, rom_r8(rom, chipAddr + 0x14u));
    if (calls->sub_0800C9AC) {
        calls->sub_0800C9AC(ctx, rom_r8(rom, chipAddr + 0x0Bu), actorAddr);
    }
}

/* 0x0800F19C (RS/BM): TilemapRowCopyStride4 */
void RomGbaTilemapRowCopyStride4Cb(u8 *ewram,
                                   u32 dstAddr,
                                   s32 count,
                                   u32 srcAddr,
                                   s32 max,
                                   const struct RomGbaTilemapRowCopyStride4Calls *calls,
                                   void *ctx) {
    if (calls && calls->halfwordFill) {
        calls->halfwordFill(ctx, dstAddr, (u32)(count * 2), 0xFFFFu);
    }
    if (!ewram) return;
    for (;;) {
        max -= 1;
        if (max < 0) break;
        count -= 1;
        if (count < 0) break;
        if (ew_ok(srcAddr, 2u, 2u) && ew_ok(dstAddr, 2u, 2u)) {
            ew_w16(ewram, dstAddr, ew_r16(ewram, srcAddr));
        }
        srcAddr += 4u;
        dstAddr += 2u;
    }
}

/* 0x0800F780 (RS/BM): PanelSearchAheadForNthTarget
 * sideMaskTableAddr = 0x0800F834.
 * Returns r0 = picked col (or 0), *outR1 = picked row, *outR2 = last match col, *outR3 = last match row. */
u32 RomGbaPanelSearchAheadForNthTargetCb(const u8 *ewram,
                                         const u8 *rom,
                                         u32 romSize,
                                         u32 sideMaskTableAddr,
                                         u32 col,
                                         u32 row,
                                         u32 mask0,
                                         u32 mask1,
                                         s32 nth,
                                         u32 actorAddr,
                                         const struct RomGbaPanelSearchAheadCalls *calls,
                                         void *ctx,
                                         u32 *outR1,
                                         u32 *outR2,
                                         u32 *outR3) {
    u8 buf[32];
    u32 nFound = 0u, lastCol = 0u, lastRow = 0u, side, sideMask;
    s32 matchCount = 0, step = 0;
    u32 resR0 = 0u, resR1 = 0u;

    if (!ewram || !rom || !calls || !ew_ok(actorAddr + 0x16u, 1u, 1u)) {
        if (outR1) *outR1 = 0u;
        if (outR2) *outR2 = 0u;
        if (outR3) *outR3 = 0u;
        return 0u;
    }
    side = ew_r8(ewram, actorAddr + 0x16u);
    if (calls->getSideDir) {
        step = -(s32)calls->getSideDir(ctx, side);
    }
    col = (u32)((s32)col + step);
    sideMask = rom_ok(sideMaskTableAddr + (side << 2), 4u, romSize)
        ? rom_r32(rom, sideMaskTableAddr + (side << 2)) : 0u;

    for (;;) {
        u32 pflags = calls->getPanelFlags ? calls->getPanelFlags(ctx, col, row) : 0u;
        if ((pflags & sideMask) != 0u) {
            lastCol = col;
            lastRow = row;
            matchCount++;
            if (matchCount > nth) break;
        }
        if (matchCount == nth) {
            if (calls->panelTestMasks && calls->panelTestMasks(ctx, col, row, mask0, mask1) != 0u) {
                if (nFound < 32u) {
                    buf[nFound] = (u8)((col & 0xFFu) | ((row << 4) & 0xFFu));
                }
                nFound++;
            }
        }
        col = (u32)((s32)col + step);
        if (!calls->isValidPanel || calls->isValidPanel(ctx, col, row) == 0u) break;
    }

    if (nFound != 0u) {
        u32 rng = calls->getRng ? calls->getRng(ctx) : 0u;
        u32 idx = calls->biosDivMod ? calls->biosDivMod(ctx, rng, nFound) : (rng % nFound);
        u8 b = (idx < 32u) ? buf[idx] : 0u;
        resR1 = (u32)(b >> 4);
        resR0 = (u32)(b & 7u);
    }
    if (outR1) *outR1 = resR1;
    if (outR2) *outR2 = lastCol;
    if (outR3) *outR3 = lastRow;
    return resR0;
}

/* 0x0800F902 (RS/BM): PanelCollectForSide
 * tableAddr = 0x080125B0 (BN4_PANEL_PATTERNS). */
u32 RomGbaPanelCollectForSideCb(const u8 *rom,
                                u32 romSize,
                                u32 tableAddr,
                                u32 col,
                                u32 row,
                                u32 mask0,
                                u32 mask1,
                                u32 patternIdx,
                                u32 side,
                                const struct RomGbaPanelCollectCalls *calls,
                                void *ctx,
                                u32 *outR1,
                                u32 *outR2) {
    u32 patPtr;
    if (!rom || !calls || !calls->collectByPattern || !rom_ok(tableAddr + (patternIdx << 2), 4u, romSize)) {
        if (outR1) *outR1 = 0u;
        if (outR2) *outR2 = 0u;
        return 0u;
    }
    patPtr = rom_r32(rom, tableAddr + (patternIdx << 2));
    return calls->collectByPattern(ctx, col, row, mask0, mask1, patPtr, side, outR1, outR2);
}

/* 0x0800F910 (RS/BM): PanelCollectForOtherSide
 * tableAddr = 0x0801DAD0; passes side ^ 1 to 0x0800F922. */
u32 RomGbaPanelCollectForOtherSideCb(const u8 *rom,
                                     u32 romSize,
                                     u32 tableAddr,
                                     u32 col,
                                     u32 row,
                                     u32 mask0,
                                     u32 mask1,
                                     u32 patternIdx,
                                     u32 side,
                                     const struct RomGbaPanelCollectCalls *calls,
                                     void *ctx,
                                     u32 *outR1,
                                     u32 *outR2) {
    u32 patPtr;
    if (!rom || !calls || !calls->collectByPattern || !rom_ok(tableAddr + (patternIdx << 2), 4u, romSize)) {
        if (outR1) *outR1 = 0u;
        if (outR2) *outR2 = 0u;
        return 0u;
    }
    patPtr = rom_r32(rom, tableAddr + (patternIdx << 2));
    return calls->collectByPattern(ctx, col, row, mask0, mask1, patPtr, side ^ 1u, outR1, outR2);
}
