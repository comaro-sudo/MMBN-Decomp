/*
 * ROM-traced C99 for Tournament Navi Bosses Set 5 (cprep33f):
 *   - KendoMan (T1=0x2D, IDs 0xD4..0xD7, RS 0x080C1B54..0x080C278F, BM = RS + 0x0C)
 *   - VideoMan (T1=0x2F, IDs 0xD8..0xDB, RS 0x080C2A9C..0x080C3233, BM = RS + 0x0C)
 *
 * All memory accesses use EWRAM helpers from core_ewram_rom.h.
 * Display shadow check (VideoMan): VideoMan's AI block (0x080C2A9C..0x080C3233)
 * does NOT write 0x0200B150 or 0x0200A220 directly; tape FF/RW visuals are
 * handled by the spawned effect object (sub_080E83E0).
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

#define BM_OFF(rs, is_bm) ((rs) + ((is_bm) ? 0x0Cu : 0u))

/* =========================================================================
 * KendoMan (RS 0x080C1B54..0x080C278F, BM = RS + 0x0C)
 * ========================================================================= */

/* dat_080C1FF4 (BM 0x080C2000): State 13 post-teleport wait frames per tier */
static const u8 kKendoTeleWait13[4] = { 0x14u, 0x14u, 0x14u, 0x14u };
/* dat_080C2294 (BM 0x080C22A0): Counter StepSlash damage per tier */
static const u8 kKendoCounterDmg[4] = { 20u, 40u, 60u, 100u };
/* dat_080C2384 (BM 0x080C2390): Men-Strike damage per tier */
static const u8 kKendoMenDmg[4] = { 40u, 80u, 120u, 200u };
/* dat_080C258C (BM 0x080C2598): KendoMasters clone spawn interval per tier */
static const u8 kKendoMasterInterval[4] = { 24u, 24u, 24u, 24u };
/* dat_080C2594 (BM 0x080C25A0): KendoMasters clone count per tier */
static const u8 kKendoMasterCount[4] = { 9u, 11u, 13u, 15u };
/* dat_080C2618 (BM 0x080C2624): KendoMasters spawned clone damage per tier */
static const u8 kKendoMasterCloneDmg[4] = { 20u, 30u, 40u, 50u };
/* dat_080C2788 (BM 0x080C2794): KendoMasters self-slash damage per tier */
static const u8 kKendoMasterSelfDmg[4] = { 20u, 30u, 40u, 50u };

static u8 kendo_tier(const u8 *ewram, u32 actorAddr) {
    u8 t = ew_r8(ewram, actorAddr + 4u);
    return (t < 4u) ? t : 3u;
}

static void kendo_spawn_afterimage(const u8 *ewram, u32 actorAddr, u32 dur,
                                   const struct RomGbaNaviBoss5Cbs *cbs) {
    /* sub_080C20D0 (BM 0x080C20DC) */
    if (cbs != NULL && cbs->spawn_obj != NULL) {
        u32 r4 = (((u32)ew_r8(ewram, actorAddr + 0x16u) << 24) |
                  ((u32)ew_r8(ewram, actorAddr + 0x10u) << 16) |
                  (0x0Du << 8) | 8u);
        u32 x = ew_r32(ewram, actorAddr + 0x34u);
        u32 y = ew_r32(ewram, actorAddr + 0x38u);
        u32 z = ew_r32(ewram, actorAddr + 0x3Cu);
        cbs->spawn_obj(cbs->ctx, 0x080E5020u, actorAddr, r4, x, y, z, 0x00010000u + dur);
    }
}

static void kendo_return_to_reserve(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss5Cbs *cbs) {
    /* sub_080C22AE (BM 0x080C22BA) */
    if (cbs != NULL && cbs->spawn_fx != NULL) {
        cbs->spawn_fx(cbs->ctx, actorAddr, 0x14u);
    }
    ew_w16(ewram, actorAddr + 0x20u, 3u);
    if (cbs != NULL && cbs->clear_status_bits != NULL) {
        cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
    }
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
    RomGbaKendoManState8Teleport(ewram, actorAddr, 0u, cbs);
}

/* RS 0x080C1B54, BM 0x080C1B60: BN4_KENDOMAN */
u32 RomGbaKendoManTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                              const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = BM_OFF(0x080C1B78u, isBlueMoon);
    if (idx == 4u) {
        target = BM_OFF(0x080C1BCEu, isBlueMoon);
    } else if (idx == 8u) {
        target = 0x08010F60u;
    }
    if (cbs != NULL && cbs->dispatch != NULL) {
        cbs->dispatch(cbs->ctx, target, actorAddr);
    }
    if (cbs != NULL && cbs->after_step != NULL) {
        cbs->after_step(cbs->ctx, actorAddr);
    }
    return target;
}

/* RS 0x080C1B78, BM 0x080C1B84: KendoMan_Init */
void RomGbaKendoManInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                        const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 pal = (ew_r8(ewram, actorAddr + 4u) == 3u) ? 3u : 0u;
    u32 ok = 1u;
    if (cbs != NULL && cbs->sprite_init != NULL) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 8u, 0x0Du, pal);
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (ok == 0u) {
        if (cbs != NULL && cbs->delete_obj != NULL) {
            cbs->delete_obj(cbs->ctx, actorAddr);
        }
        return;
    }
    if (cbs != NULL && cbs->coll_init != NULL) {
        cbs->coll_init(cbs->ctx, actorAddr, 1u, 2u, 3u);
    }
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaKendoManUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080C1BCE, BM 0x080C1BDA: KendoMan_Update */
void RomGbaKendoManUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviBoss5Cbs *cbs) {
    (void)ewram;
    if (cbs != NULL && cbs->navi_prestep != NULL) {
        cbs->navi_prestep(cbs->ctx, actorAddr);
    }
    if (cbs != NULL && cbs->navi_runner != NULL) {
        cbs->navi_runner(cbs->ctx, actorAddr, BM_OFF(0x080C1BE4u, isBlueMoon));
    }
    if (cbs != NULL && cbs->collision_present != NULL) {
        cbs->collision_present(cbs->ctx, actorAddr);
    }
}

/* RS 0x080C1C1C, BM 0x080C1C28: KendoMan_State3_Flinch */
void RomGbaKendoManState3Flinch(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss5Cbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        if (cbs != NULL && cbs->coll_region_set != NULL) {
            cbs->coll_region_set(cbs->ctx, actorAddr, 1u, 2u, 3u);
        }
    }
    if (cbs != NULL && cbs->generic_state != NULL) {
        cbs->generic_state(cbs->ctx, 0x08010E88u, actorAddr);
    }
}

/* RS 0x080C1C34, BM 0x080C1C40: KendoMan_State5_Cleanup */
void RomGbaKendoManState5Cleanup(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss5Cbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        u32 saved = ew_r32(ewram, actorAddr + 0x74u);
        if (saved != 0u) {
            if (cbs != NULL && cbs->unreserve_panel != NULL) {
                cbs->unreserve_panel(cbs->ctx, actorAddr,
                                     (u8)(saved & 0xFFu),
                                     (u8)((saved >> 8) & 0xFFu));
            }
            ew_w32(ewram, actorAddr + 0x74u, 0u);
        }
    }
    if (cbs != NULL && cbs->generic_state != NULL) {
        cbs->generic_state(cbs->ctx, 0x08010FAEu, actorAddr);
    }
}

/* RS 0x080C1DDE / 0x080C1DEA, BM +0x0C: KendoMan_CheckPanel */
u32 RomGbaKendoManCheckPanel(const u8 *ewram, u32 actorAddr, u8 col, u8 row,
                             u8 useOwnSide, const struct RomGbaNaviBoss5Cbs *cbs) {
    (void)ewram;
    if (cbs != NULL && cbs->panel_check != NULL) {
        u32 r2 = useOwnSide ? 0x30u : 0x10u;
        u32 r3 = useOwnSide ? 0x0F880080u : 0x03800000u;
        return cbs->panel_check(cbs->ctx, actorAddr, col, row, r2, r3);
    }
    return 0u;
}

/* RS 0x080C1D28, BM 0x080C1D34: KendoMan_ChooseSlide */
void RomGbaKendoManChooseSlide(u8 *ewram, u32 actorAddr,
                               const struct RomGbaNaviBoss5Cbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    u32 st = (cbs != NULL && cbs->get_status != NULL)
                 ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    u8 dstCol = 0u, dstRow = 0u;
    u32 found = 0u;

    if ((st & (1u << 0x0Eu)) == 0u) {
        if ((st & 0x0000A000u) != 0u) {
            if (cbs != NULL && cbs->pick_move_panel != NULL) {
                found = cbs->pick_move_panel(cbs->ctx, 0x080C1DB0u, actorAddr, &dstCol, &dstRow);
            }
        } else if (cbs != NULL && cbs->pick_move_panel != NULL) {
            found = cbs->pick_move_panel(cbs->ctx, 0x080C1DB4u, actorAddr, &dstCol, &dstRow);
            if (found == 0u) {
                found = cbs->pick_move_panel(cbs->ctx, 0x080C1DC1u, actorAddr, &dstCol, &dstRow);
            }
            if (found == 0u) {
                found = cbs->pick_move_panel(cbs->ctx, 0x080C1DC4u, actorAddr, &dstCol, &dstRow);
            }
        }
    }

    if (found == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else {
        ew_w8(ewram, ai + 4u, dstCol);
        ew_w8(ewram, ai + 5u, dstRow);
        ew_w8(ewram, actorAddr + 9u, 0x0Au);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        RomGbaKendoManState10DashSlide(ewram, actorAddr, cbs);
    }
}

/* RS 0x080C1C56 (0x080C1C70 / 0x080C1C8C / 0x080C1D1C), BM +0x0C: KendoMan_Decision */
void RomGbaKendoManDecision(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss5Cbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    if (ew_r8(ewram, ai + 1u) == 4u) {
        /* sub_080C1D1C */
        RomGbaKendoManChooseSlide(ewram, actorAddr, cbs);
        ew_w8(ewram, ai + 1u, 0u);
        return;
    }

    /* sub_080C1C8C: sync contact damage [coll+5] with [actor+0x2E] */
    {
        u32 coll = ew_r32(ewram, actorAddr + 0x54u);
        if (coll >= 0x02000000u && coll + 6u <= 0x02040000u) {
            u16 atk = ew_r16(ewram, actorAddr + 0x2Eu);
            if ((u8)atk != ew_r8(ewram, coll + 5u)) {
                ew_w8(ewram, coll + 5u, (u8)atk);
            }
        }
    }

    /* Every >= 8 attacks, if panel (5,2) is valid -> State 13 (KendoMasters) */
    if (ew_r8(ewram, ai + 9u) >= 8u &&
        RomGbaKendoManCheckPanel(ewram, actorAddr, 5u, 2u, 1u, cbs) != 0u) {
        ew_w8(ewram, actorAddr + 9u, 0x0Du);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        ew_w8(ewram, ai + 9u, 0u);
        return;
    }

    if (ew_r8(ewram, ai + 8u) >= 2u) {
        s32 dir = (cbs != NULL && cbs->facing_dir != NULL)
                      ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
        u8 frontCol = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
        u8 curRow = ew_r8(ewram, actorAddr + 0x13u);
        u32 frontHit = (cbs != NULL && cbs->has_enemy_at != NULL)
                           ? cbs->has_enemy_at(cbs->ctx, actorAddr, frontCol, curRow) : 0u;
        if (frontHit != 0u) {
            ew_w8(ewram, actorAddr + 9u, 0x0Bu);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u));
            ew_w8(ewram, ai + 8u, 0u);
            return;
        }
        {
            u8 pCol = 0u, pRow = 0u;
            if (cbs != NULL && cbs->enemy_player_panel != NULL) {
                cbs->enemy_player_panel(cbs->ctx, actorAddr, &pCol, &pRow);
            }
            if (pRow == curRow) {
                ew_w8(ewram, actorAddr + 9u, 0x0Cu);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u));
                ew_w8(ewram, ai + 8u, 0u);
                return;
            }
        }
    }

    /* Default: State 9 (Counter stance) and queue slide next */
    ew_w8(ewram, actorAddr + 9u, 9u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    ew_w8(ewram, ai + 1u, 4u);
    ew_w8(ewram, ai + 8u, (u8)(ew_r8(ewram, ai + 8u) + 1u));
}

/* RS 0x080C1EF0, BM 0x080C1EFC: KendoMan_State7_Wait */
void RomGbaKendoManState7Wait(u8 *ewram, u32 actorAddr) {
    s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080C1F04 (0x080C1F24 / 0x080C1F70 / 0x080C1FB4), BM +0x0C: KendoMan_State8_Teleport */
void RomGbaKendoManState8Teleport(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                                  const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    (void)isBlueMoon;
    if (sub == 0u) {
        /* sub_080C1F24 */
        u32 canMove = (cbs != NULL && cbs->can_move != NULL)
                          ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (canMove == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        if (cbs != NULL && cbs->set_status_bits != NULL) {
            cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        }
        {
            u32 ai = actorAddr + 0x78u;
            u8 c = ew_r8(ewram, ai + 4u);
            u8 r = ew_r8(ewram, ai + 5u);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs != NULL && cbs->reserve_panel != NULL) {
                cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            }
        }
        if (cbs != NULL && cbs->spawn_fx != NULL) {
            cbs->spawn_fx(cbs->ctx, actorAddr, 0x14u);
        }
        ew_w16(ewram, actorAddr + 0x20u, 3u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        /* sub_080C1F70 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u);
            u8 r = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs != NULL && cbs->spawn_fx != NULL) {
                cbs->spawn_fx(cbs->ctx, actorAddr, 0x13u);
            }
            if (cbs != NULL && cbs->show_collision != NULL) {
                cbs->show_collision(cbs->ctx, actorAddr, 1u);
            }
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs != NULL && cbs->unreserve_panel != NULL) {
                cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            }
            if (cbs != NULL && cbs->snap_to_panel != NULL) {
                cbs->snap_to_panel(cbs->ctx, actorAddr);
            }
            if (cbs != NULL && cbs->update_occupant != NULL) {
                cbs->update_occupant(cbs->ctx, actorAddr);
            }
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        /* sub_080C1FB4 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 curState = ew_r8(ewram, actorAddr + 9u);
            if (curState != 0x0Du) {
                if (cbs != NULL && cbs->clear_status_bits != NULL) {
                    cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                }
                if (cbs != NULL && cbs->set_status_bits != NULL) {
                    cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
                }
                ew_w8(ewram, actorAddr + 9u, 6u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            } else {
                ew_w16(ewram, actorAddr + 0x20u, kKendoTeleWait13[kendo_tier(ewram, actorAddr)]);
                ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
            }
        }
    }
}

/* RS 0x080C1FF8 (0x080C2014 / 0x080C2070), BM +0x0C: KendoMan_State10_DashSlide */
void RomGbaKendoManState10DashSlide(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        /* sub_080C2014 */
        u32 canMove = (cbs != NULL && cbs->can_move != NULL)
                          ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (canMove == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        if (cbs != NULL && cbs->set_status_bits != NULL) {
            cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        }
        {
            u32 ai = actorAddr + 0x78u;
            u8 c = ew_r8(ewram, ai + 4u);
            u8 r = ew_r8(ewram, ai + 5u);
            s32 dc = (s32)c - (s32)ew_r8(ewram, actorAddr + 0x12u);
            s32 dr = (s32)r - (s32)ew_r8(ewram, actorAddr + 0x13u);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs != NULL && cbs->reserve_panel != NULL) {
                cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            }
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w32(ewram, actorAddr + 0x40u, (u32)(dc * 0x00040000));
            ew_w32(ewram, actorAddr + 0x44u, (u32)(dr * 0x00026666));
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
            /* Note: ROM calls sub_080C1F70 here (timer 10 -> 9, non-zero so no-op) */
            ew_w16(ewram, actorAddr + 0x20u, 9u);
        }
    } else if (sub == 4u) {
        /* sub_080C2070 */
        u16 t = ew_r16(ewram, actorAddr + 0x20u);
        if ((t & 3u) == 0u) {
            kendo_spawn_afterimage(ewram, actorAddr, 8u, cbs);
        }
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
        if (cbs != NULL && cbs->update_panel_from_pos != NULL) {
            cbs->update_panel_from_pos(cbs->ctx, actorAddr);
        }
        if (cbs != NULL && cbs->update_occupant != NULL) {
            cbs->update_occupant(cbs->ctx, actorAddr);
        }
        t = (u16)(t - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u);
            u8 r = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs != NULL && cbs->unreserve_panel != NULL) {
                cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            }
            if (cbs != NULL && cbs->snap_to_panel != NULL) {
                cbs->snap_to_panel(cbs->ctx, actorAddr);
            }
            if (cbs != NULL && cbs->update_occupant != NULL) {
                cbs->update_occupant(cbs->ctx, actorAddr);
            }
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            }
            ew_w16(ewram, actorAddr + 0x20u, 5u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C2100 (0x080C2124 / 0x080C21A0 / 0x080C2214 / 0x080C2298), BM +0x0C */
void RomGbaKendoManState9CounterSlash(u8 *ewram, u32 actorAddr,
                                      const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        /* sub_080C2124 */
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            u32 r = (cbs != NULL && cbs->rng != NULL) ? cbs->rng(cbs->ctx) : 0u;
            if ((r & 1u) == 0u) {
                ew_w16(ewram, actorAddr + 0x20u, 5u);
                ew_w8(ewram, actorAddr + 9u, 7u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                return;
            }
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        }
        {
            u32 st = (cbs != NULL && cbs->get_status != NULL)
                         ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            if ((st & 0x0000E000u) == 0u) {
                u8 pCol = 0u, pRow = 0u;
                if (cbs != NULL && cbs->enemy_player_panel != NULL) {
                    cbs->enemy_player_panel(cbs->ctx, actorAddr, &pCol, &pRow);
                }
                if (pRow == ew_r8(ewram, actorAddr + 0x13u)) {
                    u32 triggered = (cbs != NULL && cbs->check_counter_trigger != NULL)
                                        ? cbs->check_counter_trigger(cbs->ctx, actorAddr) : 0u;
                    if (triggered != 0u) {
                        ew_w16(ewram, actorAddr + 0x0Au, 4u);
                        if (cbs != NULL && cbs->play_sfx != NULL) {
                            cbs->play_sfx(cbs->ctx, 0xBEu);
                        }
                        ew_w8(ewram, actorAddr + 0x10u, 3u);
                        return;
                    }
                }
            }
        }
        {
            u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                ew_w8(ewram, actorAddr + 9u, 6u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
        }
    } else if (sub == 4u) {
        /* sub_080C21A0 */
        u32 canMove = (cbs != NULL && cbs->can_move != NULL)
                          ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (canMove == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        {
            u8 c0 = ew_r8(ewram, actorAddr + 0x12u);
            u8 r0 = ew_r8(ewram, actorAddr + 0x13u);
            u8 pCol = 1u, pRow = 1u;
            s32 oppDir = (ew_r8(ewram, actorAddr + 0x16u) ^ 1u) ? -1 : 1;
            u32 ai = actorAddr + 0x78u;
            u8 dstCol, dstRow;
            ew_w8(ewram, actorAddr + 0x14u, c0);
            ew_w8(ewram, actorAddr + 0x15u, r0);
            if (cbs != NULL && cbs->reserve_panel != NULL) {
                cbs->reserve_panel(cbs->ctx, actorAddr, c0, r0);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            }
            if (cbs != NULL && cbs->enemy_player_panel != NULL) {
                cbs->enemy_player_panel(cbs->ctx, actorAddr, &pCol, &pRow);
            }
            dstCol = (u8)((s32)pCol + oppDir);
            dstRow = pRow;
            ew_w8(ewram, ai + 4u, dstCol);
            ew_w8(ewram, ai + 5u, dstRow);
            ew_w16(ewram, actorAddr + 0x20u, 6u);
            ew_w32(ewram, actorAddr + 0x40u, (u32)(((s32)dstCol - (s32)c0) * 0x0006AAAB));
            ew_w32(ewram, actorAddr + 0x44u, (u32)(((s32)dstRow - (s32)r0) * 0x00040000));
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
            RomGbaKendoManState9CounterSlash(ewram, actorAddr, cbs);
        }
    } else if (sub == 8u) {
        /* sub_080C2214 */
        u16 t = ew_r16(ewram, actorAddr + 0x20u);
        if ((t & 1u) == 0u) {
            kendo_spawn_afterimage(ewram, actorAddr, 6u, cbs);
        }
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
        if (cbs != NULL && cbs->panel_check != NULL) {
            if (cbs->panel_check(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u),
                                 ew_r8(ewram, actorAddr + 0x13u), 0x10u, 0x03800000u) == 0u) {
                kendo_return_to_reserve(ewram, actorAddr, cbs);
                return;
            }
        }
        if (cbs != NULL && cbs->update_panel_from_pos != NULL) {
            cbs->update_panel_from_pos(cbs->ctx, actorAddr);
        }
        if (cbs != NULL && cbs->update_occupant != NULL) {
            cbs->update_occupant(cbs->ctx, actorAddr);
        }
        t = (u16)(t - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            s32 dir = (cbs != NULL && cbs->facing_dir != NULL)
                          ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actorAddr + 0x13u);
            u32 dmg = 0x00140000u + kKendoCounterDmg[kendo_tier(ewram, actorAddr)];
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr, col, row, 0x04050001u, dmg, 1u);
            }
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            }
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        /* sub_080C2298 */
        u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                       ? cbs->anim_status(cbs->ctx, actorAddr) : 0x80u;
        if ((anim & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            kendo_return_to_reserve(ewram, actorAddr, cbs);
        }
    }
}

/* RS 0x080C22DE (0x080C22F8 / 0x080C238C), BM +0x0C: KendoMan_State11_MenStrike */
void RomGbaKendoManState11MenStrike(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        /* sub_080C22F8 */
        s32 dir;
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            ew_w16(ewram, actorAddr + 0x20u, 8u);
        }
        dir = (cbs != NULL && cbs->facing_dir != NULL)
                  ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
        ew_w32(ewram, actorAddr + 0x34u,
               ew_r32(ewram, actorAddr + 0x34u) - (u32)(dir * 0x00040000));
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actorAddr + 0x13u);
            u32 dmg = 0x001E0000u + kKendoMenDmg[kendo_tier(ewram, actorAddr)];
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr, col, row, 0x0405FF04u, dmg, 1u);
            }
            if (cbs != NULL && cbs->spawn_fx != NULL) {
                cbs->spawn_fx(cbs->ctx, actorAddr, 0x17u);
            }
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            if (cbs != NULL && cbs->play_sfx != NULL) {
                cbs->play_sfx(cbs->ctx, 0x8Eu);
            }
            if (cbs != NULL && cbs->snap_to_panel != NULL) {
                cbs->snap_to_panel(cbs->ctx, actorAddr);
            }
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        }
    } else if (sub == 4u) {
        /* sub_080C238C */
        u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                       ? cbs->anim_status(cbs->ctx, actorAddr) : 0x80u;
        if ((anim & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C23AA (0x080C23C4 / 0x080C2470), BM +0x0C: KendoMan_State12_KoteCharge */
void RomGbaKendoManState12KoteCharge(u8 *ewram, u32 actorAddr,
                                     const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        /* sub_080C23C4 */
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            u32 st = (cbs != NULL && cbs->get_status != NULL)
                         ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            u32 canMove = (cbs != NULL && cbs->can_move != NULL)
                              ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
            if (canMove == 0u) {
                ew_w16(ewram, actorAddr + 0x20u, 0x14u);
                ew_w8(ewram, actorAddr + 9u, 7u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                return;
            }
            if ((st & 0x0000A000u) != 0u) {
                ew_w8(ewram, actorAddr + 0x78u + 1u, 4u);
                ew_w8(ewram, actorAddr + 9u, 6u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                return;
            }
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            return;
        }
        {
            u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                           ? cbs->anim_status(cbs->ctx, actorAddr) : 0x80u;
            u32 canMove = (cbs != NULL && cbs->can_move != NULL)
                              ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
            if ((anim & 0x80u) != 0u && canMove != 0u) {
                u32 coll = ew_r32(ewram, actorAddr + 0x54u);
                s32 dir = (cbs != NULL && cbs->facing_dir != NULL)
                              ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
                u8 c0 = ew_r8(ewram, actorAddr + 0x12u);
                u8 r0 = ew_r8(ewram, actorAddr + 0x13u);
                ew_w8(ewram, actorAddr + 0x10u, 6u);
                if (cbs != NULL && cbs->spawn_obj != NULL) {
                    cbs->spawn_obj(cbs->ctx, 0x080CD6E0u, actorAddr, 0x082Du, actorAddr + 0x4Cu, 0u, 0u, 0u);
                }
                if (coll >= 0x02000000u && coll + 6u <= 0x02040000u) {
                    ew_w8(ewram, coll + 5u, 0x1Eu);
                }
                ew_w32(ewram, actorAddr + 0x40u, (u32)(dir * 0x00080000));
                ew_w8(ewram, actorAddr + 0x14u, c0);
                ew_w8(ewram, actorAddr + 0x15u, r0);
                if (cbs != NULL && cbs->reserve_panel != NULL) {
                    cbs->reserve_panel(cbs->ctx, actorAddr, c0, r0);
                }
                if (cbs != NULL && cbs->set_status_bits != NULL) {
                    cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
                }
                if (cbs != NULL && cbs->set_counter_window != NULL) {
                    cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
                }
                if (cbs != NULL && cbs->coll_region_set != NULL) {
                    cbs->coll_region_set(cbs->ctx, actorAddr, 0x35u, 2u, 3u);
                }
                ew_w16(ewram, actorAddr + 0x20u, 7u);
                if (cbs != NULL && cbs->play_sfx != NULL) {
                    cbs->play_sfx(cbs->ctx, 0x88u);
                }
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
            }
        }
    } else if (sub == 4u) {
        /* sub_080C2470 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) + 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if ((t & 7u) == 0u) {
            kendo_spawn_afterimage(ewram, actorAddr, 0x0Cu, cbs);
        }
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        if (cbs != NULL && cbs->panel_check != NULL &&
            cbs->panel_check(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u),
                             ew_r8(ewram, actorAddr + 0x13u), 0x10u, 0x03800000u) == 0u) {
            kendo_return_to_reserve(ewram, actorAddr, cbs);
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080CD708u, actorAddr, ew_r32(ewram, actorAddr + 0x4Cu), 0u, 0u, 0u, 0u);
            }
            if (cbs != NULL && cbs->coll_region_set != NULL) {
                cbs->coll_region_set(cbs->ctx, actorAddr, 1u, 2u, 3u);
            }
        } else {
            if (cbs != NULL && cbs->update_panel_from_pos != NULL) {
                cbs->update_panel_from_pos(cbs->ctx, actorAddr);
            }
            if (cbs != NULL && cbs->update_occupant != NULL) {
                cbs->update_occupant(cbs->ctx, actorAddr);
            }
        }
    }
}

/* RS 0x080C24B4 (0x080C24E0..0x080C2754), BM +0x0C: KendoMan_State13_KendoMasters */
void RomGbaKendoManState13KendoMasters(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                                       const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        /* sub_080C24E0 */
        if (RomGbaKendoManCheckPanel(ewram, actorAddr, 5u, 2u, 1u, cbs) == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        } else {
            u32 ai = actorAddr + 0x78u;
            ew_w8(ewram, ai + 4u, 5u);
            ew_w8(ewram, ai + 5u, 2u);
            RomGbaKendoManState8Teleport(ewram, actorAddr, isBlueMoon, cbs);
        }
    } else if (sub == 4u || sub == 8u) {
        RomGbaKendoManState8Teleport(ewram, actorAddr, isBlueMoon, cbs);
    } else if (sub == 0x0Cu) {
        /* sub_080C250E */
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            u32 blocked = (cbs != NULL && cbs->battle_blocked != NULL)
                              ? cbs->battle_blocked(cbs->ctx) : 0u;
            if (blocked != 0u) {
                ew_w16(ewram, actorAddr + 0x20u, 0x14u);
                ew_w8(ewram, actorAddr + 9u, 7u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                return;
            }
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            {
                u8 c = ew_r8(ewram, actorAddr + 0x12u);
                u8 r = ew_r8(ewram, actorAddr + 0x13u);
                ew_w8(ewram, actorAddr + 0x14u, c);
                ew_w8(ewram, actorAddr + 0x15u, r);
                if (cbs != NULL && cbs->reserve_panel != NULL) {
                    cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
                }
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x11);
            }
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080E8E64u, actorAddr, ew_r8(ewram, actorAddr + 4u), 0u, 0u, 0u, 0u);
            }
        } else {
            u8 tier = kendo_tier(ewram, actorAddr);
            if (cbs != NULL && cbs->spawn_fx != NULL) {
                cbs->spawn_fx(cbs->ctx, actorAddr, 0x13u);
            }
            if (cbs != NULL && cbs->hide_collision != NULL) {
                cbs->hide_collision(cbs->ctx, actorAddr);
            }
            ew_w16(ewram, actorAddr + 0x36u, 0x00F0u);
            if (cbs != NULL && cbs->update_panel_from_pos != NULL) {
                cbs->update_panel_from_pos(cbs->ctx, actorAddr);
            }
            if (cbs != NULL && cbs->update_occupant != NULL) {
                cbs->update_occupant(cbs->ctx, actorAddr);
            }
            ew_w16(ewram, actorAddr + 0x22u, kKendoMasterInterval[tier]);
            ew_w32(ewram, actorAddr + 0x60u, kKendoMasterCount[tier]);
            ew_w32(ewram, actorAddr + 0x64u, 0u);
            ew_w32(ewram, actorAddr + 0x68u, 0u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        /* sub_080C2598: clone wave loop + self-strike (sub_080C268C) */
        u8 step = ew_r8(ewram, actorAddr + 0x0Bu);
        if (step == 0u) {
            /* sub_080C25BC */
            u32 phase = ew_r32(ewram, actorAddr + 0x64u);
            u32 nextPhase = (phase + 1u == 3u) ? 0u : (phase + 1u);
            u32 rem;
            ew_w32(ewram, actorAddr + 0x64u, nextPhase);
            if (phase == 0u) {
                ew_w32(ewram, actorAddr + 0x68u, 1u);
            } else if (cbs != NULL && cbs->spawn_obj != NULL) {
                u8 tier = kendo_tier(ewram, actorAddr);
                u32 dmg = 0x00140000u + kKendoMasterCloneDmg[tier];
                cbs->spawn_obj(cbs->ctx, 0x080DEB40u, actorAddr, tier, dmg, 0x0000A94Au, 0u, 0u);
            }
            rem = ew_r32(ewram, actorAddr + 0x60u) - 1u;
            ew_w32(ewram, actorAddr + 0x60u, rem);
            if (rem == 0u) {
                ew_w8(ewram, actorAddr + 0x0Bu, 8u);
            } else {
                ew_w16(ewram, actorAddr + 0x20u, ew_r16(ewram, actorAddr + 0x22u));
                ew_w8(ewram, actorAddr + 0x0Bu, 4u);
            }
        } else if (step == 4u) {
            /* sub_080C261C */
            u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                ew_w8(ewram, actorAddr + 0x0Bu, 0u);
            }
        } else if (step == 8u) {
            /* sub_080C262C */
            if (ew_r32(ewram, actorAddr + 0x68u) == 0u) {
                ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
            }
        }
        /* sub_080C268C: self-appearance slash sub-machine */
        {
            u32 s68 = ew_r32(ewram, actorAddr + 0x68u);
            if (s68 == 1u) {
                u8 c = 0u, r = 0u;
                u32 ok = (cbs != NULL && cbs->pick_move_panel != NULL)
                             ? cbs->pick_move_panel(cbs->ctx, 0x080C1DF6u, actorAddr, &c, &r) : 0u;
                if (ok == 0u) {
                    ew_w32(ewram, actorAddr + 0x68u, 0u);
                } else {
                    ew_w8(ewram, actorAddr + 0x12u, c);
                    ew_w8(ewram, actorAddr + 0x13u, r);
                    ew_w32(ewram, actorAddr + 0x74u, ((u32)r << 8) | c);
                    if (cbs != NULL && cbs->reserve_panel != NULL) {
                        cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
                    }
                    if (cbs != NULL && cbs->show_collision != NULL) {
                        cbs->show_collision(cbs->ctx, actorAddr, 1u);
                    }
                    if (cbs != NULL && cbs->snap_to_panel != NULL) {
                        cbs->snap_to_panel(cbs->ctx, actorAddr);
                    }
                    if (cbs != NULL && cbs->update_occupant != NULL) {
                        cbs->update_occupant(cbs->ctx, actorAddr);
                    }
                    ew_w8(ewram, actorAddr + 0x10u, 3u);
                    ew_w32(ewram, actorAddr + 0x6Cu, ew_r16(ewram, actorAddr + 0x22u));
                    ew_w32(ewram, actorAddr + 0x68u, 2u);
                }
            } else if (s68 == 2u) {
                u32 t6c = ew_r32(ewram, actorAddr + 0x6Cu);
                if ((t6c & 4u) == 0u && cbs != NULL && cbs->highlight_panel != NULL) {
                    s32 dir = (ew_r32(ewram, actorAddr + 0x70u) != 0u) ? -1 : 1;
                    cbs->highlight_panel(cbs->ctx,
                                         (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir),
                                         ew_r8(ewram, actorAddr + 0x13u));
                }
                t6c--;
                ew_w32(ewram, actorAddr + 0x6Cu, t6c);
                if (t6c == 0u) {
                    u8 tier = kendo_tier(ewram, actorAddr);
                    ew_w8(ewram, actorAddr + 0x10u, 4u);
                    ew_w32(ewram, actorAddr + 0x6Cu, 0x2Au - (u32)ew_r16(ewram, actorAddr + 0x22u));
                    if (cbs != NULL && cbs->spawn_obj != NULL) {
                        s32 dir = (ew_r32(ewram, actorAddr + 0x70u) != 0u) ? -1 : 1;
                        u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
                        u8 row = ew_r8(ewram, actorAddr + 0x13u);
                        u32 dmg = 0x00140000u + kKendoMasterSelfDmg[tier];
                        cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr, col, row, 0x04050501u, dmg, 1u);
                    }
                    if (cbs != NULL && cbs->play_sfx != NULL) {
                        cbs->play_sfx(cbs->ctx, 0x0127u);
                    }
                    ew_w32(ewram, actorAddr + 0x68u, 3u);
                }
            } else if (s68 == 3u) {
                u32 t6c = ew_r32(ewram, actorAddr + 0x6Cu) - 1u;
                ew_w32(ewram, actorAddr + 0x6Cu, t6c);
                if (t6c == 0u) {
                    if (cbs != NULL && cbs->spawn_fx != NULL) {
                        cbs->spawn_fx(cbs->ctx, actorAddr, 0x13u);
                    }
                    if (cbs != NULL && cbs->unreserve_panel != NULL) {
                        cbs->unreserve_panel(cbs->ctx, actorAddr,
                                             ew_r8(ewram, actorAddr + 0x12u),
                                             ew_r8(ewram, actorAddr + 0x13u));
                    }
                    ew_w32(ewram, actorAddr + 0x74u, 0u);
                    if (cbs != NULL && cbs->hide_collision != NULL) {
                        cbs->hide_collision(cbs->ctx, actorAddr);
                    }
                    ew_w16(ewram, actorAddr + 0x36u, 0x00F0u);
                    if (cbs != NULL && cbs->update_panel_from_pos != NULL) {
                        cbs->update_panel_from_pos(cbs->ctx, actorAddr);
                    }
                    if (cbs != NULL && cbs->update_occupant != NULL) {
                        cbs->update_occupant(cbs->ctx, actorAddr);
                    }
                    ew_w32(ewram, actorAddr + 0x68u, 0u);
                }
            }
        }
    } else if (sub == 0x14u) {
        /* sub_080C2638 */
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 ai = actorAddr + 0x78u;
            u8 c = ew_r8(ewram, actorAddr + 0x14u);
            u8 r = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(cbs->ctx, actorAddr, (1u << 0x11) | 0x40u);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            }
            ew_w8(ewram, ai + 4u, c);
            ew_w8(ewram, ai + 5u, r);
            if (cbs != NULL && cbs->unreserve_panel != NULL) {
                cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            }
            ew_w8(ewram, actorAddr + 9u, 8u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            RomGbaKendoManState8Teleport(ewram, actorAddr, isBlueMoon, cbs);
        }
    }
}

/* =========================================================================
 * VideoMan (RS 0x080C2A9C..0x080C3233, BM = RS + 0x0C)
 * ========================================================================= */

/* dat_080C2C50 (BM 0x080C2C5C): alternating tape mode states (10=FF, 11=RW) */
static const u8 kVideoTapeStates[2] = { 0x0Au, 0x0Bu };
/* dat_080C2E28 (BM 0x080C2E34): Rewind heal interval frames per tier */
static const u8 kVideoRewindInterval[4] = { 12u, 10u, 8u, 6u };
/* dat_080C2F04 (BM 0x080C2F10): Teleport post-wait frames per tier */
static const u8 kVideoTeleWait[4] = { 36u, 32u, 28u, 24u };
/* dat_080C2FE4 (BM 0x080C2FF0): VideoLaser damage per tier */
static const u8 kVideoLaserDmg[4] = { 20u, 30u, 40u, 50u };
/* dat_080C30F0 (BM 0x080C30FC): actor field offsets for FF (+0x60) / RW (+0x64) */
static const u8 kVideoModeOff[2] = { 0x60u, 0x64u };

static u8 video_tier(const u8 *ewram, u32 actorAddr) {
    u8 t = ew_r8(ewram, actorAddr + 4u);
    return (t < 4u) ? t : 3u;
}

static void video_spawn_reel(const u8 *ewram, u32 actorAddr, u32 slotAddr,
                             u32 sideIdx, u32 initial,
                             const struct RomGbaNaviBoss5Cbs *cbs) {
    /* sub_080C2DDC (BM 0x080C2DE8) */
    if (cbs != NULL && cbs->spawn_obj != NULL) {
        u32 r4 = (initial << 8) | (u32)ew_r8(ewram, actorAddr + 4u);
        cbs->spawn_obj(cbs->ctx, 0x080D8EB0u, actorAddr, 3u + sideIdx, slotAddr, r4, 0u, 0u);
    }
}

static void video_spawn_afterimage(const u8 *ewram, u32 actorAddr, u32 dur,
                                   const struct RomGbaNaviBoss5Cbs *cbs) {
    /* sub_080C2CC2 (BM 0x080C2CCE) */
    if (cbs != NULL && cbs->spawn_obj != NULL) {
        u32 r4 = (((u32)ew_r8(ewram, actorAddr + 0x16u) << 24) | (0x17u << 8) | 8u);
        u32 x = ew_r32(ewram, actorAddr + 0x34u);
        u32 y = ew_r32(ewram, actorAddr + 0x38u);
        u32 z = ew_r32(ewram, actorAddr + 0x3Cu);
        cbs->spawn_obj(cbs->ctx, 0x080E5020u, actorAddr, r4, x, y, z, 0x00010000u + dur);
    }
}

/* RS 0x080C2A9C, BM 0x080C2AA8: BN4_VIDEOMAN */
u32 RomGbaVideoManTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                              const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = BM_OFF(0x080C2AC0u, isBlueMoon);
    if (idx == 4u) {
        target = BM_OFF(0x080C2B34u, isBlueMoon);
    } else if (idx == 8u) {
        target = 0x08010F60u;
    }
    if (cbs != NULL && cbs->dispatch != NULL) {
        cbs->dispatch(cbs->ctx, target, actorAddr);
    }
    if (cbs != NULL && cbs->after_step != NULL) {
        cbs->after_step(cbs->ctx, actorAddr);
    }
    return target;
}

/* RS 0x080C2AC0, BM 0x080C2ACC: VideoMan_Init */
void RomGbaVideoManInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                        const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 pal = (ew_r8(ewram, actorAddr + 4u) == 3u) ? 5u : 0u;
    u32 ok = 1u;
    if (cbs != NULL && cbs->sprite_init != NULL) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 8u, 0x17u, pal);
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (ok == 0u) {
        if (cbs != NULL && cbs->delete_obj != NULL) {
            cbs->delete_obj(cbs->ctx, actorAddr);
        }
        return;
    }
    if (cbs != NULL && cbs->coll_init != NULL) {
        cbs->coll_init(cbs->ctx, actorAddr, 0x10u, 2u, 3u);
    }
    if (cbs != NULL && cbs->set_status_bits != NULL) {
        cbs->set_status_bits(cbs->ctx, actorAddr, 0x20u);
    }
    video_spawn_reel(ewram, actorAddr, actorAddr + 0x68u, 0u, 1u, cbs);
    video_spawn_reel(ewram, actorAddr, actorAddr + 0x6Cu, 1u, 1u, cbs);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaVideoManUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080C2B34, BM 0x080C2B40: VideoMan_Update */
void RomGbaVideoManUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviBoss5Cbs *cbs) {
    if (cbs != NULL && cbs->navi_prestep != NULL) {
        cbs->navi_prestep(cbs->ctx, actorAddr);
    }
    if (cbs != NULL && cbs->navi_runner != NULL) {
        cbs->navi_runner(cbs->ctx, actorAddr, BM_OFF(0x080C2B54u, isBlueMoon));
    }
    if (cbs != NULL && cbs->collision_present != NULL) {
        cbs->collision_present(cbs->ctx, actorAddr);
    }
    RomGbaVideoManReelTick(ewram, actorAddr, cbs);
    RomGbaVideoManRewindHealTick(ewram, actorAddr, cbs);
}

/* RS 0x080C2B88, BM 0x080C2B94: VideoMan_State3_Flinch */
void RomGbaVideoManState3Flinch(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss5Cbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        u8 pal = (ew_r8(ewram, actorAddr + 4u) == 3u) ? 5u : 0u;
        ew_w32(ewram, actorAddr + 0x60u, 0u);
        ew_w32(ewram, actorAddr + 0x64u, 0u);
        if (cbs != NULL && cbs->set_palette != NULL) {
            cbs->set_palette(cbs->ctx, actorAddr, pal);
        }
    }
    if (cbs != NULL && cbs->generic_state != NULL) {
        cbs->generic_state(cbs->ctx, 0x08010E88u, actorAddr);
    }
}

/* RS 0x080C2D88 (0x080C2DCA / 0x080C2DDC), BM +0x0C: VideoMan_ReelTick */
void RomGbaVideoManReelTick(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss5Cbs *cbs) {
    u32 i;
    if (cbs != NULL && cbs->battle_blocked != NULL && cbs->battle_blocked(cbs->ctx) != 0u) {
        return;
    }
    if (cbs != NULL && cbs->time_stop != NULL && cbs->time_stop(cbs->ctx) != 0u) {
        return;
    }
    for (i = 0u; i < 2u; i++) {
        u32 slot = actorAddr + 0x68u + (i * 4u);
        u8 v = ew_r8(ewram, slot);
        if (v != 0u) {
            u8 nv = (u8)(v - 1u);
            ew_w8(ewram, slot, nv);
            if (nv == 0u) {
                video_spawn_reel(ewram, actorAddr, slot, i, 0u, cbs);
            }
        }
    }
}

/* RS 0x080C2DF4, BM 0x080C2E00: VideoMan_RewindHealTick */
void RomGbaVideoManRewindHealTick(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss5Cbs *cbs) {
    u32 t;
    if (cbs != NULL && cbs->battle_blocked != NULL && cbs->battle_blocked(cbs->ctx) != 0u) {
        return;
    }
    if (cbs != NULL && cbs->time_stop != NULL && cbs->time_stop(cbs->ctx) != 0u) {
        return;
    }
    if (ew_r32(ewram, actorAddr + 0x64u) == 0u) {
        return;
    }
    t = ew_r32(ewram, actorAddr + 0x70u) - 1u;
    ew_w32(ewram, actorAddr + 0x70u, t);
    if (t == 0u) {
        if (cbs != NULL && cbs->heal_actor != NULL) {
            cbs->heal_actor(cbs->ctx, actorAddr, 1u);
        }
        ew_w32(ewram, actorAddr + 0x70u, kVideoRewindInterval[video_tier(ewram, actorAddr)]);
    }
}

static void video_queue_teleport(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss5Cbs *cbs) {
    /* sub_080C2C52 (BM 0x080C2C5E) */
    u32 ai = actorAddr + 0x78u;
    u32 st = (cbs != NULL && cbs->get_status != NULL)
                 ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    u8 c = ew_r8(ewram, actorAddr + 0x12u);
    u8 r = ew_r8(ewram, actorAddr + 0x13u);
    if (cbs != NULL && cbs->pick_move_panel != NULL) {
        u32 picker = ((st & 0x0000A000u) != 0u) ? 0x080C2CF0u : 0x080B552Au;
        u8 pc = 0u, pr = 0u;
        if (cbs->pick_move_panel(cbs->ctx, picker, actorAddr, &pc, &pr) != 0u) {
            c = pc;
            r = pr;
        }
    }
    ew_w8(ewram, ai + 4u, c);
    ew_w8(ewram, ai + 5u, r);
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    RomGbaVideoManState8Teleport(ewram, actorAddr, cbs);
}

/* RS 0x080C2BAA (0x080C2BC4 / 0x080C2BDC / 0x080C2C52 / 0x080C2C82), BM +0x0C */
void RomGbaVideoManDecision(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss5Cbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    if (ew_r8(ewram, ai + 9u) >= 4u) {
        if (ew_r32(ewram, actorAddr + 0x60u) + ew_r32(ewram, actorAddr + 0x64u) == 0u) {
            u8 idx = ew_r8(ewram, ai + 0x0Bu);
            video_queue_teleport(ewram, actorAddr, cbs);
            ew_w8(ewram, ai + 0x0Bu, (u8)(idx ^ 1u));
            ew_w8(ewram, actorAddr + 9u, kVideoTapeStates[idx & 1u]);
        }
        ew_w8(ewram, ai + 9u, 0u);
        return;
    }

    if (ew_r8(ewram, ai + 8u) >= 6u) {
        if (ew_r8(ewram, ai + 0x0Au) >= 2u) {
            /* sub_080C2C82: VideoTape */
            u32 st = (cbs != NULL && cbs->get_status != NULL)
                         ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            u8 c = ew_r8(ewram, actorAddr + 0x12u);
            u8 r = ew_r8(ewram, actorAddr + 0x13u);
            u32 found = 1u;
            if (cbs != NULL && cbs->pick_move_panel != NULL) {
                u8 pc = 0u, pr = 0u;
                if ((st & 0x0000A000u) == 0u) {
                    found = cbs->pick_move_panel(cbs->ctx, 0x080C2D30u, actorAddr, &pc, &pr);
                    if (found == 0u) {
                        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
                        ew_w8(ewram, actorAddr + 9u, 7u);
                        ew_w16(ewram, actorAddr + 0x0Au, 0u);
                    } else {
                        c = pc;
                        r = pr;
                    }
                } else if (cbs->pick_move_panel(cbs->ctx, 0x080C2CF0u, actorAddr, &pc, &pr) != 0u) {
                    c = pc;
                    r = pr;
                }
            }
            if (found != 0u) {
                ew_w8(ewram, ai + 4u, c);
                ew_w8(ewram, ai + 5u, r);
                ew_w8(ewram, actorAddr + 9u, 0x0Cu);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                RomGbaVideoManState12VideoTape(ewram, actorAddr, cbs);
            }
            ew_w8(ewram, ai + 0x0Au, 0u);
        } else {
            u32 st;
            video_queue_teleport(ewram, actorAddr, cbs);
            st = (cbs != NULL && cbs->get_status != NULL)
                     ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            if ((st & 0x0000A000u) != 0u) {
                return;
            }
            ew_w8(ewram, ai + 0x0Au, (u8)(ew_r8(ewram, ai + 0x0Au) + 1u));
            ew_w8(ewram, actorAddr + 9u, 9u);
        }
        ew_w8(ewram, ai + 8u, 0u);
        ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u));
    } else {
        ew_w8(ewram, ai + 8u, (u8)(ew_r8(ewram, ai + 8u) + 1u));
        video_queue_teleport(ewram, actorAddr, cbs);
    }
}

/* RS 0x080C2E2C, BM 0x080C2E38: VideoMan_State7_Wait */
void RomGbaVideoManState7Wait(u8 *ewram, u32 actorAddr) {
    s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

static void video_tele_sub0(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss5Cbs *cbs) {
    /* sub_080C2E64 (BM 0x080C2E70) */
    u32 canMove = (cbs != NULL && cbs->can_move != NULL)
                      ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
    if (canMove == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        return;
    }
    if (cbs != NULL && cbs->set_status_bits != NULL) {
        cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
    }
    {
        u32 ai = actorAddr + 0x78u;
        u8 c = ew_r8(ewram, ai + 4u);
        u8 r = ew_r8(ewram, ai + 5u);
        ew_w8(ewram, actorAddr + 0x14u, c);
        ew_w8(ewram, actorAddr + 0x15u, r);
        if (cbs != NULL && cbs->reserve_panel != NULL) {
            cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
        }
    }
    ew_w8(ewram, actorAddr + 0x10u, 3u);
    ew_w16(ewram, actorAddr + 0x20u, 3u);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
}

static void video_tele_sub4(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss5Cbs *cbs) {
    /* sub_080C2E9E (BM 0x080C2EAA) */
    u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, t);
    if (t == 0u) {
        u8 c = ew_r8(ewram, actorAddr + 0x14u);
        u8 r = ew_r8(ewram, actorAddr + 0x15u);
        video_spawn_afterimage(ewram, actorAddr, 0x10u, cbs);
        ew_w8(ewram, actorAddr + 0x12u, c);
        ew_w8(ewram, actorAddr + 0x13u, r);
        if (cbs != NULL && cbs->unreserve_panel != NULL) {
            cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
        }
        if (cbs != NULL && cbs->snap_to_panel != NULL) {
            cbs->snap_to_panel(cbs->ctx, actorAddr);
        }
        if (cbs != NULL && cbs->update_occupant != NULL) {
            cbs->update_occupant(cbs->ctx, actorAddr);
        }
        ew_w8(ewram, actorAddr + 0x10u, 4u);
        ew_w16(ewram, actorAddr + 0x20u, 3u);
        ew_w16(ewram, actorAddr + 0x0Au, 8u);
    }
}

static void video_tele_sub8(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss5Cbs *cbs) {
    /* sub_080C2ED0 (BM 0x080C2EDC) */
    u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, t);
    if (t == 0u) {
        u32 ff = ew_r32(ewram, actorAddr + 0x60u);
        u32 wait = (u32)kVideoTeleWait[video_tier(ewram, actorAddr)] >> (ff & 31u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)wait);
        ew_w8(ewram, actorAddr + 0x10u, 0u);
        if (cbs != NULL && cbs->clear_status_bits != NULL) {
            cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
        }
        if (cbs != NULL && cbs->set_status_bits != NULL) {
            cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
        }
        ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
    }
}

/* RS 0x080C2E40 (0x080C2E64..0x080C2F08), BM +0x0C: VideoMan_State8_Teleport */
void RomGbaVideoManState8Teleport(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        video_tele_sub0(ewram, actorAddr, cbs);
    } else if (sub == 4u) {
        video_tele_sub4(ewram, actorAddr, cbs);
    } else if (sub == 8u) {
        video_tele_sub8(ewram, actorAddr, cbs);
    } else if (sub == 0x0Cu) {
        /* sub_080C2F08 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C3024, BM 0x080C3030: VideoMan_PickLaserTarget */
void RomGbaVideoManPickLaserTarget(u32 rng0, u32 rng1, u8 pCol, u8 pRow,
                                   u8 *outCol, u8 *outRow) {
    s32 c = (s32)pCol - (s32)(rng0 & 1u);
    s32 r = (s32)pRow - (s32)(rng1 & 1u);
    if (c <= 0) {
        c = 1;
    } else if (c >= 6) {
        c = 5;
    }
    if (r <= 0) {
        r = 1;
    } else if (r >= 3) {
        r = 2;
    }
    if (outCol != NULL) {
        *outCol = (u8)c;
    }
    if (outRow != NULL) {
        *outRow = (u8)r;
    }
}

/* RS 0x080C2F20 (0x080C2F4C..0x080C2FE8), BM +0x0C: VideoMan_State9_VideoLaser */
void RomGbaVideoManState9VideoLaser(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        video_tele_sub0(ewram, actorAddr, cbs);
    } else if (sub == 4u) {
        video_tele_sub4(ewram, actorAddr, cbs);
    } else if (sub == 8u) {
        /* sub_080C2F4C */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 ff = ew_r32(ewram, actorAddr + 0x60u);
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            }
            ew_w16(ewram, actorAddr + 0x20u, (u16)(0x0Au >> (ff & 31u)));
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        /* sub_080C2F72 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 ff = ew_r32(ewram, actorAddr + 0x60u);
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x10u);
            }
            ew_w16(ewram, actorAddr + 0x20u, (u16)(0x14u >> (ff & 31u)));
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        /* sub_080C2F94 */
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x10u) == 5u) {
            u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                           ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((anim & 0x80u) != 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 6u);
            }
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 r0 = (cbs != NULL && cbs->rng != NULL) ? cbs->rng(cbs->ctx) : 0u;
            u32 r1 = (cbs != NULL && cbs->rng != NULL) ? cbs->rng(cbs->ctx) : 0u;
            u8 pCol = 2u, pRow = 2u, tc = 1u, tr = 1u;
            u32 ff = ew_r32(ewram, actorAddr + 0x60u);
            u32 dmg = 0x000A0000u + kVideoLaserDmg[video_tier(ewram, actorAddr)];
            if (cbs != NULL && cbs->enemy_player_panel != NULL) {
                cbs->enemy_player_panel(cbs->ctx, actorAddr, &pCol, &pRow);
            }
            RomGbaVideoManPickLaserTarget(r0, r1, pCol, pRow, &tc, &tr);
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080D924Cu, actorAddr, tc, tr, ff, dmg, 0u);
            }
            ew_w16(ewram, actorAddr + 0x20u, (u16)(0x2Du - (ff * 0x0Au)));
            ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
        }
    } else if (sub == 0x14u) {
        /* sub_080C2FE8 */
        u8 animIdx = ew_r8(ewram, actorAddr + 0x10u);
        u16 t = ew_r16(ewram, actorAddr + 0x20u);
        if (animIdx == 6u) {
            if (t == 0x0Au) {
                ew_w8(ewram, actorAddr + 0x10u, 7u);
            }
        } else if (animIdx == 7u) {
            u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                           ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((anim & 0x80u) != 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 0u);
            }
        }
        t = (u16)(t - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C305E (0x080C3084 / 0x080C30A6 / 0x080C30D0), BM +0x0C: States 10/11 FF/RW */
void RomGbaVideoManState10_11TapeMode(u8 *ewram, u32 actorAddr,
                                      const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        video_tele_sub0(ewram, actorAddr, cbs);
    } else if (sub == 4u) {
        video_tele_sub4(ewram, actorAddr, cbs);
    } else if (sub == 8u) {
        /* sub_080C3084 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            }
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        /* sub_080C30A6 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 blocked = (cbs != NULL && cbs->battle_blocked != NULL)
                              ? cbs->battle_blocked(cbs->ctx) : 0u;
            if (blocked != 0u) {
                ew_w8(ewram, actorAddr + 9u, 6u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            } else {
                u32 mode = (u32)(ew_r8(ewram, actorAddr + 9u) - 0x0Au);
                if (cbs != NULL && cbs->spawn_obj != NULL) {
                    cbs->spawn_obj(cbs->ctx, 0x080E83E0u, actorAddr, mode, 0u, 0u, 0u, 0u);
                }
                ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
            }
        }
    } else if (sub == 0x10u) {
        /* sub_080C30D0 */
        u32 mode = (u32)(ew_r8(ewram, actorAddr + 9u) - 0x0Au) & 1u;
        ew_w8(ewram, actorAddr + kVideoModeOff[mode], 1u);
        ew_w32(ewram, actorAddr + 0x70u, 1u);
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080C30F2 (0x080C318C / 0x080C31EC / 0x080C320C), BM +0x0C: State 12 VideoTape */
void RomGbaVideoManState12VideoTape(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss5Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        video_tele_sub0(ewram, actorAddr, cbs);
    } else if (sub == 4u) {
        video_tele_sub4(ewram, actorAddr, cbs);
    } else if (sub == 8u) {
        video_tele_sub8(ewram, actorAddr, cbs);
    } else if (sub == 0x0Cu) {
        /* sub_080C318C */
        if (ew_r8(ewram, actorAddr + 0x0Bu) != 1u) {
            u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                ew_w8(ewram, actorAddr + 0x0Bu, 1u);
                ew_w8(ewram, actorAddr + 0x10u, 8u);
            }
        } else {
            u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                           ? cbs->anim_status(cbs->ctx, actorAddr) : 0x80u;
            if ((anim & 0x80u) != 0u) {
                s32 dir = (cbs != NULL && cbs->facing_dir != NULL)
                              ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
                u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
                u8 row = ew_r8(ewram, actorAddr + 0x13u);
                u32 r4 = (ew_r32(ewram, actorAddr + 0x60u) << 8) + ew_r32(ewram, actorAddr + 4u);
                ew_w8(ewram, actorAddr + 0x10u, 9u);
                if (cbs != NULL && cbs->spawn_obj != NULL) {
                    cbs->spawn_obj(cbs->ctx, 0x080CD6E0u, actorAddr, 0x122Bu, actorAddr + 0x4Cu, 0u, 0u, 0u);
                    cbs->spawn_obj(cbs->ctx, 0x080DE5F0u, actorAddr, col, row, r4, actorAddr + 0x74u, 0u);
                }
                if (cbs != NULL && cbs->play_sfx != NULL) {
                    cbs->play_sfx(cbs->ctx, 0xE1u);
                }
                ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
            }
        }
    } else if (sub == 0x10u) {
        /* sub_080C31EC */
        if (ew_r32(ewram, actorAddr + 0x74u) == 0u) {
            u32 ff = ew_r32(ewram, actorAddr + 0x60u);
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080CD708u, actorAddr, ew_r32(ewram, actorAddr + 0x4Cu), 0u, 0u, 0u, 0u);
            }
            ew_w8(ewram, actorAddr + 0x10u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x20u, (u16)(0x14u >> (ff & 31u)));
            ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
        }
    } else if (sub == 0x14u) {
        /* sub_080C320C */
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x10u) == 7u) {
            u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                           ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((anim & 0x80u) != 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 0u);
            }
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}
