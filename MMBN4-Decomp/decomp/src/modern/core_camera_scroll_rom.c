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
