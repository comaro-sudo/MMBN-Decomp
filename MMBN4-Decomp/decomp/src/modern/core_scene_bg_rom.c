/*
 * core_scene_bg_rom.c — ROM-traced per-scene BG layer & DISPCNT setup (cprep45).
 *
 * Covers SetBgPreset (0x08001BE8), SetMapBgPreset (0x08001CB4), and the BG/DISPCNT
 * shadow writers for Overworld/Continue, Battle/MapLeave, PET/Submenu, Boot/Capcom,
 * Tournament Bracket, and Title Screen.
 * All functions are EWRAM-only ROM-traced C writing [sl+8] (0x0200B150) and [sl+0x20] (0x0200A220).
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

static const u16 kBgPresets[22][4] = {
    { 0x0000u, 0x0000u, 0x0000u, 0x0000u }, /* 0 */
    { 0x3C08u, 0x0000u, 0x0000u, 0x0000u }, /* 1 */
    { 0x3C08u, 0x3D01u, 0x0000u, 0x0000u }, /* 2 */
    { 0x3C08u, 0x0000u, 0x0000u, 0x0000u }, /* 3 */
    { 0x3C08u, 0x3D03u, 0x3E02u, 0x3F05u }, /* 4 */
    { 0x3C08u, 0x3D03u, 0x3E06u, 0x3F09u }, /* 5 */
    { 0x3C08u, 0x3D83u, 0x3E82u, 0x3F8Du }, /* 6 */
    { 0x3C08u, 0x3D0Bu, 0x3E82u, 0x3F8Du }, /* 7 */
    { 0x3C08u, 0x3D83u, 0x3E83u, 0x3F0Au }, /* 8 */
    { 0x3C08u, 0x3D83u, 0x3E82u, 0x3F0Bu }, /* 9 */
    { 0x3C08u, 0x3D03u, 0x3E02u, 0x3F09u }, /* 10 */
    { 0x3C08u, 0x3D03u, 0x3E06u, 0x0000u }, /* 11: PET Main */
    { 0x3C08u, 0x3D83u, 0x3E02u, 0x3F81u }, /* 12: Intro/Mode0 */
    { 0x3C08u, 0x3D03u, 0x5E02u, 0x3F81u }, /* 13: Continue/Overworld init */
    { 0x3C08u, 0x3D03u, 0x3E02u, 0x3F85u }, /* 14 */
    { 0x3C08u, 0x3D03u, 0x3E87u, 0x3F8Bu }, /* 15: Jack-In */
    { 0x3C08u, 0x3D03u, 0x3E02u, 0x3F05u }, /* 16: Boot/Capcom */
    { 0x3C08u, 0x3D03u, 0x3E02u, 0x3F05u }, /* 17: Title Screen */
    { 0x3C08u, 0x3D03u, 0x3E02u, 0x3F09u }, /* 18: PET Submenus */
    { 0x3C08u, 0x3D0Bu, 0x3E0Au, 0x3F09u }, /* 19: Battle / Map Leave */
    { 0x3C08u, 0x3D83u, 0x3E82u, 0x3F8Du }, /* 20: Battle Return */
    { 0x0000u, 0x0000u, 0x5D81u, 0x5D80u }  /* 21: Affine Mode 2 */
};

static u32 scene_disp_shadow(const u8 *ewram, u32 slAddr) {
    if (!ewram || !ew_ok(slAddr + 8u, 4u, 4u)) return 0u;
    return ew_r32(ewram, slAddr + 8u);
}

/* RS/BM 0x08001BE8 — SetBgPreset: writes BG0CNT..BG3CNT at [sl+8]+4..+0xB from gBgPresets (0x08001C04). */
void RomGbaSetBgPreset(u8 *ewram, u32 slAddr, u32 presetId) {
    u32 disp = scene_disp_shadow(ewram, slAddr);
    if (disp == 0u || !ew_ok(disp + 4u, 8u, 2u) || presetId >= 22u) return;
    ew_w16(ewram, disp + 4u, kBgPresets[presetId][0]);
    ew_w16(ewram, disp + 6u, kBgPresets[presetId][1]);
    ew_w16(ewram, disp + 8u, kBgPresets[presetId][2]);
    ew_w16(ewram, disp + 10u, kBgPresets[presetId][3]);
}

/* RS/BM 0x08001CB4 — SetMapBgPreset: looks up preset byte from ROM table and calls SetBgPreset. */
u8 RomGbaSetMapBgPreset(u8 *ewram, u32 slAddr, u8 group, u8 map,
                        const u8 *rom, u32 romSize) {
    u32 tblBase, rowPtr, off;
    u8 preset = 0u;
    if (!rom) return 0u;
    if (group < 0x80u) {
        tblBase = 0x029230u + ((u32)group << 2);
    } else {
        tblBase = 0x029248u + ((u32)(group - 0x80u) << 2);
    }
    if (tblBase + 4u > romSize) return 0u;
    rowPtr = (u32)rom[tblBase] | ((u32)rom[tblBase + 1u] << 8) |
             ((u32)rom[tblBase + 2u] << 16) | ((u32)rom[tblBase + 3u] << 24);
    if (rowPtr < 0x08000000u) return 0u;
    off = (rowPtr - 0x08000000u) + (u32)map;
    if (off >= romSize) return 0u;
    preset = rom[off];
    RomGbaSetBgPreset(ewram, slAddr, preset);
    return preset;
}

/* RS/BM 0x08005040 (BN4_MAP_LEAVE BG/DISPCNT setup): preset 0x13 (Battle), DISPCNT = 0x0040. */
void RomGbaSceneSetupMapLeaveBg(u8 *ewram, u32 slAddr) {
    u32 disp = scene_disp_shadow(ewram, slAddr);
    RomGbaSetBgPreset(ewram, slAddr, 0x13u);
    if (disp != 0u && ew_ok(disp, 2u, 2u)) ew_w16(ewram, disp, 0x0040u);
}

/* RS/BM 0x08004F34 (Battle return BG setup): preset 0x14. */
void RomGbaSceneSetupBattleReturnBg(u8 *ewram, u32 slAddr) {
    RomGbaSetBgPreset(ewram, slAddr, 0x14u);
}

/* RS 0x0802535C / BM 0x08025360 (Overworld/Continue BG setup): preset 0x0D, DISPCNT = 0x1140, scroll=0. */
void RomGbaSceneSetupContinueBg(u8 *ewram, u32 slAddr) {
    u32 disp = scene_disp_shadow(ewram, slAddr);
    u32 off;
    RomGbaSetBgPreset(ewram, slAddr, 0x0Du);
    if (disp == 0u || !ew_ok(disp, 0x1Cu, 2u)) return;
    ew_w16(ewram, disp, 0x1140u);
    for (off = 0x0Cu; off <= 0x1Au; off += 2u) ew_w16(ewram, disp + off, 0u);
}

/* RS 0x0802996C / BM 0x08029970 (PET Main BG setup): preset 0x0B. */
void RomGbaSceneSetupPetMainBg(u8 *ewram, u32 slAddr) {
    RomGbaSetBgPreset(ewram, slAddr, 0x0Bu);
}

/* RS 0x0802E2F8..0x0804C2FC (PET Submenus shared BG setup): preset 0x12. */
void RomGbaSceneSetupPetSubmenuBg(u8 *ewram, u32 slAddr) {
    RomGbaSetBgPreset(ewram, slAddr, 0x12u);
}

/* RS 0x0802D7B0 / BM 0x0802D7B4 (Boot/Capcom BG setup): preset 0x10, DISPCNT 0x0040/0x00C0, HOFS=-0x40. */
void RomGbaSceneSetupBootBg(u8 *ewram, u32 slAddr, u8 forcedBlankFlag) {
    u32 disp = scene_disp_shadow(ewram, slAddr);
    RomGbaSetBgPreset(ewram, slAddr, 0x10u);
    if (disp == 0u || !ew_ok(disp, 0x1Cu, 2u)) return;
    ew_w16(ewram, disp, (forcedBlankFlag != 0u) ? 0x00C0u : 0x0040u);
    ew_w16(ewram, disp + 0x0Eu, 0u);
    ew_w16(ewram, disp + 0x12u, 0u);
    ew_w16(ewram, disp + 0x16u, 0u);
    ew_w16(ewram, disp + 0x1Au, 0u);
    ew_w16(ewram, disp + 0x0Cu, (u16)(0u - 0x40u));
    ew_w16(ewram, disp + 0x10u, (u16)(0u - 0x40u));
    ew_w16(ewram, disp + 0x14u, (u16)(0u - 0x40u));
    ew_w16(ewram, disp + 0x18u, (u16)(0u - 0x40u));
}

/* RS 0x0804395C / BM 0x08043964 (Tournament Bracket BG/blend setup): DISPCNT = 0x1F40, scroll=0, blend 0x0244/0x0010. */
void RomGbaSceneSetupBracketBg(u8 *ewram, u32 slAddr) {
    u32 disp = scene_disp_shadow(ewram, slAddr);
    u32 blend;
    u32 off;
    if (disp != 0u && ew_ok(disp, 0x1Cu, 2u)) {
        ew_w16(ewram, disp, 0x1F40u);
        for (off = 0x0Cu; off <= 0x1Au; off += 2u) ew_w16(ewram, disp + off, 0u);
    }
    if (ewram && ew_ok(slAddr + 0x20u, 4u, 4u)) {
        blend = ew_r32(ewram, slAddr + 0x20u);
        if (blend != 0u && ew_ok(blend, 4u, 1u)) {
            ew_w8(ewram, blend + 0u, 0x44u);
            ew_w8(ewram, blend + 1u, 0x02u);
            ew_w8(ewram, blend + 2u, 0x10u);
            ew_w8(ewram, blend + 3u, 0x00u);
        }
    }
}

/* RS 0x08048B18 / BM 0x08048B20 (Title Screen BG setup): preset 0x11, DISPCNT = 0x1F40, BG1..3 scroll=0. */
void RomGbaSceneSetupTitleBg(u8 *ewram, u32 slAddr) {
    u32 disp = scene_disp_shadow(ewram, slAddr);
    u32 off;
    RomGbaSetBgPreset(ewram, slAddr, 0x11u);
    if (disp == 0u || !ew_ok(disp, 0x1Cu, 2u)) return;
    ew_w16(ewram, disp, 0x1F40u);
    for (off = 0x10u; off <= 0x1Au; off += 2u) ew_w16(ewram, disp + off, 0u);
}
