/*
 * cprep99: trade, shop and chip trader screens (code_03, 0x0803D4F4-0x0803FBF0).
 * EWRAM-only, ROM-traced C with callback structs for all callees and BIOS svc.
 */
#include "core_ewram_rom.h"

static u32 st99_rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u && !(addr & 3u)) {
        u32 off = addr - 0x08000000u;
        if (off + 4u <= romSize) {
            return (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
                   ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
        }
    }
    return 0u;
}

/* RS 0x0803D4F4 / BM 0x0803D4FC (sub_0803D4F4)
 * Writes halfwords +8/+6/+4 and magic 0x42345745 at 0x0200B720, then refreshes
 * +0xC and +0xE from sub_08111838 and sub_08111844.
 */
void RomGbaLinkSendRequestCb(u8 *ewram, u32 r0, u32 r1, u32 r2,
                             const struct RomGbaLinkSendRequestCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->readTimerA || !calls->readTimerB ||
        !ew_ok(0x0200B720u, 0x10u, 4u)) {
        return;
    }
    ew_w16(ewram, 0x0200B720u + 8u, r0);
    ew_w16(ewram, 0x0200B720u + 6u, r1);
    ew_w16(ewram, 0x0200B720u + 4u, r2);
    ew_w32(ewram, 0x0200B720u, 0x42345745u);
    ew_w16(ewram, 0x0200B720u + 0xCu, calls->readTimerA(ctx));
    ew_w16(ewram, 0x0200B720u + 0xEu, calls->readTimerB(ctx));
}

/* RS 0x0803D544 / BM 0x0803D54C (sub_0803D544)
 * Refreshes [0x0200B720+0xC] and [0x0200B720+0xE] from sub_08111838 and sub_08111844.
 */
void RomGbaLinkRefreshTimersCb(u8 *ewram,
                               const struct RomGbaLinkSendRequestCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->readTimerA || !calls->readTimerB ||
        !ew_ok(0x0200B720u, 0x10u, 4u)) {
        return;
    }
    ew_w16(ewram, 0x0200B720u + 0xCu, calls->readTimerA(ctx));
    ew_w16(ewram, 0x0200B720u + 0xEu, calls->readTimerB(ctx));
}

/* RS 0x0803D558 / BM 0x0803D560 (sub_0803D558)
 * Leaf: writes halfwords +8/+6/+4/+0xA and magic 0x42345745 at 0x0200B720.
 */
void RomGbaLinkSetRequest4(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r3) {
    if (!ewram || !ew_ok(0x0200B720u, 0xCu, 4u)) {
        return;
    }
    ew_w16(ewram, 0x0200B720u + 8u, r0);
    ew_w16(ewram, 0x0200B720u + 6u, r1);
    ew_w16(ewram, 0x0200B720u + 4u, r2);
    ew_w16(ewram, 0x0200B720u + 0xAu, r3);
    ew_w32(ewram, 0x0200B720u, 0x42345745u);
}

/* RS 0x0803D5CC / BM 0x0803D5D4 (sub_0803D5CC)
 * Calls 0x0805407C(6), opens text msgTable[msg] (RS dat_0803D634) via 0x08053F8C,
 * clears highlights via 0x0803D004, plays 0x08110C08, sets [r5+3]=0x20 and [r5+2]=0x1C.
 */
void RomGbaTradeShowMessageCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 msg, u32 r5, u32 msgTableAddr,
                              const struct RomGbaTradeShowMessageCalls *calls, void *ctx) {
    u32 msgPtr;

    if (!ewram || !calls || !calls->closeMenuObj || !calls->showMessage ||
        !calls->clearHighlights || !calls->playNotice || !ew_ok(r5, 4u, 1u)) {
        return;
    }
    calls->closeMenuObj(ctx, 6u);
    msgPtr = st99_rom_r32(rom, romSize, msgTableAddr + (msg << 2));
    calls->showMessage(ctx, msgPtr);
    calls->clearHighlights(ctx);
    calls->playNotice(ctx);
    ew_w8(ewram, r5 + 3u, 0x20u);
    ew_w8(ewram, r5 + 2u, 0x1Cu);
}

/* RS 0x0803D63C / BM 0x0803D644 (sub_0803D63C)
 * Copies 0xF00 bytes from 0x02026400 to [sl+0x50] via CopyByEightWords (0x080009A8),
 * then iterates [r5+0x1C] records at 0x0201C000 (stride 0x20, reverse order) calling
 * 0x080192BC(chipId, code) -> (r0, r3) and 0x080431CC(r0, r3).
 */
void RomGbaChipFolderReturnAllCb(const u8 *ewram, u32 slAddr, u32 r5,
                                 const struct RomGbaChipFolderReturnAllCalls *calls, void *ctx) {
    u32 dstAddr, count, cur;

    if (!ewram || !calls || !calls->copyByEightWords || !calls->returnChip ||
        !calls->recordChipReturn || !ew_ok(slAddr + 0x50u, 4u, 4u) ||
        !ew_ok(r5 + 0x1Cu, 2u, 2u)) {
        return;
    }
    dstAddr = ew_r32(ewram, slAddr + 0x50u);
    calls->copyByEightWords(ctx, 0x02026400u, dstAddr, 0xF00u);
    count = ew_r16(ewram, r5 + 0x1Cu);
    if (count == 0u) {
        return;
    }
    cur = 0x0201C000u + (count - 1u) * 0x20u;
    for (;;) {
        u32 wordVal, chipId, code, retR0, retR3 = 0u;
        if (!ew_ok(cur, 4u, 4u)) {
            break;
        }
        wordVal = ew_r32(ewram, cur) & 0xFFFFu;
        chipId = wordVal & 0x1FFu;
        code = wordVal >> 9;
        retR0 = calls->returnChip(ctx, chipId, code, &retR3);
        calls->recordChipReturn(ctx, retR0, retR3);
        if (cur == 0x0201C000u) {
            break;
        }
        cur -= 0x20u;
    }
}

/* RS 0x0803E1C8 / BM 0x0803E1D0 (sub_0803E1C8)
 * If (keys & keyMask) == 0 returns 0 (r1=0, Z=1).
 * Else saves [r5+0x18], calls 0x0803E1F4(keys, 6, 0) -> moved (r7), stores moved at [r5+0xF],
 * and if moved != 0 and [r5+0x18] changed stores scrollDir (r3) at [r5+0x10]. Returns 1 (r1=1, Z=0).
 */
u32 RomGbaListScrollOnKeyBCb(u8 *ewram, u32 keys, u32 keyMask, u32 scrollDir, u32 r5,
                             const struct RomGbaListScrollOnKeyBCalls *calls, void *ctx) {
    u32 oldScroll, moved;

    if (!ewram || !calls || !calls->scrollList || !ew_ok(r5, 0x1Au, 2u)) {
        return 0u;
    }
    if ((keys & keyMask) == 0u) {
        return 0u;
    }
    oldScroll = ew_r16(ewram, r5 + 0x18u);
    moved = calls->scrollList(ctx, keys, 6u, 0u);
    ew_w8(ewram, r5 + 0xFu, moved);
    if (moved != 0u && ew_r16(ewram, r5 + 0x18u) != oldScroll) {
        ew_w8(ewram, r5 + 0x10u, scrollDir);
    }
    return 1u;
}

/* RS 0x0803E4E4 / BM 0x0803E4EC (sub_0803E4E4)
 * Maps full background and three shop panel tilemaps via 0x08001DFC.
 * RS literals: bgAddr=dat_086D9C0C, panel1=dat_086DA56C, panel2=dat_086DA670, panel3=dat_0803D884.
 */
void RomGbaShopScreenDrawFrameCb(u32 bgAddr, u32 panel1Addr, u32 panel2Addr, u32 panel3Addr,
                                 const struct RomGbaShopScreenDrawFrameCalls *calls, void *ctx) {
    if (!calls || !calls->bgCopyTilemap1) {
        return;
    }
    calls->bgCopyTilemap1(ctx, 0u, 0u, 1u, bgAddr, 0x1Eu, 0x14u);
    calls->bgCopyTilemap1(ctx, 2u, 2u, 1u, panel1Addr, 0xDu, 0xAu);
    calls->bgCopyTilemap1(ctx, 2u, 0xBu, 2u, panel2Addr, 0xDu, 0xAu);
    calls->bgCopyTilemap1(ctx, 3u, 0xDu, 2u, panel3Addr, 0xAu, 6u);
}

/* RS 0x0803E5F8 / BM 0x0803E600 (sub_0803E5F8)
 * Clears 24x9 rect at (3,5) on BG 2, reads halfword at 0x02019FFC + ([r5+0x18]+[r5+0x14])*4,
 * converts non-zero id via ((id - 0xC0) >> 2), and draws name via 0x0805397C.
 * RS literals: archiveAddr=dat_086E81A4, fontAddr=dat_086C7C50.
 */
void RomGbaShopItemNameDrawCb(const u8 *ewram, u32 r5, u32 archiveAddr, u32 fontAddr,
                              const struct RomGbaShopItemNameDrawCalls *calls, void *ctx) {
    u32 idx, entryAddr, itemId;

    if (!ewram || !calls || !calls->bgFillRect || !calls->drawTextRect ||
        !ew_ok(r5, 0x1Au, 2u)) {
        return;
    }
    calls->bgFillRect(ctx, 3u, 5u, 2u, 0u, 0x18u, 9u);
    idx = ew_r16(ewram, r5 + 0x18u) + ew_r16(ewram, r5 + 0x14u);
    entryAddr = 0x02019FFCu + (idx << 2);
    if (!ew_ok(entryAddr, 2u, 2u)) {
        return;
    }
    itemId = ew_r16(ewram, entryAddr);
    if (itemId != 0u) {
        itemId -= 0xC0u;
    }
    itemId >>= 2;
    calls->drawTextRect(ctx, archiveAddr, itemId, 0x02014000u, 0x06004000u, 0xAu, 3u, fontAddr, 0u);
}

/* RS 0x0803E6E0 / BM 0x0803E6E8 (sub_0803E6E0)
 * Runs/draws menu sprites, redraws item name and frame if [r5+0xF] != 0, and draws up/down
 * scroll arrows (0x0803E790) when [r5+0x12] >= 6 and menu object 8 is absent.
 */
void RomGbaShopScreenTickCb(u8 *ewram, u32 r5,
                            const struct RomGbaShopScreenTickCalls *calls, void *ctx) {
    u32 listLen;

    if (!ewram || !calls || !calls->runMenuSprites || !calls->drawMenuSprites ||
        !calls->drawItemName || !calls->drawFrame || !calls->findMenuObj ||
        !calls->drawScrollArrow || !ew_ok(r5, 0x1Au, 2u)) {
        return;
    }
    calls->runMenuSprites(ctx);
    calls->drawMenuSprites(ctx);
    if (ew_r8(ewram, r5 + 0xFu) != 0u) {
        ew_w8(ewram, r5 + 0xFu, 0u);
        calls->drawItemName(ctx);
        calls->drawFrame(ctx);
    }
    listLen = ew_r16(ewram, r5 + 0x12u);
    if ((s32)listLen >= 6 && calls->findMenuObj(ctx, 8u) == 0u) {
        u32 scroll = ew_r16(ewram, r5 + 0x18u);
        if (scroll != 0u) {
            u32 d = calls->drawScrollArrow(ctx, 0xB0u, 0xDu, ew_r8(ewram, r5 + 0xDu), 0u, 0u);
            ew_w8(ewram, r5 + 0xDu, d);
        }
        if ((s32)(ew_r16(ewram, r5 + 0x12u) - ew_r16(ewram, r5 + 0x18u)) > 6) {
            u32 e = calls->drawScrollArrow(ctx, 0xB0u, 0x92u, ew_r8(ewram, r5 + 0xEu), 0u, 1u);
            ew_w8(ewram, r5 + 0xEu, e);
        }
    }
}

/* RS 0x0803E760 / BM 0x0803E768 (sub_0803E760)
 * Draws shop cursor via 0x080384E0 at (0x80, [r5+0x14]*0x15 + 0x17) unless menu object 8,
 * 0x08053918(0x80) != 0, or bit 0 of [r5+0x24] is set.
 */
void RomGbaShopCursorDrawCb(u8 *ewram, u32 r5,
                            const struct RomGbaShopCursorDrawCalls *calls, void *ctx) {
    u32 y, c;

    if (!ewram || !calls || !calls->findMenuObj || !calls->checkTextFlag || !calls->drawCursor ||
        !ew_ok(r5, 0x26u, 2u)) {
        return;
    }
    if (calls->findMenuObj(ctx, 8u) != 0u) {
        return;
    }
    if (calls->checkTextFlag(ctx, 0x80u) != 0u) {
        return;
    }
    if ((ew_r16(ewram, r5 + 0x24u) & 1u) != 0u) {
        return;
    }
    y = ew_r16(ewram, r5 + 0x14u) * 0x15u + 0x17u;
    c = calls->drawCursor(ctx, 0x80u, y, ew_r8(ewram, r5 + 0xCu), 0u);
    ew_w8(ewram, r5 + 0xCu, c);
}

/* RS 0x0803E834 / BM 0x0803E83C (sub_0803E834)
 * Clears 9x3 rect at (0x12, 5) on BG 3; if [r5+0x2C] == 0xFFFF and ([[sl+0x24]] & 0x3F) < 0x20,
 * redraws markerTilemapAddr (RS dat_086DAC0C) at (0x12, 5) on BG 3.
 */
void RomGbaShopBlinkMarkerCb(const u8 *ewram, u32 slAddr, u32 r5, u32 markerTilemapAddr,
                             const struct RomGbaShopBlinkMarkerCalls *calls, void *ctx) {
    u32 framePtr;

    if (!ewram || !calls || !calls->bgFillRect || !calls->bgCopyTilemap1 ||
        !ew_ok(slAddr + 0x24u, 4u, 4u) || !ew_ok(r5 + 0x2Cu, 4u, 4u)) {
        return;
    }
    calls->bgFillRect(ctx, 0x12u, 5u, 3u, 0u, 9u, 3u);
    if (ew_r32(ewram, r5 + 0x2Cu) != 0xFFFFu) {
        return;
    }
    framePtr = ew_r32(ewram, slAddr + 0x24u);
    if (!ew_ok(framePtr, 2u, 2u)) {
        return;
    }
    if ((ew_r16(ewram, framePtr) & 0x3Fu) < 0x20u) {
        calls->bgCopyTilemap1(ctx, 0x12u, 5u, 3u, markerTilemapAddr, 9u, 3u);
    }
}

/* RS 0x0803E8E4 / BM 0x0803E8EC (sub_0803E8E4)
 * Maps two 8x2 header rects on BG 3 via 0x08001DFC:
 * (0x11, 2) with rightHeaderAddr (RS dat_0803D994), then (2, 2) with leftHeaderAddr (RS dat_0803D974).
 */
void RomGbaShopDrawHeaderTilesCb(u32 rightHeaderAddr, u32 leftHeaderAddr,
                                 const struct RomGbaShopDrawHeaderTilesCalls *calls, void *ctx) {
    if (!calls || !calls->bgCopyTilemap1) {
        return;
    }
    calls->bgCopyTilemap1(ctx, 0x11u, 2u, 3u, rightHeaderAddr, 8u, 2u);
    calls->bgCopyTilemap1(ctx, 2u, 2u, 3u, leftHeaderAddr, 8u, 2u);
}

/* RS 0x0803E910 / BM 0x0803E918 (sub_0803E910)
 * Calls 0x0803D4E4(r0, 2, 0x210).
 */
void RomGbaLinkRequestMode2Cb(u32 r0,
                              const struct RomGbaLinkRequestMode2Calls *calls, void *ctx) {
    if (!calls || !calls->sendLinkPacket) {
        return;
    }
    calls->sendLinkPacket(ctx, r0, 2u, 0x210u);
}

/* RS 0x0803E920 / BM 0x0803E928 (sub_0803E920)
 * Saves [r5+1] to [r5+2], sets [r5+1]=0x28, calls 0x0805407C(7), 0x0804E558(),
 * and 0x08053F8C(msgTable[msg]) (RS dat_0803E99C).
 */
void RomGbaShopShowMessageCb(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 msg, u32 r5, u32 msgTableAddr,
                             const struct RomGbaShopShowMessageCalls *calls, void *ctx) {
    u32 msgPtr;

    if (!ewram || !calls || !calls->closeMenuObj || !calls->resetText || !calls->showMessage ||
        !ew_ok(r5, 4u, 1u)) {
        return;
    }
    ew_w8(ewram, r5 + 2u, ew_r8(ewram, r5 + 1u));
    ew_w8(ewram, r5 + 1u, 0x28u);
    calls->closeMenuObj(ctx, 7u);
    calls->resetText(ctx);
    msgPtr = st99_rom_r32(rom, romSize, msgTableAddr + (msg << 2));
    calls->showMessage(ctx, msgPtr);
}

/* RS 0x0803E968 / BM 0x0803E970 (sub_0803E968)
 * Same as sub_0803E920, then calls 0x08110C08() and sets bit 1 of [r5+0x24].
 */
void RomGbaShopShowMessageAndMarkCb(u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 msg, u32 r5, u32 msgTableAddr,
                                    const struct RomGbaShopShowMessageAndMarkCalls *calls,
                                    void *ctx) {
    u32 msgPtr;

    if (!ewram || !calls || !calls->closeMenuObj || !calls->resetText || !calls->showMessage ||
        !calls->playNotice || !ew_ok(r5, 0x26u, 2u)) {
        return;
    }
    ew_w8(ewram, r5 + 2u, ew_r8(ewram, r5 + 1u));
    ew_w8(ewram, r5 + 1u, 0x28u);
    calls->closeMenuObj(ctx, 7u);
    calls->resetText(ctx);
    msgPtr = st99_rom_r32(rom, romSize, msgTableAddr + (msg << 2));
    calls->showMessage(ctx, msgPtr);
    calls->playNotice(ctx);
    ew_w16(ewram, r5 + 0x24u, ew_r16(ewram, r5 + 0x24u) | 2u);
}

/* RS 0x0803EAB8 / BM 0x0803EAC0 (sub_0803EAB8)
 * When [r5+0x44] == 2 and 0x0803D344(2) does not return a type-3 entry ([ptr+6] == 3),
 * returns 0 in r0. Else calls 0x08110C08(), 0x0803E920(0), sets bit 1 of [r5+0x24], returns 1.
 */
u32 RomGbaShopCheckCanContinueCb(u8 *ewram, u32 r5,
                                 const struct RomGbaShopCheckCanContinueCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->playNotice || !calls->showShopMessage ||
        !calls->getLinkSlotPtr || !ew_ok(r5, 0x48u, 4u)) {
        return 0u;
    }
    if (ew_r32(ewram, r5 + 0x44u) == 2u) {
        u32 ptr = calls->getLinkSlotPtr(ctx, 2u);
        if (ptr == 0xFFu || !ew_ok(ptr + 6u, 2u, 2u) || ew_r16(ewram, ptr + 6u) != 3u) {
            return 0u;
        }
    }
    calls->playNotice(ctx);
    calls->showShopMessage(ctx, 0u);
    ew_w16(ewram, r5 + 0x24u, ew_r16(ewram, r5 + 0x24u) | 2u);
    return 1u;
}

/* RS 0x0803F528 / BM 0x0803F530 (sub_0803F528)
 * Maps full 30x20 background tilemap on BG 1 using bgTilemapAddr (RS dat_086DB01C).
 */
void RomGbaTraderScreenDrawBgCb(u32 bgTilemapAddr,
                                const struct RomGbaTraderScreenDrawBgCalls *calls, void *ctx) {
    if (!calls || !calls->bgCopyTilemap1) {
        return;
    }
    calls->bgCopyTilemap1(ctx, 0u, 0u, 1u, bgTilemapAddr, 0x1Eu, 0x14u);
}

/* RS 0x0803F548 / BM 0x0803F550 (sub_0803F548)
 * Divides [r5+0x14] by 2 via BIOS Div (svc #6) into (quotient, remainder),
 * picks x = (rem != 0) ? 0x70 : 8, y = (quot << 4) + 0x18, calls 0x0803F828(x, y, [r5+0xC], r4),
 * and stores updated anim counter (r2) back at [r5+0xC].
 */
void RomGbaTraderCursorDrawCb(u8 *ewram, u32 r4, u32 r5,
                              const struct RomGbaTraderCursorDrawCalls *calls, void *ctx) {
    s32 q, rem = 0;
    u32 x, y, c;

    if (!ewram || !calls || !calls->biosDiv || !calls->drawCursor || !ew_ok(r5, 0x16u, 2u)) {
        return;
    }
    q = calls->biosDiv(ctx, (s32)ew_r16(ewram, r5 + 0x14u), 2, &rem);
    x = (rem != 0) ? 0x70u : 8u;
    y = ((u32)q << 4) + 0x18u;
    c = calls->drawCursor(ctx, x, y, ew_r8(ewram, r5 + 0xCu), r4);
    ew_w8(ewram, r5 + 0xCu, c);
}

/* RS 0x0803F570 / BM 0x0803F578 (sub_0803F570)
 * Fills 14 bytes at 0x0201A000 with 0xFFFF via HalfwordFill (0x080009C4), then copies
 * each valid 2-byte record from 0x020014F0 (7 entries, byte +1 != 0xFF) to its matching
 * offset in 0x0201A000 and returns the valid count in r1.
 */
u32 RomGbaTraderListCompactCb(u8 *ewram,
                              const struct RomGbaTraderListCompactCalls *calls, void *ctx) {
    u32 i, count = 0u;

    if (!ewram || !calls || !calls->halfwordFill ||
        !ew_ok(0x0201A000u, 0xEu, 2u) || !ew_ok(0x020014F0u, 0xEu, 2u)) {
        return 0u;
    }
    calls->halfwordFill(ctx, 0x0201A000u, 0xEu, 0xFFFFu);
    for (i = 0u; i < 7u; i++) {
        u32 src = 0x020014F0u + (i << 1);
        u32 dst = 0x0201A000u + (i << 1);
        u32 b1 = ew_r8(ewram, src + 1u);
        if (b1 != 0xFFu) {
            ew_w8(ewram, dst + 1u, b1);
            ew_w8(ewram, dst, ew_r8(ewram, src));
            count++;
        }
    }
    return count;
}

/* RS 0x0803F5B0 / BM 0x0803F5B8 (sub_0803F5B0)
 * Zero-fills 0x1A0 bytes at 0x02016000 via 0x08000918, then calls
 * 0x0803F604([r5+0x18], 0x0201A000, 0x02016000, 0xC, [r5+0x12]) and
 * 0x0803F6F4(3, 3, 0x02016000).
 */
void RomGbaTraderListDrawCb(const u8 *ewram, u32 r5,
                            const struct RomGbaTraderListDrawCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->zeroFillByHalfword || !calls->buildTraderTiles ||
        !calls->copyTraderTiles || !ew_ok(r5, 0x1Au, 2u)) {
        return;
    }
    calls->zeroFillByHalfword(ctx, 0x02016000u, 0x1A0u);
    calls->buildTraderTiles(ctx, ew_r16(ewram, r5 + 0x18u), 0x0201A000u, 0x02016000u,
                            0xCu, ew_r16(ewram, r5 + 0x12u));
    calls->copyTraderTiles(ctx, 3u, 3u, 0x02016000u);
}

/* RS 0x0803FBD8 / BM 0x0803FBE0 (sub_0803FBD8)
 * Sets [r5+2]=8, [r5+3]=0x28, [r5+0x10]=0x3C and calls 0x0803F904(0xD9).
 */
void RomGbaTraderStartSpinCb(u8 *ewram, u32 r5,
                             const struct RomGbaTraderStartSpinCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->startSpinSfx || !ew_ok(r5, 0x11u, 1u)) {
        return;
    }
    ew_w8(ewram, r5 + 2u, 8u);
    ew_w8(ewram, r5 + 3u, 0x28u);
    ew_w8(ewram, r5 + 0x10u, 0x3Cu);
    calls->startSpinSfx(ctx, 0xD9u);
}

/* RS 0x0803FBF0 / BM 0x0803FBF8 (sub_0803FBF0)
 * Calls 0x0803D4E4(r0, 2, 0x400).
 */
void RomGbaLinkRequestMode2bCb(u32 r0,
                               const struct RomGbaLinkRequestMode2Calls *calls, void *ctx) {
    if (!calls || !calls->sendLinkPacket) {
        return;
    }
    calls->sendLinkPacket(ctx, r0, 2u, 0x400u);
}
