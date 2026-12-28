/*
 * ROM-traced C99 for the final three virus families (cprep31h):
 *   - Spidy   (T1=0x27, IDs 0x4F..0x54, Wood, spr 0x0E, RS 0x080BF0E0..0x080BF657, BM +0x0C)
 *   - BomBoy  (T1=0x28, IDs 0x73..0x78, Null, spr 0x14, RS 0x080BF658..0x080BFAEB, BM +0x0C)
 *   - WindBox (T1=0x39, IDs 0x79..0x7E, Null, spr 0x21, RS 0x080C6064..0x080C6277, BM +0x0C)
 *
 * All memory accesses use EWRAM helpers from core_ewram_rom.h.
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

#define C31H_BM(rs, is_bm) ((rs) + ((is_bm) ? 0x0Cu : 0u))

/* TODO(shared): same as core_virus_ai_rom.c's c31g_tier6 */
static u8 c31h_tier6(const u8 *ewram, u32 actorAddr) {
    u8 t = ew_r8(ewram, actorAddr + 4u);
    return (t < 6u) ? t : 5u;
}

/* --- Spidy tables --- */
/* dat_080BF4B0: crawl speed (Q16.16) per tier */
static const u32 kSpidySpeed[6] = {
    0x00018000u, 0x0001B99Au, 0x0001F333u, 0x00022CCDu, 0x00026666u, 0x0002A000u
};
/* dat_080BF4D0 / dat_080BF4D6: horizontal / vertical step counts per tier */
static const u8 kSpidyStepsX[6] = { 54u, 46u, 42u, 36u, 34u, 30u };
static const u8 kSpidyStepsY[6] = { 32u, 28u, 24u, 22u, 20u, 18u };
/* dat_080BF4E0: direction (dc, dr) pairs: 0=up, 1=down, 2=left, 3=right */
static const s8 kSpidyDirDc[4] = { 0, 0, -1, 1 };
static const s8 kSpidyDirDr[4] = { -1, 1, 0, 0 };
/* dat_080BF5CC: turn pause frames per tier */
static const u8 kSpidyTurnWait[6] = { 20u, 20u, 16u, 16u, 12u, 12u };
/* dat_080BF5EC / dat_080BF5F4: anim & flip by direction 0..3 */
static const u8 kSpidyDirAnim[4] = { 3u, 2u, 1u, 1u };
static const u8 kSpidyDirFlip[4] = { 0u, 0u, 1u, 0u };
/* dat_080BF650: spider-web damage per tier */
static const u8 kSpidyWebDmg[6] = { 40u, 70u, 100u, 130u, 160u, 200u };

/* --- BomBoy tables --- */
/* dat_080BF7C0: rolling bomb damage per tier */
static const u8 kBomBoyDmg[6] = { 30u, 60u, 90u, 120u, 160u, 200u };
/* dat_080BFA34 / dat_080BFA50: push velocity (Q16.16) & frames per tier */
static const u32 kBomBoyPushVel[6] = {
    0x00006666u, 0x00008000u, 0x0000999Au, 0x0000B333u, 0x0000CCCDu, 0x0000E666u
};
static const u8 kBomBoyPushFrames[6] = { 100u, 80u, 67u, 57u, 50u, 44u };

/* --- WindBox tables --- */
/* dat_080C6060: 2 bytes per parity (tier & 1): {delay, push_or_pull} */
static const u8 kWindBoxCfg[2][2] = { { 1u, 0u }, { 1u, 1u } };

/* =========================== SPIDY (T1=0x27) =========================== */

/* RS 0x080BF0E0, BM 0x080BF0EC: Spidy_TypeRoutine */
u32 RomGbaSpidyTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                           const struct RomGbaVirus31hCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = C31H_BM(0x080BF104u, isBlueMoon);
    if (idx == 4u) target = C31H_BM(0x080BF162u, isBlueMoon);
    else if (idx == 8u) target = C31H_BM(0x0801052Cu, isBlueMoon);
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BF104, BM 0x080BF110: Spidy_Init */
void RomGbaSpidyInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs) {
    u8 t = c31h_tier6(ewram, actorAddr);
    if (cbs && cbs->sprite_load) cbs->sprite_load(cbs->ctx, actorAddr, 0x80u, 4u, 0x0Eu);
    if (cbs && cbs->sprite_pause_anim) cbs->sprite_pause_anim(cbs->ctx, actorAddr);
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (cbs && cbs->sprite_finish_init) cbs->sprite_finish_init(cbs->ctx, actorAddr, t);
    if (cbs && cbs->init_collision && !cbs->init_collision(cbs->ctx, actorAddr)) {
        if (cbs->object_delete) cbs->object_delete(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->setup_collision_box) cbs->setup_collision_box(cbs->ctx, actorAddr, 0x39u, 2u, 3u);
    if (cbs && cbs->set_status_bits) {
        cbs->set_status_bits(cbs->ctx, actorAddr, 0x20u);
        cbs->set_status_bits(cbs->ctx, actorAddr, 0x10u);
    }
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaSpidyUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080BF162, BM 0x080BF16E: Spidy_Update */
void RomGbaSpidyUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->hit_effect) cbs->hit_effect(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, C31H_BM(0x080BF17Cu, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080BF5D2, BM 0x080BF5DE: Spidy_ApplyDirAnim */
void RomGbaSpidyApplyDirAnim(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs) {
    u32 dir = ew_r32(ewram, actorAddr + 0x60u) & 3u;
    ew_w8(ewram, actorAddr + 0x10u, kSpidyDirAnim[dir]);
    if (cbs && cbs->sprite_set_flip) cbs->sprite_set_flip(cbs->ctx, actorAddr, kSpidyDirFlip[dir]);
}

/* RS 0x080BF548, BM 0x080BF554: Spidy_PickChaseDir */
void RomGbaSpidyPickChaseDir(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs) {
    u32 pr = (cbs && cbs->get_player_panel) ? cbs->get_player_panel(cbs->ctx, actorAddr) : 0x0202u;
    u8 pc = (u8)(pr & 0xFFu);
    u8 prow = (u8)((pr >> 8) & 0xFFu);
    u8 mc = ew_r8(ewram, actorAddr + 0x12u);
    u8 mr = ew_r8(ewram, actorAddr + 0x13u);
    u32 curDir = ew_r32(ewram, actorAddr + 0x60u);
    u32 newDir;

    ew_w32(ewram, actorAddr + 0x64u, curDir);
    if (pc == mc && prow == mr) {
        u32 r = (cbs && cbs->rng) ? cbs->rng(cbs->ctx) : 0u;
        newDir = r & 3u;
    } else {
        u8 turnToHoriz = 0u;
        u8 turnToVert = 0u;
        if (curDir == 0u) {
            if (prow < mr) return;
            turnToHoriz = 1u;
        } else if (curDir == 1u) {
            if (prow > mr) return;
            turnToHoriz = 1u;
        } else if (curDir == 2u) {
            if (pc < mc) return;
            turnToVert = 1u;
        } else {
            if (pc > mc) return;
            turnToVert = 1u;
        }
        if (turnToHoriz) {
            u32 turnCnt = ew_r32(ewram, actorAddr + 0x68u) + 1u;
            if (turnCnt >= 4u) turnCnt = 1u;
            ew_w32(ewram, actorAddr + 0x68u, turnCnt);
            if (pc == mc) {
                turnToVert = 1u;
            } else {
                newDir = (pc < mc) ? 2u : 3u;
            }
        }
        if (turnToVert) {
            if (prow == mr) {
                u32 turnCnt = ew_r32(ewram, actorAddr + 0x68u) + 1u;
                if (turnCnt >= 4u) turnCnt = 1u;
                ew_w32(ewram, actorAddr + 0x68u, turnCnt);
                newDir = (pc < mc) ? 2u : 3u;
            } else {
                newDir = (prow < mr) ? 0u : 1u;
            }
        }
    }
    ew_w32(ewram, actorAddr + 0x60u, newDir);
    ew_w16(ewram, actorAddr + 0x22u, kSpidyTurnWait[c31h_tier6(ewram, actorAddr)]);
}

/* RS 0x080BF1A4, BM 0x080BF1B0: Spidy_State6_Decision */
void RomGbaSpidyState6Decision(u8 *ewram, u32 actorAddr, u32 objListAddr,
                               const struct RomGbaVirus31hCbs *cbs) {
    u32 ai = actorAddr + 0x80u;
    u8 sub1 = ew_r8(ewram, ai + 1u);
    if (ew_r8(ewram, ai + 0u) != 0u) return;
    if (sub1 == 0u) {
        /* sub_080BF1DC: stagger wait by sibling index * 60 + 60 */
        u32 buf[4];
        u32 n = RomGbaVirusFindByNameRange(ewram, objListAddr, 0x4Fu, 0x54u, buf);
        u32 idx = 0u;
        u32 i;
        ew_w8(ewram, ai + 1u, 4u);
        for (i = 0u; i < n && i < 4u; i++) {
            if (buf[i] == actorAddr) { idx = i; break; }
        }
        ew_w16(ewram, actorAddr + 0x20u, (u16)((idx + 1u) * 0x3Cu));
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else if (sub1 == 4u) {
        /* sub_080BF21C: pick player's column, row 1 or 3 */
        u32 pr = (cbs && cbs->get_player_panel) ? cbs->get_player_panel(cbs->ctx, actorAddr) : 0x0202u;
        u8 pc = (u8)(pr & 0xFFu);
        u8 tgtRow = 0u;
        if (cbs && cbs->check_panel_open) {
            if (cbs->check_panel_open(cbs->ctx, actorAddr, pc, 1u, 0u, 0x0F880080u) != 0u) tgtRow = 1u;
            else if (cbs->check_panel_open(cbs->ctx, actorAddr, pc, 3u, 0u, 0x0F880080u) != 0u) tgtRow = 3u;
        }
        if (tgtRow != 0u) {
            ew_w8(ewram, ai + 4u, pc);
            ew_w8(ewram, ai + 5u, tgtRow);
            ew_w8(ewram, actorAddr + 9u, 8u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            RomGbaSpidyState8Chase(ewram, actorAddr, objListAddr, cbs);
        }
    }
}

/* RS 0x080BF264, BM 0x080BF270: Spidy_State7_Wait */
void RomGbaSpidyState7Wait(u8 *ewram, u32 actorAddr) {
    s32 t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BF278, BM 0x080BF284: Spidy_State8_Chase (inlines crawl 080BF3F8..080BF5F8) */
void RomGbaSpidyState8Chase(u8 *ewram, u32 actorAddr, u32 objListAddr,
                            const struct RomGbaVirus31hCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u32 ai = actorAddr + 0x80u;
            u8 oc = ew_r8(ewram, actorAddr + 0x12u);
            u8 orow = ew_r8(ewram, actorAddr + 0x13u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, oc);
            ew_w8(ewram, actorAddr + 0x15u, orow);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, oc, orow);
            if (cbs->spawn_panel_fx) cbs->spawn_panel_fx(cbs->ctx, actorAddr, ew_r8(ewram, ai + 4u), ew_r8(ewram, ai + 5u), 0x10u << 16, 0x14u);
            if (cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xF6u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 ai = actorAddr + 0x80u;
            u8 tc = ew_r8(ewram, ai + 4u);
            u8 tr = ew_r8(ewram, ai + 5u);
            u32 dir = (tr == 1u) ? 1u : 0u;
            if (cbs && cbs->spawn_world_fx) {
                cbs->spawn_world_fx(cbs->ctx, actorAddr,
                                    ew_r32(ewram, actorAddr + 0x34u),
                                    ew_r32(ewram, actorAddr + 0x38u),
                                    ew_r32(ewram, actorAddr + 0x3Cu) + (0x10u << 16), 0x13u);
            }
            ew_w8(ewram, actorAddr + 0x12u, tc);
            ew_w8(ewram, actorAddr + 0x13u, tr);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            ew_w32(ewram, actorAddr + 0x60u, dir);
            ew_w32(ewram, actorAddr + 0x64u, dir);
            ew_w32(ewram, actorAddr + 0x68u, 1u);
            RomGbaSpidyApplyDirAnim(ewram, actorAddr, cbs);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        /* Crawl loop: sub_080BF3F8 */
        u8 csub = ew_r8(ewram, actorAddr + 0x0Bu);
        if (csub == 0u) {
            u32 dir;
            u8 nc, nr;
            RomGbaSpidyPickChaseDir(ewram, actorAddr, cbs);
            dir = ew_r32(ewram, actorAddr + 0x60u) & 3u;
            nc = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + kSpidyDirDc[dir]);
            nr = (u8)((s32)ew_r8(ewram, actorAddr + 0x13u) + kSpidyDirDr[dir]);
            if (cbs && cbs->check_panel_open && cbs->check_panel_open(cbs->ctx, actorAddr, nc, nr, 0u, 0x03800000u) != 0u) {
                u8 tier = c31h_tier6(ewram, actorAddr);
                s32 dc = (s32)nc - (s32)ew_r8(ewram, actorAddr + 0x12u);
                s32 dr = (s32)nr - (s32)ew_r8(ewram, actorAddr + 0x13u);
                if (dc != 0) {
                    ew_w32(ewram, actorAddr + 0x40u, (u32)(dc * (s32)kSpidySpeed[tier]));
                    ew_w32(ewram, actorAddr + 0x44u, 0u);
                    ew_w16(ewram, actorAddr + 0x20u, kSpidyStepsX[tier]);
                } else {
                    ew_w32(ewram, actorAddr + 0x44u, (u32)(dr * (s32)kSpidySpeed[tier]));
                    ew_w32(ewram, actorAddr + 0x40u, 0u);
                    ew_w16(ewram, actorAddr + 0x20u, kSpidyStepsY[tier]);
                }
                /* sub_080BF5F8: drop spider web when solo, tier > 0, turnCnt == 3 */
                if (tier != 0u && ew_r32(ewram, actorAddr + 0x68u) == 3u &&
                    (ew_r32(ewram, actorAddr + 0x64u) >= 2u || ew_r32(ewram, actorAddr + 0x60u) >= 2u) &&
                    ew_r32(ewram, actorAddr + 0x70u) < 2u) {
                    u32 buf[4];
                    if (RomGbaVirusFindByNameRange(ewram, objListAddr, 0x4Fu, 0x54u, buf) == 1u &&
                        cbs->spawn_spidy_web) {
                        u32 dmg_word = (0x1Eu << 16) + kSpidyWebDmg[tier];
                        cbs->spawn_spidy_web(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u),
                                             ew_r8(ewram, actorAddr + 0x13u), dmg_word, actorAddr + 0x70u);
                    }
                }
                ew_w8(ewram, actorAddr + 0x0Bu, 4u);
                ew_w32(ewram, actorAddr + 0x6Cu, 0u);
            } else {
                u32 stuck = ew_r32(ewram, actorAddr + 0x6Cu) + 1u;
                ew_w32(ewram, actorAddr + 0x6Cu, stuck);
                if (stuck >= 300u) {
                    ew_w8(ewram, actorAddr + 0x0Bu, 0x20u);
                    ew_w32(ewram, actorAddr + 0x6Cu, 0u);
                }
            }
            RomGbaSpidyApplyDirAnim(ewram, actorAddr, cbs);
        } else if (csub == 4u) {
            u16 w = ew_r16(ewram, actorAddr + 0x22u);
            if (w != 0u) {
                ew_w16(ewram, actorAddr + 0x22u, (u16)(w - 1u));
            } else {
                u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
                s32 vx = (s32)ew_r32(ewram, actorAddr + 0x40u);
                s32 vy = (s32)ew_r32(ewram, actorAddr + 0x44u);
                s16 rem;
                if ((st & 0x0000A000u) != 0u) {
                    vx >>= 1;
                    vy >>= 1;
                    ew_w16(ewram, actorAddr + 0x20u, (u16)(ew_r16(ewram, actorAddr + 0x20u) + 1u));
                }
                ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + (u32)vx);
                ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + (u32)vy);
                rem = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 2u);
                ew_w16(ewram, actorAddr + 0x20u, (u16)rem);
                if (rem < 0) {
                    if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
                    ew_w8(ewram, actorAddr + 0x0Bu, 0u);
                }
            }
        }
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0x20u) {
            if (cbs && cbs->spawn_panel_fx) {
                cbs->spawn_panel_fx(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u),
                                    ew_r8(ewram, actorAddr + 0x15u), 0x10u << 16, 0x14u);
            }
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 oc = ew_r8(ewram, actorAddr + 0x14u);
            u8 orow = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs && cbs->spawn_world_fx) {
                cbs->spawn_world_fx(cbs->ctx, actorAddr,
                                    ew_r32(ewram, actorAddr + 0x34u),
                                    ew_r32(ewram, actorAddr + 0x38u),
                                    ew_r32(ewram, actorAddr + 0x3Cu) + (0x10u << 16), 0x13u);
            }
            ew_w8(ewram, actorAddr + 0x12u, oc);
            ew_w8(ewram, actorAddr + 0x13u, orow);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, oc, orow);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
        }
    } else if (sub == 0x14u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 19);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* =========================== BOMBOY (T1=0x28) =========================== */

/* RS 0x080BF658, BM 0x080BF664: BomBoy_TypeRoutine */
u32 RomGbaBomBoyTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                            const struct RomGbaVirus31hCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = C31H_BM(0x080BF67Cu, isBlueMoon);
    if (idx == 4u) target = C31H_BM(0x080BF6CAu, isBlueMoon);
    else if (idx == 8u) target = C31H_BM(0x0801052Cu, isBlueMoon);
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BF67C, BM 0x080BF688: BomBoy_Init */
void RomGbaBomBoyInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs) {
    u8 t = c31h_tier6(ewram, actorAddr);
    if (cbs && cbs->sprite_load) cbs->sprite_load(cbs->ctx, actorAddr, 0x80u, 4u, 0x14u);
    if (cbs && cbs->sprite_pause_anim) cbs->sprite_pause_anim(cbs->ctx, actorAddr);
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (cbs && cbs->sprite_finish_init) cbs->sprite_finish_init(cbs->ctx, actorAddr, t);
    if (cbs && cbs->init_collision && !cbs->init_collision(cbs->ctx, actorAddr)) {
        if (cbs->object_delete) cbs->object_delete(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->setup_collision_box) cbs->setup_collision_box(cbs->ctx, actorAddr, 1u, 2u, 3u);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaBomBoyUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080BF6CA, BM 0x080BF6D6: BomBoy_Update */
void RomGbaBomBoyUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, C31H_BM(0x080BF6E0u, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080BF854, BM 0x080BF860: BomBoy_CheckBombAligned */
u32 RomGbaBomBoyCheckBombAligned(u8 *ewram, u32 actorAddr) {
    u32 bomb = ew_r32(ewram, actorAddr + 0x60u);
    u32 diff;
    if (bomb == 0u || !ew_ok(bomb, 0x38u, 4u)) return 0u;
    diff = ((ew_r32(ewram, actorAddr + 0x34u) - ew_r32(ewram, bomb + 0x34u)) >> 16) + 2u - 0x28u;
    if ((s32)diff <= 3) return 1u;
    ew_w8(ewram, bomb + 5u, 1u);
    return 0u;
}

static void bomboy_start_retreat(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs) {
    u32 ai = actorAddr + 0x80u;
    u32 p = (cbs && cbs->bomboy_pick_back_panel) ? cbs->bomboy_pick_back_panel(cbs->ctx, actorAddr) : 0u;
    u8 col = (p != 0u) ? (u8)(p & 0xFFu) : ew_r8(ewram, actorAddr + 0x12u);
    u8 row = (p != 0u) ? (u8)((p >> 8) & 0xFFu) : ew_r8(ewram, actorAddr + 0x13u);
    ew_w8(ewram, ai + 4u, col);
    ew_w8(ewram, ai + 5u, row);
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    RomGbaBomBoyState8Teleport(ewram, actorAddr, cbs);
    ew_w8(ewram, ai + 1u, 0u);
}

/* RS 0x080BF74A, BM 0x080BF756: BomBoy_State6_Decision */
void RomGbaBomBoyState6Decision(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs) {
    u32 ai = actorAddr + 0x80u;
    u8 sub1 = ew_r8(ewram, ai + 1u);
    if (ew_r8(ewram, ai + 0u) != 0u) return;
    if (sub1 == 0u) {
        /* sub_080BF780: spawn rolling bomb in front */
        u8 tier = c31h_tier6(ewram, actorAddr);
        u32 dmg_word = (0x32u << 16) + kBomBoyDmg[tier];
        s32 dir = (cbs && cbs->get_facing_sign) ? cbs->get_facing_sign(cbs->ctx, actorAddr) : -1;
        u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
        u8 row = ew_r8(ewram, actorAddr + 0x13u);
        if (cbs && cbs->spawn_bomboy_bomb) {
            cbs->spawn_bomboy_bomb(cbs->ctx, actorAddr, col, row, dmg_word, actorAddr + 0x60u);
        }
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        ew_w8(ewram, ai + 1u, 4u);
    } else if (sub1 == 4u) {
        /* sub_080BF7C6 */
        if (RomGbaBomBoyCheckBombAligned(ewram, actorAddr) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            ew_w8(ewram, actorAddr + 9u, 9u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        } else {
            bomboy_start_retreat(ewram, actorAddr, cbs);
        }
    }
}

/* RS 0x080BF87A, BM 0x080BF886: BomBoy_State7_Wait */
void RomGbaBomBoyState7Wait(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs) {
    s32 t;
    if (RomGbaBomBoyCheckBombAligned(ewram, actorAddr) == 0u) {
        if (cbs && cbs->unreserve_panel) {
            cbs->unreserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
        }
        if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
        if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 19);
        bomboy_start_retreat(ewram, actorAddr, cbs);
        return;
    }
    t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BF89C, BM 0x080BF8A8: BomBoy_State8_Teleport */
void RomGbaBomBoyState8Teleport(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u32 ai = actorAddr + 0x80u;
            u8 col = ew_r8(ewram, ai + 4u);
            u8 row = ew_r8(ewram, ai + 5u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, col);
            ew_w8(ewram, actorAddr + 0x15u, row);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs->spawn_panel_fx) cbs->spawn_panel_fx(cbs->ctx, actorAddr, col, row, 0x10u << 16, 0x16u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs && cbs->spawn_world_fx) {
                cbs->spawn_world_fx(cbs->ctx, actorAddr,
                                    ew_r32(ewram, actorAddr + 0x34u),
                                    ew_r32(ewram, actorAddr + 0x38u),
                                    ew_r32(ewram, actorAddr + 0x3Cu) + (0x10u << 16), 0x15u);
            }
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 19);
            ew_w16(ewram, actorAddr + 0x20u, 0x96u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080BF980, BM 0x080BF98C: BomBoy_State9_PushBomb */
void RomGbaBomBoyState9PushBomb(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (RomGbaBomBoyCheckBombAligned(ewram, actorAddr) == 0u) {
        if (cbs && cbs->unreserve_panel) {
            cbs->unreserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
        }
        if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
        if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 19);
        bomboy_start_retreat(ewram, actorAddr, cbs);
        return;
    }
    if (sub == 0u) {
        s32 dir = (cbs && cbs->get_facing_sign) ? cbs->get_facing_sign(cbs->ctx, actorAddr) : -1;
        u8 nc = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
        u8 nr = ew_r8(ewram, actorAddr + 0x13u);
        if (cbs && cbs->check_panel_open && cbs->check_panel_open(cbs->ctx, actorAddr, nc, nr, 0x30u, 0x0F880080u) != 0u) {
            u32 ai = actorAddr + 0x80u;
            ew_w8(ewram, ai + 4u, nc);
            ew_w8(ewram, ai + 5u, nr);
            if (cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
                u8 tier = c31h_tier6(ewram, actorAddr);
                s32 dc = (s32)nc - (s32)ew_r8(ewram, actorAddr + 0x12u);
                ew_w8(ewram, actorAddr + 0x14u, nc);
                ew_w8(ewram, actorAddr + 0x15u, nr);
                if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, nc, nr);
                ew_w16(ewram, actorAddr + 0x20u, kBomBoyPushFrames[tier]);
                ew_w32(ewram, actorAddr + 0x40u, (u32)(dc * (s32)kBomBoyPushVel[tier]));
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
            } else {
                ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
                ew_w8(ewram, actorAddr + 9u, 7u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
        } else {
            if (cbs && cbs->bomboy_detonate_bomb) cbs->bomboy_detonate_bomb(cbs->ctx, ew_r32(ewram, actorAddr + 0x60u));
            bomboy_start_retreat(ewram, actorAddr, cbs);
        }
    } else if (sub == 4u) {
        u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        if ((st & (1u << 14)) != 0u) return;
        {
            u32 nx = ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u);
            s32 dir = (cbs && cbs->get_facing_sign) ? cbs->get_facing_sign(cbs->ctx, actorAddr) : -1;
            u32 bombX = nx + ((u32)(dir * 0x28) << 16);
            if (!cbs || !cbs->bomboy_push_bomb ||
                cbs->bomboy_push_bomb(cbs->ctx, bombX, ew_r32(ewram, actorAddr + 0x60u)) != 0u) {
                u16 t;
                ew_w32(ewram, actorAddr + 0x34u, nx);
                t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
                ew_w16(ewram, actorAddr + 0x20u, t);
                if (t == 0u) {
                    u8 nc = ew_r8(ewram, actorAddr + 0x14u);
                    u8 nr = ew_r8(ewram, actorAddr + 0x15u);
                    ew_w8(ewram, actorAddr + 0x12u, nc);
                    ew_w8(ewram, actorAddr + 0x13u, nr);
                    if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, nc, nr);
                    if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
                    ew_w16(ewram, actorAddr + 0x0Au, 0u);
                }
            }
        }
    }
}

/* =========================== WINDBOX (T1=0x39) =========================== */

/* RS 0x080C6064, BM 0x080C6070: WindBox_TypeRoutine */
u32 RomGbaWindBoxTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                             const struct RomGbaVirus31hCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = C31H_BM(0x080C6088u, isBlueMoon);
    if (idx == 4u) target = C31H_BM(0x080C60E8u, isBlueMoon);
    else if (idx == 8u) target = C31H_BM(0x0801052Cu, isBlueMoon);
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->virus_present) cbs->virus_present(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C6088, BM 0x080C6094: WindBox_Init */
void RomGbaWindBoxInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs) {
    u8 t = c31h_tier6(ewram, actorAddr);
    u32 cfgAddr = C31H_BM(0x080C6060u, isBlueMoon) + (((u32)t & 1u) << 1);
    if (cbs && cbs->sprite_load) cbs->sprite_load(cbs->ctx, actorAddr, 0x80u, 0x0Cu, 0x21u);
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (cbs && cbs->sprite_finish_init) cbs->sprite_finish_init(cbs->ctx, actorAddr, t);
    if (cbs && cbs->init_collision && !cbs->init_collision(cbs->ctx, actorAddr)) {
        if (cbs->object_delete) cbs->object_delete(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->setup_collision_box) cbs->setup_collision_box(cbs->ctx, actorAddr, 1u, 2u, 3u);
    ew_w32(ewram, actorAddr + 0x60u, cfgAddr);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaWindBoxUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080C60E8, BM 0x080C60F4: WindBox_Update */
void RomGbaWindBoxUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->prestep) cbs->prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->state_runner) cbs->state_runner(cbs->ctx, actorAddr, C31H_BM(0x080C6100u, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C6120, BM 0x080C612C: WindBox_State6_Start */
void RomGbaWindBoxState6Start(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u8 par = ew_r8(ewram, actorAddr + 4u) & 1u;
        ew_w16(ewram, actorAddr + 0x22u, kWindBoxCfg[par][0]);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x22u) - 1u);
        ew_w16(ewram, actorAddr + 0x22u, t);
        if (t == 0u) {
            ew_w32(ewram, actorAddr + 0x6Cu, 3u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x121u); /* 0x22 + 0xFF */
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C616A, BM 0x080C6176: WindBox_State7_Blow */
void RomGbaWindBoxState7Blow(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (ew_r8(ewram, actorAddr + 0x64u) == 0u || ew_r8(ewram, actorAddr + 0x65u) == 0u) {
            u32 row = ew_r32(ewram, actorAddr + 0x6Cu) - 1u;
            u32 p;
            if (row == 0u) row = 3u;
            ew_w32(ewram, actorAddr + 0x6Cu, row);
            p = (cbs && cbs->windbox_find_gust_panel)
                    ? cbs->windbox_find_gust_panel(cbs->ctx, actorAddr, (u8)row)
                    : 0u;
            if (p != 0u) {
                u8 par = ew_r8(ewram, actorAddr + 4u) & 1u;
                if (cbs && cbs->spawn_gust) {
                    cbs->spawn_gust(cbs->ctx, actorAddr, (u8)(p & 0xFFu), (u8)((p >> 8) & 0xFFu),
                                    ew_r8(ewram, actorAddr + 0x16u), kWindBoxCfg[par][1]);
                }
                ew_w16(ewram, actorAddr + 0x22u, 0x0Cu);
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
            }
        }
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x22u) - 1u);
        ew_w16(ewram, actorAddr + 0x22u, t);
        if (t == 0u) {
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C61D4, BM 0x080C61E0: WindBox_DeleteCleanup */
void RomGbaWindBoxDeleteCleanup(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs) {
    ew_w32(ewram, actorAddr + 0x64u, 0u);
    if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x70u);
    if (cbs && cbs->spawn_world_fx) {
        cbs->spawn_world_fx(cbs->ctx, actorAddr,
                            ew_r32(ewram, actorAddr + 0x34u),
                            ew_r32(ewram, actorAddr + 0x38u),
                            ew_r32(ewram, actorAddr + 0x3Cu), 0u);
    }
    if (cbs && cbs->unreserve_panel) {
        cbs->unreserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
    }
    ew_w8(ewram, actorAddr + 0u, (u8)(ew_r8(ewram, actorAddr + 0u) & (u8)~2u));
    ew_w32(ewram, actorAddr + 8u, 8u);
}
