/*
 * ROM-traced EWRAM + callback implementations of the battle pre-step
 * composites and their collision/status/hazard callees (cprep81, 17 functions).
 *
 * Every function traces its exact loads, stores, branches, and callee order
 * to the RS/BM disassembly.
 */
#include "core_ewram_rom.h"

static inline u32 rom81_r8(const u8 *rom, u32 romSize, u32 off)
{
    return (rom && off < romSize) ? (u32)rom[off] : 0u;
}

static inline u32 rom81_r32(const u8 *rom, u32 romSize, u32 off)
{
    if (!rom || off + 4u > romSize) {
        return 0u;
    }
    return (u32)rom[off]
         | ((u32)rom[off + 1u] << 8)
         | ((u32)rom[off + 2u] << 16)
         | ((u32)rom[off + 3u] << 24);
}

/* RS=0x080137BC, BM=0x080137BC (BN4_PRESTEP)
 * Composite pre-step runner with up to 24 callee invocations in asm order. */
void RomGbaPrestepCb(const u8 *ewram, u32 r5,
                     const struct RomGbaPrestepCalls *calls, void *ctx)
{
    u32 r7;
    u32 r4;
    if (!calls) {
        return;
    }
    if (!calls->getBattleFlags || (calls->getBattleFlags(ctx) & 1u) == 0u) {
        return;
    }
    if (calls->clearPaletteBank) {
        calls->clearPaletteBank(ctx, r5);
    }
    r7 = (ewram && ew_ok(r5 + 0x54u, 4u, 4u)) ? ew_r32(ewram, r5 + 0x54u) : 0u;
    if (calls->sub080129FC) {
        calls->sub080129FC(ctx, r5);
    }
    if (calls->sub08007A12 && calls->sub08007A12(ctx) != 0u) {
        return;
    }
    if (calls->getStatusBits && (calls->getStatusBits(ctx, r5) & 0x100u) != 0u) {
        return;
    }
    if (calls->lavaPanelStep) calls->lavaPanelStep(ctx, r5);
    if (calls->barrierStepAndAbsorb) calls->barrierStepAndAbsorb(ctx, r5);
    if (calls->poisonAndGrassStep) calls->poisonAndGrassStep(ctx, r5);
    if (calls->sub080132E6) calls->sub080132E6(ctx, r5);
    if (calls->sub0801335A) calls->sub0801335A(ctx, r5);

    r4 = (ewram && r7 != 0u && ew_ok(r7 + 0xdu, 1u, 1u)) ? ew_r8(ewram, r7 + 0xdu) : 0u;
    if ((r4 & 0xfcu) != 0u) {
        if ((r4 & 1u) != 0u) {
            u32 st = calls->getStatusBits ? calls->getStatusBits(ctx, r5) : 0u;
            if ((st & 0x40u) == 0u) {
                if (calls->setStatusFlag2) calls->setStatusFlag2(ctx, 0x100u, r5);
                if (calls->clearStatusFlag2) calls->clearStatusFlag2(ctx, 4u, r5);
            }
        } else {
            u32 st = calls->getStatusBits ? calls->getStatusBits(ctx, r5) : 0u;
            if ((st & 0x00100040u) == 0u) {
                if (calls->setStatusFlag2) calls->setStatusFlag2(ctx, 0x10u, r5);
            }
        }
    }
    if (calls->collCheckStunHit) calls->collCheckStunHit(ctx, r5);
    if (calls->sub08013470) calls->sub08013470(ctx, r5);
    if (calls->sub0801324A) calls->sub0801324A(ctx, r5);
    if (calls->sub08013288) calls->sub08013288(ctx, r5);
    if (calls->sumHitSlotsHolyPanel) calls->sumHitSlotsHolyPanel(ctx, r5);
    if (calls->sub080133C0) calls->sub080133C0(ctx, r5);
    if (calls->invisibleHit) calls->invisibleHit(ctx, r5);
    if (calls->sub08013548) calls->sub08013548(ctx, r5);
    if (calls->sub0800B0F6) calls->sub0800B0F6(ctx, r5);
}

/* RS=0x0801393E, BM=0x0801393E (BN4_STEP_BEGIN)
 * Composite step-begin runner with up to 12 callee invocations in asm order. */
void RomGbaStepBeginCb(const u8 *ewram, u32 r5,
                       const struct RomGbaStepBeginCalls *calls, void *ctx)
{
    u32 r7;
    u32 r4;
    if (!calls) {
        return;
    }
    if (!calls->getBattleFlags || (calls->getBattleFlags(ctx) & 1u) == 0u) {
        return;
    }
    if (calls->clearPaletteBank) {
        calls->clearPaletteBank(ctx, r5);
    }
    r7 = (ewram && ew_ok(r5 + 0x54u, 4u, 4u)) ? ew_r32(ewram, r5 + 0x54u) : 0u;
    if (calls->sub080129FC) {
        calls->sub080129FC(ctx, r5);
    }
    if (calls->sub08007A12 && calls->sub08007A12(ctx) != 0u) {
        return;
    }
    if (calls->getStatusBits && (calls->getStatusBits(ctx, r5) & 0x100u) != 0u) {
        return;
    }
    if (calls->lavaPanelStep) calls->lavaPanelStep(ctx, r5);
    if (calls->sub0801335A) calls->sub0801335A(ctx, r5);

    r4 = (ewram && r7 != 0u && ew_ok(r7 + 0xdu, 1u, 1u)) ? ew_r8(ewram, r7 + 0xdu) : 0u;
    if ((r4 & 0xfcu) != 0u) {
        u32 st = calls->getStatusBits ? calls->getStatusBits(ctx, r5) : 0u;
        if ((st & 0x40u) == 0u && (r4 & 1u) != 0u) {
            if (calls->setStatusFlag2) calls->setStatusFlag2(ctx, 0x100u, r5);
            if (calls->clearStatusFlag2) calls->clearStatusFlag2(ctx, 4u, r5);
        }
    }
    if (calls->sub0800AC72) calls->sub0800AC72(ctx, r5);
    if (calls->sub0800B0F6) calls->sub0800B0F6(ctx, r5);
}

/* RS=0x0801457E, BM=0x0801457E (BN4_EFFECT_PATTERN)
 * Spawns effects over a ROM pattern (dat_080125B0) or panel-mask grid (dat_08012618). */
void RomGbaEffectPatternCb(const u8 *rom, u32 romSize,
                           u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5, u32 r7,
                           const struct RomGbaEffectPatternCalls *calls, void *ctx)
{
    s32 sign = (calls && calls->sideToFacingSign) ? calls->sideToFacingSign(ctx, r4) : 1;
    if ((r3 & 0x80u) != 0u) {
        u32 maskOff = 0x012618u + ((r3 & 0x7fu) << 3);
        u32 reqMask = rom81_r32(rom, romSize, maskOff);
        u32 forbidMask = rom81_r32(rom, romSize, maskOff + 4u);
        u32 row;
        u32 col;
        for (row = 3u; row != 0u; row--) {
            for (col = 6u; col != 0u; col--) {
                if (calls && calls->panelMatch
                    && calls->panelMatch(ctx, col, row, reqMask, forbidMask) != 0u) {
                    u32 wx = 0u;
                    u32 wy = 0u;
                    if (calls->panelToWorld) calls->panelToWorld(ctx, col, row, &wx, &wy);
                    if (calls->spawnEffect) calls->spawnEffect(ctx, wx, wy, 0u, r2, r5);
                }
            }
        }
    } else if ((r3 & 0x7fu) != 0u) {
        u32 patPtr = rom81_r32(rom, romSize, 0x0125B0u + ((r3 & 0x7fu) << 2));
        u32 patOff;
        u32 guard;
        if (patPtr < 0x08000000u) {
            return;
        }
        patOff = patPtr - 0x08000000u;
        for (guard = 0u; guard < 64u; guard++) {
            s32 dx = (s32)(s8)rom81_r8(rom, romSize, patOff);
            s32 dy;
            u32 c;
            u32 r;
            if (dx == 0x7f) {
                break;
            }
            c = (u32)((s32)r0 + sign * dx);
            dy = (s32)(s8)rom81_r8(rom, romSize, patOff + 1u);
            r = (u32)((s32)r1 + dy);
            patOff += 2u;
            if (calls && calls->panelValid && calls->panelValid(ctx, c, r) != 0u) {
                u32 wx = 0u;
                u32 wy = 0u;
                if (calls->panelToWorld) calls->panelToWorld(ctx, c, r, &wx, &wy);
                if (calls->spawnEffect) calls->spawnEffect(ctx, wx, wy, r7, r2, r5);
            }
        }
    }
}

/* RS=0x0801309E, BM=0x0801309E (RomLavaPanelStep) */
void RomGbaLavaPanelStepCb(u8 *ewram, u32 r5,
                           const struct RomGbaLavaPanelStepCalls *calls, void *ctx)
{
    u32 r7;
    u32 col;
    u32 row;
    u32 panelAddr;
    u32 st;
    u32 wx = 0u;
    u32 wy = 0u;
    u32 wz = 0u;
    if (!calls || (calls->timeStop && calls->timeStop(ctx) != 0u)) {
        return;
    }
    if (!ewram || !ew_ok(r5 + 0x54u, 4u, 4u)) {
        return;
    }
    r7 = ew_r32(ewram, r5 + 0x54u);
    if (!ew_ok(r7, 0x40u, 2u)) {
        return;
    }
    if (ew_r8(ewram, r7 + 1u) == 0u || ew_r8(ewram, r7 + 2u) == 1u) {
        return;
    }
    if (calls->getStatusBits && (calls->getStatusBits(ctx, r5) & 0x20u) != 0u) {
        return;
    }
    col = ew_r8(ewram, r7 + 8u);
    row = ew_r8(ewram, r7 + 9u);
    panelAddr = calls->panelGet ? calls->panelGet(ctx, col, row) : 0u;
    if (panelAddr == 0u || !ew_ok(panelAddr, 1u, 1u) || ew_r8(ewram, panelAddr) != 8u) {
        return;
    }
    st = calls->getStatusBits ? calls->getStatusBits(ctx, r5) : 0u;
    if ((st & 0x206u) != 0u) {
        return;
    }
    if ((st & 9u) == 0u) {
        u32 shift = calls->elemWeakness ? calls->elemWeakness(ctx, ew_r8(ewram, r7 + 2u), 1u) : 0u;
        u32 dmg = 0x32u << (shift & 0x1fu);
        ew_w16(ewram, r7 + 0x2cu, ew_r16(ewram, r7 + 0x2cu) + dmg);
        ew_w16(ewram, r7 + 0x3eu, ew_r16(ewram, r7 + 0x3eu) + dmg);
        ew_w16(ewram, r7 + 0x36u, ew_r16(ewram, r7 + 0x36u) + 0x14u);
        ew_w8(ewram, r7 + 0xdu, ew_r8(ewram, r7 + 0xdu) | 3u);
    }
    col = ew_r8(ewram, r7 + 8u);
    row = ew_r8(ewram, r7 + 9u);
    if (calls->setPanelType) calls->setPanelType(ctx, col, row, 2u);
    col = ew_r8(ewram, r7 + 8u);
    row = ew_r8(ewram, r7 + 9u);
    if (calls->panelToWorld) calls->panelToWorld(ctx, col, row, &wx, &wy);
    if (calls->jitterCoords) calls->jitterCoords(ctx, 0xfu, &wx, wy, &wz);
    if (calls->spawnLavaFx) calls->spawnLavaFx(ctx, wx, wy, wz, 1u, r5);
}

/* RS=0x08012DF8, BM=0x08012DF8 (RomBarrierStepAndAbsorb) */
void RomGbaBarrierStepAndAbsorbCb(u8 *ewram, u32 r5,
                                  const struct RomGbaBarrierStepAndAbsorbCalls *calls,
                                  void *ctx)
{
    u32 r4;
    u32 r6;
    u32 total;
    u32 panelAddr;
    u32 thresh;
    if (!ewram || !ew_ok(r5 + 0x54u, 4u, 4u)) {
        return;
    }
    r4 = ew_r32(ewram, r5 + 0x54u);
    if (!ew_ok(r4, 0x58u, 4u)) {
        return;
    }
    r6 = ew_r8(ewram, r4 + 4u);
    if (r6 == 0u) {
        return;
    }
    if (r6 != 4u || ew_r16(ewram, r4 + 0x20u) != 0u) {
        if ((ew_r32(ewram, r4 + 0x50u) & 0x20u) != 0u) {
            if (r6 != 4u || ew_r16(ewram, r4 + 0x20u) != 0u) {
                ew_w8(ewram, r4 + 4u, 0u);
                ew_w16(ewram, r4 + 0x20u, 0u);
            }
        }
    }
    if (r6 != 4u) {
        if (!calls || !calls->timeStop || calls->timeStop(ctx) == 0u) {
            u32 t = ew_r16(ewram, r4 + 0x24u);
            if (t != 0xFFFFu) {
                s32 nt = (s32)t - 1;
                ew_w16(ewram, r4 + 0x24u, (u32)nt);
                if (nt <= 0) {
                    ew_w8(ewram, r4 + 4u, 0u);
                }
            }
        }
    } else {
        if (ew_r16(ewram, r4 + 0x20u) == 0u) {
            u32 t;
            if (calls && calls->timeStop && calls->timeStop(ctx) != 0u) {
                return;
            }
            t = ew_r16(ewram, r4 + 0x24u) + 1u;
            ew_w16(ewram, r4 + 0x24u, t);
            if ((s32)t >= 0xb4) {
                ew_w16(ewram, r4 + 0x20u, 0x96u);
            }
            return;
        }
    }
    total = ew_r16(ewram, r4 + 0x3cu) + ew_r16(ewram, r4 + 0x3eu)
          + ew_r16(ewram, r4 + 0x40u) + ew_r16(ewram, r4 + 0x42u)
          + ew_r16(ewram, r4 + 0x44u);
    panelAddr = (calls && calls->panelGet)
        ? calls->panelGet(ctx, ew_r8(ewram, r4 + 8u), ew_r8(ewram, r4 + 9u)) : 0u;
    if (panelAddr != 0u && ew_ok(panelAddr, 1u, 1u) && ew_r8(ewram, panelAddr) == 9u) {
        total = (total + 1u) >> 1;
    }
    thresh = ew_r16(ewram, r4 + 0x22u);
    if ((s32)total >= (s32)thresh) {
        s32 hp = (s32)ew_r16(ewram, r4 + 0x20u) - (s32)total;
        ew_w16(ewram, r4 + 0x20u, (u32)hp);
        if (hp <= 0) {
            if (r6 != 4u) {
                ew_w8(ewram, r4 + 4u, 0u);
            }
            ew_w16(ewram, r4 + 0x24u, 0u);
            ew_w16(ewram, r4 + 0x20u, 0u);
        }
    }
    ew_w16(ewram, r4 + 0x2au, 0u);
    ew_w16(ewram, r4 + 0x2cu, 0u);
    ew_w16(ewram, r4 + 0x2eu, 0u);
    ew_w16(ewram, r4 + 0x30u, 0u);
    ew_w16(ewram, r4 + 0x32u, 0u);
    ew_w8(ewram, r4 + 0xdu, 0u);
    ew_w8(ewram, r4 + 0xfu, 0u);
    ew_w16(ewram, r4 + 0x36u, 0u);
    ew_w16(ewram, r4 + 0x38u, 0u);
    ew_w16(ewram, r4 + 0x48u, 0u);
    ew_w16(ewram, r4 + 0x3au, 0u);
    ew_w32(ewram, r4 + 0x54u, ew_r32(ewram, r4 + 0x54u) & ~0x50u);
}

/* RS=0x08012FF2, BM=0x08012FF2 (RomBattlePoisonAndGrassStep) */
void RomGbaBattlePoisonAndGrassStepCb(u8 *ewram, u32 slAddr, u32 r5,
                                      const struct RomGbaBattlePoisonAndGrassStepCalls *calls,
                                      void *ctx)
{
    u32 r7;
    u32 panelAddr;
    u32 ptype;
    if (calls && calls->timeStop && calls->timeStop(ctx) != 0u) {
        return;
    }
    if (!ewram || !ew_ok(r5, 0x58u, 4u)) {
        return;
    }
    r7 = ew_r32(ewram, r5 + 0x54u);
    if (!ew_ok(r7, 0x36u, 2u)) {
        return;
    }
    if (ew_r8(ewram, r7 + 1u) == 0u) {
        return;
    }
    panelAddr = (calls && calls->panelGet)
        ? calls->panelGet(ctx, ew_r8(ewram, r7 + 8u), ew_r8(ewram, r7 + 9u)) : 0u;
    if (panelAddr == 0u || !ew_ok(panelAddr, 1u, 1u)) {
        return;
    }
    ptype = ew_r8(ewram, panelAddr);
    if (ptype == 4u) {
        u32 st = (calls && calls->getStatusBits) ? calls->getStatusBits(ctx, r5) : 0u;
        if ((st & 0x08000028u) == 0u) {
            s32 t = (s32)ew_r8(ewram, r7 + 6u) - 1;
            ew_w8(ewram, r7 + 6u, (u32)t);
            if (t < 0) {
                ew_w8(ewram, r7 + 6u, 6u);
                ew_w16(ewram, r7 + 0x34u, ew_r16(ewram, r7 + 0x34u) + 1u);
            }
            return;
        }
    }
    ew_w8(ewram, r7 + 6u, 0u);
    if (ptype == 6u && ew_r8(ewram, r5 + 0x17u) == 4u) {
        if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
            u32 bState = ew_r32(ewram, slAddr + 0x18u);
            if (ew_ok(bState + 0xeu, 1u, 1u) && ew_r8(ewram, bState + 0xeu) == 0u) {
                if (calls && calls->healHp) {
                    calls->healHp(ctx, 1u, r5);
                }
            }
        }
    }
}

/* RS=0x0800B08E, BM=0x0800B08E (RomBattleCollCheckStunHit) */
void RomGbaBattleCollCheckStunHitCb(u8 *ewram, u32 r5,
                                    const struct RomGbaBattleCollCheckStunHitCalls *calls,
                                    void *ctx)
{
    u32 r3;
    if (!ewram || !ew_ok(r5 + 0x54u, 4u, 4u)) {
        return;
    }
    r3 = ew_r32(ewram, r5 + 0x54u);
    if (!ew_ok(r3, 0x58u, 4u)) {
        return;
    }
    if ((ew_r32(ewram, r3 + 0x54u) & 0x40u) != 0u) {
        ew_w8(ewram, r3 + 0xfu, 0x12u);
        if (calls && calls->setStatusFlag2) calls->setStatusFlag2(ctx, 0x8000u, r5);
        if (calls && calls->clearStatusFlag2) calls->clearStatusFlag2(ctx, 6u, r5);
    }
}

/* RS=0x0800AC3A, BM=0x0800AC3A (RomBattleSumHitSlotsHolyPanel) */
void RomGbaBattleSumHitSlotsHolyPanelCb(u8 *ewram, u32 r5,
                                        const struct RomGbaBattleSumHitSlotsHolyPanelCalls *calls,
                                        void *ctx)
{
    u32 panelAddr;
    u32 holy;
    u32 r3;
    u32 sum = 0u;
    u32 i;
    u32 clamped;
    if (!ewram || !ew_ok(r5, 0x58u, 4u)) {
        return;
    }
    panelAddr = (calls && calls->panelGet)
        ? calls->panelGet(ctx, ew_r8(ewram, r5 + 0x12u), ew_r8(ewram, r5 + 0x13u)) : 0u;
    holy = (panelAddr != 0u && ew_ok(panelAddr, 1u, 1u) && ew_r8(ewram, panelAddr) == 9u) ? 1u : 0u;
    r3 = ew_r32(ewram, r5 + 0x54u);
    if (!ew_ok(r3, 0x34u, 2u)) {
        return;
    }
    for (i = 0u; i < 5u; i++) {
        u32 v = (ew_r16(ewram, r3 + 0x2au + (i << 1)) + holy) >> holy;
        ew_w16(ewram, r3 + 0x2au + (i << 1), v);
        sum += v;
    }
    clamped = (calls && calls->clampDamage) ? calls->clampDamage(ctx, sum) : sum;
    r3 = ew_r32(ewram, r5 + 0x54u);
    if (ew_ok(r3 + 0x28u, 2u, 2u)) {
        ew_w16(ewram, r3 + 0x28u, clamped);
    }
}

/* RS=0x0800B0CA, BM=0x0800B0CA (RomBattleCollCheckOppositeFlag)
 * Returns 0 if opposite-side actor exists and has bit 0x2000 set, else 1. */
u32 RomGbaBattleCollCheckOppositeFlagCb(const u8 *ewram, u32 slAddr, u32 r0,
                                        const struct RomGbaBattleCollCheckOppositeFlagCalls *calls,
                                        void *ctx)
{
    u32 bState;
    u32 oppActor;
    u32 st;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return 1u;
    }
    bState = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(bState, 0x48u, 4u)) {
        return 1u;
    }
    if ((r0 ^ ew_r8(ewram, bState + 0xdu)) == 0u) {
        return 1u;
    }
    oppActor = ew_r32(ewram, bState + 0x44u);
    if (oppActor == 0u) {
        return 1u;
    }
    st = (calls && calls->getStatusBits) ? calls->getStatusBits(ctx, oppActor) : 0u;
    return ((st & 0x2000u) != 0u) ? 0u : 1u;
}

/* RS=0x0800B018, BM=0x0800B018 (RomBattleCollSetGuardTimer) */
void RomGbaBattleCollSetGuardTimerCb(u8 *ewram, u32 r0, u32 r5,
                                     const struct RomGbaBattleCollGuardTimerCalls *calls,
                                     void *ctx)
{
    u32 r1;
    if (ewram && ew_ok(r5 + 0x54u, 4u, 4u)) {
        r1 = ew_r32(ewram, r5 + 0x54u);
        if (ew_ok(r1 + 0x1cu, 2u, 2u)) {
            ew_w16(ewram, r1 + 0x1cu, r0);
        }
    }
    if (calls && calls->statusBitsOp) {
        calls->statusBitsOp(ctx, 8u, r5);
    }
}

/* RS=0x0800B026, BM=0x0800B026 (RomBattleCollClearGuardTimer) */
void RomGbaBattleCollClearGuardTimerCb(u8 *ewram, u32 r5,
                                       const struct RomGbaBattleCollGuardTimerCalls *calls,
                                       void *ctx)
{
    u32 r1;
    if (ewram && ew_ok(r5 + 0x54u, 4u, 4u)) {
        r1 = ew_r32(ewram, r5 + 0x54u);
        if (ew_ok(r1 + 0x1cu, 2u, 2u)) {
            ew_w16(ewram, r1 + 0x1cu, 0u);
        }
    }
    if (calls && calls->statusBitsOp) {
        calls->statusBitsOp(ctx, 8u, r5);
    }
}

/* RS=0x0800AFBC, BM=0x0800AFBC (RomBattleCollSetCounter) */
void RomGbaBattleCollSetCounterCb(u8 *ewram, u32 r0, u32 r5,
                                  const struct RomGbaBattleCollSetCounterCalls *calls,
                                  void *ctx)
{
    u32 r3;
    if (!ewram || !ew_ok(r5, 0x58u, 4u)) {
        return;
    }
    if (ew_r8(ewram, r5 + 1u) == 0u) {
        if (calls && calls->sub080406A4 && calls->sub080406A4(ctx) != 0u) {
            s32 emo = (calls->getEmotion) ? (s32)calls->getEmotion(ctx) : 0;
            if (emo < 0x46) {
                return;
            }
        }
    }
    r3 = ew_r32(ewram, r5 + 0x54u);
    if (ew_ok(r3 + 0xbu, 1u, 1u)) {
        ew_w8(ewram, r3 + 0xbu, r0);
    }
}

/* RS=0x0800BA66, BM=0x0800BA66 (BN4_COUNTER_WINDOW) */
void RomGbaBattleCounterWindowFramesCb(u32 r5,
                                       const struct RomGbaBattleCounterWindowFramesCalls *calls,
                                       void *ctx)
{
    s32 emo = (calls && calls->getEmotion) ? (s32)calls->getEmotion(ctx) : 0;
    if (emo >= 0x46) {
        if (calls && calls->setCounter) {
            calls->setCounter(ctx, 0x10u, r5);
        }
    }
}

/* RS=0x0800B1C0, BM=0x0800B1C0 (RomBattleResolveKnockback)
 * Returns (dx, dy, extra) in (r0, r1, r2) via out-params (returns dx). */
s32 RomGbaBattleResolveKnockback(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                 s32 *outDx, s32 *outDy, u32 *outExtra)
{
    u32 r3;
    u32 m;
    s32 sign = 1;
    u32 bits;
    u32 idx = 0u;
    u32 recOff;
    s32 dx;
    s32 dy;
    u32 extra;
    if (!ewram || !ew_ok(r5 + 0x54u, 4u, 4u)) {
        if (outDx) *outDx = 0;
        if (outDy) *outDy = 0;
        if (outExtra) *outExtra = 0u;
        return 0;
    }
    r3 = ew_r32(ewram, r5 + 0x54u);
    if (!ew_ok(r3, 0x84u, 4u)) {
        if (outDx) *outDx = 0;
        if (outDy) *outDy = 0;
        if (outExtra) *outExtra = 0u;
        return 0;
    }
    m = ew_r32(ewram, r3 + 0x54u) | ew_r32(ewram, r3 + 0x80u);
    if ((m & 0x51000000u) == 0u) {
        sign = -1;
    } else if ((m & 0xA2000000u) != 0u) {
        if (outDx) *outDx = 0;
        if (outDy) *outDy = 0;
        if (outExtra) *outExtra = 0u;
        return 0;
    }
    bits = ew_r8(ewram, r3 + 0xdu) >> 2;
    while (idx < 6u) {
        if ((bits & 1u) != 0u) {
            break;
        }
        bits >>= 1;
        idx++;
    }
    recOff = 0x00B218u + idx * 3u;
    dx = (s32)(s8)rom81_r8(rom, romSize, recOff) * sign;
    dy = (s32)(s8)rom81_r8(rom, romSize, recOff + 1u);
    extra = rom81_r8(rom, romSize, recOff + 2u);
    if (outDx) *outDx = dx;
    if (outDy) *outDy = dy;
    if (outExtra) *outExtra = extra;
    return dx;
}

/* RS=0x08012EF6, BM=0x08012EF6 (RomStatusGetCollMask)
 * Reads u32 from dat_08012660 + r1*8 + r0*4. */
u32 RomGbaStatusGetCollMask(const u8 *rom, u32 romSize, u32 r0, u32 r1)
{
    return rom81_r32(rom, romSize, 0x012660u + (r1 << 3) + (r0 << 2));
}

/* RS=0x080CDCE4, BM=0x080CDCF0 (BN4_HIT_TAKEN)
 * Returns -1 (lethal), 0 (normal/sfx), or 1 (non-lethal with r0!=0). */
s32 RomGbaBattleHitTakenCb(u8 *ewram, u32 r0, u32 r5,
                           const struct RomGbaBattleHitTakenCalls *calls, void *ctx)
{
    s32 ret = 0;
    u32 dmg;
    if (calls && calls->sub0800B0F6) {
        calls->sub0800B0F6(ctx, r5);
    }
    dmg = (calls && calls->sub0800AC20) ? calls->sub0800AC20(ctx, r5) : 0u;
    if (r0 == 0u) {
        if (ewram && ew_ok(r5 + 0x24u, 2u, 2u)) {
            s32 nhp = (s32)ew_r16(ewram, r5 + 0x24u) - (s32)dmg;
            ew_w16(ewram, r5 + 0x24u, (u32)nhp);
            if (nhp <= 0) {
                return -1;
            }
        }
    }
    if (calls && calls->clearPaletteBank) {
        calls->clearPaletteBank(ctx, r5);
    }
    if (dmg != 0u) {
        if (calls && calls->setPaletteBankMax) {
            calls->setPaletteBankMax(ctx, r5);
        }
        if (r0 != 0u) {
            ret = 1;
        } else {
            if (calls && calls->playSfx) {
                calls->playSfx(ctx, 0xc8u);
            }
            ret = 0;
        }
    }
    return ret;
}

/* RS=0x08010560, BM=0x08010560
 * Frees actor's collision record ([r5+0x54]) via 0x080124C8, then deletes object via 0x080033D4. */
void RomGbaBattleObjFreeAndDeleteCb(const u8 *ewram, u32 r5,
                                    const struct RomGbaBattleObjFreeAndDeleteCalls *calls,
                                    void *ctx)
{
    u32 collAddr = (ewram && ew_ok(r5 + 0x54u, 4u, 4u)) ? ew_r32(ewram, r5 + 0x54u) : 0u;
    if (calls && calls->freeColl080124C8) {
        calls->freeColl080124C8(ctx, collAddr);
    }
    if (calls && calls->objectDelete) {
        calls->objectDelete(ctx, r5);
    }
}
