/*
 * core_screen02_rom.c — cprep86: ROM-traced EWRAM C for 0x0802F714 and the
 * code_02/code_03 screen helpers at 0x080317xx..0x080358xx (14 functions).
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

static inline int mem_r8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr, u32 *out) {
    if (ewram && ew_ok(addr, 1u, 1u)) { *out = ew_r8(ewram, addr); return 1; }
    if (rom && rom_ok(addr, 1u, romSize, 1u)) { *out = rom_r8(rom, addr); return 1; }
    return 0;
}

static inline int mem_r32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr, u32 *out) {
    if (ewram && ew_ok(addr, 4u, 4u)) { *out = ew_r32(ewram, addr); return 1; }
    if (rom && rom_ok(addr, 4u, romSize, 4u)) { *out = rom_r32(rom, addr); return 1; }
    return 0;
}

/* RS 0x0802F714 / BM 0x0802F718 (asm/code_02.s:27435)
 * Looks up themed menu asset pointer from assetTableAddr[assetKind][themeIdx],
 * where themeIdx = *(u32*)0x0200A448. When assetKind == 3, copies 0x80 bytes
 * to 0x0200A1A0 via CopyWords and, if event flag (0x11, 0x6E) is set, patches
 * palette slots +0x0C, +0x1C, +0x1E in each of 4 0x20-byte palettes.
 * Leaves r0 = assetPtr. */
u32 RomGbaMenuThemeGetAssetCb(u8 *ewram, const u8 *rom, u32 romSize, u32 assetKind,
                              u32 assetTableAddr, u32 colorTableAAddr, u32 colorTableBAddr,
                              const struct RomGbaMenuThemeGetAssetCalls *calls, void *ctx) {
    u32 themeIdx, themeOff, subTbl, result;
    if (!ewram || !rom || !ew_ok(0x0200A448u, 4u, 4u)) return 0u;
    themeIdx = ew_r32(ewram, 0x0200A448u);
    themeOff = themeIdx << 2;
    if (!rom_ok(assetTableAddr + (assetKind << 2), 4u, romSize, 4u)) return 0u;
    subTbl = rom_r32(rom, assetTableAddr + (assetKind << 2));
    if (!rom_ok(subTbl + themeOff, 4u, romSize, 4u)) return 0u;
    result = rom_r32(rom, subTbl + themeOff);

    if ((assetKind << 2) == 0x0Cu) {
        if (calls && calls->copyWords) {
            calls->copyWords(ctx, result, 0x0200A1A0u, 0x80u);
        }
        if (calls && calls->testEventFlag &&
            calls->testEventFlag(ctx, 0x11u, 0x6Eu) != 0u) {
            u32 palBase = 0x0200A1A0u;
            u32 colA = rom_ok(colorTableAAddr + themeOff, 4u, romSize, 4u)
                           ? rom_r32(rom, colorTableAAddr + themeOff) : 0u;
            u32 colB = rom_ok(colorTableBAddr + themeOff, 4u, romSize, 4u)
                           ? rom_r32(rom, colorTableBAddr + themeOff) : 0u;
            u32 i;
            for (i = 0u; i < 4u; i++) {
                u32 off = i * 0x20u;
                if (ew_ok(palBase + off, 0x20u, 2u)) {
                    ew_w16(ewram, palBase + off + 0x0Cu, colA);
                    ew_w16(ewram, palBase + off + 0x1Cu, colB);
                    ew_w16(ewram, palBase + off + 0x1Eu, colB);
                }
            }
        }
    }
    return result;
}

/* RS 0x08031710 / BM 0x08031714 (asm/code_02.s:31659)
 * Walks an 8-byte-stride sprite spawn list at listAddr (ROM or EWRAM) terminated
 * by byte[0] == 0xFF, calling BN4_MENU_SPRITE_SPAWN(b0, b1, w4) for each entry. */
void RomGbaMenuSpriteSpawnListCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 listAddr,
                                 const struct RomGbaMenuSpriteSpawnCalls *calls, void *ctx) {
    u32 cur = listAddr;
    if (!calls) return;
    for (;;) {
        u32 b0 = 0u, b1 = 0u, w4 = 0u;
        if (!mem_r8(ewram, rom, romSize, cur, &b0) || b0 == 0xFFu) break;
        mem_r8(ewram, rom, romSize, cur + 1u, &b1);
        mem_r32(ewram, rom, romSize, cur + 4u, &w4);
        if (calls->menuSpriteSpawn) calls->menuSpriteSpawn(ctx, b0, b1, w4);
        cur += 8u;
    }
}

/* RS 0x0803172C / BM 0x08031730 (asm/code_02.s:31678)
 * Zero-fills byteSize bytes in OBJ VRAM at 0x06010000 + vramOff. */
void RomGbaObjVramZeroFillCb(u32 vramOff, u32 byteSize,
                             const struct RomGbaObjVramZeroFillCalls *calls, void *ctx) {
    if (calls && calls->zeroFillByEightWords) {
        calls->zeroFillByEightWords(ctx, 0x06010000u + vramOff, byteSize);
    }
}

/* RS 0x0803173C / BM 0x08031740 (asm/code_02.s:31689)
 * Plays sound effect 0x011B via PlaySoundEffect. */
void RomGbaMenuPlaySfx11BCb(const struct RomGbaMenuPlaySfx11BCalls *calls, void *ctx) {
    if (calls && calls->playSoundEffect) {
        calls->playSoundEffect(ctx, 0x011Bu);
    }
}

/* RS 0x08032468 / BM 0x0803246C (asm/code_02.s:33288)
 * Draws the PET menu HP box (frame, curHp, slash, maxHp) onto BG2 at baseX.
 * Uses palette 10 when curHp <= (maxHp >> 2), else palette 9. */
void RomGbaMenuDrawHpBoxCb(const u8 *ewram, u32 slAddr, u32 baseX,
                           u32 frameTilemapAddr, u32 slashNormalAddr, u32 slashLowAddr,
                           u32 scratchBufAddr,
                           const struct RomGbaMenuDrawHpBoxCalls *calls, void *ctx) {
    u32 gsAddr, curHp, maxHp, pal;
    if (!ewram || !calls || !ew_ok(slAddr + 0x40u, 4u, 4u)) return;
    if (calls->bgCopyTilemap1) {
        calls->bgCopyTilemap1(ctx, baseX + 2u, 2u, 2u, frameTilemapAddr, 0x0Bu, 2u);
    }
    gsAddr = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gsAddr + 0x20u, 4u, 2u)) return;
    curHp = ew_r16(ewram, gsAddr + 0x20u);
    maxHp = ew_r16(ewram, gsAddr + 0x22u);
    pal = ((s32)curHp <= (s32)(maxHp >> 2)) ? 10u : 9u;

    if (calls->formatHpTiles) calls->formatHpTiles(ctx, curHp, pal, scratchBufAddr);
    if (calls->bgCopyTilemap1) {
        calls->bgCopyTilemap1(ctx, baseX + 3u, 2u, 2u, scratchBufAddr, 4u, 2u);
        calls->bgCopyTilemap1(ctx, baseX + 7u, 2u, 2u,
                              (pal == 9u) ? slashNormalAddr : slashLowAddr, 1u, 2u);
    }
    if (calls->formatHpTiles) calls->formatHpTiles(ctx, maxHp, pal, scratchBufAddr);
    if (calls->bgCopyTilemap1) {
        calls->bgCopyTilemap1(ctx, baseX + 8u, 2u, 2u, scratchBufAddr, 4u, 2u);
    }
}

/* RS 0x08032730 / BM 0x08032734 (asm/code_02.s:33651)
 * Spawns menu sprite (9, 6, arg0 << 8) via BN4_MENU_SPRITE_SPAWN (the countdown
 * loop from r7=0 runs once) and sets bit 0 of [r5 + 0x18]. */
void RomGbaMenuSpawnTabSpriteCb(u8 *ewram, u32 arg0, u32 r5,
                                const struct RomGbaMenuSpriteSpawnCalls *calls, void *ctx) {
    if (calls && calls->menuSpriteSpawn) {
        calls->menuSpriteSpawn(ctx, 9u, 6u, arg0 << 8);
    }
    if (ewram && ew_ok(r5 + 0x18u, 1u, 1u)) {
        ew_w8(ewram, r5 + 0x18u, ew_r8(ewram, r5 + 0x18u) | 1u);
    }
}

/* RS 0x08033EC4 / BM 0x08033EC8 (asm/code_02.s:36096)
 * Copies 0x1C x 9 description box tilemap (RS dat_086D7A24) to BG3 at (1, 0xB). */
void RomGbaMenuDrawDescBoxBg3Cb(u32 tilemapAddr,
                                const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx) {
    if (calls && calls->bgCopyTilemap1) {
        calls->bgCopyTilemap1(ctx, 1u, 0x0Bu, 3u, tilemapAddr, 0x1Cu, 9u);
    }
}

/* RS 0x08034258 / BM 0x0803425C (asm/code_02.s:36588)
 * Copies 0xB x 8 panel tilemap (RS dat_08032F98) to BG2 at ((s8)[r5+0xC] + 0x10, 3). */
void RomGbaMenuDrawPanelACb(const u8 *ewram, u32 r5, u32 tilemapAddr,
                            const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx) {
    u32 x;
    if (!ewram || !calls || !ew_ok(r5 + 0x0Cu, 1u, 1u)) return;
    x = (u32)((s32)(s8)ew_r8(ewram, r5 + 0x0Cu) + 0x10);
    if (calls->bgCopyTilemap1) {
        calls->bgCopyTilemap1(ctx, x, 3u, 2u, tilemapAddr, 0x0Bu, 8u);
    }
}

/* RS 0x08034390 / BM 0x08034394 (asm/code_02.s:36738)
 * Copies 0xB x 6 panel tilemap (RS dat_08033048) to BG2 at ((s8)[r5+0xC] + 0x23, 3). */
void RomGbaMenuDrawPanelBCb(const u8 *ewram, u32 r5, u32 tilemapAddr,
                            const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx) {
    u32 x;
    if (!ewram || !calls || !ew_ok(r5 + 0x0Cu, 1u, 1u)) return;
    x = (u32)((s32)(s8)ew_r8(ewram, r5 + 0x0Cu) + 0x23);
    if (calls->bgCopyTilemap1) {
        calls->bgCopyTilemap1(ctx, x, 3u, 2u, tilemapAddr, 0x0Bu, 6u);
    }
}

/* RS 0x0803440C / BM 0x08034410 (asm/code_02.s:36803)
 * Copies 8 x 8 panel tilemap (RS dat_080330CC) to BG2 at ((s8)[r5+0xC] + 0x31, 3). */
void RomGbaMenuDrawPanelCCb(const u8 *ewram, u32 r5, u32 tilemapAddr,
                            const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx) {
    u32 x;
    if (!ewram || !calls || !ew_ok(r5 + 0x0Cu, 1u, 1u)) return;
    x = (u32)((s32)(s8)ew_r8(ewram, r5 + 0x0Cu) + 0x31);
    if (calls->bgCopyTilemap1) {
        calls->bgCopyTilemap1(ctx, x, 3u, 2u, tilemapAddr, 8u, 8u);
    }
}

/* RS 0x0803442C / BM 0x08034430 (asm/code_02.s:36822)
 * If [r5 + 0xF] != [r5 + 0x10], renders 4 consecutive menu labels starting at
 * idx = [r5 + 0xF] from list 0x0201A000 via sub_08034234 (VRAM 0x06003000,
 * archive RS dat_086E7FC8, staging 0x02015400, stride 0x200 up to 0x600). */
void RomGbaMenuRenderVisibleLabelsCb(const u8 *ewram, u32 r5, u32 textArchiveAddr,
                                     const struct RomGbaMenuRenderVisibleLabelsCalls *calls,
                                     void *ctx) {
    u32 idx, cmpIdx, off;
    if (!ewram || !calls || !ew_ok(r5 + 0x0Fu, 2u, 1u)) return;
    idx = ew_r8(ewram, r5 + 0x0Fu);
    cmpIdx = ew_r8(ewram, r5 + 0x10u);
    if (idx == cmpIdx) return;
    for (off = 0u; off <= 0x600u; off += 0x200u, idx++) {
        u32 labelId = ew_ok(0x0201A000u + idx, 1u, 1u) ? ew_r8(ewram, 0x0201A000u + idx) : 0u;
        if (calls->renderLabel) {
            calls->renderLabel(ctx, labelId, off, 0x06003000u, textArchiveAddr, 0x02015400u);
        }
    }
}

/* RS 0x080347E0 / BM 0x080347E4 (asm/code_02.s:37340)
 * Thin wrapper that forwards (slAddr, msgIdx) to sub_08034878. */
void RomGbaMenuOpenAreaDialogWrapperCb(u32 slAddr, u32 msgIdx,
                                       const struct RomGbaMenuOpenAreaDialogWrapperCalls *calls,
                                       void *ctx) {
    if (calls && calls->openAreaDialog) {
        calls->openAreaDialog(ctx, slAddr, msgIdx);
    }
}

/* RS 0x08034878 / BM 0x0803487C (asm/code_02.s:37435)
 * Selects archiveAAddr (RS dat_086DEFFC) by default, or archiveBAddr (RS dat_086E16BC)
 * when areaGroup < 0x80 and event flag (0x11, 0x7D) is clear, then calls 0x0804E0B0. */
void RomGbaMenuOpenAreaDialogCb(const u8 *ewram, u32 slAddr, u32 msgIdx,
                                u32 archiveAAddr, u32 archiveBAddr,
                                const struct RomGbaMenuOpenAreaDialogCalls *calls, void *ctx) {
    u32 archive = archiveAAddr;
    u32 gsAddr, areaGroup;
    if (!ewram || !calls || !ew_ok(slAddr + 0x40u, 4u, 4u)) return;
    gsAddr = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gsAddr + 4u, 1u, 1u)) return;
    areaGroup = ew_r8(ewram, gsAddr + 4u);
    if (areaGroup < 0x80u) {
        if (!calls->testEventFlag || calls->testEventFlag(ctx, 0x11u, 0x7Du) == 0u) {
            archive = archiveBAddr;
        }
    }
    if (calls->openDialog) calls->openDialog(ctx, archive, msgIdx);
}

/* RS 0x08035848 / BM 0x08035850 (asm/code_03.s:892)
 * Fetches theme asset 5 via 0x0802F714, copies 0x100 bytes (at +0 if mode != 0,
 * or +0x100 if mode == 0) to IWRAM 0x03002B30, then calls 0x08035894(mode ? 0 : 1, r5). */
void RomGbaMenuLoadThemePaletteAndInitCb(u32 mode, u32 r5,
                                         const struct RomGbaMenuLoadThemePaletteCalls *calls,
                                         void *ctx) {
    u32 assetPtr = 0u;
    if (!calls) return;
    if (calls->getThemeAsset) assetPtr = calls->getThemeAsset(ctx, 5u);
    if (mode != 0u) {
        if (calls->copyWords) calls->copyWords(ctx, assetPtr, 0x03002B30u, 0x100u);
        if (calls->initMenuState) calls->initMenuState(ctx, 0u, r5);
    } else {
        if (calls->copyWords) calls->copyWords(ctx, assetPtr + 0x100u, 0x03002B30u, 0x100u);
        if (calls->initMenuState) calls->initMenuState(ctx, 1u, r5);
    }
}
