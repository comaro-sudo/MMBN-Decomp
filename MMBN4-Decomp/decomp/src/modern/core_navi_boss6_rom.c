/*
 * ROM-traced C99 for Story Navi Bosses Set 6 (cprep33g):
 *   - ShadeMan (T1=0x04, IDs 0xB4..0xB7, RS 0x080B40C8..0x080B4FDB, BM = RS + 0x0C)
 *   - LaserMan (T1=0x29, IDs 0xD0..0xD3, RS 0x080BFAEC..0x080C03F3, BM = RS + 0x0C)
 *
 * All memory accesses use EWRAM helpers from core_ewram_rom.h.
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

#define BM_OFF(rs, is_bm) ((rs) + ((is_bm) ? 0x0Cu : 0u))

/* =========================================================================
 * ShadeMan (RS 0x080B40C8..0x080B4FDB, BM = RS + 0x0C)
 * ========================================================================= */

/* dat_080B42B8 (BM 0x080B42C4): State 6 follow-up ClawWave RNG threshold (out of 16) */
static const u8 kShadeFollowupRng[4] = { 6u, 10u, 12u, 14u };
/* dat_080B4714 / dat_080B4724: Bat-form X/Y velocity step per delta (-1, 0, +1) */
static const u32 kShadeBatVelX[3] = { 0xFFFE0000u, 0x00000000u, 0x00020000u };
static const u32 kShadeBatVelY[3] = { 0xFFFECCCDu, 0x00000000u, 0x00013333u };
/* dat_080B4864 / dat_080B4984: Post-teleport wait frames per tier */
static const u8 kShadeTeleWait[4] = { 20u, 20u, 20u, 12u };
/* dat_080B4A68: ClawWave damage per tier */
static const u8 kShadeClawDmg[4] = { 20u, 60u, 100u, 200u };
/* dat_080B4A70: ClawWave subtype table (2 rows x 4 tiers) */
static const u8 kShadeClawType[8] = { 0x10u, 0x10u, 0x11u, 0x12u, 0x10u, 0x20u, 0x21u, 0x22u };
/* dat_080B4BC8: BatAttack damage per tier */
static const u8 kShadeBatDmg[4] = { 20u, 60u, 100u, 200u };
/* dat_080B4BD0: BatAttack count {base, randRange} pairs per tier */
static const u8 kShadeBatRand[8] = { 2u, 3u, 6u, 3u, 9u, 4u, 16u, 5u };
/* dat_080B4BDC: BatAttack speed (u16) pairs per tier */
static const u16 kShadeBatSpeed[8] = {
    0x0100u, 0x0100u, 0x0100u, 0x0100u, 0x0133u, 0x0166u, 0x0166u, 0x0199u
};
/* dat_080B4BF0: BatAttack spawned bat count per tier */
static const u8 kShadeBatCount[4] = { 2u, 3u, 3u, 3u };
/* dat_080B4CDC / dat_080B4CF4: Vanish flash step durations & RGB555 intensity ramp */
static const u8 kShadeVanishDur[20] = {
    1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
    2u, 2u, 2u, 2u, 3u, 3u, 3u, 3u,
    4u, 5u, 6u, 7u
};
static const u8 kShadeVanishFlash[20] = {
    0x00u, 0x02u, 0x04u, 0x06u, 0x08u, 0x0Au, 0x0Cu, 0x0Eu,
    0x0Fu, 0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u,
    0x17u, 0x18u, 0x1Fu, 0x20u
};

static u8 shade_tier(const u8 *ewram, u32 actorAddr) {
    u8 t = ew_r8(ewram, actorAddr + 4u);
    return (t < 4u) ? t : 3u;
}

/* RS 0x080B40C8, BM 0x080B40D4: BN4_SHADEMAN */
u32 RomGbaShadeManTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                              const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = BM_OFF(0x080B40ECu, isBlueMoon);
    if (idx == 4u) {
        target = BM_OFF(0x080B414Au, isBlueMoon);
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

/* RS 0x080B40EC, BM 0x080B40F8: ShadeMan_Init */
void RomGbaShadeManInit(u8 *ewram, u32 actorAddr,
                        const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 pal = (ew_r8(ewram, actorAddr + 4u) == 3u) ? 6u : 0u;
    u32 ok = 1u;
    if (cbs != NULL && cbs->sprite_init != NULL) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 8u, 0x10u, pal);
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
        cbs->set_status_bits(cbs->ctx, actorAddr, 0x30u);
    }
    ew_w32(ewram, actorAddr + 8u, 4u);
}

/* RS 0x080B414A, BM 0x080B4156: ShadeMan_Update */
void RomGbaShadeManUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 st = ew_r8(ewram, actorAddr + 9u);
    if (st == 0x0Cu) {
        if (cbs != NULL && cbs->alt_prestep != NULL) {
            cbs->alt_prestep(cbs->ctx, actorAddr);
        }
    } else if (cbs != NULL && cbs->navi_prestep != NULL) {
        cbs->navi_prestep(cbs->ctx, actorAddr);
    }
    if (ew_r8(ewram, actorAddr + 9u) != 2u) {
        RomGbaShadeManHitReactCheck(ewram, actorAddr, cbs);
    }
    RomGbaShadeManDarkDrainCheck(ewram, actorAddr, cbs);
    if (cbs != NULL && cbs->navi_runner != NULL) {
        cbs->navi_runner(cbs->ctx, actorAddr, BM_OFF(0x080B417Cu, isBlueMoon));
    }
    if (cbs != NULL && cbs->collision_present != NULL) {
        cbs->collision_present(cbs->ctx, actorAddr);
    }
}

/* RS 0x080B41B0, BM 0x080B41BC: ShadeMan_State3_Flinch */
void RomGbaShadeManState3Flinch(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss6Cbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        ew_w8(ewram, actorAddr + 0x6Cu, 0u);
    }
    if (cbs != NULL && cbs->generic_state != NULL) {
        cbs->generic_state(cbs->ctx, 0x08010E88u, actorAddr);
    }
}

/* RS 0x080B41C6, BM 0x080B41D2: ShadeMan_State5_Cleanup */
void RomGbaShadeManState5Cleanup(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss6Cbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        ew_w8(ewram, actorAddr + 0x6Cu, 0u);
    }
    if (cbs != NULL && cbs->generic_state != NULL) {
        cbs->generic_state(cbs->ctx, 0x08010FAEu, actorAddr);
    }
}

/* RS 0x080B45E6, BM 0x080B45F2: ShadeMan_DarkDrainCheck */
void RomGbaShadeManDarkDrainCheck(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss6Cbs *cbs) {
    u16 curHp, halfMax;
    if (ew_r8(ewram, actorAddr + 0x6Fu) != 0u) {
        return;
    }
    if (ew_r8(ewram, actorAddr + 4u) != 3u) {
        return;
    }
    halfMax = (u16)(ew_r16(ewram, actorAddr + 0x26u) >> 1);
    curHp = ew_r16(ewram, actorAddr + 0x24u);
    if (curHp > halfMax) {
        return;
    }
    if (cbs != NULL && cbs->check_player_flag != NULL &&
        cbs->check_player_flag(cbs->ctx, actorAddr, 0x0Cu) != 0u) {
        u8 cnt = (u8)(ew_r8(ewram, actorAddr + 0x6Eu) + 1u);
        ew_w8(ewram, actorAddr + 0x6Eu, cnt);
        if (cnt == 4u) {
            u32 r4 = (0x6Fu << 8);
            u8 pCol = 1u, pRow = 1u;
            ew_w8(ewram, actorAddr + 0x6Eu, 0u);
            if (cbs->check_player_flag(cbs->ctx, actorAddr, 4u) != 0u) {
                r4 |= 1u;
            }
            if (cbs->enemy_player_panel != NULL) {
                cbs->enemy_player_panel(cbs->ctx, actorAddr, &pCol, &pRow);
            }
            if (cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080CF73Eu, actorAddr, pCol, pRow, r4, 0x001E00C8u, 0u);
            }
        }
    }
}

/* RS 0x080B4650, BM 0x080B465C: ShadeMan_HitReactCheck */
void RomGbaShadeManHitReactCheck(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss6Cbs *cbs) {
    u32 coll;
    u8 tier;
    if (ew_r8(ewram, actorAddr + 0x70u) != 0u) {
        return;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (coll < 0x02000000u || coll + 0x58u > 0x02040000u) {
        return;
    }
    tier = ew_r8(ewram, actorAddr + 4u);
    if (tier != 3u) {
        ew_w8(ewram, coll + 6u, 0xFFu);
    }
    if (ew_r32(ewram, actorAddr + 0x78u) == 0u) {
        u16 d34 = ew_r16(ewram, coll + 0x34u);
        u16 d28 = ew_r16(ewram, coll + 0x28u);
        u32 fl54 = ew_r32(ewram, coll + 0x54u);
        if (d34 == 0u && d28 == 0u) {
            if ((fl54 & 0xA2804200u) == 0u || (fl54 & 0x00004200u) != 0u) {
                return;
            }
        }
        ew_w32(ewram, actorAddr + 0x78u, 1u);
    }
    if (tier != 3u) {
        if (cbs != NULL && cbs->test_event_flag != NULL &&
            cbs->test_event_flag(cbs->ctx, 4u, 0x16u) != 0u) {
            if ((ew_r32(ewram, coll + 0x54u) & 0x00000400u) != 0u) {
                return;
            }
        }
        ew_w8(ewram, actorAddr + 9u, 0x0Bu);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else {
        if (ew_r16(ewram, coll + 0x28u) < 0x0Au) {
            ew_w32(ewram, actorAddr + 0x78u, 0u);
            return;
        }
        ew_w8(ewram, actorAddr + 9u, 0x0Cu);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
    if (cbs != NULL && cbs->clear_status_bits != NULL) {
        cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
    }
    if (cbs != NULL && cbs->set_status_bits != NULL) {
        cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
    }
}

/* RS 0x080B46EC / 0x080B4730, BM +0x0C: ShadeMan_SetBatVelocity */
void RomGbaShadeManSetBatVelocity(u8 *ewram, u32 actorAddr, u8 packedPanel, u8 flyOut) {
    if (flyOut != 0u) {
        u8 col = ew_r8(ewram, actorAddr + 0x12u);
        s32 d = 6 - (s32)col;
        ew_w32(ewram, actorAddr + 0x40u, (u32)(0x00010000 + d * 0x00003333));
        ew_w32(ewram, actorAddr + 0x44u, 0u);
    } else {
        u8 col = (u8)(packedPanel & 7u);
        u8 row = (u8)(packedPanel >> 4);
        s32 dx = (s32)col - (s32)ew_r8(ewram, actorAddr + 0x12u) + 1;
        s32 dy = (s32)row - (s32)ew_r8(ewram, actorAddr + 0x13u) + 1;
        if (dx < 0) dx = 0; else if (dx > 2) dx = 2;
        if (dy < 0) dy = 0; else if (dy > 2) dy = 2;
        ew_w32(ewram, actorAddr + 0x40u, kShadeBatVelX[dx]);
        ew_w32(ewram, actorAddr + 0x44u, kShadeBatVelY[dy]);
    }
}

/* RS 0x080B41DC (0x080B420C..0x080B4390), BM +0x0C: ShadeMan_Decision */
void RomGbaShadeManDecision(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss6Cbs *cbs) {
    u32 ai = actorAddr + 0x80u;
    u8 mode = ew_r8(ewram, ai);
    if (mode == 0u) {
        if (ew_r8(ewram, ai + 1u) == 0u) {
            /* sub_080B4228 */
            if (ew_r8(ewram, ai + 9u) < 5u) {
                u32 st = (cbs != NULL && cbs->get_status != NULL)
                             ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
                ew_w8(ewram, ai, ((st & 0x0000A000u) != 0u) ? 8u : 4u);
                ew_w16(ewram, ai + 2u, 0u);
            } else if (ew_r8(ewram, ai + 8u) != 0u) {
                ew_w8(ewram, ai, 0x14u);
                ew_w16(ewram, ai + 2u, 0u);
                ew_w8(ewram, ai + 1u, 4u);
            } else {
                u32 r = (cbs != NULL && cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 0u;
                ew_w8(ewram, ai, (r < 4u) ? 0x10u : 0x0Cu);
                ew_w16(ewram, ai + 2u, 0u);
            }
        } else {
            /* sub_080B4288 */
            u32 r = (cbs != NULL && cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 0u;
            ew_w8(ewram, ai + 1u, 0u);
            if (r >= kShadeFollowupRng[shade_tier(ewram, actorAddr)]) {
                ew_w8(ewram, ai + 9u, 0u);
                ew_w8(ewram, ai + 8u, 0u);
            } else {
                ew_w8(ewram, ai, 0x0Cu);
                ew_w16(ewram, ai + 2u, 0u);
            }
        }
    } else if (mode == 4u || mode == 8u) {
        /* sub_080B42BC / sub_080B42EA */
        u8 c = ew_r8(ewram, actorAddr + 0x12u);
        u8 r = ew_r8(ewram, actorAddr + 0x13u);
        u32 found = 1u;
        if (mode == 4u) {
            ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u));
        } else {
            u32 rv = (cbs != NULL && cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 1u) : 0u;
            if (rv != 0u) {
                ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u));
            }
        }
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
        if (cbs != NULL && cbs->pick_move_panel != NULL) {
            u8 pc = 0u, pr = 0u;
            found = cbs->pick_move_panel(cbs->ctx, (mode == 4u) ? 0x080B43ACu : 0x080B4420u,
                                         actorAddr, &pc, &pr);
            if (found != 0u) {
                c = pc;
                r = pr;
            }
        }
        if (mode == 4u || found != 0u) {
            ew_w8(ewram, ai + 4u, c);
            ew_w8(ewram, ai + 5u, r);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            RomGbaShadeManState7Teleport(ewram, actorAddr, cbs);
        }
    } else if (mode == 0x0Cu) {
        /* sub_080B431E: queue State 9 ClawWave */
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
        ew_w8(ewram, ai + 9u, 0u);
        ew_w8(ewram, ai + 8u, (u8)(ew_r8(ewram, ai + 8u) ^ 1u));
        ew_w8(ewram, actorAddr + 9u, 9u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else if (mode == 0x10u || mode == 0x14u) {
        /* sub_080B433E / sub_080B4376: queue State 10 BatAttack then wait */
        if (ew_r8(ewram, ai + 2u) == 0u) {
            ew_w16(ewram, ai + 2u, 4u);
            ew_w8(ewram, actorAddr + 9u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        } else {
            if (mode == 0x10u) {
                ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) - 3u));
            }
            ew_w8(ewram, ai, 0u);
            ew_w16(ewram, ai + 2u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 9u, 8u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B474C, BM 0x080B4758: ShadeMan_State8_Wait */
void RomGbaShadeManState8Wait(u8 *ewram, u32 actorAddr) {
    s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080B4760 (0x080B4784..0x080B4868), BM +0x0C: ShadeMan_State7_Teleport */
void RomGbaShadeManState7Teleport(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u32 canMove = (cbs != NULL && cbs->can_move != NULL)
                          ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (canMove == 0u) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        if (cbs != NULL && cbs->set_status_bits != NULL) {
            cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        }
        {
            u32 ai = actorAddr + 0x80u;
            u8 c = ew_r8(ewram, ai + 4u);
            u8 r = ew_r8(ewram, ai + 5u);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs != NULL && cbs->reserve_panel != NULL) {
                cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            }
            ew_w8(ewram, actorAddr + 0x6Cu, 1u);
        }
        if (cbs != NULL && cbs->spawn_fx != NULL) {
            cbs->spawn_fx(cbs->ctx, actorAddr, 0x14u);
        }
        ew_w16(ewram, actorAddr + 0x20u, 3u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u);
            u8 r = ew_r8(ewram, actorAddr + 0x15u);
            u32 coll = ew_r32(ewram, actorAddr + 0x54u);
            if (cbs != NULL && cbs->spawn_fx != NULL) {
                cbs->spawn_fx(cbs->ctx, actorAddr, 0x13u);
            }
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs != NULL && cbs->unreserve_panel != NULL) {
                cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            }
            ew_w8(ewram, actorAddr + 0x6Cu, 0u);
            if (cbs != NULL && cbs->snap_to_panel != NULL) {
                cbs->snap_to_panel(cbs->ctx, actorAddr);
            }
            if (cbs != NULL && cbs->update_occupant != NULL) {
                cbs->update_occupant(cbs->ctx, actorAddr);
            }
            if (coll >= 0x02000000u && coll + 2u <= 0x02040000u && ew_r8(ewram, coll + 1u) == 0u) {
                if (cbs != NULL && cbs->show_collision != NULL) {
                    cbs->show_collision(cbs->ctx, actorAddr, 1u);
                }
                ew_w8(ewram, actorAddr + 0x70u, 0u);
            }
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            }
            ew_w16(ewram, actorAddr + 0x20u, kShadeTeleWait[shade_tier(ewram, actorAddr)]);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B4880 (0x080B48B4..0x080B4A22), BM +0x0C: ShadeMan_State9_ClawWave */
void RomGbaShadeManState9ClawWave(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u8 pc = 0u, pr = 0u;
        u32 found = (cbs != NULL && cbs->pick_move_panel != NULL)
                        ? cbs->pick_move_panel(cbs->ctx, 0x080B4490u, actorAddr, &pc, &pr) : 0u;
        u32 canMove = (cbs != NULL && cbs->can_move != NULL)
                          ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
        if (found == 0u || canMove == 0u) {
            ew_w16(ewram, actorAddr + 0x0Au, 0x1Cu);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Au);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            return;
        }
        ew_w8(ewram, actorAddr + 0x84u, pc);
        ew_w8(ewram, actorAddr + 0x85u, pr);
        if (cbs != NULL && cbs->set_status_bits != NULL) {
            cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        }
        {
            u8 c0 = ew_r8(ewram, actorAddr + 0x12u);
            u8 r0 = ew_r8(ewram, actorAddr + 0x13u);
            ew_w8(ewram, actorAddr + 0x14u, c0);
            ew_w8(ewram, actorAddr + 0x15u, r0);
            if (cbs != NULL && cbs->reserve_panel != NULL) {
                cbs->reserve_panel(cbs->ctx, actorAddr, c0, r0);
            }
            ew_w8(ewram, actorAddr + 0x6Cu, 1u);
        }
        if (cbs != NULL && cbs->spawn_fx != NULL) {
            cbs->spawn_fx(cbs->ctx, actorAddr, 0x14u);
        }
        ew_w16(ewram, actorAddr + 0x20u, 3u);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs != NULL && cbs->spawn_fx != NULL) {
                cbs->spawn_fx(cbs->ctx, actorAddr, 0x13u);
            }
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x84u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x85u));
            if (cbs != NULL && cbs->snap_to_panel != NULL) {
                cbs->snap_to_panel(cbs->ctx, actorAddr);
            }
            if (cbs != NULL && cbs->update_occupant != NULL) {
                cbs->update_occupant(cbs->ctx, actorAddr);
            }
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            }
            ew_w16(ewram, actorAddr + 0x20u, kShadeTeleWait[shade_tier(ewram, actorAddr)]);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
            ew_w16(ewram, actorAddr + 0x20u, 0x23u);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            if (cbs != NULL && cbs->play_sfx != NULL) {
                cbs->play_sfx(cbs->ctx, 0x87u);
            }
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            }
        }
    } else if (sub == 0x14u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 tier = shade_tier(ewram, actorAddr);
            u32 r = (cbs != NULL && cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 1u) : 0u;
            u8 subtype = kShadeClawType[(r << 2) + tier];
            s32 dir = (cbs != NULL && cbs->facing_dir != NULL)
                          ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actorAddr + 0x13u);
            u32 dmg = 0x00320000u + kShadeClawDmg[tier];
            ew_w16(ewram, actorAddr + 0x0Au, 0x18u);
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080CEFA2u, actorAddr, col, row, subtype, dmg, 0x00120000u);
            }
        }
    } else if (sub == 0x18u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w16(ewram, actorAddr + 0x0Au, 0x1Cu);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Au);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
        }
    } else if (sub == 0x1Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x80u, 0u);
            ew_w16(ewram, actorAddr + 0x82u, 0u);
            if (cbs != NULL && cbs->spawn_fx != NULL) {
                cbs->spawn_fx(cbs->ctx, actorAddr, 0x14u);
            }
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        }
    }
}

/* RS 0x080B4A78 (0x080B4A9C..0x080B4BA6), BM +0x0C: ShadeMan_State10_BatAttack */
void RomGbaShadeManState10BatAttack(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
        ew_w16(ewram, actorAddr + 0x20u, 0x23u);
        ew_w8(ewram, actorAddr + 0x10u, 3u);
        if (cbs != NULL && cbs->play_sfx != NULL) {
            cbs->play_sfx(cbs->ctx, 0x87u);
        }
        if (cbs != NULL && cbs->set_counter_window != NULL) {
            cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
        }
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 cnt = ew_r32(ewram, actorAddr + 0x68u);
            if (cnt == 0u) {
                ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
                ew_w16(ewram, actorAddr + 0x20u, 1u);
            } else {
                ew_w16(ewram, actorAddr + 0x0Au, 8u);
                if (cbs != NULL && cbs->play_sfx != NULL) {
                    cbs->play_sfx(cbs->ctx, 0xB1u);
                }
                ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            }
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 tier = shade_tier(ewram, actorAddr);
            u32 r0 = (cbs != NULL && cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 1u) : 0u;
            u32 r1 = (cbs != NULL && cbs->rng != NULL) ? cbs->rng(cbs->ctx) : 0u;
            u32 spd = kShadeBatSpeed[(tier << 1) + r0];
            u32 base = kShadeBatRand[tier << 1];
            u32 mod = kShadeBatRand[(tier << 1) + 1u];
            u32 r4 = (spd << 8) + base + (mod ? (r1 % mod) : 0u);
            u32 dmg = 0x001E0000u + kShadeBatDmg[tier];
            u32 nBats = kShadeBatCount[tier];
            u32 i;
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            for (i = 0u; i < nBats; i++) {
                u8 packed = ew_r8(ewram, actorAddr + 0x60u + i);
                if (cbs != NULL && cbs->spawn_obj != NULL) {
                    cbs->spawn_obj(cbs->ctx, 0x080CF2D4u, actorAddr,
                                   packed & 7u, packed >> 4, r4, dmg, 0x000C0000u);
                }
            }
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x10u);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w8(ewram, actorAddr + 9u, 8u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B4BF4 (0x080B4C14 / 0x080B4C72 / 0x080B4D08), BM +0x0C: ShadeMan_State11_Vanish */
void RomGbaShadeManState11Vanish(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
        if (ew_r8(ewram, actorAddr + 0x6Cu) != 1u) {
            u8 c = ew_r8(ewram, actorAddr + 0x12u);
            u8 r = ew_r8(ewram, actorAddr + 0x13u);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs != NULL && cbs->reserve_panel != NULL) {
                cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            }
            ew_w8(ewram, actorAddr + 0x6Cu, 1u);
        }
        ew_w16(ewram, actorAddr + 0x20u, kShadeVanishDur[0]);
        ew_w16(ewram, actorAddr + 0x22u, 0u);
        ew_w8(ewram, actorAddr + 0x10u, 0u);
        if (cbs != NULL && cbs->hide_collision != NULL) {
            cbs->hide_collision(cbs->ctx, actorAddr);
        }
        ew_w32(ewram, actorAddr + 0x78u, 0u);
        ew_w8(ewram, actorAddr + 0x70u, 1u);
        ew_w8(ewram, actorAddr + 0x6Du, (u8)(ew_r8(ewram, actorAddr + 0x6Du) + 1u));
        if (cbs != NULL && cbs->play_sfx != NULL) {
            cbs->play_sfx(cbs->ctx, 0xAFu);
        }
    } else if (sub == 4u) {
        u16 idx = ew_r16(ewram, actorAddr + 0x22u);
        u8 fl = (idx < 20u) ? kShadeVanishFlash[idx] : 0x20u;
        u16 rgb = (u16)((((0x20u + fl) << 5) + fl) << 5) + fl;
        u16 t;
        if (cbs != NULL && cbs->set_flash_color != NULL) {
            cbs->set_flash_color(cbs->ctx, actorAddr, rgb);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            idx++;
            ew_w16(ewram, actorAddr + 0x22u, idx);
            if (idx >= 19u || kShadeVanishFlash[idx] == 0x20u) {
                ew_w16(ewram, actorAddr + 0x0Au, 8u);
                ew_w16(ewram, actorAddr + 0x3Au, 0x00F0u);
                ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            } else {
                ew_w16(ewram, actorAddr + 0x20u, kShadeVanishDur[idx]);
            }
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u);
            u8 r = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x80u, 0u);
            ew_w16(ewram, actorAddr + 0x82u, 0u);
            if (cbs != NULL && cbs->unreserve_panel != NULL) {
                cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            }
            ew_w8(ewram, actorAddr + 0x6Cu, 0u);
            if (cbs != NULL && cbs->play_sfx != NULL) {
                cbs->play_sfx(cbs->ctx, 0xB0u);
            }
            if (cbs != NULL && cbs->pick_move_panel != NULL) {
                u8 pc = 0u, pr = 0u;
                if (cbs->pick_move_panel(cbs->ctx, 0x080B4420u, actorAddr, &pc, &pr) != 0u) {
                    c = pc;
                    r = pr;
                }
            }
            ew_w8(ewram, actorAddr + 0x84u, c);
            ew_w8(ewram, actorAddr + 0x85u, r);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            RomGbaShadeManState7Teleport(ewram, actorAddr, cbs);
        }
    }
}

/* RS 0x080B4D62 (0x080B4D8C..0x080B4F64), BM +0x0C: ShadeMan_State12_BatSwarm */
void RomGbaShadeManState12BatSwarm(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
        ew_w16(ewram, actorAddr + 0x20u, 4u);
        if (cbs != NULL && cbs->spawn_fx != NULL) {
            cbs->spawn_fx(cbs->ctx, actorAddr, 0x1Cu);
        }
        if (cbs != NULL && cbs->play_sfx != NULL) {
            cbs->play_sfx(cbs->ctx, 0xB1u);
        }
        if (cbs != NULL && cbs->hide_collision != NULL) {
            cbs->hide_collision(cbs->ctx, actorAddr);
        }
        ew_w32(ewram, actorAddr + 0x78u, 0u);
        ew_w16(ewram, actorAddr + 0x3Au, 0x00F0u);
        ew_w8(ewram, actorAddr + 0x74u, 0u);
        if (ew_r8(ewram, actorAddr + 0x6Cu) != 1u) {
            u8 c = ew_r8(ewram, actorAddr + 0x12u);
            u8 r = ew_r8(ewram, actorAddr + 0x13u);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs != NULL && cbs->reserve_panel != NULL) {
                cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            }
            ew_w8(ewram, actorAddr + 0x6Cu, 1u);
        }
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 packed = (u8)((ew_r8(ewram, actorAddr + 0x13u) << 4) | ew_r8(ewram, actorAddr + 0x12u));
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            RomGbaShadeManSetBatVelocity(ewram, actorAddr, packed, 0u);
            if (cbs != NULL && cbs->coll_region_set != NULL) {
                cbs->coll_region_set(cbs->ctx, actorAddr, 0x10u, 3u, 3u);
            }
            if (cbs != NULL && cbs->show_collision != NULL) {
                cbs->show_collision(cbs->ctx, actorAddr, 1u);
            }
            ew_w8(ewram, actorAddr + 0x70u, 1u);
            ew_w8(ewram, actorAddr + 0x10u, 6u);
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                u32 i;
                for (i = 0u; i < 3u; i++) {
                    cbs->spawn_obj(cbs->ctx, 0x080CFB6Cu, actorAddr,
                                   ew_r8(ewram, actorAddr + 0x12u),
                                   ew_r8(ewram, actorAddr + 0x13u),
                                   (0x74u << 8) | packed,
                                   ew_r32(ewram, actorAddr + 0x3Cu), 0u);
                }
            }
        }
    } else if (sub == 8u) {
        u16 t;
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Fu);
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs != NULL && cbs->play_sfx != NULL) {
                cbs->play_sfx(cbs->ctx, 0xB2u);
            }
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
            RomGbaShadeManSetBatVelocity(ewram, actorAddr, 0u, 1u);
        }
    } else if (sub == 0x10u) {
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        if (ew_r8(ewram, actorAddr + 0x12u) == 0u || ew_r8(ewram, actorAddr + 0x12u) > 6u) {
            if (cbs != NULL && cbs->hide_collision != NULL) {
                cbs->hide_collision(cbs->ctx, actorAddr);
            }
            ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
            ew_w16(ewram, actorAddr + 0x3Au, 0x00F0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        }
    } else if (sub == 0x14u) {
        if (ew_r8(ewram, actorAddr + 0x74u) >= 3u) {
            u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                u8 c = ew_r8(ewram, actorAddr + 0x14u);
                u8 r = ew_r8(ewram, actorAddr + 0x15u);
                if (cbs != NULL && cbs->coll_region_set != NULL) {
                    cbs->coll_region_set(cbs->ctx, actorAddr, 0x10u, 2u, 3u);
                }
                ew_w8(ewram, actorAddr + 0x70u, 0u);
                ew_w8(ewram, actorAddr + 0x80u, 0u);
                ew_w16(ewram, actorAddr + 0x82u, 0u);
                ew_w8(ewram, actorAddr + 0x10u, 0u);
                if (cbs != NULL && cbs->unreserve_panel != NULL) {
                    cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
                }
                ew_w8(ewram, actorAddr + 0x6Cu, 0u);
                ew_w8(ewram, actorAddr + 0x84u, c);
                ew_w8(ewram, actorAddr + 0x85u, r);
                ew_w8(ewram, actorAddr + 9u, 7u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                RomGbaShadeManState7Teleport(ewram, actorAddr, cbs);
            }
        }
    }
}

/* =========================================================================
 * LaserMan (RS 0x080BFAEC..0x080C03F3, BM = RS + 0x0C)
 * ========================================================================= */

/* dat_080BFC6C (BM 0x080BFC78): Dark/Holy panel heal interval frames per tier */
static const u8 kLaserHealInterval[4] = { 10u, 8u, 6u, 4u };
/* dat_080BFCD4: SkyBeam direct-aim RNG threshold (out of 16) per tier */
static const u8 kLaserSkyAimRng[4] = { 6u, 8u, 10u, 10u };
/* dat_080BFCDC / 080C0184 / 080C0204 / 080C02A0: LaserMan attack damage per tier */
static const u8 kLaserDmg[4] = { 50u, 100u, 150u, 200u };
/* dat_080BFD10: SkyBeam cooldown table (8 entries) */
static const u8 kLaserSkyInterval[8] = { 20u, 30u, 40u, 30u, 40u, 30u, 40u, 20u };
/* dat_080C00C8: Post-teleport wait frames per tier */
static const u8 kLaserTeleWait[4] = { 20u, 18u, 16u, 14u };
/* dat_080C00D0: Teleport flash ramp */
static const u8 kLaserTeleFlash[8] = { 0x1Fu, 0x18u, 0x12u, 0x0Cu, 0u, 0u, 0u, 0u };
/* dat_080C03D8: SkyBeam storm total duration (u16) per tier */
static const u16 kLaserSkyDur[4] = { 0x0168u, 0x01E0u, 0x0258u, 0x02D0u };

static u8 laser_tier(const u8 *ewram, u32 actorAddr) {
    u8 t = ew_r8(ewram, actorAddr + 4u);
    return (t < 4u) ? t : 3u;
}

/* RS 0x080BFAEC, BM 0x080BFAF8: BN4_LASERMAN */
u32 RomGbaLaserManTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                              const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = BM_OFF(0x080BFB10u, isBlueMoon);
    if (idx == 4u) {
        target = BM_OFF(0x080BFB6Eu, isBlueMoon);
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

/* RS 0x080BFB10, BM 0x080BFB1C: LaserMan_Init */
void RomGbaLaserManInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                        const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 pal = (ew_r8(ewram, actorAddr + 4u) == 3u) ? 0x0Au : 0u;
    u32 ok = 1u;
    if (cbs != NULL && cbs->sprite_init != NULL) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 8u, 0x16u, pal);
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
    if (cbs != NULL && cbs->set_status_bits != NULL) {
        cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x11);
    }
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaLaserManUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080BFB6E, BM 0x080BFB7A: LaserMan_Update */
void RomGbaLaserManUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviBoss6Cbs *cbs) {
    u32 ts = (cbs != NULL && cbs->time_stop != NULL) ? cbs->time_stop(cbs->ctx) : 0u;
    if (ts == 0u) {
        RomGbaLaserManPanelHealTick(ewram, actorAddr, cbs);
        RomGbaLaserManSkyBeamTick(ewram, actorAddr, cbs);
    }
    if (cbs != NULL && cbs->navi_prestep != NULL) {
        cbs->navi_prestep(cbs->ctx, actorAddr);
    }
    if (cbs != NULL && cbs->navi_runner != NULL) {
        cbs->navi_runner(cbs->ctx, actorAddr, BM_OFF(0x080BFB94u, isBlueMoon));
    }
    if (cbs != NULL && cbs->collision_present != NULL) {
        cbs->collision_present(cbs->ctx, actorAddr);
    }
}

/* RS 0x080BFC08, BM 0x080BFC14: LaserMan_ValidateChargeFx */
u32 RomGbaLaserManValidateChargeFx(const u8 *ewram, u32 objAddr) {
    if (objAddr < 0x02000000u || objAddr + 8u > 0x02040000u) {
        return 0u;
    }
    if ((ew_r8(ewram, objAddr) & 1u) == 0u) return 0u;
    if (ew_r8(ewram, objAddr + 2u) != 0x84u) return 0u;
    if (ew_r8(ewram, objAddr + 1u) != 0u) return 0u;
    {
        u8 id = ew_r8(ewram, objAddr + 4u);
        if (id < 0x42u || id > 0x44u) return 0u;
    }
    return objAddr;
}

/* RS 0x080BFBC8, BM 0x080BFBD4: LaserMan_State5_Cleanup */
void RomGbaLaserManState5Cleanup(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 savedAnim;
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u && ew_r8(ewram, actorAddr + 0x10u) >= 5u) {
        u32 fx = RomGbaLaserManValidateChargeFx(ewram, ew_r32(ewram, actorAddr + 0x6Cu));
        ew_w8(ewram, actorAddr + 0x10u, 0u);
        if (fx != 0u) {
            ew_w32(ewram, fx + 8u, 8u);
        }
    }
    savedAnim = ew_r8(ewram, actorAddr + 0x10u);
    if (cbs != NULL && cbs->generic_state != NULL) {
        cbs->generic_state(cbs->ctx, 0x08010FAEu, actorAddr);
    }
    ew_w8(ewram, actorAddr + 0x10u, savedAnim);
    if (ew_r8(ewram, actorAddr + 9u) != 5u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x32u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BFC30, BM 0x080BFC3C: LaserMan_PanelHealTick */
void RomGbaLaserManPanelHealTick(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss6Cbs *cbs) {
    u32 cnt = 0u;
    if (cbs != NULL && cbs->panel_count != NULL) {
        cnt = cbs->panel_count(cbs->ctx, 0x0Bu, 0u) + cbs->panel_count(cbs->ctx, 0x0Bu, 1u);
    }
    ew_w32(ewram, actorAddr + 0x60u, cnt);
    if (cnt != 0u) {
        u8 lim = kLaserHealInterval[laser_tier(ewram, actorAddr)];
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x22u) + 1u);
        if (t >= lim) {
            if (cbs != NULL && cbs->heal_actor != NULL) {
                cbs->heal_actor(cbs->ctx, actorAddr, 1u);
            }
            t = 0u;
        }
        ew_w16(ewram, actorAddr + 0x22u, t);
    }
}

/* RS 0x080BFC70 + 0x080BFCF8, BM +0x0C: LaserMan_SkyBeamTick */
void RomGbaLaserManSkyBeamTick(u8 *ewram, u32 actorAddr,
                               const struct RomGbaNaviBoss6Cbs *cbs) {
    s32 rem = (s32)ew_r32(ewram, actorAddr + 0x64u) - 1;
    u32 sub;
    if (rem < 0) {
        return;
    }
    ew_w32(ewram, actorAddr + 0x64u, (u32)rem);
    if (cbs != NULL && cbs->camera_shake != NULL) {
        cbs->camera_shake(cbs->ctx, 0u, 1u);
    }
    sub = ew_r32(ewram, actorAddr + 0x68u) - 1u;
    ew_w32(ewram, actorAddr + 0x68u, sub);
    if (sub == 0u) {
        u32 r0 = (cbs != NULL && cbs->rng != NULL) ? cbs->rng(cbs->ctx) : 0u;
        u32 r1 = (cbs != NULL && cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 0u;
        u8 pCol = 2u, pRow = 2u;
        u8 tier = laser_tier(ewram, actorAddr);
        ew_w32(ewram, actorAddr + 0x68u, kLaserSkyInterval[r0 & 7u]);
        if (cbs != NULL && cbs->enemy_player_panel != NULL) {
            cbs->enemy_player_panel(cbs->ctx, actorAddr, &pCol, &pRow);
        }
        if (r1 >= kLaserSkyAimRng[tier] && cbs != NULL && cbs->pick_move_panel != NULL) {
            u8 ac = 0u, ar = 0u;
            if (cbs->pick_move_panel(cbs->ctx, 0x080BFCECu, actorAddr, &ac, &ar) != 0u) {
                pCol = ac;
                pRow = ar;
            }
        }
        if (cbs != NULL && cbs->spawn_obj != NULL) {
            cbs->spawn_obj(cbs->ctx, 0x080D0A40u, actorAddr, pCol, pRow, 0u,
                           0x00280000u + kLaserDmg[tier], 0u);
        }
    }
}

static void laser_queue_tele(u8 *ewram, u32 actorAddr, u8 c, u8 r, u8 nextAiMode,
                             const struct RomGbaNaviBoss6Cbs *cbs) {
    /* sub_080BFF3E */
    u32 ai = actorAddr + 0x78u;
    ew_w8(ewram, ai, nextAiMode);
    ew_w16(ewram, ai + 2u, 0u);
    ew_w8(ewram, ai + 4u, c);
    ew_w8(ewram, ai + 5u, r);
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
    RomGbaLaserManState8Teleport(ewram, actorAddr, cbs);
}

/* RS 0x080BFD18 (0x080BFD44..0x080BFF94), BM +0x0C: LaserMan_Decision */
void RomGbaLaserManDecision(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss6Cbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    u8 mode = ew_r8(ewram, ai);
    if (mode == 4u || mode == 8u || mode == 0x0Cu || mode == 0x10u) {
        /* sub_080BFF58 / 080BFF6C / 080BFF80 / 080BFF94 -> states 9..12 */
        ew_w8(ewram, actorAddr + 9u, (u8)(8u + (mode >> 2)));
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
        return;
    }

    /* sub_080BFD5C */
    {
        u8 c = ew_r8(ewram, actorAddr + 0x12u);
        u8 r = ew_r8(ewram, actorAddr + 0x13u);
        u16 curHp = ew_r16(ewram, actorAddr + 0x24u);
        u16 maxHp = ew_r16(ewram, actorAddr + 0x26u);
        if (ew_r8(ewram, ai + 8u) < 5u) {
            if (ew_r8(ewram, ai + 9u) < 1u) {
                ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u));
                if (cbs != NULL && cbs->pick_move_panel != NULL) {
                    u8 pc = 0u, pr = 0u;
                    if (cbs->pick_move_panel(cbs->ctx, 0x080B56A4u, actorAddr, &pc, &pr) != 0u) {
                        c = pc;
                        r = pr;
                    }
                }
                laser_queue_tele(ewram, actorAddr, c, r, 0u, cbs);
            } else if (curHp <= (u16)((maxHp >> 1) + (maxHp >> 2)) &&
                       ((cbs != NULL && cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 15u) < 4u) {
                /* sub_080BFEB8 -> State 11 StatusBeam (mode 0x0C) */
                ew_w8(ewram, ai + 9u, 0u);
                ew_w8(ewram, ai + 8u, (u8)(ew_r8(ewram, ai + 8u) + 1u));
                laser_queue_tele(ewram, actorAddr, c, r, 0x0Cu, cbs);
            } else {
                /* sub_080BFDEE -> State 9 LaserBeam (mode 4) */
                ew_w8(ewram, ai + 9u, 0u);
                ew_w8(ewram, ai + 8u, (u8)(ew_r8(ewram, ai + 8u) + 1u));
                laser_queue_tele(ewram, actorAddr, c, r, 4u, cbs);
            }
        } else {
            if (curHp <= (u16)(maxHp >> 1) && ew_r32(ewram, actorAddr + 0x60u) == 0u) {
                /* sub_080BFE68 -> State 10 DarkHole (mode 8) at (6,2) */
                ew_w8(ewram, ai + 8u, 0u);
                laser_queue_tele(ewram, actorAddr, 6u, 2u, 8u, cbs);
            } else if (ew_r32(ewram, actorAddr + 0x64u) == 0u) {
                /* sub_080BFEFC -> State 12 SkyLaserCharge (mode 0x10) */
                ew_w8(ewram, ai + 8u, 0u);
                laser_queue_tele(ewram, actorAddr, c, r, 0x10u, cbs);
            } else {
                laser_queue_tele(ewram, actorAddr, c, r, 0u, cbs);
            }
        }
    }
}

/* RS 0x080BFFB4, BM 0x080BFFC0: LaserMan_State7_Wait */
void RomGbaLaserManState7Wait(u8 *ewram, u32 actorAddr) {
    s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 0x10u, 0u);
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BFFCC (0x080BFFF0..0x080C00D8), BM +0x0C: LaserMan_State8_Teleport */
void RomGbaLaserManState8Teleport(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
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
            u8 c = ew_r8(ewram, actorAddr + 0x7Cu);
            u8 r = ew_r8(ewram, actorAddr + 0x7Du);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs != NULL && cbs->reserve_panel != NULL) {
                cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            }
        }
        if (cbs != NULL && cbs->hide_collision != NULL) {
            cbs->hide_collision(cbs->ctx, actorAddr);
        }
        ew_w16(ewram, actorAddr + 0x20u, 5u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t = ew_r16(ewram, actorAddr + 0x20u);
        u8 fl = (t < 8u) ? kLaserTeleFlash[t] : 0u;
        u16 rgb = (u16)((((0x20u + fl) << 5) + fl) << 5) + fl;
        if (cbs != NULL && cbs->set_flash_color != NULL) {
            cbs->set_flash_color(cbs->ctx, actorAddr, rgb);
        }
        t = (u16)(t - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x14u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x15u));
            if (cbs != NULL && cbs->snap_to_panel != NULL) {
                cbs->snap_to_panel(cbs->ctx, actorAddr);
            }
            if (cbs != NULL && cbs->update_occupant != NULL) {
                cbs->update_occupant(cbs->ctx, actorAddr);
            }
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 5u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = ew_r16(ewram, actorAddr + 0x20u);
        u32 idx = (t <= 5u) ? (5u - t) : 0u;
        u8 fl = kLaserTeleFlash[idx];
        u16 rgb = (u16)((((0x20u + fl) << 5) + fl) << 5) + fl;
        if (cbs != NULL && cbs->set_flash_color != NULL) {
            cbs->set_flash_color(cbs->ctx, actorAddr, rgb);
        }
        t = (u16)(t - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u16 wait = (ew_r8(ewram, actorAddr + 0x78u) == 4u)
                           ? 0x0Au : kLaserTeleWait[laser_tier(ewram, actorAddr)];
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            }
            if (cbs != NULL && cbs->set_status_bits != NULL) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            }
            if (cbs != NULL && cbs->show_collision != NULL) {
                cbs->show_collision(cbs->ctx, actorAddr, 1u);
            }
            if (cbs != NULL && cbs->unreserve_panel != NULL) {
                cbs->unreserve_panel(cbs->ctx, actorAddr,
                                     ew_r8(ewram, actorAddr + 0x14u),
                                     ew_r8(ewram, actorAddr + 0x15u));
            }
            ew_w16(ewram, actorAddr + 0x20u, wait);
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

/* RS 0x080C00EC (0x080C0110..0x080C01A0), BM +0x0C: LaserMan_State9_LaserBeam */
void RomGbaLaserManState9LaserBeam(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 0x17u);
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            u32 dmg = 0x00280000u + kLaserDmg[laser_tier(ewram, actorAddr)];
            s32 dir = (cbs != NULL && cbs->facing_dir != NULL)
                          ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080D5596u, actorAddr, (u32)(dir * 2), 0u, 0u, dmg, 0u);
            }
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            }
            ew_w8(ewram, actorAddr + 0x10u, 1u);
            if (cbs != NULL && cbs->play_sfx != NULL) {
                cbs->play_sfx(cbs->ctx, 0x0101u);
            }
            ew_w16(ewram, actorAddr + 0x20u, 0x32u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            laser_queue_tele(ewram, actorAddr, ew_r8(ewram, actorAddr + 0x12u),
                             ew_r8(ewram, actorAddr + 0x13u), 0u, cbs);
        }
    }
}

/* RS 0x080C01B0 (0x080C01D0..0x080C0214), BM +0x0C: LaserMan_State10_DarkHole */
void RomGbaLaserManState10DarkHole(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u32 blocked = (cbs != NULL && cbs->battle_blocked != NULL)
                          ? cbs->battle_blocked(cbs->ctx) : 0u;
        if (blocked == 0u) {
            u32 dmg = 0x00280000u + kLaserDmg[laser_tier(ewram, actorAddr)];
            ew_w8(ewram, actorAddr + 0x10u, 0x17u);
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080E3DDEu, actorAddr,
                               ew_r8(ewram, actorAddr + 0x12u),
                               ew_r8(ewram, actorAddr + 0x13u), 1u, dmg, 0u);
            }
        }
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        ew_w16(ewram, actorAddr + 0x0Au, 8u);
    } else if (sub == 8u) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            laser_queue_tele(ewram, actorAddr, ew_r8(ewram, actorAddr + 0x12u),
                             ew_r8(ewram, actorAddr + 0x13u), 0u, cbs);
        }
    }
}

/* RS 0x080C0224 (0x080C0248..0x080C02B4), BM +0x0C: LaserMan_State11_StatusBeam */
void RomGbaLaserManState11StatusBeam(u8 *ewram, u32 actorAddr,
                                     const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 2u);
        ew_w16(ewram, actorAddr + 0x20u, 0x37u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        s16 t;
        if (cur == 0x19u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x18u);
        }
        t = (s16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            u32 blocked = (cbs != NULL && cbs->battle_blocked != NULL)
                              ? cbs->battle_blocked(cbs->ctx) : 0u;
            if (blocked == 0u && cbs != NULL && cbs->spawn_obj != NULL) {
                s32 dir = (cbs->facing_dir != NULL) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
                u32 dmg = 0x00280000u + kLaserDmg[laser_tier(ewram, actorAddr)];
                cbs->spawn_obj(cbs->ctx, 0x080E3EECu, actorAddr,
                               (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir),
                               ew_r8(ewram, actorAddr + 0x13u), 0u, dmg, 0u);
            }
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        ew_w8(ewram, actorAddr + 0x10u, 4u);
        ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
        ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
    } else if (sub == 0x0Cu) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            laser_queue_tele(ewram, actorAddr, ew_r8(ewram, actorAddr + 0x12u),
                             ew_r8(ewram, actorAddr + 0x13u), 0u, cbs);
        }
    }
}

/* RS 0x080C02C4 (0x080C02FC..0x080C03E4), BM +0x0C: LaserMan_State12_SkyLaserCharge */
void RomGbaLaserManState12SkyLaserCharge(u8 *ewram, u32 actorAddr,
                                         const struct RomGbaNaviBoss6Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 0x10u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            if (cbs != NULL && cbs->spawn_fx != NULL) {
                cbs->spawn_fx(cbs->ctx, actorAddr, 0x42u);
            }
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x10u);
            }
            ew_w16(ewram, actorAddr + 0x20u, 0x4Fu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        s16 t;
        if (cur == 0x41u) {
            ew_w8(ewram, actorAddr + 0x10u, 6u);
            if (cbs != NULL && cbs->play_sfx != NULL) {
                cbs->play_sfx(cbs->ctx, 0x0104u);
            }
            if (cbs != NULL && cbs->camera_shake != NULL) {
                cbs->camera_shake(cbs->ctx, 1u, 0x3Cu);
            }
            if (cbs != NULL && cbs->spawn_fx != NULL) {
                cbs->spawn_fx(cbs->ctx, actorAddr, 0x43u);
            }
        } else if (cur == 5u) {
            u32 r0 = (cbs != NULL && cbs->rng != NULL) ? cbs->rng(cbs->ctx) : 0u;
            if (cbs != NULL && cbs->spawn_fx != NULL) {
                cbs->spawn_fx(cbs->ctx, actorAddr, 0x44u);
            }
            ew_w32(ewram, actorAddr + 0x64u, kLaserSkyDur[laser_tier(ewram, actorAddr)]);
            ew_w32(ewram, actorAddr + 0x68u, kLaserSkyInterval[r0 & 7u]);
        }
        t = (s16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w32(ewram, actorAddr + 0x6Cu, 0u);
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            laser_queue_tele(ewram, actorAddr, ew_r8(ewram, actorAddr + 0x12u),
                             ew_r8(ewram, actorAddr + 0x13u), 0u, cbs);
        }
    }
    /* Sync attached charge effect object position [actor+0x6C] */
    {
        u32 fx = RomGbaLaserManValidateChargeFx(ewram, ew_r32(ewram, actorAddr + 0x6Cu));
        if (fx != 0u) {
            ew_w32(ewram, fx + 0x34u, ew_r32(ewram, actorAddr + 0x34u));
            ew_w32(ewram, fx + 0x38u, ew_r32(ewram, actorAddr + 0x38u));
        }
    }
}
