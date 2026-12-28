/*
 * core_scene_depth_rom.c — Per-scene 3DS stereo depth classification (cprep47).
 *
 * Reads ONLY EWRAM:
 *   - 0x0200A7E0 ([[sl+0]]): MainSubsystem byte (jump-table byte offset: 0x00, 0x04, ...)
 *   - 0x0200B150 ([sl+8]+0): REG_DISPCNT shadow
 *   - 0x0200B154..0x0200B15B ([sl+8]+4..+0xB): REG_BG0CNT..BG3CNT shadows
 *
 * SetBgPreset (0x08001BE8) does NOT store the preset id in EWRAM, so runtime scene
 * detection uses MainSubsystem + BG0..3CNT (bits 0-1 = GBA priority, 0=front, 3=back).
 * Unknown combinations safely default to all layers on the screen plane (depth = 0).
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

static void depth_set_flat(struct RomGbaSceneDepth *out, u8 sceneId) {
    u32 i;
    out->sceneId = sceneId;
    out->flags = 0u;
    for (i = 0u; i < 4u; i++) {
        out->bgRole[i] = ROM_DEPTH_ROLE_HUD;
        out->bgDepth[i] = 0u;
        out->objDepth[i] = 0u;
    }
}

/* EWRAM-only scene & layer depth classifier for the New 3DS stereo 3D renderer.
 * Reads 0x0200A7E0 (MainSubsystem) and 0x0200B150..0x0200B15B (DISPCNT + BG0..3CNT). */
u8 RomGbaSceneDepthClassify(const u8 *ewram, struct RomGbaSceneDepth *out) {
    u8 subByte;
    u16 dispcnt;
    u16 bgCnt[4];
    u8 bgPrio[4];
    u8 bgEn[4];
    u32 i;

    if (!out) return ROM_SCENE_UNKNOWN;
    depth_set_flat(out, ROM_SCENE_UNKNOWN);
    if (!ewram) return ROM_SCENE_UNKNOWN;

    subByte = ew_r8(ewram, 0x0200A7E0u);
    dispcnt = ew_r16(ewram, 0x0200B150u);
    for (i = 0u; i < 4u; i++) {
        bgCnt[i] = ew_r16(ewram, 0x0200B154u + (i << 1));
        bgPrio[i] = (u8)(bgCnt[i] & 3u);
        bgEn[i] = (u8)((dispcnt >> (8u + i)) & 1u);
    }

    /* Validate that BG0..3CNT aren't all zero (uninitialized / blank). */
    if ((bgCnt[0] | bgCnt[1] | bgCnt[2] | bgCnt[3]) == 0u) {
        return ROM_SCENE_UNKNOWN;
    }

    switch (subByte) {
    case 0x04u: /* MainSub 1 (0x08004B90): Overworld (Real & Cyber), presets 4-10 & 20.
                 * Keyed by layer role (verified on live frames in cprep47b):
                 *   BG0 (P0): text box / HUD (depth 0)
                 *   BG1 (P3): map floor & walls (MID_FLOOR, depth 3)
                 *   BG2 (P2): foreground parts in front of Lan (FG_OVERLAY, depth 1)
                 *   BG3: off on Real World (e.g. Lan's room DISPCNT 0x1740); when enabled,
                 *        classified by priority (P0 HUD 0, P1 FG 1, P2 MID 2, P3 BACKDROP 4). */
        out->sceneId = ROM_SCENE_OVERWORLD;
        out->flags = 1u; /* stereo enabled */
        for (i = 0u; i < 4u; i++) {
            if (bgEn[i] == 0u || bgCnt[i] == 0u) {
                out->bgRole[i] = ROM_DEPTH_ROLE_OFF;
                out->bgDepth[i] = 0u;
            } else if (i == 0u || bgPrio[i] == 0u) {
                out->bgRole[i] = ROM_DEPTH_ROLE_HUD;
                out->bgDepth[i] = 0u;
            } else if (i == 1u) {
                out->bgRole[i] = ROM_DEPTH_ROLE_MID_FLOOR;
                out->bgDepth[i] = 3u;
            } else if (i == 2u) {
                out->bgRole[i] = ROM_DEPTH_ROLE_FG_OVERLAY;
                out->bgDepth[i] = 1u;
            } else if (bgPrio[i] == 1u) {
                out->bgRole[i] = ROM_DEPTH_ROLE_FG_OVERLAY;
                out->bgDepth[i] = 1u;
            } else if (bgPrio[i] == 2u) {
                out->bgRole[i] = ROM_DEPTH_ROLE_MID_FLOOR;
                out->bgDepth[i] = 2u;
            } else {
                out->bgRole[i] = ROM_DEPTH_ROLE_BACKDROP;
                out->bgDepth[i] = 4u;
            }
        }
        out->objDepth[0] = 0u; /* HUD / speech icons */
        out->objDepth[1] = 1u; /* Front-plane world sprites */
        out->objDepth[2] = 2u; /* Lan / NPCs (BN4_SPRITE_LOAD default prio 2): between BG2 (1) & BG1 (3) */
        out->objDepth[3] = 2u; /* Behind-BG2 world sprites (prio 3): still in front of BG1 floor (3) */
        return out->sceneId;

    case 0x08u: /* MainSub 2 (0x08006B14): Battle (dat_08006AD4: 1C08 1D03 1E02 1F00/1F08, DISPCNT 7F60;
                 * transition preset 0x13: 3C08 3D0B 3E0A 3F09).
                 *   BG0 (P0): enemy names / HUD (depth 0)
                 *   BG1 (P3): scrolling space/cyber backdrop (BACKDROP, depth 4)
                 *   BG2 (P2): battlefield panels (MID_FLOOR, depth 3)
                 *   BG3 (P0): Custom Screen (HUD, depth 0); P1 on preset 0x13 -> FG_OVERLAY (1) */
        out->sceneId = ROM_SCENE_BATTLE;
        out->flags = 1u;
        for (i = 0u; i < 4u; i++) {
            if (bgCnt[i] == 0u) {
                out->bgRole[i] = ROM_DEPTH_ROLE_OFF;
                out->bgDepth[i] = 0u;
            } else if (bgPrio[i] == 0u) {
                out->bgRole[i] = ROM_DEPTH_ROLE_HUD;       /* BG0 enemy names / BG3 Custom Screen */
                out->bgDepth[i] = 0u;
            } else if (i == 2u || bgPrio[i] == 2u) {
                out->bgRole[i] = ROM_DEPTH_ROLE_MID_FLOOR; /* BG2 battlefield panels */
                out->bgDepth[i] = 3u;
            } else if (bgPrio[i] == 1u) {
                out->bgRole[i] = ROM_DEPTH_ROLE_FG_OVERLAY;/* Transition / front overlay (preset 0x13 BG3) */
                out->bgDepth[i] = 1u;
            } else {
                out->bgRole[i] = ROM_DEPTH_ROLE_BACKDROP;  /* BG1 scrolling battle backdrop */
                out->bgDepth[i] = 4u;
            }
        }
        out->objDepth[0] = 0u; /* Battle HUD / Custom icons */
        out->objDepth[1] = 1u; /* Front-plane overlays / HP numbers */
        out->objDepth[2] = 2u; /* Battle actors & attacks (BN4_SPRITE_LOAD default prio 2): in front of panels (3) */
        out->objDepth[3] = 3u; /* Ground/panel-flush effects: on panels (3), in front of backdrop (4) */
        return out->sceneId;

    case 0x0Cu: /* MainSub 3 (0x0802989C): PET Main Menu, preset 0x0B (BG3 off) */
        out->sceneId = ROM_SCENE_PET_MAIN;
        out->flags = 1u;
        out->bgRole[0] = ROM_DEPTH_ROLE_HUD;       out->bgDepth[0] = 0u;
        out->bgRole[1] = ROM_DEPTH_ROLE_BACKDROP;  out->bgDepth[1] = 2u;
        out->bgRole[2] = ROM_DEPTH_ROLE_MID_FLOOR; out->bgDepth[2] = 1u;
        out->bgRole[3] = ROM_DEPTH_ROLE_OFF;       out->bgDepth[3] = 0u;
        out->objDepth[0] = 0u; out->objDepth[1] = 0u; out->objDepth[2] = 1u; out->objDepth[3] = 2u;
        return out->sceneId;

    case 0x10u: /* MainSub 4 (0x0802D0A2): Jack-In, preset 0x0F (BG0=P0, BG1/2/3=P3) */
        out->sceneId = ROM_SCENE_JACK_IN;
        out->flags = 1u;
        out->bgRole[0] = ROM_DEPTH_ROLE_HUD;        out->bgDepth[0] = 0u;
        out->bgRole[1] = ROM_DEPTH_ROLE_FG_OVERLAY; out->bgDepth[1] = 1u;
        out->bgRole[2] = ROM_DEPTH_ROLE_MID_FLOOR;  out->bgDepth[2] = 2u;
        out->bgRole[3] = ROM_DEPTH_ROLE_BACKDROP;   out->bgDepth[3] = 4u;
        out->objDepth[0] = 0u; out->objDepth[1] = 1u; out->objDepth[2] = 2u; out->objDepth[3] = 3u;
        return out->sceneId;

    case 0x00u: /* MainSub 0 (0x08025324): Continue / Intro, presets 0x0C/0x0D */
        out->sceneId = ROM_SCENE_CONTINUE;
        out->flags = 1u;
        out->bgRole[0] = ROM_DEPTH_ROLE_HUD;        out->bgDepth[0] = 0u;
        out->bgRole[1] = ROM_DEPTH_ROLE_BACKDROP;   out->bgDepth[1] = 3u;
        out->bgRole[2] = ROM_DEPTH_ROLE_MID_FLOOR;  out->bgDepth[2] = 2u;
        out->bgRole[3] = ROM_DEPTH_ROLE_FG_OVERLAY; out->bgDepth[3] = 1u;
        out->objDepth[0] = 0u; out->objDepth[1] = 1u; out->objDepth[2] = 2u; out->objDepth[3] = 3u;
        return out->sceneId;

    case 0x14u: /* MainSub 5 (0x0802D782): Boot / Capcom logo, preset 0x10 */
        depth_set_flat(out, ROM_SCENE_BOOT);
        return out->sceneId;

    case 0x18u: /* MainSub 6 (0x08048AF0): Title Screen, preset 0x11 (BG1 = HBlank wave sky) */
        out->sceneId = ROM_SCENE_TITLE;
        out->flags = 1u;
        out->bgRole[0] = ROM_DEPTH_ROLE_HUD;        out->bgDepth[0] = 0u;
        out->bgRole[1] = ROM_DEPTH_ROLE_BACKDROP;   out->bgDepth[1] = 4u;
        out->bgRole[2] = ROM_DEPTH_ROLE_MID_FLOOR;  out->bgDepth[2] = 2u;
        out->bgRole[3] = ROM_DEPTH_ROLE_FG_OVERLAY; out->bgDepth[3] = 1u;
        out->objDepth[0] = 0u; out->objDepth[1] = 1u; out->objDepth[2] = 2u; out->objDepth[3] = 3u;
        return out->sceneId;

    case 0x1Cu: /* MainSub 7 (0x0802DFBC): PET Submenus, preset 0x12 */
    case 0x20u: /* MainSub 8 (0x08043330): Shop / Trader */
        out->sceneId = ROM_SCENE_PET_SUBMENU;
        out->flags = 1u;
        out->bgRole[0] = ROM_DEPTH_ROLE_HUD;        out->bgDepth[0] = 0u;
        out->bgRole[1] = ROM_DEPTH_ROLE_BACKDROP;   out->bgDepth[1] = 3u;
        out->bgRole[2] = ROM_DEPTH_ROLE_MID_FLOOR;  out->bgDepth[2] = 1u;
        out->bgRole[3] = ROM_DEPTH_ROLE_FG_OVERLAY; out->bgDepth[3] = 0u;
        out->objDepth[0] = 0u; out->objDepth[1] = 0u; out->objDepth[2] = 1u; out->objDepth[3] = 2u;
        return out->sceneId;

    case 0x24u: /* MainSub 9 (0x0804395C): Tournament Bracket */
        out->sceneId = ROM_SCENE_BRACKET;
        out->flags = 1u;
        out->bgRole[0] = ROM_DEPTH_ROLE_HUD;        out->bgDepth[0] = 0u;
        out->bgRole[1] = ROM_DEPTH_ROLE_BACKDROP;   out->bgDepth[1] = 3u;
        out->bgRole[2] = ROM_DEPTH_ROLE_MID_FLOOR;  out->bgDepth[2] = 2u;
        out->bgRole[3] = ROM_DEPTH_ROLE_FG_OVERLAY; out->bgDepth[3] = 1u;
        out->objDepth[0] = 0u; out->objDepth[1] = 1u; out->objDepth[2] = 2u; out->objDepth[3] = 3u;
        return out->sceneId;

    default:
        /* Safe default: all layers on the screen plane (depth = 0). */
        depth_set_flat(out, ROM_SCENE_UNKNOWN);
        return ROM_SCENE_UNKNOWN;
    }
}
