/*
 * cprep98: link and trade helpers (code_03, 0x0803A894-0x0803D384).
 * EWRAM-only, ROM-traced C with callback structs for all callees and BIOS svc.
 */
#include "core_ewram_rom.h"

static u32 lt98_rom_r8(const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u) {
        u32 off = addr - 0x08000000u;
        if (off < romSize) {
            return rom[off];
        }
    }
    return 0u;
}

static u32 lt98_rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u && !(addr & 3u)) {
        u32 off = addr - 0x08000000u;
        if (off + 4u <= romSize) {
            return (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
                   ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
        }
    }
    return 0u;
}

/* RS 0x0803A894 / BM 0x0803A89C (sub_0803A894)
 * Reads input struct [sl+4]: A pressed -> SFX 0x7E, returns 1;
 * B pressed -> SFX 0x7F, returns 2; up/down repeat (0xC0) -> sub_080389CC(keys, [r5+0x12], 1, r8Val);
 * else returns 0 in r0.
 */
u32 RomGbaMenuYesNoInputCb(const u8 *ewram, u32 slAddr, u32 r8Val, u32 r5,
                           const struct RomGbaMenuYesNoInputCalls *calls, void *ctx) {
    u32 inputPtr, repeatKeys, pressedKeys;

    if (!ewram || !calls || !calls->playSoundEffect || !calls->stepList ||
        !ew_ok(slAddr + 4u, 4u, 4u) || !ew_ok(r5 + 0x12u, 2u, 2u)) {
        return 0u;
    }
    inputPtr = ew_r32(ewram, slAddr + 4u);
    if (!ew_ok(inputPtr, 6u, 2u)) {
        return 0u;
    }
    repeatKeys = ew_r16(ewram, inputPtr + 4u);
    pressedKeys = ew_r16(ewram, inputPtr + 2u);
    if ((pressedKeys & 1u) != 0u) {
        calls->playSoundEffect(ctx, 0x7Eu);
        return 1u;
    }
    if ((pressedKeys & 2u) != 0u) {
        calls->playSoundEffect(ctx, 0x7Fu);
        return 2u;
    }
    if ((repeatKeys & 0xC0u) != 0u) {
        calls->stepList(ctx, repeatKeys, ew_r16(ewram, r5 + 0x12u), 1u, r8Val);
    }
    return 0u;
}

/* RS 0x0803A9D4 / BM 0x0803A9DC (sub_0803A9D4)
 * Shuffles arguments into sub_0805397C(r3, r0, r4+r1, r2+r1, 0xB, 1, fontAddr, 0).
 * fontAddr = RS dat_086C7C50.
 */
void RomGbaMenuDrawTextRectCb(u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 fontAddr,
                              const struct RomGbaMenuDrawTextRectCalls *calls, void *ctx) {
    if (!calls || !calls->drawTextRect) {
        return;
    }
    calls->drawTextRect(ctx, r3, r0, r4 + r1, r2 + r1, 0xBu, 1u, fontAddr, 0u);
}

/* RS 0x0803AA6C / BM 0x0803AA74 (sub_0803AA6C)
 * Draws two RNG values via sub_08001B16 and takes remainders via BIOS Div (svc #6):
 * r0 = rng0 % moduliTable[tableIdx] (RS dat_0803AA98),
 * r1 = idTable[rng1 % 0x18] (RS dat_0803AAA4), written to *outR1 if non-NULL.
 */
u32 RomGbaRewardPickRandomCb(const u8 *rom, u32 romSize, u32 tableIdx,
                             u32 moduliTableAddr, u32 idTableAddr, u32 *outR1,
                             const struct RomGbaRewardPickRandomCalls *calls, void *ctx) {
    u32 mod, rng0, rem0, rng1, rem1, idVal;

    if (!calls || !calls->getPositiveRng || !calls->biosDivRem) {
        if (outR1) {
            *outR1 = 0u;
        }
        return 0u;
    }
    mod = lt98_rom_r32(rom, romSize, moduliTableAddr + (tableIdx << 2));
    rng0 = calls->getPositiveRng(ctx);
    rem0 = (u32)calls->biosDivRem(ctx, (s32)rng0, (s32)mod);
    rng1 = calls->getPositiveRng(ctx);
    rem1 = (u32)calls->biosDivRem(ctx, (s32)rng1, 0x18);
    idVal = lt98_rom_r8(rom, romSize, idTableAddr + rem1);
    if (outR1) {
        *outR1 = idVal;
    }
    return rem0;
}

/* RS 0x0803B234 / BM 0x0803B23C (sub_0803B234)
 * Clears [r5+0x50] and [r5+0x5C], calls 0x080482CC, 0x08111818(0),
 * 0x080481A8(0x42345745, modeTable[r7], 0) (RS dat_0803B270), 0x080481B8(0, 1, 2, 2),
 * and sets [r5+0x58] = 0xFF.
 */
void RomGbaLinkTradeStartSessionCb(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 r5, u32 r7, u32 modeTableAddr,
                                   const struct RomGbaLinkTradeStartSessionCalls *calls,
                                   void *ctx) {
    u32 modeMask;

    if (!ewram || !calls || !calls->linkReset || !calls->sioInit ||
        !calls->linkConfigBuf || !calls->linkStartMode || !ew_ok(r5, 0x60u, 4u)) {
        return;
    }
    ew_w32(ewram, r5 + 0x50u, 0u);
    ew_w32(ewram, r5 + 0x5Cu, 0u);
    calls->linkReset(ctx);
    calls->sioInit(ctx, 0u);
    modeMask = lt98_rom_r32(rom, romSize, modeTableAddr + (r7 << 2));
    calls->linkConfigBuf(ctx, 0x42345745u, modeMask, 0u);
    calls->linkStartMode(ctx, 0u, 1u, 2u, 2u);
    ew_w32(ewram, r5 + 0x58u, 0xFFu);
}

/* RS 0x0803B2D4 / BM 0x0803B2DC (sub_0803B2D4)
 * Clears [r5+0x50] and [r5+0x5C], calls 0x080482CC, 0x08111818(0),
 * 0x080481B8(0x10, 3, 2, 3), and sets [r5+0x58] = 0xFF.
 */
void RomGbaLinkTradeStartSessionNoBufferCb(u8 *ewram, u32 r5,
                                           const struct RomGbaLinkTradeStartSessionNoBufCalls *calls,
                                           void *ctx) {
    if (!ewram || !calls || !calls->linkReset || !calls->sioInit || !calls->linkStartMode ||
        !ew_ok(r5, 0x60u, 4u)) {
        return;
    }
    ew_w32(ewram, r5 + 0x50u, 0u);
    ew_w32(ewram, r5 + 0x5Cu, 0u);
    calls->linkReset(ctx);
    calls->sioInit(ctx, 0u);
    calls->linkStartMode(ctx, 0x10u, 3u, 2u, 3u);
    ew_w32(ewram, r5 + 0x58u, 0xFFu);
}

/* RS 0x0803B304 / BM 0x0803B30C (sub_0803B304)
 * Resets link session on r5 = [sl+0x34], calls 0x080482CC, 0x08111818(0),
 * 0x080481B8(0x10, 3, 4, 3), 0x0803D4E4(0, 0, 0x4000), sets [r5+0x58]=0xFF,
 * [0x0200A3D0+0xC]=0x3C, and sets event flag (0x11, 0x8B).
 */
void RomGbaLinkTradeAbortSessionCb(u8 *ewram, u32 slAddr,
                                   const struct RomGbaLinkTradeAbortSessionCalls *calls,
                                   void *ctx) {
    u32 r5;

    if (!ewram || !calls || !calls->linkReset || !calls->sioInit || !calls->linkStartMode ||
        !calls->sendLinkPacket || !calls->setEventFlagPair ||
        !ew_ok(slAddr + 0x34u, 4u, 4u) || !ew_ok(0x0200A3D0u + 0xCu, 2u, 2u)) {
        return;
    }
    r5 = ew_r32(ewram, slAddr + 0x34u);
    if (!ew_ok(r5, 0x60u, 4u)) {
        return;
    }
    ew_w32(ewram, r5 + 0x50u, 0u);
    ew_w32(ewram, r5 + 0x5Cu, 0u);
    calls->linkReset(ctx);
    calls->sioInit(ctx, 0u);
    calls->linkStartMode(ctx, 0x10u, 3u, 4u, 3u);
    calls->sendLinkPacket(ctx, 0u, 0u, 0x4000u);
    ew_w32(ewram, r5 + 0x58u, 0xFFu);
    ew_w16(ewram, 0x0200A3D0u + 0xCu, 0x3Cu);
    calls->setEventFlagPair(ctx, 0x11u, 0x8Bu);
}

/* RS 0x0803B844 / BM 0x0803B84C (sub_0803B844)
 * Leaf: writes 16-byte link packet at outAddr (0x0061, payload lo16, payload hi16, 5x 0x0000),
 * stores outAddr at [0x0200A3D0+0x4C], byte sum of payload at [0x0200A3D0+0x44],
 * and 0xE at [0x0200A3D0+0x20] and [0x0200A3D0+0x24] (ARM7TDMI STR masks low 2 bits of r6+2).
 */
void RomGbaLinkPacketBuild(u8 *ewram, u32 payload, u32 outAddr) {
    u32 sum, i;

    if (!ewram || !ew_ok(0x0200A3D0u, 0x50u, 4u) || !ew_ok(outAddr, 16u, 2u)) {
        return;
    }
    ew_w32(ewram, 0x0200A3D0u + 0x4Cu, outAddr);
    ew_w16(ewram, outAddr + 0u, 0x61u);
    ew_w16(ewram, outAddr + 2u, payload & 0xFFFFu);
    ew_w16(ewram, outAddr + 4u, (payload >> 16) & 0xFFFFu);
    sum = (payload & 0xFFu) + ((payload >> 8) & 0xFFu) +
          ((payload >> 16) & 0xFFu) + ((payload >> 24) & 0xFFu);
    for (i = 0u; i < 5u; i++) {
        ew_w16(ewram, outAddr + 6u + (i << 1), 0u);
    }
    ew_w32(ewram, 0x0200A3D0u + 0x44u, sum);
    ew_w32(ewram, 0x0200A3D0u + 0x20u, 0xEu);
    ew_w32(ewram, 0x0200A3D0u + 0x24u, 0xEu);
}

/* RS 0x0803BA9C / BM 0x0803BAA4 (sub_0803BA9C)
 * Scans player slots 1..4 for first where isPlayerPresent(slot) != 0 and
 * getLocalPlayerId() != slot - 1; returns base + (slot - 1) * 2 in r0, else base.
 */
u32 RomGbaLinkPlayerDataOffsetCb(u32 base,
                                 const struct RomGbaLinkPlayerDataOffsetCalls *calls, void *ctx) {
    u32 slot;

    if (!calls || !calls->isPlayerPresent || !calls->getLocalPlayerId) {
        return base;
    }
    for (slot = 1u; slot <= 4u; slot++) {
        if (calls->isPlayerPresent(ctx, slot) != 0u) {
            u32 idx = slot - 1u;
            if (calls->getLocalPlayerId(ctx) != idx) {
                return base + (idx << 1);
            }
        }
    }
    return base;
}

/* RS 0x0803BE50 / BM 0x0803BE58 (sub_0803BE50)
 * Maps full 30x20 background tilemap on BG 1 using bgTilemapAddr (RS dat_086D975C).
 */
void RomGbaLinkScreenDrawBgCb(u32 bgTilemapAddr,
                              const struct RomGbaLinkScreenDrawBgCalls *calls, void *ctx) {
    if (!calls || !calls->bgCopyTilemap1) {
        return;
    }
    calls->bgCopyTilemap1(ctx, 0u, 0u, 1u, bgTilemapAddr, 0x1Eu, 0x14u);
}

/* RS 0x0803BE6C / BM 0x0803BE74 (sub_0803BE6C)
 * Draws cursor via 0x080384E0, down arrow via 0x0803C504 if 7+[r5+0x18] < [r5+0x12],
 * and up arrow via 0x0803C4FC if [r5+0x18] != 0; writes updated anim counters (r2) back.
 */
void RomGbaLinkScreenScrollArrowsCb(u8 *ewram, u32 r5,
                                    const struct RomGbaLinkScreenScrollArrowsCalls *calls,
                                    void *ctx) {
    u32 c;

    if (!ewram || !calls || !calls->drawCursor || !calls->drawDownArrow || !calls->drawUpArrow ||
        !ew_ok(r5, 0x1Au, 2u)) {
        return;
    }
    c = calls->drawCursor(ctx, 0u, (ew_r16(ewram, r5 + 0x14u) << 4) + 0x20u,
                          ew_r8(ewram, r5 + 0xCu), 0u);
    ew_w8(ewram, r5 + 0xCu, c);
    if ((s32)(7u + ew_r16(ewram, r5 + 0x18u)) < (s32)ew_r16(ewram, r5 + 0x12u)) {
        u32 d = calls->drawDownArrow(ctx, 0x77u, 0x90u, ew_r8(ewram, r5 + 0xDu), 0u);
        ew_w8(ewram, r5 + 0xDu, d);
    }
    if (ew_r16(ewram, r5 + 0x18u) != 0u) {
        u32 e = calls->drawUpArrow(ctx, 0x77u, 0x18u, ew_r8(ewram, r5 + 0xEu), 0u);
        ew_w8(ewram, r5 + 0xEu, e);
    }
}

/* RS 0x0803CD08 / BM 0x0803CD10 (sub_0803CD08)
 * Calls 0x0803D7D0; if bit 0 of [r5+0x3E] or byte [r5+0xF] is non-zero, runs
 * 0x0803D01C, 0x0803D0A8, 0x0803D1BC and clears [r5+0xF]; then runs 0x08053FA8 and 0x08053FE4.
 */
void RomGbaTradeListTickCb(u8 *ewram, u32 r5,
                           const struct RomGbaTradeListTickCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->tickHeader || !calls->buildListTiles ||
        !calls->copyListTiles || !calls->updatePreview || !calls->runMenuSprites ||
        !calls->drawMenuSprites || !ew_ok(r5, 0x40u, 2u)) {
        return;
    }
    calls->tickHeader(ctx);
    if ((ew_r16(ewram, r5 + 0x3Eu) & 1u) != 0u || ew_r8(ewram, r5 + 0xFu) != 0u) {
        calls->buildListTiles(ctx);
        calls->copyListTiles(ctx);
        calls->updatePreview(ctx);
        ew_w8(ewram, r5 + 0xFu, 0u);
    }
    calls->runMenuSprites(ctx);
    calls->drawMenuSprites(ctx);
}

/* RS 0x0803CD36 / BM 0x0803CD3E (sub_0803CD36)
 * Draws cursor via 0x080384E0 at y = ([r5+0x1E]<<4)+0x20 and scroll bar via 0x080385FC.
 */
void RomGbaTradeListCursorDrawCb(u8 *ewram, u32 r5,
                                 const struct RomGbaTradeListCursorDrawCalls *calls, void *ctx) {
    u32 c;

    if (!ewram || !calls || !calls->drawCursor || !calls->drawScrollBar ||
        !ew_ok(r5, 0x24u, 2u)) {
        return;
    }
    c = calls->drawCursor(ctx, 0u, (ew_r16(ewram, r5 + 0x1Eu) << 4) + 0x20u,
                          ew_r8(ewram, r5 + 0xCu), 0u);
    ew_w8(ewram, r5 + 0xCu, c);
    calls->drawScrollBar(ctx, 0x90u, 0x24u, ew_r16(ewram, r5 + 0x1Cu),
                         ew_r16(ewram, r5 + 0x22u), 7u, 3u, 0x64u);
}

/* RS 0x0803CFBC / BM 0x0803CFC4 (sub_0803CFBC)
 * Maps 8x2 highlight tilemaps on BG 3 when [r5+0x34] != 0xFFFF (mark2Addr, RS dat_0803C610)
 * and when [r5+0x30] != 0xFFFF (mark1Addr, RS dat_0803C5F0).
 */
void RomGbaTradeSelectionMarksCb(const u8 *ewram, u32 r5, u32 mark1Addr, u32 mark2Addr,
                                 const struct RomGbaTradeSelectionMarksCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->bgCopyTilemap1 || !ew_ok(r5, 0x3Cu, 2u)) {
        return;
    }
    if (ew_r16(ewram, r5 + 0x34u) != 0xFFFFu) {
        u32 x = 0x13u - ew_r16(ewram, r5 + 0x3Au);
        calls->bgCopyTilemap1(ctx, x, 0xDu, 3u, mark2Addr, 8u, 2u);
    }
    if (ew_r16(ewram, r5 + 0x30u) != 0xFFFFu) {
        calls->bgCopyTilemap1(ctx, 0xBu, 6u, 3u, mark1Addr, 8u, 2u);
    }
}

/* RS 0x0803D004 / BM 0x0803D00C (sub_0803D004)
 * Clears 16x14 rect at (0xB, 6) on BG 3 via BgFillRect (0x08001E18).
 */
void RomGbaTradeHighlightClearCb(const struct RomGbaTradeHighlightClearCalls *calls, void *ctx) {
    if (!calls || !calls->bgFillRect) {
        return;
    }
    calls->bgFillRect(ctx, 0xBu, 6u, 3u, 0u, 0x10u, 0xEu);
}

/* RS 0x0803D234 / BM 0x0803D23C (sub_0803D234)
 * If r0 == 0 calls 0x08109958(r2); else calls 0x08109AB8(r0, r1, r2), then finds up to
 * three menu objects (r3, r3-1, r3-2) via 0x080540AA: sets byte +9 = 4 on the first two
 * and halfword +6 = r0 on the third.
 */
void RomGbaTradeCursorSpriteSetCb(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r3,
                                  const struct RomGbaTradeCursorSpriteSetCalls *calls, void *ctx) {
    u32 obj;

    if (!ewram || !calls || !calls->clearChipPreview || !calls->setChipPreview ||
        !calls->findMenuObj) {
        return;
    }
    if (r0 == 0u) {
        calls->clearChipPreview(ctx, r2);
        return;
    }
    calls->setChipPreview(ctx, r0, r1, r2);
    obj = calls->findMenuObj(ctx, r3);
    if (obj == 0u || !ew_ok(obj + 9u, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, obj + 9u, 4u);
    obj = calls->findMenuObj(ctx, r3 - 1u);
    if (obj == 0u || !ew_ok(obj + 9u, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, obj + 9u, 4u);
    obj = calls->findMenuObj(ctx, r3 - 2u);
    if (obj == 0u || !ew_ok(obj + 6u, 2u, 2u)) {
        return;
    }
    ew_w16(ewram, obj + 6u, r0);
}

/* RS 0x0803D2A8 / BM 0x0803D2B0 (sub_0803D2A8)
 * Clears 9x3 rect at (0x14, 6) on BG 3; if [r5+0x34] == 0xFFFF and ([[sl+0x24]] & 0x3F) < 0x20,
 * redraws markerTilemapAddr (RS dat_086DAC0C) at (0x14, 6) on BG 3.
 */
void RomGbaTradeBlinkMarkerCb(const u8 *ewram, u32 slAddr, u32 r5, u32 markerTilemapAddr,
                              const struct RomGbaTradeBlinkMarkerCalls *calls, void *ctx) {
    u32 framePtr;

    if (!ewram || !calls || !calls->bgFillRect || !calls->bgCopyTilemap1 ||
        !ew_ok(slAddr + 0x24u, 4u, 4u) || !ew_ok(r5 + 0x34u, 2u, 2u)) {
        return;
    }
    calls->bgFillRect(ctx, 0x14u, 6u, 3u, 0u, 9u, 3u);
    if (ew_r16(ewram, r5 + 0x34u) != 0xFFFFu) {
        return;
    }
    framePtr = ew_r32(ewram, slAddr + 0x24u);
    if (!ew_ok(framePtr, 2u, 2u)) {
        return;
    }
    if ((ew_r16(ewram, framePtr) & 0x3Fu) < 0x20u) {
        calls->bgCopyTilemap1(ctx, 0x14u, 6u, 3u, markerTilemapAddr, 9u, 3u);
    }
}

/* RS 0x0803D2F4 / BM 0x0803D2FC (sub_0803D2F4)
 * Calls 0x0803D344(slot): if result != 0xFF, halfword +6 == 2, and halfword +8 != 0,
 * returns 2 if bit 1 of +8 is set, else 1; otherwise returns 0 in r0.
 */
u32 RomGbaTradeEntryStateCb(const u8 *ewram, u32 slot,
                            const struct RomGbaTradeEntryStateCalls *calls, void *ctx) {
    u32 ptr, flags;

    if (!ewram || !calls || !calls->getLinkSlotPtr) {
        return 0u;
    }
    ptr = calls->getLinkSlotPtr(ctx, slot);
    if (ptr == 0xFFu || !ew_ok(ptr, 0xAu, 2u)) {
        return 0u;
    }
    if (ew_r16(ewram, ptr + 6u) != 2u) {
        return 0u;
    }
    flags = ew_r16(ewram, ptr + 8u);
    if (flags == 0u) {
        return 0u;
    }
    return ((flags & 2u) != 0u) ? 2u : 1u;
}

/* RS 0x0803D384 / BM 0x0803D38C (sub_0803D384)
 * Stores 0x08048208() at [r5+0x54], validates both copies in ptrTableAddr (RS dat_0803D4AC)
 * against magic 0x42345745 and verTableAddr (RS dat_0803D4D4), invokes 0x080487F0/0x08048818
 * when valid, and returns the active copy pointer or 0xFF in r0.
 */
u32 RomGbaSaveSlotValidateCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slot, u32 r5,
                             u32 ptrTableAddr, u32 verTableAddr,
                             const struct RomGbaSaveSlotValidateCalls *calls, void *ctx) {
    u32 r7, role, ptr0, ptr1, ver, chosen;

    if (!ewram || !calls || !calls->getLinkRole || !calls->copyPrimary || !calls->copySecondary ||
        !ew_ok(r5 + 0x54u, 4u, 4u)) {
        return 0xFFu;
    }
    r7 = slot << 2;
    role = calls->getLinkRole(ctx);
    ew_w32(ewram, r5 + 0x54u, role);
    ver = lt98_rom_r32(rom, romSize, verTableAddr + r7);

    ptr0 = lt98_rom_r32(rom, romSize, ptrTableAddr + (r7 << 1));
    if (ew_ok(ptr0, 6u, 4u) && ew_r32(ewram, ptr0) == 0x42345745u &&
        ew_r16(ewram, ptr0 + 4u) == ver) {
        calls->copyPrimary(ctx, ptr0);
    }

    ptr1 = lt98_rom_r32(rom, romSize, ptrTableAddr + (r7 << 1) + 4u);
    if (ew_ok(ptr1, 6u, 4u) && ew_r32(ewram, ptr1) == 0x42345745u &&
        ew_r16(ewram, ptr1 + 4u) == ver) {
        calls->copySecondary(ctx, ptr1);
    }

    chosen = (ew_r32(ewram, r5 + 0x54u) != 0u) ? ptr0 : ptr1;
    if (ew_ok(chosen, 6u, 4u) && ew_r32(ewram, chosen) == 0x42345745u &&
        ew_r16(ewram, chosen + 4u) == ver) {
        return chosen;
    }
    return 0xFFu;
}
