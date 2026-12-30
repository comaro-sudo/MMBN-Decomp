/*
 * cprep95: HUD, inventory and PET menu drawing (ROM-traced EWRAM + callback C).
 * Covers 28 ROM functions from asm/code_02.s (0x08029342..0x080300B4 RS; BM = RS + 4).
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static inline u32 mem_r8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram != NULL && ew_ok(addr, 1u, 1u)) {
        return ew_r8(ewram, addr);
    }
    if (rom != NULL && addr >= ROM_BASE && (addr - ROM_BASE) < romSize) {
        return rom[addr - ROM_BASE];
    }
    return 0u;
}

static inline u32 mem_r16(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram != NULL && ew_ok(addr, 2u, 1u)) {
        return ew_r8(ewram, addr) | (ew_r8(ewram, addr + 1u) << 8);
    }
    if (rom != NULL && addr >= ROM_BASE && (addr - ROM_BASE) + 2u <= romSize) {
        u32 off = addr - ROM_BASE;
        return (u32)rom[off] | ((u32)rom[off + 1u] << 8);
    }
    return 0u;
}

static inline u32 mem_r32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram != NULL && ew_ok(addr, 4u, 1u)) {
        return ew_r8(ewram, addr)
             | (ew_r8(ewram, addr + 1u) << 8)
             | (ew_r8(ewram, addr + 2u) << 16)
             | (ew_r8(ewram, addr + 3u) << 24);
    }
    if (rom != NULL && addr >= ROM_BASE && (addr - ROM_BASE) + 4u <= romSize) {
        u32 off = addr - ROM_BASE;
        return (u32)rom[off]
             | ((u32)rom[off + 1u] << 8)
             | ((u32)rom[off + 2u] << 16)
             | ((u32)rom[off + 3u] << 24);
    }
    return 0u;
}

/* 1. RS 0x08029342, BM 0x08029346: Load HP box graphics via DmaQueue_PushMode2 (0x0800087C). */
void RomGbaHpBoxLoadGraphicsCb(const u8 *ewram, u32 slAddr,
                               const struct RomGbaHpBoxGfxAddrs *addrs,
                               const struct RomGbaHpBoxLoadGraphicsCalls *calls, void *ctx) {
    u32 gsAddr;
    u32 area;
    if (ewram == NULL || addrs == NULL || calls == NULL || calls->dmaPushMode2 == NULL) return;
    if (!ew_ok(slAddr + 0x40u, 4u, 4u)) return;
    gsAddr = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gsAddr + 4u, 1u, 1u)) return;
    area = ew_r8(ewram, gsAddr + 4u);
    if (area < 0x80u) {
        calls->dmaPushMode2(ctx, addrs->realTiles0, 0x06017200u, 0x200u);
        calls->dmaPushMode2(ctx, addrs->realTiles1, 0x06017400u, 0x80u);
        calls->dmaPushMode2(ctx, addrs->realPal,    0x030027C0u, 0x20u);
    } else {
        calls->dmaPushMode2(ctx, addrs->cyberTiles, 0x06017200u, 0x340u);
        calls->dmaPushMode2(ctx, addrs->cyberPal,   0x030027C0u, 0x20u);
    }
}

/* 2. RS 0x080294DC, BM 0x080294E0: Queue cycling HUD OAM icon and advance [r5+5] mod 24.
 * tableAddr = 0x08029514 (RS) / 0x08029518 (BM). */
void RomGbaHudIconCycleDrawCb(u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                              u32 setIdx, u32 r5,
                              const struct RomGbaHudOamCalls *calls, void *ctx) {
    u32 step;
    u32 xByte;
    if (ewram == NULL || !ew_ok(r5 + 5u, 1u, 1u)) return;
    step = ew_r8(ewram, r5 + 5u);
    xByte = mem_r8(ewram, rom, romSize, tableAddr + setIdx * 0x18u + step);
    if (calls != NULL && calls->queueOam25C84 != NULL) {
        calls->queueOam25C84(ctx, 0x80000003u | (xByte << 16), 0x0000C790u, 1u, 0u);
    }
    step = ew_r8(ewram, r5 + 5u) + 1u;
    if ((s32)step >= 0x18) step = 0u;
    ew_w8(ewram, r5 + 5u, step);
}

/* 3. RS 0x08029544, BM 0x08029548: Queue static HUD OAM icon. */
void RomGbaHudStaticIconDrawCb(const struct RomGbaHudOamCalls *calls, void *ctx) {
    if (calls != NULL && calls->queueOam25C84 != NULL) {
        calls->queueOam25C84(ctx, 0x40120006u, 0x0000C7A0u, 1u, 0u);
    }
}

/* 4. RS 0x080296E0, BM 0x080296E4: Step overworld HP counter toward [sl+0x40]+0x20 and draw 4 digits + frame.
 * palBaseAddr = dat_086A009C (RS, differs RS/BM). */
void RomGbaHudZennyCounterDrawCb(u8 *ewram, u32 slAddr, u32 r5, u32 palBaseAddr,
                                 const struct RomGbaHudCounterDrawCalls *calls, void *ctx) {
    u32 gsAddr;
    s32 target;
    s32 shown;
    u32 deltaState = 0u;
    u32 hp;
    u32 quarterMax;
    u32 palOff;
    u32 bcd;
    u32 hasNonZero = 0u;
    s32 shift;
    u32 x = 8u;

    if (ewram == NULL || !ew_ok(slAddr + 0x40u, 4u, 4u) || !ew_ok(r5 + 8u, 2u, 2u)) return;
    gsAddr = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gsAddr + 0x20u, 4u, 2u)) return;

    target = (s32)ew_r16(ewram, gsAddr + 0x20u);
    shown = (s32)ew_r16(ewram, r5 + 8u);
    if (target < shown) {
        deltaState = 1u;
        shown -= 4;
        if (shown < target) shown = target;
    } else if (target > shown) {
        deltaState = 2u;
        shown += 4;
        if (shown >= target) shown = target;
    }
    ew_w16(ewram, r5 + 8u, (u32)shown);

    gsAddr = ew_r32(ewram, slAddr + 0x40u);
    hp = ew_r16(ewram, gsAddr + 0x20u);
    quarterMax = ew_r16(ewram, gsAddr + 0x22u) >> 2;
    if (deltaState == 0u) {
        palOff = ((s32)hp <= (s32)quarterMax) ? 0x20u : 0u;
    } else {
        palOff = deltaState << 5;
    }
    if (calls != NULL && calls->copyByEightWords != NULL) {
        calls->copyByEightWords(ctx, palBaseAddr + palOff, 0x030027C0u, 0x20u);
    }

    bcd = (calls != NULL && calls->bcdConvert != NULL)
          ? calls->bcdConvert(ctx, ew_r16(ewram, r5 + 8u)) : 0u;
    for (shift = 12; shift >= 0; shift -= 4) {
        u32 digit = (bcd >> (u32)shift) & 0xFu;
        u32 a0 = (x << 16) | 0x00008000u;
        u32 a1;
        if (digit == 0u) {
            if (hasNonZero == 0u && shift != 0) {
                digit = 0xBu;
            }
        } else {
            hasNonZero = 1u;
        }
        a1 = 0x0000C792u + (digit << 1);
        if (calls != NULL && calls->queueOam25C84 != NULL) {
            calls->queueOam25C84(ctx, a0, a1, 1u, 0u);
        }
        x += 8u;
    }
    if (calls != NULL && calls->queueOam25C84 != NULL) {
        calls->queueOam25C84(ctx, 0x00008000u, 0x0000C790u, 1u, 0u);
        calls->queueOam25C84(ctx, 0x10288000u, 0x0000C790u, 1u, 0u);
    }
}

/* 5. RS 0x08029F76, BM 0x08029F7A: Returns 1 only when 0x08005B7C is non-zero and the other 5 checks are 0. */
u32 RomGbaPetOpenAllowedCb(const struct RomGbaPetOpenAllowedCalls *calls, void *ctx) {
    if (calls == NULL) return 0u;
    if (calls->checkFadeClear == NULL || calls->checkFadeClear(ctx) == 0u) return 0u;
    if (calls->testEventFlag == NULL) return 0u;
    if (calls->testEventFlag(ctx, 0x11u, 0x76u) != 0u) return 0u;
    if (calls->testEventFlag(ctx, 0x11u, 0x78u) != 0u) return 0u;
    if (calls->checkA6F7A != NULL && calls->checkA6F7A(ctx) != 0u) return 0u;
    if (calls->checkTextFlag53918 != NULL && calls->checkTextFlag53918(ctx, 0x80u) != 0u) return 0u;
    if (calls->checkCutscene2BDA2 != NULL && calls->checkCutscene2BDA2(ctx) != 0u) return 0u;
    return 1u;
}

/* 6. RS 0x0802A760, BM 0x0802A764: Returns tableBase + index * 0x14.
 * tableBase = dat_0809CEC8 (RS, differs RS/BM). */
u32 RomGbaCutsceneActorSpawnEntry(u32 tableBase, u32 index) {
    return tableBase + index * 0x14u;
}

/* 7. RS 0x0802D6AC, BM 0x0802D6B0: Resolve NaviCust part by colour (0x0802D6E8) then add (0x0802D42C). */
u32 RomGbaInventoryAddNaviCustCb(u32 partId, u32 colour, u32 count,
                                 const struct RomGbaInventoryAddNaviCustCalls *calls, void *ctx) {
    u32 resolved = 0u;
    if (calls != NULL && calls->findByColour != NULL) {
        resolved = calls->findByColour(ctx, partId, colour);
    }
    if (calls != NULL && calls->inventoryAdd != NULL) {
        return calls->inventoryAdd(ctx, resolved, count);
    }
    return resolved;
}

/* 8. RS 0x0802D6DC, BM 0x0802D6E0: Resolve NaviCust part by colour (0x0802D6E8) then query (0x0802D4A8). */
u32 RomGbaInventoryGetNaviCustCb(u32 partId, u32 colour,
                                 const struct RomGbaInventoryGetNaviCustCalls *calls, void *ctx) {
    u32 resolved = 0u;
    if (calls != NULL && calls->findByColour != NULL) {
        resolved = calls->findByColour(ctx, partId, colour);
    }
    if (calls != NULL && calls->inventoryGet != NULL) {
        return calls->inventoryGet(ctx, resolved);
    }
    return resolved;
}

/* 9. RS 0x0802D6E8, BM 0x0802D6EC: Scan 4 colour variants of NaviCust part (id - 0xC0) via 0x08046D9C. */
u32 RomGbaNaviCustPartIndexByColourCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                      u32 partId, u32 colour,
                                      const struct RomGbaNaviCustPartByColourCalls *calls, void *ctx) {
    u32 baseId = partId - 0xC0u;
    u32 i;
    for (i = 0u; i < 4u; i++) {
        u32 recAddr = (calls != NULL && calls->getProgram != NULL)
                      ? calls->getProgram(ctx, baseId + i) : 0u;
        if (mem_r8(ewram, rom, romSize, recAddr + 3u) == colour) {
            return baseId + i + 0xC0u;
        }
    }
    return 0u;
}

/* 10. RS 0x0802DA10, BM 0x0802DA14: Clear mask bits of word at 0x0200F770 + 8. */
void RomGbaMenuFlagsClear(u8 *ewram, u32 mask) {
    const u32 addr = 0x0200F778u;
    if (ewram == NULL || !ew_ok(addr, 4u, 4u)) return;
    ew_w32(ewram, addr, ew_r32(ewram, addr) & ~mask);
}

/* 11. RS 0x0802DCEC, BM 0x0802DCF0: Copy 8 menu list halfwords to IWRAM 0x03002C20. */
void RomGbaMenuListCopy8Cb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                           const struct RomGbaMenuListCopy8Calls *calls, void *ctx) {
    u32 dst = 0x03002C20u;
    u32 i;
    if (ewram == NULL || !ew_ok(r5, 5u, 1u)) return;
    for (i = 0u; i < 8u; i++) {
        u32 src = (calls != NULL && calls->lookupEntry2DD98 != NULL)
                  ? calls->lookupEntry2DD98(ctx) : 0u;
        u32 val;
        if (calls != NULL && calls->testEventFlag != NULL &&
            calls->testEventFlag(ctx, 0x11u, 0x6Eu) != 0u) {
            src += 4u;
        }
        if (ew_r8(ewram, r5) != 0x14u && i == ew_r8(ewram, r5 + 4u)) {
            src += 2u;
        }
        val = mem_r16(ewram, rom, romSize, src);
        if (calls != NULL && calls->writeIwram16 != NULL) {
            calls->writeIwram16(ctx, dst, (u16)val);
        }
        dst += 2u;
    }
}

/* 12. RS 0x0802DD24, BM 0x0802DD28: When flag 0x116E is set, write 3 halfwords near 0x03002C10.
 * table0Addr = 0x0802DD6C (RS) / 0x0802DD70 (BM), table1Addr = 0x0802DD84 (RS) / 0x0802DD88 (BM). */
void RomGbaMenuCursorSpritesCb(const u8 *ewram, const u8 *rom, u32 romSize,
                               u32 table0Addr, u32 table1Addr,
                               const struct RomGbaMenuCursorSpritesCalls *calls, void *ctx) {
    u32 idx;
    u32 v0;
    u32 v1;
    if (ewram == NULL || !ew_ok(0x0200A448u, 4u, 4u)) return;
    idx = ew_r32(ewram, 0x0200A448u);
    if (calls == NULL || calls->testEventFlag == NULL) return;
    if (calls->testEventFlag(ctx, 0x11u, 0x6Eu) == 0u) return;
    v0 = mem_r32(ewram, rom, romSize, table0Addr + (idx << 2));
    v1 = mem_r32(ewram, rom, romSize, table1Addr + (idx << 2));
    if (calls->writeIwram16 != NULL) {
        calls->writeIwram16(ctx, 0x03002C10u + 0x0Cu, (u16)v0);
        calls->writeIwram16(ctx, 0x03002C10u + 0x1Cu, (u16)v1);
        calls->writeIwram16(ctx, 0x03002C10u + 0x1Eu, (u16)v1);
    }
}

/* 13. RS 0x0802DF60, BM 0x0802DF64: Enter title/PET mode 4. */
void RomGbaGameEnterTitleModeCb(u8 *ewram, u32 slAddr,
                                const struct RomGbaGameEnterTitleModeCalls *calls, void *ctx) {
    u32 p0;
    u32 p40;
    u32 p8;
    if (ewram == NULL || !ew_ok(slAddr, 0x44u, 4u)) return;
    p0 = ew_r32(ewram, slAddr);
    p40 = ew_r32(ewram, slAddr + 0x40u);
    p8 = ew_r32(ewram, slAddr + 8u);
    if (ew_ok(p0, 1u, 1u)) ew_w8(ewram, p0, 4u);
    if (ew_ok(p40, 1u, 1u)) ew_w8(ewram, p40, 0u);
    if (ew_ok(p8, 2u, 2u)) ew_w16(ewram, p8, 0x0040u);
    if (calls == NULL) return;
    if (calls->setBgPreset != NULL) calls->setBgPreset(ctx, 6u);
    if (calls->subA8EB0 != NULL) calls->subA8EB0(ctx);
    if (calls->sub4E558 != NULL) calls->sub4E558(ctx);
    if (calls->sub53908 != NULL) calls->sub53908(ctx, 0x40u);
}

/* 14. RS 0x0802DF94, BM 0x0802DF98: Zero-fill 0x64 bytes at [sl+0x34] and seed state bytes. */
void RomGbaGameResetFieldRecordCb(u8 *ewram, u32 slAddr,
                                  const struct RomGbaGameResetFieldRecordCalls *calls, void *ctx) {
    u32 rec;
    u32 gs;
    if (ewram == NULL || !ew_ok(slAddr, 0x44u, 4u)) return;
    rec = ew_r32(ewram, slAddr + 0x34u);
    if (calls != NULL && calls->zeroFillByWord != NULL) {
        calls->zeroFillByWord(ctx, rec, 0x64u);
    }
    if (ew_ok(0x0200F774u, 1u, 1u) && ew_ok(rec, 1u, 1u)) {
        ew_w8(ewram, rec, (ew_r8(ewram, 0x0200F774u) << 2) & 0xFFu);
    }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (ew_ok(gs + 4u, 2u, 2u) && ew_ok(gs + 0xCu, 2u, 2u)) {
        ew_w16(ewram, gs + 0xCu, ew_r16(ewram, gs + 4u));
    }
}

/* 15. RS 0x0802F038, BM 0x0802F03C: Convert r3 via BCD and write 2-digit tile pair. */
void RomGbaOamListDigitsPairCb(u8 *ewram, u32 dstAddr, u32 flag, u32 value, u32 row,
                               const struct RomGbaOamListDigitsPairCalls *calls, void *ctx) {
    u32 baseTile;
    u32 bcd;
    u32 hi;
    u32 lo;
    u32 off;
    u32 i;
    if (ewram == NULL || !ew_ok(dstAddr + (row << 3), 8u, 2u)) return;
    if (flag == 0u) {
        baseTile = 0x0200u;
        value = 0u;
    } else {
        baseTile = 0x0202u;
    }
    bcd = (calls != NULL && calls->bcdConvert != NULL) ? calls->bcdConvert(ctx, value) : 0u;
    hi = bcd >> 4;
    lo = bcd & 0xFu;
    off = row << 3;
    for (i = 0u; i < 2u; i++) {
        u32 d = (i == 0u) ? hi : lo;
        u32 tile = (i == 0u && d == 0u) ? 0x0200u : (baseTile + (d << 1));
        ew_w16(ewram, dstAddr + off, tile);
        ew_w16(ewram, dstAddr + off + 4u, tile + 1u);
        off += 2u;
    }
}

/* 16. RS 0x0802F098, BM 0x0802F09C: Copy chip icon tiles to VRAM and tilemap entry to EWRAM.
 * tableAddr = 0x0802F408 (RS) / 0x0802F40C (BM). */
void RomGbaMenuIconTilesCopyCb(u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                               u32 dstAddr, u32 chipId, u32 modeOff, u32 r5, u32 row,
                               const struct RomGbaMenuIconTilesCopyCalls *calls, void *ctx) {
    u32 rowOff = row * 8u;
    if (ewram == NULL || !ew_ok(r5 + 0x3Cu, 4u, 4u)) return;
    if (chipId == 0u) {
        u32 src;
        ew_w32(ewram, r5 + 0x3Cu, ew_r32(ewram, r5 + 0x3Cu) + 0x80u);
        src = mem_r32(ewram, rom, romSize, tableAddr + modeOff + 0x10u) + rowOff;
        if (calls != NULL && calls->copyWords != NULL) {
            calls->copyWords(ctx, src, dstAddr + rowOff, 8u);
        }
    } else {
        u32 chipRec = (calls != NULL && calls->getChip != NULL) ? calls->getChip(ctx, chipId) : 0u;
        u32 iconSrc = mem_r32(ewram, rom, romSize, chipRec + 0x20u);
        u32 vramOff = ew_r32(ewram, r5 + 0x3Cu);
        u32 src;
        ew_w32(ewram, r5 + 0x3Cu, vramOff + 0x80u);
        if (calls != NULL && calls->dmaPushMode1 != NULL) {
            calls->dmaPushMode1(ctx, iconSrc, 0x06006800u + vramOff, 0x80u);
        }
        src = mem_r32(ewram, rom, romSize, tableAddr + modeOff) + rowOff;
        if (calls != NULL && calls->copyWords != NULL) {
            calls->copyWords(ctx, src, dstAddr + rowOff, 8u);
        }
    }
}

/* 17. RS 0x0802F154, BM 0x0802F158: Blank or draw chip name tiles via 0x0802F5D0. */
void RomGbaMenuChipNameTilesCb(u8 *ewram, const u8 *rom, u32 romSize,
                               const struct RomGbaChipNameBankAddrs *banks,
                               u32 dstAddr, u32 chipId, u32 row,
                               const struct RomGbaMenuChipNameTilesCalls *calls, void *ctx) {
    u32 r2 = dstAddr + row * 0x20u;
    u32 r3 = r2 + 0x10u;
    if (ewram == NULL || !ew_ok(r2, 0x20u, 2u)) return;
    if (chipId == 0u) {
        u32 i;
        for (i = 0u; i < 0x10u; i += 2u) {
            ew_w16(ewram, r2 + i, 0x0200u);
        }
        for (i = 0u; i < 0x10u; i += 2u) {
            ew_w16(ewram, r3 + i, 0x0200u);
        }
    } else {
        u32 bankAddr = (banks != NULL) ? banks->bank0 : 0u;
        u32 idx = chipId;
        if ((s32)chipId > 0xFF) {
            if ((s32)chipId >= 0x137) {
                u32 extTbl = (banks != NULL) ? banks->extTable : 0u;
                bankAddr = mem_r32(ewram, rom, romSize, extTbl + ((chipId - 0x137u) << 2));
                idx = 0u;
            } else {
                bankAddr = (banks != NULL) ? banks->bank1 : 0u;
                idx = chipId - 0x100u;
            }
        }
        if (calls != NULL && calls->drawNameTiles2F5D0 != NULL) {
            calls->drawNameTiles2F5D0(ctx, bankAddr, idx, r2, r3, 0x0200u);
        }
    }
}

/* 18. RS 0x0802F1F0, BM 0x0802F1F4: Copy 8-byte element icon tiles from table 0x0802F408. */
void RomGbaMenuChipElementTilesCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                                  u32 dstAddr, u32 chipId, u32 row,
                                  const struct RomGbaMenuChipElementTilesCalls *calls, void *ctx) {
    u32 tblOff = (chipId == 0u) ? 0x14u : 4u;
    u32 chipRec = (calls != NULL && calls->getChip != NULL) ? calls->getChip(ctx, chipId) : 0u;
    u32 elem = mem_r8(ewram, rom, romSize, chipRec + 7u);
    u32 src;
    if (elem == 0xDu) elem = 0xCu;
    src = mem_r32(ewram, rom, romSize, tableAddr + tblOff) + (elem << 3);
    if (calls != NULL && calls->copyWords != NULL) {
        calls->copyWords(ctx, src, dstAddr + row * 8u, 8u);
    }
}

/* 19. RS 0x0802F228, BM 0x0802F22C: Write 2 consecutive tile ids for chip code letter. */
void RomGbaMenuChipCodeCell(u8 *ewram, u32 dstAddr, u32 flag, u32 code, u32 row) {
    u32 tile;
    u32 word;
    u32 dst = dstAddr + row * 4u;
    if (ewram == NULL || !ew_ok(dst, 4u, 4u)) return;
    tile = (flag == 0u) ? 0x0200u : (0x0216u + (code << 1));
    word = tile | ((tile + 1u) << 16);
    ew_w32(ewram, dst, word);
}

/* 20. RS 0x0802F254, BM 0x0802F258: Split chip byte +6 by 10 (svc 6) into 2 tile ids + copy table word. */
void RomGbaMenuChipPowerCellsCb(u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                                u32 dstAddr, u32 chipId, u32 row,
                                const struct RomGbaMenuChipPowerCellsCalls *calls, void *ctx) {
    u32 chipRec;
    u32 mb;
    u32 tens = 0u;
    u32 ones = 0u;
    u32 word0;
    u32 dst = dstAddr + row * 8u;
    u32 tblOff;
    u32 wordPtr;
    if (ewram == NULL || !ew_ok(dst, 8u, 4u)) return;
    chipRec = (calls != NULL && calls->getChip != NULL) ? calls->getChip(ctx, chipId) : 0u;
    mb = mem_r8(ewram, rom, romSize, chipRec + 6u);
    if (calls != NULL && calls->swiDiv != NULL) {
        calls->swiDiv(ctx, mb, 10u, &tens, &ones);
    } else {
        tens = mb / 10u;
        ones = mb % 10u;
    }
    if (chipId == 0u) {
        word0 = 0u;
    } else {
        u32 hi = (ones + 0x038Fu) << 16;
        u32 lo = tens + ((tens == 0u) ? 0x0200u : 0x038Fu);
        word0 = hi | lo;
    }
    ew_w32(ewram, dst, word0);
    tblOff = (chipId == 0u) ? 0x18u : 8u;
    wordPtr = mem_r32(ewram, rom, romSize, tableAddr + tblOff);
    ew_w32(ewram, dst + 4u, mem_r32(ewram, rom, romSize, wordPtr));
}

/* 21. RS 0x0802F2C4, BM 0x0802F2C8: Redraw up to 7 chip-list rows and map 6 tile columns.
 * tabTilemapAddr = dat_0802E810 (RS) / dat_0802E814 (BM). */
void RomGbaMenuChipListRedrawCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                                u32 r5, u32 topIdx, u32 tabTilemapAddr,
                                const struct RomGbaMenuChipListRedrawCalls *calls, void *ctx) {
    u32 folderBase;
    u32 r7;
    u32 tabChar;
    s32 colOff;
    u32 xBase;
    u32 tabCnt;
    u32 tabXPtr;
    s32 tabX;

    if (ewram == NULL || !ew_ok(slAddr, 0x50u, 4u) || !ew_ok(r5, 0x54u, 4u)) return;
    folderBase = ew_r32(ewram, slAddr + 0x4Cu) + ew_r8(ewram, r5 + 0xCu) * 0x3Cu;
    ew_w32(ewram, r5 + 0x3Cu, 0u);
    for (r7 = 0u; r7 < 7u; r7++, topIdx++) {
        u32 entry = ew_ok(folderBase + topIdx * 2u, 2u, 2u) ? ew_r16(ewram, folderBase + topIdx * 2u) : 0u;
        u32 code = entry >> 9;
        u32 chipId = entry & 0x1FFu;
        if (calls != NULL && calls->check2FA40 != NULL && calls->check2FA40(ctx, chipId, code) != 0u) {
            break;
        }
        if (calls != NULL && calls->drawCodeCell != NULL) calls->drawCodeCell(ctx, 0x02016180u, chipId, code, r7);
        if (calls != NULL && calls->drawIconTiles != NULL) calls->drawIconTiles(ctx, 0x02016100u, chipId, 0u, r5, r7);
        if (calls != NULL && calls->drawNameTiles != NULL) calls->drawNameTiles(ctx, 0x02016000u, chipId, r7);
        if (calls != NULL && calls->drawElemTiles != NULL) calls->drawElemTiles(ctx, 0x02016140u, chipId, r7);
        if (calls != NULL && calls->drawPowerCells != NULL) calls->drawPowerCells(ctx, 0x020161A0u, chipId, r7);
    }
    tabChar = ew_r8(ewram, 0x02001E9Cu + ew_r8(ewram, r5 + 0xCu)) & 0xFu;
    if (calls != NULL && calls->drawTextLine != NULL) calls->drawTextLine(ctx, 0u, tabChar);
    if (ew_r32(ewram, r5 + 0x50u) != 0u && calls != NULL && calls->clearWork2FA58 != NULL) {
        calls->clearWork2FA58(ctx);
    }
    colOff = (s32)(s8)mem_r8(ewram, rom, romSize, ew_r32(ewram, r5 + 0x44u) + ew_r8(ewram, r5 + 0xCu));
    xBase = ew_r8(ewram, r5 + 0x12u);
    if (calls != NULL && calls->bgCopyTilemap1 != NULL) {
        calls->bgCopyTilemap1(ctx, (u32)((s32)xBase + colOff),        4u, 2u, 0x02016100u, 2u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)((s32)(xBase + 2u) + colOff), 4u, 2u, 0x02016000u, 8u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)((s32)(xBase + 0xAu) + colOff), 4u, 2u, 0x02016140u, 2u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)((s32)(xBase + 0xCu) + colOff), 4u, 2u, 0x02016180u, 1u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)((s32)(xBase + 0xDu) + colOff), 4u, 2u, 0x020161A0u, 2u, 0xEu);

        tabCnt = ew_r8(ewram, ew_r32(ewram, slAddr + 0x44u) + 6u) - 1u;
        tabXPtr = mem_r32(ewram, rom, romSize, ew_r32(ewram, r5 + 0x40u) + (tabCnt << 2));
        tabX = (s32)(s8)mem_r8(ewram, rom, romSize, tabXPtr + ew_r8(ewram, r5 + 0xCu));
        calls->bgCopyTilemap1(ctx, (u32)(tabX + (s32)ew_r8(ewram, r5 + 0x12u)), 2u, 3u, tabTilemapAddr, 8u, 2u);
    }
    if (calls != NULL && calls->finish2F9B4 != NULL) {
        calls->finish2F9B4(ctx, r5);
    }
}

/* 22. RS 0x0802F434, BM 0x0802F438: Draw menu tab header tile rect and store [r5+0x44]. */
void RomGbaMenuTabHeaderDrawCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 r5,
                               const struct RomGbaTabHeaderTables *tbl,
                               const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx) {
    u32 tabIdx;
    u32 w;
    u32 x;
    u32 subTbl;
    u32 src;
    if (ewram == NULL || tbl == NULL || !ew_ok(slAddr + 0x44u, 4u, 4u) || !ew_ok(r5, 0x48u, 4u)) return;
    tabIdx = ew_r8(ewram, ew_r32(ewram, slAddr + 0x44u) + 6u) - 1u;
    w = mem_r8(ewram, rom, romSize, tbl->widthsAddr + tabIdx);
    x = mem_r8(ewram, rom, romSize, tbl->xAddr + tabIdx);
    ew_w32(ewram, r5 + 0x44u, mem_r32(ewram, rom, romSize, tbl->colOffTblAddr + (tabIdx << 2)));
    subTbl = mem_r32(ewram, rom, romSize, tbl->tilemapTblAddr + (tabIdx << 2));
    src = mem_r32(ewram, rom, romSize, subTbl + (ew_r8(ewram, r5 + 0xCu) << 2));
    if (calls != NULL && calls->bgCopyTilemap1 != NULL) {
        calls->bgCopyTilemap1(ctx, x, 2u, 1u, src, w, 0x11u);
    }
}

/* 23. RS 0x0802F4C0, BM 0x0802F4C4: Copy 0x14 bytes of tab label glyphs to 0x02016400 and map rect. */
void RomGbaMenuTabLabelDrawCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 r5,
                              u32 glyphTblAddr, u32 xTblAddr,
                              const struct RomGbaMenuTabLabelDrawCalls *calls, void *ctx) {
    u32 t1;
    u32 t2;
    u32 p1;
    u32 p2;
    u32 src;
    u32 xp;
    u32 x;
    if (ewram == NULL || !ew_ok(slAddr + 0x40u, 8u, 4u) || !ew_ok(r5 + 0xCu, 1u, 1u)) return;
    t1 = ew_r8(ewram, ew_r32(ewram, slAddr + 0x44u) + 6u) - 1u;
    t2 = ew_r8(ewram, ew_r32(ewram, slAddr + 0x40u) + 2u);
    p1 = mem_r32(ewram, rom, romSize, glyphTblAddr + (t1 << 2));
    p2 = mem_r32(ewram, rom, romSize, p1 + (t2 << 2));
    src = mem_r32(ewram, rom, romSize, p2 + (ew_r8(ewram, r5 + 0xCu) << 2));
    if (calls != NULL && calls->copyWords != NULL) {
        calls->copyWords(ctx, src, 0x02016400u, 0x14u);
    }
    t1 = ew_r8(ewram, ew_r32(ewram, slAddr + 0x44u) + 6u) - 1u;
    t2 = ew_r8(ewram, ew_r32(ewram, slAddr + 0x40u) + 2u);
    xp = mem_r32(ewram, rom, romSize, xTblAddr + (t1 << 2));
    x = mem_r8(ewram, rom, romSize, xp + t2);
    if (calls != NULL && calls->bgCopyTilemap1 != NULL) {
        calls->bgCopyTilemap1(ctx, x, 2u, 1u, 0x02016400u, 5u, 2u);
    }
}

/* 24. RS 0x0802F590, BM 0x0802F594: Draw menu text line via 0x0805397C. */
void RomGbaMenuTextLineDrawCb(const u8 *rom, u32 romSize, u32 index, u32 lineId,
                              const struct RomGbaMenuTextLineAddrs *addrs,
                              const struct RomGbaMenuTextLineDrawCalls *calls, void *ctx) {
    u32 vramDst;
    u32 ewDst;
    if (addrs == NULL || calls == NULL || calls->drawText5397C == NULL) return;
    vramDst = mem_r32(NULL, rom, romSize, addrs->vramDstTbl + (index << 2));
    ewDst = mem_r32(NULL, rom, romSize, addrs->ewDstTbl + (index << 2));
    calls->drawText5397C(ctx, addrs->archiveAddr, lineId, ewDst, vramDst, 8u, 1u, addrs->fontAddr, 0u);
}

/* 25. RS 0x0802F614, BM 0x0802F618: Clear 2 tile rects via BgFillRect (0x08001E18) when [r5+0xC] != [r5+0xD]. */
void RomGbaMenuClearTabColumnsCb(const u8 *ewram, u32 r5,
                                 const struct RomGbaBgFillRectCalls *calls, void *ctx) {
    if (ewram == NULL || !ew_ok(r5 + 0xCu, 2u, 1u)) return;
    if (ew_r8(ewram, r5 + 0xCu) != ew_r8(ewram, r5 + 0xDu)) {
        if (calls != NULL && calls->bgFillRect != NULL) {
            calls->bgFillRect(ctx, 0u, 4u, 2u, 0u, 0x20u, 0x14u);
            calls->bgFillRect(ctx, 0u, 2u, 3u, 0u, 0x20u, 0x14u);
        }
    }
}

/* 26. RS 0x0802F6F0, BM 0x0802F6F4: Lookup [[sl+0x70]+5] in 4-byte table and store index (0..4) at 0x0200A448. */
u32 RomGbaMenuTabIndexLookup(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 tableAddr) {
    u32 val;
    u32 i;
    if (ewram == NULL || !ew_ok(slAddr + 0x70u, 4u, 4u) || !ew_ok(0x0200A448u, 4u, 4u)) return 4u;
    val = ew_r8(ewram, ew_r32(ewram, slAddr + 0x70u) + 5u);
    for (i = 0u; i < 4u; i++) {
        if (mem_r8(ewram, rom, romSize, tableAddr + i) == val) {
            break;
        }
    }
    ew_w32(ewram, 0x0200A448u, i);
    return i;
}

/* 27. RS 0x08030004, BM 0x08030008: Map scroll mark tile rect at ([r5+0x12] - 0x20, 2). */
void RomGbaMenuDrawScrollMarkCb(const u8 *ewram, u32 r5, u32 tilemapAddr,
                                const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx) {
    u32 x;
    if (ewram == NULL || !ew_ok(r5 + 0x12u, 1u, 1u)) return;
    x = ew_r8(ewram, r5 + 0x12u) - 0x20u;
    if (calls != NULL && calls->bgCopyTilemap1 != NULL) {
        calls->bgCopyTilemap1(ctx, x, 2u, 1u, tilemapAddr, 0x3Cu, 0x11u);
    }
}

/* 28. RS 0x080300B4, BM 0x080300B8: Redraw 7 folder rows from 0x0201C000 and map 7 tile columns.
 * tabTilemapAddr = dat_0802FAA0 (RS) / dat_0802FAA4 (BM). */
void RomGbaFolderListRedrawCb(u8 *ewram, u32 r5, u32 tabTilemapAddr,
                              const struct RomGbaFolderListRedrawCalls *calls, void *ctx) {
    u32 idx;
    u32 r7;
    s32 xBase;
    if (ewram == NULL || !ew_ok(r5, 0x40u, 4u)) return;
    ew_w32(ewram, r5 + 0x3Cu, 0x0400u);
    idx = ew_r16(ewram, r5 + 0x20u);
    for (r7 = 0u; r7 < 7u; r7++, idx++) {
        u32 rec = 0x0201C000u + idx * 0x20u;
        u32 chipId = ew_ok(rec, 0x20u, 4u) ? (ew_r16(ewram, rec) & 0x1FFu) : 0u;
        u32 count = ew_ok(rec, 0x20u, 4u) ? (ew_r32(ewram, rec + 0x14u) >> 16) : 0u;
        u32 code = ew_ok(rec, 0x20u, 4u) ? (ew_r32(ewram, rec + 8u) >> 16) : 0u;
        if (chipId == 0u || count != 0u) {
            if (calls != NULL && calls->drawDigitsPair != NULL) calls->drawDigitsPair(ctx, 0x020165E0u, chipId, count, r7);
            if (calls != NULL && calls->drawCodeCell != NULL) calls->drawCodeCell(ctx, 0x02016580u, chipId, code, r7);
            if (calls != NULL && calls->drawIconTiles != NULL) calls->drawIconTiles(ctx, 0x02016500u, chipId, 0xCu, r5, r7);
            if (calls != NULL && calls->drawNameTiles != NULL) calls->drawNameTiles(ctx, 0x02016400u, chipId, r7);
            if (calls != NULL && calls->drawElemTiles != NULL) calls->drawElemTiles(ctx, 0x02016540u, chipId, r7);
            if (calls != NULL && calls->drawPowerCells != NULL) calls->drawPowerCells(ctx, 0x020165A0u, chipId, r7);
        }
    }
    xBase = (s32)(s8)ew_r8(ewram, r5 + 0x12u);
    if (calls != NULL && calls->bgCopyTilemap1 != NULL) {
        calls->bgCopyTilemap1(ctx, (u32)(xBase - 1),    4u, 2u, 0x02016500u, 2u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase + 1),    4u, 2u, 0x02016400u, 8u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase + 9),    4u, 2u, 0x02016540u, 2u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase + 0xB),  4u, 2u, 0x02016580u, 1u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase + 0xC),  4u, 2u, 0x020165A0u, 2u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase + 0xE),  4u, 2u, 0x020165E0u, 2u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase + 0xB),  2u, 3u, tabTilemapAddr, 8u, 2u);
    }
}
