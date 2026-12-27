/*
 * core_render_regs_rom.c — ROM-traced Display Register Shadows, Commit,
 *   VBlank/HBlank Callbacks & HBlank DMA (cprep44, New 3DS Stereo 3D base).
 *
 * All code_00.s addresses are RS == BM.
 * IWRAM VBlank handler (0x0300593E / 0x03005968) is copied by crt0.s (0x080001C4)
 * from ROM dat_08212700 (+0x13E / +0x168 = 0x0821283E / 0x08212868) to 0x03005800.
 *
 * All hardware I/O writes (0x04000000..0x04000208) go through struct RomGbaDispIoCbs.
 * The MultiSio VBlank sync kick (0x080482B6 -> 0x08111118) is invoked via callback
 * and left to cprep40.
 */

#include "core_ewram_rom.h"

#define IW_BASE 0x03000000u
#define IW_LEN  0x08000u

static inline int iw_ok(u32 addr, u32 len, u32 align) {
    return addr >= IW_BASE && len <= IW_LEN && addr - IW_BASE <= IW_LEN - len && !(addr & (align - 1u));
}
static inline void iw_w32(u8 *iw, u32 a, u32 v) {
    u32 o = a - IW_BASE;
    iw[o + 0u] = (u8)(v & 0xFFu);
    iw[o + 1u] = (u8)((v >> 8) & 0xFFu);
    iw[o + 2u] = (u8)((v >> 16) & 0xFFu);
    iw[o + 3u] = (u8)((v >> 24) & 0xFFu);
}

static void disp_w16(const struct RomGbaDispIoCbs *io, u32 reg, u16 val) {
    if (io && io->write16) io->write16(reg, val, io->ctx);
}
static void disp_w32(const struct RomGbaDispIoCbs *io, u32 reg, u32 val) {
    if (io && io->write32) {
        io->write32(reg, val, io->ctx);
    } else if (io && io->write16) {
        io->write16(reg, (u16)(val & 0xFFFFu), io->ctx);
        io->write16(reg + 2u, (u16)(val >> 16), io->ctx);
    }
}
static u32 disp_r32(const struct RomGbaDispIoCbs *io, u32 reg) {
    return (io && io->read32) ? io->read32(reg, io->ctx) : 0u;
}

/* RS/BM 0x0800025C — InitInterruptVectorTable: copies 14 vectors into 0x03002000 with IME=0. */
void RomGbaInitInterruptVectorTable(u8 *iwram, const u32 vectors[14],
                                    const struct RomGbaDispIoCbs *io) {
    u32 i;
    if (!iwram || !vectors || !iw_ok(0x03002000u, 14u * 4u, 4u)) return;
    disp_w16(io, 0x04000208u, 0u);
    for (i = 0u; i < 14u; ++i) {
        iw_w32(iwram, 0x03002000u + (i << 2), vectors[i]);
    }
    disp_w16(io, 0x04000208u, 1u);
}

/* RS/BM 0x08000284 — SetInterruptCallback: writes 0x03002000 + slotOff with IME=0..1. */
void RomGbaSetInterruptCallback(u8 *iwram, u32 slotOff, u32 handlerAddr,
                                const struct RomGbaDispIoCbs *io) {
    if (!iwram || !iw_ok(0x03002000u + slotOff, 4u, 4u)) return;
    disp_w16(io, 0x04000208u, 0u);
    iw_w32(iwram, 0x03002000u + slotOff, handlerAddr);
    disp_w16(io, 0x04000208u, 1u);
}

/* RS/BM 0x080060CC — InitToolkit: copies 16 toolkit pointers (0x40 B) to 0x02009E70. */
void RomGbaInitToolkit(u8 *ewram) {
    static const u32 kToolkit16[16] = {
        0x0200A7E0u, 0x0200A700u, 0x0200B150u, 0x0200A380u,
        0x0200AA20u, 0x0200A430u, 0x02035810u, 0x02010BC0u,
        0x0200A220u, 0x0200A6B8u, 0x03000000u, 0x0200A500u,
        0x02039A10u, 0x0200A450u, 0x0200A6C0u, 0x02001460u
    };
    u32 i;
    if (!ewram || !ew_ok(0x02009E70u, 0x40u, 4u)) return;
    for (i = 0u; i < 16u; ++i) {
        ew_w32(ewram, 0x02009E70u + (i << 2), kToolkit16[i]);
    }
}

/* RS/BM 0x08001CD8 — Render_CommitRegisters: commits shadow blocks to 0x04000000..0x04000055.
 * Commit order matches asm: MOSAIC -> BG0..3CNT/OFS/Affine (0x38B) -> WIN0..OUT (0x0CB) -> BLD (6B) -> DISPCNT. */
void RomGbaRenderCommitRegisters(const u8 *ewram, u32 slAddr,
                                 const struct RomGbaDispIoCbs *io) {
    u32 dispBase, winBase, bldBase, off;
    if (!ewram || !ew_ok(slAddr, 0x24u, 4u)) return;
    dispBase = ew_r32(ewram, slAddr + 0x08u);
    winBase  = ew_r32(ewram, slAddr + 0x1Cu);
    bldBase  = ew_r32(ewram, slAddr + 0x20u);

    /* 1. REG_MOSAIC (0x0400004C) <- [dispBase + 2] */
    if (ew_ok(dispBase, 0x3Cu, 2u)) {
        disp_w16(io, 0x0400004Cu, (u16)ew_r16(ewram, dispBase + 2u));
        /* 2. REG_BG0CNT..REG_BG3Y (0x04000008..0x0400003F, 0x38 B via word copy 0x08000994) */
        for (off = 0u; off < 0x38u; off += 4u) {
            disp_w32(io, 0x04000008u + off, ew_r32(ewram, dispBase + 4u + off));
        }
    }
    /* 3. REG_WIN0H..REG_WINOUT (0x04000040..0x0400004B, 0x0C B via halfword copy 0x08000982) */
    if (ew_ok(winBase, 0x0Cu, 2u)) {
        for (off = 0u; off < 0x0Cu; off += 2u) {
            disp_w16(io, 0x04000040u + off, (u16)ew_r16(ewram, winBase + off));
        }
    }
    /* 4. REG_BLDCNT..REG_BLDY (0x04000050..0x04000055, 4B + 2B) */
    if (ew_ok(bldBase, 6u, 2u)) {
        disp_w32(io, 0x04000050u, ew_r32(ewram, bldBase + 0u));
        disp_w16(io, 0x04000054u, (u16)ew_r16(ewram, bldBase + 4u));
    }
    /* 5. REG_DISPCNT (0x04000000) <- [dispBase + 0] (written LAST) */
    if (ew_ok(dispBase, 2u, 2u)) {
        disp_w16(io, 0x04000000u, (u16)ew_r16(ewram, dispBase + 0u));
    }
}

/* RS/BM 0x08001D24 — ClearBgCharBlocks: clears 4 VRAM charblocks via zero_fill callback. */
void RomGbaClearBgCharBlocks(const struct RomGbaDispIoCbs *io) {
    if (!io || !io->zero_fill) return;
    io->zero_fill(0x06000000u, 0x40u, io->ctx);
    io->zero_fill(0x06004000u, 0x40u, io->ctx);
    io->zero_fill(0x06008000u, 0x40u, io->ctx);
    io->zero_fill(0x0600C000u, 0x20u, io->ctx);
}

/* RS/BM 0x08001D58 — ClearPaletteStagingBuffer: zeroes 0x03002A50 (size arg 2). */
void RomGbaClearPaletteStaging(const struct RomGbaDispIoCbs *io) {
    if (io && io->zero_fill) io->zero_fill(0x03002A50u, 2u, io->ctx);
}

/* RS/BM 0x08001D64 — ClearPaletteStagingAndHw: zeroes 0x03002A50 and PRAM 0x05000000. */
void RomGbaClearPaletteStagingAndHw(const struct RomGbaDispIoCbs *io) {
    if (!io || !io->zero_fill) return;
    io->zero_fill(0x03002A50u, 2u, io->ctx);
    io->zero_fill(0x05000000u, 2u, io->ctx);
}

/* RS/BM 0x08001D80 — ClearBlendRegs (ALREADY HOOKED in camera_bg.c): zeroes 8 B at [sl+0x20]. */
void RomGbaClearBlendRegs(u8 *ewram, u32 slAddr) {
    u32 bldBase;
    if (!ewram || !ew_ok(slAddr, 0x24u, 4u)) return;
    bldBase = ew_r32(ewram, slAddr + 0x20u);
    if (ew_ok(bldBase, 8u, 4u)) {
        ew_w32(ewram, bldBase + 0u, 0u);
        ew_w32(ewram, bldBase + 4u, 0u);
    }
}

/* RS/BM 0x08001D8E — FlushFadePaletteToHw: copies 0x03002C50 -> 0x05000000 (0x200 units). */
void RomGbaFlushFadePaletteToHw(const struct RomGbaDispIoCbs *io) {
    if (io && io->dma_copy) io->dma_copy(0x03002C50u, 0x05000000u, 0x200u, io->ctx);
}

/* RS/BM 0x08001DA8 — ClearBgTileIdBlocks: zeroes 0x2000 B at [sl+0x28] (0x03000000 in IWRAM). */
void RomGbaClearBgTileIdBlocks(const u8 *ewram, u8 *iwram, u32 slAddr,
                               const struct RomGbaDispIoCbs *io) {
    u32 base;
    if (!ewram || !ew_ok(slAddr, 0x2Cu, 4u)) return;
    base = ew_r32(ewram, slAddr + 0x28u);
    if (iwram && iw_ok(base, 0x2000u, 4u)) {
        u32 i;
        for (i = 0u; i < 0x2000u; i += 4u) iw_w32(iwram, base + i, 0u);
    } else if (io && io->zero_fill) {
        io->zero_fill(base, 0x2000u, io->ctx);
    }
}

/* RS/BM 0x08001E7C — SetHBlankAndVBlankCallbacks (EWRAM+IWRAM ROM-traced). */
void RomGbaSetHBlankAndVBlankCbs(u8 *ewram, u8 *iwram,
                                 u32 hblankPrepAddr, u32 fadeUpdateAddr, u32 hblankIrqAddr,
                                 const struct RomGbaDispIoCbs *io) {
    if (hblankPrepAddr == 0u) return;
    if (ewram && ew_ok(0x0200ACF0u, 0x0Cu, 4u)) {
        ew_w32(ewram, 0x0200ACF0u + 0u, hblankPrepAddr);
        ew_w32(ewram, 0x0200ACF0u + 8u, fadeUpdateAddr);
        ew_w32(ewram, 0x0200ACF0u + 4u, hblankIrqAddr);
    }
    RomGbaSetInterruptCallback(iwram, 0x0Cu, hblankIrqAddr, io);
}

/* RS/BM 0x08001E94 — ResetHBlankAndVBlankCallbacks: restores NullCallback_Fade & 0x0300593D. */
void RomGbaResetHBlankAndVBlankCbs(u8 *ewram, u8 *iwram, const struct RomGbaDispIoCbs *io) {
    if (ewram && ew_ok(0x0200ACF0u, 0x0Cu, 4u)) {
        ew_w32(ewram, 0x0200ACF0u + 0u, 0x08001FB5u);
        ew_w32(ewram, 0x0200ACF0u + 8u, 0x08001FB5u);
        ew_w32(ewram, 0x0200ACF0u + 4u, 0x0300593Du);
    }
    RomGbaSetInterruptCallback(iwram, 0x0Cu, 0x0300593Du, io);
}

/* RS/BM 0x08001EB4 — RunHBlankPrepCallback: calls [0x0200ACF0 + 0]. */
u32 RomGbaRunHBlankPrepCb(const u8 *ewram, RomGbaDispInvokeFn invokeFn, void *ctx) {
    u32 fn = (ewram && ew_ok(0x0200ACF0u, 4u, 4u)) ? ew_r32(ewram, 0x0200ACF0u) : 0u;
    if (invokeFn && fn) invokeFn(fn, ctx);
    return fn;
}

/* RS/BM 0x08001EC0 — ScreenFade_Update: calls [0x0200ACF0 + 8]. */
u32 RomGbaRunScreenFadeCb(const u8 *ewram, RomGbaDispInvokeFn invokeFn, void *ctx) {
    u32 fn = (ewram && ew_ok(0x0200ACF8u, 4u, 4u)) ? ew_r32(ewram, 0x0200ACF8u) : 0u;
    if (invokeFn && fn) invokeFn(fn, ctx);
    return fn;
}

/* RS/BM 0x080060A4 — BN4_HBLANK_DMA_SET (EWRAM 0x02008920). */
void RomGbaHBlankDmaSet(u8 *ewram, u32 srcAddr, u32 dstReg, u8 count, u32 dmaControl) {
    if (!ewram || !ew_ok(0x02008920u, 0x0Cu, 4u)) return;
    ew_w32(ewram, 0x02008920u + 0u, 1u);
    ew_w8(ewram,  0x02008920u + 1u, count);
    ew_w16(ewram, 0x02008920u + 2u, (u16)(dmaControl >> 16));
    ew_w32(ewram, 0x02008920u + 4u, srcAddr);
    ew_w32(ewram, 0x02008920u + 8u, dstReg);
}

/* RS/BM 0x080060BC — BN4_HBLANK_DMA_STOP (EWRAM 0x02008920 flags = 0x80). */
void RomGbaHBlankDmaStop(u8 *ewram) {
    if (ewram && ew_ok(0x02008920u, 1u, 1u)) {
        ew_w8(ewram, 0x02008920u, 0x80u);
    }
}

/* IWRAM 0x03005968 (ROM 0x08212868) — VBlank HBlank-DMA0 arm/stop helper. */
void RomGbaIwramVBlankHBlankDmaArm(u8 *ewram, const struct RomGbaDispIoCbs *io) {
    u8 flags;
    u32 dma0cnt;
    if (!ewram || !ew_ok(0x02008920u, 0x0Cu, 4u)) return;
    flags = (u8)ew_r8(ewram, 0x02008920u);
    if (flags == 0u) return;

    dma0cnt = disp_r32(io, 0x040000B8u) & 0x22000000u;
    disp_w32(io, 0x040000B8u, dma0cnt);

    if (flags == 0x80u) {
        ew_w8(ewram, 0x02008920u, 0u);
        return;
    }
    disp_w32(io, 0x040000B0u, 0x02009940u); /* REG_DMA0SAD = HBlank staging buffer */
    disp_w32(io, 0x040000B4u, ew_r32(ewram, 0x02008920u + 8u)); /* REG_DMA0DAD */
    {
        u32 cntWord = (u32)ew_r8(ewram, 0x02008920u + 1u)
                    | ((u32)ew_r16(ewram, 0x02008920u + 2u) << 16);
        disp_w32(io, 0x040000B8u, cntWord);
    }
    {
        u32 src = ew_r32(ewram, 0x02008920u + 4u);
        if (io && io->dma_copy) {
            io->dma_copy(src, 0x02009940u, 0x500u, io->ctx);
        } else if (ew_ok(src, 0x500u, 4u) && ew_ok(0x02009940u, 0x500u, 4u)) {
            u32 i;
            for (i = 0u; i < 0x500u; i += 4u) {
                ew_w32(ewram, 0x02009940u + i, ew_r32(ewram, src + i));
            }
        }
    }
}

/* IWRAM 0x0300593E (ROM 0x0821283E) — VBlank IRQ handler:
 * 1) Comm_VBlankKick (0x080482B6 -> MultiSio 0x08111118) via callback (left to cprep40);
 * 2) RomGbaIwramVBlankHBlankDmaArm (0x03005968);
 * 3) Increment VBlank frame counter [0x0200ACB0]++. */
void RomGbaIwramVBlankHandler(u8 *ewram, const struct RomGbaDispIoCbs *io,
                              RomGbaDispInvokeFn commVBlankKickFn, void *commCtx) {
    if (commVBlankKickFn) {
        commVBlankKickFn(0x080482B6u, commCtx);
    }
    RomGbaIwramVBlankHBlankDmaArm(ewram, io);
    if (ewram && ew_ok(0x0200ACB0u, 4u, 4u)) {
        ew_w32(ewram, 0x0200ACB0u, ew_r32(ewram, 0x0200ACB0u) + 1u);
    }
}
