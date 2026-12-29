/*
 * core_scene_leaf_rom.c -- ROM-traced scene-teardown leaves & BN4_START_BATTLE
 *                          (cprep66).
 *
 * 10 functions (all RS == BM except the 3 noted):
 *   0x08048AE4 (BM 0x08048AEC) -> RomGbaClearSceneBuf48AE4Cb
 *   0x0802D094 (BM 0x0802D098) -> RomGbaClearSceneBuf2D094Cb
 *   0x0802D76C (BM 0x0802D770) -> RomGbaClearSceneBuf2D76CCb
 *   0x08000284 (RS == BM)      -> RomGbaSetInterruptCallbackCb
 *   0x08001E94 (RS == BM)      -> RomGbaResetHBlankAndVBlankCallbacksCb
 *   0x08002028 (RS == BM)      -> RomGbaTileAnimClearAllCb
 *   0x08002554 (RS == BM)      -> RomGbaPaletteEffectClearFirst18Cb
 *   0x0800264E (RS == BM)      -> RomGbaScreenEffectClearCb
 *   0x08001CB4 (RS == BM)      -> RomGbaSetMapBgPresetCb
 *   0x08005490 (RS == BM)      -> RomGbaStartBattleCb
 */

#include "modern_api.h"

#define SL_EWRAM_BASE 0x02000000u
#define SL_EWRAM_SIZE 0x00040000u
#define SL_ROM_BASE   0x08000000u

static int sl_ew_ok(u32 addr, u32 n) {
    if (addr < SL_EWRAM_BASE) return 0;
    {
        u32 off = addr - SL_EWRAM_BASE;
        return (off <= SL_EWRAM_SIZE && n <= SL_EWRAM_SIZE - off);
    }
}

static u8 sl_rd8(const u8 *ewram, u32 addr) {
    if (!ewram || !sl_ew_ok(addr, 1u)) return 0u;
    return ewram[addr - SL_EWRAM_BASE];
}

static u32 sl_rd32(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !sl_ew_ok(addr, 4u)) return 0u;
    o = addr - SL_EWRAM_BASE;
    return (u32)ewram[o] | ((u32)ewram[o + 1u] << 8) |
           ((u32)ewram[o + 2u] << 16) | ((u32)ewram[o + 3u] << 24);
}

static void sl_wr8(u8 *ewram, u32 addr, u8 v) {
    if (!ewram || !sl_ew_ok(addr, 1u)) return;
    ewram[addr - SL_EWRAM_BASE] = v;
}

static void sl_wr32(u8 *ewram, u32 addr, u32 v) {
    u32 o;
    if (!ewram || !sl_ew_ok(addr, 4u)) return;
    o = addr - SL_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
    ewram[o + 2u] = (u8)((v >> 16) & 0xFFu);
    ewram[o + 3u] = (u8)((v >> 24) & 0xFFu);
}

static void sl_zero_words(u8 *ewram, u32 dstAddr, u32 size,
                          void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                          void *ctx) {
    if (zeroFillByWord) {
        zeroFillByWord(ctx, dstAddr, size);
        return;
    }
    if (!ewram || !sl_ew_ok(dstAddr, size)) return;
    {
        u32 i;
        u32 off = dstAddr - SL_EWRAM_BASE;
        for (i = 0u; i < size; i++) {
            ewram[off + i] = 0u;
        }
    }
}

static u8 sl_rom_rd8(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < SL_ROM_BASE) return 0u;
    {
        u32 off = addr - SL_ROM_BASE;
        if (off >= romSize) return 0u;
        return rom[off];
    }
}

static u32 sl_rom_rd32(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < SL_ROM_BASE) return 0u;
    {
        u32 off = addr - SL_ROM_BASE;
        if (off > romSize || romSize - off < 4u) return 0u;
        return (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
               ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
    }
}

/* 0x08048AE4 (BM 0x08048AEC): ZeroFillByWord(0x02010B88, 8) */
void RomGbaClearSceneBuf48AE4Cb(u8 *ewram,
                                void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                                void *ctx) {
    sl_zero_words(ewram, 0x02010B88u, 8u, zeroFillByWord, ctx);
}

/* 0x0802D094 (BM 0x0802D098): ZeroFillByWord(0x0200B138, 8) */
void RomGbaClearSceneBuf2D094Cb(u8 *ewram,
                                void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                                void *ctx) {
    sl_zero_words(ewram, 0x0200B138u, 8u, zeroFillByWord, ctx);
}

/* 0x0802D76C (BM 0x0802D770): ZeroFillByWord(0x0200B220, 0x28); [0x0200B228] = 0 */
void RomGbaClearSceneBuf2D76CCb(u8 *ewram,
                                void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                                void *ctx) {
    sl_zero_words(ewram, 0x0200B220u, 0x28u, zeroFillByWord, ctx);
    sl_wr8(ewram, 0x0200B228u, 0u);
}

/* 0x08000284 (RS == BM): SetInterruptCallback(offset, fnAddr)
 * REG_IME (0x04000208) = 0; [0x03002000 + offset] = fnAddr; REG_IME = 1. */
void RomGbaSetInterruptCallbackCb(u32 offset, u32 fnAddr,
                                  const struct RomGbaInterruptIoCalls *calls,
                                  void *ctx) {
    if (!calls) return;
    if (calls->writeIo16) calls->writeIo16(ctx, 0x04000208u, 0u);
    if (calls->writeIwram32) calls->writeIwram32(ctx, 0x03002000u + offset, fnAddr);
    if (calls->writeIo16) calls->writeIo16(ctx, 0x04000208u, 1u);
}

/* 0x08001E94 (RS == BM): ResetHBlankAndVBlankCallbacks
 * [0x0200ACF0 + 0] = 0x08001FB5 (NullCallback_Fade Thumb)
 * [0x0200ACF0 + 8] = 0x08001FB5
 * [0x0200ACF0 + 4] = 0x0300593D
 * SetInterruptCallback(0x0C, 0x0300593D) */
void RomGbaResetHBlankAndVBlankCallbacksCb(u8 *ewram,
                                           void (*setInterruptCallback)(void *ctx, u32 offset, u32 fnAddr),
                                           void *ctx) {
    sl_wr32(ewram, 0x0200ACF0u, 0x08001FB5u);
    sl_wr32(ewram, 0x0200ACF8u, 0x08001FB5u);
    sl_wr32(ewram, 0x0200ACF4u, 0x0300593Du);
    if (setInterruptCallback) {
        setInterruptCallback(ctx, 0x0Cu, 0x0300593Du);
    }
}

/* 0x08002028 (RS == BM): TileAnim_ClearAll -> ZeroFillByWord(0x02009F50, 0x1B0) */
void RomGbaTileAnimClearAllCb(u8 *ewram,
                              void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                              void *ctx) {
    sl_zero_words(ewram, 0x02009F50u, 0x1B0u, zeroFillByWord, ctx);
}

/* 0x08002554 (RS == BM): PaletteEffect_ClearFirst18 -> ZeroFillByWord(0x0200A230, 0xD8) */
void RomGbaPaletteEffectClearFirst18Cb(u8 *ewram,
                                       void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                                       void *ctx) {
    sl_zero_words(ewram, 0x0200A230u, 0xD8u, zeroFillByWord, ctx);
}

/* 0x0800264E (RS == BM): ScreenEffect_Clear -> ZeroFillByWord(0x0200AAC0, 0x50) */
void RomGbaScreenEffectClearCb(u8 *ewram,
                               void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                               void *ctx) {
    sl_zero_words(ewram, 0x0200AAC0u, 0x50u, zeroFillByWord, ctx);
}

/* 0x08001CB4 (RS == BM): SetMapBgPreset(group, map)
 * Signed compare group < 0x80 -> tableLoAddr (RS dat_08029230),
 * else tableHiAddr (RS dat_08029248) with (group - 0x80).
 * Reads ptr = ROM32[table + idx*4], preset = ROM8[ptr + map], calls SetBgPreset(preset). */
void RomGbaSetMapBgPresetCb(const u8 *rom, u32 romSize,
                            s32 group, u32 mapId,
                            u32 tableLoAddr, u32 tableHiAddr,
                            void (*setBgPreset)(void *ctx, u32 presetId),
                            void *ctx) {
    u32 tbl;
    u32 idx;
    u32 mapListPtr;
    u32 preset;

    if (group < 0x80) {
        tbl = tableLoAddr;
        idx = (u32)group;
    } else {
        tbl = tableHiAddr;
        idx = (u32)(group - 0x80);
    }
    mapListPtr = sl_rom_rd32(rom, romSize, tbl + (idx << 2));
    preset = (u32)sl_rom_rd8(rom, romSize, mapListPtr + mapId);
    if (setBgPreset) {
        setBgPreset(ctx, preset);
    }
}

/* 0x08005490 (RS == BM): BN4_START_BATTLE
 * Note: asm stores caller's r4 into [gs+0x0F] before moving r1 -> r4. */
void RomGbaStartBattleCb(u8 *ewram, u32 slAddr,
                         u32 encPtr, u32 flags, u32 battleType, u32 saveEnc,
                         u8 r4In,
                         const struct RomGbaStartBattleCalls *calls,
                         void *ctx) {
    u32 gs = sl_rd32(ewram, slAddr + 0x40u);
    sl_wr8(ewram, gs + 0x0Fu, r4In);
    sl_wr32(ewram, gs + 0x2Cu, encPtr);
    if (saveEnc != 0u) {
        u32 prog = sl_rd32(ewram, slAddr + 0x44u);
        sl_wr32(ewram, prog + 0x38u, encPtr);
    }
    sl_wr8(ewram, gs + 0x0Bu, (u8)(battleType & 0xFFu));
    sl_wr8(ewram, gs + 0x00u, 8u);

    if ((flags & 2u) == 0u) {
        if (calls && calls->screenFadeStart) {
            calls->screenFadeStart(ctx, 0x2Cu, 0x10u);
        }
    }
    if ((flags & 1u) != 0u) {
        u32 pl = sl_rd32(ewram, gs + 0x28u);
        sl_wr32(ewram, gs + 0x38u, sl_rd32(ewram, pl + 0x24u));
        sl_wr32(ewram, gs + 0x3Cu, sl_rd32(ewram, pl + 0x28u));
        sl_wr32(ewram, gs + 0x40u, sl_rd32(ewram, pl + 0x2Cu));
        sl_wr32(ewram, gs + 0x44u, (u32)sl_rd8(ewram, pl + 0x10u));
    }
    if ((flags & 0x80u) != 0u) {
        sl_wr32(ewram, gs + 0x34u, 0u);
        if (calls && calls->objectDeleteKindsByMask) {
            calls->objectDeleteKindsByMask(ctx, 0x25u);
        }
    }
    if (calls && calls->stopAllSound) {
        calls->stopAllSound(ctx);
    }
    if (calls && calls->playSfx) {
        calls->playSfx(ctx, 0x78u);
    }
}
