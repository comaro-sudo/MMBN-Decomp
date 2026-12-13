#include "modern_api.h"

/*
 * core_obj_hud_rom.c
 *
 * ROM-traced Panel Reservation (BN4_RESERVE_PANEL / unreserve / query),
 * Battle Object Sprite Step gates (T1 & T3), HP Gauge low-HP beep & smooth
 * roll (BN4_HP_LOW_STEP), and Emotion/Soul Face getter (BN4_FACE_GET, RS/BM)
 * from MMBN4:
 *   - 0x080143A8 (sub_080143A8): RomPanelReserve / BN4_RESERVE_PANEL (145 callers; 1 CPSR Z-flag)
 *   - 0x080143CA (sub_080143CA): RomPanelUnreserve (169 callers)
 *   - 0x080143EE (sub_080143EE): RomPanelGetReserver (0 direct bl)
 *   - 0x080143FC (sub_080143FC): RomObjSpriteStepT1 (177 callers)
 *   - 0x08014446 (sub_08014446): RomObjSpriteStepT3 / BN4_T3_SPRITE_STEP (50 callers)
 *   - 0x0801472C (sub_0801472C): RomHudHpGaugeStep / BN4_HP_LOW_STEP (dispatch)
 *   - 0x08016A20 (sub_08016A20): RomHudFaceGet / BN4_FACE_GET (2 callers)
 *
 * Total: 543 ROM callers (1 CPSR Z-flag caller on sub_080143A8).
 */

/* dat_08016A70: emotion index (0..5) -> HUD face index */
static const u8 s_emotion_to_face[6] = { 0u, 2u, 3u, 1u, 5u, 4u };

/* sub_080143A8 (BN4_RESERVE_PANEL):
 * Reserves panel (col, row) for actorToken (nonzero) if currently unreserved,
 * setting panel flag 0x80. Returns 1 on success (Z=0), 0 on failure (Z=1). */
u32 RomPanelReserve(struct RomPanelGridCell grid[40],
                    void *panelReservers[40],
                    s32 col,
                    s32 row,
                    void *actorToken)
{
    struct RomPanelGridCell *cell = RomPanelGridGetPtr(grid, col, row);
    u32 idx;

    if (!cell || !panelReservers || !actorToken) {
        return 0u;
    }
    idx = ((u32)row << 3) + (u32)col;
    if (panelReservers[idx] != 0) {
        return 0u;
    }
    panelReservers[idx] = actorToken;
    cell->flags |= 0x80u;
    return 1u;
}

/* sub_080143CA: unreserve panel (col, row) if reserved by actorToken; clears flag 0x80 */
u32 RomPanelUnreserve(struct RomPanelGridCell grid[40],
                      void *panelReservers[40],
                      s32 col,
                      s32 row,
                      const void *actorToken)
{
    struct RomPanelGridCell *cell = RomPanelGridGetPtr(grid, col, row);
    u32 idx;

    if (!cell || !panelReservers) {
        return 0u;
    }
    idx = ((u32)row << 3) + (u32)col;
    if (panelReservers[idx] != actorToken) {
        return 0u;
    }
    panelReservers[idx] = 0;
    cell->flags &= ~0x80u;
    return 1u;
}

/* sub_080143EE: return current reserver token at (col, row), or NULL if OOB/unreserved */
void *RomPanelGetReserver(const struct RomPanelGridCell grid[40],
                          void *const panelReservers[40],
                          s32 col,
                          s32 row)
{
    if (!RomPanelGridGetConstPtr(grid, col, row) || !panelReservers) {
        return 0;
    }
    return panelReservers[((u32)row << 3) + (u32)col];
}

/* sub_080143FC (T1 sprite step):
 * Returns action bitmask: 0 = skipped, 1 = update only, 3 = setAnim + update. */
u8 RomObjSpriteStepT1(u8 battlePaused,
                      u8 timeStopped,
                      u8 objFlags00,
                      u8 hasCollData,
                      u8 frozen18,
                      u8 animReq10,
                      u8 *ioAnimCur11)
{
    if (battlePaused != 0u) {
        return 0u;
    }
    if ((objFlags00 & 0x01u) == 0u || (objFlags00 & 0x08u) != 0u) {
        return 0u;
    }
    if ((objFlags00 & 0x10u) == 0u && timeStopped != 0u) {
        return 0u;
    }
    if (hasCollData != 0u && frozen18 != 0u) {
        return 0u;
    }
    if (ioAnimCur11 && animReq10 != *ioAnimCur11) {
        *ioAnimCur11 = animReq10;
        return 3u; /* setAnim + update on same frame */
    }
    return 1u; /* update only */
}

/* sub_08014446 (BN4_T3_SPRITE_STEP):
 * Returns action bitmask: 0 = skipped, 1 = update only, 2 = setAnim ONLY (no update this frame). */
u8 RomObjSpriteStepT3(u8 battlePaused,
                      u8 objFlags00,
                      u8 animReq10,
                      u8 *ioAnimCur11)
{
    if (battlePaused != 0u) {
        return 0u;
    }
    if ((objFlags00 & 0x01u) == 0u || (objFlags00 & 0x08u) != 0u) {
        return 0u;
    }
    if (ioAnimCur11 && animReq10 != *ioAnimCur11) {
        *ioAnimCur11 = animReq10;
        return 2u; /* setAnim only (ROM pops before BN4_SPRITE_UPDATE) */
    }
    return 1u; /* update only */
}

/* sub_0801472C (BN4_HP_LOW_STEP):
 * Steps low-HP warning beep timer (45 frames -> SFX 0x82) and smooth HP display roll.
 * Returns 1 if low-HP beep SFX (0x82) should play this frame, else 0. */
u8 RomHudHpGaugeStep(struct RomHudHpGaugeState *hud,
                     u16 curHp,
                     u16 maxHp,
                     u8 battlePaused,
                     u8 suppressBeep)
{
    u8 playLowBeep = 0u;
    u16 lowThresh = (u16)(maxHp >> 2);

    if (!hud) {
        return 0u;
    }

    if (suppressBeep == 0u && battlePaused == 0u && curHp <= lowThresh) {
        hud->lowHpTimer19 = (u8)(hud->lowHpTimer19 + 1u);
        if (hud->lowHpTimer19 >= 0x2Du) {
            hud->lowHpTimer19 = 0u;
            playLowBeep = 1u; /* SFX 0x82 */
        }
    }

    if (curHp != hud->displayHp22) {
        if (curHp < hud->displayHp22) {
            s32 step = ((s32)hud->displayHp22 - (s32)curHp) / 8 + 4;
            s32 next = (s32)hud->displayHp22 - step;
            hud->colorState04 = 2u; /* red (damage) */
            hud->displayHp22 = (next < (s32)curHp) ? curHp : (u16)next;
        } else {
            s32 step = ((s32)curHp - (s32)hud->displayHp22) / 8 + 4;
            s32 next = (s32)hud->displayHp22 + step;
            hud->colorState04 = 1u; /* green (heal) */
            hud->displayHp22 = (next > (s32)curHp) ? curHp : (u16)next;
        }
        hud->colorHold06 = 0x0Fu;
    } else {
        if (hud->colorHold06 != 0u) {
            hud->colorHold06 = (u8)(hud->colorHold06 - 1u);
            if (hud->colorHold06 != 0u) {
                return playLowBeep;
            }
        }
        hud->colorState04 = (curHp <= lowThresh) ? 2u : 0u;
    }

    return playLowBeep;
}

/* sub_08016A20 (BN4_FACE_GET):
 * Maps (emotion, form, turnsUsed18, maxTurns19, isBlueMoon) -> (face, *outTurnsLeft). */
u8 RomHudFaceGet(u8 emotion,
                 u8 form,
                 u8 turnsUsed18,
                 s8 maxTurns19,
                 u8 isBlueMoon,
                 u8 *outTurnsLeft)
{
    u8 face = (emotion < 6u) ? s_emotion_to_face[emotion] : 0u;
    u8 turnsLeft = 0u;

    if (face == 5u) {
        if (maxTurns19 < 0) {
            face = 0u;
        } else {
            if (turnsUsed18 == 0xFFu) {
                turnsLeft = 5u;
            } else {
                s32 rem = (s32)maxTurns19 - (s32)turnsUsed18;
                if (rem < 0) {
                    if (outTurnsLeft) {
                        *outTurnsLeft = 0u;
                    }
                    return 0u;
                }
                turnsLeft = (u8)rem;
            }
            face = isBlueMoon ? (u8)(form - 2u) : (u8)(form + 4u);
        }
    }

    if (outTurnsLeft) {
        *outTurnsLeft = turnsLeft;
    }
    return face;
}
