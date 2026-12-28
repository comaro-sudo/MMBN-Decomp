/*
 * ROM-traced C99 for NavShado and NavBlack (cprep33j):
 *   - NavShado (T1=0x3A, IDs 0xDC=V1 [tier 0], 0xDD=V2/Omega [tier 3],
 *     RS 0x080C6278..0x080C684F, BM = RS + 0x0C)
 *   - NavBlack (T1=0x3B, IDs 0xDE=V1 [tier 0], 0xDF=V2/Omega [tier 3],
 *     RS 0x080C6850..0x080C6ED3, BM = RS + 0x0C)
 *
 * Both Navis index their 2-entry tier tables by ([actor+4] >> 1), so tier 0 -> 0
 * and tier 3 -> 1. All memory accesses use EWRAM helpers from core_ewram_rom.h.
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

#define BM_OFF(rs, is_bm) ((rs) + ((is_bm) ? 0x0Cu : 0u))

/* NavShado per-tier tables (indexed by [actor+4] >> 1: 0=V1, 1=V2/Omega) */
/* dat_080C6578 (BM 0x080C6584): post-teleport wait frames */
static const u8 kNavShadoTeleWait[2] = { 50u, 40u };
/* dat_080C6628 (BM 0x080C6634): buster flash/hold parameter passed to sub_080CD6E0 */
static const u8 kNavShadoBusterHold[2] = { 2u, 2u };
/* dat_080C6630 (BM 0x080C663C): buster speed/tier parameter passed to sub_080CE80E */
static const u8 kNavShadoBusterSpeed[2] = { 3u, 4u };
/* dat_080C6638 (BM 0x080C6644): buster shot damage */
static const u8 kNavShadoBusterDmg[2] = { 100u, 200u };
/* dat_080C6640 (BM 0x080C664C): post-buster wait frames */
static const u8 kNavShadoBusterRecov[2] = { 30u, 10u };
/* dat_080C67D4 (BM 0x080C67E0): StepSword slash damage */
static const u8 kNavShadoStepSwordDmg[2] = { 100u, 200u };

/* NavBlack per-tier tables (indexed by [actor+4] >> 1: 0=V1, 1=V2/Omega) */
/* dat_080C6B3C (BM 0x080C6B48): post-teleport wait frames (+0x28 if status & 0xA000) */
static const u8 kNavBlackTeleWait[2] = { 40u, 30u };
/* dat_080C6CE8 (BM 0x080C6CF4): WideSword slash damage */
static const u8 kNavBlackWideSwordDmg[2] = { 100u, 200u };
/* dat_080C6E9C (BM 0x080C6EA8): Bomb damage */
static const u8 kNavBlackBombDmg[2] = { 100u, 200u };

static u8 dark_tier_idx(const u8 *ewram, u32 actorAddr) {
    u8 idx = (u8)(ew_r8(ewram, actorAddr + 4u) >> 1);
    return (idx < 2u) ? idx : 1u;
}

/* =========================================================================
 * NavShado (T1=0x3A, RS 0x080C6278..0x080C684F, BM +0x0C)
 * ========================================================================= */

/* RS 0x080C6278, BM 0x080C6284: BN4_NAVSHADO */
u32 RomGbaNavShadoTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                              const struct RomGbaNaviDarkCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = BM_OFF(0x080C629Cu, isBlueMoon);
    if (idx == 4u) target = BM_OFF(0x080C62EEu, isBlueMoon);
    else if (idx == 8u) target = BM_OFF(0x0801052Cu, isBlueMoon);
    if (cbs != NULL && cbs->dispatch != NULL) {
        cbs->dispatch(target, actorAddr, cbs->ctx);
    }
    if (cbs != NULL && cbs->post_step != NULL) {
        cbs->post_step(actorAddr, cbs->ctx); /* sub_080143FC */
    }
    return target;
}

/* RS 0x080C629C, BM 0x080C62A8: NavShado_Init */
void RomGbaNavShadoInit(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs) {
    if (cbs != NULL && cbs->sprite_load != NULL) {
        cbs->sprite_load(actorAddr, 0x80u, 8u, 0x11u, cbs->ctx);
    }
    if (cbs != NULL && cbs->sprite_pause_anim != NULL) {
        cbs->sprite_pause_anim(actorAddr, cbs->ctx);
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (cbs != NULL && cbs->sprite_set_anim_alt != NULL) {
        cbs->sprite_set_anim_alt(actorAddr, 0u, cbs->ctx);
    }
    if (cbs != NULL && cbs->sprite_iwram_call != NULL) {
        cbs->sprite_iwram_call(actorAddr, cbs->ctx);
    }
    if (cbs != NULL && cbs->sprite_set_palette != NULL) {
        cbs->sprite_set_palette(actorAddr, 2u, cbs->ctx);
    }
    if (cbs != NULL && cbs->init_facing_and_flip != NULL) {
        cbs->init_facing_and_flip(actorAddr, cbs->ctx); /* sub_0800ACA6 + SpriteObj_SetFlip */
    }
    if (cbs != NULL && cbs->init_collision != NULL) {
        if (!cbs->init_collision(actorAddr, cbs->ctx)) {
            if (cbs->object_delete != NULL) cbs->object_delete(actorAddr, cbs->ctx);
            return;
        }
    }
    if (cbs != NULL && cbs->setup_collision_box != NULL) {
        cbs->setup_collision_box(actorAddr, 1u, 2u, 3u, cbs->ctx); /* sub_080129AC */
    }
    if (cbs != NULL && cbs->set_status_bits != NULL) {
        cbs->set_status_bits(actorAddr, 1u << 23, cbs->ctx); /* BattleSetStatusBits */
    }
    ew_w32(ewram, actorAddr + 8u, 4u);
}

/* RS 0x080C62EE, BM 0x080C62FA: NavShado_Update */
void RomGbaNavShadoUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviDarkCbs *cbs) {
    (void)ewram;
    if (cbs != NULL && cbs->navi_prestep != NULL) {
        cbs->navi_prestep(actorAddr, cbs->ctx); /* BN4_NAVI_PRESTEP */
    }
    if (cbs != NULL && cbs->navi_runner != NULL) {
        cbs->navi_runner(actorAddr, BM_OFF(0x080C6304u, isBlueMoon), cbs->ctx); /* BN4_NAVI_RUNNER */
    }
    if (cbs != NULL && cbs->collision_present != NULL) {
        cbs->collision_present(actorAddr, cbs->ctx); /* sub_08012D62 */
    }
}

/* Internal helper: RS 0x080C6454, BM 0x080C6460 — start NavShado teleport to (col, row) */
static void navshado_start_teleport(u8 *ewram, u32 actorAddr, u8 col, u8 row,
                                    const struct RomGbaNaviDarkCbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    ew_w8(ewram, ai + 4u, col);
    ew_w8(ewram, ai + 5u, row);
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    RomGbaNavShadoState8Teleport(ewram, actorAddr, cbs);
    ew_w8(ewram, ai + 0u, 0u);
    ew_w16(ewram, ai + 2u, 0u);
}

/* RS 0x080C6470, BM 0x080C647C: NavShado_FindStepPanel
 * Returns packed (row << 8) | col, or 0 if no valid panel found. */
u32 RomGbaNavShadoFindStepPanel(const u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviDarkCbs *cbs) {
    u32 status = 0u;
    (void)ewram;
    if (cbs != NULL && cbs->get_status_bits != NULL) {
        status = cbs->get_status_bits(actorAddr, cbs->ctx);
    }
    if ((status & 0x0000A000u) != 0u) {
        if (cbs != NULL && cbs->pick_panel_blind != NULL) {
            return cbs->pick_panel_blind(actorAddr, cbs->ctx); /* sub_080B56A4 */
        }
        return 0u;
    }
    if (cbs != NULL && cbs->get_player_panel != NULL) {
        u32 pr = cbs->get_player_panel(actorAddr, cbs->ctx); /* sub_0800A192 */
        u8 col = (u8)((pr & 0xFFu) + 1u);
        u8 row = (u8)((pr >> 8) & 0xFFu);
        if (col == 7u) return 0u;
        if (cbs->check_panel_mask != NULL) {
            return cbs->check_panel_mask(actorAddr, col, row, 0x00000010u, 0x0F880080u, cbs->ctx);
        }
    }
    return 0u;
}

/* RS 0x080C6330, BM 0x080C633C: NavShado_Decision
 * Inlines sub_080C6358 (case 0), sub_080C63E8 (case 4), sub_080C63FC (case 8),
 * sub_080C6408/080C6424/080C643C (case 12), and sub_080C6454. */
void RomGbaNavShadoDecision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    u8 sub = ew_r8(ewram, ai + 0u);

    if (sub == 0u) {
        /* sub_080C6358 */
        s32 moves = (s32)(s8)ew_r8(ewram, ai + 9u); /* ldrb -> cmp #3; bge */
        if ((u8)moves < 3u) {
            u32 status = (cbs != NULL && cbs->get_status_bits != NULL)
                             ? cbs->get_status_bits(actorAddr, cbs->ctx)
                             : 0u;
            u8 skip_inc = 0u;
            if ((status & (1u << 14)) != 0u) {
                ew_w8(ewram, ai + 0u, 8u);
                ew_w16(ewram, ai + 2u, 0u);
            } else if ((status & 0x0000A000u) != 0u) {
                u32 rng = (cbs != NULL && cbs->rng != NULL) ? cbs->rng(cbs->ctx) : 0u;
                ew_w8(ewram, ai + 0u, 0x0Cu);
                ew_w16(ewram, ai + 2u, 0u);
                if ((rng & 1u) != 0u) skip_inc = 1u;
            } else {
                ew_w8(ewram, ai + 0u, 4u);
                ew_w16(ewram, ai + 2u, 0u);
            }
            if (!skip_inc) {
                u32 rng = (cbs != NULL && cbs->rng != NULL) ? cbs->rng(cbs->ctx) : 0u;
                u32 inc = rng & 3u;
                if (inc == 0u) inc = 1u;
                ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + inc));
            }
        } else {
            u8 atk_cnt = ew_r8(ewram, ai + 8u);
            if (atk_cnt >= 2u) {
                ew_w8(ewram, ai + 8u, 0u);
                ew_w8(ewram, actorAddr + 9u, 0x0Au);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                RomGbaNavShadoState10StepSword(ewram, actorAddr, cbs);
            } else {
                u32 rng = (cbs != NULL && cbs->rng != NULL) ? cbs->rng(cbs->ctx) : 0u;
                ew_w8(ewram, ai + 8u, (u8)(atk_cnt + 1u + (rng & 1u)));
                ew_w8(ewram, actorAddr + 9u, 9u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
            ew_w8(ewram, ai + 9u, 0u);
        }
    } else if (sub == 4u) {
        /* sub_080C63E8 */
        u32 p = (cbs != NULL && cbs->pick_panel_normal != NULL)
                    ? cbs->pick_panel_normal(actorAddr, cbs->ctx) /* sub_080B552A */
                    : 0u;
        u8 col = (p != 0u) ? (u8)(p & 0xFFu) : ew_r8(ewram, actorAddr + 0x12u);
        u8 row = (p != 0u) ? (u8)((p >> 8) & 0xFFu) : ew_r8(ewram, actorAddr + 0x13u);
        navshado_start_teleport(ewram, actorAddr, col, row, cbs);
    } else if (sub == 8u) {
        /* sub_080C63FC */
        navshado_start_teleport(ewram, actorAddr,
                                ew_r8(ewram, actorAddr + 0x12u),
                                ew_r8(ewram, actorAddr + 0x13u), cbs);
    } else if (sub == 0x0Cu) {
        /* sub_080C6408: dispatches on ai[2] */
        u8 sub2 = ew_r8(ewram, ai + 2u);
        if (sub2 == 0u) {
            /* sub_080C6424 */
            u32 p = (cbs != NULL && cbs->pick_panel_normal != NULL)
                        ? cbs->pick_panel_normal(actorAddr, cbs->ctx)
                        : 0u;
            if (p != 0u) {
                navshado_start_teleport(ewram, actorAddr, (u8)(p & 0xFFu), (u8)((p >> 8) & 0xFFu), cbs);
                ew_w8(ewram, ai + 0u, 0x0Cu);
            }
            ew_w16(ewram, ai + 2u, 4u);
        } else if (sub2 == 4u) {
            /* sub_080C643C */
            ew_w16(ewram, actorAddr + 0x20u, 0x28u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, ai + 0u, 0u);
            ew_w16(ewram, ai + 2u, 0u);
        }
    }
}

/* RS 0x080C64AC, BM 0x080C64B8: NavShado_State7_Wait */
void RomGbaNavShadoState7Wait(u8 *ewram, u32 actorAddr) {
    s32 t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080C64C0, BM 0x080C64CC: NavShado_State8_Teleport
 * Sub-states: 0=sub_080C64E4, 4=sub_080C651E, 8=sub_080C654A, 12=sub_080C657A. */
void RomGbaNavShadoState8Teleport(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);

    if (sub == 0u) {
        /* sub_080C64E4 */
        u32 can_move = (cbs != NULL && cbs->can_move != NULL)
                           ? cbs->can_move(actorAddr, cbs->ctx)
                           : 0u;
        if (can_move != 0u) {
            u32 ai = actorAddr + 0x78u;
            u8 col = ew_r8(ewram, ai + 4u);
            u8 row = ew_r8(ewram, ai + 5u);
            if (cbs->set_status_bits != NULL) cbs->set_status_bits(actorAddr, 0x40u, cbs->ctx);
            ew_w8(ewram, actorAddr + 0x14u, col);
            ew_w8(ewram, actorAddr + 0x15u, row);
            if (cbs->reserve_panel != NULL) cbs->reserve_panel(actorAddr, col, row, cbs->ctx);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        /* sub_080C651E */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs != NULL && cbs->unreserve_and_snap != NULL) {
                cbs->unreserve_and_snap(actorAddr, col, row, 1u, cbs->ctx);
            }
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        /* sub_080C654A */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 ti = dark_tier_idx(ewram, actorAddr);
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(actorAddr, 0x40u, cbs->ctx);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(actorAddr, 1u << 19, cbs->ctx);
            }
            ew_w16(ewram, actorAddr + 0x20u, (u16)kNavShadoTeleWait[ti]);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        /* sub_080C657A */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C6592, BM 0x080C659E: NavShado_State9_Buster
 * Sub-states: 0=sub_080C65AC, 4=sub_080C6642. */
void RomGbaNavShadoState9Buster(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);

    if (sub == 0u) {
        /* sub_080C65AC */
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            u8 ti = dark_tier_idx(ewram, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 8u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Fu);
            if (cbs != NULL && cbs->spawn_charge_fx != NULL) {
                cbs->spawn_charge_fx(actorAddr, kNavShadoBusterHold[ti], actorAddr + 0x4Cu, cbs->ctx);
            }
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(actorAddr, 0x14u, cbs->ctx); /* sub_0800AFBC */
            }
            if (cbs != NULL && cbs->play_sfx != NULL) {
                cbs->play_sfx(0x8Cu, cbs->ctx);
            }
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        } else {
            s32 t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
            ew_w16(ewram, actorAddr + 0x20u, (u16)t);
            if (t < 0) {
                u8 ti = dark_tier_idx(ewram, actorAddr);
                u32 speed = kNavShadoBusterSpeed[ti];
                u32 dmg_word = (0x1Eu << 16) + kNavShadoBusterDmg[ti];
                s32 facing = (cbs != NULL && cbs->get_facing_sign != NULL)
                                 ? cbs->get_facing_sign(actorAddr, cbs->ctx)
                                 : -1;
                u32 x = ew_r32(ewram, actorAddr + 0x34u) + ((u32)(facing * 8) << 16);
                u32 y = ((u32)(ew_r16(ewram, actorAddr + 0x3Au) - 1u)) << 16;
                u32 z = 0x19u << 16;
                if (cbs != NULL && cbs->spawn_buster_shot != NULL) {
                    cbs->spawn_buster_shot(actorAddr, x, y, z, speed, dmg_word, cbs->ctx); /* sub_080CE80E */
                }
                ew_w16(ewram, actorAddr + 0x20u, (u16)kNavShadoBusterRecov[ti]);
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
            }
        }
    } else if (sub == 4u) {
        /* sub_080C6642 */
        s32 t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
            /* ROM writes state=6 then immediately overwrites anim=7, timer=10, state=7, sub=0 */
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C666A, BM 0x080C6676: NavShado_State10_StepSword
 * 9 sub-states (0..0x20 by 4): 080C66A4, 080C66E6, 080C670E, 080C6730,
 * 080C6744, 080C67D8, 080C6802, 080C682E, 080C657A. */
void RomGbaNavShadoState10StepSword(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);

    if (sub == 0u) {
        /* sub_080C66A4 */
        u32 p = RomGbaNavShadoFindStepPanel(ewram, actorAddr, cbs);
        if (p != 0u) {
            u8 col = (u8)(p & 0xFFu);
            u8 row = (u8)((p >> 8) & 0xFFu);
            ew_w8(ewram, ai + 4u, col);
            ew_w8(ewram, ai + 5u, row);
            if (cbs != NULL && cbs->can_move != NULL && cbs->can_move(actorAddr, cbs->ctx) != 0u) {
                u8 cur_c = ew_r8(ewram, actorAddr + 0x12u);
                u8 cur_r = ew_r8(ewram, actorAddr + 0x13u);
                if (cbs->set_status_bits != NULL) cbs->set_status_bits(actorAddr, 0x40u, cbs->ctx);
                ew_w8(ewram, actorAddr + 0x14u, cur_c);
                ew_w8(ewram, actorAddr + 0x15u, cur_r);
                if (cbs->reserve_panel != NULL) cbs->reserve_panel(actorAddr, cur_c, cur_r, cbs->ctx);
                ew_w8(ewram, actorAddr + 0x10u, 4u);
                ew_w16(ewram, actorAddr + 0x20u, 3u);
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
                return;
            }
        }
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else if (sub == 4u) {
        /* sub_080C66E6 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 col = ew_r8(ewram, ai + 4u);
            u8 row = ew_r8(ewram, ai + 5u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs != NULL && cbs->unreserve_and_snap != NULL) {
                cbs->unreserve_and_snap(actorAddr, col, row, 0u, cbs->ctx); /* no unreserve */
            }
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        /* sub_080C670E */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(actorAddr, 0x40u, cbs->ctx);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(actorAddr, 1u << 19, cbs->ctx);
            }
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        /* sub_080C6730 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        /* sub_080C6744 */
        u16 t;
        s32 next_t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 0x29u);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        t = ew_r16(ewram, actorAddr + 0x20u);
        if (t == 0x20u) {
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(actorAddr, 0x0Au, cbs->ctx);
            }
        } else if (t == 0x15u) {
            if (cbs != NULL && cbs->spawn_charge_fx != NULL) {
                cbs->spawn_charge_fx(actorAddr, 3u, actorAddr + 0x4Cu, cbs->ctx);
            }
        } else if (t == 0x0Cu) {
            u8 ti = dark_tier_idx(ewram, actorAddr);
            u32 dmg_word = (0x1Eu << 16) + kNavShadoStepSwordDmg[ti];
            s32 facing = (cbs != NULL && cbs->get_facing_sign != NULL)
                             ? cbs->get_facing_sign(actorAddr, cbs->ctx)
                             : -1;
            u8 tgt_c = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + facing);
            u8 tgt_r = ew_r8(ewram, actorAddr + 0x13u);
            u32 fx_id = ((u32)ew_r8(ewram, actorAddr + 0x16u) << 8) + 0x17u;
            if (cbs != NULL && cbs->spawn_sword_hitbox != NULL) {
                cbs->spawn_sword_hitbox(actorAddr, tgt_c, tgt_r, 0x0705FF04u, dmg_word, 3u,
                                        0x10u << 16, cbs->ctx); /* sub_080CD7E2 */
            }
            if (cbs != NULL && cbs->spawn_panel_fx != NULL) {
                cbs->spawn_panel_fx(actorAddr, tgt_c, tgt_r, 0x10u << 16, fx_id, cbs->ctx);
            }
            if (cbs != NULL && cbs->play_sfx != NULL) {
                cbs->play_sfx(0x8Eu, cbs->ctx);
            }
        }
        next_t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
        ew_w16(ewram, actorAddr + 0x20u, (u16)next_t);
        if (next_t < 0) {
            ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
        }
    } else if (sub == 0x14u) {
        /* sub_080C67D8 */
        s32 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x18u);
        }
    } else if (sub == 0x18u) {
        /* sub_080C6802 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs != NULL && cbs->unreserve_and_snap != NULL) {
                cbs->unreserve_and_snap(actorAddr, col, row, 1u, cbs->ctx);
            }
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x1Cu);
        }
    } else if (sub == 0x1Cu) {
        /* sub_080C682E */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(actorAddr, 0x40u, cbs->ctx);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(actorAddr, 1u << 19, cbs->ctx);
            }
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x20u);
        }
    } else if (sub == 0x20u) {
        /* sub_080C657A (shared tail) */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* =========================================================================
 * NavBlack (T1=0x3B, RS 0x080C6850..0x080C6ED3, BM +0x0C)
 * ========================================================================= */

/* RS 0x080C6850, BM 0x080C685C: BN4_NAVBLACK */
u32 RomGbaNavBlackTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                              const struct RomGbaNaviDarkCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = BM_OFF(0x080C6874u, isBlueMoon);
    if (idx == 4u) target = BM_OFF(0x080C68CAu, isBlueMoon);
    else if (idx == 8u) target = BM_OFF(0x0801052Cu, isBlueMoon);
    if (cbs != NULL && cbs->dispatch != NULL) {
        cbs->dispatch(target, actorAddr, cbs->ctx);
    }
    if (cbs != NULL && cbs->post_step != NULL) {
        cbs->post_step(actorAddr, cbs->ctx); /* sub_080143FC */
    }
    return target;
}

/* RS 0x080C6874, BM 0x080C6880: NavBlack_Init */
void RomGbaNavBlackInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                        const struct RomGbaNaviDarkCbs *cbs) {
    if (cbs != NULL && cbs->sprite_load != NULL) {
        cbs->sprite_load(actorAddr, 0x80u, 8u, 0x14u, cbs->ctx);
    }
    if (cbs != NULL && cbs->sprite_pause_anim != NULL) {
        cbs->sprite_pause_anim(actorAddr, cbs->ctx);
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (cbs != NULL && cbs->sprite_set_anim_alt != NULL) {
        cbs->sprite_set_anim_alt(actorAddr, 0u, cbs->ctx);
    }
    if (cbs != NULL && cbs->sprite_iwram_call != NULL) {
        cbs->sprite_iwram_call(actorAddr, cbs->ctx);
    }
    if (cbs != NULL && cbs->sprite_set_palette != NULL) {
        cbs->sprite_set_palette(actorAddr, 2u, cbs->ctx);
    }
    if (cbs != NULL && cbs->init_facing_and_flip != NULL) {
        cbs->init_facing_and_flip(actorAddr, cbs->ctx);
    }
    if (cbs != NULL && cbs->init_collision != NULL) {
        if (!cbs->init_collision(actorAddr, cbs->ctx)) {
            if (cbs->object_delete != NULL) cbs->object_delete(actorAddr, cbs->ctx);
            return;
        }
    }
    if (cbs != NULL && cbs->setup_collision_box != NULL) {
        cbs->setup_collision_box(actorAddr, 1u, 2u, 3u, cbs->ctx);
    }
    if (cbs != NULL && cbs->set_status_bits != NULL) {
        cbs->set_status_bits(actorAddr, 1u << 23, cbs->ctx);
    }
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaNavBlackUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080C68CA, BM 0x080C68D6: NavBlack_Update */
void RomGbaNavBlackUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviDarkCbs *cbs) {
    (void)ewram;
    if (cbs != NULL && cbs->navi_prestep != NULL) {
        cbs->navi_prestep(actorAddr, cbs->ctx);
    }
    if (cbs != NULL && cbs->navi_runner != NULL) {
        cbs->navi_runner(actorAddr, BM_OFF(0x080C68E0u, isBlueMoon), cbs->ctx);
    }
    if (cbs != NULL && cbs->collision_present != NULL) {
        cbs->collision_present(actorAddr, cbs->ctx);
    }
}

/* Internal helper: RS 0x080C6A24, BM 0x080C6A30 — start NavBlack teleport to (col, row) */
static void navblack_start_teleport(u8 *ewram, u32 actorAddr, u8 col, u8 row,
                                    const struct RomGbaNaviDarkCbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    ew_w8(ewram, ai + 4u, col);
    ew_w8(ewram, ai + 5u, row);
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    RomGbaNavBlackState8Teleport(ewram, actorAddr, cbs);
    ew_w8(ewram, ai + 0u, 0u);
    ew_w16(ewram, ai + 2u, 0u);
}

/* RS 0x080C690C, BM 0x080C6918: NavBlack_Decision
 * Inlines sub_080C6938/080C6950 (case 0), sub_080C69D0 (case 4), sub_080C69E4 (case 8),
 * sub_080C69F0 (case 12), sub_080C6A04 (case 16), and sub_080C6A24. */
void RomGbaNavBlackDecision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    u8 sub = ew_r8(ewram, ai + 0u);

    if (sub == 0u) {
        /* sub_080C6938 -> sub_080C6950 (1-entry table on ai[1] == 0) */
        if (ew_r8(ewram, ai + 1u) == 0u) {
            u8 moves = ew_r8(ewram, ai + 9u);
            if (moves < 5u) {
                u32 rng = (cbs != NULL && cbs->rng != NULL) ? cbs->rng(cbs->ctx) : 0u;
                u32 inc = rng & 3u;
                u32 status;
                u8 next_sub;
                if (inc == 3u) inc = 0u;
                inc += 1u;
                ew_w8(ewram, ai + 9u, (u8)(moves + inc));
                status = (cbs != NULL && cbs->get_status_bits != NULL)
                             ? cbs->get_status_bits(actorAddr, cbs->ctx)
                             : 0u;
                if ((status & (1u << 14)) != 0u) next_sub = 8u;
                else if ((status & 0x0000A000u) != 0u) next_sub = 0x0Cu;
                else next_sub = 4u;
                ew_w8(ewram, ai + 0u, next_sub);
                ew_w16(ewram, ai + 2u, 0u);
            } else {
                u8 atk_cnt = ew_r8(ewram, ai + 8u);
                ew_w8(ewram, ai + 9u, 0u);
                if (atk_cnt < 2u) {
                    /* ROM quirk at 0x080C69A2: calls RNG, computes (rng&1)+1 in r0,
                     * then overwrites r0 with ai[8] and adds r1 (=1)! */
                    if (cbs != NULL && cbs->rng != NULL) (void)cbs->rng(cbs->ctx);
                    ew_w8(ewram, ai + 8u, (u8)(atk_cnt + 1u));
                    ew_w8(ewram, actorAddr + 9u, 0x0Au);
                    ew_w16(ewram, actorAddr + 0x0Au, 0u);
                } else {
                    u32 p;
                    ew_w8(ewram, ai + 8u, 0u);
                    p = (cbs != NULL && cbs->pick_widesword_panel != NULL)
                            ? cbs->pick_widesword_panel(actorAddr, cbs->ctx) /* sub_080BB8FC */
                            : 0u;
                    if (p != 0u) {
                        ew_w8(ewram, actorAddr + 9u, 9u);
                        ew_w16(ewram, actorAddr + 0x0Au, 0u);
                    }
                }
            }
        }
    } else if (sub == 4u) {
        /* sub_080C69D0 */
        u32 p = (cbs != NULL && cbs->pick_panel_normal != NULL)
                    ? cbs->pick_panel_normal(actorAddr, cbs->ctx)
                    : 0u;
        u8 col = (p != 0u) ? (u8)(p & 0xFFu) : ew_r8(ewram, actorAddr + 0x12u);
        u8 row = (p != 0u) ? (u8)((p >> 8) & 0xFFu) : ew_r8(ewram, actorAddr + 0x13u);
        navblack_start_teleport(ewram, actorAddr, col, row, cbs);
    } else if (sub == 8u) {
        /* sub_080C69E4 */
        navblack_start_teleport(ewram, actorAddr,
                                ew_r8(ewram, actorAddr + 0x12u),
                                ew_r8(ewram, actorAddr + 0x13u), cbs);
    } else if (sub == 0x0Cu) {
        /* sub_080C69F0 */
        u32 p = (cbs != NULL && cbs->pick_panel_blind != NULL)
                    ? cbs->pick_panel_blind(actorAddr, cbs->ctx)
                    : 0u;
        u8 col = (p != 0u) ? (u8)(p & 0xFFu) : ew_r8(ewram, actorAddr + 0x12u);
        u8 row = (p != 0u) ? (u8)((p >> 8) & 0xFFu) : ew_r8(ewram, actorAddr + 0x13u);
        navblack_start_teleport(ewram, actorAddr, col, row, cbs);
    } else if (sub == 0x10u) {
        /* sub_080C6A04 */
        if (cbs != NULL && cbs->use_held_chip != NULL) {
            cbs->use_held_chip(actorAddr, cbs->ctx); /* sub_080B54B4 */
        }
        ew_w8(ewram, ai + 0u, 0u);
        ew_w16(ewram, ai + 2u, 0u);
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w8(ewram, actorAddr + 0x0Au, 0u);
        ew_w8(ewram, actorAddr + 0x0Bu, 3u);
    }
}

/* RS 0x080C6A40, BM 0x080C6A4C: NavBlack_State7_Wait */
void RomGbaNavBlackState7Wait(u8 *ewram, u32 actorAddr) {
    s32 t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080C6A54, BM 0x080C6A60: NavBlack_State8_Teleport
 * Sub-states: 0=sub_080C6A78, 4=sub_080C6AC4, 8=sub_080C6B02, 12=sub_080C6B44. */
void RomGbaNavBlackState8Teleport(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);

    if (sub == 0u) {
        /* sub_080C6A78 */
        if (cbs != NULL && cbs->can_move != NULL && cbs->can_move(actorAddr, cbs->ctx) != 0u) {
            u32 ai = actorAddr + 0x78u;
            u8 col = ew_r8(ewram, ai + 4u);
            u8 row = ew_r8(ewram, ai + 5u);
            if (cbs->set_status_bits != NULL) cbs->set_status_bits(actorAddr, 0x40u, cbs->ctx);
            ew_w8(ewram, actorAddr + 0x14u, col);
            ew_w8(ewram, actorAddr + 0x15u, row);
            if (cbs->reserve_panel != NULL) cbs->reserve_panel(actorAddr, col, row, cbs->ctx);
            if (cbs->spawn_panel_fx != NULL) {
                cbs->spawn_panel_fx(actorAddr, col, row, 0x16u << 16, 0x14u, cbs->ctx);
            }
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        /* sub_080C6AC4 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs != NULL && cbs->spawn_world_fx != NULL) {
                cbs->spawn_world_fx(actorAddr,
                                    ew_r32(ewram, actorAddr + 0x34u),
                                    ew_r32(ewram, actorAddr + 0x38u),
                                    ew_r32(ewram, actorAddr + 0x3Cu) + (0x10u << 16),
                                    0x13u, cbs->ctx);
            }
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs != NULL && cbs->unreserve_and_snap != NULL) {
                cbs->unreserve_and_snap(actorAddr, col, row, 1u, cbs->ctx);
            }
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        /* sub_080C6B02 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 status;
            u32 extra = 0u;
            u8 ti = dark_tier_idx(ewram, actorAddr);
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(actorAddr, 0x40u, cbs->ctx);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(actorAddr, 1u << 19, cbs->ctx);
            }
            status = (cbs != NULL && cbs->get_status_bits != NULL)
                         ? cbs->get_status_bits(actorAddr, cbs->ctx)
                         : 0u;
            if ((status & 0x0000A000u) != 0u) extra = 0x28u;
            ew_w16(ewram, actorAddr + 0x20u, (u16)(kNavBlackTeleWait[ti] + extra));
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        /* sub_080C6B44 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C6B5C, BM 0x080C6B68: NavBlack_State9_WideSword
 * 6 sub-states: 080C6B88, 080C6BE0, 080C6C1E, 080C6C40, 080C6C54, 080C6CEC. */
void RomGbaNavBlackState9WideSword(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);

    if (sub == 0u) {
        /* sub_080C6B88 */
        u32 p = (cbs != NULL && cbs->pick_widesword_panel != NULL)
                    ? cbs->pick_widesword_panel(actorAddr, cbs->ctx)
                    : 0u;
        if (p != 0u) {
            u32 ai = actorAddr + 0x78u;
            u8 col = (u8)(p & 0xFFu);
            u8 row = (u8)((p >> 8) & 0xFFu);
            ew_w8(ewram, ai + 4u, col);
            ew_w8(ewram, ai + 5u, row);
            if (cbs->can_move != NULL && cbs->can_move(actorAddr, cbs->ctx) != 0u) {
                if (cbs->set_status_bits != NULL) cbs->set_status_bits(actorAddr, 0x40u, cbs->ctx);
                ew_w8(ewram, actorAddr + 0x14u, col);
                ew_w8(ewram, actorAddr + 0x15u, row);
                if (cbs->reserve_panel != NULL) cbs->reserve_panel(actorAddr, col, row, cbs->ctx);
                if (cbs->spawn_panel_fx != NULL) {
                    cbs->spawn_panel_fx(actorAddr, col, row, 0x16u << 16, 0x14u, cbs->ctx);
                }
                ew_w16(ewram, actorAddr + 0x20u, 3u);
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
                return;
            }
        }
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else if (sub == 4u) {
        /* sub_080C6BE0 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs != NULL && cbs->spawn_world_fx != NULL) {
                cbs->spawn_world_fx(actorAddr,
                                    ew_r32(ewram, actorAddr + 0x34u),
                                    ew_r32(ewram, actorAddr + 0x38u),
                                    ew_r32(ewram, actorAddr + 0x3Cu) + (0x10u << 16),
                                    0x13u, cbs->ctx);
            }
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs != NULL && cbs->unreserve_and_snap != NULL) {
                cbs->unreserve_and_snap(actorAddr, col, row, 1u, cbs->ctx);
            }
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        /* sub_080C6C1E */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(actorAddr, 0x40u, cbs->ctx);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(actorAddr, 1u << 19, cbs->ctx);
            }
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        /* sub_080C6C40 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        /* sub_080C6C54 */
        u16 t;
        s32 next_t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, actorAddr + 0x20u, 0x29u);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        t = ew_r16(ewram, actorAddr + 0x20u);
        if (t == 0x20u) {
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(actorAddr, 0x0Au, cbs->ctx);
            }
        } else if (t == 0x15u) {
            if (cbs != NULL && cbs->spawn_charge_fx != NULL) {
                cbs->spawn_charge_fx(actorAddr, 3u, actorAddr + 0x4Cu, cbs->ctx);
            }
        } else if (t == 0x0Cu) {
            u8 ti = dark_tier_idx(ewram, actorAddr);
            u32 dmg_word = (0x1Eu << 16) + kNavBlackWideSwordDmg[ti];
            s32 facing = (cbs != NULL && cbs->get_facing_sign != NULL)
                             ? cbs->get_facing_sign(actorAddr, cbs->ctx)
                             : -1;
            u8 tgt_c = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + facing);
            u8 tgt_r = ew_r8(ewram, actorAddr + 0x13u);
            u32 fx_id = 0x4Bu | ((u32)ew_r8(ewram, actorAddr + 0x16u) << 8);
            if (cbs != NULL && cbs->spawn_sword_hitbox != NULL) {
                cbs->spawn_sword_hitbox(actorAddr, tgt_c, tgt_r, 0x0705FF06u, dmg_word, 3u,
                                        0x10u << 16, cbs->ctx); /* sub_080CD7E2 */
            }
            if (cbs != NULL && cbs->spawn_panel_fx != NULL) {
                cbs->spawn_panel_fx(actorAddr, tgt_c, tgt_r, 0x10u << 16, fx_id, cbs->ctx);
            }
            if (cbs != NULL && cbs->play_sfx != NULL) {
                cbs->play_sfx(0x8Eu, cbs->ctx);
            }
        }
        next_t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
        ew_w16(ewram, actorAddr + 0x20u, (u16)next_t);
        if (next_t < 0) {
            ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
        }
    } else if (sub == 0x14u) {
        /* sub_080C6CEC */
        s32 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w8(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, actorAddr + 0x0Bu, 3u);
        }
    }
}

/* RS 0x080C6D1E, BM 0x080C6D2A: NavBlack_State10_Bomb
 * 5 sub-states: 080C6D44, 080C6DB0, 080C6DEE, 080C6E0C, 080C6EA4. */
void RomGbaNavBlackState10Bomb(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);

    if (sub == 0u) {
        /* sub_080C6D44 */
        u32 status = (cbs != NULL && cbs->get_status_bits != NULL)
                         ? cbs->get_status_bits(actorAddr, cbs->ctx)
                         : 0u;
        u32 p = 0u;
        u8 col, row;
        u32 ai = actorAddr + 0x78u;
        if ((status & (1u << 14)) == 0u && cbs != NULL && cbs->pick_panel_blind != NULL) {
            p = cbs->pick_panel_blind(actorAddr, cbs->ctx);
        }
        col = (p != 0u) ? (u8)(p & 0xFFu) : ew_r8(ewram, actorAddr + 0x12u);
        row = (p != 0u) ? (u8)((p >> 8) & 0xFFu) : ew_r8(ewram, actorAddr + 0x13u);
        ew_w8(ewram, ai + 4u, col);
        ew_w8(ewram, ai + 5u, row);
        if (cbs != NULL && cbs->can_move != NULL && cbs->can_move(actorAddr, cbs->ctx) != 0u) {
            if (cbs->set_status_bits != NULL) cbs->set_status_bits(actorAddr, 0x40u, cbs->ctx);
            ew_w8(ewram, actorAddr + 0x14u, col);
            ew_w8(ewram, actorAddr + 0x15u, row);
            if (cbs->reserve_panel != NULL) cbs->reserve_panel(actorAddr, col, row, cbs->ctx);
            if (cbs->spawn_panel_fx != NULL) {
                cbs->spawn_panel_fx(actorAddr, col, row, 0x16u << 16, 0x14u, cbs->ctx);
            }
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w8(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, actorAddr + 0x0Bu, 3u);
        }
    } else if (sub == 4u) {
        /* sub_080C6DB0 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs != NULL && cbs->spawn_world_fx != NULL) {
                cbs->spawn_world_fx(actorAddr,
                                    ew_r32(ewram, actorAddr + 0x34u),
                                    ew_r32(ewram, actorAddr + 0x38u),
                                    ew_r32(ewram, actorAddr + 0x3Cu) + (0x10u << 16),
                                    0x13u, cbs->ctx);
            }
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs != NULL && cbs->unreserve_and_snap != NULL) {
                cbs->unreserve_and_snap(actorAddr, col, row, 1u, cbs->ctx);
            }
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        /* sub_080C6DEE */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(actorAddr, 0x40u, cbs->ctx);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(actorAddr, 1u << 19, cbs->ctx);
            }
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        /* sub_080C6E0C */
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            if (cbs != NULL && cbs->spawn_charge_fx != NULL) {
                cbs->spawn_charge_fx(actorAddr, 4u, actorAddr + 0x4Cu, cbs->ctx);
            }
            if (cbs != NULL && cbs->play_sfx != NULL) {
                cbs->play_sfx(0x90u, cbs->ctx);
            }
            ew_w16(ewram, actorAddr + 0x20u, 0u);
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(actorAddr, 0x0Au, cbs->ctx);
            }
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        t = ew_r16(ewram, actorAddr + 0x20u);
        if (t == 9u) {
            u32 status = (cbs != NULL && cbs->get_status_bits != NULL)
                             ? cbs->get_status_bits(actorAddr, cbs->ctx)
                             : 0u;
            u32 tgt = 0u;
            u32 target_word;
            u32 x, y, z, dmg_word;
            u8 ti = dark_tier_idx(ewram, actorAddr);
            if ((status & 0x0000A000u) != 0u) {
                if (cbs != NULL && cbs->pick_random_enemy_panel != NULL) {
                    tgt = cbs->pick_random_enemy_panel(actorAddr, cbs->ctx); /* sub_080B9232 */
                }
            } else {
                if (cbs != NULL && cbs->get_player_panel != NULL) {
                    tgt = cbs->get_player_panel(actorAddr, cbs->ctx); /* sub_0800A192 */
                }
            }
            target_word = ((tgt & 0xFFFFu) << 16);
            /* ROM quirk at 0x080C6E58: calls sub_0800AB88, multiplies by 4 into r0,
             * then overwrites r0 with actor.x and adds r1 (= 4 << 16 = 0x40000). */
            if (cbs != NULL && cbs->get_facing_sign != NULL) {
                (void)cbs->get_facing_sign(actorAddr, cbs->ctx);
            }
            x = ew_r32(ewram, actorAddr + 0x34u) + (4u << 16);
            y = ew_r32(ewram, actorAddr + 0x38u);
            z = ew_r32(ewram, actorAddr + 0x3Cu) + (0x30u << 16);
            dmg_word = (0x1Eu << 16) + kNavBlackBombDmg[ti];
            if (cbs != NULL && cbs->spawn_bomb != NULL) {
                cbs->spawn_bomb(actorAddr, x, y, z, target_word, dmg_word, cbs->ctx); /* sub_080D3A3C */
            }
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) + 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if ((s32)(s16)t >= 0x15) {
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        /* sub_080C6EA4 */
        s32 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 5u);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        t = (s32)ew_r16(ewram, actorAddr + 0x20u) - 1;
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w8(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, actorAddr + 0x0Bu, 3u);
        }
    }
}
