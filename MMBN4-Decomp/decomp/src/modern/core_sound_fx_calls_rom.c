/*
 * core_sound_fx_calls_rom.c -- ROM-traced music, screen-effect, and overlay
 *                              task composites in callback form (cprep67).
 *
 * 8 functions (all RS == BM addresses; m4a literal pointers differ RS/BM and
 * are passed as parameters):
 *   0x08000568 BN4_PLAY_MUSIC           -> RomGbaPlayMusicCb
 *   0x080005B0 SoundQueue_MPlayAllStop  -> RomGbaMPlayAllStopCb
 *   0x080005DA SoundQueue_MPlayFadeOut  -> RomGbaMPlayFadeOutCb
 *   0x080005F2 where_bn4_plays.faded    -> RomGbaPlayMusicFadedCb
 *   0x08002614 ScreenEffect_Start       -> RomGbaScreenFxStartCb
 *   0x08002630 ScreenEffect_Stop        -> RomGbaScreenFxStopCb
 *   0x08003808 OverlayTask_Start        -> RomGbaOverlayTaskStartCb
 *   0x08003834 OverlayTask_Stop         -> RomGbaOverlayTaskStopCb
 */

#include "modern_api.h"

#define SF_EWRAM_BASE 0x02000000u
#define SF_EWRAM_SIZE 0x00040000u
#define SF_ROM_BASE   0x08000000u

static int sf_ew_ok(u32 addr, u32 n) {
    if (addr < SF_EWRAM_BASE) return 0;
    {
        u32 off = addr - SF_EWRAM_BASE;
        return (off <= SF_EWRAM_SIZE && n <= SF_EWRAM_SIZE - off);
    }
}

static u8 sf_rd8(const u8 *ewram, u32 addr) {
    if (!ewram || !sf_ew_ok(addr, 1u)) return 0u;
    return ewram[addr - SF_EWRAM_BASE];
}

static u32 sf_rd32(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !sf_ew_ok(addr, 4u)) return 0u;
    o = addr - SF_EWRAM_BASE;
    return (u32)ewram[o] | ((u32)ewram[o + 1u] << 8) |
           ((u32)ewram[o + 2u] << 16) | ((u32)ewram[o + 3u] << 24);
}

static void sf_wr8(u8 *ewram, u32 addr, u8 v) {
    if (!ewram || !sf_ew_ok(addr, 1u)) return;
    ewram[addr - SF_EWRAM_BASE] = v;
}

static void sf_wr32(u8 *ewram, u32 addr, u32 v) {
    u32 o;
    if (!ewram || !sf_ew_ok(addr, 4u)) return;
    o = addr - SF_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
    ewram[o + 2u] = (u8)((v >> 16) & 0xFFu);
    ewram[o + 3u] = (u8)((v >> 24) & 0xFFu);
}

static u32 sf_rom_rd32(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < SF_ROM_BASE) return 0u;
    {
        u32 off = addr - SF_ROM_BASE;
        if (off > romSize || romSize - off < 4u) return 0u;
        return (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
               ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
    }
}

static void sf_zero_words(u8 *ewram, u32 dstAddr, u32 size,
                          void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                          void *ctx) {
    if (zeroFillByWord) {
        zeroFillByWord(ctx, dstAddr, size);
        return;
    }
    if (!ewram || !sf_ew_ok(dstAddr, size)) return;
    {
        u32 i;
        u32 off = dstAddr - SF_EWRAM_BASE;
        for (i = 0u; i < size; i++) {
            ewram[off + i] = 0u;
        }
    }
}

/* 0x08000568 (RS == BM): BN4_PLAY_MUSIC */
void RomGbaPlayMusicCb(u8 *ewram, u32 slAddr, u32 songId,
                       const struct RomGbaPlayMusicCalls *calls,
                       void *ctx) {
    u32 gs = sf_rd32(ewram, slAddr + 0x40u);
    u32 cur = (u32)sf_rd8(ewram, gs + 0x19u);
    if (songId == cur) {
        return;
    }
    sf_wr8(ewram, gs + 0x19u, (u8)(songId & 0xFFu));
    if (songId == 0xFFu) {
        if (calls && calls->mplayAllStop) {
            calls->mplayAllStop(ctx, songId);
        }
    } else {
        if (calls && calls->songNumStart) {
            calls->songNumStart(ctx, songId);
        }
    }
}

/* 0x080005B0 (RS == BM): SoundQueue_MPlayAllStop
 * Passes r0=r0In, r1=slAddr, r2=r2In, r3=m4aStopFnPtr (RS 0x0811297D) to SoundQueue_Enqueue. */
void RomGbaMPlayAllStopCb(u32 slAddr, u32 r0In, u32 r2In, u32 m4aStopFnPtr,
                          const struct RomGbaSoundEnqueueCalls *calls,
                          void *ctx) {
    if (calls && calls->soundQueueEnqueue) {
        calls->soundQueueEnqueue(ctx, r0In, slAddr, r2In, m4aStopFnPtr);
    }
}

/* 0x080005DA (RS == BM): SoundQueue_MPlayFadeOut
 * Reads playerPtr = ROM32[playerTableAddr + (playerIdx << 2)] (dat_08000654),
 * enqueues (playerPtr, speed, slAddr, m4aFadeOutFnPtr). */
void RomGbaMPlayFadeOutCb(const u8 *rom, u32 romSize, u32 slAddr,
                          u32 playerTableAddr, u32 playerIdx, u32 speed,
                          u32 m4aFadeOutFnPtr,
                          const struct RomGbaSoundEnqueueCalls *calls,
                          void *ctx) {
    u32 playerPtr = sf_rom_rd32(rom, romSize, playerTableAddr + (playerIdx << 2));
    if (calls && calls->soundQueueEnqueue) {
        calls->soundQueueEnqueue(ctx, playerPtr, speed, slAddr, m4aFadeOutFnPtr);
    }
}

/* 0x080005F2 (RS == BM): where_bn4_plays.faded
 * If (s32)songId <= 0x21, stores (u8)songId to [gs + 0x19].
 * Five SoundQueue_Enqueue calls in asm order with m4aFnPtrs[0..4]. */
void RomGbaPlayMusicFadedCb(u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                            u32 playerTableAddr,
                            u32 songId, u32 fadeSpeed, u32 playerIdx,
                            const u32 m4aFnPtrs[5],
                            const struct RomGbaSoundEnqueueCalls *calls,
                            void *ctx) {
    u32 playerPtr;
    u32 r2Shifted;

    if ((s32)songId <= 0x21) {
        u32 gs = sf_rd32(ewram, slAddr + 0x40u);
        sf_wr8(ewram, gs + 0x19u, (u8)(songId & 0xFFu));
    }
    r2Shifted = playerIdx << 2;
    playerPtr = sf_rom_rd32(rom, romSize, playerTableAddr + r2Shifted);

    if (!calls || !calls->soundQueueEnqueue || !m4aFnPtrs) {
        return;
    }
    /* 1. m4aSongNumStart(songId, fadeSpeed, playerIdx<<2) */
    calls->soundQueueEnqueue(ctx, songId, fadeSpeed, r2Shifted, m4aFnPtrs[0]);
    /* 2. m4aMPlayImmInit(playerPtr, ...) */
    calls->soundQueueEnqueue(ctx, playerPtr, fadeSpeed, r2Shifted, m4aFnPtrs[1]);
    /* 3. m4aMPlayVolumeControl(playerPtr, 0xFF, 0) */
    calls->soundQueueEnqueue(ctx, playerPtr, 0xFFu, 0u, m4aFnPtrs[2]);
    /* 4. m4aSongNumStop_Real(songId, ...) */
    calls->soundQueueEnqueue(ctx, songId, 0xFFu, 0u, m4aFnPtrs[3]);
    /* 5. m4aMPlayFadeIn(playerPtr, fadeSpeed, ...) */
    calls->soundQueueEnqueue(ctx, playerPtr, fadeSpeed, 0u, m4aFnPtrs[4]);
}

/* 0x08002614 (RS == BM): ScreenEffect_Start */
void RomGbaScreenFxStartCb(u8 *ewram, u32 updateFn, u32 stopFn, u32 param,
                           const struct RomGbaScreenFxCalls *calls,
                           void *ctx) {
    sf_zero_words(ewram, 0x0200AAC0u, 0x50u,
                  calls ? calls->zeroFillByWord : (void (*)(void *, u32, u32))0, ctx);
    sf_wr32(ewram, 0x0200AAC4u, updateFn);
    sf_wr32(ewram, 0x0200AAC8u, stopFn);
    sf_wr32(ewram, 0x0200AACCu, param);
    sf_wr8(ewram, 0x0200AAC0u, 1u);
}

/* 0x08002630 (RS == BM): ScreenEffect_Stop */
void RomGbaScreenFxStopCb(u8 *ewram,
                          const struct RomGbaScreenFxCalls *calls,
                          void *ctx) {
    if (sf_rd8(ewram, 0x0200AAC0u) != 0u) {
        u32 stopFn = sf_rd32(ewram, 0x0200AAC8u);
        if (stopFn != 0u && calls && calls->indirectFn) {
            calls->indirectFn(ctx, stopFn, 0x0200AAC0u);
        }
    }
    sf_zero_words(ewram, 0x0200AAC0u, 0x50u,
                  calls ? calls->zeroFillByWord : (void (*)(void *, u32, u32))0, ctx);
}

/* 0x08003808 (RS == BM): OverlayTask_Start */
void RomGbaOverlayTaskStartCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 overlayTableAddr, u32 taskId,
                              const struct RomGbaScreenFxCalls *calls,
                              void *ctx) {
    u32 id;
    u32 rowAddr;
    u32 updateFn;
    u32 persistFlag;

    sf_zero_words(ewram, 0x020004D0u, 0x48u,
                  calls ? calls->zeroFillByWord : (void (*)(void *, u32, u32))0, ctx);
    id = taskId & 0xFFu;
    sf_wr8(ewram, 0x020004D1u, (u8)id);
    rowAddr = overlayTableAddr + id * 0x10u;
    updateFn = sf_rom_rd32(rom, romSize, rowAddr + 8u);
    sf_wr32(ewram, 0x020004D4u, updateFn);
    persistFlag = sf_rom_rd32(rom, romSize, rowAddr + 0x0Cu);
    sf_wr8(ewram, 0x020004D2u, (u8)(persistFlag & 0xFFu));
    sf_wr8(ewram, 0x020004D0u, 1u);
    sf_wr8(ewram, 0x020004D3u, 1u);
}

/* 0x08003834 (RS == BM): OverlayTask_Stop */
void RomGbaOverlayTaskStopCb(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 overlayTableAddr,
                             const struct RomGbaScreenFxCalls *calls,
                             void *ctx) {
    u32 id = (u32)sf_rd8(ewram, 0x020004D1u);
    u32 stopFn = sf_rom_rd32(rom, romSize, overlayTableAddr + id * 0x10u + 4u);
    if (stopFn != 0u && calls && calls->indirectFn) {
        calls->indirectFn(ctx, stopFn, 0x020004D0u);
    }
    sf_zero_words(ewram, 0x020004D0u, 0x48u,
                  calls ? calls->zeroFillByWord : (void (*)(void *, u32, u32))0, ctx);
}
