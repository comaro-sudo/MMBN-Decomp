/*
 * ROM-traced C99 for Bass V1 / Omega / XX (cprep33h):
 *   - Bass (T1=0x36, IDs 0xE4=V1 [tier 0], 0xE5=Omega [tier 3], 0xE6=XX [tier 1],
 *     RS 0x080C4694..0x080C591F, BM = RS + 0x0C)
 *
 * All memory accesses use EWRAM helpers from core_ewram_rom.h.
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

#define BM_OFF(rs, is_bm) ((rs) + ((is_bm) ? 0x0Cu : 0u))

/* dat_080C4A88..080C4AB2: Easing curve numerators (/ 36) for 6/8/12/16-frame dash */
static const u8 kBassEase6[6]  = { 3u, 9u, 18u, 27u, 33u, 36u };
static const u8 kBassEase8[8]  = { 2u, 6u, 11u, 17u, 23u, 28u, 33u, 36u };
static const u8 kBassEase12[12] = { 1u, 3u, 6u, 10u, 14u, 18u, 22u, 26u, 30u, 33u, 35u, 36u };
static const u8 kBassEase16[16] = {
    1u, 2u, 3u, 5u, 7u, 10u, 13u, 17u, 21u, 24u, 27u, 30u, 32u, 34u, 35u, 36u
};

/* dat_080C4B10: BusterRake target picker weights (0=player, 4=adj, 8=random) */
static const u8 kBassRakePicker[16] = {
    0u, 4u, 8u, 0u, 4u, 8u, 0u, 4u,
    8u, 0u, 4u, 8u, 0u, 4u, 0u, 4u
};

/* Per-tier tables indexed by [actor+4]: 0=V1, 1=XX, 2=(unused/XX), 3=Omega */
/* dat_080C4B38 (BM 0x080C4B44): BusterRake damage per tier */
static const u16 kBassRakeDmg[4] = { 100u, 300u, 300u, 200u };
/* dat_080C4CEC (BM 0x080C4CF8): DarknessOverload / Hell'sRolling damage per tier */
static const u16 kBassOverloadDmg[4] = { 200u, 600u, 600u, 400u };
/* dat_080C4D6C (BM 0x080C4D78): DarkArmBlade slash damage per tier */
static const u16 kBassBladeDmg[4] = { 100u, 300u, 300u, 200u };
/* dat_080C53D0 (BM 0x080C53DC): VanishingWorld / EarthBreaker damage per tier */
static const u16 kBassEarthDmg[4] = { 300u, 900u, 900u, 600u };
/* dat_080C4FC0 / dat_080C54E8: Teleport / Dash flight duration frames per tier */
static const u8 kBassTeleFrames[4] = { 16u, 12u, 12u, 12u };
/* dat_080C5014: Post-teleport wait frames per tier */
static const u8 kBassTeleWait[4] = { 20u, 10u, 10u, 15u };
/* dat_080C50C0: BusterRake total shot count per tier */
static const u8 kBassRakeShots[4] = { 18u, 30u, 30u, 22u };
/* dat_080C5108 (RS 0x0C5108 / BM 0x0C5114 = 0x0806060A): BusterRake shot delay per tier */
static const u8 kBassRakeDelay[4] = { 10u, 6u, 6u, 8u };
/* dat_080C4D60: DarkArmBlade hitbox descriptor (normal vs wide) */
static const u32 kBassBladeHitbox[2] = { 0x0705FF02u, 0x0705FF04u };
/* dat_080C4D58: DarkArmBlade FX direction sign (s8[2]) and FX IDs (u8[2]) */
static const s8 kBassBladeDir[2] = { 1, -1 };
static const u8 kBassBladeFx[2] = { 0x5Bu, 0x5Cu };

static u8 bass_tier(const u8 *ewram, u32 actorAddr) {
    u8 t = ew_r8(ewram, actorAddr + 4u);
    return (t < 4u) ? t : 3u;
}

/* RS 0x080C4694, BM 0x080C46A0: BN4_BASS */
u32 RomGbaBassTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviBassCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = BM_OFF(0x080C46B8u, isBlueMoon);
    if (idx == 4u) {
        target = BM_OFF(0x080C4730u, isBlueMoon);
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

/* RS 0x080C46B8, BM 0x080C46C4: Bass_Init */
void RomGbaBassInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                    const struct RomGbaNaviBassCbs *cbs) {
    u8 tier = ew_r8(ewram, actorAddr + 4u);
    u8 pal = (tier == 3u) ? 7u : ((tier == 0u) ? 0u : 9u);
    u32 ok = 1u;
    if (cbs != NULL && cbs->sprite_init != NULL) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 8u, 0x19u, pal);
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
    if (cbs != NULL && cbs->spawn_obj != NULL) {
        u32 cloak = cbs->spawn_obj(cbs->ctx, 0x080CC5F4u, actorAddr, 0x000E1908u, 0u, 0u, 0u, 0u);
        ew_w32(ewram, actorAddr + 0x7Cu, cloak);
    }
    ew_w32(ewram, actorAddr + 0x74u, 0x0Au);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaBassUpdate(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080C4730, BM 0x080C473C: Bass_Update */
void RomGbaBassUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                      const struct RomGbaNaviBassCbs *cbs) {
    if (cbs != NULL && cbs->navi_prestep != NULL) {
        cbs->navi_prestep(cbs->ctx, actorAddr);
    }
    if (cbs != NULL && cbs->navi_runner != NULL) {
        cbs->navi_runner(cbs->ctx, actorAddr, BM_OFF(0x080C474Cu, isBlueMoon));
    }
    if (cbs != NULL && cbs->collision_present != NULL) {
        cbs->collision_present(cbs->ctx, actorAddr);
    }
    RomGbaBassAuraTick(ewram, actorAddr, cbs);
}

/* RS 0x080C4780, BM 0x080C478C: BassDefeatedSetFlag */
void RomGbaBassDefeatedSetFlag(const u8 *ewram, u32 actorAddr,
                               const struct RomGbaNaviBassCbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u && ew_r8(ewram, actorAddr + 4u) != 0u) {
        if (cbs != NULL && cbs->set_event_flag != NULL) {
            cbs->set_event_flag(cbs->ctx, 0u, 0x6Fu);
        }
    }
    if (cbs != NULL && cbs->generic_state != NULL) {
        cbs->generic_state(cbs->ctx, 0x08010D4Cu, actorAddr);
    }
}

/* RS 0x080C479C, BM 0x080C47A8: Bass_State3_Flinch */
void RomGbaBassState3Flinch(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBassCbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        ew_w32(ewram, actorAddr + 0x78u, 0u);
        ew_w8(ewram, actorAddr + 5u, 0u);
    }
    if (cbs != NULL && cbs->generic_state != NULL) {
        cbs->generic_state(cbs->ctx, 0x08010E88u, actorAddr);
    }
}

/* RS 0x080C4A44, BM 0x080C4A50: Bass_EaseStep (returns (1<<16) - (curve[t-1]<<16)/36) */
u32 RomGbaBassEaseStep(u16 totalFrames, u16 curTimer) {
    const u8 *tbl = kBassEase16;
    u32 maxIdx = 15u;
    u32 idx = (curTimer > 0u) ? (u32)(curTimer - 1u) : 0u;
    u32 val;
    if (totalFrames == 6u) {
        tbl = kBassEase6; maxIdx = 5u;
    } else if (totalFrames == 8u) {
        tbl = kBassEase8; maxIdx = 7u;
    } else if (totalFrames == 12u) {
        tbl = kBassEase12; maxIdx = 11u;
    }
    if (idx > maxIdx) idx = maxIdx;
    val = ((u32)tbl[idx] << 16) / 36u;
    return 0x00010000u - val;
}

/* RS 0x080C4C90, BM 0x080C4C9C: Bass_RakeCooldownTick */
void RomGbaBassRakeCooldownTick(u8 *ewram, u32 actorAddr) {
    u32 i;
    for (i = 0u; i < 18u; i++) {
        u8 v = ew_r8(ewram, actorAddr + 0x60u + i);
        if (v > 0u) {
            ew_w8(ewram, actorAddr + 0x60u + i, (u8)(v - 1u));
        }
    }
}

/* RS 0x080C4E28, BM 0x080C4E34: Bass_CrackPlayerCols */
void RomGbaBassCrackPlayerCols(const struct RomGbaNaviBassCbs *cbs) {
    u8 r, c;
    if (cbs == NULL) return;
    for (r = 3u; r >= 1u; r--) {
        for (c = 2u; c >= 1u; c--) {
            u32 flags = (cbs->panel_flags != NULL) ? cbs->panel_flags(cbs->ctx, c, r) : 0u;
            if ((flags & 0x40u) == 0u && cbs->crack_panel != NULL) {
                cbs->crack_panel(cbs->ctx, c, r);
            }
        }
    }
}

/* RS 0x080C4E4E, BM 0x080C4E5A: Bass_AuraTick (Bass XX tier 1 only) */
void RomGbaBassAuraTick(u8 *ewram, u32 actorAddr,
                        const struct RomGbaNaviBassCbs *cbs) {
    u32 t74;
    if (ew_r8(ewram, actorAddr + 4u) != 1u) return;
    if (ew_r8(ewram, actorAddr + 9u) == 0u) return;
    if (cbs != NULL && cbs->time_stop != NULL && cbs->time_stop(cbs->ctx) != 0u) return;
    t74 = ew_r32(ewram, actorAddr + 0x74u);
    if (t74 == 0u) {
        u32 coll = ew_r32(ewram, actorAddr + 0x54u);
        if (coll >= 0x02000000u && coll + 0x24u <= 0x02040000u && ew_r8(ewram, coll + 4u) == 4u) {
            if (ew_r8(ewram, coll + 0x20u) != 0u && ew_r32(ewram, actorAddr + 0x50u) == 0u) {
                if (cbs != NULL && cbs->spawn_obj != NULL) {
                    cbs->spawn_obj(cbs->ctx, 0x080E74B4u, actorAddr, actorAddr + 0x50u, 0u, 0u, 0u, 0u);
                }
            }
            return;
        }
    }
    t74--;
    ew_w32(ewram, actorAddr + 0x74u, t74);
    if (t74 == 0u) {
        if (cbs != NULL && cbs->barrier_set != NULL) {
            cbs->barrier_set(cbs->ctx, actorAddr, 4u);
        }
        if (cbs != NULL && cbs->spawn_obj != NULL) {
            cbs->spawn_obj(cbs->ctx, 0x080E74B4u, actorAddr, actorAddr + 0x50u, 0u, 0u, 0u, 0u);
        }
        if (cbs != NULL && cbs->play_sfx != NULL) {
            cbs->play_sfx(cbs->ctx, 0x0125u);
        }
    }
}

/* RS 0x080C58EE, BM 0x080C58FA: Bass_SyncFlips */
void RomGbaBassSyncFlips(const u8 *ewram, u32 actorAddr,
                         const struct RomGbaNaviBassCbs *cbs) {
    u32 flip = ew_r32(ewram, actorAddr + 0x78u) ^ 1u;
    if (cbs != NULL && cbs->set_flip != NULL) {
        u32 cloak = ew_r32(ewram, actorAddr + 0x7Cu);
        u32 aura = ew_r32(ewram, actorAddr + 0x50u);
        cbs->set_flip(cbs->ctx, actorAddr, flip);
        if (cloak != 0u) cbs->set_flip(cbs->ctx, cloak, flip);
        if (aura != 0u) cbs->set_flip(cbs->ctx, aura, flip);
    }
}

/* RS 0x080C47B0 (0x080C47D8..0x080C4936), BM +0x0C: Bass_Decision */
void RomGbaBassDecision(u8 *ewram, u32 actorAddr,
                        const struct RomGbaNaviBassCbs *cbs) {
    u32 ai = actorAddr + 0x80u;
    u8 mode = ew_r8(ewram, ai);
    if (mode == 0u) {
        if (ew_r8(ewram, ai + 1u) == 0u) {
            /* sub_080C47F4 */
            if (ew_r8(ewram, ai + 9u) < 2u) {
                u32 r = (cbs != NULL && cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 3u) : 0u;
                if (r > 2u) r = 2u;
                ew_w8(ewram, ai, 4u);
                ew_w16(ewram, ai + 2u, 0u);
                ew_w8(ewram, ai + 0x0Au, (u8)(r + 2u));
            } else {
                u32 st = (cbs != NULL && cbs->get_status != NULL)
                             ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
                if ((st & 0x0000A000u) == 0u) {
                    ew_w8(ewram, ai + 0x0Bu, (u8)(ew_r8(ewram, ai + 0x0Bu) ^ 1u));
                    ew_w8(ewram, actorAddr + 9u, 0x0Cu);
                    ew_w16(ewram, actorAddr + 0x0Au, 0u);
                }
                ew_w8(ewram, ai + 1u, 4u);
            }
        } else {
            /* sub_080C4838 */
            if (ew_r8(ewram, ai + 8u) < 2u) {
                ew_w8(ewram, ai, 0x0Cu);
                ew_w16(ewram, ai + 2u, 0u);
            } else {
                ew_w8(ewram, actorAddr + 9u, 0x0Bu);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                ew_w8(ewram, ai + 1u, 0u);
            }
            if (cbs == NULL || cbs->rng == NULL || (cbs->rng(cbs->ctx) & 1u) == 0u) {
                ew_w8(ewram, ai + 9u, 0u);
            }
        }
    } else if (mode == 4u) {
        /* sub_080C4864: random teleport hops */
        u8 c = ew_r8(ewram, actorAddr + 0x12u);
        u8 r = ew_r8(ewram, actorAddr + 0x13u);
        u8 rem;
        if (cbs != NULL && cbs->pick_move_panel != NULL) {
            u8 pc = 0u, pr = 0u;
            if (cbs->pick_move_panel(cbs->ctx, 0x080B552Au, actorAddr, &pc, &pr) != 0u) {
                c = pc; r = pr;
            }
        }
        ew_w8(ewram, ai + 4u, c);
        ew_w8(ewram, ai + 5u, r);
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        RomGbaBassState8Teleport(ewram, actorAddr, cbs);
        rem = (u8)(ew_r8(ewram, ai + 0x0Au) - 1u);
        ew_w8(ewram, ai + 0x0Au, rem);
        if (rem == 0u) {
            ew_w8(ewram, ai, 8u);
            ew_w16(ewram, ai + 2u, 0u);
        }
    } else if (mode == 8u) {
        /* sub_080C48CC: move to back panel then State 9 BusterRake */
        if (ew_r8(ewram, ai + 2u) == 0u) {
            u32 r = (cbs != NULL && cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 1u) : 0u;
            u8 pc = 0u, pr = 0u;
            u32 ok = (cbs != NULL && cbs->pick_move_panel != NULL)
                         ? cbs->pick_move_panel(cbs->ctx, 0x080C49A4u, actorAddr, &pc, &pr) : 0u;
            ew_w8(ewram, ai + 2u, 1u);
            ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + r + 1u));
            if (ok != 0u) {
                ew_w8(ewram, ai + 4u, pc);
                ew_w8(ewram, ai + 5u, pr);
                ew_w32(ewram, actorAddr + 0x60u, ((u32)pr << 4) | pc);
                ew_w8(ewram, actorAddr + 9u, 8u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                RomGbaBassState8Teleport(ewram, actorAddr, cbs);
                return;
            }
        } else {
            u32 cur = ((u32)ew_r8(ewram, actorAddr + 0x13u) << 4) | ew_r8(ewram, actorAddr + 0x12u);
            if (cur == ew_r32(ewram, actorAddr + 0x60u)) {
                ew_w8(ewram, actorAddr + 9u, 9u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            } else {
                ew_w16(ewram, actorAddr + 0x20u, 0x14u);
                ew_w8(ewram, actorAddr + 9u, 7u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
        }
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
    } else if (mode == 0x0Cu) {
        /* sub_080C4936: move to (6,2) then State 10 DarknessOverload */
        if (ew_r8(ewram, ai + 2u) == 0u) {
            u8 pc = 0u, pr = 0u;
            u32 ok = (cbs != NULL && cbs->pick_move_panel != NULL)
                         ? cbs->pick_move_panel(cbs->ctx, 0x080C4A22u, actorAddr, &pc, &pr) : 0u;
            ew_w8(ewram, ai + 2u, 1u);
            if (ok != 0u) {
                ew_w8(ewram, ai + 4u, pc);
                ew_w8(ewram, ai + 5u, pr);
                ew_w32(ewram, actorAddr + 0x60u, ((u32)pr << 4) | pc);
                ew_w8(ewram, actorAddr + 9u, 8u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                RomGbaBassState8Teleport(ewram, actorAddr, cbs);
                return;
            }
        } else {
            u32 cur = ((u32)ew_r8(ewram, actorAddr + 0x13u) << 4) | ew_r8(ewram, actorAddr + 0x12u);
            if (cur == ew_r32(ewram, actorAddr + 0x60u)) {
                u32 r = (cbs != NULL && cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 1u) : 0u;
                ew_w8(ewram, actorAddr + 9u, 0x0Au);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                ew_w8(ewram, ai + 8u, (u8)(ew_r8(ewram, ai + 8u) + r + 1u));
            } else {
                ew_w16(ewram, actorAddr + 0x20u, 0x14u);
                ew_w8(ewram, actorAddr + 9u, 7u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
        }
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
        ew_w8(ewram, ai + 1u, 0u);
    }
}

/* RS 0x080C4EA8, BM 0x080C4EB4: Bass_State7_Wait */
void RomGbaBassState7Wait(u8 *ewram, u32 actorAddr) {
    s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080C5428, BM 0x080C5434: Bass_DashStart */
void RomGbaBassDashStart(u8 *ewram, u32 actorAddr,
                         const struct RomGbaNaviBassCbs *cbs) {
    u32 ai = actorAddr + 0x80u;
    u16 frames = kBassTeleFrames[bass_tier(ewram, actorAddr)];
    s32 dx = (s32)ew_r8(ewram, ai + 4u) - (s32)ew_r8(ewram, actorAddr + 0x12u);
    s32 dy = (s32)ew_r8(ewram, ai + 5u) - (s32)ew_r8(ewram, actorAddr + 0x13u);
    if (cbs != NULL && cbs->set_status_bits != NULL) {
        cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
    }
    ew_w32(ewram, actorAddr + 0x40u, (u32)dx);
    ew_w32(ewram, actorAddr + 0x44u, (u32)dy);
    if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) {
        frames = (u16)(frames >> 1);
    }
    ew_w16(ewram, actorAddr + 0x20u, frames);
    ew_w16(ewram, actorAddr + 0x22u, frames);
    if (cbs != NULL && cbs->hide_collision != NULL) {
        cbs->hide_collision(cbs->ctx, actorAddr);
    }
    ew_w16(ewram, actorAddr + 0x3Au, 0x00F0u);
}

/* RS 0x080C4EBC (0x080C4EE0 / 0x080C4FD0 / 0x080C4EA8), BM +0x0C: Bass_State8_Teleport */
void RomGbaBassState8Teleport(u8 *ewram, u32 actorAddr,
                              const struct RomGbaNaviBassCbs *cbs) {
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
        {
            u32 ai = actorAddr + 0x80u;
            u8 c = ew_r8(ewram, ai + 4u);
            u8 r = ew_r8(ewram, ai + 5u);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs != NULL && cbs->reserve_panel != NULL) {
                cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            }
        }
        ew_w8(ewram, actorAddr + 0x10u, 0u);
        RomGbaBassDashStart(ewram, actorAddr, cbs);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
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
            if (cbs != NULL && cbs->show_collision != NULL) {
                cbs->show_collision(cbs->ctx, actorAddr, 1u);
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
            ew_w16(ewram, actorAddr + 0x20u, kBassTeleWait[bass_tier(ewram, actorAddr)]);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        RomGbaBassState7Wait(ewram, actorAddr);
    }
}

/* RS 0x080C4AB4, BM 0x080C4AC0: Bass_FireBusterRakeShot */
void RomGbaBassFireBusterRakeShot(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBassCbs *cbs) {
    u32 st = (cbs != NULL && cbs->get_status != NULL)
                 ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    u8 col = 2u, row = 2u;
    u32 ok = 1u;
    if (cbs != NULL && cbs->pick_move_panel != NULL) {
        u32 picker = 0x080C4B94u;
        if ((st & 0x0000A000u) == 0u) {
            u32 r = (cbs->rng != NULL) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 0u;
            u8 w = kBassRakePicker[r];
            picker = (w == 0u) ? 0x080C4B40u : ((w == 4u) ? 0x080C4B5Cu : 0x080C4B88u);
        }
        ok = cbs->pick_move_panel(cbs->ctx, picker, actorAddr, &col, &row);
    }
    if (ok != 0u && col >= 1u && col <= 6u && row >= 1u && row <= 3u) {
        u32 idx = (u32)(row - 1u) * 6u + (u32)(col - 1u);
        u32 dmg = 0x00140000u + kBassRakeDmg[bass_tier(ewram, actorAddr)];
        ew_w8(ewram, actorAddr + 0x60u + idx, 0x20u);
        if (cbs != NULL && cbs->spawn_obj != NULL) {
            cbs->spawn_obj(cbs->ctx, 0x080DB7B4u, actorAddr, col, row, 0u, dmg, 0u);
            cbs->spawn_obj(cbs->ctx, 0x080CB0D0u, actorAddr, col, row, 0u, 0u, 0u);
        }
    }
}

/* RS 0x080C5042 (0x080C5064..0x080C510C), BM +0x0C: Bass_State9_BusterRake */
void RomGbaBassState9BusterRake(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBassCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            if (ew_r8(ewram, actorAddr + 4u) == 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 3u);
                ew_w16(ewram, actorAddr + 0x20u, 0x14u);
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
                return;
            }
            ew_w16(ewram, actorAddr + 0x20u, 8u);
        }
        {
            u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 3u);
                ew_w16(ewram, actorAddr + 0x20u, 0x14u);
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
            }
        }
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 i;
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, actorAddr + 0x22u, kBassRakeShots[bass_tier(ewram, actorAddr)]);
            for (i = 0u; i < 18u; i++) {
                ew_w8(ewram, actorAddr + 0x60u + i, 0u);
            }
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            }
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t;
        RomGbaBassRakeCooldownTick(ewram, actorAddr);
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            u16 rem;
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            RomGbaBassFireBusterRakeShot(ewram, actorAddr, cbs);
            rem = (u16)(ew_r16(ewram, actorAddr + 0x22u) - 1u);
            ew_w16(ewram, actorAddr + 0x22u, rem);
            if (rem == 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 5u);
                ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
                ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
                return;
            }
            ew_w16(ewram, actorAddr + 0x20u, kBassRakeDelay[bass_tier(ewram, actorAddr)]);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 0u);
        }
    } else if (sub == 0x0Cu) {
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x10u) != 0u) {
            u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                           ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((anim & 0x80u) != 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 0u);
            }
        }
        t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C4CA4, BM 0x080C4CB0: Bass_FireDarknessOverload */
void RomGbaBassFireDarknessOverload(const u8 *ewram, u32 actorAddr, u32 waveIdx,
                                    const struct RomGbaNaviBassCbs *cbs) {
    u32 st = (cbs != NULL && cbs->get_status != NULL)
                 ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    u32 r4 = (((st & 0x0000A000u) == 0u) ? 1u : 0u);
    u32 r6 = ((waveIdx << 1) - 1u) & 0xFFu;
    u32 dmg = 0x00140000u + kBassOverloadDmg[bass_tier(ewram, actorAddr)];
    r4 = (((r4 << 8) + r6) << 8) + ((ew_r8(ewram, actorAddr + 4u) != 0u) ? 1u : 0u);
    if (cbs != NULL && cbs->spawn_obj != NULL) {
        cbs->spawn_obj(cbs->ctx, 0x080DBA2Cu, actorAddr,
                       ew_r8(ewram, actorAddr + 0x12u),
                       ew_r8(ewram, actorAddr + 0x13u), r4, dmg, 0u);
    }
}

/* RS 0x080C5134 (0x080C5154 / 0x080C51AE / 0x080C510C), BM +0x0C */
void RomGbaBassState10DarknessOverload(u8 *ewram, u32 actorAddr,
                                       const struct RomGbaNaviBassCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            ew_w8(ewram, actorAddr + 0x10u, 9u);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        }
        if (ew_r8(ewram, actorAddr + 0x10u) != 0x0Au) {
            u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                           ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((anim & 0x80u) != 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 0x0Au);
                if (cbs != NULL && cbs->play_sfx != NULL) {
                    cbs->play_sfx(cbs->ctx, 0x0105u);
                }
                if (cbs != NULL && cbs->spawn_obj != NULL) {
                    cbs->spawn_obj(cbs->ctx, 0x080CD6E0u, actorAddr, 0x201Eu, actorAddr + 0x4Cu, 0u, 0u, 0u);
                }
            }
        }
        t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080CD708u, actorAddr, ew_r32(ewram, actorAddr + 0x4Cu), 0u, 0u, 0u, 0u);
            }
            ew_w8(ewram, actorAddr + 0x10u, 0x0Bu);
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        }
    } else if (sub == 4u) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x10u) != 0x0Cu) {
            u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                           ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((anim & 0x80u) != 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 0x0Cu);
            }
        }
        if (cur == 0x2Du) {
            RomGbaBassFireDarknessOverload(ewram, actorAddr, 0u, cbs);
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x10u);
            }
        } else if (cur == 0x0Fu) {
            RomGbaBassFireDarknessOverload(ewram, actorAddr, 1u, cbs);
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x10u);
            }
        }
        t = (s16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Du);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        /* Shared tail sub_080C510C */
        ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        RomGbaBassState9BusterRake(ewram, actorAddr, cbs);
        if (ew_r8(ewram, actorAddr + 9u) == 0x0Au) {
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    }
}

/* RS 0x080C4CF8, BM 0x080C4D04: Bass_SpawnDarkArmSlash */
void RomGbaBassSpawnDarkArmSlash(const u8 *ewram, u32 actorAddr, u32 sideIdx, u32 wide,
                                 const struct RomGbaNaviBassCbs *cbs) {
    s32 dir = (s32)kBassBladeDir[sideIdx & 1u];
    u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
    u8 row = ew_r8(ewram, actorAddr + 0x13u);
    u32 dmg = 0x001E0000u + kBassBladeDmg[bass_tier(ewram, actorAddr)];
    if (cbs != NULL && cbs->spawn_fx != NULL) {
        cbs->spawn_fx(cbs->ctx, actorAddr, kBassBladeFx[wide & 1u]);
    }
    if (cbs != NULL && cbs->spawn_obj != NULL) {
        cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr, col, row,
                       kBassBladeHitbox[wide & 1u], dmg, 3u);
    }
    if (cbs != NULL && cbs->play_sfx != NULL) {
        cbs->play_sfx(cbs->ctx, 0x91u);
    }
}

/* RS 0x080C51FC (0x080C5228..0x080C540E), BM +0x0C: Bass_State11_VanishingWorld */
void RomGbaBassState11VanishingWorld(u8 *ewram, u32 actorAddr,
                                     const struct RomGbaNaviBassCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    u32 ai = actorAddr + 0x80u;
    if (sub == 0u) {
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            u32 canMove = (cbs != NULL && cbs->can_move != NULL)
                              ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
            u32 st = (cbs != NULL && cbs->get_status != NULL)
                         ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            if (canMove == 0u) return;
            if ((st & 0x0000A000u) != 0u) {
                ew_w16(ewram, actorAddr + 0x20u, 0x14u);
                ew_w8(ewram, actorAddr + 9u, 7u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                return;
            }
            ew_w8(ewram, ai + 8u, 0u);
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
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
            }
            ew_w8(ewram, ai + 4u, 3u);
            ew_w8(ewram, ai + 5u, 2u);
            if (cbs != NULL && cbs->spawn_obj != NULL) {
                cbs->spawn_obj(cbs->ctx, 0x080DBC76u, actorAddr, 3u, 2u, actorAddr + 0x60u, 0u, 0u);
            }
            ew_w8(ewram, actorAddr + 0x10u, 9u);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        }
        t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            if (cbs != NULL && cbs->clear_status_bits != NULL) {
                cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            }
            RomGbaBassDashStart(ewram, actorAddr, cbs);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        }
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, ai + 4u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, ai + 5u));
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u8 step = ew_r8(ewram, actorAddr + 0x0Bu);
        if (step == 0u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
        } else if (step == 1u) {
            u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 0x0Bu);
                if (cbs != NULL && cbs->set_counter_window != NULL) {
                    cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
                }
                if (ew_r8(ewram, actorAddr + 4u) == 1u && cbs != NULL && cbs->barrier_set != NULL) {
                    cbs->barrier_set(cbs->ctx, actorAddr, 0u);
                }
                ew_w8(ewram, actorAddr + 0x0Bu, 2u);
            }
        } else if (step == 2u) {
            u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                           ? cbs->anim_status(cbs->ctx, actorAddr) : 0x80u;
            ew_w32(ewram, actorAddr + 0x74u, 4u);
            if ((anim & 0x80u) != 0u) {
                u32 dmg = 0x00320000u + kBassEarthDmg[bass_tier(ewram, actorAddr)];
                ew_w8(ewram, actorAddr + 0x10u, 0x0Cu);
                if (cbs != NULL && cbs->play_sfx != NULL) {
                    cbs->play_sfx(cbs->ctx, 0xFCu);
                }
                if (cbs != NULL && cbs->spawn_obj != NULL) {
                    cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr, 2u, 2u, 0x1705FF11u, dmg, 3u);
                }
                RomGbaBassCrackPlayerCols(cbs);
                ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
                ew_w8(ewram, actorAddr + 0x0Bu, 3u);
            }
        } else if (step == 3u) {
            u16 t;
            ew_w32(ewram, actorAddr + 0x74u, 4u);
            t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 0x0Du);
                ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
            }
        }
    } else if (sub == 0x0Cu) {
        u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                       ? cbs->anim_status(cbs->ctx, actorAddr) : 0x80u;
        if ((anim & 0x80u) != 0u) {
            ew_w8(ewram, ai + 4u, ew_r8(ewram, actorAddr + 0x14u));
            ew_w8(ewram, ai + 5u, ew_r8(ewram, actorAddr + 0x15u));
            RomGbaBassDashStart(ewram, actorAddr, cbs);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080C5656 (0x080C569C..0x080C58CC), BM +0x0C: Bass_State12_DarkArmBlade */
void RomGbaBassState12DarkArmBlade(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBassCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    u32 ai = actorAddr + 0x80u;
    if (sub == 0u) {
        u32 canMove = (cbs != NULL && cbs->can_move != NULL)
                          ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (canMove == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x12u));
        ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x13u));
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        RomGbaBassDashStart(ewram, actorAddr, cbs);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u || sub == 0x10u || sub == 0x1Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            RomGbaBassSyncFlips(ewram, actorAddr, cbs);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, (u16)(sub + 4u));
        }
    } else if (sub == 8u || sub == 0x14u || sub == 0x20u) {
        /* sub_080C5748: pre-slash pause & blade windup */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 6u);
            if (cbs != NULL && cbs->set_counter_window != NULL) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x10u);
            }
            ew_w16(ewram, actorAddr + 0x20u, 4u);
            ew_w16(ewram, actorAddr + 0x0Au, (u16)(sub + 4u));
        }
    } else if (sub == 0x0Cu || sub == 0x18u || sub == 0x24u) {
        /* sub_080C5776 / 080C581A / 080C587C: slash 1, 2, 3 */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        u32 anim;
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 sideIdx = (sub == 0x0Cu) ? ew_r8(ewram, actorAddr + 0x16u)
                                         : (ew_r32(ewram, actorAddr + 0x78u) ^ 1u);
            u32 wide = (sub == 0x18u) ? 1u : 0u;
            RomGbaBassSpawnDarkArmSlash(ewram, actorAddr, sideIdx, wide, cbs);
        }
        anim = (cbs != NULL && cbs->anim_status != NULL)
                   ? cbs->anim_status(cbs->ctx, actorAddr) : 0x80u;
        if ((anim & 0x80u) != 0u) {
            if (sub == 0x24u || (sub == 0x0Cu && ew_r8(ewram, ai + 0x0Bu) == 1u)) {
                ew_w16(ewram, actorAddr + 0x0Au, 0x28u);
            } else {
                ew_w16(ewram, actorAddr + 0x0Au, (u16)(sub + 4u));
                RomGbaBassDashStart(ewram, actorAddr, cbs);
            }
        }
    } else if (sub == 0x28u) {
        /* sub_080C58A2: return home */
        u32 anim = (cbs != NULL && cbs->anim_status != NULL)
                       ? cbs->anim_status(cbs->ctx, actorAddr) : 0x80u;
        if ((anim & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 5u, 0u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x2Cu);
            RomGbaBassDashStart(ewram, actorAddr, cbs);
        }
    } else if (sub == 0x2Cu) {
        /* sub_080C58CC: finish return */
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w32(ewram, actorAddr + 0x78u, 0u);
            RomGbaBassSyncFlips(ewram, actorAddr, cbs);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}
