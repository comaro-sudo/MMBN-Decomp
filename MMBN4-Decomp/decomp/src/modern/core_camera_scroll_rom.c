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
