/*
 * core_navi_boss_attacks_rom.c — ROM-traced Soul Navi boss attack executors & spawners (cprep32b).
 *
 * Covers the 13 attack/move executors deferred by cprep32 (GutsMan, FireMan, AquaMan)
 * plus their 11 object spawners and 5 helper routines (29 functions total).
 * All functions are EWRAM-only ROM-traced C with zero cross-file C dependencies.
 * Every RS address in code_07/08/09 here has BM = RS + 0x0C.
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

static inline u32 navi_atk_ai_addr(const u8 *ewram, u32 actor_addr) {
    u32 ai = ew_r32(ewram, actor_addr + 0x58u);
    return ai + 0x70u;
}

/* ============================================================================
 * 1. Shared Move Executor & Boss Move Executors (3 functions)
 * ============================================================================ */

/* RS 0x080EDD2E / BM 0x080EDD3A — Shared Navi move executor (FireMan state 7,
 * Navi at 0x080B3CE4 state 8, global chip-action table). Ends with BN4_CHIP_ATTACK_END
 * (0x0800C9FC) and sets status bit 1<<0x13 after teleporting. */
void RomGbaNaviMoveChipEnd(u8 *ewram, u32 actor_addr,
                           const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (!cbs || !cbs->can_move || !cbs->can_move(cbs->ctx, actor_addr)) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs && cbs->chip_attack_end) cbs->chip_attack_end(cbs->ctx, actor_addr);
                return;
            }
            u32 picker = ew_r32(ewram, r7 + 0x1Cu);
            u8 col = 0u, row = 0u;
            if (cbs->pick_move_panel) {
                cbs->pick_move_panel(cbs->ctx, actor_addr, picker, 0u, 0u, &col, &row);
            }
            if (col == 0u) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs->chip_attack_end) cbs->chip_attack_end(cbs->ctx, actor_addr);
                return;
            }
            ew_w8(ewram, actor_addr + 0x14u, col);
            ew_w8(ewram, actor_addr + 0x15u, row);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actor_addr, col, row);
            ew_w8(ewram, actor_addr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 0x40u);
            ew_w8(ewram, r7 + 0x1Au, 1u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                ew_w16(ewram, r7 + 0x00u, 4u);
            }
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            u8 col = ew_r8(ewram, actor_addr + 0x14u);
            u8 row = ew_r8(ewram, actor_addr + 0x15u);
            ew_w8(ewram, actor_addr + 0x12u, col);
            ew_w8(ewram, actor_addr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actor_addr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actor_addr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actor_addr);
            ew_w8(ewram, actor_addr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 0x40u);
                if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 1u << 0x13);
                ew_w16(ewram, r7 + 0x00u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, (u16)ew_r8(ewram, r7 + 0x18u));
            ew_w8(ewram, r7 + 0x01u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->chip_attack_end) cbs->chip_attack_end(cbs->ctx, actor_addr);
            }
        }
    }
}

/* RS 0x080F0434 / BM 0x080F0440 — GutsMan state 7 move executor. */
void RomGbaGutsManExecMove(u8 *ewram, u32 actor_addr,
                           const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (!cbs || !cbs->can_move || !cbs->can_move(cbs->ctx, actor_addr)) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
                return;
            }
            u32 picker = ew_r32(ewram, r7 + 0x1Cu);
            u8 col = 0u, row = 0u;
            if (cbs->pick_move_panel) {
                cbs->pick_move_panel(cbs->ctx, actor_addr, picker, 0u, 0u, &col, &row);
            }
            if (col == 0u) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
                return;
            }
            ew_w8(ewram, actor_addr + 0x14u, col);
            ew_w8(ewram, actor_addr + 0x15u, row);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actor_addr, col, row);
            ew_w8(ewram, actor_addr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 0x40u);
            ew_w8(ewram, r7 + 0x1Au, 1u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                ew_w16(ewram, r7 + 0x00u, 4u);
            }
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            u8 col = ew_r8(ewram, actor_addr + 0x14u);
            u8 row = ew_r8(ewram, actor_addr + 0x15u);
            ew_w8(ewram, actor_addr + 0x12u, col);
            ew_w8(ewram, actor_addr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actor_addr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actor_addr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actor_addr);
            ew_w8(ewram, actor_addr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 0x40u);
                ew_w16(ewram, r7 + 0x00u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, (u16)ew_r8(ewram, r7 + 0x18u));
            ew_w8(ewram, r7 + 0x01u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
            }
        }
    }
}

/* RS 0x080F4434 / BM 0x080F4440 — AquaMan state 7 move executor (passes [r7+0x16..17]). */
void RomGbaAquaManExecMove(u8 *ewram, u32 actor_addr,
                           const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (!cbs || !cbs->can_move || !cbs->can_move(cbs->ctx, actor_addr)) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
                return;
            }
            u8 arg0 = ew_r8(ewram, r7 + 0x16u);
            u8 arg1 = ew_r8(ewram, r7 + 0x17u);
            u32 picker = ew_r32(ewram, r7 + 0x1Cu);
            u8 col = 0u, row = 0u;
            if (cbs->pick_move_panel) {
                cbs->pick_move_panel(cbs->ctx, actor_addr, picker, arg0, arg1, &col, &row);
            }
            if (col == 0u) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
                return;
            }
            ew_w8(ewram, actor_addr + 0x14u, col);
            ew_w8(ewram, actor_addr + 0x15u, row);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actor_addr, col, row);
            ew_w8(ewram, actor_addr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 0x40u);
            ew_w8(ewram, r7 + 0x1Au, 1u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                ew_w16(ewram, r7 + 0x00u, 4u);
            }
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            u8 col = ew_r8(ewram, actor_addr + 0x14u);
            u8 row = ew_r8(ewram, actor_addr + 0x15u);
            ew_w8(ewram, actor_addr + 0x12u, col);
            ew_w8(ewram, actor_addr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actor_addr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actor_addr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actor_addr);
            ew_w8(ewram, actor_addr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 0x40u);
                ew_w16(ewram, r7 + 0x00u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, (u16)ew_r8(ewram, r7 + 0x18u));
            ew_w8(ewram, r7 + 0x01u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
            }
        }
    }
}

/* ============================================================================
 * 2. GutsMan Attack Executors (3 functions)
 * ============================================================================ */

/* RS 0x080F050A / BM 0x080F0516 — GutsMan state 8 (GutsHammer + shockwave). */
void RomGbaGutsManExecHammer(u8 *ewram, u32 actor_addr,
                             const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w8(ewram, actor_addr + 0x10u, 0x0Au);
            ew_w16(ewram, r7 + 0x10u, 0x28u);
            if (cbs && cbs->counter_flash) cbs->counter_flash(cbs->ctx, actor_addr, 0x14u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 0x14u) {
            u32 dmg = ew_r32(ewram, r7 + 0x08u);
            u32 arg4 = ew_r32(ewram, r7 + 0x0Cu);
            s32 dir = (cbs && cbs->front_dir) ? cbs->front_dir(cbs->ctx, actor_addr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actor_addr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actor_addr + 0x13u);
            if (cbs && cbs->spawn_custom) {
                cbs->spawn_custom(cbs->ctx, 0x080D0894u, actor_addr, col, row, 0u, arg4, dmg, 0u);
                cbs->spawn_custom(cbs->ctx, 0x080CD7E2u, actor_addr, col, row, 0x00100000u, 0x04050601u, dmg, 1u);
            }
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
        }
    }
}

/* RS 0x080F05BA / BM 0x080F05C6 — GutsMan state 9 (GutsPunch / RocketPunch). */
void RomGbaGutsManExecPunch(u8 *ewram, u32 actor_addr,
                            const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w16(ewram, r7 + 0x10u, 8u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0x0Fu);
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 0x0Cu) {
            if (cbs && cbs->counter_flash) cbs->counter_flash(cbs->ctx, actor_addr, 0x14u);
            u32 dmg = ew_r32(ewram, r7 + 0x08u);
            s32 dir = (cbs && cbs->front_dir) ? cbs->front_dir(cbs->ctx, actor_addr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actor_addr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actor_addr + 0x13u);
            if (ew_r8(ewram, r7 + 0x0Cu) == 0xFFu) {
                if (cbs && cbs->spawn_custom) {
                    cbs->spawn_custom(cbs->ctx, 0x080CD7E2u, actor_addr, col, row, 0x10u, 0x04050601u, dmg, 0x21u);
                }
                if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xA4u);
            } else {
                u32 arg4 = ew_r32(ewram, r7 + 0x0Cu);
                if (cbs && cbs->spawn_custom) {
                    cbs->spawn_custom(cbs->ctx, 0x080D0B9Eu, actor_addr, col, row, 0x10u, arg4, dmg, 0u);
                }
            }
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 8u);
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w32(ewram, actor_addr + 0x4Cu, 0u);
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
        }
    }
}

/* RS 0x080F069A / BM 0x080F06A6 — GutsMan state 10 (GutsMachineGun, 5 shots). */
void RomGbaGutsManExecMachineGun(u8 *ewram, u32 actor_addr,
                                 const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w8(ewram, actor_addr + 0x10u, 7u);
            ew_w16(ewram, r7 + 0x10u, 0x10u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x12u, 5u);
            if (cbs && cbs->counter_flash) cbs->counter_flash(cbs->ctx, actor_addr, 0x14u);
            ew_w16(ewram, r7 + 0x00u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 7u);
            ew_w8(ewram, actor_addr + 0x11u, 0xFFu);
            ew_w16(ewram, r7 + 0x10u, 0x0Au);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 7u) {
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xA7u);
            u32 dmg = ew_r32(ewram, r7 + 0x08u);
            s32 dir = (cbs && cbs->front_dir) ? cbs->front_dir(cbs->ctx, actor_addr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actor_addr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actor_addr + 0x13u);
            u32 px = 0u, py = 0u;
            if (cbs && cbs->panel_to_pos) cbs->panel_to_pos(cbs->ctx, col, row, &px, &py);
            if (cbs && cbs->spawn_custom) {
                cbs->spawn_custom(cbs->ctx, 0x080CE80Eu, actor_addr, px, py, 0x001C0000u, 5u, dmg, 0u);
            }
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            s32 cnt = (s32)(u32)ew_r16(ewram, r7 + 0x12u) - 1;
            ew_w16(ewram, r7 + 0x12u, (u16)cnt);
            if (cnt > 0) {
                ew_w8(ewram, r7 + 0x01u, 0u);
            } else {
                ew_w16(ewram, r7 + 0x00u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x0Au);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
        }
    }
}

/* ============================================================================
 * 3. FireMan Attack Executors & Panel-Mask Helper (5 functions)
 * ============================================================================ */

/* RS 0x080F1810 / BM 0x080F181C — FireMan state 8 (2-shot FireArm / Meteor). */
void RomGbaFireManExecFireArm(u8 *ewram, u32 actor_addr,
                              const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
        ew_w16(ewram, r7 + 0x12u, 2u);
        ew_w16(ewram, r7 + 0x00u, 4u);
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 6u);
            ew_w8(ewram, actor_addr + 0x11u, 0xFFu);
            u32 comp_ptr_addr = ew_r32(ewram, r7 + 0x20u);
            u32 comp = comp_ptr_addr ? ew_r32(ewram, comp_ptr_addr) : 0u;
            if (comp != 0u) {
                RomGbaFireCompanionTell(ewram, comp);
            }
            ew_w16(ewram, r7 + 0x10u, 0x15u);
            if (cbs && cbs->counter_flash) cbs->counter_flash(cbs->ctx, actor_addr, 0x14u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 0x0Bu) {
            u8 col = 0u, row = 0u;
            if ((s32)(u32)ew_r16(ewram, r7 + 0x12u) >= 2) {
                if (cbs && cbs->pick_move_panel) {
                    cbs->pick_move_panel(cbs->ctx, actor_addr, 0x080F1B68u, 0u, 0u, &col, &row);
                }
            } else {
                u8 prev_col = ew_r8(ewram, r7 + 0x16u);
                u8 prev_row = ew_r8(ewram, r7 + 0x17u);
                if (cbs && cbs->pick_move_panel) {
                    cbs->pick_move_panel(cbs->ctx, actor_addr, 0x080F1B70u, prev_col, prev_row, &col, &row);
                }
            }
            ew_w8(ewram, r7 + 0x16u, col);
            ew_w8(ewram, r7 + 0x17u, row);
            u32 r4 = ((u32)col + ((u32)row << 8)) << 16;
            u32 px = ew_r32(ewram, actor_addr + 0x34u);
            u32 py = ew_r32(ewram, actor_addr + 0x38u);
            u32 dmg = ew_r32(ewram, r7 + 0x08u);
            if (cbs && cbs->spawn_custom) {
                cbs->spawn_custom(cbs->ctx, 0x080D0D42u, actor_addr, px, py, 0x00220000u, r4, dmg, 0u);
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x8Fu);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, r7 + 0x01u, 0u);
            s32 cnt = (s32)(u32)ew_r16(ewram, r7 + 0x12u) - 1;
            ew_w16(ewram, r7 + 0x12u, (u16)cnt);
            if (cnt <= 0) {
                ew_w16(ewram, r7 + 0x00u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x28u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
        }
    }
}

/* RS 0x080F18F4 / BM 0x080F1900 — FireMan state 9 (FlameTower / FireArm beam). */
void RomGbaFireManExecFlameTower(u8 *ewram, u32 actor_addr,
                                 const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w8(ewram, actor_addr + 0x10u, 0x0Fu);
            ew_w8(ewram, actor_addr + 0x11u, 0xFFu);
            if (cbs && cbs->counter_flash) cbs->counter_flash(cbs->ctx, actor_addr, 0x14u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0x0Au);
            ew_w16(ewram, r7 + 0x10u, 0x3Cu);
            u32 dmg = ew_r32(ewram, r7 + 0x08u);
            s32 dir = (cbs && cbs->front_dir) ? cbs->front_dir(cbs->ctx, actor_addr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actor_addr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actor_addr + 0x13u);
            u32 spawned = 0u;
            if (cbs && cbs->spawn_custom) {
                spawned = cbs->spawn_custom(cbs->ctx, 0x080CE49Cu, actor_addr, col, row, 0x00220000u, 0x00F03C05u, dmg, 0u);
            }
            if (spawned != 0u) {
                ew_w32(ewram, spawned + 0x4Cu, actor_addr + 0x4Cu);
            }
            ew_w8(ewram, actor_addr + 0x4Cu, 1u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        if ((ew_r16(ewram, r7 + 0x10u) & 0x0Fu) == 0x0Cu) {
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xA8u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 8u);
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            ew_w8(ewram, actor_addr + 0x09u, 6u);
            ew_w16(ewram, r7 + 0x00u, 0u);
        }
    }
}

/* RS 0x080F19D6 / BM 0x080F19E2 — FireMan state 10 (FireStorm / flame wave). */
void RomGbaFireManExecFireStorm(u8 *ewram, u32 actor_addr, u32 toolkit_addr,
                                const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w8(ewram, actor_addr + 0x10u, 7u);
            ew_w8(ewram, actor_addr + 0x11u, 0xFFu);
            ew_w16(ewram, r7 + 0x12u, 0u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        u16 cnt = (u16)(ew_r16(ewram, r7 + 0x12u) + 1u);
        ew_w16(ewram, r7 + 0x12u, cnt);
        if (cnt == 0x0Au) {
            if (cbs && cbs->counter_flash) cbs->counter_flash(cbs->ctx, actor_addr, 0x14u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            u32 dmg = ew_r32(ewram, r7 + 0x08u);
            u8 r4 = ew_r8(ewram, r7 + 0x0Cu);
            u32 opp_side = (u32)(ew_r8(ewram, actor_addr + 0x16u) ^ 1u);
            u32 battle_state = ew_r32(ewram, toolkit_addr + 0x18u);
            u32 target_actor = ew_r32(ewram, battle_state + 0x44u + (opp_side << 2));
            s32 dir = (cbs && cbs->front_dir) ? cbs->front_dir(cbs->ctx, actor_addr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actor_addr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actor_addr + 0x13u);
            if (cbs && cbs->spawn_custom) {
                cbs->spawn_custom(cbs->ctx, 0x080D02DAu, actor_addr, col, row, 0u, r4, dmg, target_actor);
            }
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 8u);
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
        }
    }
}

/* RS 0x080F1AAC / BM 0x080F1AB8 — FireMan state 11 (phase-2 Super Flame). */
void RomGbaFireManExecSuperFlame(u8 *ewram, u32 actor_addr,
                                 const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w16(ewram, r7 + 0x10u, 0x32u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0x10u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xC0u);
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            if (cbs && cbs->counter_flash) cbs->counter_flash(cbs->ctx, actor_addr, 0x14u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 0x14u) {
            s32 dir = (cbs && cbs->front_dir) ? cbs->front_dir(cbs->ctx, actor_addr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actor_addr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actor_addr + 0x13u);
            u32 dmg = ew_r32(ewram, r7 + 0x08u);
            if (cbs && cbs->spawn_custom) {
                cbs->spawn_custom(cbs->ctx, 0x080D10B0u, actor_addr, col, row, 0u, 0u, dmg, 0u);
            }
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 8u);
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x32u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
        }
    }
}

/* RS 0x080F1B70 / BM 0x080F1B7C — FireMan 2nd-shot panel picker excluding diagonals
 * and previous panel (inlines sub_080F1C50, sub_080F1C44, sub_080F1C60). */
void RomGbaFireManPickPanelMask(u8 *ewram, u32 actor_addr,
                                u8 prev_col, u8 prev_row,
                                const struct RomGbaNaviAtkCbs *cbs,
                                u8 *out_col, u8 *out_row) {
    /* ROM tables dat_080F1C24 & dat_080F1C34 (verified in test_modern.c). */
    static const u32 kPrimary[2][2]  = { { 0x30u, 0x00u }, { 0x10u, 0x20u } };
    static const u32 kFallback[2][2] = { { 0x20u, 0x00u }, { 0x00u, 0x20u } };

    u8 side = ew_r8(ewram, actor_addr + 0x16u) & 1u;
    u32 req = kPrimary[side][0], forb = kPrimary[side][1];

    /* sub_080F1C50: init 5-row mask (rows 1..3 = 0x7E, rows 0/4 = 0). */
    u8 mask[5] = { 0u, 0x7Eu, 0x7Eu, 0x7Eu, 0u };
    /* sub_080F1C44: clear (c-1,r-1), (c-1,r+1), (c+1,r-1), (c+1,r+1), (c,r). */
    s32 ex[5][2] = {
        { (s32)prev_col - 1, (s32)prev_row - 1 },
        { (s32)prev_col - 1, (s32)prev_row + 1 },
        { (s32)prev_col + 1, (s32)prev_row - 1 },
        { (s32)prev_col + 1, (s32)prev_row + 1 },
        { (s32)prev_col,     (s32)prev_row     }
    };
    for (int i = 0; i < 5; i++) {
        if (ex[i][1] >= 0 && ex[i][1] < 5 && ex[i][0] >= 0 && ex[i][0] < 8) {
            mask[ex[i][1]] &= (u8)~(0x80u >> ex[i][0]);
        }
    }

    u8 cands[24];
    u32 count = 0u;
    /* sub_080F1C60: collect panels matching mask + panel_check(col,row,req,forb). */
    for (u8 r = 1u; r <= 3u; r++) {
        for (u8 c = 1u; c <= 6u; c++) {
            if ((mask[r] & (0x80u >> c)) != 0u) {
                if (cbs && cbs->panel_check && cbs->panel_check(cbs->ctx, c, r, req, forb)) {
                    cands[count++] = (u8)((r << 4) | c);
                }
            }
        }
    }
    if (count == 0u && cbs && cbs->collect_panels) {
        count = cbs->collect_panels(cbs->ctx, req, forb, cands, 24u);
    }
    if (count == 0u && cbs && cbs->collect_panels) {
        count = cbs->collect_panels(cbs->ctx, kFallback[side][0], kFallback[side][1], cands, 24u);
        if (count == 0u) {
            if (out_col) *out_col = 0u;
            if (out_row) *out_row = 0u;
            return;
        }
    }
    if (count == 0u) {
        if (out_col) *out_col = 0u;
        if (out_row) *out_row = 0u;
        return;
    }
    u32 rng = (cbs && cbs->get_pos_rng) ? cbs->get_pos_rng(cbs->ctx) : 0u;
    u8 packed = cands[rng % count];
    if (out_col) *out_col = (u8)(packed & 0x07u);
    if (out_row) *out_row = (u8)(packed >> 4);
}

/* ============================================================================
 * 4. AquaMan Attack Executors & Pipe Helpers (5 functions)
 * ============================================================================ */

/* RS 0x080F450E / BM 0x080F451A — AquaMan state 8 (AquaShot / AquaCannon). */
void RomGbaAquaManExecAquaShot(u8 *ewram, u32 actor_addr,
                               const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w8(ewram, actor_addr + 0x10u, 0x0Fu);
            ew_w16(ewram, r7 + 0x10u, 0x10u);
            if (cbs && cbs->counter_flash) cbs->counter_flash(cbs->ctx, actor_addr, 0x10u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            u32 dmg = ew_r32(ewram, r7 + 0x08u);
            u8 arg4_lo = ew_r8(ewram, r7 + 0x0Cu);
            s32 dir = (cbs && cbs->front_dir) ? cbs->front_dir(cbs->ctx, actor_addr) : -1;
            u32 col2 = (u32)((s32)ew_r8(ewram, actor_addr + 0x12u) + dir * 2);
            u32 row = ew_r8(ewram, actor_addr + 0x13u);
            u32 r4 = (u32)arg4_lo + (((row << 8) + col2) << 16);
            u32 px = ew_r32(ewram, actor_addr + 0x34u) + (u32)(dir * 0x00180000);
            u32 py = ew_r32(ewram, actor_addr + 0x38u);
            u32 pz = ew_r32(ewram, actor_addr + 0x3Cu);
            if (cbs && cbs->spawn_custom) {
                cbs->spawn_custom(cbs->ctx, 0x080D1420u, actor_addr, px, py, 0x000C0000u, r4, dmg, 0u);
            }
            ew_w8(ewram, actor_addr + 0x10u, 7u);
            u32 flip = (cbs && cbs->get_flip) ? cbs->get_flip(cbs->ctx, actor_addr) : 0u;
            if (cbs && cbs->spawn_custom) {
                cbs->spawn_custom(cbs->ctx, 0x080E18EEu, actor_addr,
                                  ew_r32(ewram, actor_addr + 0x34u), py, pz,
                                  (flip << 8) + 0x23u, 0u, 0u);
            }
            ew_w16(ewram, r7 + 0x10u, 0x0Au);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 8u);
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
        }
    }
}

/* RS 0x080F45EC / BM 0x080F45F8 — AquaMan state 9 (WaterBomb). */
void RomGbaAquaManExecWaterBomb(u8 *ewram, u32 actor_addr,
                                const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w8(ewram, actor_addr + 0x10u, 6u);
            ew_w16(ewram, r7 + 0x10u, 0x0Fu);
            if (cbs && cbs->counter_flash) cbs->counter_flash(cbs->ctx, actor_addr, 0x14u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x90u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 0x0Cu) {
            u32 dmg = ew_r32(ewram, r7 + 0x08u);
            u8 opp_side = (u8)(ew_r8(ewram, actor_addr + 0x16u) ^ 1u);
            u32 player = (cbs && cbs->find_player) ? cbs->find_player(cbs->ctx, opp_side) : 0u;
            if (player != 0u) {
                u32 tcol = ew_r8(ewram, player + 0x12u);
                u32 trow = ew_r8(ewram, player + 0x13u);
                u32 r4 = (u32)ew_r8(ewram, r7 + 0x0Cu) + (((trow << 8) + tcol) << 16);
                u32 px = ew_r32(ewram, actor_addr + 0x34u);
                u32 py = ew_r32(ewram, actor_addr + 0x38u);
                if (cbs && cbs->spawn_custom) {
                    cbs->spawn_custom(cbs->ctx, 0x080D1658u, actor_addr, px, py, 0x00100000u, r4, dmg, 0u);
                }
            }
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
        }
    }
}

/* RS 0x080F4970 / BM 0x080F497C — Pure leaf: count active pipes in 2-slot array. */
u32 RomGbaAquaManCountPipes(const u8 *ewram, u32 pipe_slots_addr) {
    u32 count = 0u;
    if (ew_r32(ewram, pipe_slots_addr + 0u) != 0u) count++;
    if (ew_r32(ewram, pipe_slots_addr + 4u) != 0u) count++;
    return count;
}

/* RS 0x080F48C8 / BM 0x080F48D4 — Try to spawn an AquaPipe into a free slot. */
u32 RomGbaAquaManTrySpawnPipe(u8 *ewram, u32 actor_addr,
                                   u32 mode, u32 row_idx, u32 param_word,
                                   u32 pipe_slots_addr, u32 dmg,
                                   const struct RomGbaNaviAtkCbs *cbs) {
    /* ROM table dat_080F4950: { {0, 0x20}, {0x20, 0} } */
    static const u32 kRowMask[2][2] = { { 0x00u, 0x20u }, { 0x20u, 0x00u } };

    u32 slot_addr = pipe_slots_addr;
    if (ew_r32(ewram, slot_addr) != 0u) {
        slot_addr += 4u;
        if (ew_r32(ewram, slot_addr) != 0u) {
            return 0u;
        }
    }
    u8 col = 0u, row = 0u;
    if (mode == 0u) {
        row = (u8)(row_idx * 2u + 1u);
        u8 side = ew_r8(ewram, actor_addr + 0x16u) & 1u;
        if (cbs && cbs->pick_row_panel) {
            col = cbs->pick_row_panel(cbs->ctx, side, row, kRowMask[side][0], kRowMask[side][1]);
        }
        if (col == 0u) return 0u;
    } else {
        row = 2u;
        u8 opp_side = (u8)((ew_r8(ewram, actor_addr + 0x16u) ^ 1u) & 1u);
        if (cbs && cbs->pick_row_panel) {
            col = cbs->pick_row_panel(cbs->ctx, opp_side, row, kRowMask[opp_side][0], kRowMask[opp_side][1]);
        }
    }
    if (!cbs || !cbs->panel_check || !cbs->panel_check(cbs->ctx, col, row, 0x10u, 0x0F880080u)) {
        return 0u;
    }
    if (cbs->spawn_custom) {
        return cbs->spawn_custom(cbs->ctx, 0x080D1BF4u, actor_addr, col, row, 2u, param_word, dmg, slot_addr);
    }
    return 0u;
}

/* RS 0x080F46A0 / BM 0x080F46AC — AquaMan state 10 (AquaPipe summon). */
void RomGbaAquaManExecPipe(u8 *ewram, u32 actor_addr,
                           const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actor_addr);
    u8 sub = ew_r8(ewram, r7 + 0x00u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            ew_w8(ewram, actor_addr + 0x10u, 0x0Au);
            ew_w16(ewram, r7 + 0x10u, 0x32u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 0x0Cu) {
            u32 slots_addr = ew_r32(ewram, r7 + 0x1Cu);
            if (RomGbaAquaManCountPipes(ewram, slots_addr) == 0u) {
                u32 dmg = ew_r32(ewram, r7 + 0x08u);
                u32 attempts = 0u;
                u32 spawned_any = 0u;
                u32 branch = ew_r8(ewram, r7 + 0x03u) != 0u ? 1u : 0u;
                /* Bounded to max 2 attempts (matches asm cmp r4, #2). */
                while (attempts < 2u) {
                    if (branch == 0u) {
                        attempts++;
                        spawned_any |= RomGbaAquaManTrySpawnPipe(ewram, actor_addr, 0u, 0u, 0x00500050u, slots_addr, dmg, cbs);
                        spawned_any |= RomGbaAquaManTrySpawnPipe(ewram, actor_addr, 0u, 1u, 0x00005050u, slots_addr, dmg, cbs);
                        if (spawned_any != 0u) break;
                        branch = 1u;
                    } else {
                        attempts++;
                        u32 res = RomGbaAquaManTrySpawnPipe(ewram, actor_addr, 1u, 0u, 0x0000006Eu, slots_addr, dmg, cbs);
                        if (res != 0u) break;
                        branch = 0u;
                    }
                }
            }
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            ew_w16(ewram, r7 + 0x00u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 0x01u) == 0u) {
            ew_w8(ewram, actor_addr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 0x01u, 4u);
        }
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actor_addr, 1u << 0x16);
            if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actor_addr);
        }
    }
}

/* ============================================================================
 * 5. Boss Attack Object Spawners (11 functions)
 * ============================================================================ */

/* RS 0x080CD7E2 / BM 0x080CD7EE — Collision region spawner (kind-3 type 0x03). */
u32 RomGbaSpawnShockwave(u8 *ewram, u32 actor_addr,
                              u8 col, u8 row, u8 elem,
                              u32 r3, u32 r4, u32 dmg, u32 flags_word,
                              RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x03u, 0u, 0u, r3, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w8(ewram, obj + 0x12u, col);
    ew_w8(ewram, obj + 0x13u, row);
    ew_w8(ewram, obj + 0x17u, elem);
    ew_w32(ewram, obj + 0x2Cu, dmg);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    ew_w32(ewram, obj + 0x60u, flags_word & 0xFFu);
    ew_w32(ewram, obj + 0x64u, (flags_word >> 8) & 0xFFu);
    ew_w32(ewram, obj + 0x68u, (flags_word >> 16) & 0xFFu);
    ew_w32(ewram, obj + 0x6Cu, (flags_word >> 24) & 0xFFu);
    ew_w32(ewram, obj + 0x70u, 0u);
    return obj;
}

/* RS 0x080D0894 / BM 0x080D08A0 — GutsHammer shockwave spawner (kind-3 type 0x1C). */
u32 RomGbaSpawnGutsHammer(u8 *ewram, u32 actor_addr,
                               u8 col, u8 row, u8 elem,
                               u32 r3, u32 r4, u32 dmg,
                               RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x1Cu, 0u, 0u, r3, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w8(ewram, obj + 0x12u, col);
    ew_w8(ewram, obj + 0x13u, row);
    ew_w8(ewram, obj + 0x17u, elem);
    ew_w32(ewram, obj + 0x4Cu, actor_addr);
    ew_w32(ewram, obj + 0x2Cu, dmg);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    return obj;
}

/* RS 0x080D0B9E / BM 0x080D0BAA — GutsPunch rocket spawner (kind-3 type 0x1E). */
u32 RomGbaSpawnGutsPunch(u8 *ewram, u32 actor_addr,
                              u8 col, u8 row, u8 elem,
                              u32 r3, u32 r4, u32 dmg,
                              RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x1Eu, 0u, 0u, r3, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w8(ewram, obj + 0x12u, col);
    ew_w8(ewram, obj + 0x13u, row);
    ew_w32(ewram, obj + 0x2Cu, dmg);
    ew_w8(ewram, obj + 0x17u, elem);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    return obj;
}

/* RS 0x080CE80E / BM 0x080CE81A — GutsMachineGun shot spawner (kind-3 type 0x0B). */
u32 RomGbaSpawnGutsMachineGun(u8 *ewram, u32 actor_addr,
                                   u32 px, u32 py, u32 pz,
                                   u32 r4, u32 dmg,
                                   RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x0Bu, px, py, pz, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w32(ewram, obj + 0x2Cu, dmg);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    ew_w32(ewram, obj + 0x4Cu, actor_addr);
    return obj;
}

/* RS 0x080CC5F4 / BM 0x080CC600 — BN4_FIRE_COMPANION_SPAWN (kind-1 type 0x57). */
u32 RomGbaFireCompanionSpawn(u8 *ewram, u32 actor_addr,
                                  u32 r1, u32 r2, u32 r3, u32 r4,
                                  RomGbaSpawnObjFn spawn1, void *ctx) {
    u32 obj = spawn1 ? spawn1(ctx, 0x57u, r1, r2, r3, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w32(ewram, obj + 0x4Cu, actor_addr);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    ew_w8(ewram, obj + 0x00u, (u8)(ew_r8(ewram, obj + 0x00u) | 4u));
    return obj;
}

/* RS 0x080CC61A / BM 0x080CC626 — BN4_FIRE_COMPANION_TELL (pure leaf). */
void RomGbaFireCompanionTell(u8 *ewram, u32 comp_addr) {
    if (comp_addr == 0u) return;
    ew_w8(ewram, comp_addr + 0x11u, 0xFFu);
}

/* RS 0x080D0D42 / BM 0x080D0D4E — FireArm projectile spawner (kind-3 type 0x1F). */
u32 RomGbaSpawnFireArm(u8 *ewram, u32 actor_addr,
                            u32 px, u32 py, u32 pz,
                            u32 r4, u32 dmg,
                            RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x1Fu, px, py, pz, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    ew_w8(ewram, obj + 0x17u, 1u);
    ew_w32(ewram, obj + 0x2Cu, dmg);
    return obj;
}

/* RS 0x080CE49C / BM 0x080CE4A8 — BN4_FIRE_FLAME_SPAWN (kind-3 type 0x09). */
u32 RomGbaSpawnFireFlame(u8 *ewram, u32 actor_addr,
                              u8 col, u8 row, u8 elem,
                              u32 r3, u32 r4, u32 dmg, u8 pal_idx,
                              RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x09u, 0u, 0u, r3, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w8(ewram, obj + 0x12u, col);
    ew_w8(ewram, obj + 0x13u, row);
    ew_w8(ewram, obj + 0x17u, elem);
    ew_w32(ewram, obj + 0x2Cu, dmg);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    ew_w32(ewram, obj + 0x4Cu, 0u);
    ew_w8(ewram, obj + 0x0Eu, pal_idx);
    if ((ew_r8(ewram, obj + 0x07u) & 1u) != 0u) {
        ew_w8(ewram, obj + 0x00u, (u8)(ew_r8(ewram, obj + 0x00u) | 0x10u));
    }
    return obj;
}

/* RS 0x080D02DA / BM 0x080D02E6 — FireStorm wave spawner (kind-3 type 0x1A). */
u32 RomGbaSpawnFireStorm(u8 *ewram, u32 actor_addr,
                              u8 col, u8 row, u32 r3, u32 r4,
                              u32 dmg, u32 target_actor,
                              RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x1Au, 0u, 0u, r3, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w8(ewram, obj + 0x12u, col);
    ew_w8(ewram, obj + 0x13u, row);
    ew_w32(ewram, obj + 0x2Cu, dmg);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    ew_w32(ewram, obj + 0x4Cu, target_actor);
    return obj;
}

/* RS 0x080D10B0 / BM 0x080D10BC — SuperFlame spawner (kind-3 type 0x21). */
u32 RomGbaSpawnSuperFlame(u8 *ewram, u32 actor_addr,
                               u8 col, u8 row, u8 elem,
                               u32 r3, u32 r4, u32 dmg,
                               RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x21u, 0u, 0u, r3, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w8(ewram, obj + 0x12u, col);
    ew_w8(ewram, obj + 0x13u, row);
    ew_w8(ewram, obj + 0x17u, elem);
    ew_w32(ewram, obj + 0x4Cu, actor_addr);
    ew_w32(ewram, obj + 0x2Cu, dmg);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    return obj;
}

/* RS 0x080D1420 / BM 0x080D142C — AquaShot spawner (kind-3 type 0x23, z=0x000C0000). */
u32 RomGbaSpawnAquaShot(u8 *ewram, u32 actor_addr,
                             u32 px, u32 py, u32 r4, u32 dmg,
                             RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x23u, px, py, 0x000C0000u, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    ew_w8(ewram, obj + 0x17u, 2u);
    ew_w32(ewram, obj + 0x2Cu, dmg);
    return obj;
}

/* RS 0x080D1658 / BM 0x080D1664 — WaterBomb spawner (kind-3 type 0x24). */
u32 RomGbaSpawnWaterBomb(u8 *ewram, u32 actor_addr,
                              u32 px, u32 py, u32 pz,
                              u32 r4, u32 dmg,
                              RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x24u, px, py, pz, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    ew_w8(ewram, obj + 0x17u, 2u);
    ew_w32(ewram, obj + 0x2Cu, dmg);
    return obj;
}

/* RS 0x080D1BF4 / BM 0x080D1C00 — AquaPipe spawner (kind-3 type 0x27). */
u32 RomGbaSpawnAquaPipe(u8 *ewram, u32 actor_addr,
                             u8 col, u8 row, u8 elem,
                             u32 r3, u32 r4, u32 dmg, u32 slot_addr,
                             RomGbaSpawnObjFn spawn3, void *ctx) {
    u32 obj = spawn3 ? spawn3(ctx, 0x27u, 0u, 0u, r3, r4) : 0u;
    if (obj == 0u) return 0u;
    ew_w8(ewram, obj + 0x12u, col);
    ew_w8(ewram, obj + 0x13u, row);
    ew_w8(ewram, obj + 0x17u, elem);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actor_addr + 0x16u));
    ew_w32(ewram, obj + 0x2Cu, dmg);
    ew_w8(ewram, obj + 0x00u, (u8)(ew_r8(ewram, obj + 0x00u) | 0x10u));
    ew_w32(ewram, obj + 0x4Cu, actor_addr);
    ew_w32(ewram, obj + 0x60u, slot_addr);
    ew_w32(ewram, slot_addr, obj);
    return obj;
}

/* ============================================================================
 * cprep33b — Shared Wait Executor (NumberMan state 7, WoodMan state 7)
 * ============================================================================ */

/* RS 0x080EE752 / BM 0x080EE75E — Navi_WaitChipEnd:
 * Sets [actor+0x10]=0 on sub==0, counts down [r7+0x10], ends with BN4_CHIP_ATTACK_END (0x0800C9FC). */
void RomGbaNaviWaitChipEnd(u8 *ewram, u32 actorAddr,
                           const struct RomGbaNaviAtkCbs *cbs) {
    u32 r7 = navi_atk_ai_addr(ewram, actorAddr);
    s32 t;
    if (ew_r8(ewram, r7 + 1u) == 0u) {
        ew_w8(ewram, actorAddr + 0x10u, 0u);
        ew_w8(ewram, r7 + 1u, 4u);
    }
    t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
    ew_w16(ewram, r7 + 0x10u, (u16)t);
    if (t < 0 && cbs && cbs->chip_attack_end) {
        cbs->chip_attack_end(cbs->ctx, actorAddr);
    }
}
