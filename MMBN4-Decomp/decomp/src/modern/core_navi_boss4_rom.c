/*
 * core_navi_boss4_rom.c — ROM-traced C for non-Soul Navi Bosses (cprep33e):
 *   - BurnerMan (RS 0x080BD9C0..0x080BE168, BM = RS + 0x0C)
 *   - ColdMan   (RS 0x080C9AEC..0x080CA4D0, BM = RS + 0x0C)
 *
 * Self-contained inline code_07 Navi bosses.
 * EWRAM-only via core_ewram_rom.h; freestanding C99 (no <string.h>).
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

static u8 b4_rom_u8(const u8 *rom, u32 romSize, u32 romAddr, u32 idx,
                    const u8 *fallback, u32 fbLen) {
    u32 off = (romAddr - 0x08000000u) + idx;
    if (rom && off < romSize) return rom[off];
    return (idx < fbLen) ? fallback[idx] : 0u;
}

static u16 b4_rom_u16(const u8 *rom, u32 romSize, u32 romAddr, u32 idx,
                      const u16 *fallback, u32 fbLen) {
    u32 off = (romAddr - 0x08000000u) + (idx << 1);
    if (rom && off + 1u < romSize) {
        return (u16)rom[off] | ((u16)rom[off + 1u] << 8);
    }
    return (idx < fbLen) ? fallback[idx] : 0u;
}

/* ============================================================================
 * BurnerMan (T1 = 0x22, IDs 0xB8..0xBB, RS 0x080BD9C0..0x080BE168, BM = RS + 0x0C)
 * ============================================================================ */

/* RS 0x080BD9C0 / BM 0x080BD9CC — BN4_BURNERMAN type routine. */
u32 RomGbaBurnerManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs) {
    static const u32 kJump[3] = { 0x080BD9E4u, 0x080BDA98u, 0x08010F60u };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BDA5A / BM 0x080BDA66 — BurnerMan_SpawnFlame. */
void RomGbaBurnerManSpawnFlame(u8 *ewram, u32 actorAddr, u32 flameIdx, u32 slotOff,
                               const u8 *rom, u32 romSize, const struct RomGbaNaviBoss4Cbs *cbs) {
    static const u16 kDmg[4] = { 0x0028u, 0x0050u, 0x0078u, 0x00C8u };
    u8 tier = ew_r8(ewram, actorAddr + 4u);
    u32 dmgWord = (0x1Eu << 16) | (b4_rom_u16(rom, romSize, 0x080BDA90u, tier, kDmg, 4u) & 0xFFu);
    u32 row = ((flameIdx & 1u) << 1) + 1u;
    if (cbs && cbs->spawn_obj) {
        cbs->spawn_obj(cbs->ctx, 0x080D4638u, actorAddr, 5u, row, dmgWord, (flameIdx << 8) + tier, actorAddr + slotOff);
    }
    ew_w32(ewram, actorAddr + slotOff + 4u, 0u);
}

/* RS 0x080BDD5C / BM 0x080BDD68 — BN4_BURNERMAN_FLAMES. */
void RomGbaBurnerManFlameTick(u8 *ewram, u32 actorAddr, u32 slotOff, u32 timeStop,
                              const u8 *rom, u32 romSize, const struct RomGbaNaviBoss4Cbs *cbs) {
    u32 st;
    if (timeStop != 0u) return;
    if (ew_r32(ewram, actorAddr + slotOff) == 0u) {
        u32 cnt = ew_r32(ewram, actorAddr + slotOff + 4u) + 1u;
        ew_w32(ewram, actorAddr + slotOff + 4u, cnt);
        if (cnt < 0x5A0u) return;
        RomGbaBurnerManSpawnFlame(ewram, actorAddr, (slotOff == 0x60u) ? 0x100u : 0x101u, slotOff, rom, romSize, cbs);
    }
    st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    {
        u32 w = ew_r32(ewram, actorAddr + slotOff);
        if ((st & 0x0000A000u) != 0u) w |= 4u;
        else w &= ~4u;
        ew_w32(ewram, actorAddr + slotOff, w);
    }
}

/* RS 0x080BDA98 / BM 0x080BDAA4 — BurnerMan_Update. */
void RomGbaBurnerManUpdate(u8 *ewram, u32 actorAddr, u32 timeStop, const u8 *rom, u32 romSize,
                           const struct RomGbaNaviBoss4Cbs *cbs) {
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    RomGbaBurnerManFlameTick(ewram, actorAddr, 0x60u, timeStop, rom, romSize, cbs);
    RomGbaBurnerManFlameTick(ewram, actorAddr, 0x68u, timeStop, rom, romSize, cbs);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080BDABCu);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080BDAE8 / BM 0x080BDAF4 — BurnerMan_State0Appear. */
void RomGbaBurnerManState0Appear(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs) {
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x08010D30u, actorAddr);
    if (ew_r8(ewram, actorAddr + 9u) != 0u) {
        ew_w32(ewram, actorAddr + 0x60u, ew_r32(ewram, actorAddr + 0x60u) & ~8u);
        ew_w32(ewram, actorAddr + 0x68u, ew_r32(ewram, actorAddr + 0x68u) & ~8u);
    }
}

/* RS 0x080BDB06 / BM 0x080BDB12 — BurnerMan_State3Flinch. */
void RomGbaBurnerManState3Flinch(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs) {
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u && cbs && cbs->coll_region_set) {
        cbs->coll_region_set(cbs->ctx, actorAddr, 1u, 2u, 3u);
    }
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x08010E88u, actorAddr);
}

/* RS 0x080BDB1E / BM 0x080BDB2A — BurnerMan_Decision. */
void RomGbaBurnerManDecision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs) {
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
        if (ew_r8(ewram, r6 + 8u) >= 3u) {
            ew_w8(ewram, r6 + 8u, 0u);
            ew_w8(ewram, r6 + 0u, 8u);
            ew_w16(ewram, r6 + 2u, 0u);
        } else if (ew_r8(ewram, r6 + 9u) >= 5u) {
            ew_w8(ewram, r6 + 9u, 0u);
            ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) + 1u));
            ew_w8(ewram, r6 + 0u, 4u);
            ew_w16(ewram, r6 + 2u, 0u);
        } else {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            u8 c = ew_r8(ewram, actorAddr + 0x12u), r = ew_r8(ewram, actorAddr + 0x13u);
            if ((st & 0x4000u) != 0u) {
                ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
            } else {
                if ((st & 0x0000A000u) == 0u || (cbs && cbs->rng && (cbs->rng(cbs->ctx) & 3u) == 0u)) {
                    ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
                }
                if (cbs && cbs->pick_move_panel) cbs->pick_move_panel(cbs->ctx, 0x080B552Au, actorAddr, &c, &r);
            }
            ew_w8(ewram, r6 + 4u, c); ew_w8(ewram, r6 + 5u, r);
            ew_w8(ewram, actorAddr + 9u, 8u); ew_w16(ewram, actorAddr + 0x0Au, 0u);
            RomGbaBurnerManState8Teleport(ewram, actorAddr, NULL, 0u, cbs);
        }
    } else if (sub == 4u || sub == 8u) {
        u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        if ((st & 0x4000u) != 0u) {
            ew_w8(ewram, r6 + 4u, ew_r8(ewram, actorAddr + 0x12u));
            ew_w8(ewram, r6 + 5u, ew_r8(ewram, actorAddr + 0x13u));
            ew_w8(ewram, actorAddr + 9u, 8u); ew_w16(ewram, actorAddr + 0x0Au, 0u);
            RomGbaBurnerManState8Teleport(ewram, actorAddr, NULL, 0u, cbs);
        } else {
            u8 c = 0u, r = 0u;
            u32 picker = ((st & 0x0000A000u) != 0u) ? 0x080B56A4u : ((sub == 4u) ? 0x080BDCCCu : 0x080BDD2Cu);
            if (cbs && cbs->pick_move_panel && cbs->pick_move_panel(cbs->ctx, picker, actorAddr, &c, &r) != 0u) {
                ew_w8(ewram, r6 + 4u, c); ew_w8(ewram, r6 + 5u, r);
                ew_w8(ewram, actorAddr + 9u, (sub == 4u) ? 9u : 0x0Au);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
            ew_w8(ewram, r6 + 0u, 0u); ew_w16(ewram, r6 + 2u, 0u);
        }
    }
}

/* RS 0x080BDDB4 / BM 0x080BDDC0 — BurnerMan_State7Wait (pure leaf). */
void RomGbaBurnerManState7Wait(u8 *ewram, u32 actorAddr) {
    s32 t = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080BDDC8 / BM 0x080BDDD4 — BurnerMan_State8Teleport. */
void RomGbaBurnerManState8Teleport(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                   const struct RomGbaNaviBoss4Cbs *cbs) {
    static const u8 kWait[4] = { 0x2Du, 0x23u, 0x19u, 0x0Fu };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u32 r6 = actorAddr + 0x78u;
            u8 c = ew_r8(ewram, r6 + 4u), r = ew_r8(ewram, r6 + 5u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, c); ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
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
            ew_w8(ewram, actorAddr + 0x12u, c); ew_w8(ewram, actorAddr + 0x13u, r);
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
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w16(ewram, actorAddr + 0x20u,
                   b4_rom_u8(rom, romSize, 0x080BDEACu, ew_r8(ewram, actorAddr + 4u), kWait, 4u));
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

/* RS 0x080BDEC4 / BM 0x080BDED0 — BurnerMan_State9Flamethrower. */
void RomGbaBurnerManState9Flamethrower(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                       const struct RomGbaNaviBoss4Cbs *cbs) {
    static const u8 kDmg[4] = { 0x28u, 0x50u, 0x78u, 0xC8u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        RomGbaBurnerManState8Teleport(ewram, actorAddr, rom, romSize, cbs);
    } else if (sub == 4u) {
        RomGbaBurnerManState8Teleport(ewram, actorAddr, rom, romSize, cbs);
        if (ew_r16(ewram, actorAddr + 0x0Au) == 8u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, actorAddr + 0x20u, 0x28u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            u32 dmgWord = (0x1Eu << 16) | b4_rom_u8(rom, romSize, 0x080BDF60u, tier, kDmg, 4u);
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080D3FA8u, actorAddr,
                               ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u),
                               dmgWord, 1u, actorAddr + 0x4Cu);
            }
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x10u);
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x22u, 1u);
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 s = (u16)(ew_r16(ewram, actorAddr + 0x22u) - 1u);
        u16 t;
        ew_w16(ewram, actorAddr + 0x22u, s);
        if (s == 0u) {
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x014Cu);
            ew_w16(ewram, actorAddr + 0x22u, 0x10u);
        }
        t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x0Au);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080BDF94 / BM 0x080BDFA0 — BurnerMan_State10Dash. */
void RomGbaBurnerManState10Dash(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                const struct RomGbaNaviBoss4Cbs *cbs) {
    static const u16 kDashDmg[4] = { 0x003Cu, 0x0078u, 0x00B4u, 0x012Cu };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        RomGbaBurnerManState8Teleport(ewram, actorAddr, rom, romSize, cbs);
    } else if (sub == 4u) {
        RomGbaBurnerManState8Teleport(ewram, actorAddr, rom, romSize, cbs);
        if (ew_r16(ewram, actorAddr + 0x0Au) == 8u) {
            ew_w8(ewram, actorAddr + 0x10u, 6u);
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u8 c = ew_r8(ewram, actorAddr + 0x12u), r = ew_r8(ewram, actorAddr + 0x13u);
            u32 coll = ew_r32(ewram, actorAddr + 0x54u);
            ew_w8(ewram, actorAddr + 0x14u, c); ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            ew_w32(ewram, actorAddr + 0x40u, (u32)(dir * (s32)0x00048000u));
            if (cbs && cbs->spawn_obj) cbs->spawn_obj(cbs->ctx, 0x080D4132u, actorAddr, (u8)((s32)c + dir), r, 1u, 0u, 0u);
            if (cbs && cbs->coll_region_set) cbs->coll_region_set(cbs->ctx, actorAddr, 0x35u, 2u, 3u);
            if (coll != 0u && ew_ok(coll, 0x20u, 2u)) {
                ew_w8(ewram, coll + 5u, 0x32u);
                ew_w16(ewram, coll + 0x1Eu, b4_rom_u16(rom, romSize, 0x080BE048u, ew_r8(ewram, actorAddr + 4u), kDashDmg, 4u));
                ew_w8(ewram, coll + 0x18u, 0u);
            }
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x10u);
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x014Du);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        if (ew_r8(ewram, actorAddr + 0x12u) == 0u && (s32)ew_r32(ewram, actorAddr + 0x34u) < (s32)0xFF740000u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 0u);
            ew_w8(ewram, actorAddr + 0x0Au, 0x10u);
        }
    } else if (sub == 0x10u) {
        u8 step = ew_r8(ewram, actorAddr + 0x0Bu);
        if (step < 2u) {
            ew_w8(ewram, actorAddr + 0x0Bu, (u8)(step + 2u));
            ew_w16(ewram, actorAddr + 0x20u, 3u);
        } else {
            u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
            ew_w16(ewram, actorAddr + 0x20u, t);
            if (t == 0u) {
                u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
                ew_w8(ewram, actorAddr + 0x12u, c); ew_w8(ewram, actorAddr + 0x13u, r);
                if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
                if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
                if (cbs && cbs->coll_region_set) cbs->coll_region_set(cbs->ctx, actorAddr, 1u, 2u, 3u);
                ew_w8(ewram, actorAddr + 0x10u, 0u);
                ew_w16(ewram, actorAddr + 0x20u, 0x28u);
                ew_w8(ewram, actorAddr + 9u, 7u);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
            }
        }
    }
}

/* ============================================================================
 * ColdMan (T1 = 0x4A, IDs 0xBC..0xBF, RS 0x080C9AEC..0x080CA4D0, BM = RS + 0x0C)
 * ============================================================================ */

/* RS 0x080C9AEC / BM 0x080C9AF8 — BN4_COLDMAN type routine. */
u32 RomGbaColdManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs) {
    static const u32 kJump[3] = { 0x080C9B10u, 0x080C9B78u, 0x08010F60u };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C9B78 / BM 0x080C9B84 — ColdMan_Update. */
void RomGbaColdManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080C9B90u);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C9BFA / BM 0x080C9C06 — ColdMan_ResetCollision. */
void RomGbaColdManResetCollision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs) {
    u32 coll = ew_r32(ewram, actorAddr + 0x54u);
    if (cbs && cbs->coll_region_set) cbs->coll_region_set(cbs->ctx, actorAddr, 1u, 2u, 3u);
    if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 1u);
    if (coll != 0u && ew_ok(coll, 8u, 1u)) ew_w8(ewram, coll + 5u, (u8)ew_r16(ewram, actorAddr + 0x2Eu));
    ew_w32(ewram, actorAddr + 0x3Cu, 0u);
}

/* RS 0x080C9E08 / BM 0x080C9E14 — ColdMan_PackCubePanels. */
u32 RomGbaColdManPackCubePanels(u32 patternIdx, const struct RomGbaNaviBoss4Cbs *cbs) {
    static const u8 kPat[4][6] = {
        { 5,1, 5,2, 5,3 },
        { 1,3, 2,1, 3,3 },
        { 2,3, 3,1, 5,2 },
        { 2,2, 5,1, 5,3 }
    };
    u32 idx = patternIdx & 3u;
    u32 packed = 0u, k;
    for (k = 0u; k < 3u; k++) {
        u8 c = kPat[idx][k * 2u], r = kPat[idx][k * 2u + 1u];
        if (!cbs || !cbs->check_panel || cbs->check_panel(cbs->ctx, c, r, 0x10u, 0x0E080080u) != 0u) {
            packed = (packed << 8) | ((u32)r << 4) | (u32)c;
        }
    }
    return packed;
}

/* RS 0x080C9C34 / BM 0x080C9C40 — ColdMan_Decision. */
void RomGbaColdManDecision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs) {
    u32 r6 = actorAddr + 0x78u;
    u8 sub = ew_r8(ewram, r6 + 1u);
    if (sub == 0u) {
        if (ew_r8(ewram, r6 + 8u) >= 3u && ew_r8(ewram, r6 + 9u) >= 1u) {
            if (!cbs || !cbs->can_move || cbs->can_move(cbs->ctx, actorAddr) == 0u) return;
            if (ew_r8(ewram, actorAddr + 0x12u) == 6u) {
                ew_w8(ewram, actorAddr + 9u, 0x0Bu);
                ew_w16(ewram, actorAddr + 0x0Au, 0u);
                ew_w16(ewram, r6 + 8u, 0u);
                return;
            }
        }
        if (ew_r8(ewram, r6 + 8u) >= 3u) {
            ew_w8(ewram, r6 + 1u, 4u);
            ew_w8(ewram, r6 + 2u, 0u);
            return;
        }
        ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) + 1u));
        ew_w8(ewram, actorAddr + 9u, 8u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    } else if (sub == 4u) {
        if (ew_r8(ewram, r6 + 2u) == 0u) {
            ew_w8(ewram, r6 + 2u, 1u);
            ew_w8(ewram, r6 + 4u, 6u); ew_w8(ewram, r6 + 5u, 2u);
            ew_w8(ewram, actorAddr + 9u, 8u); ew_w16(ewram, actorAddr + 0x0Au, 0u);
            return;
        }
        if (ew_r8(ewram, actorAddr + 0x12u) == 6u && ew_r8(ewram, actorAddr + 0x13u) == 2u) {
            ew_w8(ewram, actorAddr + 9u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
        ew_w8(ewram, r6 + 8u, 0u);
        ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
        ew_w8(ewram, r6 + 0x0Au, 3u);
        ew_w8(ewram, r6 + 1u, 8u);
    } else if (sub == 8u) {
        u8 rem = ew_r8(ewram, r6 + 0x0Au);
        if (rem != 0u) {
            ew_w8(ewram, r6 + 0x0Au, (u8)(rem - 1u));
            ew_w8(ewram, actorAddr + 9u, 8u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        } else {
            ew_w8(ewram, actorAddr + 9u, 9u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
            ew_w8(ewram, r6 + 8u, 0u);
            ew_w8(ewram, r6 + 1u, 0u);
        }
    }
}

/* RS 0x080C9EEC / BM 0x080C9EF8 — ColdMan_State7Wait (pure leaf). */
void RomGbaColdManState7Wait(u8 *ewram, u32 actorAddr) {
    s32 t = (s32)(u32)ew_r16(ewram, actorAddr + 0x20u) - 1;
    ew_w16(ewram, actorAddr + 0x20u, (u16)t);
    if (t < 0) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080C9F00 / BM 0x080C9F0C — ColdMan_State8Teleport. */
void RomGbaColdManState8Teleport(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                 const struct RomGbaNaviBoss4Cbs *cbs) {
    static const u8 kWait[4] = { 0x23u, 0x1Eu, 0x19u, 0x14u };
    u32 r6 = actorAddr + 0x78u;
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            u8 c = ew_r8(ewram, r6 + 4u), r = ew_r8(ewram, r6 + 5u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, c); ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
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
            ew_w8(ewram, actorAddr + 0x12u, c); ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            u16 w;
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
            if (ew_r8(ewram, r6 + 1u) == 8u && ew_r8(ewram, r6 + 0x0Au) == 0u) w = 0x14u;
            else w = b4_rom_u8(rom, romSize, 0x080C9FC4u, ew_r8(ewram, actorAddr + 4u), kWait, 4u);
            ew_w16(ewram, actorAddr + 0x20u, w);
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

/* RS 0x080C9FE0 / BM 0x080C9FEC — ColdMan_State9JumpSlam. */
void RomGbaColdManState9JumpSlam(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs) {
    u32 r6 = actorAddr + 0x78u;
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u));
            ew_w8(ewram, actorAddr + 0x10u, 0x0Bu);
            if (cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, 4u);
        } else {
            ew_w16(ewram, actorAddr + 0x20u, 0x14u);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    } else if (sub == 4u) {
        u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
        if ((af & 0x80u) != 0u) {
            ew_w32(ewram, actorAddr + 0x40u, (u32)(((s32)ew_r8(ewram, r6 + 4u) - (s32)ew_r8(ewram, actorAddr + 0x12u)) * (s32)0x00010000u));
            ew_w32(ewram, actorAddr + 0x44u, (u32)(((s32)ew_r8(ewram, r6 + 5u) - (s32)ew_r8(ewram, actorAddr + 0x13u)) * (s32)0x00009999u));
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x20u);
            if (cbs && cbs->coll_region_set) cbs->coll_region_set(cbs->ctx, actorAddr, 0x10u, 2u, 3u);
        }
    } else if (sub == 8u) {
        u32 vz;
        u16 rem;
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w32(ewram, actorAddr + 0x48u, 0x000A0000u);
            ew_w16(ewram, actorAddr + 0x20u, 0x28u);
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
        }
        vz = ew_r32(ewram, actorAddr + 0x48u);
        ew_w32(ewram, actorAddr + 0x3Cu, ew_r32(ewram, actorAddr + 0x3Cu) + vz);
        ew_w32(ewram, actorAddr + 0x48u, vz + 0xFFFF8000u);
        ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
        ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
        rem = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, rem);
        if (rem == 0u) {
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, r6 + 4u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, r6 + 5u));
            ew_w32(ewram, actorAddr + 0x3Cu, 0u);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x20u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xA2u);
            ew_w8(ewram, actorAddr + 0x10u, 0x0Cu);
            ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    }
}

/* RS 0x080CA21A / BM 0x080CA226 — ColdMan_State10IceBreath. */
void RomGbaColdManState10IceBreath(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                   const struct RomGbaNaviBoss4Cbs *cbs) {
    static const u8 kDmg[4] = { 0x1Eu, 0x50u, 0x64u, 0x96u };
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (ew_r8(ewram, actorAddr + 0x0Bu) == 0u) {
            ew_w8(ewram, actorAddr + 0x0Bu, 1u);
            ew_w8(ewram, actorAddr + 0x10u, 8u);
        } else {
            u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
            if ((af & 0x80u) != 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 9u);
                ew_w16(ewram, actorAddr + 0x20u, 0x3Cu);
                ew_w16(ewram, actorAddr + 0x0Au, 4u);
            }
        }
    } else if (sub == 4u) {
        u16 cur = ew_r16(ewram, actorAddr + 0x20u);
        u16 next;
        if (cur == 0x32u) {
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            u32 dmgWord = (0x14u << 16) | b4_rom_u8(rom, romSize, 0x080CA2D8u, tier, kDmg, 4u);
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
            u32 row;
            if (cbs && cbs->spawn_obj) {
                for (row = 1u; row <= 3u; row++) {
                    cbs->spawn_obj(cbs->ctx, 0x080E0B18u, actorAddr, col, row, dmgWord, tier, 2u);
                }
            }
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xB1u);
        }
        next = (u16)(cur - 1u);
        ew_w16(ewram, actorAddr + 0x20u, next);
        if (next == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Au);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u32 af = (cbs && cbs->anim_status) ? cbs->anim_status(cbs->ctx, actorAddr) : 0u;
        if ((af & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
            ew_w8(ewram, actorAddr + 9u, 7u);
            ew_w16(ewram, actorAddr + 0x0Au, 0u);
        }
    }
}

/* RS 0x080CA2FE / BM 0x080CA30A — ColdMan_State11SpawnIceCubes. */
void RomGbaColdManState11SpawnIceCubes(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                       const struct RomGbaNaviBoss4Cbs *cbs) {
    static const u8 kDmg[4] = { 0x32u, 0x64u, 0x96u, 0xC8u };
    u32 r6 = actorAddr + 0x78u;
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        u8 pat = ew_r8(ewram, r6 + 0x0Bu);
        u32 packed = RomGbaColdManPackCubePanels(pat, cbs);
        if (packed != 0u) {
            u8 tier = ew_r8(ewram, actorAddr + 4u);
            u32 dmgWord = (0x28u << 16) | b4_rom_u8(rom, romSize, 0x080CA350u, tier, kDmg, 4u);
            ew_w8(ewram, r6 + 0x0Bu, (u8)((pat + 1u) & 3u));
            if (cbs && cbs->spawn_obj) cbs->spawn_obj(cbs->ctx, 0x080EA03Cu, actorAddr, packed, dmgWord, 0u, 0u, 0u);
        }
        ew_w16(ewram, actorAddr + 0x0Au, 4u);
    } else if (sub == 4u) {
        ew_w8(ewram, actorAddr + 9u, 6u);
        ew_w16(ewram, actorAddr + 0x0Au, 0u);
    }
}

/* RS 0x080CA360 / BM 0x080CA36C — ColdMan_State12KickIceCube. */
void RomGbaColdManState12KickIceCube(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs) {
    u32 r6 = actorAddr + 0x78u;
    u8 sub = ew_r8(ewram, actorAddr + 0x0Au);
    if (sub == 0u) {
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x12u));
            ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x13u));
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u));
            ew_w8(ewram, actorAddr + 0x10u, 3u);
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
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, r6 + 4u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, r6 + 5u));
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, actorAddr + 0x20u, 3u);
            ew_w16(ewram, actorAddr + 0x0Au, 8u);
        }
    } else if (sub == 8u) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            ew_w16(ewram, actorAddr + 0x20u, 0x23u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        u16 t = (u16)(ew_r16(ewram, actorAddr + 0x20u) - 1u);
        ew_w16(ewram, actorAddr + 0x20u, t);
        if (t == 0u) {
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            ew_w8(ewram, actorAddr + 0x10u, 6u);
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr,
                               (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir),
                               ew_r8(ewram, actorAddr + 0x13u), 0x0405FF01u, 0u, 0x21u);
            }
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x0150u);
            ew_w16(ewram, actorAddr + 0x0Au, 0x10u);
        }
    }
}
