/*
 * cprep96: Library, list and link-session helpers (ROM-traced EWRAM + callback C).
 * Covers 23 ROM functions from asm/code_02.s (0x0803036C..0x08035000 RS; BM = RS + 4).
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

/* 1. RS 0x0803036C, BM 0x08030370: Redraw 7 pack-list rows from 0x0201A000, map 6 cols + optional highlight.
 * tabTilemapAddr = dat_0802FA80 (RS), highlightTilemapAddr = dat_086DE3FC (RS); both differ RS/BM. */
void RomGbaPackListRedrawCb(u8 *ewram, u32 r5, u32 tabTilemapAddr, u32 highlightTilemapAddr,
                            const struct RomGbaPackListRedrawCalls *calls, void *ctx) {
    u32 idx;
    u32 r7;
    s32 xBase;
    if (ewram == NULL || !ew_ok(r5, 0x40u, 4u)) return;
    ew_w32(ewram, r5 + 0x3Cu, 0u);
    idx = ew_r16(ewram, r5 + 0x26u);
    for (r7 = 0u; r7 < 7u; r7++, idx++) {
        u32 rec = 0x0201A000u + idx * 0x20u;
        u32 chipId = ew_ok(rec, 0x20u, 4u) ? (ew_r16(ewram, rec) & 0x1FFu) : 0u;
        u32 count = ew_ok(rec, 0x20u, 4u) ? (ew_r32(ewram, rec + 0x14u) >> 16) : 0u;
        u32 code = ew_ok(rec, 0x20u, 4u) ? (ew_r32(ewram, rec + 8u) >> 16) : 0u;
        if (calls != NULL && calls->drawDigitsPair != NULL) calls->drawDigitsPair(ctx, 0x020161E0u, chipId, count, r7);
        if (calls != NULL && calls->drawCodeCell != NULL) calls->drawCodeCell(ctx, 0x02016180u, chipId, code, r7);
        if (calls != NULL && calls->drawIconTiles != NULL) calls->drawIconTiles(ctx, 0x02016100u, chipId, 0u, r5, r7);
        if (calls != NULL && calls->drawNameTiles != NULL) calls->drawNameTiles(ctx, 0x02016000u, chipId, r7);
        if (calls != NULL && calls->drawElemTiles != NULL) calls->drawElemTiles(ctx, 0x02016140u, chipId, r7);
        if (calls != NULL && calls->drawPowerCells != NULL) calls->drawPowerCells(ctx, 0x020161A0u, chipId, r7);
    }
    xBase = (s32)(s8)ew_r8(ewram, r5 + 0x12u);
    if (calls != NULL && calls->bgCopyTilemap1 != NULL) {
        calls->bgCopyTilemap1(ctx, (u32)(xBase - 19), 4u, 2u, 0x02016100u, 2u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase - 17), 4u, 2u, 0x02016000u, 8u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase - 9),  4u, 2u, 0x02016140u, 2u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase - 7),  4u, 2u, 0x02016180u, 1u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase - 6),  4u, 2u, 0x020161A0u, 2u, 0xEu);
        calls->bgCopyTilemap1(ctx, (u32)(xBase - 18), 2u, 3u, tabTilemapAddr, 8u, 2u);
    }
    if ((ew_r8(ewram, r5 + 0x11u) & 0x80u) != 0u) {
        s32 diff = (s32)ew_r16(ewram, r5 + 0x28u) - (s32)ew_r16(ewram, r5 + 0x26u);
        s32 row = (s32)(s8)ew_r8(ewram, r5 + 0x14u) + diff;
        ew_w8(ewram, r5 + 0x14u, (u32)row);
        if (row >= 0 && row < 7) {
            if (calls != NULL && calls->bgCopyTilemap1 != NULL) {
                calls->bgCopyTilemap1(ctx, (u32)(xBase - 19), (u32)(4 + (row << 1)), 3u, highlightTilemapAddr, 0x10u, 2u);
            }
        }
    }
}

/* 2. RS 0x0803070C, BM 0x08030710: Clear list columns + optional highlight row via BgFillRect (0x08001E18). */
void RomGbaListClearColumnsCb(const u8 *ewram, u32 r5,
                              const struct RomGbaListClearColumnsCalls *calls, void *ctx) {
    if (ewram == NULL || !ew_ok(r5, 0x15u, 1u)) return;
    if (calls == NULL || calls->bgFillRect == NULL) return;
    if ((ew_r8(ewram, r5 + 0x11u) & 0x80u) != 0u) {
        s32 row = (s32)(s8)ew_r8(ewram, r5 + 0x14u);
        if (row < 7) {
            calls->bgFillRect(ctx, 0u, (u32)(4 + (row << 1)), 3u, 0u, 0x20u, 2u);
        }
    }
    calls->bgFillRect(ctx, 0u, 4u, 2u, 0u, 0x20u, 0xEu);
    calls->bgFillRect(ctx, 0u, 2u, 3u, 0u, 0x20u, 2u);
}

/* 3. RS 0x08030948, BM 0x0803094C: For menu objects 0xD, 0xE, 0xF (0x080540AA), write 4 to [obj+9]. */
void RomGbaMenuGreyTabsIfBusyCb(u8 *ewram,
                                const struct RomGbaMenuGreyTabsCalls *calls, void *ctx) {
    u32 id;
    if (ewram == NULL || calls == NULL || calls->findObj540AA == NULL) return;
    for (id = 0xDu; id <= 0xFu; id++) {
        u32 objAddr = 0u;
        if (calls->findObj540AA(ctx, id, &objAddr) != 0u && ew_ok(objAddr + 9u, 1u, 1u)) {
            ew_w8(ewram, objAddr + 9u, 4u);
        }
    }
}

/* 4. RS 0x08030B14, BM 0x08030B18: Handle toggle key on pack/folder screen. */
void RomGbaMenuHandleToggleKeyCb(u8 *ewram, u32 slAddr, u32 r5,
                                 const struct RomGbaMenuHandleToggleKeyCalls *calls, void *ctx) {
    u32 inputAddr;
    u32 keys;
    u32 f15;
    if (ewram == NULL || !ew_ok(slAddr + 4u, 4u, 4u) || !ew_ok(r5, 0x1Bu, 1u)) return;
    if ((ew_r8(ewram, r5 + 0x11u) & 0x64u) != 0u) return;
    if ((ew_r8(ewram, r5 + 0x15u) & 0x60u) != 0u) return;
    inputAddr = ew_r32(ewram, slAddr + 4u);
    if (!ew_ok(inputAddr + 2u, 2u, 2u)) return;
    keys = ew_r16(ewram, inputAddr + 2u);
    if ((keys & 8u) == 0u) {
        if ((keys & 2u) == 0u) return;
        f15 = ew_r8(ewram, r5 + 0x15u);
        if ((f15 & 8u) == 0u) return;
        ew_w8(ewram, r5 + 0x15u, f15 | 0x80u);
    }
    f15 = ew_r8(ewram, r5 + 0x15u);
    if ((f15 & 8u) != 0u) {
        ew_w8(ewram, r5 + 0x15u, f15 & ~8u);
        if (calls != NULL && calls->playSfx != NULL) {
            calls->playSfx(ctx, 0x7Fu);
        }
    } else {
        u32 objAddr = 0u;
        ew_w8(ewram, r5 + 0x1Au, 0u);
        ew_w8(ewram, r5 + 0x15u, ew_r8(ewram, r5 + 0x15u) | 9u);
        if (calls != NULL && calls->findObj540AA != NULL) {
            (void)calls->findObj540AA(ctx, 0x13u, &objAddr);
        }
        if (calls != NULL && calls->sub105B30 != NULL) {
            calls->sub105B30(ctx, objAddr);
        }
        if (calls != NULL && calls->playSfx != NULL) {
            calls->playSfx(ctx, 0x7Eu);
        }
    }
}

/* 5. RS 0x080313E0, BM 0x080313E4: Spawn mark-card sprite (9, 0x11, val<<8), set bit 2 of [r5+0x11], SFX 0x69. */
void RomGbaMenuMarkCardShowCb(u8 *ewram, u32 val, u32 r5,
                              const struct RomGbaMenuMarkCardShowCalls *calls, void *ctx) {
    if (calls != NULL && calls->spawnMenuSprite != NULL) {
        calls->spawnMenuSprite(ctx, 9u, 0x11u, val << 8);
    }
    if (ewram != NULL && ew_ok(r5 + 0x11u, 1u, 1u)) {
        ew_w8(ewram, r5 + 0x11u, ew_r8(ewram, r5 + 0x11u) | 4u);
    }
    if (calls != NULL && calls->playSfx != NULL) {
        calls->playSfx(ctx, 0x69u);
    }
}

/* 6. RS 0x080316CC, BM 0x080316D0: Read halfword of 32-byte list record (bit 15 selects 0x0201C000 vs 0x0201A000).
 * Returns r0 (halfword); writes record address (r7) to *outR7 if non-null. */
u32 RomGbaMenuListEntryReadCb(const u8 *ewram, u32 r0,
                              const struct RomGbaMenuListEntryReadCalls *calls, void *ctx,
                              u32 *outR7) {
    u32 base;
    u32 rec;
    if ((r0 >> 15) != 0u) {
        base = 0x0201C000u;
    } else {
        base = 0x0201A000u;
        if (calls != NULL && calls->refresh31630 != NULL) {
            calls->refresh31630(ctx, r0);
        }
    }
    rec = base + (r0 & 0x7FFFu) * 0x20u;
    if (outR7 != NULL) *outR7 = rec;
    if (ewram == NULL || !ew_ok(rec, 2u, 2u)) return 0u;
    return ew_r16(ewram, rec);
}

/* 7. RS 0x0803174C, BM 0x08031750: Check chip usability from chip record (0x080190D0).
 * If [rec+0x1A] > 999: r0=1, r1=1. Else r1=0 and r0 = ([rec+9]&2) ? [rec+0x1A] : 5. */
u32 RomGbaChipUsableCheckCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 chipId,
                            const struct RomGbaChipUsableCheckCalls *calls, void *ctx,
                            u32 *outR1) {
    u32 rec = (calls != NULL && calls->getChip != NULL) ? calls->getChip(ctx, chipId) : 0u;
    u32 r2 = mem_r16(ewram, rom, romSize, rec + 0x1Au);
    if ((s32)r2 > 999) {
        if (outR1 != NULL) *outR1 = 1u;
        return 1u;
    }
    if (outR1 != NULL) *outR1 = 0u;
    if ((mem_r8(ewram, rom, romSize, rec + 9u) & 2u) != 0u) {
        return r2;
    }
    return 5u;
}

/* 8. RS 0x08031BB2, BM 0x08031BB6: Call 0x080539E4(3, r1, 10, 1, 0x40, 0x4A). */
void RomGbaMenuDrawTextFixedCb(u32 r1, const struct RomGbaMenuDrawTextFixedCalls *calls, void *ctx) {
    if (calls != NULL && calls->drawText539E4 != NULL) {
        calls->drawText539E4(ctx, 3u, r1, 0xAu, 1u, 0x40u, 0x4Au);
    }
}

/* 9. RS 0x0803236C, BM 0x08032370: Write 3 halfword pairs to IWRAM 0x03002BC4/C/8 from 0x0802F714(2). */
void RomGbaMenuSetWindowRegsCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                               const struct RomGbaMenuSetWindowRegsCalls *calls, void *ctx) {
    u32 pr;
    u32 rec;
    u32 r2;
    u32 r3;
    if (ewram == NULL || !ew_ok(slAddr + 0x44u, 4u, 4u)) return;
    pr = ew_r32(ewram, slAddr + 0x44u);
    if (!ew_ok(pr + 0x40u, 8u, 4u)) return;
    rec = (calls != NULL && calls->getRecord2F714 != NULL) ? calls->getRecord2F714(ctx, 2u) : 0u;

    r2 = mem_r16(ewram, rom, romSize, rec + 0xEu);
    r3 = r2;
    if (ew_r32(ewram, pr + 0x40u) != 0u) {
        r2 = mem_r16(ewram, rom, romSize, rec + 0x14u);
        r3 = mem_r16(ewram, rom, romSize, rec + 0x16u);
    }
    if (calls != NULL && calls->writeIwram16 != NULL) {
        calls->writeIwram16(ctx, 0x03002BC4u, (u16)r2);
        calls->writeIwram16(ctx, 0x03002BC6u, (u16)r3);
    }

    r2 = mem_r16(ewram, rom, romSize, rec + 0xEu);
    r3 = r2;
    if (calls != NULL && calls->testEventFlag != NULL &&
        calls->testEventFlag(ctx, 0x11u, 0x6Bu) != 0u) {
        r2 = mem_r16(ewram, rom, romSize, rec + 0x18u);
        r3 = mem_r16(ewram, rom, romSize, rec + 0x1Au);
    }
    if (calls != NULL && calls->writeIwram16 != NULL) {
        calls->writeIwram16(ctx, 0x03002BCCu, (u16)r2);
        calls->writeIwram16(ctx, 0x03002BCEu, (u16)r3);
    }

    r2 = mem_r16(ewram, rom, romSize, rec + 0xEu);
    r3 = r2;
    if (ew_r32(ewram, pr + 0x44u) != 0u) {
        r2 = mem_r16(ewram, rom, romSize, rec + 0x1Cu);
        r3 = mem_r16(ewram, rom, romSize, rec + 0x1Eu);
    }
    if (calls != NULL && calls->writeIwram16 != NULL) {
        calls->writeIwram16(ctx, 0x03002BC8u, (u16)r2);
        calls->writeIwram16(ctx, 0x03002BCAu, (u16)r3);
    }
}

/* 10. RS 0x080323EC, BM 0x080323F0: Collect owned special chip IDs 0xB0..0xB5 into 0x0201A000 and count in [r5+0xC]. */
void RomGbaMenuCollectSpecialChipsCb(u8 *ewram, u32 r5,
                                     const struct RomGbaMenuCollectSpecialChipsCalls *calls, void *ctx) {
    u32 id;
    u32 cnt = 0u;
    if (ewram == NULL || !ew_ok(0x0201A000u, 6u, 1u) || !ew_ok(r5 + 0xCu, 1u, 1u)) return;
    if (calls != NULL && calls->zeroFillByByte != NULL) {
        calls->zeroFillByByte(ctx, 0x0201A000u, 6u);
    }
    for (id = 0xB0u; id <= 0xB5u; id++) {
        if (calls != NULL && calls->inventoryGet != NULL && calls->inventoryGet(ctx, id) != 0u) {
            ew_w8(ewram, 0x0201A000u + cnt, id);
            cnt++;
        }
    }
    ew_w8(ewram, r5 + 0xCu, cnt);
}

/* 11. RS 0x08032418, BM 0x0803241C: Load panel frame tiles to 0x06003C00 and palette row(s) to 0x03002B70/90.
 * tilesAddr = dat_086CF510 (RS), palBaseAddr = dat_086CF850 (RS); both differ RS/BM. */
void RomGbaMenuLoadPanelGraphicsCb(u32 variant, u32 tilesAddr, u32 palBaseAddr,
                                   const struct RomGbaMenuLoadPanelGraphicsCalls *calls, void *ctx) {
    if (calls == NULL) return;
    if (calls->dmaPushMode2 != NULL) {
        calls->dmaPushMode2(ctx, tilesAddr, 0x06003C00u, 0x340u);
    }
    if (calls->dmaPushMode1 == NULL) return;
    if (variant != 0u) {
        calls->dmaPushMode1(ctx, palBaseAddr + variant, 0x03002B70u, 0x20u);
        calls->dmaPushMode1(ctx, palBaseAddr + variant, 0x03002B90u, 0x20u);
    } else {
        calls->dmaPushMode1(ctx, palBaseAddr, 0x03002B70u, 0x40u);
    }
}

/* 12. RS 0x08032784, BM 0x08032788: Refresh special-chip description text and mark when [r5+0xC] != 0. */
void RomGbaSpecialChipCursorRefreshCb(u8 *ewram, u32 r5, u32 archiveAddr, u32 fontAddr,
                                      const struct RomGbaSpecialChipCursorRefreshCalls *calls, void *ctx) {
    u32 id;
    u32 lineId;
    u32 res = 0u;
    if (ewram == NULL || !ew_ok(r5, 0x18u, 4u)) return;
    if (ew_r8(ewram, r5 + 0xCu) == 0u) return;
    id = ew_r8(ewram, 0x0201A000u + ew_r8(ewram, r5 + 0xDu));
    lineId = (id - 0xB0u + 0x28u) & 0xFFu;
    ew_w8(ewram, r5 + 0xEu, lineId);
    if (calls != NULL && calls->drawText5397C != NULL) {
        res = calls->drawText5397C(ctx, archiveAddr, lineId, 0x02014000u, 0x06007000u, 0xBu, 3u, fontAddr, 0u);
    }
    ew_w32(ewram, r5 + 0x14u, res);
    if (calls != NULL && calls->drawMark327B8 != NULL) {
        calls->drawMark327B8(ctx, r5);
    }
}

/* 13. RS 0x080327B8, BM 0x080327BC: Clear 11x6 rect when [r5+0x14]==0, else map tilemapAddr.
 * tilemapAddr = dat_08031D0C (RS, differs RS/BM). */
void RomGbaSpecialChipMarkDrawCb(const u8 *ewram, u32 r5, u32 tilemapAddr,
                                 const struct RomGbaSpecialChipMarkDrawCalls *calls, void *ctx) {
    if (ewram == NULL || !ew_ok(r5 + 0x14u, 4u, 4u) || calls == NULL) return;
    if (ew_r32(ewram, r5 + 0x14u) == 0u) {
        if (calls->bgFillRect != NULL) {
            calls->bgFillRect(ctx, 0x10u, 0xCu, 2u, 0u, 0xBu, 6u);
        }
    } else {
        if (calls->bgCopyTilemap1 != NULL) {
            calls->bgCopyTilemap1(ctx, 0x10u, 0xCu, 2u, tilemapAddr, 0xBu, 6u);
        }
    }
}

/* 14. RS 0x080338C0, BM 0x080338C4: OR 0x800 into word [r5+0x1C]. */
void RomGbaMenuFlag800Set(u8 *ewram, u32 r5) {
    if (ewram == NULL || !ew_ok(r5 + 0x1Cu, 4u, 4u)) return;
    ew_w32(ewram, r5 + 0x1Cu, ew_r32(ewram, r5 + 0x1Cu) | 0x00000800u);
}

/* 15. RS 0x08033E04, BM 0x08033E08: Map background and 5 cursor-offset library frame rects. */
void RomGbaLibraryScreenFrameDrawCb(const u8 *ewram, u32 r5,
                                    const struct RomGbaLibraryFrameAddrs *addrs,
                                    const struct RomGbaLinkMiscBgCopyCalls *calls, void *ctx) {
    s32 x;
    if (ewram == NULL || addrs == NULL || calls == NULL || calls->bgCopyTilemap1 == NULL) return;
    if (!ew_ok(r5 + 0xCu, 1u, 1u)) return;
    x = (s32)(s8)ew_r8(ewram, r5 + 0xCu);
    calls->bgCopyTilemap1(ctx, 0u,            0u, 1u, addrs->bg0,    0x1Eu, 0x14u);
    calls->bgCopyTilemap1(ctx, (u32)(x + 0x0F), 2u, 2u, addrs->panel0, 0xEu,  0xAu);
    calls->bgCopyTilemap1(ctx, (u32)(x + 0x22), 2u, 2u, addrs->panel1, 0xEu,  0xAu);
    calls->bgCopyTilemap1(ctx, (u32)(x + 0x30), 2u, 2u, addrs->panel2, 0xDu,  0xAu);
    calls->bgCopyTilemap1(ctx, (u32)(x + 0x41), 2u, 2u, addrs->panel3, 0xEu,  0xAu);
    calls->bgCopyTilemap1(ctx, (u32)(x + 0x4F), 2u, 2u, addrs->panel3, 0xEu,  0xAu);
}

/* 16. RS 0x080341A0, BM 0x080341A4: Step blink timer [r5+r4], toggle bit 0 of [r5+r7], queue OAM.
 * tableAddr = 0x080341E0 (RS) / 0x080341E4 (BM). */
void RomGbaMenuBlinkCursorDrawCb(u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                                 u32 r4Off, u32 r5, u32 r6Idx, u32 r7Off,
                                 const struct RomGbaMenuBlinkCursorDrawCalls *calls, void *ctx) {
    u32 cnt;
    u32 x;
    u32 a0;
    u32 a1;
    if (ewram == NULL || !ew_ok(r5 + r4Off, 1u, 1u) || !ew_ok(r5 + r7Off, 2u, 2u)) return;
    cnt = (ew_r8(ewram, r5 + r4Off) - 1u) & 0xFFu;
    ew_w8(ewram, r5 + r4Off, cnt);
    if (cnt == 0u) {
        u32 v;
        ew_w8(ewram, r5 + r4Off, 0xAu);
        v = ew_r16(ewram, r5 + r7Off);
        v = (v & 0xB01Eu) | ((v & 1u) ^ 1u);
        ew_w16(ewram, r5 + r7Off, v);
    }
    x = mem_r16(ewram, rom, romSize, tableAddr + (r6Idx << 1));
    a0 = (x << 16) | 0x34u;
    a1 = ew_r16(ewram, r5 + r7Off);
    if (calls != NULL && calls->queueOam25C84 != NULL) {
        calls->queueOam25C84(ctx, a0, a1, 0u, 0u);
    }
}

/* 17. RS 0x080341EC, BM 0x080341F0: Gate blink cursor draw by [r5+0x1C] bit 1 and [r5+0xC]. */
void RomGbaMenuBlinkCursorGateCb(const u8 *ewram, u32 r5,
                                 const struct RomGbaMenuBlinkCursorGateCalls *calls, void *ctx) {
    u32 r6;
    if (ewram == NULL || !ew_ok(r5, 0x20u, 4u)) return;
    if ((ew_r32(ewram, r5 + 0x1Cu) & 2u) != 0u) {
        if (ew_r8(ewram, r5 + 0xCu) != 0u) return;
        r6 = 0u;
    } else {
        if (ew_r8(ewram, r5 + 0xCu) != 0xE0u) return;
        r6 = 1u;
    }
    if (calls != NULL && calls->drawBlinkCursor341A0 != NULL) {
        calls->drawBlinkCursor341A0(ctx, 0xDu, r5, r6, 0x20u);
    }
}

/* 18. RS 0x080345B0, BM 0x080345B4: Map two 8x8 library tab mark rects at x+0x43 and x+0x51. */
void RomGbaLibraryTabMarksDrawCb(const u8 *ewram, u32 r5,
                                 const struct RomGbaLinkMiscBgCopyCalls *calls, void *ctx) {
    s32 x;
    if (ewram == NULL || calls == NULL || calls->bgCopyTilemap1 == NULL) return;
    if (!ew_ok(r5 + 0xCu, 1u, 1u)) return;
    x = (s32)(s8)ew_r8(ewram, r5 + 0xCu);
    calls->bgCopyTilemap1(ctx, (u32)(x + 0x43), 3u, 2u, 0x0201C000u, 8u, 8u);
    calls->bgCopyTilemap1(ctx, (u32)(x + 0x51), 3u, 2u, 0x0201C080u, 8u, 8u);
}

/* 19. RS 0x080348C8, BM 0x080348CC: When [r5+0x3C] != [r5+0x3E], copy and call 0x0804E0B0(0x02028000, r0). */
void RomGbaTextWindowRefreshIfChangedCb(u8 *ewram, u32 r0, u32 r5,
                                        const struct RomGbaTextWindowRefreshCalls *calls, void *ctx) {
    u32 cur;
    if (ewram == NULL || !ew_ok(r5 + 0x3Cu, 4u, 2u)) return;
    cur = ew_r16(ewram, r5 + 0x3Cu);
    if (cur != ew_r16(ewram, r5 + 0x3Eu)) {
        ew_w16(ewram, r5 + 0x3Eu, cur);
        if (calls != NULL && calls->refresh4E0B0 != NULL) {
            calls->refresh4E0B0(ctx, 0x02028000u, r0);
        }
    }
}

/* 20. RS 0x08034E0C, BM 0x08034E10: Reset link record at 0x0200A3D0 and call 0x0804823C. */
void RomGbaLinkStateResetCb(u8 *ewram, const struct RomGbaLinkStateResetCalls *calls, void *ctx) {
    const u32 base = 0x0200A3D0u;
    if (ewram != NULL && ew_ok(base, 0x10u, 2u)) {
        ew_w16(ewram, base + 0xEu, 0u);
        ew_w16(ewram, base + 0xCu, 0u);
        ew_w8(ewram, base + 1u, 8u);
    }
    if (calls != NULL && calls->sub4823C != NULL) {
        calls->sub4823C(ctx);
    }
}

/* 21. RS 0x08034E30, BM 0x08034E34: Start link session. */
void RomGbaLinkSessionStartCb(u8 *ewram, u32 r5,
                              const struct RomGbaLinkSessionStartCalls *calls, void *ctx) {
    if (ewram != NULL && ew_ok(r5, 0x2Cu, 4u)) {
        ew_w32(ewram, r5 + 0x28u, 0u);
        ew_w8(ewram, r5 + 0x15u, 0u);
    }
    if (calls == NULL) return;
    if (calls->sub482CC != NULL) calls->sub482CC(ctx);
    if (calls->sub482E8 != NULL) calls->sub482E8(ctx);
    if (calls->sub481A8 != NULL) calls->sub481A8(ctx, 0x42345745u, 0x2000u, 0u);
    if (calls->sub481B8 != NULL) calls->sub481B8(ctx, 0x0800u, 1u, 2u, 1u);
}

/* 22. RS 0x08034E64, BM 0x08034E68: Poll link status (0x080482F0). Returns 0 on status==4, else 1 (Z reflects r0==0). */
u32 RomGbaLinkPollStatusCb(u8 *ewram, u32 r5,
                           const struct RomGbaLinkPollStatusCalls *calls, void *ctx) {
    u32 st = (calls != NULL && calls->sub482F0 != NULL) ? calls->sub482F0(ctx) : 0u;
    if (st == 4u) {
        return 0u;
    }
    if ((st & 2u) != 0u) {
        u32 v = (calls != NULL && calls->sub481F0 != NULL) ? calls->sub481F0(ctx) : 0u;
        if (ewram != NULL && ew_ok(r5 + 0x18u, 1u, 1u)) {
            ew_w8(ewram, r5 + 0x18u, v);
        }
        if (calls != NULL && calls->sub34DB0 != NULL) {
            calls->sub34DB0(ctx, r5);
        }
    }
    return 1u;
}

/* 23. RS 0x08035000, BM 0x08035004: Returns 1 when all 7 bytes at [sl+0x70] are 0xFF, else 0 (Z reflects r0==0). */
u32 RomGbaModCardSlotsAllEmpty(const u8 *ewram, u32 slAddr) {
    u32 slotsAddr;
    u32 i;
    if (ewram == NULL || !ew_ok(slAddr + 0x70u, 4u, 4u)) return 0u;
    slotsAddr = ew_r32(ewram, slAddr + 0x70u);
    if (!ew_ok(slotsAddr, 7u, 1u)) return 0u;
    for (i = 0u; i < 7u; i++) {
        if (ew_r8(ewram, slotsAddr + i) != 0xFFu) {
            return 0u;
        }
    }
    return 1u;
}
