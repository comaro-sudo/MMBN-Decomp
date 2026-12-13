/*
 * core_hblank_rom.c — ROM-traced HBlank DMA, Display Callbacks & Centered Window Box
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s:
 *   0x08001E7C  SetHBlankAndVBlankCallbacks
 *   0x08001E94  ResetHBlankAndVBlankCallbacks
 *   0x08001EB4  RunHBlankPrepCallback
 *   0x08001EC0  ScreenFade_Update
 *   0x08002678  SetupCenteredWindowBox_B / 0x08002684 SetupCenteredWindowBox_A
 *   0x080060A4  BN4_HBLANK_DMA_SET  (0x02008920: flags=1, count, ctrl>>16, src, dst)
 *   0x080060BC  BN4_HBLANK_DMA_STOP (0x02008920: flags=0x80)
 */

#include "modern_api.h"

/* 0x080060A4: BN4_HBLANK_DMA_SET */
void RomHBlankDmaSet(struct RomHBlankDma *dma, u32 srcAddr, u32 dstReg,
                     u8 count, u32 dmaControl) {
    if (!dma) {
        return;
    }
    dma->flags     = 1u;
    dma->count     = count;
    dma->controlHi = (u16)(dmaControl >> 16);
    dma->srcAddr   = srcAddr;
    dma->dstReg    = dstReg;
}

/* 0x080060BC: BN4_HBLANK_DMA_STOP */
void RomHBlankDmaStop(struct RomHBlankDma *dma) {
    if (!dma) {
        return;
    }
    dma->flags = 0x80u;
}

/* 0x08001E7C: SetHBlankAndVBlankCallbacks */
void RomDisplayCallbacksSet(struct RomDisplayCallbacks *cb,
                            RomDisplayCbFn hblankPrep,
                            RomDisplayCbFn fadeUpdate,
                            RomDisplayCbFn vblankIrq,
                            void *userCtx) {
    if (!cb || !hblankPrep) {
        return;
    }
    cb->hblankPrep = hblankPrep;
    cb->fadeUpdate = fadeUpdate;
    cb->vblankIrq  = vblankIrq;
    cb->userCtx    = userCtx;
}

/* 0x08001E94: ResetHBlankAndVBlankCallbacks */
void RomDisplayCallbacksReset(struct RomDisplayCallbacks *cb) {
    if (!cb) {
        return;
    }
    cb->hblankPrep = 0;
    cb->fadeUpdate = 0;
    cb->vblankIrq  = 0;
    cb->userCtx    = 0;
}

/* 0x08001EB4: RunHBlankPrepCallback */
void RomDisplayRunHBlankPrep(const struct RomDisplayCallbacks *cb) {
    if (cb && cb->hblankPrep) {
        cb->hblankPrep(cb->userCtx);
    }
}

/* 0x08001EC0: ScreenFade_Update */
void RomDisplayRunFadeUpdate(const struct RomDisplayCallbacks *cb) {
    if (cb && cb->fadeUpdate) {
        cb->fadeUpdate(cb->userCtx);
    }
}

static u8 clamp_u8_range(s32 v, s32 lo, s32 hi) {
    if (v < lo) return (u8)lo;
    if (v > hi) return (u8)hi;
    return (u8)v;
}

/* 0x08002678 / 0x08002684: SetupCenteredWindowBox_{A,B} geometry & scroll */
void RomComputeCenteredWindowBox(s32 centerX, s32 centerY, u32 width, u32 height,
                                 struct RomWindowBoxOut *out) {
    s32 halfW;
    s32 halfH;
    s32 hofs;
    s32 vofs;

    if (!out) {
        return;
    }
    halfW = (s32)((width  + (width  & 1u)) >> 1);
    halfH = (s32)((height + (height & 1u)) >> 1);

    hofs = -(centerX - 0x78) - (s32)((0xF0u - width)  >> 1);
    vofs = -(centerY - 0x50) - (s32)((0xA0u - height) >> 1);

    out->bgHofs    = (u16)hofs;
    out->bgVofs    = (u16)vofs;
    out->winLeft   = clamp_u8_range(centerX - halfW, 0, 0xF0);
    out->winRight  = clamp_u8_range(centerX + halfW, 0, 0xF0);
    out->winTop    = clamp_u8_range(centerY - halfH, 0, 0xA0);
    out->winBottom = clamp_u8_range(centerY + halfH, 0, 0xA0);
}
