/*
 * ROM-traced C99 for Generic / Tournament Navis (cprep33i):
 *   - HealNavi (1): T1=0x35, IDs 0xC4..0xC7, RS 0x080C3FB4..0x080C4693 (BM +0x0C)
 *   - NormalNavi:   T1=0x05, IDs 0xC8..0xCB, RS 0x080B4FDC..0x080B5C7F (BM +0x0C)
 *   - HealNavi (2): T1=0x1C, IDs 0xCC..0xCF, RS 0x080BB62C..0x080BC0E3 (BM +0x0C)
 *
 * All memory accesses use EWRAM helpers from core_ewram_rom.h.
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

#define BM_OFF(rs, is_bm) ((rs) + ((is_bm) ? 0x0Cu : 0u))

static u8 gnavi_tier(const u8 *ewram, u32 actorAddr) {
    u8 t = ew_r8(ewram, actorAddr + 4u);
    return (t < 4u) ? t : 3u;
}

/* =========================================================================
 * HealNavi (1) (T1=0x35, IDs 0xC4..0xC7, RS 0x080C3FB4..0x080C4693, BM +0x0C)
 * ========================================================================= */

/* dat_080C42F8: post-teleport wait frames per tier */
static const u8 kHeal1TeleWait[4] = { 40u, 30u, 25u, 20u };
/* dat_080C44A4: Sword damage (u16) per tier */
static const u16 kHeal1SwordDmg[4] = { 20u, 50u, 100u, 150u };
/* dat_080C465C: Bomb throw damage per tier */
static const u8 kHeal1BombDmg[4] = { 20u, 50u, 100u, 150u };

/* RS 0x080C3FB4, BM 0x080C3FC0: HealNavi1_TypeRoutine */
u32 RomGbaHealNavi1TypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                               const struct RomGbaNaviGenericCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = BM_OFF(0x080C3FD8u, isBlueMoon);
    if (idx == 4u) target = BM_OFF(0x080C4032u, isBlueMoon);
    else if (idx == 8u) target = 0x0801052Cu;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C3FD8, BM 0x080C3FE4: HealNavi1_Init */
void RomGbaHealNavi1Init(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                         const struct RomGbaNaviGenericCbs *cbs) {
    u8 pal = (ew_r8(ewram, actorAddr + 4u) == 3u) ? 1u : 0u;
    u32 ok = 1u;
    if (cbs && cbs->sprite_init) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 8u, 0x14u, pal);
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (ok == 0u) {
        if (cbs && cbs->delete_obj) cbs->delete_obj(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->coll_init) cbs->coll_init(cbs->ctx, actorAddr, 1u, 2u, 3u);
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaHealNavi1Update(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080C4032, BM 0x080C403E: HealNavi1_Update */
void RomGbaHealNavi1Update(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                           const struct RomGbaNaviGenericCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, BM_OFF(0x080C4048u, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C4074 (0x080C40A0..0x080C41B8), BM +0x0C: HealNavi1_Decision */
void RomGbaHealNavi1Decision(u8 *ewram, u32 actorAddr,
                             const struct RomGbaNaviGenericCbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    u8 mode = ew_r8(ewram, ai);
    if (mode == 0u) {
        if (ew_r8(ewram, ai + 9u) < 8u) {
            u32 r = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 3u) : 0u;
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            if (r == 3u) r = 0u;
            ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + r + 1u));
            ew_w8(ewram, ai, (st & (1u << 0x0Eu)) ? 8u : ((st & 0x0000A000u) ? 0x0Cu : 4u));
            ew_w16(ewram, ai + 2u, 0u);
        } else {
            ew_w8(ewram, ai + 9u, 0u);
            if (ew_r8(ewram, ai + 8u) < 2u) {
                ew_w8(ewram, ai + 8u, (u8)(ew_r8(ewram, ai + 8u) + 1u));
                ew_w8(ewram, actorAddr + 9u, 0x0Au);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            } else {
                ew_w8(ewram, ai + 8u, 0u);
                ew_w8(ewram, actorAddr + 9u, 9u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
        }
    } else if (mode == 4u || mode == 8u || mode == 0x0Cu) {
        u8 c = ew_r8(ewram, actorAddr + 0x12u);
        u8 r = ew_r8(ewram, actorAddr + 0x13u);
        if (mode != 8u && cbs && cbs->pick_move_panel) {
            u8 pc = 0u, pr = 0u;
            u32 picker = (mode == 4u) ? 0x080B552Au : 0x080B56A4u;
            if (cbs->pick_move_panel(cbs->ctx, picker, actorAddr, &pc, &pr) != 0u) {
                c = pc; r = pr;
            }
        }
        ew_w8(ewram, ai + 4u, c);
        ew_w8(ewram, ai + 5u, r);
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        RomGbaHealNavi1State8Teleport(ewram, actorAddr, cbs);
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
    } else if (mode == 0x10u) {
        if ((s16)ew_r16(ewram, actorAddr + 0x2Au) != -1 && cbs && cbs->use_held_chip) {
            cbs->use_held_chip(cbs->ctx, actorAddr, 0x080B54B4u);
        }
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w8(ewram, actorAddr + 0x0Au, 0u);
        ew_w8(ewram, actorAddr + 0x0Bu, 3u);
    }
}

/* RS 0x080C41FC, BM 0x080C4208: HealNavi1_State7_Wait */
void RomGbaHealNavi1State7Wait(u8 *ewram, u32 actorAddr) {
    s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080C4210 (0x080C4234..0x080C4300), BM +0x0C: HealNavi1_State8_Teleport */
void RomGbaHealNavi1State8Teleport(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u32 canMove = (cbs && cbs->can_move) ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (canMove == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x7Cu));
        ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x7Du));
        if (cbs && cbs->reserve_panel) {
            cbs->reserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
        }
        ew_w16(ewram, actorAddr + 0x20u, 3u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x14u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x15u));
            if (cbs && cbs->unreserve_panel) {
                cbs->unreserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u));
            }
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            u16 wait = (u16)(((st & 0x0000A000u) ? 0x28u : 0u) + kHeal1TeleWait[gnavi_tier(ewram, actorAddr)]);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u, wait);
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

/* RS 0x080C4318 (0x080C4344..0x080C44AC), BM +0x0C: HealNavi1_State9_Sword */
void RomGbaHealNavi1State9Sword(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0x10u) {
        u16 cur;
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, actorAddr + 0x20u, 0x29u);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        cur = ew_r16(ewram, actorAddr + 0x20u);
        if (cur == 0x20u && cbs && cbs->set_counter_window) {
            cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
        } else if (cur == 0x0Cu) {
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u32 dmg = 0x000A0000u + kHeal1SwordDmg[gnavi_tier(ewram, actorAddr)];
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr,
                               (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir),
                               ew_r8(ewram, actorAddr + 0x13u), 0x0705FF02u, dmg, 3u);
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x8Eu);
        }
        t = (s16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
    } else if (sub == 0x14u) {
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w8(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, actorAddr + 0x0Bu, 3u);
        }
    } else {
        RomGbaHealNavi1State8Teleport(ewram, actorAddr, cbs);
        if (sub == 0x0Cu && ew_r8(ewram, actorAddr + 9u) == 6u) {
            ew_w8(ewram, actorAddr + 9u, 9u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    }
}

/* RS 0x080C44DE (0x080C4504..0x080C4664), BM +0x0C: HealNavi1_State10_Bomb */
void RomGbaHealNavi1State10Bomb(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0x0Cu) {
        u16 cur;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x90u);
            ew_w16(ewram, actorAddr + 0x20u, 0u);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        cur = ew_r16(ewram, actorAddr + 0x20u);
        if (cur == 9u) {
            u32 dmg = 0x000A0000u + kHeal1BombDmg[gnavi_tier(ewram, actorAddr)];
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080D3A3Cu, actorAddr, 2u, dmg, 0u, 0u, 0u);
            }
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
        }
        cur++;
        ew_w16(ewram, actorAddr + 0x20u, cur);
        if (cur >= 0x15u) ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
    } else if (sub == 0x10u) {
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 5u);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w8(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, actorAddr + 0x0Bu, 3u);
        }
    } else {
        RomGbaHealNavi1State8Teleport(ewram, actorAddr, cbs);
    }
}

/* =========================================================================
 * NormalNavi (T1=0x05, IDs 0xC8..0xCB, RS 0x080B4FDC..0x080B5C7F, BM +0x0C)
 * ========================================================================= */

/* dat_080B5068: Navi byte 0x25 per tier */
static const u8 kNormNaviByte25[4] = { 10u, 5u, 8u, 2u };
/* dat_080B51E0 / dat_080B51E8: moves before attack & post-attack step decrement */
static const u8 kNormMovesNeeded[4] = { 4u, 3u, 2u, 4u };
static const u8 kNormMoveDec[4] = { 2u, 2u, 1u, 2u };
/* dat_080B585C / dat_080B5864: teleport wait & signed jitter */
static const u8 kNormTeleWait[4] = { 45u, 20u, 15u, 60u };
static const s8 kNormTeleJitter[4] = { -10, 0, 10, 15 };
/* dat_080B591C / dat_080B5924 / dat_080B592C: Buster shot kind, dmg, cooldown */
static const u8 kNormBusterKind[4] = { 2u, 3u, 4u, 1u };
static const u8 kNormBusterDmg[4] = { 20u, 60u, 100u, 10u };
static const u8 kNormBusterWait[4] = { 50u, 30u, 20u, 10u };
/* dat_080B5AE0: Sword damage (u16) per tier */
static const u16 kNormSwordDmg[4] = { 30u, 90u, 150u, 20u };
/* dat_080B5C48 / dat_080B5C50: Bomb kind & damage per tier */
static const u8 kNormBombKind[4] = { 3u, 4u, 5u, 3u };
static const u8 kNormBombDmg[4] = { 20u, 60u, 100u, 10u };

/* RS 0x080B4FDC, BM 0x080B4FE8: NormalNavi_TypeRoutine */
u32 RomGbaNormalNaviTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                                const struct RomGbaNaviGenericCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = BM_OFF(0x080B5000u, isBlueMoon);
    if (idx == 4u) target = BM_OFF(0x080B506Cu, isBlueMoon);
    else if (idx == 8u) target = 0x08010F60u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080B5000, BM 0x080B500C: NormalNavi_Init */
void RomGbaNormalNaviInit(u8 *ewram, u32 actorAddr,
                          const struct RomGbaNaviGenericCbs *cbs) {
    u32 ok = 1u;
    if (cbs && cbs->sprite_init) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 8u, 0x11u, 0u);
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (ok == 0u) {
        if (cbs && cbs->delete_obj) cbs->delete_obj(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->coll_init) cbs->coll_init(cbs->ctx, actorAddr, 1u, 2u, 3u);
    if (cbs && cbs->set_navi_byte) {
        cbs->set_navi_byte(cbs->ctx, actorAddr, 0x25u, kNormNaviByte25[gnavi_tier(ewram, actorAddr)]);
        cbs->set_navi_byte(cbs->ctx, actorAddr, 0x23u, 0x0Du);
    }
    ew_w32(ewram, actorAddr + 8u, 4u);
}

/* RS 0x080B506C, BM 0x080B5078: NormalNavi_Update */
void RomGbaNormalNaviUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                            const struct RomGbaNaviGenericCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, BM_OFF(0x080B5084u, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080B50B4 (0x080B5100..0x080B54F4), BM +0x0C: NormalNavi_Decision */
void RomGbaNormalNaviDecision(u8 *ewram, u32 actorAddr,
                              const struct RomGbaNaviGenericCbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    u8 mode = ew_r8(ewram, ai);
    if (mode == 0u) {
        u8 tier = gnavi_tier(ewram, actorAddr);
        if (ew_r8(ewram, ai + 8u) >= 3u) {
            ew_w8(ewram, ai, 0x1Cu);
            ew_w16(ewram, ai + 2u, 0u);
            ew_w8(ewram, ai + 8u, 0u);
            return;
        }
        if (ew_r8(ewram, ai + 9u) < kNormMovesNeeded[tier]) {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            ew_w8(ewram, ai, (st & (1u << 0x0Eu)) ? 8u : ((st & 0x0000A000u) ? 0x0Cu : 4u));
            ew_w16(ewram, ai + 2u, 0u);
            return;
        }
        {
            u8 pCol = 2u, pRow = 2u;
            if (cbs && cbs->enemy_player_panel) cbs->enemy_player_panel(cbs->ctx, actorAddr, &pCol, &pRow);
            if (pRow == ew_r8(ewram, actorAddr + 0x13u)) {
                ew_w8(ewram, actorAddr + 9u, 9u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            } else {
                ew_w8(ewram, actorAddr + 9u, 0x0Bu);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
            ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) - kNormMoveDec[tier]));
            ew_w8(ewram, ai + 8u, (u8)(ew_r8(ewram, ai + 8u) + 1u));
        }
    } else if (mode == 4u || mode == 8u) {
        u8 c = ew_r8(ewram, actorAddr + 0x12u);
        u8 r = ew_r8(ewram, actorAddr + 0x13u);
        ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u));
        if (mode == 4u && cbs && cbs->pick_move_panel) {
            u8 pc = 0u, pr = 0u;
            if (cbs->pick_move_panel(cbs->ctx, 0x080B552Au, actorAddr, &pc, &pr) != 0u) {
                c = pc; r = pr;
            }
        }
        ew_w8(ewram, ai + 4u, c);
        ew_w8(ewram, ai + 5u, r);
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        RomGbaNormalNaviState8Teleport(ewram, actorAddr, cbs);
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
    } else if (mode == 0x10u) {
        /* sub_080B5374: held chip +50 HP heal via 0x0800ABCA */
        if ((s16)ew_r16(ewram, actorAddr + 0x2Au) != -1) {
            if (cbs && cbs->heal_actor) cbs->heal_actor(cbs->ctx, actorAddr, 50u);
            ew_w16(ewram, actorAddr + 0x2Au, 0xFFFFu);
        }
        if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x9Au);
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else {
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080B5780, BM 0x080B578C: NormalNavi_State7_Wait */
void RomGbaNormalNaviState7Wait(u8 *ewram, u32 actorAddr) {
    s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080B5794 (0x080B57B8..0x080B5868), BM +0x0C: NormalNavi_State8_Teleport */
void RomGbaNormalNaviState8Teleport(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u32 canMove = (cbs && cbs->can_move) ? cbs->can_move(cbs->ctx, actorAddr) : 1u;
        if (canMove == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x7Cu));
        ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x7Du));
        if (cbs && cbs->reserve_panel) {
            cbs->reserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
        }
        ew_w8(ewram, actorAddr + 0x10u, 4u);
        ew_w16(ewram, actorAddr + 0x20u, 3u);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x14u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x15u));
            if (cbs && cbs->unreserve_panel) {
                cbs->unreserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u));
            }
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 r = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 3u) : 0u;
            s32 wait = (s32)kNormTeleWait[gnavi_tier(ewram, actorAddr)] + (s32)kNormTeleJitter[r];
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u, (u16)wait);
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

/* RS 0x080B5880 (0x080B589C / 0x080B5930), BM +0x0C: NormalNavi_State9_Buster */
void RomGbaNormalNaviState9Buster(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 8u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Fu);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x8Cu);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        } else {
            s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
            ew_w16(ewram, actorAddr + 0x20u, (u16)t);
            if (t < 0) {
                u8 tier = gnavi_tier(ewram, actorAddr);
                u32 dmg = 0x00140000u + kNormBusterDmg[tier];
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080CE80Eu, actorAddr,
                                   kNormBusterKind[tier], dmg, 0u, 0u, 0u);
                }
                ew_w16(ewram, actorAddr + 0x20u, kNormBusterWait[tier]);
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
            }
        }
    } else if (sub == 4u) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B5958 (0x080B5984..0x080B5AE8), BM +0x0C: NormalNavi_State10_Sword */
void RomGbaNormalNaviState10Sword(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0x10u) {
        u16 cur;
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 0x29u);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        cur = ew_r16(ewram, actorAddr + 0x20u);
        if (cur == 0x0Cu) {
            u8 tier = gnavi_tier(ewram, actorAddr);
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u32 dmg = 0x00280000u + kNormSwordDmg[tier];
            u32 hb = (tier == 1u || tier == 2u) ? 0x0705FF04u : 0x0705FF01u;
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr,
                               (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir),
                               ew_r8(ewram, actorAddr + 0x13u), hb, dmg, 3u);
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x8Eu);
        }
        t = (s16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
    } else if (sub == 0x14u) {
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else {
        RomGbaNormalNaviState8Teleport(ewram, actorAddr, cbs);
    }
}

/* RS 0x080B5B16 (0x080B5B3C..0x080B5C54), BM +0x0C: NormalNavi_State11_Bomb */
void RomGbaNormalNaviState11Bomb(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0x0Cu) {
        u16 cur;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 6u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x90u);
            ew_w16(ewram, actorAddr + 0x20u, 0u);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        cur = ew_r16(ewram, actorAddr + 0x20u);
        if (cur == 9u) {
            u8 tier = gnavi_tier(ewram, actorAddr);
            u32 dmg = 0x00140000u + kNormBombDmg[tier];
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080CE2B8u, actorAddr, kNormBombKind[tier], dmg, 0u, 0u, 0u);
            }
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
        }
        cur++;
        ew_w16(ewram, actorAddr + 0x20u, cur);
        if (cur >= 0x15u) ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
    } else if (sub == 0x10u) {
        s16 t;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 5u);
            ew_w8(ewram, actorAddr + 0x0Bu, 4u);
        }
        t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else {
        RomGbaNormalNaviState8Teleport(ewram, actorAddr, cbs);
    }
}

/* =========================================================================
 * HealNavi (2) (T1=0x1C, IDs 0xCC..0xCF, RS 0x080BB62C..0x080BC0E3, BM +0x0C)
 * ========================================================================= */

/* dat_080BB6C4: Navi byte 0x25 per tier */
static const u8 kHeal2Byte25[4] = { 3u, 6u, 9u, 10u };
/* dat_080BBAD0: State 7 taunt/wait frames per tier */
static const u8 kHeal2Wait7[4] = { 35u, 50u, 50u, 45u };
/* dat_080BBBCC / dat_080BBBD4: teleport wait & signed jitter */
static const u8 kHeal2TeleWait[4] = { 40u, 30u, 25u, 20u };
static const s8 kHeal2TeleJitter[4] = { -10, 0, 10, 15 };
/* dat_080BBD80: WideSword damage (u16) per tier */
static const u16 kHeal2SwordDmg[4] = { 20u, 60u, 100u, 150u };
/* dat_080BBF40: Bomb throw damage per tier */
static const u8 kHeal2BombDmg[4] = { 20u, 60u, 100u, 150u };
/* dat_080BC064: Virus summon table (4 tiers x 3 enemy IDs) */
static const u8 kHeal2Summons[12] = {
    0x07u, 0x13u, 0x25u,
    0x07u, 0x13u, 0x25u,
    0x08u, 0x14u, 0x26u,
    0x09u, 0x15u, 0x27u
};

/* RS 0x080BB62C, BM 0x080BB638: HealNavi2_TypeRoutine */
u32 RomGbaHealNavi2TypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                               const struct RomGbaNaviGenericCbs *cbs) {
    u8 idx = ew_r8(ewram, actorAddr + 8u);
    u32 target = BM_OFF(0x080BB650u, isBlueMoon);
    if (idx == 4u) target = BM_OFF(0x080BB6C8u, isBlueMoon);
    else if (idx == 8u) target = 0x08010F60u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BB650, BM 0x080BB65C: HealNavi2_Init */
void RomGbaHealNavi2Init(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                         const struct RomGbaNaviGenericCbs *cbs) {
    u8 pal = (ew_r8(ewram, actorAddr + 4u) == 3u) ? 1u : 0u;
    u32 ok = 1u;
    if (cbs && cbs->sprite_init) {
        ok = cbs->sprite_init(cbs->ctx, actorAddr, 0x80u, 8u, 0x14u, pal);
    }
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    ew_w8(ewram, actorAddr + 0x11u, 0u);
    if (ok == 0u) {
        if (cbs && cbs->delete_obj) cbs->delete_obj(cbs->ctx, actorAddr);
        return;
    }
    if (cbs && cbs->coll_init) cbs->coll_init(cbs->ctx, actorAddr, 1u, 2u, 3u);
    if (cbs && cbs->set_navi_byte) {
        cbs->set_navi_byte(cbs->ctx, actorAddr, 0x25u, kHeal2Byte25[gnavi_tier(ewram, actorAddr)]);
        cbs->set_navi_byte(cbs->ctx, actorAddr, 0x23u, 0x0Eu);
    }
    ew_w32(ewram, actorAddr + 8u, 4u);
    RomGbaHealNavi2Update(ewram, actorAddr, isBlueMoon, cbs);
}

/* RS 0x080BB6C8, BM 0x080BB6D4: HealNavi2_Update */
void RomGbaHealNavi2Update(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                           const struct RomGbaNaviGenericCbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, BM_OFF(0x080BB6E0u, isBlueMoon));
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080BB710, BM 0x080BB71C: HealNavi2_State2_Delete */
void RomGbaHealNavi2State2Delete(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviGenericCbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        u32 c0 = ew_r32(ewram, actorAddr + 0x60u);
        u32 c1 = ew_r32(ewram, actorAddr + 0x64u);
        if (c0 >= 0x02000000u && c0 + 0x26u <= 0x02040000u) ew_w16(ewram, c0 + 0x24u, 0u);
        if (c1 >= 0x02000000u && c1 + 0x26u <= 0x02040000u) ew_w16(ewram, c1 + 0x24u, 0u);
    }
    if (cbs && cbs->generic_state) cbs->generic_state(cbs->ctx, 0x08010D4Cu, actorAddr);
}

/* RS 0x080BB730 (0x080BB76C..0x080BB884), BM +0x0C: HealNavi2_Decision */
void RomGbaHealNavi2Decision(u8 *ewram, u32 actorAddr,
                             const struct RomGbaNaviGenericCbs *cbs) {
    u32 ai = actorAddr + 0x78u;
    u8 mode = ew_r8(ewram, ai);
    if (mode == 0u) {
        if (ew_r8(ewram, ai + 9u) < 5u) {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            ew_w8(ewram, ai + 9u, (u8)(ew_r8(ewram, ai + 9u) + 1u));
            ew_w8(ewram, ai, (st & (1u << 0x0Eu)) ? 8u : ((st & 0x0000A000u) ? 0x0Cu : 4u));
            ew_w16(ewram, ai + 2u, 0u);
        } else {
            u8 cnt = ew_r8(ewram, ai + 8u);
            ew_w8(ewram, ai + 9u, 0u);
            if (cnt < 2u) {
                cnt++;
                ew_w8(ewram, ai + 8u, cnt);
                ew_w8(ewram, actorAddr + 9u, (cnt == 1u) ? 9u : 0x0Au);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            } else {
                ew_w8(ewram, ai + 8u, 0u);
                ew_w8(ewram, actorAddr + 9u, 0x0Bu);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
        }
    } else if (mode == 4u || mode == 8u || mode == 0x0Cu) {
        u8 c = ew_r8(ewram, actorAddr + 0x12u);
        u8 r = ew_r8(ewram, actorAddr + 0x13u);
        if (mode != 8u && cbs && cbs->pick_move_panel) {
            u8 pc = 0u, pr = 0u;
            u32 picker = (mode == 4u) ? 0x080BB8A0u : 0x080B56A4u;
            if (cbs->pick_move_panel(cbs->ctx, picker, actorAddr, &pc, &pr) != 0u) {
                c = pc; r = pr;
            }
        }
        ew_w8(ewram, ai + 4u, c);
        ew_w8(ewram, ai + 5u, r);
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        RomGbaHealNavi2State8Teleport(ewram, actorAddr, cbs);
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
    } else if (mode == 0x10u) {
        if ((s16)ew_r16(ewram, actorAddr + 0x2Au) != -1 && cbs && cbs->use_held_chip) {
            cbs->use_held_chip(cbs->ctx, actorAddr, 0x080B54B4u);
        }
        ew_w8(ewram, ai, 0u);
        ew_w16(ewram, ai + 2u, 0u);
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w8(ewram, actorAddr + 0x0Au, 0u);
        ew_w8(ewram, actorAddr + 0x0Bu, 3u);
    }
}

/* RS 0x080BBA70, BM 0x080BBA7C: HealNavi2_State7_Wait */
void RomGbaHealNavi2State7Wait(u8 *ewram, u32 actorAddr) {
    s16 t;
    if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        ew_w16(ewram, actorAddr + 0x20u, kHeal2Wait7[gnavi_tier(ewram, actorAddr)]);
        if (ew_r32(ewram, actorAddr + 0x68u) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 7u);
        }
    }
    t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BBAD4 (0x080BBAF8..0x080BBBDC), BM +0x0C: HealNavi2_State8_Teleport */
void RomGbaHealNavi2State8Teleport(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 r = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 3u) : 0u;
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            s32 wait = (s32)kHeal2TeleWait[gnavi_tier(ewram, actorAddr)] +
                       ((st & 0x0000A000u) ? 0x28 : 0) + (s32)kHeal2TeleJitter[r];
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u, (u16)wait);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else {
        RomGbaHealNavi1State8Teleport(ewram, actorAddr, cbs);
    }
}

/* RS 0x080BBBF4 / 0x080BBDBA, BM +0x0C: HealNavi2_State9_Sword / State10_Bomb */
void RomGbaHealNavi2State9Sword(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0x10u && ew_r16(ewram, actorAddr + 0x20u) == 0x0Cu) {
        s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
        u32 dmg = 0x001E0000u + kHeal2SwordDmg[gnavi_tier(ewram, actorAddr)];
        if (cbs && cbs->spawn_obj) {
            cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr,
                           (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir),
                           ew_r8(ewram, actorAddr + 0x13u), 0x0705FF06u, dmg, 3u);
        }
        if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x8Eu);
        ew_w16(ewram, actorAddr + 0x20u, 0x0Bu);
        return;
    }
    RomGbaHealNavi1State9Sword(ewram, actorAddr, cbs);
}

void RomGbaHealNavi2State10Bomb(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0x0Cu && ew_r16(ewram, actorAddr + 0x20u) == 9u) {
        u32 dmg = 0x001E0000u + kHeal2BombDmg[gnavi_tier(ewram, actorAddr)];
        if (cbs && cbs->spawn_obj) {
            cbs->spawn_obj(cbs->ctx, 0x080D3A3Cu, actorAddr, 0u, dmg, 0u, 0u, 0u);
        }
        ew_w32(ewram, actorAddr + 0x4Cu, 0u);
        ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
        return;
    }
    RomGbaHealNavi1State10Bomb(ewram, actorAddr, cbs);
}

/* RS 0x080BBF76 (0x080BBF94..0x080BC070), BM +0x0C: HealNavi2_State11_Summon */
void RomGbaHealNavi2State11Summon(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviGenericCbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 6u);
        if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
        ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            u8 tier = gnavi_tier(ewram, actorAddr);
            u32 maxComp = (tier == 0u) ? 1u : 2u;
            if (ew_r32(ewram, actorAddr + 0x68u) < maxComp) {
                u32 idx = ew_r32(ewram, actorAddr + 0x6Cu) % 3u;
                u8 eid = kHeal2Summons[tier * 3u + idx];
                u32 slotOff = (ew_r32(ewram, actorAddr + 0x60u) == 0u) ? 0x60u : 0x64u;
                ew_w32(ewram, actorAddr + 0x6Cu, (idx + 1u) % 3u);
                if (cbs && cbs->spawn_obj) {
                    u32 child = cbs->spawn_obj(cbs->ctx, 0x080BC070u, actorAddr, eid,
                                               (slotOff == 0x60u) ? 0u : 1u, 0u, 0u, 0u);
                    ew_w32(ewram, actorAddr + slotOff, child);
                }
                ew_w32(ewram, actorAddr + 0x68u, ew_r32(ewram, actorAddr + 0x68u) + 1u);
            }
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        s16 t = (s16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}
