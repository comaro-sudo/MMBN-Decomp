#include "core_ewram_rom.h"

/*
 * core_camera_scroll_rom.c
 *
 * ROM-traced Camera-to-BG-Scroll register writers (0x080260BC..0x08026142)
 * from MMBN4 (RS/BM) code_02.s. All 4 are pure leaves operating on EWRAM:
 *   cam    = [sl + 0x0C] (reads u16 +4 & 0xFF as x, u16 +6 & 0xFF as y)
 *   render = [sl + 0x08] (writes BG0 +0x10/+0x12, BG1 +0x14/+0x16, BG2 +0x18/+0x1A)
 *
 *   - 0x080260BC: RomCameraApplyScrollAll3 (BG0=xy, BG1=xy, BG2=xy)
 *   - 0x080260DA: RomCameraApplyScrollBg01 (BG0=xy, BG1=xy, BG2=0)
 *   - 0x080260FA: RomCameraApplyScrollBg1Only (BG0=0, BG1=xy, BG2=0)
 *   - 0x08026122: RomCameraApplyScrollBg0Only (BG0=xy, BG1=0, BG2=0)
 */

static int cam_scroll_ptrs(const u8 *ewram, u32 slAddr, u32 *outCam, u32 *outRender) {
    u32 cam, rnd;
    if (!ewram || !ew_ok(slAddr + 8u, 8u, 4u)) {
        return 0;
    }
    rnd = ew_r32(ewram, slAddr + 8u);
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam, 8u, 2u) || !ew_ok(rnd + 0x10u, 0x0Cu, 2u)) {
        return 0;
    }
    *outCam = cam;
    *outRender = rnd;
    return 1;
}

/* 0x080260BC: BG0 = (x,y), BG1 = (x,y), BG2 = (x,y) */
void RomCameraApplyScrollAll3(u8 *ewram, u32 slAddr) {
    u32 cam, rnd, x, y;
    if (!cam_scroll_ptrs(ewram, slAddr, &cam, &rnd)) {
        return;
    }
    x = ew_r16(ewram, cam + 4u) & 0xFFu;
    y = ew_r16(ewram, cam + 6u) & 0xFFu;
    ew_w16(ewram, rnd + 0x10u, x);
    ew_w16(ewram, rnd + 0x14u, x);
    ew_w16(ewram, rnd + 0x18u, x);
    ew_w16(ewram, rnd + 0x12u, y);
    ew_w16(ewram, rnd + 0x16u, y);
    ew_w16(ewram, rnd + 0x1Au, y);
}

/* 0x080260DA: BG0 = (x,y), BG1 = (x,y), BG2 = (0,0) */
void RomCameraApplyScrollBg01(u8 *ewram, u32 slAddr) {
    u32 cam, rnd, x, y;
    if (!cam_scroll_ptrs(ewram, slAddr, &cam, &rnd)) {
        return;
    }
    x = ew_r16(ewram, cam + 4u) & 0xFFu;
    y = ew_r16(ewram, cam + 6u) & 0xFFu;
    ew_w16(ewram, rnd + 0x10u, x);
    ew_w16(ewram, rnd + 0x14u, x);
    ew_w16(ewram, rnd + 0x12u, y);
    ew_w16(ewram, rnd + 0x16u, y);
    ew_w16(ewram, rnd + 0x18u, 0u);
    ew_w16(ewram, rnd + 0x1Au, 0u);
}

/* 0x080260FA: BG0 = (0,0), BG1 = (x,y), BG2 = (0,0) */
void RomCameraApplyScrollBg1Only(u8 *ewram, u32 slAddr) {
    u32 cam, rnd, x, y;
    if (!cam_scroll_ptrs(ewram, slAddr, &cam, &rnd)) {
        return;
    }
    x = ew_r16(ewram, cam + 4u) & 0xFFu;
    y = ew_r16(ewram, cam + 6u) & 0xFFu;
    ew_w16(ewram, rnd + 0x10u, 0u);
    ew_w16(ewram, rnd + 0x12u, 0u);
    ew_w16(ewram, rnd + 0x14u, x);
    ew_w16(ewram, rnd + 0x16u, y);
    ew_w16(ewram, rnd + 0x18u, 0u);
    ew_w16(ewram, rnd + 0x1Au, 0u);
}

/* 0x08026122: BG0 = (x,y), BG1 = (0,0), BG2 = (0,0) */
void RomCameraApplyScrollBg0Only(u8 *ewram, u32 slAddr) {
    u32 cam, rnd, x, y;
    if (!cam_scroll_ptrs(ewram, slAddr, &cam, &rnd)) {
        return;
    }
    x = ew_r16(ewram, cam + 4u) & 0xFFu;
    y = ew_r16(ewram, cam + 6u) & 0xFFu;
    ew_w16(ewram, rnd + 0x10u, x);
    ew_w16(ewram, rnd + 0x12u, y);
    ew_w16(ewram, rnd + 0x14u, 0u);
    ew_w16(ewram, rnd + 0x16u, 0u);
    ew_w16(ewram, rnd + 0x18u, 0u);
    ew_w16(ewram, rnd + 0x1Au, 0u);
}

/* ============================================================================
 * cprep34: Field Camera Follow, Map Bounds, Iso/Ortho Projection & BG Scroll Delta
 *   (code_02.s 0x08025D6C..0x08026096, all BM = RS + 4)
 *   cam    = [sl + 0x0C] (0x48 bytes)
 *   render = [sl + 0x08] (BG0HOFS/VOFS +0x10/+0x12, BG1HOFS/VOFS +0x14/+0x16)
 *   mapDim = 0x0200D8E0  (u8 widthTiles [0], u8 heightTiles [1]; 30x20 = 240x160 px)
 * ============================================================================ */

/* 0x08025D6C (BM 0x08025D70): returns floor(256 / step) for step > 0, else 0. */
u32 RomFieldCamDiv256ByStep(s32 step) {
    s32 rem = 256;
    u32 q = 0u;
    if (step <= 0) {
        return 0u;
    }
    while (rem >= step) {
        rem -= step;
        q++;
    }
    return q;
}

/* 0x08025D88 (BM 0x08025D8C): zeroes 0x0200A42C (u32) and 0x180 B at 0x0200AB30. */
void RomFieldCamClearAuxBuffers(u8 *ewram) {
    u32 i;
    if (!ewram || !ew_ok(0x0200A42Cu, 4u, 4u) || !ew_ok(0x0200AB30u, 0x180u, 4u)) {
        return;
    }
    ew_w32(ewram, 0x0200A42Cu, 0u);
    for (i = 0u; i < 0x180u; i += 4u) {
        ew_w32(ewram, 0x0200AB30u + i, 0u);
    }
}

/* 0x08025F50 (BM 0x08025F54): saves [cam+4/+6] -> [cam+8/+0x0A]. */
void RomFieldCamSavePrevScreenPos(u8 *ewram, u32 camAddr) {
    if (!ewram || !ew_ok(camAddr, 0x0Cu, 2u)) {
        return;
    }
    ew_w16(ewram, camAddr + 8u, ew_r16(ewram, camAddr + 4u));
    ew_w16(ewram, camAddr + 0x0Au, ew_r16(ewram, camAddr + 6u));
}

/* 0x08025F5A (BM 0x08025F5E): follow mode 0 no-op. */
void RomFieldCamFollowNoop(void) {
}

/* 0x08025F5C (BM 0x08025F60): copies target [cam->+0x10]+0/4/8 -> [cam+0x2C/30/34]. */
void RomFieldCamFollowTarget(u8 *ewram, u32 camAddr) {
    u32 target;
    if (!ewram || !ew_ok(camAddr, 0x38u, 4u)) {
        return;
    }
    target = ew_r32(ewram, camAddr + 0x10u);
    if (!ew_ok(target, 0x0Cu, 4u)) {
        return;
    }
    ew_w32(ewram, camAddr + 0x2Cu, ew_r32(ewram, target));
    ew_w32(ewram, camAddr + 0x30u, ew_r32(ewram, target + 4u));
    ew_w32(ewram, camAddr + 0x34u, ew_r32(ewram, target + 8u));
}

/* 0x08025FD4 (BM 0x08025FD8): writes target (x, y, z) to [cam+0x2C/30/34]. */
void RomFieldCamSetTargetPos(u8 *ewram, u32 slAddr, s32 x, s32 y, s32 z) {
    u32 cam;
    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u)) {
        return;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam, 0x38u, 4u)) {
        return;
    }
    ew_w32(ewram, cam + 0x2Cu, (u32)x);
    ew_w32(ewram, cam + 0x30u, (u32)y);
    ew_w32(ewram, cam + 0x34u, (u32)z);
}

/* 0x08025EC8 (BM 0x08025ECC): isometric projection of [cam+0x38/3C/40] -> [cam+4/+6]. */
void RomFieldCamProjectIso(u8 *ewram, u32 camAddr) {
    s32 nx;
    s32 ny;
    s32 z;
    s32 sx;
    s32 sy;

    if (!ewram || !ew_ok(camAddr, 0x44u, 4u)) {
        return;
    }
    nx = -(s32)ew_r32(ewram, camAddr + 0x38u);
    ny = -(s32)ew_r32(ewram, camAddr + 0x3Cu);
    z  =  (s32)ew_r32(ewram, camAddr + 0x40u);
    sx = -((nx + ny) >> 16);
    sy = -((((ny - nx) >> 1) + z) >> 16);
    ew_w16(ewram, camAddr + 4u, (u16)(s16)sx);
    ew_w16(ewram, camAddr + 6u, (u16)(s16)sy);
}

/* 0x08025EF8 (BM 0x08025EFC): ortho clamp of [cam+0x38/3C/40] against [minX..maxX] and
 * [minY..maxY], writing clamped coords and screen scroll [cam+4/+6]. */
void RomFieldCamProjectOrthoClamp(u8 *ewram, u32 camAddr) {
    s32 x, y, z;
    s32 minX, maxX, minY, maxY;
    s32 lo, hi;

    if (!ewram || !ew_ok(camAddr, 0x44u, 4u)) {
        return;
    }
    minX = (s32)ew_r32(ewram, camAddr + 0x14u);
    maxX = (s32)ew_r32(ewram, camAddr + 0x18u);
    maxY = (s32)ew_r32(ewram, camAddr + 0x1Cu);
    minY = (s32)ew_r32(ewram, camAddr + 0x20u);

    x = (s32)ew_r32(ewram, camAddr + 0x38u);
    if (x < minX) { x = minX; }
    if (x > maxX) { x = maxX; }
    ew_w32(ewram, camAddr + 0x38u, (u32)x);
    ew_w16(ewram, camAddr + 4u, (u16)(s16)(x >> 16));

    z = (s32)ew_r32(ewram, camAddr + 0x40u);
    y = (s32)ew_r32(ewram, camAddr + 0x3Cu);
    lo = minY + z;
    hi = maxY + z;
    if (y < lo) { y = lo; }
    if (y > hi) { y = hi; }
    ew_w32(ewram, camAddr + 0x3Cu, (u32)y);

    lo = minY + y;
    hi = maxY + y;
    ew_w32(ewram, camAddr + 0x28u, (u32)lo);
    ew_w32(ewram, camAddr + 0x24u, (u32)hi);
    if (z < lo) { z = lo; }
    if (z > hi) { z = hi; }
    ew_w32(ewram, camAddr + 0x40u, (u32)z);
    ew_w16(ewram, camAddr + 6u, (u16)(s16)((y - z) >> 16));
}

/* 0x08025EA0 (BM 0x08025EA4): dispatches projection by [cam+2] (mode 12 -> OrthoClamp, else Iso). */
void RomFieldCamProjectByMode(u8 *ewram, u32 camAddr) {
    u8 mode;
    if (!ewram || !ew_ok(camAddr, 0x44u, 4u)) {
        return;
    }
    mode = ew_r8(ewram, camAddr + 2u);
    if (mode == 12u) {
        RomFieldCamProjectOrthoClamp(ewram, camAddr);
    } else if (mode == 0u || mode == 4u || mode == 8u || mode == 16u) {
        RomFieldCamProjectIso(ewram, camAddr);
    }
}

/* 0x08025F6C (BM 0x08025F70): adds screen delta to BG0 (+0x10/+0x12) and mirrors to BG1 (+0x14/+0x16). */
void RomFieldCamAddDeltaBg01(u8 *ewram, u32 slAddr) {
    u32 cam, rnd;
    u16 dx, dy, nx, ny;
    if (!cam_scroll_ptrs(ewram, slAddr, &cam, &rnd) || !ew_ok(cam, 0x0Cu, 2u)) {
        return;
    }
    dx = (u16)(ew_r16(ewram, cam + 4u) - ew_r16(ewram, cam + 8u));
    dy = (u16)(ew_r16(ewram, cam + 6u) - ew_r16(ewram, cam + 0x0Au));
    nx = (u16)(ew_r16(ewram, rnd + 0x10u) + dx);
    ny = (u16)(ew_r16(ewram, rnd + 0x12u) + dy);
    ew_w16(ewram, rnd + 0x10u, nx);
    ew_w16(ewram, rnd + 0x12u, ny);
    ew_w16(ewram, rnd + 0x14u, nx);
    ew_w16(ewram, rnd + 0x16u, ny);
}

/* 0x08025F8E (BM 0x08025F92): adds screen delta to BG1 (+0x14/+0x16) only. */
void RomFieldCamAddDeltaBg1(u8 *ewram, u32 slAddr) {
    u32 cam, rnd;
    u16 dx, dy;
    if (!cam_scroll_ptrs(ewram, slAddr, &cam, &rnd) || !ew_ok(cam, 0x0Cu, 2u)) {
        return;
    }
    dx = (u16)(ew_r16(ewram, cam + 4u) - ew_r16(ewram, cam + 8u));
    dy = (u16)(ew_r16(ewram, cam + 6u) - ew_r16(ewram, cam + 0x0Au));
    ew_w16(ewram, rnd + 0x14u, (u16)(ew_r16(ewram, rnd + 0x14u) + dx));
    ew_w16(ewram, rnd + 0x16u, (u16)(ew_r16(ewram, rnd + 0x16u) + dy));
}

/* 0x08025FAC (BM 0x08025FB0): adds screen delta to BG0 (+0x10/+0x12) only. */
void RomFieldCamAddDeltaBg0(u8 *ewram, u32 slAddr) {
    u32 cam, rnd;
    u16 dx, dy;
    if (!cam_scroll_ptrs(ewram, slAddr, &cam, &rnd) || !ew_ok(cam, 0x0Cu, 2u)) {
        return;
    }
    dx = (u16)(ew_r16(ewram, cam + 4u) - ew_r16(ewram, cam + 8u));
    dy = (u16)(ew_r16(ewram, cam + 6u) - ew_r16(ewram, cam + 0x0Au));
    ew_w16(ewram, rnd + 0x10u, (u16)(ew_r16(ewram, rnd + 0x10u) + dx));
    ew_w16(ewram, rnd + 0x12u, (u16)(ew_r16(ewram, rnd + 0x12u) + dy));
}

/* 0x08026096 (BM 0x0802609A): dispatches absolute BG scroll writer by [cam+2] (dat_080260A8). */
void RomFieldCamApplyScrollByMode(u8 *ewram, u32 slAddr) {
    u32 cam;
    u8 mode;
    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u)) {
        return;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam, 4u, 1u)) {
        return;
    }
    mode = ew_r8(ewram, cam + 2u);
    if (mode == 0u || mode == 4u) {
        RomCameraApplyScrollAll3(ewram, slAddr);
    } else if (mode == 8u) {
        RomCameraApplyScrollBg01(ewram, slAddr);
    } else if (mode == 12u) {
        RomCameraApplyScrollBg1Only(ewram, slAddr);
    } else if (mode == 16u) {
        RomCameraApplyScrollBg0Only(ewram, slAddr);
    }
}

/* 0x08025E40 (BM 0x08025E44): per-frame field camera tick (follow -> shake -> project -> BG delta -> save prev). */
void RomFieldCamUpdateTick(u8 *ewram, u32 slAddr, RomFieldCamShakeFn shakeFn, void *ctx) {
    u32 cam;
    u8 follow;
    u8 mode;

    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u)) {
        return;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam, 0x48u, 4u)) {
        return;
    }
    follow = ew_r8(ewram, cam + 3u);
    if (follow == 1u) {
        RomFieldCamFollowTarget(ewram, cam);
    }
    if (shakeFn) {
        shakeFn(slAddr, ctx);
    }
    RomFieldCamProjectByMode(ewram, cam);
    mode = ew_r8(ewram, cam + 2u);
    if (mode == 0u || mode == 8u) {
        RomFieldCamAddDeltaBg01(ewram, slAddr);
    } else if (mode == 4u || mode == 12u) {
        RomFieldCamAddDeltaBg1(ewram, slAddr);
    } else if (mode == 16u) {
        RomFieldCamAddDeltaBg0(ewram, slAddr);
    }
    RomFieldCamSavePrevScreenPos(ewram, cam);
}

/* 0x08025DA8 (BM 0x08025DAC): initializes field camera bounds from 0x0200D8E0 (widthTiles-30, heightTiles-20),
 * sets initial target (x,y,z) and camMode, and runs shake -> project -> applyScroll -> savePrev.
 * 16:9 Widescreen note: 0x1E (30 tiles = 240 px) and 0x14 (20 tiles = 160 px) are the GBA viewport bounds. */
void RomFieldCamInitBoundsAndPos(u8 *ewram, u32 slAddr,
                                 s32 initX, s32 initY, s32 initZ, u8 camMode,
                                 RomFieldCamShakeFn shakeFn, void *ctx) {
    u32 cam;
    u8 savedFollow;
    u32 savedTarget;
    u32 i;
    s32 maxX, maxY;

    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u) || !ew_ok(0x0200D8E0u, 2u, 1u)) {
        return;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam, 0x48u, 4u)) {
        return;
    }
    savedFollow = ew_r8(ewram, cam + 3u);
    savedTarget = ew_r32(ewram, cam + 0x10u);
    for (i = 0u; i < 0x48u; i += 4u) {
        ew_w32(ewram, cam + i, 0u);
    }
    ew_w8(ewram, cam + 3u, savedFollow);
    ew_w32(ewram, cam + 0x10u, savedTarget);

    maxX = ((s32)ew_r8(ewram, 0x0200D8E0u) - 0x1E) * (1 << 18);
    ew_w32(ewram, cam + 0x18u, (u32)maxX);
    ew_w32(ewram, cam + 0x14u, (u32)(-maxX));

    maxY = ((s32)ew_r8(ewram, 0x0200D8E1u) - 0x14) * (1 << 18);
    ew_w32(ewram, cam + 0x1Cu, (u32)maxY);
    ew_w32(ewram, cam + 0x20u, (u32)(-maxY));

    ew_w32(ewram, cam + 0x2Cu, (u32)initX);
    ew_w32(ewram, cam + 0x30u, (u32)initY);
    ew_w32(ewram, cam + 0x34u, (u32)initZ);
    ew_w16(ewram, cam + 4u, 0u);
    ew_w16(ewram, cam + 6u, 0u);
    ew_w8(ewram, cam + 2u, camMode);

    if (shakeFn) {
        shakeFn(slAddr, ctx);
    }
    RomFieldCamProjectByMode(ewram, cam);
    RomFieldCamApplyScrollByMode(ewram, slAddr);
    RomFieldCamSavePrevScreenPos(ewram, cam);
}

/* ============================================================================
 * cprep35: Map Tile Streaming & Metatile Layer Writer (0x080261B0..0x0802656F)
 *   (code_02.s, all BM = RS + 4)
 *   mapState = 0x0200D8E0:
 *     +0x00 (u8)  widthTiles     +0x01 (u8)  heightTiles
 *     +0x04 (s16) prevTileX      +0x06 (s16) prevTileY
 *     +0x0C (u32) decompMapAddr  (header: +4=layer1Off, +8=layer2Off; default 0x02014000)
 *     +0x18 (u32) tileWriteFn    (0x0802635C / 0x0802637A / 0x0802638E)
 *     +0x20 (u32) fullRedrawFn   (0x0802650C)
 * ============================================================================ */

/* 0x080261B0 (BM 0x080261B4): sets default 32x32 map dimensions at 0x0200D8E0. */
void RomMapTileSetDefaultDims(u8 *ewram) {
    if (!ewram || !ew_ok(0x0200D8E0u, 2u, 1u)) {
        return;
    }
    ew_w8(ewram, 0x0200D8E0u, 0x20u);
    ew_w8(ewram, 0x0200D8E1u, 0x20u);
}

/* 0x08026318 (BM 0x0802631C): reads (layer1Tile, layer2Tile) at (tx, ty) from decompressed
 * map buffer [0x0200D8EC], clamping OOB coordinates to (0, 0). */
void RomMapTileReadPair(const u8 *ewram, s32 tx, s32 ty, u16 *outBg1, u16 *outBg2) {
    u32 w, h, mapBase, stride, off1, off2, addr1, addr2;
    u16 t1 = 0u, t2 = 0u;

    if (!ewram || !ew_ok(0x0200D8E0u, 0x10u, 4u)) {
        if (outBg1) { *outBg1 = 0u; }
        if (outBg2) { *outBg2 = 0u; }
        return;
    }
    w = (u32)ew_r8(ewram, 0x0200D8E0u);
    h = (u32)ew_r8(ewram, 0x0200D8E1u);
    if (tx < 0 || tx >= (s32)w || ty < 0 || ty >= (s32)h) {
        tx = 0;
        ty = 0;
    }
    mapBase = ew_r32(ewram, 0x0200D8ECu);
    if (ew_ok(mapBase, 0x0Cu, 4u)) {
        stride = w * 2u;
        off1 = ew_r32(ewram, mapBase + 4u);
        off2 = ew_r32(ewram, mapBase + 8u);
        addr1 = mapBase + off1 + (u32)tx * 2u + (u32)ty * stride;
        addr2 = mapBase + off2 + (u32)tx * 2u + (u32)ty * stride;
        if (ew_ok(addr1, 2u, 2u)) { t1 = ew_r16(ewram, addr1); }
        if (ew_ok(addr2, 2u, 2u)) { t2 = ew_r16(ewram, addr2); }
    }
    if (outBg1) { *outBg1 = t1; }
    if (outBg2) { *outBg2 = t2; }
}

/* 0x0802635C (BM 0x08026360): writes (bg1Tile, bg2Tile) to shadow tilemap layers 1 & 2. */
void RomMapTileWriteBg12(u8 *ewram, u32 slAddr, u16 bg1Tile, u16 bg2Tile, u32 col, u32 row) {
    u32 base;
    u32 off;
    if (!ewram || !ew_ok(slAddr + 0x28u, 4u, 4u)) {
        return;
    }
    base = ew_r32(ewram, slAddr + 0x28u);
    off = ((col & 0x1Fu) << 1) + ((row & 0x1Fu) << 6);
    if (ew_ok(base + 0x0800u + off, 2u, 2u)) {
        ew_w16(ewram, base + 0x0800u + off, bg1Tile);
    }
    if (ew_ok(base + 0x1000u + off, 2u, 2u)) {
        ew_w16(ewram, base + 0x1000u + off, bg2Tile);
    }
}

/* 0x0802637A (BM 0x0802637E): writes bg2Tile to shadow tilemap layer 2 only. */
void RomMapTileWriteBg2(u8 *ewram, u32 slAddr, u16 bg2Tile, u32 col, u32 row) {
    u32 base;
    u32 off;
    if (!ewram || !ew_ok(slAddr + 0x28u, 4u, 4u)) {
        return;
    }
    base = ew_r32(ewram, slAddr + 0x28u);
    off = ((col & 0x1Fu) << 1) + ((row & 0x1Fu) << 6);
    if (ew_ok(base + 0x1000u + off, 2u, 2u)) {
        ew_w16(ewram, base + 0x1000u + off, bg2Tile);
    }
}

/* 0x0802638E (BM 0x08026392): writes bg2Tile (r1) to shadow tilemap layer 1 only. */
void RomMapTileWriteBg1(u8 *ewram, u32 slAddr, u16 tile, u32 col, u32 row) {
    u32 base;
    u32 off;
    if (!ewram || !ew_ok(slAddr + 0x28u, 4u, 4u)) {
        return;
    }
    base = ew_r32(ewram, slAddr + 0x28u);
    off = ((col & 0x1Fu) << 1) + ((row & 0x1Fu) << 6);
    if (ew_ok(base + 0x0800u + off, 2u, 2u)) {
        ew_w16(ewram, base + 0x0800u + off, tile);
    }
}

static void map_tile_write_dispatch(u8 *ewram, u32 slAddr,
                                    u16 t1, u16 t2, u32 col, u32 row,
                                    RomMapTileWriteFn writeFn, void *ctx) {
    if (writeFn) {
        writeFn(ewram, slAddr, t1, t2, col & 0x1Fu, row & 0x1Fu, ctx);
    } else {
        RomMapTileWriteBg12(ewram, slAddr, t1, t2, col & 0x1Fu, row & 0x1Fu);
    }
}

/* 0x0802650C (BM 0x08026510): full 32x32 shadow tilemap redraw around camera (screenX>>3, screenY>>3). */
void RomMapTileStreamFullRedraw(u8 *ewram, u32 slAddr, RomMapTileWriteFn writeFn, void *ctx) {
    u32 cam;
    s32 baseTx, baseTy;
    s32 halfW, halfH;
    s32 iy, ix;

    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u) || !ew_ok(0x0200D8E0u, 8u, 2u)) {
        return;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam, 8u, 2u)) {
        return;
    }
    baseTx = (s32)(s16)ew_r16(ewram, cam + 4u) >> 3;
    baseTy = (s32)(s16)ew_r16(ewram, cam + 6u) >> 3;
    ew_w16(ewram, 0x0200D8E4u, (u16)(s16)baseTx);
    ew_w16(ewram, 0x0200D8E6u, (u16)(s16)baseTy);

    halfW = (s32)(ew_r8(ewram, 0x0200D8E0u) >> 1);
    halfH = (s32)(ew_r8(ewram, 0x0200D8E1u) >> 1);

    for (iy = 0; iy < 32; ++iy) {
        s32 curTy = baseTy + iy;
        for (ix = 0; ix < 32; ++ix) {
            s32 curTx = baseTx + ix;
            u16 t1, t2;
            RomMapTileReadPair(ewram, curTx - 15 + halfW, curTy - 10 + halfH, &t1, &t2);
            map_tile_write_dispatch(ewram, slAddr, t1, t2, (u32)curTx, (u32)curTy, writeFn, ctx);
        }
    }
}

/* 0x080263A2 (BM 0x080263A6): stream `delta` columns on LEFT scroll (or full redraw if delta >= 5). */
void RomMapTileStreamLeft(u8 *ewram, u32 slAddr, s32 tileX, s32 tileY, s32 delta,
                          RomMapTileWriteFn writeFn, void *ctx) {
    s32 halfW, halfH, c, r;
    if (!ewram || !ew_ok(0x0200D8E0u, 8u, 2u)) {
        return;
    }
    ew_w16(ewram, 0x0200D8E4u, (u16)(s16)tileX);
    if (delta >= 5) {
        RomMapTileStreamFullRedraw(ewram, slAddr, writeFn, ctx);
        return;
    }
    halfW = (s32)(ew_r8(ewram, 0x0200D8E0u) >> 1);
    halfH = (s32)(ew_r8(ewram, 0x0200D8E1u) >> 1);
    for (c = 0; c < delta; ++c) {
        s32 curX = tileX + c;
        for (r = 0; r < 32; ++r) {
            s32 curY = tileY + r;
            u16 t1, t2;
            RomMapTileReadPair(ewram, curX - 15 + halfW, curY - 10 + halfH, &t1, &t2);
            map_tile_write_dispatch(ewram, slAddr, t1, t2, (u32)(curX - 32), (u32)curY, writeFn, ctx);
        }
    }
}

/* 0x080263FC (BM 0x08026400): stream `delta` columns on RIGHT scroll (col + 0x1E = +30 tiles). */
void RomMapTileStreamRight(u8 *ewram, u32 slAddr, s32 tileX, s32 tileY, s32 delta,
                           RomMapTileWriteFn writeFn, void *ctx) {
    s32 halfW, halfH, c, r;
    if (!ewram || !ew_ok(0x0200D8E0u, 8u, 2u)) {
        return;
    }
    ew_w16(ewram, 0x0200D8E4u, (u16)(s16)tileX);
    if (delta >= 5) {
        RomMapTileStreamFullRedraw(ewram, slAddr, writeFn, ctx);
        return;
    }
    halfW = (s32)(ew_r8(ewram, 0x0200D8E0u) >> 1);
    halfH = (s32)(ew_r8(ewram, 0x0200D8E1u) >> 1);
    for (c = 0; c < delta; ++c) {
        s32 curX = tileX - c;
        for (r = 0; r < 32; ++r) {
            s32 curY = tileY + r;
            u16 t1, t2;
            RomMapTileReadPair(ewram, curX + 15 + halfW, curY - 10 + halfH, &t1, &t2);
            map_tile_write_dispatch(ewram, slAddr, t1, t2, (u32)(curX + 30), (u32)curY, writeFn, ctx);
        }
    }
}

/* 0x08026456 (BM 0x0802645A): stream `delta` rows on UP scroll. */
void RomMapTileStreamUp(u8 *ewram, u32 slAddr, s32 tileX, s32 tileY, s32 delta,
                        RomMapTileWriteFn writeFn, void *ctx) {
    s32 halfW, halfH, r, c;
    if (!ewram || !ew_ok(0x0200D8E0u, 8u, 2u)) {
        return;
    }
    ew_w16(ewram, 0x0200D8E6u, (u16)(s16)tileY);
    if (delta >= 5) {
        RomMapTileStreamFullRedraw(ewram, slAddr, writeFn, ctx);
        return;
    }
    halfW = (s32)(ew_r8(ewram, 0x0200D8E0u) >> 1);
    halfH = (s32)(ew_r8(ewram, 0x0200D8E1u) >> 1);
    for (r = 0; r < delta; ++r) {
        s32 curY = tileY + r;
        for (c = 0; c < 32; ++c) {
            s32 curX = tileX + c;
            u16 t1, t2;
            RomMapTileReadPair(ewram, curX - 15 + halfW, curY - 10 + halfH, &t1, &t2);
            map_tile_write_dispatch(ewram, slAddr, t1, t2, (u32)curX, (u32)(curY - 32), writeFn, ctx);
        }
    }
}

/* 0x080264B0 (BM 0x080264B4): stream `delta` rows on DOWN scroll (row + 0x14 = +20 tiles). */
void RomMapTileStreamDown(u8 *ewram, u32 slAddr, s32 tileX, s32 tileY, s32 delta,
                          RomMapTileWriteFn writeFn, void *ctx) {
    s32 halfW, halfH, r, c;
    if (!ewram || !ew_ok(0x0200D8E0u, 8u, 2u)) {
        return;
    }
    ew_w16(ewram, 0x0200D8E6u, (u16)(s16)tileY);
    if (delta >= 5) {
        RomMapTileStreamFullRedraw(ewram, slAddr, writeFn, ctx);
        return;
    }
    halfW = (s32)(ew_r8(ewram, 0x0200D8E0u) >> 1);
    halfH = (s32)(ew_r8(ewram, 0x0200D8E1u) >> 1);
    for (r = 0; r < delta; ++r) {
        s32 curY = tileY - r;
        for (c = 0; c < 32; ++c) {
            s32 curX = tileX + c;
            u16 t1, t2;
            RomMapTileReadPair(ewram, curX - 15 + halfW, curY + 10 + halfH, &t1, &t2);
            map_tile_write_dispatch(ewram, slAddr, t1, t2, (u32)curX, (u32)(curY + 20), writeFn, ctx);
        }
    }
}

/* 0x080262B4 (BM 0x080262B8): per-frame map tile streaming step comparing camera tile coords
 * against [0x0200D8E4/+6] and streaming newly exposed columns/rows. */
void RomMapTileStreamStep(u8 *ewram, u32 slAddr, RomMapTileWriteFn writeFn, void *ctx) {
    u32 cam;
    s32 tx, ty, prevX, prevY;

    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u) || !ew_ok(0x0200D8E0u, 8u, 2u)) {
        return;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam, 8u, 2u)) {
        return;
    }
    tx = (s32)(s16)ew_r16(ewram, cam + 4u) >> 3;
    ty = (s32)(s16)ew_r16(ewram, cam + 6u) >> 3;
    prevX = (s32)(s16)ew_r16(ewram, 0x0200D8E4u);
    if (tx < prevX) {
        RomMapTileStreamLeft(ewram, slAddr, tx, ty, prevX - tx, writeFn, ctx);
    } else if (tx > prevX) {
        RomMapTileStreamRight(ewram, slAddr, tx, ty, tx - prevX, writeFn, ctx);
    }
    prevY = (s32)(s16)ew_r16(ewram, 0x0200D8E6u);
    if (ty < prevY) {
        RomMapTileStreamUp(ewram, slAddr, tx, ty, prevY - ty, writeFn, ctx);
    } else if (ty > prevY) {
        RomMapTileStreamDown(ewram, slAddr, tx, ty, ty - prevY, writeFn, ctx);
    }
}

/* ============================================================================
 * cprep36: 16:9 Object, NPC & Menu-Sprite Culling (IWRAM 0x03005DC0..0x03005FD4,
 *          code_04.s 0x0805064C & 0x08053F68..0x0805417C, code_02.s 0x08026748..0x0802678A)
 *
 * Key GBA 240x160 viewport / culling constants (for Phase 4 16:9 widescreen):
 *   - 0x03005EEC (ROM 0x08212DEC): Iso projection center (+0x78 = 120, +0x52 = 82)
 *   - 0x03005F5C (ROM 0x08212E5C): Ortho projection center (+0x78 = 120, +0x50 = 80)
 *   - 0x03005DC0 (ROM 0x08212CC0): Primary object & NPC sub-OAM cull box
 *       X in [xOff - 64, xOff + 240 + 65), Y in [-32, 160 + 33)
 *       (called by all ObjectKind0..5_RenderAll & IwramSpriteCall_5DC0 0x08002D72)
 *   - 0x080540BC (BM 0x080540C8): Menu sprite sub-OAM cull box
 *       X in [-64, 240 + 65), Y in [-32, 160 + 33)
 *   - 0x0805064C (BM 0x08050658): ScriptCmd_positionTextCenter (240x160 box center)
 * ============================================================================ */

static u8 cprep36_read8(const u8 *ewram, u32 addr, RomGbaReadMem8Fn readFn, void *ctx) {
    if (readFn) {
        return readFn(addr, ctx);
    }
    if (ewram && ew_ok(addr, 1u, 1u)) {
        return ew_r8(ewram, addr);
    }
    return 0xFFu;
}

static u32 cprep36_read32(const u8 *ewram, u32 addr, RomGbaReadMem8Fn readFn, void *ctx) {
    if (readFn) {
        u32 b0 = (u32)readFn(addr + 0u, ctx);
        u32 b1 = (u32)readFn(addr + 1u, ctx);
        u32 b2 = (u32)readFn(addr + 2u, ctx);
        u32 b3 = (u32)readFn(addr + 3u, ctx);
        return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
    }
    if (ewram && ew_ok(addr, 4u, 4u)) {
        return ew_r32(ewram, addr);
    }
    return 0u;
}

static void cprep36_apply_cull_flags(u8 *ewram, u32 spriteAddr, u32 mask) {
    u8 f3 = ew_r8(ewram, spriteAddr + 3u);
    if ((f3 & 4u) == 0u) {
        u32 nonShadow = mask & ~0x80000000u;
        f3 = (u8)(f3 & ~0x08u);
        if (nonShadow != 0u) {
            f3 = (u8)(f3 | 0x08u);
        }
        f3 = (u8)(f3 & ~0x02u);
        if (mask != 0u) {
            f3 = (u8)(f3 | 0x02u);
        }
    } else {
        f3 = (u8)(f3 & ~0x0Au);
        if (mask != 0u) {
            f3 = (u8)(f3 | 0x0Au);
        }
    }
    ew_w8(ewram, spriteAddr + 3u, f3);
    ew_w32(ewram, spriteAddr + 0x28u, mask);
}

/* IWRAM 0x03005EEC (ROM 0x08212DEC, RS == BM; groundHeightFn = 0x080272FA RS / 0x080272FE BM):
 * Overworld isometric world-to-screen projection for objects & NPCs. */
void RomIwramProjectWorldIso(u8 *ewram, u32 slAddr, u32 posAddr, u32 spriteAddr,
                             RomGbaGroundHeightFn groundHeightFn, void *ctx,
                             s32 *outScreenX, s32 *outScreenY, s32 *outShadowY) {
    u32 cam;
    s32 objX, objY, objZ, shadowZ;
    s32 camX, camY, camZ;
    s32 dx, dy, sx, isoY, sortY, sy, shY;

    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u) ||
        !ew_ok(posAddr, 12u, 4u) || !ew_ok(spriteAddr, 0x10u, 2u)) {
        if (outScreenX) *outScreenX = 0;
        if (outScreenY) *outScreenY = 0;
        if (outShadowY) *outShadowY = 0;
        return;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam + 0x38u, 12u, 4u)) {
        if (outScreenX) *outScreenX = 0;
        if (outScreenY) *outScreenY = 0;
        if (outShadowY) *outShadowY = 0;
        return;
    }
    objX = (s32)ew_r32(ewram, posAddr + 0u);
    objY = (s32)ew_r32(ewram, posAddr + 4u);
    objZ = (s32)ew_r32(ewram, posAddr + 8u);
    if ((ew_r8(ewram, spriteAddr + 3u) & 4u) != 0u) {
        shadowZ = objZ;
    } else {
        s32 gh = groundHeightFn ? groundHeightFn(posAddr, ctx) : 0;
        shadowZ = (s32)((u32)gh << 16);
    }

    camX = (s32)ew_r32(ewram, cam + 0x38u);
    camY = (s32)ew_r32(ewram, cam + 0x3Cu);
    camZ = (s32)ew_r32(ewram, cam + 0x40u);

    dx = (s32)((u32)objX - (u32)camX);
    dy = (s32)((u32)objY - (u32)camY);
    sx = ((s32)((u32)dx + (u32)dy) >> 16) + 0x78; /* +120 = 240/2 */
    ew_w16(ewram, spriteAddr + 0x0Cu, (u16)(s16)sx);

    isoY = (s32)((u32)dy - (u32)dx) >> 1;
    sortY = (s32)((u32)camZ + 0x00800000u + (u32)isoY) >> 16;
    ew_w16(ewram, spriteAddr + 0x0Au, (u16)(s16)sortY);

    sy = ((s32)((u32)isoY - (u32)objZ + (u32)camZ) >> 16) + 0x52; /* +82 */
    ew_w8(ewram, spriteAddr + 0x0Eu, (u8)sy);

    shY = ((s32)((u32)isoY - (u32)shadowZ + (u32)camZ) >> 16) + 0x52; /* +82 */
    ew_w8(ewram, spriteAddr + 0x0Fu, (u8)shY);

    if (outScreenX) *outScreenX = sx;
    if (outScreenY) *outScreenY = sy;
    if (outShadowY) *outShadowY = shY;
}

/* IWRAM 0x03005F5C (ROM 0x08212E5C, RS == BM):
 * Battle orthographic world-to-screen projection (with horizontal battle flip). */
void RomIwramProjectWorldOrtho(u8 *ewram, u32 slAddr, u32 posAddr, u32 spriteAddr,
                               u8 flipFlag,
                               s32 *outScreenX, s32 *outScreenY, s32 *outShadowY) {
    u32 cam;
    s32 camX, posX, dx, sx, posY, baseY, posZ, dz, sy, shY;
    u8 f16, f13, flipBits, f3;

    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u) ||
        !ew_ok(posAddr, 12u, 2u) || !ew_ok(spriteAddr, 0x18u, 2u)) {
        if (outScreenX) *outScreenX = 0;
        if (outScreenY) *outScreenY = 0;
        if (outShadowY) *outShadowY = 0;
        return;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam + 0x38u, 0x10u, 4u)) {
        if (outScreenX) *outScreenX = 0;
        if (outScreenY) *outScreenY = 0;
        if (outShadowY) *outShadowY = 0;
        return;
    }
    posX = (s32)(s16)ew_r16(ewram, posAddr + 2u);
    camX = (s32)((u32)ew_r32(ewram, cam + 0x38u) + (u32)ew_r32(ewram, cam + 0x44u)) >> 16;
    dx = posX - camX;

    f16 = ew_r8(ewram, spriteAddr + 0x16u);
    if (flipFlag != 0u) {
        dx = -dx;
        if ((f16 & 2u) == 0u) {
            flipBits = (u8)((f16 ^ 0x10u) & 0x30u);
        } else {
            flipBits = (u8)(f16 & 0x30u);
        }
    } else {
        flipBits = (u8)(f16 & 0x30u);
    }
    f13 = ew_r8(ewram, spriteAddr + 0x13u);
    ew_w8(ewram, spriteAddr + 0x13u, (u8)((f13 & ~0x30u) | flipBits));

    sx = dx + 0x78; /* +120 = 240/2 */
    ew_w16(ewram, spriteAddr + 0x0Cu, (u16)(s16)sx);

    posY = (s32)(s16)ew_r16(ewram, posAddr + 6u);
    baseY = (posY - ((s32)ew_r32(ewram, cam + 0x3Cu) >> 16)) + 0x50; /* +80 = 160/2 */
    ew_w16(ewram, spriteAddr + 0x0Au, (u16)(s16)baseY);

    posZ = (s32)(s16)ew_r16(ewram, posAddr + 10u);
    dz = posZ - ((s32)ew_r32(ewram, cam + 0x40u) >> 16);
    sy = baseY - dz;
    ew_w8(ewram, spriteAddr + 0x0Eu, (u8)sy);
    ew_w8(ewram, spriteAddr + 0x0Fu, (u8)baseY);

    f3 = ew_r8(ewram, spriteAddr + 3u);
    if ((f3 & 0x20u) != 0u) {
        ew_w8(ewram, spriteAddr + 0x0Fu, (u8)sy);
    }
    shY = ((f3 & 0x04u) != 0u) ? sy : baseY;

    if (outScreenX) *outScreenX = sx;
    if (outScreenY) *outScreenY = sy;
    if (outShadowY) *outShadowY = shY;
}

/* IWRAM 0x03005DC0 (ROM 0x08212CC0, RS == BM; called by ObjectKind0..5_RenderAll & 0x08002D72):
 * Projects object/NPC world position to screen and computes the 32-bit sub-OAM visibility mask
 * against the GBA 240x160 viewport (0x0200A3C8 is the 0/1 mirror-flip flag; S7 cprep38). */
u32 RomIwramSpriteProjectAndCull(u8 *ewram, u32 slAddr, u32 posAddr, u32 objAddr,
                                 RomGbaGroundHeightFn groundHeightFn,
                                 RomGbaReadMem8Fn readMem8Fn, void *ctx) {
    u8 objFlags0, flipFlag, mirrorFlag, mainMode = 0u;
    u32 spriteAddr, mainPtr, mask = 0u;
    s32 sx = 0, sy = 0, shY = 0;
    s32 xMin, xMax;

    if (!ewram || !ew_ok(slAddr, 0x10u, 4u) || !ew_ok(objAddr, 4u, 1u) ||
        !ew_ok(0x0200A3C8u, 1u, 1u)) {
        return 0u;
    }
    objFlags0 = ew_r8(ewram, objAddr + 0u);
    flipFlag = ew_r8(ewram, 0x0200A3C8u);
    spriteAddr = objAddr + (u32)(ew_r8(ewram, objAddr + 2u) & 0xF0u);
    if (!ew_ok(spriteAddr, 0x2Cu, 4u)) {
        return 0u;
    }

    mainPtr = ew_r32(ewram, slAddr + 0u);
    if (ew_ok(mainPtr, 1u, 1u)) {
        mainMode = ew_r8(ewram, mainPtr + 0u);
    }
    if (mainMode == 8u) {
        RomIwramProjectWorldOrtho(ewram, slAddr, posAddr, spriteAddr, flipFlag, &sx, &sy, &shY);
    } else {
        RomIwramProjectWorldIso(ewram, slAddr, posAddr, spriteAddr, groundHeightFn, ctx, &sx, &sy, &shY);
    }

    mirrorFlag = ew_r8(ewram, 0x0200A3C8u);
    xMin = (s32)mirrorFlag - 0x40;
    xMax = (s32)mirrorFlag + 0xF0 + 0x41;

    if ((objFlags0 & 0x08u) != 0u) {
        if (sx >= xMin && sx < xMax && sy >= -0x20 && sy < (0xA0 + 0x21)) {
            mask = 1u;
        }
    } else {
        s32 curY = ((ew_r8(ewram, spriteAddr + 3u) & 1u) != 0u) ? shY : sy;
        u8 f13 = ew_r8(ewram, spriteAddr + 0x13u);
        u8 hFlip = (f13 & 0x10u) != 0u ? 1u : 0u;
        u8 vFlip = (f13 & 0x20u) != 0u ? 1u : 0u;
        u32 framePtr = ew_r32(ewram, spriteAddr + 0x20u);
        u32 frameIdx = (u32)cprep36_read8(ewram, framePtr, readMem8Fn, ctx);
        u32 hdrPtr = ew_r32(ewram, spriteAddr + 0x1Cu);
        u32 oamTblOff = cprep36_read32(ewram, hdrPtr + 0x0Cu, readMem8Fn, ctx);
        u32 base = ew_r32(ewram, spriteAddr + 0x18u) + oamTblOff;
        u32 entryOff = cprep36_read32(ewram, base + (frameIdx << 2), readMem8Fn, ctx);
        u32 p = base + entryOff;
        u32 bit = 0x80000000u;
        u32 i;

        for (i = 0u; i < 32u && bit != 0u; ++i) {
            u8 b0 = cprep36_read8(ewram, p, readMem8Fn, ctx);
            s32 dx, dy, px, py;
            if (b0 == 0xFFu) {
                break;
            }
            dx = (s32)(s8)cprep36_read8(ewram, p + 1u, readMem8Fn, ctx);
            if (hFlip) {
                dx = -dx;
            }
            px = sx + dx;
            if (px >= xMin && px < xMax) {
                dy = (s32)(s8)cprep36_read8(ewram, p + 2u, readMem8Fn, ctx);
                if (vFlip) {
                    dy = -dy;
                }
                py = curY + dy;
                if (py >= -0x20 && py < (0xA0 + 0x21)) {
                    mask |= bit;
                }
            }
            curY = sy;
            bit >>= 1;
            p += 5u;
        }
    }

    cprep36_apply_cull_flags(ewram, spriteAddr, mask);
    return mask;
}

/* 0x080540BC (BM 0x080540C8): Menu sprite sub-OAM 240x160 culling pass.
 * Tests each 5-byte sub-OAM entry against X in [-64, 240+65), Y in [-32, 160+33). */
u32 RomMenuSpriteCullSubOams(u8 *ewram, u32 spriteAddr,
                             RomGbaReadMem8Fn readMem8Fn, void *ctx) {
    s32 sx, sy;
    u8 f13, hFlip, vFlip;
    u32 framePtr, frameIdx, hdrPtr, oamTblOff, base, entryOff, p;
    u32 mask = 0u, bit = 0x80000000u, i;

    if (!ewram || !ew_ok(spriteAddr, 0x2Cu, 4u)) {
        return 0u;
    }
    sx = (s32)(s16)ew_r16(ewram, spriteAddr + 0x0Cu);
    sy = (s32)(s16)ew_r16(ewram, spriteAddr + 0x0Eu);
    f13 = ew_r8(ewram, spriteAddr + 0x13u);
    hFlip = (f13 & 0x10u) != 0u ? 1u : 0u;
    vFlip = (f13 & 0x20u) != 0u ? 1u : 0u;

    framePtr = ew_r32(ewram, spriteAddr + 0x20u);
    frameIdx = (u32)cprep36_read8(ewram, framePtr, readMem8Fn, ctx);
    hdrPtr = ew_r32(ewram, spriteAddr + 0x1Cu);
    oamTblOff = cprep36_read32(ewram, hdrPtr + 0x0Cu, readMem8Fn, ctx);
    base = ew_r32(ewram, spriteAddr + 0x18u) + oamTblOff;
    entryOff = cprep36_read32(ewram, base + (frameIdx << 2), readMem8Fn, ctx);
    p = base + entryOff;

    for (i = 0u; i < 32u && bit != 0u; ++i) {
        u8 b0 = cprep36_read8(ewram, p, readMem8Fn, ctx);
        s32 dx, dy, px, py;
        if (b0 == 0xFFu) {
            break;
        }
        dx = (s32)(s8)cprep36_read8(ewram, p + 1u, readMem8Fn, ctx);
        if (hFlip) {
            dx = -dx;
        }
        px = sx + dx;
        if (px >= -0x40 && px < (0xF0 + 0x41)) {
            dy = (s32)(s8)cprep36_read8(ewram, p + 2u, readMem8Fn, ctx);
            if (vFlip) {
                dy = -dy;
            }
            py = sy + dy;
            if (py >= -0x20 && py < (0xA0 + 0x21)) {
                mask |= bit;
            }
        }
        bit >>= 1;
        p += 5u;
    }

    cprep36_apply_cull_flags(ewram, spriteAddr, mask);
    return mask;
}

/* 0x08053F68 (BM 0x08053F74): zeroes 0x840 B at 0x02008BB0 and sets 24 slots +2=0x20, +3=idx. */
void RomMenuSpriteInitAll(u8 *ewram) {
    u32 i;
    if (!ewram || !ew_ok(0x02008BB0u, 0x840u, 4u)) {
        return;
    }
    for (i = 0u; i < 0x840u; i += 4u) {
        ew_w32(ewram, 0x02008BB0u + i, 0u);
    }
    for (i = 0u; i < 24u; ++i) {
        u32 slot = 0x02008BB0u + i * 0x58u;
        ew_w8(ewram, slot + 2u, 0x20u);
        ew_w8(ewram, slot + 3u, (u8)i);
    }
}

/* 0x08054056 (BM 0x08054062, BN4_MENU_SPRITE_SPAWN): initializes menu sprite slot. */
u32 RomMenuSpriteSpawn(u8 *ewram, u8 typeId, u8 slotIdx, u32 paramWord) {
    u32 slot = 0x02008BB0u + (u32)slotIdx * 0x58u;
    if (!ewram || slotIdx >= 24u || !ew_ok(slot, 0x0Cu, 4u)) {
        return 0u;
    }
    ew_w8(ewram, slot + 1u, typeId);
    ew_w8(ewram, slot + 0u, 9u);
    ew_w32(ewram, slot + 4u, paramWord);
    ew_w32(ewram, slot + 8u, 0u);
    return slot;
}

/* 0x08053F8C (BM 0x08053F98): spawns 4-byte 0xFF-terminated list of menu sprites (cap 64). */
void RomMenuSpriteSpawnList(u8 *ewram, u32 listAddr, RomGbaReadMem8Fn readMem8Fn, void *ctx) {
    u32 i;
    if (!ewram) {
        return;
    }
    for (i = 0u; i < 64u; ++i) {
        u8 typeId = cprep36_read8(ewram, listAddr + 0u, readMem8Fn, ctx);
        u8 slotIdx;
        u16 param;
        if (typeId == 0xFFu) {
            break;
        }
        slotIdx = cprep36_read8(ewram, listAddr + 1u, readMem8Fn, ctx);
        param = (u16)((u16)cprep36_read8(ewram, listAddr + 2u, readMem8Fn, ctx) |
                      ((u16)cprep36_read8(ewram, listAddr + 3u, readMem8Fn, ctx) << 8));
        (void)RomMenuSpriteSpawn(ewram, typeId, slotIdx, (u32)param);
        listAddr += 4u;
    }
}

/* 0x08053FA8 (BM 0x08053FB4): runs update callback for all active menu sprites (bit 0). */
void RomMenuSpriteUpdateAll(u8 *ewram, RomGbaMenuSpriteTypeCbFn typeCb, void *ctx) {
    u32 i;
    if (!ewram || !ew_ok(0x02008BB0u, 0x840u, 4u)) {
        return;
    }
    for (i = 0u; i < 24u; ++i) {
        u32 slot = 0x02008BB0u + i * 0x58u;
        if ((ew_r8(ewram, slot + 0u) & 1u) != 0u) {
            if (typeCb) {
                typeCb(ew_r8(ewram, slot + 1u), slot, ctx);
            }
        }
    }
}

/* 0x08053FE4 (BM 0x08053FF0): culls and draws all visible menu sprites (bit 1). */
void RomMenuSpriteRenderAll(u8 *ewram, RomGbaReadMem8Fn readMem8Fn,
                            RomGbaMenuSpriteDrawCbFn drawCb, void *ctx) {
    u32 i;
    if (!ewram || !ew_ok(0x02008BB0u, 0x840u, 4u)) {
        return;
    }
    for (i = 0u; i < 24u; ++i) {
        u32 slot = 0x02008BB0u + i * 0x58u;
        u8 f0 = ew_r8(ewram, slot + 0u);
        if ((f0 & 2u) != 0u) {
            (void)RomMenuSpriteCullSubOams(ewram, slot + 0x20u, readMem8Fn, ctx);
            if (drawCb) {
                drawCb(slot + 0x20u, f0, ctx);
            }
        }
    }
}

/* 0x08054070 (BM 0x0805407C): clears menu sprite active byte and frees affine slot. */
void RomMenuSpriteFree(u8 *ewram, u32 slotAddr, RomGbaMenuSpriteSlotCbFn freeAffineCb, void *ctx) {
    if (!ewram || !ew_ok(slotAddr, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, slotAddr + 0u, 0u);
    if (freeAffineCb) {
        freeAffineCb(slotAddr, ctx);
    }
}

/* 0x0805407C (BM 0x08054088): frees menu sprite by slot index 0..23. */
void RomMenuSpriteFreeByIndex(u8 *ewram, u8 slotIdx, RomGbaMenuSpriteSlotCbFn freeAffineCb, void *ctx) {
    if (slotIdx >= 24u) {
        return;
    }
    RomMenuSpriteFree(ewram, 0x02008BB0u + (u32)slotIdx * 0x58u, freeAffineCb, ctx);
}

/* 0x08054090 (BM 0x0805409C): frees all active menu sprites in 0x02008BB0. */
void RomMenuSpriteFreeAll(u8 *ewram, RomGbaMenuSpriteSlotCbFn freeAffineCb, void *ctx) {
    u32 i;
    if (!ewram || !ew_ok(0x02008BB0u, 0x840u, 4u)) {
        return;
    }
    for (i = 0u; i < 24u; ++i) {
        u32 slot = 0x02008BB0u + i * 0x58u;
        if (ew_r8(ewram, slot + 0u) != 0u) {
            RomMenuSpriteFree(ewram, slot, freeAffineCb, ctx);
        }
    }
}

/* 0x0805404A (BM 0x08054056): frees all menu sprites then re-initializes pool. */
void RomMenuSpriteResetAll(u8 *ewram, RomGbaMenuSpriteSlotCbFn freeAffineCb, void *ctx) {
    RomMenuSpriteFreeAll(ewram, freeAffineCb, ctx);
    RomMenuSpriteInitAll(ewram);
}

/* 0x080540AA (BM 0x080540B6): returns active byte of menu sprite slot index. */
u8 RomMenuSpriteIsActive(const u8 *ewram, u8 slotIdx) {
    u32 slot = 0x02008BB0u + (u32)slotIdx * 0x58u;
    if (!ewram || slotIdx >= 24u || !ew_ok(slot, 1u, 1u)) {
        return 0u;
    }
    return ew_r8(ewram, slot);
}

/* 0x0805064C (BM 0x08050658, ScriptCmd_positionTextCenter):
 * Centers dialogue text box on 240x160 GBA viewport (cols*8 wide, rows*14 tall). */
u32 RomScriptCmdPositionTextCenter(u8 *ewram, u32 textCtxAddr, u32 *ioScriptAddr,
                                   RomGbaReadMem8Fn readMem8Fn, void *ctx) {
    u32 pc, cols, rows, w, h, x0, y0;
    if (!ewram || !ioScriptAddr || !ew_ok(textCtxAddr + 0x18u, 4u, 1u)) {
        return 0u;
    }
    pc = *ioScriptAddr;
    cols = (u32)cprep36_read8(ewram, pc + 2u, readMem8Fn, ctx);
    w = cols * 8u;
    x0 = (0xF0u - w) >> 1;
    ew_w8(ewram, textCtxAddr + 0x18u, (u8)x0);
    ew_w8(ewram, textCtxAddr + 0x1Au, (u8)(x0 + w));

    rows = (u32)cprep36_read8(ewram, pc + 3u, readMem8Fn, ctx);
    h = rows * 14u;
    y0 = (0xA0u - h) >> 1;
    ew_w8(ewram, textCtxAddr + 0x19u, (u8)y0);
    ew_w8(ewram, textCtxAddr + 0x1Bu, (u8)(y0 + h));

    *ioScriptAddr = pc + 4u;
    return 1u;
}

/* 0x08026774 (BM 0x08026778): spawns one overworld NPC (ObjectKind2) and sets idx/scriptPtr. */
u32 RomNpcSpawnEntry(u8 *ewram, u8 npcIdx, u32 scriptPtr,
                     RomGbaSpawnKind2CbFn spawnKind2Cb, void *ctx) {
    u32 objAddr;
    if (!ewram || !spawnKind2Cb) {
        return 0u;
    }
    objAddr = spawnKind2Cb(0u, ctx);
    if (objAddr != 0u && ew_ok(objAddr + 0x10u, 1u, 1u) && ew_ok(objAddr + 0x60u, 4u, 4u)) {
        ew_w8(ewram, objAddr + 0x10u, npcIdx);
        ew_w32(ewram, objAddr + 0x60u, scriptPtr);
    }
    return objAddr;
}

/* 0x08026748 (BM 0x0802674C, NpcSpawnList): replaces active overworld NPCs from 0xFF-terminated
 * u32 script pointer list (cap 64). */
void RomNpcSpawnList(u8 *ewram, u32 slAddr, u32 listAddr,
                     RomGbaReadMem8Fn readMem8Fn,
                     RomGbaDeleteKindsCbFn deleteKindsCb,
                     RomGbaSpawnKind2CbFn spawnKind2Cb, void *ctx) {
    u32 ovw, i;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return;
    }
    ovw = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(ovw + 0x34u, 4u, 4u)) {
        return;
    }
    if (ew_r32(ewram, ovw + 0x34u) == listAddr) {
        return;
    }
    ew_w32(ewram, ovw + 0x34u, listAddr);
    if (deleteKindsCb) {
        deleteKindsCb(4u, ctx); /* ObjectKind2 mask */
    }
    for (i = 0u; i < 64u; ++i) {
        u32 scriptPtr = cprep36_read32(ewram, listAddr + i * 4u, readMem8Fn, ctx);
        if (scriptPtr == 0xFFu) {
            break;
        }
        (void)RomNpcSpawnEntry(ewram, (u8)i, scriptPtr, spawnKind2Cb, ctx);
    }
}

/* ============================================================================
 * cprep37: Scripted Cameras, Follow-Mode & Projection Dispatch, Direct Setters
 * ============================================================================ */

/* 0x08025FD4 (BM 0x08025FD8): sets camera target world position [cam+0x2C/+0x30/+0x34] directly. */
void RomGbaCameraSetPos(u8 *ewram, u32 slAddr, s32 x, s32 y, s32 z) {
    u32 cam;
    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u)) {
        return;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam + 0x2Cu, 12u, 4u)) {
        return;
    }
    ew_w32(ewram, cam + 0x2Cu, (u32)x);
    ew_w32(ewram, cam + 0x30u, (u32)y);
    ew_w32(ewram, cam + 0x34u, (u32)z);
}

/* 0x08025E40 follow-mode dispatch (dat_08025E80: mode 0 = FieldCamFollowNoop 0x08025F5A,
 * mode 1 = FieldCamFollowTarget 0x08025F5C). Returns 1 if mode 1 ran, 0 otherwise. */
u32 RomGbaCameraFollowDispatch(u8 *ewram, u32 slAddr) {
    u32 cam;
    u8 mode;
    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u)) {
        return 0u;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam, 0x38u, 4u)) {
        return 0u;
    }
    mode = ew_r8(ewram, cam + 3u);
    if (mode == 1u) {
        RomFieldCamFollowTarget(ewram, cam);
        return 1u;
    }
    return 0u;
}

/* 0x08025EA0 (BM 0x08025EA4): dispatches dat_08025EB4 by [cam+2] (mode 3 -> Ortho+Clamp 0x08025EF8,
 * modes 0/1/2/4 -> Iso 0x08025EC8). Returns 1 if Ortho+Clamp ran, 0 if Iso ran. */
u32 RomGbaCameraProjectAndClampDispatch(u8 *ewram, u32 slAddr) {
    u32 cam;
    u8 projMode;
    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u)) {
        return 0u;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam, 0x44u, 4u)) {
        return 0u;
    }
    projMode = ew_r8(ewram, cam + 2u);
    if (projMode == 0x0Cu) { /* byte index 3 * 4 = 0x0C in dat_08025EB4 */
        RomFieldCamProjectOrthoClamp(ewram, cam);
        return 1u;
    }
    if ((projMode & 3u) == 0u && (projMode >> 2) < 5u) {
        RomFieldCamProjectIso(ewram, cam);
    }
    return 0u;
}
