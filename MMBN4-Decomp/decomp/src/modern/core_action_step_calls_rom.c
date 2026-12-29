/*
 * ROM-traced EWRAM + callback implementations of the most-called battle action,
 * sprite-step, side-helper and HUD-dispatch functions (cprep79, 19 functions).
 *
 * Every function traces its exact loads, stores, branches and callee order to
 * the RS/BM disassembly. All `bl` and indirect calls go through callbacks in
 * `struct RomGba*Calls`.
 */
#include "core_ewram_rom.h"

static inline u32 rom_r8(const u8 *rom, u32 romSize, u32 off)
{
    return (rom && off < romSize) ? (u32)rom[off] : 0u;
}

static inline u32 rom_r32(const u8 *rom, u32 romSize, u32 off)
{
    if (!rom || off + 4u > romSize) {
        return 0u;
    }
    return (u32)rom[off]
         | ((u32)rom[off + 1u] << 8)
         | ((u32)rom[off + 2u] << 16)
         | ((u32)rom[off + 3u] << 24);
}

/* RS=0x0800C9AC, BM=0x0800C9AC (BN4_SET_ACTION)
 * Leaves r0 = 0. */
void RomGbaBattleSetAction(u8 *ewram, u32 r0, u32 r5)
{
    u32 aiAddr;
    if (!ewram || !ew_ok(r5, 0x5cu, 4u)) {
        return;
    }
    ew_w8(ewram, r5 + 9u, r0);
    ew_w16(ewram, r5 + 0xau, 0u);
    aiAddr = ew_r32(ewram, r5 + 0x58u);
    if (ew_ok(aiAddr + 0x70u, 2u, 2u)) {
        ew_w16(ewram, aiAddr + 0x70u, 0u);
    }
}

/* RS=0x0800C9BA, BM=0x0800C9BA
 * Calls: 0x0800C9AC(7, r5), 0x080EB1D8(r5). */
void RomGbaBattleQueueAction7Cb(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r5,
                                const struct RomGbaBattleQueueAction7Calls *calls,
                                void *ctx)
{
    u32 aiAddr;
    u32 actAddr;
    if (!ewram || !ew_ok(r5, 0x5cu, 4u)) {
        return;
    }
    aiAddr = ew_r32(ewram, r5 + 0x58u);
    actAddr = aiAddr + 0x70u;
    if (ew_ok(actAddr, 0x1au, 2u)) {
        ew_w8(ewram, actAddr + 0x16u, r0);
        ew_w8(ewram, actAddr + 0x17u, r1);
        ew_w16(ewram, actAddr + 0x18u, r2);
    }
    if (calls && calls->setAction) {
        calls->setAction(ctx, 7u, r5);
    }
    if (calls && calls->postQueue080EB1D8) {
        calls->postQueue080EB1D8(ctx, r5);
    }
}

/* RS=0x0800C9FC, BM=0x0800C9FC (BN4_CHIP_ATTACK_END)
 * Calls: 0x0800BFC0(0x3f, r5), 0x0800BDAA(r5), 0x08012F8C(1<<22, r5).
 * Leaves r0 = 0. */
void RomGbaBattleChipAttackEndCb(u8 *ewram, u32 r5,
                                 const struct RomGbaBattleChipAttackEndCalls *calls,
                                 void *ctx)
{
    u32 aiAddr;
    u32 actAddr;
    u32 delayByte;
    if (calls && calls->aiRequestsClear) {
        calls->aiRequestsClear(ctx, 0x3fu, r5);
    }
    actAddr = 0u;
    if (ewram && ew_ok(r5, 0x5cu, 4u)) {
        aiAddr = ew_r32(ewram, r5 + 0x58u);
        actAddr = aiAddr + 0x70u;
        if (ew_ok(actAddr + 5u, 1u, 1u) && ew_ok(aiAddr + 0x3au, 2u, 2u)) {
            delayByte = ew_r8(ewram, actAddr + 5u);
            ew_w16(ewram, aiAddr + 0x3au, delayByte);
        }
    }
    if (calls && calls->clearAtkState) {
        calls->clearAtkState(ctx, r5);
    }
    if (calls && calls->clearStatusBits) {
        calls->clearStatusBits(ctx, 1u << 22, r5);
    }
    if (ewram && ew_ok(r5, 0x11u, 1u)) {
        ew_w8(ewram, r5 + 0x10u, 0u);
        ew_w8(ewram, r5 + 9u, 6u);
    }
    if (ewram && actAddr != 0u && ew_ok(actAddr, 2u, 2u)) {
        ew_w16(ewram, actAddr, 0u);
    }
}

/* RS=0x0800CA28, BM=0x0800CA28 (BN4_ATTACK_END)
 * Calls: 0x0800BFC0(0x3f, r5), 0x0800BDAA(r5), 0x08012F8C(1<<22, r5).
 * Leaves r0 = 0. */
void RomGbaBattleAttackEndCb(u8 *ewram, u32 r5, u32 r7,
                             const struct RomGbaBattleAttackEndCalls *calls,
                             void *ctx)
{
    if (calls && calls->aiRequestsClear) {
        calls->aiRequestsClear(ctx, 0x3fu, r5);
    }
    if (calls && calls->clearAtkState) {
        calls->clearAtkState(ctx, r5);
    }
    if (calls && calls->clearStatusBits) {
        calls->clearStatusBits(ctx, 1u << 22, r5);
    }
    if (ewram && ew_ok(r5, 0x11u, 1u)) {
        ew_w8(ewram, r5 + 0x10u, 0u);
        ew_w8(ewram, r5 + 9u, 6u);
    }
    if (ewram && ew_ok(r7, 2u, 2u)) {
        ew_w16(ewram, r7, 0u);
    }
}

/* RS=0x0800D78A, BM=0x0800D78A (NaviCustVarSet8)
 * Leaves r0 unchanged (off). */
void RomGbaNaviCustVarSet8(u8 *ewram, u32 slAddr, u32 off, u32 val)
{
    u32 base;
    if (!ewram || !ew_ok(slAddr + 0x78u, 4u, 4u)) {
        return;
    }
    base = ew_r32(ewram, slAddr + 0x78u);
    if (ew_ok(base + off, 1u, 1u)) {
        ew_w8(ewram, base + off, val);
    }
}

/* RS=0x080143FC, BM=0x080143FC (ObjSpriteStepT1)
 * Calls: 0x080078EC, 0x08007948, 0x08002E10, 0x0800283C, 0x0800285C. */
void RomGbaObjSpriteStepT1Cb(u8 *ewram, u32 r5,
                             const struct RomGbaObjSpriteStepT1Calls *calls,
                             void *ctx)
{
    u32 flags;
    u32 anim;
    u32 prev;
    if (calls && calls->pauseByte && calls->pauseByte(ctx) != 0u) {
        return;
    }
    if (!ewram || !ew_ok(r5, 0x58u, 4u)) {
        return;
    }
    flags = ew_r8(ewram, r5);
    if ((flags & 1u) == 0u) {
        return;
    }
    if ((flags & 8u) != 0u) {
        return;
    }
    if ((flags & 0x10u) == 0u) {
        if (calls && calls->timeStop && calls->timeStop(ctx) != 0u) {
            return;
        }
    }
    if (ew_r32(ewram, r5 + 0x54u) != 0u) {
        if (ew_r8(ewram, r5 + 0x18u) != 0u) {
            return;
        }
    }
    anim = ew_r8(ewram, r5 + 0x10u);
    prev = ew_r8(ewram, r5 + 0x11u);
    if (anim != prev) {
        if (calls && calls->setAnimIndexAlt) {
            calls->setAnimIndexAlt(ctx, anim, r5);
        }
        if (calls && calls->iwramSprite632C) {
            calls->iwramSprite632C(ctx, r5);
        }
        ew_w8(ewram, r5 + 0x11u, ew_r8(ewram, r5 + 0x10u));
    }
    if (calls && calls->spriteUpdate) {
        calls->spriteUpdate(ctx, r5);
    }
}

/* RS=0x08014446, BM=0x08014446 (BN4_T3_SPRITE_STEP)
 * Calls: 0x080078EC, 0x08002E10, 0x0800283C, 0x0800285C.
 * Note: returns early (skipping 0x0800285C) when anim != prev. */
void RomGbaObjSpriteStepT3Cb(u8 *ewram, u32 r5,
                             const struct RomGbaObjSpriteStepT3Calls *calls,
                             void *ctx)
{
    u32 flags;
    u32 anim;
    u32 prev;
    if (calls && calls->pauseByte && calls->pauseByte(ctx) != 0u) {
        return;
    }
    if (!ewram || !ew_ok(r5, 0x12u, 1u)) {
        return;
    }
    flags = ew_r8(ewram, r5);
    if ((flags & 1u) == 0u) {
        return;
    }
    if ((flags & 8u) != 0u) {
        return;
    }
    anim = ew_r8(ewram, r5 + 0x10u);
    prev = ew_r8(ewram, r5 + 0x11u);
    if (anim != prev) {
        if (calls && calls->setAnimIndexAlt) {
            calls->setAnimIndexAlt(ctx, anim, r5);
        }
        if (calls && calls->iwramSprite632C) {
            calls->iwramSprite632C(ctx, r5);
        }
        ew_w8(ewram, r5 + 0x11u, ew_r8(ewram, r5 + 0x10u));
        return;
    }
    if (calls && calls->spriteUpdate) {
        calls->spriteUpdate(ctx, r5);
    }
}

/* RS=0x080144FE, BM=0x080144FE (ObjSpriteStepActive)
 * Calls: 0x08007948, 0x08002E10, 0x0800283C, 0x0800285C. */
void RomGbaObjSpriteStepActiveCb(u8 *ewram, u32 r5,
                                 const struct RomGbaObjSpriteStepActiveCalls *calls,
                                 void *ctx)
{
    u32 anim;
    u32 prev;
    if (!ewram || !ew_ok(r5, 0x12u, 1u)) {
        return;
    }
    if ((ew_r8(ewram, r5) & 1u) == 0u) {
        return;
    }
    if (calls && calls->timeStop && calls->timeStop(ctx) != 0u) {
        return;
    }
    anim = ew_r8(ewram, r5 + 0x10u);
    prev = ew_r8(ewram, r5 + 0x11u);
    if (anim != prev) {
        if (calls && calls->setAnimIndexAlt) {
            calls->setAnimIndexAlt(ctx, anim, r5);
        }
        if (calls && calls->iwramSprite632C) {
            calls->iwramSprite632C(ctx, r5);
        }
        ew_w8(ewram, r5 + 0x11u, ew_r8(ewram, r5 + 0x10u));
    }
    if (calls && calls->spriteUpdate) {
        calls->spriteUpdate(ctx, r5);
    }
}

/* RS=0x0800AB88, BM=0x0800AB88 (falls through into 0x0800AB8A)
 * Returns r0 = -(2 * [r5+0x16] - 1) = 1 - 2*side (+1 for side 0, -1 for side 1). */
s32 RomGbaBattleActorFacingSign(const u8 *ewram, u32 r5)
{
    u32 side;
    if (!ewram || !ew_ok(r5 + 0x16u, 1u, 1u)) {
        return 1;
    }
    side = ew_r8(ewram, r5 + 0x16u);
    return (s32)(0u - ((side << 1) - 1u));
}

/* RS=0x0800AB74, BM=0x0800AB74
 * Calls: 0x0800AB20(x, y, z) -> (col, row); stores to [r5+0x12], [r5+0x13]. */
void RomGbaBattleActorSyncPanelFromWorldCb(u8 *ewram, u32 r5,
                                           const struct RomGbaBattleActorSyncPanelFromWorldCalls *calls,
                                           void *ctx)
{
    u32 x;
    u32 y;
    u32 z;
    u32 col = 0u;
    u32 row = 0u;
    if (!ewram || !ew_ok(r5, 0x40u, 4u)) {
        return;
    }
    x = ew_r32(ewram, r5 + 0x34u);
    y = ew_r32(ewram, r5 + 0x38u);
    z = ew_r32(ewram, r5 + 0x3cu);
    if (calls && calls->worldToPanel) {
        calls->worldToPanel(ctx, x, y, z, &col, &row);
    }
    ew_w8(ewram, r5 + 0x12u, col);
    ew_w8(ewram, r5 + 0x13u, row);
}

/* RS=0x0800B950, BM=0x0800B950 (BN4_NAVI_PALETTE)
 * Reads dat_0800B9B1[r0] * dat_0800B9AC[[r5+4]] from ROM and EWRAM.
 * Returns product in r0. */
u32 RomGbaNaviPaletteIndex(const u8 *ewram, const u8 *rom, u32 romSize, u32 r0, u32 r5)
{
    u32 palNum;
    u32 verIdx;
    u32 palVer;
    if (!ewram || !ew_ok(r5 + 4u, 1u, 1u)) {
        return 0u;
    }
    palNum = rom_r8(rom, romSize, 0x00B9B1u + r0);
    verIdx = ew_r8(ewram, r5 + 4u);
    palVer = rom_r8(rom, romSize, 0x00B9ACu + verIdx);
    return (palVer * palNum) & 0xFFFFFFFFu;
}

/* RS=0x08015B9E, BM=0x08015B9E
 * Dispatches handlers from dat_08015BC4 for each set bit in ([0x020363F0+0x4C] & r0). */
void RomGbaBattleHudMaskedDispatchCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r0,
                                     const struct RomGbaBattleHudDispatchCalls *calls,
                                     void *ctx)
{
    u32 mask;
    u32 tableOff = 0x015BC4u;
    if (!ewram || !ew_ok(0x020363F0u + 0x4cu, 4u, 4u)) {
        return;
    }
    mask = ew_r32(ewram, 0x020363F0u + 0x4cu) & r0;
    while (mask != 0u) {
        u32 bit = mask & 1u;
        mask >>= 1;
        if (bit != 0u) {
            u32 target = rom_r32(rom, romSize, tableOff);
            if (calls && calls->indirectFn) {
                calls->indirectFn(ctx, target, 0x020363F0u);
            }
        }
        tableOff += 4u;
    }
}

/* RS=0x08015E78, BM=0x08015E78
 * Dispatches handlers from dat_08015E9C for each set bit in r0. */
void RomGbaBattleHudDirectDispatchCb(const u8 *rom, u32 romSize, u32 r0,
                                     const struct RomGbaBattleHudDispatchCalls *calls,
                                     void *ctx)
{
    u32 mask = r0;
    u32 tableOff = 0x015E9Cu;
    while (mask != 0u) {
        u32 bit = mask & 1u;
        mask >>= 1;
        if (bit != 0u) {
            u32 target = rom_r32(rom, romSize, tableOff);
            if (calls && calls->indirectFn) {
                calls->indirectFn(ctx, target, 0x020363F0u);
            }
        }
        tableOff += 4u;
    }
}

/* RS=0x08022D8A, BM=0x08022D8E (BN4_SIDE_RECORD)
 * Returns r0 = 0x020374B0 + side * 0x1B0. */
u32 RomGbaSideRecordGet(u32 side)
{
    return 0x020374B0u + side * 0x1B0u;
}

/* RS=0x080078EC, BM=0x080078EC (BN4_PAUSE_BYTE)
 * Returns r0 = [[slAddr + 0x40] + 9] (u8). */
u32 RomGbaPauseByte(const u8 *ewram, u32 slAddr)
{
    u32 p;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 0u;
    }
    p = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(p + 9u, 1u, 1u)) {
        return 0u;
    }
    return ew_r8(ewram, p + 9u);
}

/* RS=0x08007C20, BM=0x08007C20
 * Calls: 0x080019C0 (AppearBits_Get).
 * Returns r0 = 1 if appearBits & (side ? 8 : 4) else 0. */
u32 RomGbaBattleSideCanAppearCb(u32 side,
                                const struct RomGbaBattleSideCanAppearCalls *calls,
                                void *ctx)
{
    u32 bits = 0u;
    u32 mask = (side == 0u) ? 4u : 8u;
    if (calls && calls->appearBitsGet) {
        bits = calls->appearBitsGet(ctx);
    }
    return ((bits & mask) != 0u) ? 1u : 0u;
}

/* RS=0x08007C3E, BM=0x08007C3E
 * Calls: 0x0800BFF4(side), 0x080019C0 (only when [ai+0x3A] == 0).
 * Returns r0 = 1 if side can act, else 0. */
u32 RomGbaBattleSideCanActCb(const u8 *ewram, u32 side,
                             const struct RomGbaBattleSideCanActCalls *calls,
                             void *ctx)
{
    u32 aiAddr = 0u;
    u32 bits = 0u;
    u32 mask;
    if (calls && calls->getSideAi) {
        aiAddr = calls->getSideAi(ctx, side);
    }
    if (!ewram || !ew_ok(aiAddr + 0x3au, 2u, 2u)) {
        return 0u;
    }
    if (ew_r16(ewram, aiAddr + 0x3au) != 0u) {
        return 0u;
    }
    if (calls && calls->appearBitsGet) {
        bits = calls->appearBitsGet(ctx);
    }
    mask = (side == 0u) ? 4u : 8u;
    return ((bits & mask) != 0u) ? 1u : 0u;
}

/* RS=0x0800B7AC, BM=0x0800B7AC
 * Calls: 0x0800BFEA([r5+0x16]).
 * Advances [queue] if < 5 and [queue + 2 + idx*2] != 0xFFFF. */
void RomGbaHandQueueAdvanceCb(u8 *ewram, u32 r5,
                              const struct RomGbaHandQueueAdvanceCalls *calls,
                              void *ctx)
{
    u32 side;
    u32 qAddr = 0u;
    u32 idx;
    u32 entryOff;
    if (!ewram || !ew_ok(r5 + 0x16u, 1u, 1u)) {
        return;
    }
    side = ew_r8(ewram, r5 + 0x16u);
    if (calls && calls->getHandQueue) {
        qAddr = calls->getHandQueue(ctx, side);
    }
    if (!ew_ok(qAddr, 12u, 2u)) {
        return;
    }
    idx = ew_r8(ewram, qAddr);
    if ((s32)idx >= 5) {
        return;
    }
    entryOff = (idx << 1) + 2u;
    if (ew_r16(ewram, qAddr + entryOff) == 0xFFFFu) {
        return;
    }
    ew_w8(ewram, qAddr, idx + 1u);
}

/* RS=0x0801466A, BM=0x0801466A (BN4_PAUSED_BLINK)
 * Calls: 0x08007A8C, 0x080019C0 (when [[[sl+0x18]+0x3C]+6] & 0x20). */
void RomGbaBattlePausedBlinkCb(u8 *ewram, u32 slAddr, u32 r5,
                               const struct RomGbaBattlePausedBlinkCalls *calls,
                               void *ctx)
{
    u32 p1;
    u32 p2;
    u32 flags;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u) || !ew_ok(r5, 1u, 1u)) {
        return;
    }
    p1 = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(p1 + 0x3cu, 4u, 4u)) {
        return;
    }
    p2 = ew_r32(ewram, p1 + 0x3cu);
    if (!ew_ok(p2 + 6u, 1u, 1u)) {
        return;
    }
    if ((ew_r8(ewram, p2 + 6u) & 0x20u) == 0u) {
        return;
    }
    flags = (calls && calls->getBattleFlags) ? calls->getBattleFlags(ctx) : 0u;
    if ((flags & 1u) == 0u) {
        u32 appear = (calls && calls->appearBitsGet) ? calls->appearBitsGet(ctx) : 0u;
        if ((appear & 1u) == 0u) {
            ew_w8(ewram, r5, ew_r8(ewram, r5) & ~2u);
            return;
        }
    }
    ew_w8(ewram, r5, ew_r8(ewram, r5) | 2u);
}
