/*
 * core_tile_anim_calls_rom.c -- ROM-traced TileAnim start, stop, update,
 *                               6 handlers, and PaletteEffect_Set (cprep68).
 *
 * 10 functions (all RS == BM):
 *   0x08002048 TileAnim_Start                 -> RomGbaTileAnimStartCb
 *   0x08002098 TileAnim_Stop                  -> RomGbaTileAnimStopCb
 *   0x080020C0 TileAnim_UpdateAll             -> RomGbaTileAnimUpdateAllCb
 *   0x08002168 TileAnimHandler_DmaCopy        -> RomGbaTileAnimHandlerDmaCb
 *   0x08002176 TileAnimHandler_PatchMapTiles  -> RomGbaTileAnimHandlerPatchMapCb
 *   0x080021B8 TileAnimHandler_ComposeTiles   -> RomGbaTileAnimHandlerComposeCb
 *   0x080024BC TileAnimHandler_PaletteEffect  -> RomGbaTileAnimHandlerPalFxCb
 *   0x080024D6 TileAnimHandler_PlaySound      -> RomGbaTileAnimHandlerSfxCb
 *   0x080024E4 TileAnimHandler_EventFlag      -> RomGbaTileAnimHandlerFlagCb
 *   0x08002524 PaletteEffect_Set              -> RomGbaPalFxSet
 */

#include "modern_api.h"

#define TA_EWRAM_BASE 0x02000000u
#define TA_EWRAM_SIZE 0x00040000u
#define TA_ROM_BASE   0x08000000u

static int ta_ew_ok(u32 addr, u32 n) {
    if (addr < TA_EWRAM_BASE) return 0;
    {
        u32 off = addr - TA_EWRAM_BASE;
        return (off <= TA_EWRAM_SIZE && n <= TA_EWRAM_SIZE - off);
    }
}

static u8 ta_rd8(const u8 *ewram, u32 addr) {
    if (!ewram || !ta_ew_ok(addr, 1u)) return 0u;
    return ewram[addr - TA_EWRAM_BASE];
}

static u16 ta_rd16(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !ta_ew_ok(addr, 2u)) return 0u;
    o = addr - TA_EWRAM_BASE;
    return (u16)((u16)ewram[o] | ((u16)ewram[o + 1u] << 8));
}

static u32 ta_rd32(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !ta_ew_ok(addr, 4u)) return 0u;
    o = addr - TA_EWRAM_BASE;
    return (u32)ewram[o] | ((u32)ewram[o + 1u] << 8) |
           ((u32)ewram[o + 2u] << 16) | ((u32)ewram[o + 3u] << 24);
}

static void ta_wr8(u8 *ewram, u32 addr, u8 v) {
    if (!ewram || !ta_ew_ok(addr, 1u)) return;
    ewram[addr - TA_EWRAM_BASE] = v;
}

static void ta_wr16(u8 *ewram, u32 addr, u16 v) {
    u32 o;
    if (!ewram || !ta_ew_ok(addr, 2u)) return;
    o = addr - TA_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
}

static void ta_wr32(u8 *ewram, u32 addr, u32 v) {
    u32 o;
    if (!ewram || !ta_ew_ok(addr, 4u)) return;
    o = addr - TA_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
    ewram[o + 2u] = (u8)((v >> 16) & 0xFFu);
    ewram[o + 3u] = (u8)((v >> 24) & 0xFFu);
}

static u8 ta_rom_rd8(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < TA_ROM_BASE) return 0u;
    {
        u32 off = addr - TA_ROM_BASE;
        if (off >= romSize) return 0u;
        return rom[off];
    }
}

static u16 ta_rom_rd16(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < TA_ROM_BASE) return 0u;
    {
        u32 off = addr - TA_ROM_BASE;
        if (off > romSize || romSize - off < 2u) return 0u;
        return (u16)((u16)rom[off] | ((u16)rom[off + 1u] << 8));
    }
}

static u32 ta_rom_rd32(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < TA_ROM_BASE) return 0u;
    {
        u32 off = addr - TA_ROM_BASE;
        if (off > romSize || romSize - off < 4u) return 0u;
        return (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
               ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
    }
}

/* 0x08002048 (RS == BM): TileAnim_Start
 * Note: asm does NOT refuse slotIdx >= 18; it computes 0x02009F50 + slotIdx*0x18.
 * Dispatches handler from handlersTableAddr (0x0800214C) with (r0=framePtr, r7=slotAddr). */
void RomGbaTileAnimStartCb(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 descAddr, u32 handlersTableAddr,
                           void (*indirectHandler)(void *ctx, u32 targetFn, u32 framePtr, u32 slotAddr),
                           void *ctx) {
    u32 slotIdx = (u32)ta_rom_rd8(rom, romSize, descAddr + 9u);
    u32 slotAddr = 0x02009F50u + slotIdx * 0x18u;
    u32 w0 = ta_rom_rd32(rom, romSize, descAddr + 0u);
    u32 w1 = ta_rom_rd32(rom, romSize, descAddr + 4u);
    u32 w2 = ta_rom_rd32(rom, romSize, descAddr + 8u);
    u32 framePtr = descAddr + 0x0Cu;
    u32 delay = (w2 == 8u) ? 1u : ta_rom_rd32(rom, romSize, framePtr + 4u);
    u32 handlerOff;
    u32 targetFn;

    ta_wr8(ewram, slotAddr + 1u, (u8)slotIdx);
    ta_wr32(ewram, slotAddr + 0x0Cu, w0);
    ta_wr32(ewram, slotAddr + 0x10u, w1);
    ta_wr32(ewram, slotAddr + 0x14u, w2);
    ta_wr16(ewram, slotAddr + 2u, (u16)(delay & 0xFFFFu));
    ta_wr8(ewram, slotAddr + 0u, 1u);
    ta_wr32(ewram, slotAddr + 4u, framePtr);
    ta_wr32(ewram, slotAddr + 8u, framePtr);

    handlerOff = (u32)ta_rd8(ewram, slotAddr + 0x14u);
    targetFn = ta_rom_rd32(rom, romSize, handlersTableAddr + handlerOff);
    if (indirectHandler) {
        indirectHandler(ctx, targetFn, framePtr, slotAddr);
    }
}

/* 0x08002098 (RS == BM): TileAnim_Stop */
void RomGbaTileAnimStopCb(u8 *ewram, u32 slotIdx,
                          void (*paletteEffectStop)(void *ctx, u32 slotIdx),
                          void *ctx) {
    u32 slotAddr = 0x02009F50u + slotIdx * 0x18u;
    ta_wr8(ewram, slotAddr, 0u);
    if (paletteEffectStop) {
        paletteEffectStop(ctx, slotIdx);
    }
}

/* 0x080020C0 (RS == BM): TileAnim_UpdateAll
 * Loops 18 slots (0..17) at 0x02009F50; handles frame-end codes 0 (stop), 1 (loop), 2 (jump). */
void RomGbaTileAnimUpdateAllCb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 stridesTableAddr, u32 handlersTableAddr,
                               void (*indirectHandler)(void *ctx, u32 targetFn, u32 framePtr, u32 slotAddr),
                               void *ctx) {
    u32 i;
    u32 slotAddr = 0x02009F50u;

    for (i = 0u; i < 18u; i++, slotAddr += 0x18u) {
        s32 timer;
        u32 typeOff;
        u32 stride;
        u32 framePtr;
        u32 cmd;
        u32 delay;
        u32 targetFn;

        if (ta_rd8(ewram, slotAddr) == 0u) {
            continue;
        }
        timer = (s32)ta_rd16(ewram, slotAddr + 2u) - 1;
        ta_wr16(ewram, slotAddr + 2u, (u16)((u32)timer & 0xFFFFu));
        if (timer > 0) {
            continue;
        }
        framePtr = ta_rd32(ewram, slotAddr + 8u);
        typeOff = (u32)ta_rd8(ewram, slotAddr + 0x14u);
        stride = ta_rom_rd32(rom, romSize, stridesTableAddr + typeOff);
        framePtr += stride;
        cmd = ta_rom_rd32(rom, romSize, framePtr);
        if (cmd == 0u) {
            ta_wr8(ewram, slotAddr, 0u);
            continue;
        }
        if (cmd == 2u) {
            framePtr = ta_rom_rd32(rom, romSize, framePtr + 4u);
            ta_wr32(ewram, slotAddr + 4u, framePtr);
        } else if (cmd == 1u) {
            framePtr = ta_rd32(ewram, slotAddr + 4u);
        }
        ta_wr32(ewram, slotAddr + 8u, framePtr);
        delay = ta_rom_rd32(rom, romSize, framePtr + 4u);
        ta_wr16(ewram, slotAddr + 2u, (u16)(delay & 0xFFFFu));
        typeOff = (u32)ta_rd8(ewram, slotAddr + 0x14u);
        targetFn = ta_rom_rd32(rom, romSize, handlersTableAddr + typeOff);
        if (indirectHandler) {
            indirectHandler(ctx, targetFn, framePtr, slotAddr);
        }
    }
}

/* 0x08002168 (RS == BM): TileAnimHandler_DmaCopy (handler 0) */
void RomGbaTileAnimHandlerDmaCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 framePtr, u32 slotAddr,
                                void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size),
                                void *ctx) {
    u32 src = ta_rom_rd32(rom, romSize, framePtr);
    u32 dst = ta_rd32(ewram, slotAddr + 0x0Cu);
    u32 size = ta_rd32(ewram, slotAddr + 0x10u);
    if (dmaQueuePushMode2) {
        dmaQueuePushMode2(ctx, src, dst, size);
    }
}

/* 0x08002176 (RS == BM): TileAnimHandler_PatchMapTiles (handler 1) */
void RomGbaTileAnimHandlerPatchMapCb(u8 *ewram, const u8 *rom, u32 romSize,
                                     u32 framePtr, u32 slotAddr,
                                     void (*mapTileStreamFullRedraw)(void *ctx, u32 r5StateAddr),
                                     void *ctx) {
    u32 base = ta_rd32(ewram, 0x0200D8E0u + 0x0Cu);
    u32 layer = (u32)ta_rd8(ewram, slotAddr + 0x17u);
    u32 mapOff = ta_rd32(ewram, base + (layer << 2) + 4u);
    u32 dst = base + mapOff;
    s32 cnt = (s32)ta_rd8(ewram, slotAddr + 0x16u);
    u32 cur = framePtr;
    u32 guard = 0u;

    /* Asm is do-while (subs r2, #1; bgt), bounded at 256 iterations */
    do {
        u32 off = ta_rom_rd32(rom, romSize, cur);
        u32 tileVal = ta_rom_rd32(rom, romSize, cur + 4u);
        u16 old = ta_rd16(ewram, dst + off);
        ta_wr16(ewram, dst + off, (u16)((old & 0xF000u) | (tileVal & 0xFFFFu)));
        cur += 8u;
        cnt -= 1;
        guard++;
    } while (cnt > 0 && guard < 256u);

    if (mapTileStreamFullRedraw) {
        mapTileStreamFullRedraw(ctx, 0x0200D8E0u);
    }
    ta_wr8(ewram, slotAddr, 0u);
}

/* 0x080021B8 (RS == BM): TileAnimHandler_ComposeTiles (handler 2) */
void RomGbaTileAnimHandlerComposeCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 framePtr, u32 slotAddr,
                                    u32 scratchTableAddr, u32 flipTableAddr,
                                    const struct RomGbaTileAnimComposeCalls *calls,
                                    void *ctx) {
    u32 listPtr = ta_rom_rd32(rom, romSize, framePtr);
    u32 scratchIdx = (u32)ta_rd8(ewram, slotAddr + 0x17u);
    u32 scratchBuf = ta_rom_rd32(rom, romSize, scratchTableAddr + (scratchIdx << 2));
    u32 srcBase = ta_rd32(ewram, slotAddr + 0x0Cu);
    u32 dst = scratchBuf;
    u32 off = 0u;
    u32 limit = (u32)ta_rd8(ewram, slotAddr + 0x16u) << 1;

    /* Asm is do-while (cmp r1, r2; blt), bounded at 512 bytes */
    do {
        u16 entry = ta_rom_rd16(rom, romSize, listPtr + off);
        u32 tileOff = ((u32)(entry & 0x03FFu)) << 5;
        u32 flipIdx = (u32)entry >> 10;
        u32 copyFn = ta_rom_rd32(rom, romSize, flipTableAddr + (flipIdx << 2));
        if (calls && calls->indirectCopyFn) {
            calls->indirectCopyFn(ctx, copyFn, srcBase + tileOff, dst);
        }
        dst += 0x20u;
        off += 2u;
        limit = (u32)ta_rd8(ewram, slotAddr + 0x16u) << 1;
    } while ((s32)off < (s32)limit && off < 512u);

    if (calls && calls->dmaQueuePushMode2) {
        u32 finalSrc = ta_rom_rd32(rom, romSize, scratchTableAddr + ((u32)ta_rd8(ewram, slotAddr + 0x17u) << 2));
        u32 finalDst = ta_rd32(ewram, slotAddr + 0x10u);
        u32 finalSz = (u32)ta_rd8(ewram, slotAddr + 0x16u) << 5;
        calls->dmaQueuePushMode2(ctx, finalSrc, finalDst, finalSz);
    }
}

/* 0x080024BC (RS == BM): TileAnimHandler_PaletteEffect (handler 3) */
void RomGbaTileAnimHandlerPalFxCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 framePtr, u32 slotAddr,
                                  void (*palFxSet)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4),
                                  void *ctx) {
    u32 r0 = (u32)ta_rd8(ewram, slotAddr + 0x0Cu);
    u32 r1 = ta_rom_rd32(rom, romSize, framePtr) & 0x7FFFFFFFu;
    u32 r2 = (u32)ta_rd8(ewram, slotAddr + 0x16u);
    u32 r3 = (u32)ta_rd8(ewram, slotAddr + 1u);
    u32 r4 = ta_rd32(ewram, slotAddr + 0x10u);
    if (palFxSet) {
        palFxSet(ctx, r0, r1, r2, r3, r4);
    }
}

/* 0x080024D6 (RS == BM): TileAnimHandler_PlaySound (handler 4) */
void RomGbaTileAnimHandlerSfxCb(const u8 *rom, u32 romSize, u32 framePtr,
                                void (*playSfx)(void *ctx, u32 sfxId),
                                void *ctx) {
    s32 sfx = (s32)ta_rom_rd32(rom, romSize, framePtr);
    if (sfx >= 0 && playSfx) {
        playSfx(ctx, (u32)sfx);
    }
}

/* 0x080024E4 (RS == BM): TileAnimHandler_EventFlag (handler 5) */
void RomGbaTileAnimHandlerFlagCb(const u8 *rom, u32 romSize, u32 framePtr,
                                 const struct RomGbaTileAnimFlagCalls *calls,
                                 void *ctx) {
    s32 w = (s32)ta_rom_rd32(rom, romSize, framePtr);
    if (w >= 0) {
        if (calls && calls->setEventFlag) {
            calls->setEventFlag(ctx, (u32)w);
        }
    } else {
        if (calls && calls->clearEventFlag) {
            calls->clearEventFlag(ctx, (u32)w & 0x7FFFFFFFu);
        }
    }
}

/* 0x08002524 (RS == BM): PaletteEffect_Set (leaf) */
void RomGbaPalFxSet(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 slotIdx, u32 r4) {
    u32 slotAddr = 0x0200A230u + slotIdx * 0x0Cu;
    u8 active = 0u;
    if (r1 != 0u && r2 != 0u) {
        ta_wr8(ewram, slotAddr + 1u, (u8)(r0 & 0xFFu));
        ta_wr32(ewram, slotAddr + 4u, r1);
        ta_wr8(ewram, slotAddr + 2u, (u8)(r2 & 0xFFu));
        ta_wr32(ewram, slotAddr + 8u, r4);
        active = 1u;
    }
    ta_wr8(ewram, slotAddr, active);
}
