/*
 * cprep89: code_03 NaviCust, link, mail-list, and text-window functions (0x08045068-0x0804E678).
 * EWRAM-only, ROM-traced C with callback structs for all callees, BIOS svc, and IWRAM writes.
 */
#include "core_ewram_rom.h"

static u32 sc03c_read_u8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram && ew_ok(addr, 1u, 1u)) {
        return ew_r8(ewram, addr);
    }
    if (rom && addr >= 0x08000000u) {
        u32 off = addr - 0x08000000u;
        if (off < romSize) {
            return rom[off];
        }
    }
    return 0u;
}

static u32 sc03c_read_u16(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram && ew_ok(addr, 2u, 2u)) {
        return ew_r16(ewram, addr);
    }
    if (rom && addr >= 0x08000000u && !(addr & 1u)) {
        u32 off = addr - 0x08000000u;
        if (off + 2u <= romSize) {
            return (u32)rom[off] | ((u32)rom[off + 1u] << 8);
        }
    }
    return 0u;
}

/* RS 0x08045068 / BM 0x08045070 (sub_08045068)
 * Computes HP-based NaviCust tier index using BIOS Div (svc #6).
 * Returns byte from dat_08045094 (altTable == 0) or dat_080450A0 (altTable != 0) in r0.
 */
u32 RomGbaNaviCustHpTierGetCb(const u8 *ewram, u32 slAddr, u32 altTable,
                              const struct RomGbaNaviCustHpTierCalls *calls, void *ctx) {
    static const u8 tbl0[12] = { 3u, 3u, 3u, 0u, 0u, 0u, 1u, 1u, 1u, 2u, 2u, 2u };
    static const u8 tbl1[12] = { 0u, 0u, 0u, 1u, 1u, 1u, 2u, 2u, 2u, 3u, 3u, 3u };
    u32 statsPtr;
    s32 hp, q;

    if (!ewram || !calls || !calls->biosDiv || !ew_ok(slAddr + 0x44u, 4u, 4u)) {
        return 0u;
    }
    statsPtr = ew_r32(ewram, slAddr + 0x44u);
    if (!ew_ok(statsPtr + 0x16u, 2u, 2u)) {
        return 0u;
    }
    hp = (s32)ew_r16(ewram, statsPtr + 0x16u);
    q = calls->biosDiv(ctx, hp - 100, 100);
    if (q < 0) {
        return 0u;
    }
    if (q >= 12) {
        q = 11;
    }
    return (altTable != 0u) ? (u32)tbl1[q] : (u32)tbl0[q];
}

/* RS 0x08046DDC / BM 0x08046DE4 (sub_08046DDC)
 * Renders the 25-cell NaviCust grid tiles into IWRAM 0x03002B30+offset via iwramWrite16.
 * baseTableAddr = RS dat_08046E64, plusTableAddr = RS dat_08046E80.
 */
void RomGbaNaviCustDrawGridTilesCb(const u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                   u32 styleIdx, u32 r7Init,
                                   u32 baseTableAddr, u32 plusTableAddr,
                                   const struct RomGbaNaviCustDrawGridTilesCalls *calls,
                                   void *ctx) {
    static const u8 tileIdx[25] = {
        0x18u, 0x28u, 0x2Au, 0x38u, 0x3Au,
        0x1Au, 0x2Cu, 0x2Eu, 0x3Cu, 0x3Eu,
        0x1Cu, 0x48u, 0x4Au, 0x58u, 0x5Au,
        0x1Eu, 0x4Cu, 0x4Eu, 0x5Cu, 0x5Eu,
        0x78u, 0x68u, 0x6Au, 0x6Cu, 0x6Eu,
    };
    u32 gridPtr, baseStyle, plusStyle, r7, i;

    if (!ewram || !calls || !calls->getPlacedProgram || !calls->getProgram ||
        !calls->iwramWrite16 || !ew_ok(slAddr + 0x5Cu, 4u, 4u)) {
        return;
    }
    gridPtr = ew_r32(ewram, slAddr + 0x5Cu);
    if (!ew_ok(gridPtr, 25u, 1u)) {
        return;
    }
    baseStyle = baseTableAddr + styleIdx * 0x0Eu;
    plusStyle = plusTableAddr + styleIdx * 0x0Eu;
    r7 = r7Init;
    for (i = 0u; i < 25u; i++) {
        u32 color = ew_r8(ewram, gridPtr + i);
        u32 tileOff, tile, iwramAddr;
        if (color != 0u) {
            r7 = calls->getPlacedProgram(ctx, color - 1u);
            color = sc03c_read_u8(ewram, rom, romSize, r7);
            if (color != 0u) {
                r7 = calls->getProgram(ctx, color);
                color = sc03c_read_u8(ewram, rom, romSize, r7 + 3u);
            }
        }
        tileOff = color << 1;
        tile = sc03c_read_u16(ewram, rom, romSize, baseStyle + tileOff);
        iwramAddr = 0x03002B30u + ((u32)tileIdx[i] << 1);
        calls->iwramWrite16(ctx, iwramAddr, tile);
        calls->iwramWrite16(ctx, iwramAddr + 2u, tile);
        if (sc03c_read_u8(ewram, rom, romSize, r7 + 1u) != 0u) {
            u32 plusTile = sc03c_read_u16(ewram, rom, romSize, plusStyle + tileOff);
            calls->iwramWrite16(ctx, iwramAddr + 2u, plusTile);
        }
    }
}

/* RS 0x08048034 / BM 0x0804803C (sub_08048034)
 * Opens custom dialogue from fixed EWRAM archive 0x02028000 via sub_0804E3B4.
 */
void RomGbaLinkOpenCustomDialogueCb(u32 msgId,
                                    const struct RomGbaLinkOpenCustomDialogueCalls *calls,
                                    void *ctx) {
    if (!calls || !calls->openCustomDialogue) {
        return;
    }
    calls->openCustomDialogue(ctx, 0x02028000u, msgId);
}

/* RS 0x080480F8 / BM 0x08048100 (sub_080480F8)
 * Copies masked input halfwords from [r5+8/+0xC/+0xA] into [joy+0/+4/+2] where joy=[sl+4].
 * Asm preserves r0..r3.
 */
void RomGbaLinkInputMaskCopy(u8 *ewram, u32 slAddr, u32 mask, u32 r5) {
    u32 joyPtr;

    if (!ewram || !ew_ok(slAddr + 4u, 4u, 4u) || !ew_ok(r5 + 8u, 6u, 2u)) {
        return;
    }
    joyPtr = ew_r32(ewram, slAddr + 4u);
    if (!ew_ok(joyPtr, 6u, 2u)) {
        return;
    }
    ew_w16(ewram, joyPtr + 0u, ew_r16(ewram, r5 + 8u) & mask);
    ew_w16(ewram, joyPtr + 4u, ew_r16(ewram, r5 + 0x0Cu) & mask);
    ew_w16(ewram, joyPtr + 2u, ew_r16(ewram, r5 + 0x0Au) & mask);
}

/* RS 0x080481A8 / BM 0x080481B0 (sub_080481A8)
 * Writes link session parameters into fixed EWRAM 0x0200A3D0 (+0x1C, +0x0A, +0x0E).
 */
void RomGbaLinkStateSetParams(u8 *ewram, u32 param1C, u32 param0A, u32 param0E) {
    if (!ewram) {
        return;
    }
    ew_w32(ewram, 0x0200A3D0u + 0x1Cu, param1C);
    ew_w16(ewram, 0x0200A3D0u + 0x0Au, param0A);
    ew_w16(ewram, 0x0200A3D0u + 0x0Eu, param0E);
}

/* RS 0x080481B8 / BM 0x080481C0 (sub_080481B8)
 * Initializes link state at fixed EWRAM 0x0200A3D0 using profile table dat_08048158 (5 profiles).
 */
void RomGbaLinkStateInitSession(u8 *ewram, u32 transferSize, u32 profileIdx,
                                u32 modeByte3, u32 modeByte2) {
    static const u32 profiles[5][4] = {
        { 0x02037BC0u, 0x0203AC10u, 0x0203AC20u, 4u },
        { 0x0200B720u, 0x02028000u, 0x02028800u, 0u },
        { 0x0200B720u, 0x02028000u, 0x02028800u, 4u },
        { 0x0200B720u, 0x0201D000u, 0x0201D010u, 4u },
        { 0x0200B720u, 0x02028000u, 0x02028800u, 4u },
    };
    const u32 base = 0x0200A3D0u;

    if (!ewram || profileIdx >= 5u) {
        return;
    }
    ew_w32(ewram, base + 0x20u, transferSize);
    ew_w32(ewram, base + 0x24u, transferSize);
    ew_w8(ewram, base + 3u, modeByte3);
    ew_w8(ewram, base + 2u, modeByte2);
    ew_w32(ewram, base + 0x34u, profiles[profileIdx][0]);
    ew_w32(ewram, base + 0x38u, profiles[profileIdx][1]);
    ew_w32(ewram, base + 0x3Cu, profiles[profileIdx][2]);
    ew_w8(ewram, base + 0u, profiles[profileIdx][3]);
    ew_w8(ewram, base + 1u, profiles[profileIdx][3]);
    ew_w8(ewram, base + 5u, 0u);
    ew_w8(ewram, base + 8u, 0u);
    ew_w16(ewram, base + 0x18u, 0u);
    ew_w16(ewram, base + 0x10u, 0xFFFFu);
    ew_w16(ewram, base + 0x12u, 0xFFFFu);
    ew_w16(ewram, base + 0x14u, 0xFFFFu);
    ew_w16(ewram, base + 0x16u, 0xFFFFu);
}

/* RS 0x08048268 / BM 0x08048270 (sub_08048268)
 * Checks link busy state at 0x0200A3D0 via sub_080483D4. Returns 0 (idle) or 1 (busy) in r0.
 */
u32 RomGbaLinkIsBusyCb(const u8 *ewram, const struct RomGbaLinkIsBusyCalls *calls, void *ctx) {
    const u32 base = 0x0200A3D0u;

    if (!ewram || !calls || !calls->check483D4) {
        return 1u;
    }
    if (ew_r8(ewram, base + 1u) != 8u || ew_r8(ewram, base + 0u) != 8u) {
        return 1u;
    }
    if ((calls->check483D4(ctx, ew_r32(ewram, base + 0x48u)) & 0x7Fu) != 0u) {
        if (ew_r16(ewram, base + 0x0Cu) < 8u) {
            return 0u;
        }
        return 1u;
    }
    if (ew_r16(ewram, base + 0x0Cu) == 0u) {
        return 0u;
    }
    return 1u;
}

/* RS 0x0804A234 / BM 0x0804A23C (sub_0804A234)
 * Renders the mail/list screen, updates BG2 scroll at [sl+8]+0x10/+0x12, cursor and arrows.
 */
void RomGbaMailListRenderCb(u8 *ewram, u32 slAddr, u32 r5,
                            const struct RomGbaMailListRenderCalls *calls, void *ctx) {
    u32 doRefresh = 1u;
    u32 state;

    if (!ewram || !calls || !ew_ok(r5, 0x1Au, 2u)) {
        return;
    }
    if (calls->bgFillRect) {
        calls->bgFillRect(ctx, 0u, 0u, 2u, 0u, 0x20u, 0x14u);
    }
    if (calls->step53FA8) {
        calls->step53FA8(ctx);
    }
    if (calls->step53FE4) {
        calls->step53FE4(ctx);
    }
    if (!calls->check4A49C || calls->check4A49C(ctx) == 0u) {
        if (ew_r16(ewram, r5 + 0x0Eu) == 0u) {
            if (ew_r8(ewram, r5 + 0x0Du) == 0u) {
                doRefresh = 0u;
            } else {
                ew_w8(ewram, r5 + 0x0Du, 0u);
                if (calls->rebuildList4ABBC) {
                    ew_w16(ewram, r5 + 0x12u, calls->rebuildList4ABBC(ctx, 0u));
                }
            }
        }
    }
    if (doRefresh != 0u) {
        if (calls->update4ACCC) {
            calls->update4ACCC(ctx);
        }
        if (calls->update4AD04) {
            calls->update4AD04(ctx);
        }
        if (calls->drawList4A678) {
            calls->drawList4A678(ctx, ew_r16(ewram, r5 + 0x18u), 0x0201A000u);
        }
        if (calls->update4A914) {
            calls->update4A914(ctx);
        }
    }
    if (calls->update4A670) {
        calls->update4A670(ctx);
    }
    if (calls->update4A8E0) {
        calls->update4A8E0(ctx);
    }
    if (ew_ok(slAddr + 8u, 4u, 4u)) {
        u32 bgPtr = ew_r32(ewram, slAddr + 8u);
        if (ew_ok(bgPtr + 0x10u, 4u, 2u)) {
            ew_w16(ewram, bgPtr + 0x10u, (ew_r16(ewram, bgPtr + 0x10u) - 1u) & 0xFFFFu);
            ew_w16(ewram, bgPtr + 0x12u, (ew_r16(ewram, bgPtr + 0x12u) - 1u) & 0xFFFFu);
        }
    }
    state = ew_r8(ewram, r5);
    if (state == 4u || state == 0x0Cu || state == 0x10u) {
        return;
    }
    if (calls->drawCursor384E0) {
        u32 y = (ew_r16(ewram, r5 + 0x14u) << 4) + 8u;
        u32 anim = ew_r8(ewram, r5 + 0x0Bu);
        u32 newAnim = calls->drawCursor384E0(ctx, 0u, y, anim, 0u);
        if (ew_r8(ewram, r5) == 8u) {
            ew_w8(ewram, r5 + 0x0Bu, newAnim);
        }
    }
    if (ew_r16(ewram, r5 + 0x12u) >= 5u) {
        if (ew_r16(ewram, r5 + 0x18u) != 0u && calls->drawArrow4A334) {
            calls->drawArrow4A334(ctx, 0x50u, 3u, 0u);
        }
        if ((s32)ew_r16(ewram, r5 + 0x12u) - (s32)ew_r16(ewram, r5 + 0x18u) > 5 &&
            calls->drawArrow4A334) {
            calls->drawArrow4A334(ctx, 0x50u, 0x55u, 1u);
        }
    }
}

/* RS 0x0804E06C / BM 0x0804E074 (sub_0804E06C)
 * Decompresses 3 dialogue archives into EWRAM 0x02030000, 0x02033800, 0x02034800.
 */
void RomGbaDialogueDecompressArchivesCb(const struct RomGbaDialogueDecompressArchivesCalls *calls,
                                        void *ctx) {
    u32 src;

    if (!calls || !calls->getArchive4E4B8 || !calls->getArchive4E524 || !calls->lz77UnCompVram) {
        return;
    }
    src = calls->getArchive4E4B8(ctx, 0u);
    calls->lz77UnCompVram(ctx, src, 0x02030000u);
    src = calls->getArchive4E524(ctx);
    calls->lz77UnCompVram(ctx, src, 0x02033800u);
    src = calls->getArchive4E4B8(ctx, 1u);
    calls->lz77UnCompVram(ctx, src, 0x02034800u);
}

/* RS 0x0804E0B0 / BM 0x0804E0B8 (sub_0804E0B0)
 * Opens custom dialogue (tableAddr, msgId) via sub_0804E3B4, then copies 4 u16s from
 * srcHalfwordsAddr (RS dat_0804E0CC) to [[sl+0x2C]+0x68] via CopyHalfwords (len=8).
 */
void RomGbaDialogueOpenWithIconsCb(const u8 *ewram, u32 slAddr, u32 tableAddr, u32 msgId,
                                   u32 srcHalfwordsAddr,
                                   const struct RomGbaDialogueOpenWithIconsCalls *calls,
                                   void *ctx) {
    u32 dlgPtr;

    if (!ewram || !calls || !calls->openCustomDialogue || !calls->copyHalfwords ||
        !ew_ok(slAddr + 0x2Cu, 4u, 4u)) {
        return;
    }
    calls->openCustomDialogue(ctx, tableAddr, msgId);
    dlgPtr = ew_r32(ewram, slAddr + 0x2Cu);
    calls->copyHalfwords(ctx, srcHalfwordsAddr, dlgPtr + 0x68u, 8u);
}

/* RS 0x0804E610 / BM 0x0804E618 (sub_0804E610)
 * Selects script msgIndex from archive [r5+0x30], resets text-window fields, calls
 * sub_0805393C and sub_0804E66C(0x0C00). Returns the computed script pointer (asm r4).
 */
u32 RomGbaTextWindowSelectScriptCb(u8 *ewram, const u8 *rom, u32 romSize, u32 msgIndex, u32 r5,
                                   const struct RomGbaTextWindowSelectScriptCalls *calls,
                                   void *ctx) {
    u32 archiveAddr, entryOff, scriptPtr;

    if (!ewram || !calls || !ew_ok(r5, 0x95u, 4u)) {
        return 0u;
    }
    ew_w8(ewram, r5 + 1u, msgIndex);
    archiveAddr = ew_r32(ewram, r5 + 0x30u);
    entryOff = sc03c_read_u16(ewram, rom, romSize, archiveAddr + (msgIndex << 1));
    scriptPtr = archiveAddr + entryOff;
    ew_w32(ewram, r5 + 0x2Cu, scriptPtr);
    ew_w32(ewram, r5 + 0x34u, scriptPtr);
    ew_w8(ewram, r5 + 4u, 0u);
    ew_w32(ewram, r5 + 0x64u, 0u);
    ew_w8(ewram, r5 + 0x12u, 0u);
    ew_w8(ewram, r5 + 2u, 0u);
    ew_w8(ewram, r5 + 0x17u, 0u);
    ew_w8(ewram, r5 + 0x3Du, 0u);
    ew_w32(ewram, r5 + 0x80u, 0u);
    ew_w32(ewram, r5 + 0x74u, 1u);
    ew_w8(ewram, r5 + 0x11u, ew_r8(ewram, r5 + 8u));
    ew_w8(ewram, r5 + 0x94u, ew_r8(ewram, r5 + 0x18u));
    if (calls->init5393C) {
        calls->init5393C(ctx, ew_r8(ewram, r5 + 0x18u));
    }
    if (calls->clearFlags4E66C) {
        calls->clearFlags4E66C(ctx, 0x0C00u, r5);
    }
    return scriptPtr;
}

/* RS 0x0804E66C / BM 0x0804E674 (sub_0804E66C)
 * Clears bitmask in text-window flags halfword [r5+0x3E].
 */
void RomGbaTextWindowClearFlags(u8 *ewram, u32 mask, u32 r5) {
    if (!ewram || !ew_ok(r5 + 0x3Eu, 2u, 2u)) {
        return;
    }
    ew_w16(ewram, r5 + 0x3Eu, ew_r16(ewram, r5 + 0x3Eu) & ~mask);
}

/* RS 0x0804E678 / BM 0x0804E680 (sub_0804E678)
 * Tests bitmask against text-window flags halfword [r5+0x3E]. Returns (mask & flags) in r0.
 */
u32 RomGbaTextWindowTestFlags(const u8 *ewram, u32 mask, u32 r5) {
    if (!ewram || !ew_ok(r5 + 0x3Eu, 2u, 2u)) {
        return 0u;
    }
    return mask & ew_r16(ewram, r5 + 0x3Eu);
}
