/*
 * core_navi_boss3_rom.c — ROM-traced C for non-Soul Navi Bosses (cprep33d):
 *   - TopMan   (RS 0x080B68B0..0x080B739C, BM = RS + 0x0C)
 *   - SparkMan (RS 0x080B7734..0x080B7D94, BM = RS + 0x0C)
 *
 * Self-contained inline code_07 Navi bosses (no shared code_09 execs).
 * EWRAM-only via core_ewram_rom.h; freestanding C99 (no <string.h>).
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

static u8 b3_rom_u8(const u8 *rom, u32 romSize, u32 romAddr, u32 idx,
                    const u8 *fallback, u32 fbLen) {
    u32 off = (romAddr - 0x08000000u) + idx;
    if (rom && off < romSize) return rom[off];
    return (idx < fbLen) ? fallback[idx] : 0u;
}

static u16 b3_rom_u16(const u8 *rom, u32 romSize, u32 romAddr, u32 idx,
                      const u16 *fallback, u32 fbLen) {
    u32 off = (romAddr - 0x08000000u) + (idx << 1);
    if (rom && off + 1u < romSize) {
        return (u16)rom[off] | ((u16)rom[off + 1u] << 8);
    }
    return (idx < fbLen) ? fallback[idx] : 0u;
}

/* ============================================================================
 * TopMan (RS 0x080B68B0..0x080B739C, BM = RS + 0x0C)
 * ============================================================================ */

/* RS 0x080B68B0 / BM 0x080B68BC — BN4_TOPMAN type routine. */
u32 RomGbaTopManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u32 kJump[3] = { 0x080B68D4u, 0x080B6934u, 0x08010F60u };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080B6934 / BM 0x080B6940 — TopMan_Update. */
void RomGbaTopManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080B694Cu);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080B697C / BM 0x080B6988 — TopMan_State3Flinch. */
void RomGbaTopManState3Flinch(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u && cbs && cbs->coll_region_set) {
        cbs->coll_region_set(cbs->ctx, actorAddr, 1u, 2u, 3u);
    }
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x08010E88u, actorAddr);
}

/* RS 0x080B69BC / BM 0x080B69C8 — BN4_TOPMAN_DAMAGE & Decision sub 0. */
void RomGbaTopManDecision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs) {
    u32 r6 = actorAddr + 0x78u;
    u8 sub = ew_r8(ewram, r6 + 0u);
    if (sub == 0u) {
        u32 coll = ew_r32(ewram, actorAddr + 0x54u);
        if (coll != 0u && ew_ok(coll, 0x20u, 2u)) {
            u16 dmg = ew_r16(ewram, actorAddr + 0x2Cu);
            if (dmg != ew_r16(ewram, coll + 0x1Eu)) {
                ew_w16(ewram, coll + 0x1Eu, dmg);
                ew_w8(ewram, coll + 5u, (u8)ew_r16(ewram, actorAddr + 0x2Eu));
            }
        }
        if (ew_r8(ewram, r6 + 9u) < 5u) {
            u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 15u;
            if (rng < 4u) {
                ew_w8(ewram, actorAddr + 9u, 9u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
            } else {
                u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
                u8 nextSub = ((st & 0x4000u) != 0u) ? 8u : (((st & 0x0000A000u) != 0u) ? 0x0Cu : 4u);
                ew_w8(ewram, r6 + 0u, nextSub);
                ew_w16(ewram, r6 + 2u, 0u);
            }
        } else {
            if (ew_r8(ewram, r6 + 8u) == 0u && (s32)ew_r32(ewram, actorAddr + 0x60u) <= 1) {
                ew_w8(ewram, actorAddr + 9u, 0x0Au);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                ew_w8(ewram, r6 + 8u, 1u);
            } else {
                u16 hp = ew_r16(ewram, actorAddr + 0x24u);
                u16 maxHp = ew_r16(ewram, actorAddr + 0x26u);
                ew_w8(ewram, actorAddr + 9u, (hp <= (u16)(maxHp >> 1)) ? 9u : 0x0Bu);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                ew_w8(ewram, r6 + 9u, 0u);
                ew_w8(ewram, r6 + 8u, 0u);
            }
        }
    } else if (sub == 4u || sub == 8u || sub == 0x0Cu) {
        u8 col = ew_r8(ewram, actorAddr + 0x12u);
        u8 row = ew_r8(ewram, actorAddr + 0x13u);
        if (sub == 4u || sub == 8u) {
            ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
        } else {
            u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 3u) : 1u;
            if (rng != 0u) ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
        }
        if (sub != 8u && cbs && cbs->pick_move_panel) {
            u8 nc = 0u, nr = 0u;
            if (cbs->pick_move_panel(cbs->ctx, 0x080B552Au, actorAddr, &nc, &nr) != 0u) {
                col = nc; row = nr;
            }
        }
        ew_w8(ewram, r6 + 4u, col);
        ew_w8(ewram, r6 + 5u, row);
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
        RomGbaTopManState8Teleport(ewram, actorAddr, NULL, 0u, cbs);
        ew_w8(ewram, r6 + 0u, 0u);
        ew_w16(ewram, r6 + 2u, 0u);
    }
}

/* RS 0x080B6BA4 / BM 0x080B6BB0 — TopMan_SetSpinVelocity. */
void RomGbaTopManSetSpinVelocity(u8 *ewram, u32 actorAddr, u32 mode, u32 speedRow,
                                  const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u32 kStraight[4] = { 0x00028000u, 0x00030000u, 0x00038000u, 0x00040000u };
    static const u8 kDiagFrames[8] = { 0x13u, 0x10u, 0x0Du, 0x0Au, 0x1Eu, 0x1Au, 0x16u, 0x12u };
    u8 tier = ew_r8(ewram, actorAddr + 4u);
    s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
    if (mode == 0u) {
        u32 spd = (tier < 4u) ? kStraight[tier] : 0x00040000u;
        ew_w32(ewram, actorAddr + 0x40u, (u32)(dir * (s32)spd));
        ew_w32(ewram, actorAddr + 0x44u, 0u);
    } else {
        u32 idx = (speedRow << 2) + tier;
        u32 f = (idx < 8u) ? kDiagFrames[idx] : 10u;
        u32 vx = (0x00280000u + (f << 15) + (f << 14)) / f;
        s32 vy = (s32)((0x00180000u + (f << 15)) / f);
        ew_w8(ewram, actorAddr + 5u, (u8)f);
        ew_w8(ewram, actorAddr + 7u, (u8)f);
        ew_w8(ewram, actorAddr + 6u, (u8)(f >> 1));
        ew_w32(ewram, actorAddr + 0x40u, (u32)(dir * (s32)vx));
        if (mode == 1u) vy = -vy;
        ew_w32(ewram, actorAddr + 0x44u, (u32)vy);
    }
}

/* RS 0x080B6C2C / BM 0x080B6C38 — TopMan_BounceBounds (leaf-like). */
void RomGbaTopManBounceBounds(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs) {
    s32 vy = (s32)ew_r32(ewram, actorAddr + 0x44u);
    s32 vx = (s32)ew_r32(ewram, actorAddr + 0x40u);
    if (vy != 0) {
        s32 y = (s32)ew_r32(ewram, actorAddr + 0x38u);
        if ((vy > 0 && y >= 0x00340000) || (vy < 0 && y <= 0x00040000)) {
            ew_w32(ewram, actorAddr + 0x44u, (u32)(-vy));
        }
    }
    if (vx < 0 && (s32)ew_r32(ewram, actorAddr + 0x34u) <= (s32)0xFF9C0000u) {
        ew_w32(ewram, actorAddr + 0x40u, (u32)(-vx));
        if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
    }
}

/* RS 0x080B6C7C / BM 0x080B6C88 — TopMan_CheckPastRightEdge (pure leaf). */
u32 RomGbaTopManCheckPastRightEdge(const u8 *ewram, u32 actorAddr) {
    return ((s32)ew_r32(ewram, actorAddr + 0x34u) >= 0x008C0000) ? 1u : 0u;
}

/* RS 0x080B6D32 / BM 0x080B6D3E — TopMan_State7Wait (pure leaf). */
void RomGbaTopManState7Wait(u8 *ewram, u32 actorAddr) {
    s32 t = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080B6D46 / BM 0x080B6D52 — TopMan_State8Teleport. */
void RomGbaTopManState8Teleport(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u8 kWait[12] = {
        0x50u, 0x41u, 0x32u, 0x28u,
        0x3Cu, 0x28u, 0x1Eu, 0x1Eu,
        0x28u, 0x19u, 0x14u, 0x14u
    };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u32 r6 = actorAddr + 0x78u;
            u8 c = ew_r8(ewram, r6 + 4u), r = ew_r8(ewram, r6 + 5u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs->spawn_fx) cbs->spawn_fx(cbs->ctx, actorAddr, 0x14u);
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
            u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
            if (cbs && cbs->spawn_fx) cbs->spawn_fx(cbs->ctx, actorAddr, 0x13u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u32 row = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) % 3u) : 0u;
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            ew_w16(ewram, actorAddr + 0x20u,
                   b3_rom_u8(rom, romSize, 0x080B6E30u, row * 4u + tier, kWait, 12u));
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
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

/* RS 0x080B6E50 / BM 0x080B6E5C — TopMan_State9SpinDash. */
void RomGbaTopManState9SpinDash(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u8 kStraightProb[4] = { 0x10u, 0x08u, 0x04u, 0x04u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        if ((st & 0x4000u) != 0u) {
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w16(ewram, actorAddr + 0x0Au, (ew_r8(ewram, actorAddr + 9u) == 0x0Bu) ? 0x24u : 0x1Cu);
        } else {
            u8 c = ew_r8(ewram, actorAddr + 0x12u), r = ew_r8(ewram, actorAddr + 0x13u);
            if (cbs && cbs->pick_move_panel) {
                u32 fn = ((st & 0x0000A000u) != 0u) ? 0x080B56A4u : 0x080B6AD0u;
                cbs->pick_move_panel(cbs->ctx, fn, actorAddr, &c, &r);
            }
            ew_w8(ewram, actorAddr + 0x7Cu, c);
            ew_w8(ewram, actorAddr + 0x7Du, r);
            RomGbaTopManState8Teleport(ewram, actorAddr, rom, romSize, cbs);
        }
    } else if (sub == 4u) {
        RomGbaTopManState8Teleport(ewram, actorAddr, rom, romSize, cbs);
        if (ew_r16(ewram, actorAddr + 0x0Au) == 8u) {
            ew_w16(ewram, actorAddr + 0x20u, 6u);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
        }
    } else if (sub == 8u) {
        u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
        if ((af & 0x80u) != 0u) {
            u16 t = ew_r16(ewram, actorAddr + 0x20u);
            if (t == 6u && cbs && cbs->set_counter_window) {
                cbs->set_counter_window(cbs->ctx, actorAddr, (ew_r8(ewram, actorAddr + 9u) == 9u) ? 0x14u : 0x0Au);
            }
            t = (u16)(t - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 5u);
                ew_w16(ewram, actorAddr + 0x20u, 4u);
                ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
            }
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        u32 af;
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u && cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xACu);
        af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
        if ((af & 0x80u) != 0u) {
            u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 0u;
            u8 thresh = b3_rom_u8(rom, romSize, 0x080B6F88u, ew_r8(ewram, actorAddr + 4u), kStraightProb, 4u);
            u32 mode = (rng < thresh) ? 0u : ((rng & 1u) + 1u);
            ew_w8(ewram, actorAddr + 0x10u, 6u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u);
            if (cbs && cbs->coll_region_set) cbs->coll_region_set(cbs->ctx, actorAddr, 0x35u, 2u, 3u);
            RomGbaTopManSetSpinVelocity(ewram, actorAddr, mode, 0u, cbs);
            if (cbs && cbs->reserve_panel) {
                cbs->reserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u));
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xB5u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
        RomGbaTopManBounceBounds(ewram, actorAddr, cbs);
        if (ew_r32(ewram, actorAddr + 0x44u) != 0u && RomGbaTopManCheckPastRightEdge(ewram, actorAddr) != 0u) {
            ew_w16(ewram, actorAddr + 0x3Au, 0xF0u);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 1u);
            if (cbs && cbs->hide_collision) cbs->hide_collision(cbs->ctx, actorAddr);
            if (cbs && cbs->spawn_fx) cbs->spawn_fx(cbs->ctx, actorAddr, 0x14u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
        }
    } else if (sub == 0x14u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            if (cbs && cbs->show_collision) cbs->show_collision(cbs->ctx, actorAddr, 1u);
            ew_w16(ewram, actorAddr + 0x0Au, (ew_r8(ewram, actorAddr + 9u) == 0x0Bu) ? 0x20u : 0x18u);
        }
    } else if (sub == 0x18u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u, (ew_r8(ewram, actorAddr + 9u) == 0x0Bu) ? 0x28u : 0x1Eu);
            ew_w16(ewram, actorAddr + 0x0Au, (u16)(ew_r16(ewram, actorAddr + 0x0Au) + 4u));
        }
    } else if (sub == 0x1Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, actorAddr + 9u, 6u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B707A / BM 0x080B7086 — TopMan_State10MiniTops. */
void RomGbaTopManState10MiniTops(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs) {
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        u8 c = 0u, r = 0u;
        if ((st & 0x4000u) == 0u && cbs && cbs->pick_move_panel &&
            cbs->pick_move_panel(cbs->ctx, 0x080B6B54u, actorAddr, &c, &r) != 0u) {
            ew_w8(ewram, actorAddr + 0x7Cu, c);
            ew_w8(ewram, actorAddr + 0x7Du, r);
            RomGbaTopManState8Teleport(ewram, actorAddr, NULL, 0u, cbs);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 4u) {
        RomGbaTopManState8Teleport(ewram, actorAddr, NULL, 0u, cbs);
        if (ew_r16(ewram, actorAddr + 0x0Au) == 8u) ew_w16(ewram, actorAddr + 0x20u, 0x14u);
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u8 tier = ew_r8(ewram, actorAddr + 4u);
        u32 maxTops = (tier == 0u) ? 2u : 3u;
        u32 k;
        if (cbs && cbs->spawn_obj) {
            for (k = 0u; k < maxTops; k++) {
                cbs->spawn_obj(cbs->ctx, 0x080D0528u, actorAddr, 4u + (k & 1u), k + 1u, 0x6000u + tier, 0u, 0u);
            }
        }
        ew_w8(ewram, actorAddr + 0x10u, 3u);
        if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
        ew_w16(ewram, actorAddr + 0x20u, 0x32u);
        ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
    } else if (sub == 0x10u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B71F8 / BM 0x080B7204 — TopMan_State11AirDropCrush. */
void RomGbaTopManState11AirDropCrush(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                     const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u16 kCrushDmg[4] = { 0x001Eu, 0x005Au, 0x0096u, 0x012Cu };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u || sub == 4u || sub == 8u) {
        RomGbaTopManState9SpinDash(ewram, actorAddr, rom, romSize, cbs);
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u && cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xACu);
        if (ew_r8(ewram, actorAddr + 0x10u) == 5u) {
            u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((af & 0x80u) == 0u) return;
            ew_w8(ewram, actorAddr + 0x10u, 6u);
            if (cbs && cbs->set_status_bits) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u);
                cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            }
            if (cbs && cbs->coll_region_set) cbs->coll_region_set(cbs->ctx, actorAddr, 0x35u, 2u, 3u);
            if (cbs && cbs->hide_collision) cbs->hide_collision(cbs->ctx, actorAddr);
            if (cbs && cbs->reserve_panel) {
                cbs->reserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u));
            }
            {
                u32 coll = ew_r32(ewram, actorAddr + 0x54u);
                if (coll != 0u && ew_ok(coll, 0x20u, 2u)) {
                    ew_w8(ewram, coll + 5u, 0x32u);
                    ew_w16(ewram, coll + 0x1Eu,
                           b3_rom_u16(rom, romSize, 0x080B72C4u, ew_r8(ewram, actorAddr + 4u), kCrushDmg, 4u));
                }
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xB6u);
            ew_w32(ewram, actorAddr + 0x48u, 0x000E0000u);
        }
        {
            s32 vz = (s32)ew_r32(ewram, actorAddr + 0x48u);
            ew_w32(ewram, actorAddr + 0x3Cu, ew_r32(ewram, actorAddr + 0x3Cu) + (u32)vz);
            vz -= 0x00009600;
            ew_w32(ewram, actorAddr + 0x48u, (u32)vz);
            if (vz < 0) {
                ew_w16(ewram, actorAddr + 0x20u, 0x46u);
                ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
            }
        }
    } else if (sub == 0x10u) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        if (cur == 0x28u && cbs && cbs->enemy_player_panel) {
            u8 pc = 0u, pr = 0u;
            cbs->enemy_player_panel(cbs->ctx, actorAddr, &pc, &pr);
            ew_w8(ewram, actorAddr + 0x12u, pc);
            ew_w8(ewram, actorAddr + 0x13u, pr);
            if (cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
        }
        cur = (u16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, cur);
        if (cur == 0u) ew_w16(ewram, actorAddr + 0x0Au, 0x14u);
    } else if (sub == 0x14u) {
        s32 vz = (s32)ew_r32(ewram, actorAddr + 0x48u) + 0x0000E400;
        s32 z = (s32)ew_r32(ewram, actorAddr + 0x3Cu) - vz;
        ew_w32(ewram, actorAddr + 0x48u, (u32)vz);
        ew_w32(ewram, actorAddr + 0x3Cu, (u32)z);
        if (z < 0) {
            ew_w32(ewram, actorAddr + 0x3Cu, 0u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xA2u);
            if (cbs && cbs->show_collision) cbs->show_collision(cbs->ctx, actorAddr, 1u);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x18u);
        }
    } else if (sub == 0x18u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 1u);
            if (cbs && cbs->spawn_fx) cbs->spawn_fx(cbs->ctx, actorAddr, 0x14u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x1Cu);
        }
    } else if (sub == 0x1Cu || sub == 0x20u || sub == 0x24u) {
        u16 mapped = (u16)(sub - 8u);
        ew_w16(ewram, actorAddr + 0x0Au, mapped);
        RomGbaTopManState9SpinDash(ewram, actorAddr, rom, romSize, cbs);
    }
}

/* ============================================================================
 * SparkMan (RS 0x080B7734..0x080B7D94, BM = RS + 0x0C)
 * ============================================================================ */

/* RS 0x080B7734 / BM 0x080B7740 — BN4_SPARKMAN type routine. */
u32 RomGbaSparkManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u32 kJump[3] = { 0x080B7758u, 0x080B77AEu, 0x08010F60u };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080B77AE / BM 0x080B77BA — SparkMan_Update. */
void RomGbaSparkManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080B77C4u);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080B7828 / BM 0x080B7834 — SparkMan_State6To7 (pure leaf). */
void RomGbaSparkManState6To7(u8 *ewram, u32 actorAddr) {
    ew_w8(ewram, actorAddr + 9u, 7u);
    ew_w16(ewram, actorAddr + 0x0Au, 0u);
}

/* RS 0x080B78DE / BM 0x080B78EA — SparkMan_ReserveMovePanel. */
void RomGbaSparkManReserveMovePanel(u8 *ewram, u32 actorAddr, u8 col, u8 row,
                                    const struct RomGbaNaviBoss3Cbs *cbs) {
    ew_w8(ewram, actorAddr + 0x7Cu, col);
    ew_w8(ewram, actorAddr + 0x7Du, row);
    if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
        if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
        ew_w8(ewram, actorAddr + 0x14u, col);
        ew_w8(ewram, actorAddr + 0x15u, row);
        if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
    } else {
        ew_w32(ewram, actorAddr + 0x60u, 7u);
    }
}

/* RS 0x080B7994 / BM 0x080B79A0 — SparkMan_ChooseNext. */
void RomGbaSparkManChooseNext(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                              const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u8 kWaveProb[4] = { 0x06u, 0x0Au, 0x0Du, 0x0Fu };
    u32 r6 = actorAddr + 0x78u;
    u8 c = ew_r8(ewram, actorAddr + 0x12u), r = ew_r8(ewram, actorAddr + 0x13u);
    if (ew_r8(ewram, r6 + 9u) < 6u) {
        u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 15u;
        u8 thresh = b3_rom_u8(rom, romSize, 0x080B7A18u, ew_r8(ewram, actorAddr + 4u), kWaveProb, 4u);
        if (rng < thresh) {
            if (cbs && cbs->pick_move_panel) cbs->pick_move_panel(cbs->ctx, 0x080B552Au, actorAddr, &c, &r);
            RomGbaSparkManReserveMovePanel(ewram, actorAddr, c, r, cbs);
            ew_w32(ewram, actorAddr + 0x60u, 9u);
            ew_w16(ewram, actorAddr + 0x22u, 8u);
            ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
        } else {
            ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
            if (cbs && cbs->pick_move_panel) cbs->pick_move_panel(cbs->ctx, 0x080B552Au, actorAddr, &c, &r);
            RomGbaSparkManReserveMovePanel(ewram, actorAddr, c, r, cbs);
            ew_w32(ewram, actorAddr + 0x60u, 8u);
        }
    } else {
        u16 hp = ew_r16(ewram, actorAddr + 0x24u);
        u16 maxHp = ew_r16(ewram, actorAddr + 0x26u);
        u8 pc = 0u, pr = 0u;
        if (cbs && cbs->enemy_player_panel) cbs->enemy_player_panel(cbs->ctx, actorAddr, &pc, &pr);
        if (hp <= (u16)(maxHp >> 1) && pc >= 2u) {
            if (cbs && cbs->pick_move_panel) cbs->pick_move_panel(cbs->ctx, 0x080B552Au, actorAddr, &c, &r);
            RomGbaSparkManReserveMovePanel(ewram, actorAddr, c, r, cbs);
            ew_w32(ewram, actorAddr + 0x60u, 0x0Bu);
        } else {
            if (cbs && cbs->pick_move_panel) cbs->pick_move_panel(cbs->ctx, 0x080B7904u, actorAddr, &c, &r);
            RomGbaSparkManReserveMovePanel(ewram, actorAddr, c, r, cbs);
            ew_w32(ewram, actorAddr + 0x60u, 0x0Au);
        }
        ew_w8(ewram, r6 + 9u, 0u);
    }
}

/* RS 0x080B7A28 / BM 0x080B7A34 — SparkMan_State7HideAndPick (incl. BN4_SPARKMAN_KEPT 0x080B7A62). */
void RomGbaSparkManState7HideAndPick(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                     const struct RomGbaNaviBoss3Cbs *cbs) {
    s32 t;
    ew_w8(ewram, actorAddr + 0x10u, 0u);
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        ew_w8(ewram, actorAddr + 0x0Au, 1u);
        RomGbaSparkManChooseNext(ewram, actorAddr, rom, romSize, cbs);
        if (cbs && cbs->spawn_fx) cbs->spawn_fx(cbs->ctx, actorAddr, 0x13u);
        ew_w16(ewram, actorAddr + 0x3Au, 0xF0u);
        if (cbs && cbs->hide_collision) cbs->hide_collision(cbs->ctx, actorAddr);
        ew_w16(ewram, actorAddr + 0x20u, 0x28u);
    }
    t = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, (u8)ew_r32(ewram, actorAddr + 0x60u));
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* Shared reappear sub-0 helper (RS 0x080B7A8C). */
static void b3_spark_reappear(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs) {
    u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
    if (cbs && cbs->spawn_fx) cbs->spawn_fx(cbs->ctx, actorAddr, 0x13u);
    ew_w8(ewram, actorAddr + 0x10u, 9u);
    ew_w8(ewram, actorAddr + 0x12u, c);
    ew_w8(ewram, actorAddr + 0x13u, r);
    if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
    if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
    if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
    if (cbs && cbs->show_collision) cbs->show_collision(cbs->ctx, actorAddr, 1u);
    ew_w16(ewram, actorAddr + 0x20u, 3u);
    ew_w16(ewram, actorAddr + 0x0Au, 4u);
}

/* RS 0x080B7A6C / BM 0x080B7A78 — SparkMan_State8Teleport. */
void RomGbaSparkManState8Teleport(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                  const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u8 kWait[4] = { 0x3Cu, 0x23u, 0x1Bu, 0x14u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        b3_spark_reappear(ewram, actorAddr, cbs);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u,
                   b3_rom_u8(rom, romSize, 0x080B7AF4u, ew_r8(ewram, actorAddr + 4u), kWait, 4u));
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x10u) == 9u) {
            u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((af & 0x80u) != 0u) ew_w8(ewram, actorAddr + 0x10u, 0u);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B7B20 / BM 0x080B7B2C — SparkMan_State9SparkWave. */
void RomGbaSparkManState9SparkWave(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                   const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u8 kDmg[4] = { 0x14u, 0x3Cu, 0x64u, 0xC8u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u || sub == 4u) {
        RomGbaSparkManState8Teleport(ewram, actorAddr, rom, romSize, cbs);
    } else if (sub == 8u) {
        u16 d = ew_r16(ewram, actorAddr + 0x22u);
        if (d != 0u) {
            d = (u16)(d - 1u);
            ew_w16(ewram, actorAddr + 0x22u, d);
            if (d != 0u) return;
            {
                u8 tier = ew_r8(ewram, actorAddr + 4u);
                u32 dmgWord = (0x14u << 16) | b3_rom_u8(rom, romSize, 0x080B7BC8u, tier, kDmg, 4u);
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080D0F1Au, actorAddr,
                                   ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u),
                                   dmgWord, tier, 0x00080000u);
                }
                if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            }
        }
        RomGbaSparkManState8Teleport(ewram, actorAddr, rom, romSize, cbs);
    }
}

/* RS 0x080B7BCC / BM 0x080B7BD8 — SparkMan_State10SparkArm. */
void RomGbaSparkManState10SparkArm(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                   const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u8 kDmg[4] = { 0x14u, 0x3Cu, 0x64u, 0xC8u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        b3_spark_reappear(ewram, actorAddr, cbs);
        if (ew_r16(ewram, actorAddr + 0x0Au) == 4u) {
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xB9u);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
        }
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        if (cur == 0x0Du && cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
        cur = (u16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, cur);
        if (cur == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 t;
        if (ew_r8(ewram, actorAddr + 0x10u) == 4u) {
            u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((af & 0x80u) != 0u) {
                u8 tier = ew_r8(ewram, actorAddr + 4u);
                u32 dmgWord = (0x14u << 16) | b3_rom_u8(rom, romSize, 0x080B7CA8u, tier, kDmg, 4u);
                s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
                ew_w8(ewram, actorAddr + 0x10u, 5u);
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080D1252u, actorAddr,
                                   (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir),
                                   ew_r8(ewram, actorAddr + 0x13u), dmgWord, 0x100u + tier, 3u);
                }
            }
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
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
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080B7CC0 / BM 0x080B7CCC — SparkMan_State11FlashBolt. */
void RomGbaSparkManState11FlashBolt(u8 *ewram, u32 actorAddr, u32 timeStop,
                                    const u8 *rom, u32 romSize,
                                    const struct RomGbaNaviBoss3Cbs *cbs) {
    static const u8 kDmg[4] = { 0x14u, 0x3Cu, 0x64u, 0xC8u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u || sub == 0x10u) {
        RomGbaSparkManState10SparkArm(ewram, actorAddr, rom, romSize, cbs);
    } else if (sub == 4u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        if (cur == 0x0Du && cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
        cur = (u16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, cur);
        if (cur == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 6u);
            ew_w16(ewram, actorAddr + 0x20u, 0x32u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 cur;
        if (ew_r8(ewram, actorAddr + 0x10u) == 6u) {
            u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((af & 0x80u) == 0u) return;
            ew_w8(ewram, actorAddr + 0x10u, 7u);
        }
        cur = ew_r16(ewram, actorAddr + 0x20u);
        if (cur == 0x2Du && timeStop == 0u) {
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            u32 dmgWord = (0x1Eu << 16) | b3_rom_u8(rom, romSize, 0x080B7D90u, tier, kDmg, 4u);
            u8 pc = 0u, pr = 0u;
            if (cbs && cbs->enemy_player_panel) cbs->enemy_player_panel(cbs->ctx, actorAddr, &pc, &pr);
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080E2B38u, actorAddr, 0x1401u, 0u, 0u, 0u, 0u);
                cbs->spawn_obj(cbs->ctx, 0x080D171Au, actorAddr, pc, pr, dmgWord, tier, 0u);
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xBAu);
        }
        cur = (u16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, cur);
        if (cur == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    }
}
