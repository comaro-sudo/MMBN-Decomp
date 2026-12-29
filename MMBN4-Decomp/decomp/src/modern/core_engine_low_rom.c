/*
 * core_engine_low_rom.c — ROM-traced EWRAM/callback C for engine start-up and
 * low code_00 helpers (cprep91, 17 functions).
 *
 * RS/BM addresses are identical for all 17 functions (0x080019D0..0x0800ADA8).
 * Where RS and BM differ in ROM pointer literals (0x08001DBC), the pointers are
 * passed as parameters.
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

/* 0x080019D0 (RS/BM): SpriteFrameBuildOam
 * Returns r0 = frame ptr0; *outR1 = frame ptr1; *outR2 = piece count. */
u32 RomGbaSpriteFrameBuildOam(u8 *ewram,
                              const u8 *rom,
                              u32 romSize,
                              u32 sizeTableAddr,
                              u32 frameTblAddr,
                              u32 animFlags,
                              u32 oamDstAddr,
                              s32 x,
                              s32 y,
                              u32 pal,
                              u32 tileBase,
                              s32 tileBudget,
                              u32 *outR1,
                              u32 *outR2) {
    u32 globalFlip;
    u32 frameIdx;
    u32 hFlip, vFlip;
    s32 xSign, ySign;
    u32 palShift;
    u32 hdr, ptr0, ptr1, t2, t3, subIdx, p3, piecePtr;
    u32 dst;
    u32 count = 0u;

    if (!ewram || !rom) {
        if (outR1) *outR1 = 0u;
        if (outR2) *outR2 = 0u;
        return 0u;
    }

    globalFlip = ew_ok(0x0200A3C8u, 1u, 1u) ? ew_r8(ewram, 0x0200A3C8u) : 0u;
    frameIdx = animFlags & 0xFFu;
    hFlip = ((animFlags >> 8) & 1u) ^ globalFlip;
    xSign = (s32)((u32)(-(s32)hFlip) * 2u + 1u);
    vFlip = (animFlags >> 9) & 1u;
    ySign = (s32)((u32)(-(s32)vFlip) * 2u + 1u);
    palShift = pal << 12;

    if (!rom_ok(frameTblAddr + frameIdx * 4u, 4u, romSize)) {
        if (outR1) *outR1 = 0u;
        if (outR2) *outR2 = 0u;
        return 0u;
    }
    hdr = frameTblAddr + rom_r32(rom, frameTblAddr + frameIdx * 4u);
    if (!rom_ok(hdr, 16u, romSize)) {
        if (outR1) *outR1 = 0u;
        if (outR2) *outR2 = 0u;
        return 0u;
    }
    ptr1 = frameTblAddr + rom_r32(rom, hdr + 4u);
    ptr0 = frameTblAddr + rom_r32(rom, hdr + 0u);
    t2 = rom_r32(rom, hdr + 8u);
    if (!rom_ok(frameTblAddr + t2, 4u, romSize)) {
        if (outR1) *outR1 = ptr1;
        if (outR2) *outR2 = 0u;
        return ptr0;
    }
    t3 = rom_r32(rom, frameTblAddr + t2);
    if (!rom_ok(frameTblAddr + t2 + t3, 1u, romSize)) {
        if (outR1) *outR1 = ptr1;
        if (outR2) *outR2 = 0u;
        return ptr0;
    }
    subIdx = rom_r8(rom, frameTblAddr + t2 + t3);
    p3 = frameTblAddr + rom_r32(rom, hdr + 12u);
    if (!rom_ok(p3 + subIdx * 4u, 4u, romSize)) {
        if (outR1) *outR1 = ptr1;
        if (outR2) *outR2 = 0u;
        return ptr0;
    }
    piecePtr = p3 + rom_r32(rom, p3 + subIdx * 4u);
    dst = oamDstAddr;

    for (;;) {
        u32 b0, b3, b4, sizeCode, szOff, w, h, wAdj, hAdj;
        u32 attr01, py, px, hFlipBit, pieceFlip;
        s32 dx, dy;

        if (!rom_ok(piecePtr, 1u, romSize)) break;
        b0 = rom_r8(rom, piecePtr);
        if (b0 == 0xFFu) break;
        tileBudget -= 8;
        if (tileBudget < 0) break;
        if (!rom_ok(piecePtr, 5u, romSize) || !ew_ok(dst, 8u, 4u)) break;

        ew_w32(ewram, dst + 4u, b0 + palShift + tileBase);

        b4 = rom_r8(rom, piecePtr + 4u);
        b3 = rom_r8(rom, piecePtr + 3u);
        sizeCode = b3 & 0x0Fu;
        szOff = ((b4 << 2) + sizeCode) * 2u;
        w = rom_ok(sizeTableAddr + szOff, 2u, romSize) ? rom_r8(rom, sizeTableAddr + szOff) : 0u;
        h = rom_ok(sizeTableAddr + szOff, 2u, romSize) ? rom_r8(rom, sizeTableAddr + szOff + 1u) : 0u;
        wAdj = hFlip * w;
        hAdj = vFlip * h;

        attr01 = (b4 << 14) + (sizeCode << 30);
        dy = (s32)(s8)rom_r8(rom, piecePtr + 2u);
        py = ((u32)(dy * ySign + y - (s32)hAdj) << 23) >> 23;
        attr01 += py;

        dx = (s32)(s8)rom_r8(rom, piecePtr + 1u);
        px = ((u32)(dx * xSign + x - (s32)wAdj) << 23) >> 7;
        attr01 += px;

        hFlipBit = hFlip << 28;
        pieceFlip = (b3 & 0xF0u) << 22;
        attr01 += (hFlipBit ^ pieceFlip);
        attr01 += (vFlip << 29);

        ew_w32(ewram, dst, attr01);
        count++;
        dst += 8u;
        piecePtr += 5u;
    }

    if (outR1) *outR1 = ptr1;
    if (outR2) *outR2 = count;
    return ptr0;
}

/* 0x08001DBC (RS/BM): LoadDefaultFontAndPalette
 * RS literals: fontRomAddr=0x0869475C, palRomAddr=0x087562A8 (BM differs). */
void RomGbaLoadDefaultFontAndPaletteCb(u32 fontRomAddr,
                                       u32 palRomAddr,
                                       const struct RomGbaLoadDefaultFontCalls *calls,
                                       void *ctx) {
    if (!calls || !calls->copyByEightWords) return;
    calls->copyByEightWords(ctx, fontRomAddr, 0x0600D800u, 0x00000800u);
    calls->copyByEightWords(ctx, palRomAddr, 0x03002C30u, 0x20u);
}

/* 0x08002038 (RS/BM): TileAnim_GetScratchBuffer
 * Table at 0x08001FB8. Returns word at tableAddr + index*4. */
u32 RomGbaTileAnimGetScratchBuffer(const u8 *rom, u32 romSize, u32 tableAddr, u32 index) {
    u32 a = tableAddr + (index << 2);
    if (!rom || !rom_ok(a, 4u, romSize)) return 0u;
    return rom_r32(rom, a);
}

/* 0x0800340C (RS/BM): ObjectPool_ClearKind
 * allocMaskPtrTableAddr = 0x080030FC, poolInitDescsAddr = 0x08003444. */
void RomGbaObjectPoolClearKindCb(u8 *ewram,
                                 const u8 *rom,
                                 u32 romSize,
                                 u32 allocMaskPtrTableAddr,
                                 u32 poolInitDescsAddr,
                                 u32 kind,
                                 const struct RomGbaObjectPoolClearKindCalls *calls,
                                 void *ctx) {
    u32 maskPtrAddr, maskPtr, descAddr, fillDst, fillLen;
    u32 slotAddr, typeByte, stride, count, i;

    if (!ewram || !rom) return;
    maskPtrAddr = allocMaskPtrTableAddr + (kind << 2);
    if (rom_ok(maskPtrAddr, 4u, romSize)) {
        maskPtr = rom_r32(rom, maskPtrAddr);
        if (ew_ok(maskPtr, 4u, 4u)) {
            ew_w32(ewram, maskPtr, 0u);
        }
    }

    descAddr = poolInitDescsAddr + (kind << 4);
    if (!rom_ok(descAddr, 16u, romSize)) return;
    fillDst = rom_r32(rom, descAddr + 0u);
    fillLen = rom_r16(rom, descAddr + 8u);
    if (calls && calls->zeroFill) {
        calls->zeroFill(ctx, fillDst, fillLen);
    }

    slotAddr = rom_r32(rom, descAddr + 4u);
    typeByte = rom_r8(rom, descAddr + 10u);
    stride = rom_r8(rom, descAddr + 11u);
    count = rom_r8(rom, descAddr + 12u);
    i = 0u;
    do {
        if (ew_ok(slotAddr + 2u, 2u, 1u)) {
            ew_w8(ewram, slotAddr + 2u, typeByte);
            ew_w8(ewram, slotAddr + 3u, i);
        }
        slotAddr += stride;
        i++;
    } while ((s32)i < (s32)count);
}

/* 0x0800437A (RS/BM): ObjectKind2_ClearSpriteTileCache */
void RomGbaObjectKind2ClearSpriteTileCache(u8 *ewram) {
    u32 i;
    u32 base = 0x02006140u;
    if (!ewram) return;
    for (i = 0u; i < 16u; i++) {
        if (ew_ok(base + 0xC4u, 4u, 4u)) {
            ew_w32(ewram, base + 0xC4u, 0u);
        }
        base += 0xD8u;
    }
}

/* 0x08004928 (RS/BM): GameStateResetForNewMap */
void RomGbaGameStateResetForNewMapCb(u8 *ewram,
                                     u32 slAddr,
                                     const struct RomGbaGameStateResetCalls *calls,
                                     void *ctx) {
    u32 gs;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) return;
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (ew_ok(gs, 0x1Cu, 1u)) {
        ew_w8(ewram, gs + 0x00u, 0u);
        ew_w8(ewram, gs + 0x12u, 8u);
        ew_w8(ewram, gs + 0x13u, 0x10u);
        ew_w8(ewram, gs + 0x0Eu, 0u);
        ew_w8(ewram, gs + 0x03u, 0u);
        ew_w8(ewram, gs + 0x11u, 0u);
        ew_w8(ewram, gs + 0x09u, 0u);
        ew_w8(ewram, gs + 0x19u, 0xFFu);
        ew_w8(ewram, gs + 0x1Bu, 0u);
        ew_w8(ewram, gs + 0x1Au, 0u);
    }
    ew_w8(ewram, 0x02010C30u, 0u);
    ew_w8(ewram, 0x0200B1F0u, 0u);
    ew_w32(ewram, 0x0200B1F0u + 0x18u, 0u);
    ew_w32(ewram, 0x0200B1F0u + 0x20u, 0u);
    ew_w8(ewram, 0x0200B1F0u + 0x1Cu, 0xFFu);

    if (calls && calls->sub_080A6CDA) calls->sub_080A6CDA(ctx);
    if (calls && calls->sub_0802DA28) calls->sub_0802DA28(ctx);

    ew_w8(ewram, 0x0200A3C8u, 0u);
    ew_w8(ewram, 0x0200A190u, 0u);

    if (calls && calls->clearKind2SpriteTileCache) calls->clearKind2SpriteTileCache(ctx);
    if (calls && calls->clearEventFlagHL) {
        calls->clearEventFlagHL(ctx, 0x11u, 0x64u);
        calls->clearEventFlagHL(ctx, 0x11u, 0x7Bu);
        calls->clearEventFlagHL(ctx, 0x11u, 0x87u);
    }
    if (calls && calls->sub_0802F6F0) calls->sub_0802F6F0(ctx);
    if (calls && calls->sub_0800388E) calls->sub_0800388E(ctx);
}

/* 0x080049A8 (RS/BM): NewGameInit
 * startPosAddr = 0x08004B7C (3 words), presetFoldersAddr = 0x08017CC8. */
void RomGbaNewGameInitCb(u8 *ewram,
                         const u8 *rom,
                         u32 romSize,
                         u32 slAddr,
                         u32 startPosAddr,
                         u32 presetFoldersAddr,
                         const struct RomGbaNewGameInitCalls *calls,
                         void *ctx) {
    u32 gs, pr, gs1;
    if (!ewram || !ew_ok(slAddr + 0x40u, 8u, 4u)) return;
    gs = ew_r32(ewram, slAddr + 0x40u);
    pr = ew_r32(ewram, slAddr + 0x44u);

    if (ew_ok(gs, 0x7Cu, 4u)) {
        ew_w32(ewram, gs + 0x34u, 0u);
        ew_w16(ewram, gs + 0x0Cu, 0xFFFFu);
        ew_w32(ewram, gs + 0x74u, 0u);
        ew_w32(ewram, gs + 0x78u, 0u);
    }
    if (ew_ok(pr, 0x48u, 4u)) {
        ew_w32(ewram, pr + 0x2Cu, 0u);
        ew_w8(ewram, pr + 0x06u, 1u);
        ew_w16(ewram, pr + 0x26u, 0u);
        ew_w16(ewram, pr + 0x28u, 0u);
        ew_w16(ewram, pr + 0x38u, 0u);
    }
    if (ew_ok(gs, 0x30u, 4u)) {
        ew_w32(ewram, gs + 0x2Cu, 0u);
        ew_w8(ewram, gs + 0x18u, 0u);
    }
    if (ew_ok(pr, 0x48u, 4u)) {
        ew_w16(ewram, pr + 0x1Cu, 0u);
        ew_w16(ewram, pr + 0x1Eu, 0u);
        ew_w16(ewram, pr + 0x20u, 0u);
        ew_w16(ewram, pr + 0x22u, 0u);
        ew_w16(ewram, pr + 0x24u, 0u);
        ew_w32(ewram, pr + 0x00u, 0u);
        ew_w16(ewram, pr + 0x18u, 0u);
        ew_w8(ewram, pr + 0x04u, 0u);
        ew_w32(ewram, pr + 0x30u, 0u);
        ew_w16(ewram, pr + 0x1Au, 0u);
        ew_w8(ewram, pr + 0x0Du, 0u);
        ew_w8(ewram, pr + 0x07u, 0u);
    }
    if (ew_ok(gs, 0x24u, 4u)) {
        ew_w16(ewram, gs + 0x20u, 0x64u);
        ew_w16(ewram, gs + 0x22u, 0x64u);
        ew_w8(ewram, gs + 0x02u, 0u);
        ew_w8(ewram, gs + 0x1Cu, 0xFFu);
        ew_w8(ewram, gs + 0x1Du, 0xFFu);
        ew_w8(ewram, gs + 0x1Eu, 0xFFu);
        ew_w8(ewram, gs + 0x1Fu, 0xFFu);
    }
    if (ew_ok(pr, 0x48u, 4u)) {
        ew_w16(ewram, pr + 0x14u, 0x64u);
        ew_w16(ewram, pr + 0x16u, 0x64u);
        ew_w32(ewram, pr + 0x40u, 0u);
        ew_w32(ewram, pr + 0x44u, 0u);
        ew_w8(ewram, pr + 0x10u, 0xFFu);
        ew_w8(ewram, pr + 0x0Au, 0xFFu);
        ew_w8(ewram, pr + 0x05u, 0xFFu);
        ew_w16(ewram, pr + 0x2Au, 0u);
    }

    if (calls) {
        if (calls->clearTournaments) calls->clearTournaments(ctx);
        if (calls->sub_0804489C) calls->sub_0804489C(ctx);
        if (calls->sub_08044600) calls->sub_08044600(ctx);
        if (calls->clearAllEventFlags) calls->clearAllEventFlags(ctx);
        if (calls->clearFlagLog15C0) calls->clearFlagLog15C0(ctx);
        if (calls->sub_080251F4) calls->sub_080251F4(ctx);
        if (calls->shopStockInit) calls->shopStockInit(ctx);
        if (calls->inventoryInit) calls->inventoryInit(ctx);
    }
    if (ew_ok(gs + 0x15u, 1u, 1u)) ew_w8(ewram, gs + 0x15u, 0u);
    if (calls) {
        if (calls->sub_080A6EE6) calls->sub_080A6EE6(ctx);
        if (calls->sub_080A6F18) calls->sub_080A6F18(ctx);
        if (calls->sub_080A6F20) calls->sub_080A6F20(ctx);
        if (calls->sub_080A6F3A) calls->sub_080A6F3A(ctx);
        if (calls->sub_08047310) calls->sub_08047310(ctx);
        if (calls->sub_08042FC4) calls->sub_08042FC4(ctx);
        if (calls->sub_08047330) calls->sub_08047330(ctx);
    }
    gs1 = ew_r32(ewram, slAddr + 0x40u);
    if (ew_ok(gs1 + 0x14u, 1u, 1u)) ew_w8(ewram, gs1 + 0x14u, 0u);
    if (calls) {
        if (calls->sub_0808F410) calls->sub_0808F410(ctx);
        if (calls->sub_0809F588) calls->sub_0809F588(ctx);
        if (calls->sub_080A5270) calls->sub_080A5270(ctx);
        if (calls->sub_080037FC) calls->sub_080037FC(ctx);
        if (calls->sub_08050DB8) calls->sub_08050DB8(ctx);
        if (calls->mysteryDataInitState) calls->mysteryDataInitState(ctx);
        if (calls->mysteryDataAdvanceAll) calls->mysteryDataAdvanceAll(ctx);
        if (calls->setEventFlagPair) calls->setEventFlagPair(ctx, 0x11u, 0x7Du);
        if (calls->setEventFlagRangeHL) {
            calls->setEventFlagRangeHL(ctx, 5u, 0x3Au, 4u);
            calls->setEventFlagRangeHL(ctx, 1u, 0xA2u, 4u);
            calls->setEventFlagRangeHL(ctx, 7u, 0x95u, 6u);
            calls->setEventFlagRangeHL(ctx, 7u, 0xA1u, 3u);
            calls->setEventFlagRangeHL(ctx, 0xAu, 0x87u, 6u);
            calls->setEventFlagRangeHL(ctx, 1u, 0xCFu, 7u);
            calls->setEventFlagRangeHL(ctx, 0xAu, 0xE0u, 4u);
            calls->setEventFlagRangeHL(ctx, 0xBu, 0xCCu, 4u);
        }
        if (calls->setEventFlagPair) {
            calls->setEventFlagPair(ctx, 0xCu, 0x1Du);
            calls->setEventFlagPair(ctx, 8u, 0xD0u);
        }
        if (calls->sub_0802D734) calls->sub_0802D734(ctx, 0u);
        if (calls->modCardSlotsInit) calls->modCardSlotsInit(ctx);
        if (calls->sub_08034FC0) calls->sub_08034FC0(ctx);
        if (calls->clearEventFlagHL) calls->clearEventFlagHL(ctx, 0u, 0x2Cu);
        if (calls->mysteryDataRollAllGreen) calls->mysteryDataRollAllGreen(ctx);
        if (calls->sub_08043F34) calls->sub_08043F34(ctx);
        if (calls->sub_08006208) calls->sub_08006208(ctx);
    }

    if (ew_ok(gs, 0x70u, 4u)) {
        u32 w0 = (rom && rom_ok(startPosAddr, 12u, romSize)) ? rom_r32(rom, startPosAddr + 0u) : 0u;
        u32 w1 = (rom && rom_ok(startPosAddr, 12u, romSize)) ? rom_r32(rom, startPosAddr + 4u) : 0u;
        u32 w2 = (rom && rom_ok(startPosAddr, 12u, romSize)) ? rom_r32(rom, startPosAddr + 8u) : 0u;
        ew_w16(ewram, gs + 0x04u, 5u);
        ew_w32(ewram, gs + 0x58u, 5u);
        ew_w32(ewram, gs + 0x6Cu, 5u);
        ew_w8(ewram, gs + 0x06u, 0u);
        ew_w8(ewram, gs + 0x07u, 0u);
        ew_w32(ewram, gs + 0x38u, w0);
        ew_w32(ewram, gs + 0x48u, w0);
        ew_w32(ewram, gs + 0x5Cu, w0);
        ew_w32(ewram, gs + 0x3Cu, w1);
        ew_w32(ewram, gs + 0x4Cu, w1);
        ew_w32(ewram, gs + 0x60u, w1);
        ew_w32(ewram, gs + 0x40u, w2);
        ew_w32(ewram, gs + 0x50u, w2);
        ew_w32(ewram, gs + 0x64u, w2);
        ew_w32(ewram, gs + 0x44u, 4u);
        ew_w32(ewram, gs + 0x54u, 4u);
        ew_w32(ewram, gs + 0x68u, 4u);
    }

    if (calls) {
        if (calls->sub_08019708) calls->sub_08019708(ctx);
        if (calls->chipPackInit) calls->chipPackInit(ctx);
        if (calls->loadPresetFolder) calls->loadPresetFolder(ctx, presetFoldersAddr, 0u);
        if (calls->sub_08043098) calls->sub_08043098(ctx);
        if (calls->sub_080431FC) calls->sub_080431FC(ctx);
        if (calls->sub_08043218) calls->sub_08043218(ctx);
        if (calls->sub_0800D668) calls->sub_0800D668(ctx);
        if (calls->sub_08007FE8) calls->sub_08007FE8(ctx);
        if (calls->sub_0803C57E) calls->sub_0803C57E(ctx);
        if (calls->sub_0800E8DA) calls->sub_0800E8DA(ctx);
        if (calls->sub_0800EC4C) calls->sub_0800EC4C(ctx);
        if (calls->sub_0800EBB6) calls->sub_0800EBB6(ctx);
        if (calls->sub_080477DC) calls->sub_080477DC(ctx);
        if (calls->sub_080A0510) calls->sub_080A0510(ctx);
    }
}

/* 0x08006664 (RS/BM): BattleWorkAreaInit */
void RomGbaBattleWorkAreaInitCb(u8 *ewram,
                                u32 slAddr,
                                const struct RomGbaBattleWorkAreaInitCalls *calls,
                                void *ctx) {
    u32 bt, gs;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u) || !ew_ok(slAddr + 0x40u, 4u, 4u)) return;

    if (calls && calls->sub_080406A4) {
        if (calls->sub_080406A4(ctx) == 0u) {
            if (calls->sub_08035130) calls->sub_08035130(ctx);
        }
    }

    bt = ew_r32(ewram, slAddr + 0x18u);
    if (calls && calls->zeroFillWords) calls->zeroFillWords(ctx, bt, 0xA0u);
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (ew_ok(gs + 0x2Cu, 4u, 4u) && ew_ok(bt + 0x3Cu, 4u, 4u)) {
        ew_w32(ewram, bt + 0x3Cu, ew_r32(ewram, gs + 0x2Cu));
    }
    if (calls && calls->byteFill) calls->byteFill(ctx, bt + 0x58u, 8u, 0xFFu);
    if (ew_ok(bt + 0x1Bu, 1u, 1u)) ew_w8(ewram, bt + 0x1Bu, 1u);
    if (calls && calls->zeroFill090C) calls->zeroFill090C(ctx, 0x02037C40u, 0x10u);
    if (calls && calls->zeroFill0958) calls->zeroFill0958(ctx, 0x03000800u, 0x1800u);
    ew_w8(ewram, 0x0200A3C8u, 0u);

    if (calls) {
        if (calls->sub_080078CC) calls->sub_080078CC(ctx);
        if (calls->sub_08006A40) calls->sub_08006A40(ctx);
        if (calls->sub_080853F8) calls->sub_080853F8(ctx);
        if (calls->sub_08006AA0) calls->sub_08006AA0(ctx);
        if (calls->sub_08017AC4) calls->sub_08017AC4(ctx);
        if (calls->sub_0800B7CE) calls->sub_0800B7CE(ctx);
        if (calls->sub_0800D690) {
            calls->sub_0800D690(ctx, 0u);
            calls->sub_0800D690(ctx, 1u);
        }
        if (calls->sub_08009108) calls->sub_08009108(ctx);
        if (calls->sub_08007AA4) calls->sub_08007AA4(ctx);
        if (calls->sub_08007D68) calls->sub_08007D68(ctx);
        if (calls->sub_08007E20) calls->sub_08007E20(ctx);
        if (calls->sub_0801910C) calls->sub_0801910C(ctx);
        if (calls->sub_0800805A) calls->sub_0800805A(ctx);
        if (calls->sub_0800C67E) calls->sub_0800C67E(ctx);
        if (calls->sub_08002814) calls->sub_08002814(ctx);
        if (calls->sub_0800EF08) calls->sub_0800EF08(ctx);
        if (calls->sub_08022FA8) calls->sub_08022FA8(ctx);
        if (calls->sub_08007C6A) calls->sub_08007C6A(ctx);
        if (calls->sub_080078E2) calls->sub_080078E2(ctx);
        if (calls->sub_08022D3E) calls->sub_08022D3E(ctx);
    }

    ew_w32(ewram, 0x02037810u, 0x06014000u);
    ew_w32(ewram, 0x02037814u, 0x02037818u);
}

/* 0x080079D6 (RS/BM): BattleResultCode
 * Returns 0, 1, 2, or 7 in r0. */
u32 RomGbaBattleResultCodeCb(const u8 *ewram,
                             u32 slAddr,
                             const struct RomGbaBattleResultCodeCalls *calls,
                             void *ctx) {
    u32 bt, side;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) return 0u;
    if (calls && calls->checkBattleInactive && calls->checkBattleInactive(ctx) != 0u) {
        return 0u;
    }
    bt = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(bt, 0x0Eu, 1u)) return 0u;
    side = ew_r8(ewram, bt + 0x0Du);
    if (ew_r8(ewram, bt + 0x04u) == 0u) {
        return (side == 0u) ? 2u : 1u;
    }
    if (ew_r8(ewram, bt + 0x05u) == 0u) {
        return (side == 0u) ? 1u : 2u;
    }
    if (ew_r8(ewram, bt + 0x0Bu) != 0u) {
        return 7u;
    }
    return 0u;
}

/* 0x08007ED6 (RS/BM): BattleFlags11Clear */
void RomGbaBattleFlags11Clear(u8 *ewram, u32 slAddr, u32 mask) {
    u32 bt;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) return;
    bt = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(bt + 0x11u, 1u, 1u)) return;
    ew_w8(ewram, bt + 0x11u, ew_r8(ewram, bt + 0x11u) & ~mask);
}

/* 0x08007FB4 (RS/BM): BattleEnterState14 */
void RomGbaBattleEnterState14Cb(u8 *ewram,
                                u32 slAddr,
                                const struct RomGbaBattleEnterState14Calls *calls,
                                void *ctx) {
    u32 gs, bt, bt2, v = 0u;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u) || !ew_ok(slAddr + 0x40u, 4u, 4u)) return;
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (ew_ok(gs + 0x10u, 1u, 1u)) ew_w8(ewram, gs + 0x10u, 4u);
    if (calls && calls->sub_0800B5C4) calls->sub_0800B5C4(ctx);
    bt = ew_r32(ewram, slAddr + 0x18u);
    if (ew_ok(bt + 0x0Du, 1u, 1u)) {
        if (calls && calls->sub_0800F5BC) v = calls->sub_0800F5BC(ctx, ew_r8(ewram, bt + 0x0Du));
        if (calls && calls->sub_0800F5B0) calls->sub_0800F5B0(ctx, ew_r8(ewram, bt + 0x0Du), v);
        if (calls && calls->sub_0800F6C4) calls->sub_0800F6C4(ctx, ew_r8(ewram, bt + 0x0Du));
    }
    bt2 = ew_r32(ewram, slAddr + 0x18u);
    if (ew_ok(bt2, 4u, 2u)) {
        ew_w8(ewram, bt2 + 0x01u, 0x14u);
        ew_w16(ewram, bt2 + 0x02u, 0u);
    }
}

/* 0x0800815C (RS/BM): BattleSpawnBannerEffect */
void RomGbaBattleSpawnBannerEffectCb(const u8 *ewram,
                                     u32 slAddr,
                                     u32 col,
                                     u32 row,
                                     const struct RomGbaBattleSpawnBannerEffectCalls *calls,
                                     void *ctx) {
    u32 x = 0u, y = 0u, side = 0u, param4;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) return;
    if (calls && calls->panelToCoords) {
        calls->panelToCoords(ctx, col, row, &x, &y);
    }
    {
        u32 bt = ew_r32(ewram, slAddr + 0x18u);
        if (ew_ok(bt + 0x0Du, 1u, 1u)) side = ew_r8(ewram, bt + 0x0Du);
    }
    param4 = (side << 8) + 0x48u;
    if (calls && calls->spawnEffect) {
        calls->spawnEffect(ctx, x, y, 0x00100000u, param4);
    }
    if (calls && calls->playSfx) {
        calls->playSfx(ctx, 0x10Du);
    }
}

/* 0x08008510 (RS/BM): BattleSideValueLookup
 * Table at 0x08008524. Returns byte at tableAddr + sub_0800D772(r0, 0x23). */
u32 RomGbaBattleSideValueLookupCb(const u8 *rom,
                                  u32 romSize,
                                  u32 tableAddr,
                                  u32 side,
                                  const struct RomGbaBattleSideValueLookupCalls *calls,
                                  void *ctx) {
    u32 idx = 0u;
    if (calls && calls->getSideVar) {
        idx = calls->getSideVar(ctx, side, 0x23u);
    }
    if (!rom || !rom_ok(tableAddr + idx, 1u, romSize)) return 0u;
    return rom_r8(rom, tableAddr + idx);
}

/* 0x0800A2C0 (RS/BM): PanelCountByTypeInColumn
 * Counts rows 1..3 in col whose panel byte +1 == type. */
u32 RomGbaPanelCountByTypeInColumnCb(const u8 *ewram,
                                     u32 col,
                                     u32 type,
                                     const struct RomGbaPanelCountByTypeCalls *calls,
                                     void *ctx) {
    u32 row, count = 0u;
    if (!ewram || !calls || !calls->getPanelAddr) return 0u;
    for (row = 1u; row <= 3u; row++) {
        u32 panelAddr = calls->getPanelAddr(ctx, col, row);
        if (ew_ok(panelAddr + 1u, 1u, 1u) && ew_r8(ewram, panelAddr + 1u) == type) {
            count++;
        }
    }
    return count;
}

/* 0x0800ACAA (RS/BM): ActorScalePairByFlagBit
 * Table at 0x0800ACDC (3-byte records). Returns r0 = dir*dx; *outR1 = dy; *outR2 = extra. */
u32 RomGbaActorScalePairByFlagBitCb(const u8 *ewram,
                                    const u8 *rom,
                                    u32 romSize,
                                    u32 tableAddr,
                                    u32 actorAddr,
                                    const struct RomGbaActorScalePairCalls *calls,
                                    void *ctx,
                                    u32 *outR1,
                                    u32 *outR2) {
    s32 dir = 0;
    u32 p54, bits, k, rowAddr;
    s32 dx = 0, dy = 0;
    u32 extra = 0u;

    if (calls && calls->getActorFacingDir) {
        dir = (s32)calls->getActorFacingDir(ctx, actorAddr);
    }
    if (!ewram || !rom || !ew_ok(actorAddr + 0x54u, 4u, 4u)) {
        if (outR1) *outR1 = 0u;
        if (outR2) *outR2 = 0u;
        return 0u;
    }
    p54 = ew_r32(ewram, actorAddr + 0x54u);
    bits = ew_ok(p54 + 0x0Du, 1u, 1u) ? (ew_r8(ewram, p54 + 0x0Du) >> 2) : 0u;
    k = 0u;
    while (k < 6u) {
        u32 carry = bits & 1u;
        bits >>= 1;
        if (carry != 0u) break;
        k++;
    }
    rowAddr = tableAddr + k * 3u;
    if (rom_ok(rowAddr, 3u, romSize)) {
        dx = (s32)(s8)rom_r8(rom, rowAddr + 0u);
        dy = (s32)(s8)rom_r8(rom, rowAddr + 1u);
        extra = rom_r8(rom, rowAddr + 2u);
    }
    if (outR1) *outR1 = (u32)dy;
    if (outR2) *outR2 = extra;
    return (u32)(dx * dir);
}

/* 0x0800ACF4 (RS/BM): ActorTryMoveByTable
 * Table at 0x0800ADF0 (4 pairs of u32 masks). Returns 0 or result of 0x08009EAC. */
u32 RomGbaActorTryMoveByTableCb(const u8 *ewram,
                                const u8 *rom,
                                u32 romSize,
                                u32 tableAddr,
                                u32 col,
                                u32 row,
                                u32 actorAddr,
                                const struct RomGbaActorTryMoveTableCalls *calls,
                                void *ctx) {
    u32 flags, off, side, mask0, mask1;
    if (!ewram || !rom || !calls) return 0u;
    if (!calls->isValidPanel || calls->isValidPanel(ctx, col, row) == 0u) return 0u;
    flags = calls->getActorStatusFlags ? calls->getActorStatusFlags(ctx, actorAddr) : 0u;
    off = ((flags & 0x10u) != 0u) ? 0x10u : 0u;
    side = ew_ok(actorAddr + 0x16u, 1u, 1u) ? ew_r8(ewram, actorAddr + 0x16u) : 0u;
    off += (side << 3);
    if (!rom_ok(tableAddr + off, 8u, romSize)) return 0u;
    mask0 = rom_r32(rom, tableAddr + off);
    mask1 = rom_r32(rom, tableAddr + off + 4u);
    return calls->panelTestMasks ? calls->panelTestMasks(ctx, col, row, mask0, mask1) : 0u;
}

/* 0x0800ADA8 (RS/BM): ActorTryMoveByTableOwnSide
 * Table at 0x0800ADF0. Like 0x0800ACF4, also tests own panel with 0x08009ED8 when bit 4 is clear. */
u32 RomGbaActorTryMoveByTableOwnSideCb(const u8 *ewram,
                                       const u8 *rom,
                                       u32 romSize,
                                       u32 tableAddr,
                                       u32 col,
                                       u32 row,
                                       u32 actorAddr,
                                       const struct RomGbaActorTryMoveOwnSideCalls *calls,
                                       void *ctx) {
    u32 flags, off, side, mask0, mask1;
    if (!ewram || !rom || !calls) return 0u;
    if (!calls->isValidPanel || calls->isValidPanel(ctx, col, row) == 0u) return 0u;
    flags = calls->getActorStatusFlags ? calls->getActorStatusFlags(ctx, actorAddr) : 0u;
    if ((flags & 0x10u) != 0u) {
        off = 0x10u;
    } else {
        u32 ownCol = ew_ok(actorAddr + 0x12u, 1u, 1u) ? ew_r8(ewram, actorAddr + 0x12u) : 0u;
        u32 ownRow = ew_ok(actorAddr + 0x13u, 1u, 1u) ? ew_r8(ewram, actorAddr + 0x13u) : 0u;
        if (!calls->panelIsOwnSide || calls->panelIsOwnSide(ctx, ownCol, ownRow) == 0u) {
            off = 0x10u;
        } else {
            off = 0u;
        }
    }
    side = ew_ok(actorAddr + 0x16u, 1u, 1u) ? ew_r8(ewram, actorAddr + 0x16u) : 0u;
    off += (side << 3);
    if (!rom_ok(tableAddr + off, 8u, romSize)) return 0u;
    mask0 = rom_r32(rom, tableAddr + off);
    mask1 = rom_r32(rom, tableAddr + off + 4u);
    return calls->panelTestMasks ? calls->panelTestMasks(ctx, col, row, mask0, mask1) : 0u;
}
