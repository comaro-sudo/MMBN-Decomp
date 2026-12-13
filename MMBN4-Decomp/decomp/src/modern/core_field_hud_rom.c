#include "modern_api.h"

/*
 * core_field_hud_rom.c
 *
 * ROM-traced Battle Field Step (BN4_PANEL_FIELD_STEP), 6-channel Panel Palette
 * Animator (BN4_PANEL_ANIMATE), Emotion/Soul Face Window Stepper (BN4_FACE_STEP,
 * RS/BM version-aware), and Game Clear Save helper (SaveGameClear) from MMBN4:
 *   - 0x08009240 (sub_08009240): RomPanelFieldStep / BN4_PANEL_FIELD_STEP (3 callers)
 *   - 0x08009556 (sub_08009556): RomPanelPaletteAnimateStep / BN4_PANEL_ANIMATE (1 caller)
 *   - 0x08014B78 (sub_08014B78): RomFaceWindowStep / BN4_FACE_STEP (dispatch)
 *   - 0x08000DC2 (sub_08000DC2): RomSaveGameClear / SaveGameClear (1 caller)
 *
 * Total: 5 direct ROM callers + dispatch, 0 CPSR-flag callers.
 */

/* BG palette indices & cycle lengths for the 6 animated battle panel palettes:
 * ch 0: pal 1 (mod 10), ch 1: pal 5 (mod 10), ch 2: pal 3 (mod 6),
 * ch 3: pal 7 (mod 6),  ch 4: pal 4 (mod 10), ch 5: pal 8 (mod 10). */
static const u8 s_panel_anim_mod[6] = { 10u, 10u, 6u, 6u, 10u, 10u };

/* Read little-endian u32 flagsLast stored at cell +0x08 (rest[0..3]) */
u32 RomPanelGridGetFlagsLast(const struct RomPanelGridCell grid[40], s32 col, s32 row)
{
    const struct RomPanelGridCell *cell = RomPanelGridGetConstPtr(grid, col, row);
    if (!cell) {
        return 0u;
    }
    return ((u32)cell->rest[0]) |
           ((u32)cell->rest[1] << 8) |
           ((u32)cell->rest[2] << 16) |
           ((u32)cell->rest[3] << 24);
}

/* sub_08009240 (BN4_PANEL_FIELD_STEP):
 *   - battlePaused != 0 -> returns 0 (no-op)
 *   - timeStopped != 0  -> returns 2 (caller runs time-stop panel blink refresh 0x08009A38)
 *   - else              -> calls optional panelStepFn(col, row) for all 18 playable cells
 *                          (row 1..3, col 1..6), snapshots cracked panel (type == 3) flags
 *                          into cell+0x08 (0 for all other types), and returns 1. */
u8 RomPanelFieldStep(struct RomPanelGridCell grid[40],
                     u8 battlePaused,
                     u8 timeStopped,
                     void (*panelStepFn)(s32 col, s32 row, void *ctx),
                     void *ctx)
{
    s32 r;
    s32 c;

    if (battlePaused != 0u) {
        return 0u;
    }
    if (timeStopped != 0u) {
        return 2u;
    }
    if (!grid) {
        return 0u;
    }

    for (r = 1; r <= 3; r++) {
        for (c = 1; c <= 6; c++) {
            struct RomPanelGridCell *cell = &grid[((u32)r << 3) + (u32)c];
            u32 snap = 0u;
            if (panelStepFn) {
                panelStepFn(c, r, ctx);
            }
            if (cell->type == 3u) {
                snap = cell->flags;
            }
            cell->rest[0] = (u8)(snap & 0xFFu);
            cell->rest[1] = (u8)((snap >> 8) & 0xFFu);
            cell->rest[2] = (u8)((snap >> 16) & 0xFFu);
            cell->rest[3] = (u8)((snap >> 24) & 0xFFu);
        }
    }
    return 1u;
}

/* sub_08009556 (BN4_PANEL_ANIMATE):
 * Steps all 6 BG panel palette animation channels (delay reload = 0x0E = 14 frames).
 * Returns 6-bit mask of channels whose frame advanced and need a 32-byte palette copy. */
u8 RomPanelPaletteAnimateStep(struct RomPanelPaletteAnimState *anim)
{
    u8 dirtyMask = 0u;
    u32 ch;

    if (!anim) {
        return 0u;
    }
    for (ch = 0u; ch < 6u; ch++) {
        anim->delay[ch] = (u8)(anim->delay[ch] - 1u);
        if (anim->delay[ch] == 0u) {
            u8 nextFrame = (u8)(anim->frame[ch] + 1u);
            anim->delay[ch] = 0x0Eu;
            if (nextFrame >= s_panel_anim_mod[ch]) {
                nextFrame = 0u;
            }
            anim->frame[ch] = nextFrame;
            dirtyMask |= (u8)(1u << ch);
        }
    }
    return dirtyMask;
}

/* sub_08014B78 (BN4_FACE_STEP):
 * Steps the battle emotion/Soul face window state.
 *   - isBlueMoon: 0 = Red Sun (formTurnsIdx = overrideFace - 4),
 *                 1 = Blue Moon (formTurnsIdx = overrideFace + 2).
 *   - When overrideFace03 == 0xFF, uses live (liveFace, liveTurns) from sub_08016A20.
 *   - Handles 12-frame (0x0C) blink transition between prevFace15 and curFace14
 *     for non-Soul, non-face-3 moods.
 * Returns the resolved face index to draw this frame (0..4 MegaMan moods, >=5 Soul). */
u8 RomFaceWindowStep(struct RomFaceWindowState *fw,
                     u8 liveFace,
                     u8 liveTurns,
                     const u8 *formTurnsTable,
                     u32 formTurnsLen,
                     u8 isBlueMoon)
{
    u8 face;
    u8 turns;

    if (!fw) {
        return liveFace;
    }

    if (fw->blinkTimer17 == 0xFFu) {
        fw->blinkTimer17 = 0u;
        fw->curFace14 = liveFace;
        fw->prevFace15 = liveFace;
        fw->curTurns02 = liveTurns;
        fw->prevTurns01 = liveTurns;
        face = liveFace;
    } else {
        if (fw->overrideFace03 == 0xFFu) {
            face = liveFace;
            turns = liveTurns;
        } else {
            s32 idx = isBlueMoon ? ((s32)fw->overrideFace03 + 2) : ((s32)fw->overrideFace03 - 4);
            face = fw->overrideFace03;
            turns = (formTurnsTable && idx >= 0 && (u32)idx < formTurnsLen)
                        ? formTurnsTable[(u32)idx]
                        : 0u;
        }

        if (face != fw->curFace14 || turns != fw->curTurns02) {
            fw->prevFace15 = fw->curFace14;
            fw->prevTurns01 = fw->curTurns02;
            fw->curFace14 = face;
            fw->curTurns02 = turns;
            fw->blinkTimer17 = 0x0Cu;
        }
    }

    /* Blink between curFace14 and prevFace15 for moods 0,1,2,4 while blinkTimer17 > 0 */
    if (face < 5u && face != 3u && fw->blinkTimer17 != 0u) {
        u8 t = fw->blinkTimer17;
        fw->blinkTimer17 = (u8)(t - 1u);
        if ((t & 2u) != 0u) {
            face = fw->prevFace15;
        }
    }

    return face;
}

/* sub_08000DC2 (SaveGameClear):
 * Loads save via loadFn (0 = OK), sets event flags 0x500 (game cleared) and
 * 0x06E (NG+ ready), records clearTimeFrames into *outClearTime2C, and saves.
 * Returns 1 if cleared & saved, 0 if LoadGame failed. */
u8 RomSaveGameClear(u32 clearTimeFrames,
                    u32 (*loadFn)(void *ctx),
                    void (*setFlagFn)(u16 flag, void *ctx),
                    void (*saveFn)(void *ctx),
                    u32 *outClearTime2C,
                    void *ctx)
{
    if (!loadFn || loadFn(ctx) != 0u) {
        return 0u;
    }
    if (setFlagFn) {
        setFlagFn(0x0500u, ctx);
        setFlagFn(0x006Eu, ctx);
    }
    if (outClearTime2C) {
        *outClearTime2C = clearTimeFrames;
    }
    if (saveFn) {
        saveFn(ctx);
    }
    return 1u;
}
