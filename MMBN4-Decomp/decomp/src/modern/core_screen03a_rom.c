/*
 * core_screen03a_rom.c — cprep87: ROM-traced EWRAM C for code_03 screen
 * functions 0x08037BC4..0x0803B3E0 (14 functions, RS/BM verified).
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static inline int rom_ok(u32 addr, u32 len, u32 romSize, u32 align) {
    return addr >= ROM_BASE && len <= romSize &&
           addr - ROM_BASE <= romSize - len && !(addr & (align - 1u));
}

static inline u32 rom_r8(const u8 *rom, u32 addr) {
    return rom[addr - ROM_BASE];
}

static inline u32 rom_r16(const u8 *rom, u32 addr) {
    return rom_r8(rom, addr) | (rom_r8(rom, addr + 1u) << 8);
}

static inline u32 rom_r32(const u8 *rom, u32 addr) {
    return rom_r16(rom, addr) | (rom_r16(rom, addr + 2u) << 16);
}

/* RS 0x08037BC4 / BM 0x08037BCC (asm/code_03.s:5277)
 * Preserves r0 and loads byte 1 of tableAddr (RS dat_08037BE0 = 0x00000D0E -> 0x0D)
 * into r4 (the dead load `ldrb r4, [r7, #4]` is immediately overwritten).
 * Returns the value placed in r4. */
u32 RomGbaPackGetAltPalette(const u8 *rom, u32 romSize, u32 tableAddr) {
    if (!rom || !rom_ok(tableAddr + 1u, 1u, romSize, 1u)) return 0u;
    return rom_r8(rom, tableAddr + 1u);
}

/* RS 0x08037CBC / BM 0x08037CC4 (asm/code_03.s:5399)
 * Redraws the right-hand pack/folder pane: calls 0x08037F5C, 0x08037FC0,
 * 0x08037BC4, 0x08037FEC, 0x08038184, 0x080381B4, 0x08038208, 0x08038234,
 * 0x08038284 in order, then exits via _08037D86 (pop {r4-r7, pc}). */
void RomGbaPackRedrawRightPaneCb(const u8 *ewram, u32 r5, u32 iconTmplAddr,
                                 const struct RomGbaPackRedrawRightPaneCalls *calls, void *ctx) {
    u32 r7 = r5;
    u32 scroll;
    u32 xBase;
    u32 altPal = 0u;
    if (!ewram || !calls || !ew_ok(r7, 0x2Eu, 2u)) return;

    scroll = ew_r16(ewram, r7 + 0x2Cu);
    if (calls->fn37F5C) calls->fn37F5C(ctx, scroll, 0x02016600u);

    xBase = (ew_r8(ewram, r7 + 0x0Cu) - 0x71u);
    if (calls->fn37FC0) calls->fn37FC0(ctx, xBase + 1u, 4u, 0x02016600u, 5u);

    scroll = ew_r16(ewram, r7 + 0x2Cu);
    if (calls->getAltPalette) altPal = calls->getAltPalette(ctx, r7);
    if (calls->renderChipNames) {
        calls->renderChipNames(ctx, scroll, 0x0201B000u, 0x02016600u, 0x0Eu, altPal, 0x50u);
    }

    xBase = (ew_r8(ewram, r7 + 0x0Cu) - 0x71u);
    if (calls->blitNameColumn) calls->blitNameColumn(ctx, xBase + 6u, 4u, 0x02016600u, 0x0Au);

    scroll = ew_r16(ewram, r7 + 0x2Cu);
    if (calls->fn381B4) {
        calls->fn381B4(ctx, scroll, 0x0201B000u, 0x02016600u, iconTmplAddr, 0x06006A00u);
    }

    xBase = (ew_r8(ewram, r7 + 0x0Cu) - 0x71u);
    if (calls->fn38208) calls->fn38208(ctx, xBase + 4u, 4u, 0x02016600u);

    scroll = ew_r16(ewram, r7 + 0x2Cu);
    if (calls->fn38234) calls->fn38234(ctx, scroll, 0x0201B000u, 0x02016600u);

    xBase = (ew_r8(ewram, r7 + 0x0Cu) - 0x71u);
    if (calls->fn38284) calls->fn38284(ctx, xBase + 0x0Eu, 4u, 0x02016600u);
}

/* RS 0x08037FEC / BM 0x08037FF4 (asm/code_03.s:5796)
 * Renders count=(r5>>4) chip names from 4-byte-stride entries at listAddr+startIdx*4
 * into paired tilemap rows (dstAddr, dstAddr+0x10; stride 0x20 per row).
 * Calls checkChipInvalid (0x080065BE) and renderChipNameRow (0x08038150). */
void RomGbaPackRenderChipNamesCb(u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                 u32 startIdx, u32 listAddr, u32 dstAddr,
                                 u32 palNormal, u32 palAlt, u32 packedCountMode,
                                 u32 chipNameBankTableAddr, u32 blankNameBankTableAddr,
                                 const struct RomGbaPackRenderChipNamesCalls *calls, void *ctx) {
    u32 count = packedCountMode >> 4;
    u32 clearOnZero = packedCountMode & 0x0Fu;
    u32 attrNormal = (palNormal << 12) | 0x0200u;
    u32 attrAlt = (palAlt << 12) | 0x0200u;
    u32 entry = listAddr + (startIdx << 2);
    u32 dstLo = dstAddr;
    u32 dstHi = dstAddr + 0x10u;
    u32 i;
    if (!ewram || !calls || count == 0u) return;

    for (i = 0u; i < count; i++) {
        u32 attr = attrNormal;
        u32 bankTbl = chipNameBankTableAddr;
        u32 chipId = ew_ok(entry, 2u, 2u) ? ew_r16(ewram, entry) : 0u;
        int doClear = 0;

        if (chipId == 0u) {
            if (clearOnZero != 0u) {
                doClear = 1;
            } else {
                bankTbl = blankNameBankTableAddr;
                chipId = 0x7Cu;
            }
        } else {
            u32 invalid = calls->checkChipInvalid ? calls->checkChipInvalid(ctx, chipId) : 0u;
            if (invalid != 0u) {
                if (ew_ok(slAddr + 0x34u, 4u, 4u)) {
                    u32 st = ew_r32(ewram, slAddr + 0x34u);
                    if (ew_ok(st + 0x12u, 0x4Au, 2u)) {
                        ew_w32(ewram, st + 0x58u, ew_r32(ewram, st + 0x58u) | 1u);
                        ew_w32(ewram, st + 0x44u, 0u);
                        ew_w32(ewram, st + 0x48u, 0u);
                        ew_w32(ewram, st + 0x4Cu, 0u);
                        ew_w32(ewram, st + 0x50u, 0u);
                        ew_w32(ewram, st + 0x54u, 0u);
                        ew_w16(ewram, st + 0x12u, 0u);
                        ew_w16(ewram, st + 0x1Cu, 0u);
                        ew_w16(ewram, st + 0x26u, 0u);
                        ew_w16(ewram, st + 0x30u, 0u);
                        ew_w16(ewram, st + 0x3Au, 0u);
                    }
                }
                bankTbl = blankNameBankTableAddr;
                chipId = 0x7Cu;
            } else {
                u32 flagByte = ew_ok(entry + 2u, 1u, 1u) ? ew_r8(ewram, entry + 2u) : 0u;
                if (flagByte > 1u) attr = attrAlt;
            }
        }

        if (doClear) {
            if (ew_ok(dstLo, 0x10u, 4u)) {
                ew_w32(ewram, dstLo + 0u, 0u);
                ew_w32(ewram, dstLo + 4u, 0u);
                ew_w32(ewram, dstLo + 8u, 0u);
                ew_w32(ewram, dstLo + 0x0Cu, 0u);
            }
            if (ew_ok(dstHi, 0x10u, 4u)) {
                ew_w32(ewram, dstHi + 0u, 0u);
                ew_w32(ewram, dstHi + 4u, 0u);
                ew_w32(ewram, dstHi + 8u, 0u);
                ew_w32(ewram, dstHi + 0x0Cu, 0u);
            }
        } else {
            u32 bankOff = (chipId >> 8) << 2;
            u32 strAddr = 0u;
            if (rom && rom_ok(bankTbl + bankOff, 4u, romSize, 4u)) {
                u32 bank = rom_r32(rom, bankTbl + bankOff);
                u32 idxOff = (chipId & 0xFFu) << 1;
                if (rom_ok(bank + idxOff, 2u, romSize, 2u)) {
                    strAddr = bank + rom_r16(rom, bank + idxOff);
                }
            }
            if (calls->renderChipNameRow) {
                calls->renderChipNameRow(ctx, strAddr, dstLo, dstHi, attr);
            }
        }

        entry += 4u;
        dstLo += 0x20u;
        dstHi += 0x20u;
    }
}

/* RS 0x08038184 / BM 0x0803818C (asm/code_03.s:6024)
 * If bit 0 of [[sl+0x34] + 0x58] is set, calls BgFillRect(x, y, 2, srcAddr, 8, height);
 * otherwise calls IwramBgCopyTilemap1(x, y, 2, srcAddr, 8, height). */
void RomGbaPackBlitNameColumnCb(const u8 *ewram, u32 slAddr,
                                u32 x, u32 y, u32 srcAddr, u32 height,
                                const struct RomGbaPackBlitNameColumnCalls *calls, void *ctx) {
    u32 st, flags;
    if (!ewram || !calls || !ew_ok(slAddr + 0x34u, 4u, 4u)) return;
    st = ew_r32(ewram, slAddr + 0x34u);
    if (!ew_ok(st + 0x58u, 4u, 4u)) return;
    flags = ew_r32(ewram, st + 0x58u);
    if (flags & 1u) {
        if (calls->bgFillRect) calls->bgFillRect(ctx, x, y, 2u, srcAddr, 8u, height);
    } else {
        if (calls->bgCopyTilemap1) calls->bgCopyTilemap1(ctx, x, y, 2u, srcAddr, 8u, height);
    }
}

/* RS 0x08038340 / BM 0x08038348 (asm/code_03.s:6269)
 * Calls 0x08053FA8 and 0x08053FE4; if [r5 + 0xE] != 0, clears it and calls
 * 0x080376B0(r5) and 0x080382B0(r5). */
void RomGbaPackFrameUpdateCb(u8 *ewram, u32 r5,
                             const struct RomGbaPackFrameUpdateCalls *calls, void *ctx) {
    if (!calls) return;
    if (calls->fn53FA8) calls->fn53FA8(ctx);
    if (calls->fn53FE4) calls->fn53FE4(ctx);
    if (ewram && ew_ok(r5 + 0x0Eu, 1u, 1u) && ew_r8(ewram, r5 + 0x0Eu) != 0u) {
        ew_w8(ewram, r5 + 0x0Eu, 0u);
        if (calls->fn376B0) calls->fn376B0(ctx, r5);
        if (calls->fn382B0) calls->fn382B0(ctx, r5);
    }
}

/* RS 0x080384E0 / BM 0x080384E8 (asm/code_03.s:6494)
 * Draws an animated cursor OAM sprite via 0x08025C84 using animTableAddr (RS dat_08038588).
 * If blinkFlag != 0 and (timer & 2) == 0, skips drawing and returns frameIdx unchanged.
 * Leaves updated frameIdx in r2 (returned). */
u32 RomGbaMenuDrawCursorSpriteCb(const u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                 u32 x, u32 y, u32 frameIdx, u32 blinkFlag, u32 animTableAddr,
                                 const struct RomGbaOamTrampolineCalls *calls, void *ctx) {
    u32 tile = 0u;
    u32 nextFrame;
    u32 attr01;
    if (blinkFlag != 0u) {
        if (!ewram || !ew_ok(slAddr + 0x24u, 4u, 4u)) return frameIdx;
        {
            u32 tPtr = ew_r32(ewram, slAddr + 0x24u);
            if (!ew_ok(tPtr, 2u, 2u) || (ew_r16(ewram, tPtr) & 2u) == 0u) {
                return frameIdx;
            }
        }
    }
    nextFrame = frameIdx + 1u;
    if (rom && rom_ok(animTableAddr + (frameIdx << 1), 2u, romSize, 2u)) {
        tile = rom_r16(rom, animTableAddr + (frameIdx << 1));
    }
    if (tile == 0u) {
        nextFrame = 1u;
        if (rom && rom_ok(animTableAddr, 2u, romSize, 2u)) {
            tile = rom_r16(rom, animTableAddr);
        }
    }
    attr01 = ((x << 16) | y) | 0x40000000u;
    if (calls && calls->oamDraw) {
        calls->oamDraw(ctx, attr01, tile, 0u, 2u);
    }
    return nextFrame;
}

/* RS 0x080385FC / BM 0x08038604 (asm/code_03.s:6554)
 * Draws a vertical scrollbar thumb OAM sprite via BIOS Div (svc #6) and 0x08025C84
 * when totalCount > visibleCount. */
void RomGbaMenuDrawScrollbarThumbCb(u32 x, u32 baseY, s32 totalCount, u32 trackLen,
                                    s32 visibleCount, u32 prioOrPal, u32 scrollPos,
                                    const struct RomGbaMenuDrawScrollbarCalls *calls, void *ctx) {
    s32 diff;
    u32 q = 0u;
    u32 y;
    u32 attr01, attr2;
    if (totalCount <= visibleCount || !calls) return;
    diff = totalCount - visibleCount;
    if (calls->biosDiv) {
        q = (u32)calls->biosDiv(ctx, (s32)(scrollPos << 16), (s32)((u32)diff << 4));
    }
    y = baseY + ((q * trackLen) >> 12);
    attr01 = (x << 16) | y;
    attr2 = 0x0000B001u | (prioOrPal << 10);
    if (calls->oamDraw) calls->oamDraw(ctx, attr01, attr2, 0u, 0u);
}

/* RS 0x080389CC / BM 0x080389D4 (asm/code_03.s:6988)
 * Handles vertical list cursor/scroll input (Up=0x40, Down=0x80, L=0x200, R=0x100)
 * on EWRAM fields at r5 + fieldOff + {0x12 total, 0x14 curRow, 0x18 scrollTop}.
 * Plays SFX 0x7D and returns 0xFF (r7) if position changed, else returns 0. */
u32 RomGbaMenuListScrollInputCb(u8 *ewram, u32 inputMask, u32 visibleCount, u32 wrapFlag,
                                u32 r5, u32 fieldOff,
                                const struct RomGbaMenuListScrollInputCalls *calls, void *ctx) {
    u32 base = r5 + fieldOff;
    s32 maxRow = (s32)visibleCount - 1;
    s32 total;
    s32 r6;
    s32 curRow;
    s32 scrollTop;
    s32 oldRow;
    s32 oldScroll;
    u32 changed;

    if (!ewram || !ew_ok(base + 0x12u, 8u, 2u)) return 0u;
    total = (s32)ew_r16(ewram, base + 0x12u);
    r6 = total - 1;
    curRow = (s32)ew_r16(ewram, base + 0x14u);
    scrollTop = (s32)ew_r16(ewram, base + 0x18u);
    oldRow = curRow;
    oldScroll = scrollTop;

    if (inputMask & 0x200u) {
        s32 step = maxRow + 1;
        scrollTop -= step;
        if (scrollTop <= 0) scrollTop = 0;
    } else {
        int handledUpScroll = 0;
        if (inputMask & 0x40u) {
            curRow -= 1;
            if (curRow < 0) {
                curRow = 0;
                if (wrapFlag != 0u && scrollTop == 0) {
                    curRow = maxRow;
                    scrollTop = (r6 - maxRow) + 1;
                }
                scrollTop -= 1;
                if (scrollTop <= 0) scrollTop = 0;
                handledUpScroll = 1;
            }
        }
        if (!handledUpScroll) {
            s32 step = maxRow + 1;
            int doScrollDown = 0;
            if (inputMask & 0x100u) {
                doScrollDown = 1;
            } else if (inputMask & 0x80u) {
                step = 1;
                if (r6 >= maxRow) r6 = maxRow;
                curRow += step;
                if (curRow > r6) {
                    curRow = r6;
                    doScrollDown = 1;
                }
            }
            if (doScrollDown && r6 >= maxRow) {
                s32 maxScroll = total - maxRow - 1;
                scrollTop += step;
                if (scrollTop > maxScroll) {
                    scrollTop = maxScroll;
                    if (wrapFlag != 0u) {
                        curRow = 0;
                        scrollTop = 0;
                    }
                }
            }
        }
    }

    if (curRow == oldRow && scrollTop == oldScroll) {
        changed = 0u;
    } else {
        if (calls && calls->playSoundEffect) calls->playSoundEffect(ctx, 0x7Du);
        changed = 0xFFu;
    }
    ew_w16(ewram, base + 0x14u, (u32)curRow);
    ew_w16(ewram, base + 0x18u, (u32)scrollTop);
    return changed;
}

/* RS 0x0803A844 / BM 0x0803A84C (asm/code_03.s:9916)
 * Draws BG1 (0,0, 0x1E x 0x14, RS dat_086D8CE4) and BG2 (0xF,2, 0xE x 0xA, RS dat_086D9194). */
void RomGbaSubmenuDrawBg1AndBg2Cb(u32 bg1TilemapAddr, u32 bg2TilemapAddr,
                                  const struct RomGbaScreen03BgCopyCalls *calls, void *ctx) {
    if (!calls || !calls->bgCopyTilemap1) return;
    calls->bgCopyTilemap1(ctx, 0u, 0u, 1u, bg1TilemapAddr, 0x1Eu, 0x14u);
    calls->bgCopyTilemap1(ctx, 0x0Fu, 2u, 2u, bg2TilemapAddr, 0x0Eu, 0x0Au);
}

/* RS 0x0803A878 / BM 0x0803A880 (asm/code_03.s:9944)
 * Draws BG3 description box (1, 0xB, 0x1C x 9, RS dat_086D7A24). */
void RomGbaSubmenuDrawDescBoxBg3Cb(u32 tilemapAddr,
                                   const struct RomGbaScreen03BgCopyCalls *calls, void *ctx) {
    if (calls && calls->bgCopyTilemap1) {
        calls->bgCopyTilemap1(ctx, 1u, 0x0Bu, 3u, tilemapAddr, 0x1Cu, 9u);
    }
}

/* RS 0x0803A8F8 / BM 0x0803A900 (asm/code_03.s:10014)
 * Draws top status panel on BG2 (0x10, 3, 0xB x 4, RS dat_0803937C), and if
 * [[sl + 0x44] + 0xD] != 0, also draws bottom panel (0x10, 7, 0xB x 4, RS dat_080393D4). */
void RomGbaSubmenuDrawStatusPanelsCb(const u8 *ewram, u32 slAddr,
                                     u32 topTilemapAddr, u32 botTilemapAddr,
                                     const struct RomGbaScreen03BgCopyCalls *calls, void *ctx) {
    u32 st;
    if (!calls || !calls->bgCopyTilemap1) return;
    calls->bgCopyTilemap1(ctx, 0x10u, 3u, 2u, topTilemapAddr, 0x0Bu, 4u);
    if (!ewram || !ew_ok(slAddr + 0x44u, 4u, 4u)) return;
    st = ew_r32(ewram, slAddr + 0x44u);
    if (ew_ok(st + 0x0Du, 1u, 1u) && ew_r8(ewram, st + 0x0Du) != 0u) {
        calls->bgCopyTilemap1(ctx, 0x10u, 7u, 2u, botTilemapAddr, 0x0Bu, 4u);
    }
}

/* RS 0x0803A9F8 / BM 0x0803AA00 (asm/code_03.s:10151)
 * If [r5 + 0x58] != msgIdx, stores msgIdx and calls sub_08034878(slAddr, msgIdx). */
void RomGbaSubmenuUpdateDialogIfChangedCb(u8 *ewram, u32 slAddr, u32 msgIdx, u32 r5,
                                          const struct RomGbaSubmenuUpdateDialogCalls *calls,
                                          void *ctx) {
    if (!ewram || !ew_ok(r5 + 0x58u, 4u, 4u)) return;
    if (ew_r32(ewram, r5 + 0x58u) != msgIdx) {
        ew_w32(ewram, r5 + 0x58u, msgIdx);
        if (calls && calls->openAreaDialog) calls->openAreaDialog(ctx, slAddr, msgIdx);
    }
}

/* RS 0x0803B10C / BM 0x0803B114 (asm/code_03.s:11055)
 * Initializes link/comm session state on r5 (+0x50=0, +0x5C=0), calls 0x080482CC,
 * 0x08111818(0), 0x080481A8(0x42345745, modeTableAddr[modeIdx], 0), 0x080481B8(0,1,2,2),
 * and sets [r5 + 0x58] = 0xFF. */
void RomGbaCommMenuInitSessionCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 r5, u32 modeIdx, u32 modeTableAddr,
                                 const struct RomGbaCommMenuInitSessionCalls *calls, void *ctx) {
    u32 modeVal = 0u;
    if (ewram && ew_ok(r5 + 0x50u, 0x10u, 4u)) {
        ew_w32(ewram, r5 + 0x50u, 0u);
        ew_w32(ewram, r5 + 0x5Cu, 0u);
    }
    if (calls) {
        if (calls->fn482CC) calls->fn482CC(ctx);
        if (calls->fn111818) calls->fn111818(ctx, 0u);
        if (rom && rom_ok(modeTableAddr + (modeIdx << 2), 4u, romSize, 4u)) {
            modeVal = rom_r32(rom, modeTableAddr + (modeIdx << 2));
        }
        if (calls->fn481A8) calls->fn481A8(ctx, 0x42345745u, modeVal, 0u);
        if (calls->fn481B8) calls->fn481B8(ctx, 0u, 1u, 2u, 2u);
    }
    if (ewram && ew_ok(r5 + 0x58u, 4u, 4u)) {
        ew_w32(ewram, r5 + 0x58u, 0xFFu);
    }
}

/* RS 0x0803B3E0 / BM 0x0803B3E8 (asm/code_03.s:11424)
 * Polls comm status via 0x080482F0 and stores in [r5 + 0x44]. If status == 2,
 * calls 0x080481F0 -> [r5 + 0x54], calls 0x0803B674(r5), and reloads [r5 + 0x44].
 * Returns status in r0. */
u32 RomGbaCommMenuPollConnectCb(u8 *ewram, u32 r5,
                                const struct RomGbaCommMenuPollConnectCalls *calls, void *ctx) {
    u32 status = 0u;
    if (!calls) return 0u;
    if (calls->pollStatus) status = calls->pollStatus(ctx);
    if (ewram && ew_ok(r5 + 0x44u, 4u, 4u)) ew_w32(ewram, r5 + 0x44u, status);
    if (status == 2u) {
        u32 info = calls->getPeerInfo ? calls->getPeerInfo(ctx) : 0u;
        if (ewram && ew_ok(r5 + 0x54u, 4u, 4u)) ew_w32(ewram, r5 + 0x54u, info);
        if (calls->onConnected) calls->onConnected(ctx, r5);
        if (ewram && ew_ok(r5 + 0x44u, 4u, 4u)) status = ew_r32(ewram, r5 + 0x44u);
    }
    return status;
}
