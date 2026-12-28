/*
 * core_navi_boss2_rom.c — ROM-traced Soul Navi Bosses, Group 2 / Round 33a (cprep33).
 *
 * Covers the three Red Sun Soul Navi bosses + all 12 of their code_08/code_09 executors:
 *   1. Roll       (T1 0x1D, IDs 0x80..0x83, 0x080BC0E4..0x080BC3F8, executors 0x080EF87C..0x080F00A4)
 *   2. WindMan    (T1 0x30, IDs 0x88..0x8B, 0x080C3234..0x080C3558, executors 0x080F0AF8..0x080F0EC0)
 *   3. ThunderMan (T1 0x32, IDs 0x94..0x97, 0x080C37F4..0x080C3AE0, executors 0x080F20FC..0x080F242C)
 *
 * All 32 functions are EWRAM-only ROM-traced C with zero cross-file C dependencies.
 * Every RS address in code_07/08/09 here has BM = RS + 0x0C.
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

static u8 b2_rom_u8(const u8 *rom, u32 romSize, u32 tableAddr, u32 idx,
                    const u8 *fb, u32 fbCount) {
    if (rom && tableAddr >= 0x08000000u) {
        u32 off = (tableAddr - 0x08000000u) + idx;
        return (off < romSize) ? rom[off] : 0u;
    }
    return (fb && idx < fbCount) ? fb[idx] : 0u;
}

static u16 b2_rom_u16(const u8 *rom, u32 romSize, u32 tableAddr, u32 byteOff,
                      const u16 *fb, u32 fbCount) {
    if (rom && tableAddr >= 0x08000000u) {
        u32 off = (tableAddr - 0x08000000u) + byteOff;
        if (off + 2u <= romSize) {
            return (u16)((u16)rom[off] | ((u16)rom[off + 1u] << 8));
        }
        return 0u;
    }
    return (fb && (byteOff >> 1) < fbCount) ? fb[byteOff >> 1] : 0u;
}

static int b2_ai_ptrs(const u8 *ewram, u32 actorAddr, u32 *outR6, u32 *outR7) {
    u32 ai;
    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) {
        return 0;
    }
    ai = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(ai + 0x64u, 0x30u, 4u)) {
        return 0;
    }
    if (outR6) *outR6 = ai + 0x64u;
    if (outR7) *outR7 = ai + 0x70u;
    return 1;
}

static inline u32 b2_ai_r7(const u8 *ewram, u32 actorAddr) {
    return ew_r32(ewram, actorAddr + 0x58u) + 0x70u;
}

/* ============================================================================
 * 1. Roll (T1 0x1D, IDs 0x80..0x83, HP 700/1000/1300/1500, BM = RS + 0x0C)
 * ============================================================================ */

/* RS 0x080BC0E4 / BM 0x080BC0F0 — BN4_ROLL_NAVI type routine. */
u32 RomGbaRollTypeRoutine(const u8 *ewram, u32 actorAddr,
                          const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kTable[3] = { 0x080BC108u, 0x080BC168u, 0x08010F60u };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) return 0u;
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) == 0u && (u32)(st >> 2) < 3u) {
        target = kTable[st >> 2];
        if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    }
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080BC340 / BM 0x080BC34C — BN4_ROLL_PRE: clears dead summon ptrs at +0x60/+0x64. */
void RomGbaRollPre(u8 *ewram, u32 actorAddr) {
    u32 p;
    if (!ewram || !ew_ok(actorAddr + 0x60u, 8u, 4u)) return;
    p = ew_r32(ewram, actorAddr + 0x60u);
    if (p != 0u && ew_ok(p + 0x24u, 2u, 2u)) {
        if (ew_r16(ewram, p + 0x24u) == 0u) {
            ew_w32(ewram, actorAddr + 0x60u, 0u);
        }
    }
    p = ew_r32(ewram, actorAddr + 0x64u);
    if (p != 0u && ew_ok(p + 0x24u, 2u, 2u)) {
        if (ew_r16(ewram, p + 0x24u) == 0u) {
            ew_w32(ewram, actorAddr + 0x64u, 0u);
        }
    }
}

/* RS 0x080BC168 / BM 0x080BC174 — Roll_Update: Pre -> NaviPrestep -> NaviRunner -> Present. */
void RomGbaRollUpdate(u8 *ewram, u32 actorAddr,
                      const struct RomGbaNaviBoss2Cbs *cbs) {
    RomGbaRollPre(ewram, actorAddr);
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080BC184u);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080BC1B4 / BM 0x080BC1C0 — Roll_State1: clears [actor+6], delegates to generic state 1. */
void RomGbaRollState1(u8 *ewram, u32 actorAddr,
                      const struct RomGbaNaviBoss2Cbs *cbs) {
    if (!ewram || !ew_ok(actorAddr + 6u, 1u, 1u)) return;
    ew_w8(ewram, actorAddr + 6u, 0u);
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x08010FA6u, actorAddr);
}

/* RS 0x080BC308 / BM 0x080BC314 — Roll_State2: zeroes summons' HP on substate 0, then generic state 2. */
void RomGbaRollState2(u8 *ewram, u32 actorAddr,
                      const struct RomGbaNaviBoss2Cbs *cbs) {
    if (!ewram || !ew_ok(actorAddr + 0x60u, 8u, 4u)) return;
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        u32 p0 = ew_r32(ewram, actorAddr + 0x60u);
        u32 p1 = ew_r32(ewram, actorAddr + 0x64u);
        if (p0 != 0u && ew_ok(p0 + 0x24u, 2u, 2u)) ew_w16(ewram, p0 + 0x24u, 0u);
        if (p1 != 0u && ew_ok(p1 + 0x24u, 2u, 2u)) ew_w16(ewram, p1 + 0x24u, 0u);
    }
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x08010D4Cu, actorAddr);
}

/* RS 0x080BC328 / BM 0x080BC334 — Roll_FindFreeSummonSlot: returns actor+0x60, actor+0x64, or 0. */
u32 RomGbaRollFindFreeSummonSlot(const u8 *ewram, u32 actorAddr) {
    if (!ewram || !ew_ok(actorAddr + 0x60u, 8u, 4u)) return 0u;
    if (ew_r32(ewram, actorAddr + 0x60u) == 0u) return actorAddr + 0x60u;
    if (ew_r32(ewram, actorAddr + 0x64u) == 0u) return actorAddr + 0x64u;
    return 0u;
}

/* RS 0x080BC3B4 / BM 0x080BC3C0 — Roll_NextSummonEnemyId: cycles BN4_ROLL_SUMMONS[level]. */
u8 RomGbaRollNextSummonEnemyId(u8 *ewram, u32 actorAddr) {
    static const u8 kRow0[2] = { 1u, 0x01u };
    static const u8 kRow1[3] = { 2u, 0x02u, 0x0Eu };
    static const u8 kRow2[4] = { 3u, 0x03u, 0x0Fu, 0x39u };
    static const u8 kRow3[4] = { 2u, 0x04u, 0x10u, 0x3Au };
    static const u8 *const kRows[4] = { kRow0, kRow1, kRow2, kRow3 };
    u8 lvl, idx, cnt, nextIdx;
    const u8 *row;

    if (!ewram || !ew_ok(actorAddr + 4u, 3u, 1u)) return 0u;
    lvl = ew_r8(ewram, actorAddr + 4u);
    if (lvl >= 4u) return 0u;
    row = kRows[lvl];
    idx = ew_r8(ewram, actorAddr + 6u);
    cnt = row[0];
    nextIdx = (u8)(idx + 1u);
    if ((s32)(u32)nextIdx >= (s32)(u32)cnt) nextIdx = 0u;
    ew_w8(ewram, actorAddr + 6u, nextIdx);
    if ((u32)(idx + 1u) < (lvl == 0u ? 2u : (lvl == 1u ? 3u : 4u))) {
        return row[idx + 1u];
    }
    return 0u;
}

/* RS 0x080BC35E / BM 0x080BC36A — Roll_PickMovePanel: picks free panel on opponent's row. */
u8 RomGbaRollPickMovePanel(const u8 *ewram, u32 actorAddr,
                           const struct RomGbaNaviBoss2Cbs *cbs,
                           u8 *outCol, u8 *outRow) {
    static const u32 kMasks[2][2] = {
        { 0x00000010u, 0x0F8800A0u },
        { 0x00000030u, 0x0F880080u }
    };
    u32 opp;
    u8 side, oppRow, buf[24];
    u32 count;

    if (outCol) *outCol = 0u;
    if (outRow) *outRow = 0u;
    if (!ewram || !cbs || !cbs->find_player || !cbs->free_panels_row) return 0u;
    side = ew_r8(ewram, actorAddr + 0x16u);
    opp = cbs->find_player(cbs->ctx, (u8)(side ^ 1u));
    if (opp == 0u || !ew_ok(opp + 0x13u, 1u, 1u)) return 0u;
    oppRow = ew_r8(ewram, opp + 0x13u);
    count = cbs->free_panels_row(cbs->ctx, oppRow,
                                 kMasks[side & 1u][0], kMasks[side & 1u][1], buf);
    if (count == 0u) return 0u;
    {
        u32 rng = cbs->rng ? cbs->rng(cbs->ctx) : 0u;
        u8 packed = buf[rng % count];
        u8 col = (u8)(packed & 7u);
        u8 row = (u8)(packed >> 4);
        if (outCol) *outCol = col;
        if (outRow) *outRow = row;
        return col;
    }
}

/* RS 0x080BC1C0 / BM 0x080BC1CC — Roll_Decision (dispatches sub_080BC1E8/298/2D0). */
void RomGbaRollDecision(u8 *ewram, u32 actorAddr,
                        const u8 *rom, u32 romSize,
                        const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kRngTbl[16] = {
        0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
        0u, 0u, 1u, 1u, 1u, 1u, 1u, 1u
    };
    static const u8 kWhipWait[4] = { 0x1Eu, 0x19u, 0x14u, 0x0Fu };
    static const u8 kWhipDmg[4]  = { 0x0Au, 0x14u, 0x28u, 0x46u };
    static const u8 kArrowKind[4] = { 6u, 7u, 8u, 9u };
    static const u8 kArrowDmg[4]  = { 0x1Eu, 0x3Cu, 0x78u, 0xC8u };
    u32 r6, r7;
    u8 phase;

    if (!b2_ai_ptrs(ewram, actorAddr, &r6, &r7)) return;
    phase = ew_r8(ewram, r6 + 0u);

    if (phase == 0u) {
        u8 sub = ew_r8(ewram, r6 + 1u);
        if (sub == 0u) {
            /* sub_080BC204 */
            u8 cnt8 = ew_r8(ewram, r6 + 8u);
            if ((s32)(u32)cnt8 < 2) {
                ew_w8(ewram, r6 + 8u, (u8)(cnt8 + 1u));
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 9u);
            } else {
                u8 cnt9 = ew_r8(ewram, r6 + 9u);
                if ((s32)(u32)cnt9 < 4) {
                    ew_w8(ewram, r6 + 8u, (u8)(cnt8 + 1u));
                    ew_w32(ewram, r7 + 0x1Cu, 0x080BC35Fu); /* sub_080BC35E | 1 */
                    if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Bu);
                    ew_w8(ewram, r6 + 1u, 4u);
                } else {
                    u32 slot;
                    ew_w8(ewram, r6 + 8u, 0u);
                    ew_w8(ewram, r6 + 9u, 0u);
                    slot = RomGbaRollFindFreeSummonSlot(ewram, actorAddr);
                    if (slot != 0u) {
                        u8 eid = RomGbaRollNextSummonEnemyId(ewram, actorAddr);
                        ew_w32(ewram, r7 + 0x1Cu, slot);
                        ew_w8(ewram, r7 + 0x0Cu, eid);
                        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Au);
                    }
                }
            }
        } else if (sub == 4u) {
            /* sub_080BC252 */
            ew_w8(ewram, r6 + 1u, 0u);
            ew_w8(ewram, r6 + 8u, 0u);
            ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
            if (ew_r8(ewram, r7 + 0x1Au) != 0u) {
                u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 0u;
                u8 v = b2_rom_u8(rom, romSize, 0x080BC288u, rng, kRngTbl, 16u);
                if (v == 0u) {
                    ew_w8(ewram, r6 + 0u, 8u);
                    return;
                }
            }
            ew_w8(ewram, r6 + 0u, 4u);
        }
    } else if (phase == 4u) {
        /* sub_080BC298: Roll Whip -> action 7 */
        u8 lvl = ew_r8(ewram, actorAddr + 4u);
        ew_w8(ewram, r7 + 5u, 0u);
        ew_w16(ewram, r7 + 0x12u, b2_rom_u8(rom, romSize, 0x080BC2C8u, lvl, kWhipWait, 4u));
        ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080BC2CCu, lvl, kWhipDmg, 4u));
        ew_w16(ewram, r7 + 0x0Au, 0x0Au);
        ew_w16(ewram, r7 + 6u, 0u);
        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
        ew_w8(ewram, r6 + 0u, 0u);
    } else if (phase == 8u) {
        /* sub_080BC2D0: Roll Arrow -> action 8 */
        u8 lvl = ew_r8(ewram, actorAddr + 4u);
        ew_w8(ewram, r7 + 5u, 0u);
        ew_w16(ewram, r7 + 0x0Cu, b2_rom_u8(rom, romSize, 0x080BC300u, lvl, kArrowKind, 4u));
        ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080BC304u, lvl, kArrowDmg, 4u));
        ew_w16(ewram, r7 + 0x0Au, 0x28u);
        ew_w16(ewram, r7 + 6u, 0u);
        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
        ew_w8(ewram, r6 + 0u, 0u);
    }
}

/* RS 0x080EFF98 / BM 0x080EFFA4 — Roll_PickWhipPanel: picks target panel in front of opponent. */
u8 RomGbaRollPickWhipPanel(const u8 *ewram, u32 actorAddr,
                           const struct RomGbaNaviBoss2Cbs *cbs,
                           u8 *outCol, u8 *outRow) {
    u32 opp;
    u8 side;
    s32 dir, tcol, trow;

    if (outCol) *outCol = 0u;
    if (outRow) *outRow = 0u;
    if (!ewram || !cbs || !cbs->find_player) return 0u;
    side = ew_r8(ewram, actorAddr + 0x16u);
    opp = cbs->find_player(cbs->ctx, (u8)(side ^ 1u));
    if (opp == 0u || !ew_ok(opp + 0x12u, 2u, 1u)) return 0u;
    dir = cbs->facing_dir ? cbs->facing_dir(cbs->ctx, actorAddr) : 1;
    tcol = (s32)ew_r8(ewram, opp + 0x12u) - dir;
    trow = (s32)ew_r8(ewram, opp + 0x13u);
    if (((cbs->get_status ? cbs->get_status(cbs->ctx, actorAddr) : 0u) & 0x0000A000u) == 0u) {
        if (cbs->check_panel &&
            cbs->check_panel(cbs->ctx, (u8)tcol, (u8)trow, 0x10u, 0x0F880080u)) {
            if (outCol) *outCol = (u8)tcol;
            if (outRow) *outRow = (u8)trow;
            return (u8)tcol;
        }
        return 0u;
    } else {
        u8 buf[24];
        u32 cnt = 0u;
        if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, (u8)tcol, (u8)trow);
        if (cbs->free_panels_all) {
            cnt = cbs->free_panels_all(cbs->ctx, 0x10u, 0x0F880080u, buf);
        }
        if (cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, (u8)tcol, (u8)trow);
        if (cnt == 0u) return 0u;
        {
            u32 rng = cbs->rng ? cbs->rng(cbs->ctx) : 0u;
            u8 packed = buf[rng % cnt];
            u8 col = (u8)(packed & 7u);
            u8 row = (u8)(packed >> 4);
            if (outCol) *outCol = col;
            if (outRow) *outRow = row;
            return col;
        }
    }
}

/* RS 0x080F0012 / BM 0x080F001E — Roll_PickDodgePanel (preserves ROM lsls r0,#2 quirk on fallback). */
void RomGbaRollPickDodgePanel(const u8 *ewram, u32 actorAddr,
                              const struct RomGbaNaviBoss2Cbs *cbs,
                              u8 *outCol, u8 *outRow) {
    static const u32 kTable[4] = {
        0x00000010u, 0x0F8800A0u,
        0x00000030u, 0x0F880080u
    };
    u8 side, row, buf[24];
    u32 cnt = 0u;

    if (!ewram) return;
    side = ew_r8(ewram, actorAddr + 0x16u);
    row = ew_r8(ewram, actorAddr + 0x13u);
    if (cbs && cbs->free_panels_other_rows) {
        u32 idx = (u32)(side & 1u) * 2u;
        cnt = cbs->free_panels_other_rows(cbs->ctx, row, kTable[idx], kTable[idx + 1u], buf);
    }
    if (cnt == 0u && cbs && cbs->free_panels_row) {
        /* ROM quirk: lsls r0, #2 indexes word +1 for side 1 (want=0x0F8800A0, refuse=0x30). */
        u32 widx = (u32)(side & 1u);
        cnt = cbs->free_panels_row(cbs->ctx, row, kTable[widx], kTable[widx + 1u], buf);
    }
    if (cnt == 0u) {
        if (outCol) *outCol = ew_r8(ewram, actorAddr + 0x12u);
        if (outRow) *outRow = ew_r8(ewram, actorAddr + 0x13u);
        return;
    }
    {
        u32 rng = (cbs && cbs->rng) ? cbs->rng(cbs->ctx) : 0u;
        u8 packed = buf[rng % cnt];
        if (outCol) *outCol = (u8)(packed & 7u);
        if (outRow) *outRow = (u8)(packed >> 4);
    }
}

/* RS 0x080F0078 / BM 0x080F0084 — Roll_CheckPlayerSameRow: 1 if not blind/confuse & same row. */
u32 RomGbaRollCheckPlayerSameRow(const u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 st, opp;
    if (!ewram || !cbs) return 0u;
    st = cbs->get_status ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    if ((st & 0x0000A000u) != 0u) return 0u;
    if (!cbs->find_player) return 0u;
    opp = cbs->find_player(cbs->ctx, (u8)(ew_r8(ewram, actorAddr + 0x16u) ^ 1u));
    if (opp == 0u || !ew_ok(opp + 0x13u, 1u, 1u)) return 0u;
    return (ew_r8(ewram, actorAddr + 0x13u) == ew_r8(ewram, opp + 0x13u)) ? 1u : 0u;
}

/* RS 0x080EF87C / BM 0x080EF888 — Roll state 7 executor (Roll Whip, 8 substates). */
void RomGbaRollExecWhip(u8 *ewram, u32 actorAddr,
                        const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kHitFlags[3] = { 1u, 1u, 3u };
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = 0u, row = 0u;
            if (!cbs || !cbs->can_move || !cbs->can_move(cbs->ctx, actorAddr)) {
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                return;
            }
            if (!RomGbaRollPickWhipPanel(ewram, actorAddr, cbs, &col, &row)) {
                if (cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                return;
            }
            ew_w8(ewram, r7 + 0x16u, col);
            ew_w8(ewram, r7 + 0x17u, row);
            ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x12u));
            ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x13u));
            if (cbs->reserve_panel) {
                cbs->reserve_panel(cbs->ctx, actorAddr,
                                   ew_r8(ewram, actorAddr + 0x14u),
                                   ew_r8(ewram, actorAddr + 0x15u));
            }
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            if (cbs->set_status_bits) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x16);
                cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            }
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, r7 + 0x16u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, r7 + 0x17u));
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x12u) - 1;
            ew_w16(ewram, r7 + 0x12u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Au);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            ew_w16(ewram, r7 + 0x10u, 6u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                ew_w32(ewram, r7 + 0x20u, 0u);
                ew_w16(ewram, r7 + 0u, 0x10u);
            }
        }
    } else if (sub == 0x10u) {
        u32 tick = ew_r32(ewram, r7 + 0x20u);
        if ((tick & 7u) == 0u && cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x131u);
        ew_w32(ewram, r7 + 0x20u, tick + 1u);
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            if (cbs && cbs->spawn_obj) cbs->spawn_obj(cbs->ctx, 0x080CD6E0u, actorAddr, 7u, actorAddr + 0x4Cu, 0u, 0u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x12u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                u16 hitIdx = ew_r16(ewram, r7 + 0x12u);
                s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : 1;
                u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
                u8 row = ew_r8(ewram, actorAddr + 0x13u);
                ew_w16(ewram, r7 + 0x10u, 0x0Fu);
                if (cbs && cbs->spawn_obj) {
                    u32 flags = (hitIdx < 3u) ? kHitFlags[hitIdx] : 0u;
                    cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr,
                                   ((u32)col) | ((u32)row << 8) | ((u32)ew_r8(ewram, r7 + 2u) << 16),
                                   0x00100000u, 0x04050001u, ew_r32(ewram, r7 + 8u), flags);
                }
                hitIdx = (u16)(hitIdx + 1u);
                ew_w16(ewram, r7 + 0x12u, hitIdx);
                if ((s32)(u32)hitIdx >= 3) {
                    ew_w32(ewram, actorAddr + 0x4Cu, 0u);
                    ew_w16(ewram, r7 + 0u, 0x14u);
                }
            }
        }
    } else if (sub == 0x14u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x18u);
        }
    } else if (sub == 0x18u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 0x1Cu);
            }
        }
    } else if (sub == 0x1Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x12u) - 1;
            ew_w16(ewram, r7 + 0x12u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080EFA9A / BM 0x080EFAA6 — Roll state 8 executor (Roll Arrow, 3 substates). */
void RomGbaRollExecArrow(u8 *ewram, u32 actorAddr,
                         const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x0Au);
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x16);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : 1;
            u32 x = ew_r32(ewram, actorAddr + 0x34u) + (u32)((dir * 8) << 16);
            u32 y = (u32)((s32)(u32)ew_r16(ewram, actorAddr + 0x3Au) - 1) << 16;
            ew_w16(ewram, r7 + 0x10u, 6u);
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080CE80Eu, actorAddr, x, y, 0x00240000u,
                               ew_r32(ewram, r7 + 0x0Cu), ew_r32(ewram, r7 + 8u));
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x132u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 8u);
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080EFB60 / BM 0x080EFB6C — Roll state 9 executor (Wait & Dodge-Warp, 6 substates). */
void RomGbaRollExecWaitDodge(u8 *ewram, u32 actorAddr,
                             const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = 0u, row = 0u;
            if (!cbs || !cbs->can_move || !cbs->can_move(cbs->ctx, actorAddr)) {
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                return;
            }
            RomGbaRollPickDodgePanel(ewram, actorAddr, cbs, &col, &row);
            ew_w8(ewram, actorAddr + 0x14u, col);
            ew_w8(ewram, actorAddr + 0x15u, row);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (RomGbaRollCheckPlayerSameRow(ewram, actorAddr, cbs)) {
            ew_w16(ewram, r7 + 0u, 0x0Cu);
            return;
        }
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x2Du);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = 0u, row = 0u;
            if (!cbs || !cbs->can_move || !cbs->can_move(cbs->ctx, actorAddr)) {
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                return;
            }
            RomGbaRollPickDodgePanel(ewram, actorAddr, cbs, &col, &row);
            ew_w8(ewram, actorAddr + 0x14u, col);
            ew_w8(ewram, actorAddr + 0x15u, row);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs->hide_collision) cbs->hide_collision(cbs->ctx, actorAddr);
            ew_w16(ewram, r7 + 0x10u, 0x0Fu);
            ew_w8(ewram, actorAddr + 0x10u, 0x0Fu);
            if (cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080E3AD8u, actorAddr,
                               ew_r32(ewram, actorAddr + 0x34u),
                               ew_r32(ewram, actorAddr + 0x38u),
                               ew_r32(ewram, actorAddr + 0x3Cu) + 0x00180000u, 0u, 0u);
            }
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x96u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x10u);
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            if (cbs && cbs->show_collision) cbs->show_collision(cbs->ctx, actorAddr, 1u);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 0x14u);
            }
        }
    } else if (sub == 0x14u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x32u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080EFD06 / BM 0x080EFD12 — Roll state 10 executor (Summon Virus, 7 substates). */
void RomGbaRollExecSummon(u8 *ewram, u32 actorAddr,
                          const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x12u);
            u8 row = ew_r8(ewram, actorAddr + 0x13u);
            if (cbs && cbs->pick_panel) cbs->pick_panel(cbs->ctx, 0x080F00A4u, actorAddr, &col, &row);
            ew_w8(ewram, actorAddr + 0x14u, col);
            ew_w8(ewram, actorAddr + 0x15u, row);
            if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x0Fu);
            ew_w8(ewram, actorAddr + 0x10u, 0x0Fu);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080E3AD8u, actorAddr,
                               ew_r32(ewram, actorAddr + 0x34u),
                               ew_r32(ewram, actorAddr + 0x38u),
                               ew_r32(ewram, actorAddr + 0x3Cu) + 0x00180000u, 0u, 0u);
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x96u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                u8 col = ew_r8(ewram, actorAddr + 0x12u);
                u8 row = ew_r8(ewram, actorAddr + 0x13u);
                ew_w8(ewram, actorAddr + 0x14u, col);
                ew_w8(ewram, actorAddr + 0x15u, row);
                if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
                if (cbs && cbs->hide_collision) cbs->hide_collision(cbs->ctx, actorAddr);
                ew_w16(ewram, r7 + 0u, 0x0Cu);
            }
        }
    } else if (sub == 0x0Cu) {
        ew_w8(ewram, actorAddr + 0u, (u8)(ew_r8(ewram, actorAddr + 0u) & ~2u));
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x0Au);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                u32 spawned = 0u;
                u32 slotPtr = ew_r32(ewram, r7 + 0x1Cu);
                if (cbs && cbs->spawn_enemy) {
                    spawned = cbs->spawn_enemy(cbs->ctx, actorAddr, ew_r8(ewram, r7 + 0x0Cu));
                }
                if (slotPtr != 0u && ew_ok(slotPtr, 4u, 4u)) {
                    ew_w32(ewram, slotPtr, spawned);
                }
                ew_w16(ewram, r7 + 0u, 0x10u);
            }
        }
    } else if (sub == 0x10u) {
        ew_w8(ewram, actorAddr + 0u, (u8)(ew_r8(ewram, actorAddr + 0u) & ~2u));
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x3Cu);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x14u);
        }
    } else if (sub == 0x14u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            if (cbs && cbs->show_collision) cbs->show_collision(cbs->ctx, actorAddr, 1u);
            if (cbs && cbs->unreserve_panel) {
                cbs->unreserve_panel(cbs->ctx, actorAddr,
                                     ew_r8(ewram, actorAddr + 0x14u),
                                     ew_r8(ewram, actorAddr + 0x15u));
            }
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080E3AD8u, actorAddr,
                               ew_r32(ewram, actorAddr + 0x34u),
                               ew_r32(ewram, actorAddr + 0x38u),
                               ew_r32(ewram, actorAddr + 0x3Cu) + 0x00180000u, 0u, 0u);
            }
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x18u);
        }
    } else if (sub == 0x18u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080EFEC8 / BM 0x080EFED4 — Roll state 11 executor (Move, preserves beq _080EFF60 quirk). */
void RomGbaRollExecMove(u8 *ewram, u32 actorAddr,
                        const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u32 picker = ew_r32(ewram, r7 + 0x1Cu);
            u8 col = 0u, row = 0u;
            if (cbs && cbs->pick_panel) cbs->pick_panel(cbs->ctx, picker, actorAddr, &col, &row);
            if (col == 0u) {
                /* ROM quirk: branches directly to _080EFF60 (substate 4 timer decrement). */
                s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)t);
                if (t <= 0) {
                    if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                    ew_w16(ewram, r7 + 0u, 8u);
                }
                return;
            }
            ew_w8(ewram, actorAddr + 0x14u, col);
            ew_w8(ewram, actorAddr + 0x15u, row);
            if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 0x1Au, 1u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, (u16)ew_r8(ewram, r7 + 0x18u));
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* ============================================================================
 * 2. WindMan (T1 0x30, IDs 0x88..0x8B, HP 800/1200/1500/1800, BM = RS + 0x0C)
 * ============================================================================ */

/* RS 0x080C3234 / BM 0x080C3240 — BN4_WINDMAN type routine (dying = 0x0801052C). */
u32 RomGbaWindManTypeRoutine(const u8 *ewram, u32 actorAddr,
                             const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kTable[3] = { 0x080C3258u, 0x080C32DEu, 0x0801052Cu };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) return 0u;
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) == 0u && (u32)(st >> 2) < 3u) {
        target = kTable[st >> 2];
        if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    }
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C32DE / BM 0x080C32EA — WindMan_Update. */
void RomGbaWindManUpdate(u8 *ewram, u32 actorAddr,
                         const struct RomGbaNaviBoss2Cbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080C32F4u);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C3320 / BM 0x080C332C — WindMan_State3: ends wind obj if [actor+0x60]!=0, then generic state 3. */
void RomGbaWindManState3(u8 *ewram, u32 actorAddr,
                         const struct RomGbaNaviBoss2Cbs *cbs) {
    if (!ewram || !ew_ok(actorAddr + 0x60u, 4u, 4u)) return;
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        u32 wind = ew_r32(ewram, actorAddr + 0x60u);
        if (wind != 0u) {
            if (cbs && cbs->wind_end) cbs->wind_end(cbs->ctx, wind);
            ew_w32(ewram, actorAddr + 0x60u, 0u);
        }
    }
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x08010E88u, actorAddr);
}

/* RS 0x080C333C / BM 0x080C3348 — WindMan_State4: ends wind obj if [actor+0x60]!=0, then generic state 4. */
void RomGbaWindManState4(u8 *ewram, u32 actorAddr,
                         const struct RomGbaNaviBoss2Cbs *cbs) {
    if (!ewram || !ew_ok(actorAddr + 0x60u, 4u, 4u)) return;
    if (ew_r8(ewram, actorAddr + 0x0Au) == 0u) {
        u32 wind = ew_r32(ewram, actorAddr + 0x60u);
        if (wind != 0u) {
            if (cbs && cbs->wind_end) cbs->wind_end(cbs->ctx, wind);
            ew_w32(ewram, actorAddr + 0x60u, 0u);
        }
    }
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x08010F08u, actorAddr);
}

/* RS 0x080C3358 / BM 0x080C3364 — WindMan_Decision (dispatches 0/4/8/C + ensures wind object). */
void RomGbaWindManDecision(u8 *ewram, u32 actorAddr,
                           const u8 *rom, u32 romSize,
                           const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kMoveThresh[4] = { 5u, 6u, 7u, 8u };
    static const u8 kMoveWait[4]   = { 0x3Cu, 0x32u, 0x28u, 0x1Eu };
    static const u8 kAtkWait[4]    = { 0x5Au, 0x41u, 0x32u, 0x28u };
    static const u8 kAtkDmg[4]     = { 0x28u, 0x50u, 0x78u, 0xC8u };
    static const u16 kTornCfg[4]   = { 0x4012u, 0x480Fu, 0x500Cu, 0x600Cu };
    static const u8 kPropSpd[4]    = { 0x10u, 0x18u, 0x20u, 0x30u };
    u32 r6, r7;
    u8 phase, lvl;

    if (!b2_ai_ptrs(ewram, actorAddr, &r6, &r7)) return;
    phase = ew_r8(ewram, r6 + 0u);
    lvl = ew_r8(ewram, actorAddr + 4u);

    if (phase == 0u) {
        /* sub_080C3390 */
        u8 cnt8 = ew_r8(ewram, r6 + 8u);
        if ((s32)(u32)cnt8 < 3) {
            u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 0u;
            u8 thresh = b2_rom_u8(rom, romSize, 0x080C3414u, lvl, kMoveThresh, 4u);
            if ((s32)rng < (s32)(u32)thresh) {
                ew_w8(ewram, r6 + 8u, (u8)(cnt8 + 1u));
                ew_w8(ewram, r6 + 0u, 4u);
                ew_w16(ewram, r6 + 2u, 0u);
            } else {
                u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
                u8 extra = 0u;
                int inc = 1;
                if ((st & 0x0000A000u) != 0u) {
                    extra = 0x1Eu;
                    u32 r2 = (cbs && cbs->rng) ? cbs->rng(cbs->ctx) : 0u;
                    if (((r2 >> 4) & 1u) == 0u) inc = 0;
                }
                if (inc) ew_w8(ewram, r6 + 8u, (u8)(cnt8 + 1u));
                {
                    u8 baseW = b2_rom_u8(rom, romSize, 0x080C3418u, lvl, kMoveWait, 4u);
                    ew_w8(ewram, r7 + 0x18u, (u8)(extra + baseW));
                }
                ew_w32(ewram, r7 + 0x1Cu, 0x080F0EA7u); /* sub_080F0EA6 | 1 */
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
            }
        } else {
            u8 cnt9 = ew_r8(ewram, r6 + 9u);
            ew_w8(ewram, r6 + 8u, 0u);
            if ((s32)(u32)cnt9 < 2) {
                ew_w8(ewram, r6 + 9u, (u8)(cnt9 + 1u));
                ew_w8(ewram, r6 + 0u, 8u);
            } else {
                ew_w8(ewram, r6 + 9u, 0u);
                ew_w8(ewram, r6 + 0u, 0x0Cu);
            }
            ew_w16(ewram, r6 + 2u, 0u);
        }
    } else if (phase == 4u) {
        /* sub_080C341C: Tornado -> move (7), then Tornado (8) */
        if (ew_r8(ewram, r6 + 2u) == 0u) {
            ew_w8(ewram, r7 + 0x18u, b2_rom_u8(rom, romSize, 0x080C3494u, lvl, kAtkWait, 4u));
            ew_w32(ewram, r7 + 0x1Cu, 0x080F0EA7u);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
            ew_w8(ewram, r6 + 2u, 4u);
        } else {
            u8 waves = 1u;
            u16 hp = ew_r16(ewram, actorAddr + 0x24u);
            u16 maxHp = ew_r16(ewram, actorAddr + 0x26u);
            ew_w8(ewram, r6 + 0u, 0u);
            if ((s32)(u32)hp <= (s32)(u32)(maxHp >> 1)) {
                u32 rng = (cbs && cbs->rng) ? cbs->rng(cbs->ctx) : 0u;
                if ((rng & 2u) != 0u) waves = 3u;
            }
            ew_w8(ewram, r7 + 0x0Eu, waves);
            ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080C3488u, lvl, kAtkDmg, 4u));
            ew_w16(ewram, r7 + 0x0Au, 0x1Eu);
            ew_w16(ewram, r7 + 0x0Cu, b2_rom_u16(rom, romSize, 0x080C348Cu, (u32)lvl * 2u, kTornCfg, 4u));
            ew_w32(ewram, r7 + 0x1Cu, actorAddr + 0x60u);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
        }
    } else if (phase == 8u) {
        /* sub_080C3498: Propeller -> move (7), then Propeller (9) */
        if (ew_r8(ewram, r6 + 2u) == 0u) {
            ew_w8(ewram, r7 + 0x18u, b2_rom_u8(rom, romSize, 0x080C34F0u, lvl, kAtkWait, 4u));
            ew_w32(ewram, r7 + 0x1Cu, 0x080F0EA7u);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
            ew_w8(ewram, r6 + 2u, 4u);
        } else {
            ew_w8(ewram, r6 + 0u, 0u);
            ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080C34E8u, lvl, kAtkDmg, 4u));
            ew_w8(ewram, r7 + 0x0Du, b2_rom_u8(rom, romSize, 0x080C34ECu, lvl, kPropSpd, 4u));
            ew_w16(ewram, r7 + 0x0Au, 0x1Eu);
            ew_w32(ewram, r7 + 0x1Cu, actorAddr + 0x60u);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 9u);
        }
    } else if (phase == 0x0Cu) {
        /* sub_080C34F4: Wind Racket -> move (7) with picker 0x080F0F1C, then Racket (0xA) */
        if (ew_r8(ewram, r6 + 2u) == 0u) {
            ew_w8(ewram, r7 + 0x18u, b2_rom_u8(rom, romSize, 0x080C3544u, lvl, kAtkWait, 4u));
            ew_w32(ewram, r7 + 0x1Cu, 0x080F0F1Du); /* sub_080F0F1C | 1 */
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
            ew_w8(ewram, r6 + 2u, 4u);
        } else {
            ew_w8(ewram, r6 + 0u, 0u);
            if (ew_r8(ewram, r7 + 0x1Au) != 0u) {
                ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080C3540u, lvl, kAtkDmg, 4u));
                ew_w16(ewram, r7 + 0x0Au, 0x1Eu);
                ew_w32(ewram, r7 + 0x1Cu, actorAddr + 0x60u);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Au);
            }
        }
    }

    if (ew_r32(ewram, actorAddr + 0x60u) == 0u && cbs && cbs->wind_spawn) {
        ew_w32(ewram, actorAddr + 0x60u, cbs->wind_spawn(cbs->ctx, actorAddr, 0u));
    }
}

/* RS 0x080F0AF8 / BM 0x080F0B04 — WindMan state 7 executor (Move, 3 substates). */
void RomGbaWindManExecMove(u8 *ewram, u32 actorAddr,
                           const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u32 picker = ew_r32(ewram, r7 + 0x1Cu);
            u8 col = 0u, row = 0u;
            if (!cbs || !cbs->can_move || !cbs->can_move(cbs->ctx, actorAddr)) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                return;
            }
            if (cbs->pick_panel) cbs->pick_panel(cbs->ctx, picker, actorAddr, &col, &row);
            if (col == 0u) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                return;
            }
            ew_w8(ewram, actorAddr + 0x14u, col);
            ew_w8(ewram, actorAddr + 0x15u, row);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 0x1Au, 1u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, (u16)ew_r8(ewram, r7 + 0x18u));
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F0BCE / BM 0x080F0BDA — WindMan state 8 executor (Tornado waves, 3 substates). */
void RomGbaWindManExecTornado(u8 *ewram, u32 actorAddr,
                              const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        u32 slot = ew_r32(ewram, r7 + 0x1Cu);
        if (slot != 0u && ew_ok(slot, 4u, 4u)) {
            u32 old = ew_r32(ewram, slot);
            if (old != 0u && cbs && cbs->wind_end) cbs->wind_end(cbs->ctx, old);
        }
        {
            u32 w = (cbs && cbs->wind_spawn) ? cbs->wind_spawn(cbs->ctx, actorAddr, 0u) : 0u;
            if (slot != 0u && ew_ok(slot, 4u, 4u)) ew_w32(ewram, slot, w);
        }
        ew_w32(ewram, r7 + 0x10u, 0u);
        ew_w16(ewram, r7 + 0u, 4u);
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w32(ewram, r7 + 0x20u, 0x00030201u);
            if (cbs && cbs->shuffle_bytes) cbs->shuffle_bytes(cbs->ctx, r7 + 0x20u, 3u, 3u);
            ew_w16(ewram, r7 + 0x12u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) {
                u16 idx = ew_r16(ewram, r7 + 0x12u);
                u8 row = ew_r8(ewram, r7 + 0x20u + (idx & 3u));
                ew_w16(ewram, r7 + 0x10u, (u16)ew_r8(ewram, r7 + 0x0Cu));
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080D9DB2u, actorAddr,
                                   ((u32)row) | ((u32)ew_r8(ewram, r7 + 2u) << 8),
                                   0x00100000u, (u32)ew_r8(ewram, r7 + 0x0Du),
                                   ew_r32(ewram, r7 + 8u), 0u);
                }
                idx = (u16)(idx + 1u);
                ew_w16(ewram, r7 + 0x12u, idx);
                if ((s32)(u32)idx >= 3) {
                    s32 rem;
                    ew_w8(ewram, r7 + 1u, 0u);
                    rem = (s32)(u32)ew_r8(ewram, r7 + 0x0Eu) - 1;
                    ew_w8(ewram, r7 + 0x0Eu, (u8)rem);
                    if (rem <= 0) ew_w16(ewram, r7 + 0u, 8u);
                }
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x3Cu);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F0C9E / BM 0x080F0CAA — WindMan state 9 executor (Propeller Bomb x2, 4 substates). */
void RomGbaWindManExecPropeller(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u32 slot = ew_r32(ewram, r7 + 0x1Cu);
            u32 dir = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 1u) : 0u;
            if (slot != 0u && ew_ok(slot, 4u, 4u)) {
                u32 old = ew_r32(ewram, slot);
                if (old != 0u && cbs && cbs->wind_end) cbs->wind_end(cbs->ctx, old);
            }
            {
                u32 w = (cbs && cbs->wind_spawn) ? cbs->wind_spawn(cbs->ctx, actorAddr, dir) : 0u;
                if (slot != 0u && ew_ok(slot, 4u, 4u)) ew_w32(ewram, slot, w);
            }
            ew_w32(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u || sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            if (sub == 4u && cbs && cbs->set_counter_window) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            }
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 7u) {
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) {
                s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : 1;
                u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
                u8 row = ew_r8(ewram, actorAddr + 0x13u);
                u32 spdParam = ((u32)ew_r8(ewram, r7 + 0x0Du) << 8) | (sub == 8u ? 1u : 0u);
                u32 zParam = (sub == 4u) ? 0x00140000u : 0x00100000u;
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080DA1F6u, actorAddr,
                                   ((u32)col) | ((u32)row << 8) | ((u32)ew_r8(ewram, r7 + 2u) << 16),
                                   zParam, spdParam, ew_r32(ewram, r7 + 8u), 0u);
                }
                ew_w16(ewram, r7 + 0u, (u16)(sub + 4u));
            }
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x28u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) {
                ew_w8(ewram, actorAddr + 0x10u, 0u);
                ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
            }
        }
    }
}

/* RS 0x080F0DC4 / BM 0x080F0DD0 — WindMan state 10 executor (Wind Racket x3, 4 substates). */
void RomGbaWindManExecWindRacket(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        u32 slot = ew_r32(ewram, r7 + 0x1Cu);
        if (slot != 0u && ew_ok(slot, 4u, 4u)) {
            u32 old = ew_r32(ewram, slot);
            if (old != 0u && cbs && cbs->wind_end) cbs->wind_end(cbs->ctx, old);
        }
        {
            u32 w = (cbs && cbs->wind_spawn) ? cbs->wind_spawn(cbs->ctx, actorAddr, 1u) : 0u;
            if (slot != 0u && ew_ok(slot, 4u, 4u)) ew_w32(ewram, slot, w);
        }
        ew_w32(ewram, r7 + 0x10u, 0x32u);
        ew_w16(ewram, r7 + 0x12u, 3u);
        ew_w16(ewram, r7 + 0u, 4u);
    } else if (sub == 4u) {
        s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) ew_w16(ewram, r7 + 0u, 8u);
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x10u);
            ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            ew_w16(ewram, r7 + 0x10u, 0x0Fu);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 0x0Au) {
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : 1;
            u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
            u8 row = ew_r8(ewram, actorAddr + 0x13u);
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080DA690u, actorAddr,
                               ((u32)col) | ((u32)row << 8) | ((u32)ew_r8(ewram, r7 + 2u) << 16),
                               0u, 0u, ew_r32(ewram, r7 + 8u), 0u);
            }
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) {
                s32 rem = (s32)(u32)ew_r16(ewram, r7 + 0x12u) - 1;
                ew_w16(ewram, r7 + 0x12u, (u16)rem);
                if (rem > 0) {
                    ew_w16(ewram, r7 + 0x10u, 0x1Eu);
                    ew_w16(ewram, r7 + 0u, 4u);
                } else {
                    ew_w16(ewram, r7 + 0u, 0x0Cu);
                }
            }
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x32u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) {
                ew_w8(ewram, actorAddr + 0x10u, 0u);
                ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
            }
        }
    }
}

/* ============================================================================
 * 3. ThunderMan (T1 0x32, IDs 0x94..0x97, HP 800/1200/1600/2000, BM = RS + 0x0C)
 * ============================================================================ */

/* RS 0x080C37F4 / BM 0x080C3800 — BN4_THUNDERMAN type routine. */
u32 RomGbaThunderManTypeRoutine(const u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kTable[3] = { 0x080C3818u, 0x080C388Cu, 0x08010F60u };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) return 0u;
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) == 0u && (u32)(st >> 2) < 3u) {
        target = kTable[st >> 2];
        if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    }
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C388C / BM 0x080C3898 — ThunderMan_Update. */
void RomGbaThunderManUpdate(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss2Cbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080C38A4u);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C3966 / BM 0x080C3972 — ThunderMan_SetMoveDelay: 50 (row 2) or 30, +40 if status&0xA000. */
void RomGbaThunderManSetMoveDelay(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u16 delay = (ew_r8(ewram, actorAddr + 0x15u) == 2u) ? 0x32u : 0x1Eu;
    u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    if ((st & 0x0000A000u) != 0u) delay = (u16)(delay + 0x28u);
    ew_w16(ewram, r7 + 0x18u, delay);
}

/* RS 0x080C398C / BM 0x080C3998 — ThunderMan_PickMovePanel: picks back-column row, reserves, sets delay. */
u32 RomGbaThunderManPickMovePanel(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kRowChoice[24] = {
        2u, 3u, 3u, 3u, 2u, 3u, 3u, 3u,
        1u, 3u, 1u, 3u, 1u, 3u, 1u, 3u,
        1u, 2u, 1u, 1u, 1u, 2u, 1u, 1u
    };
    static const u8 kAltRow[12] = {
        0u, 0u, 3u, 2u, 0u, 3u, 0u, 1u,
        0u, 2u, 1u, 0u
    };
    static const u32 kMasks[2][2] = {
        { 0x00000010u, 0x0F8800A0u },
        { 0x00000030u, 0x0F880080u }
    };
    u32 st;
    if (!ewram || !cbs || !cbs->can_move_kin || !cbs->can_move_kin(cbs->ctx, actorAddr)) {
        return 0u;
    }
    st = cbs->get_status ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    if ((st & (1u << 0x0E)) == 0u) {
        u8 side = ew_r8(ewram, actorAddr + 0x16u);
        u8 curRow = ew_r8(ewram, actorAddr + 0x13u);
        u8 col = (side != 0u) ? 6u : 1u;
        u32 rng = cbs->rng ? (cbs->rng(cbs->ctx) & 7u) : 0u;
        u32 base = (curRow >= 1u && curRow <= 3u) ? (u32)(curRow - 1u) : 0u;
        u8 cands[3];
        u32 k;
        ew_w8(ewram, actorAddr + 0x14u, col);
        cands[0] = kRowChoice[base * 8u + rng];
        cands[1] = kAltRow[base * 4u + (cands[0] & 3u)];
        cands[2] = curRow;
        for (k = 0u; k < 3u; k++) {
            ew_w8(ewram, actorAddr + 0x15u, cands[k]);
            if (cbs->check_panel &&
                cbs->check_panel(cbs->ctx, col, cands[k],
                                 kMasks[side & 1u][0], kMasks[side & 1u][1])) {
                goto reserve;
            }
        }
    }
    ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x12u));
    ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x13u));
reserve:
    if (cbs->reserve_panel) {
        cbs->reserve_panel(cbs->ctx, actorAddr,
                           ew_r8(ewram, actorAddr + 0x14u),
                           ew_r8(ewram, actorAddr + 0x15u));
    }
    RomGbaThunderManSetMoveDelay(ewram, actorAddr, cbs);
    return 1u;
}

/* RS 0x080C3A44 / BM 0x080C3A50 — ThunderMan_PickLightningTarget: scans player's row cols 1..6. */
u32 RomGbaThunderManPickLightningTarget(u8 *ewram, u32 actorAddr,
                                        const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kMasks[2][2] = {
        { 0x00000010u, 0x0F8800A0u },
        { 0x00000030u, 0x0F880080u }
    };
    u32 r7;
    u8 row, side, k;
    if (!ewram || !cbs || !cbs->can_move || !cbs->can_move(cbs->ctx, actorAddr)) return 0u;
    r7 = b2_ai_r7(ewram, actorAddr);
    row = cbs->enemy_player_row ? cbs->enemy_player_row(cbs->ctx, actorAddr) : 2u;
    ew_w8(ewram, r7 + 0x17u, row);
    side = ew_r8(ewram, actorAddr + 0x16u);
    for (k = 1u; k < 7u; k++) {
        u8 col = (side != 0u) ? k : (u8)(7u - k);
        ew_w8(ewram, r7 + 0x16u, col);
        if (cbs->check_panel &&
            cbs->check_panel(cbs->ctx, col, row,
                             kMasks[side & 1u][0], kMasks[side & 1u][1])) {
            u8 sc = ew_r8(ewram, actorAddr + 0x12u);
            u8 sr = ew_r8(ewram, actorAddr + 0x13u);
            ew_w8(ewram, actorAddr + 0x14u, sc);
            ew_w8(ewram, actorAddr + 0x15u, sr);
            if (cbs->reserve_panel) {
                return cbs->reserve_panel(cbs->ctx, actorAddr, sc, sr);
            }
            return 1u;
        }
    }
    return 0u;
}

/* RS 0x080C3AA8 / BM 0x080C3AB4 — ThunderMan_SetupAttackDmg: stores dmg | (timer<<16) at [r7+8]. */
void RomGbaThunderManSetupAttackDmg(u8 *ewram, u32 actorAddr, u32 attackOff,
                                    const u8 *rom, u32 romSize) {
    static const u8 kDmg[8] = { 0x32u, 0x64u, 0x96u, 0xC8u, 0x32u, 0x64u, 0x96u, 0xC8u };
    static const u8 kTimer[2] = { 0x14u, 0x1Eu };
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 lvl = ew_r8(ewram, actorAddr + 4u);
    u8 dmg = b2_rom_u8(rom, romSize, 0x080C3ACCu, attackOff + lvl, kDmg, 8u);
    u8 tmr = b2_rom_u8(rom, romSize, 0x080C3AD8u, attackOff >> 2, kTimer, 2u);
    ew_w32(ewram, r7 + 8u, ((u32)tmr << 16) | (u32)dmg);
}

/* RS 0x080F20FC / BM 0x080F2108 — ThunderMan state 7 executor (Move, 3 substates). */
void RomGbaThunderManExecMove(u8 *ewram, u32 actorAddr,
                              const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, (u16)(sub + 4u));
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, (u16)(sub + 4u));
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, (u16)ew_r8(ewram, r7 + 0x18u));
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F21B0 / BM 0x080F21BC — ThunderMan state 8 executor (3x Lightning Bolt, 5 substates). */
void RomGbaThunderManExecBolt(u8 *ewram, u32 actorAddr,
                              const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = ew_r8(ewram, actorAddr + 0x14u);
            u8 row = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        int spawnNow = 0;
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Au);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            ew_w16(ewram, r7 + 0x12u, 3u);
            spawnNow = 1;
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                u16 rem = (u16)(ew_r16(ewram, r7 + 0x12u) - 1u);
                ew_w16(ewram, r7 + 0x12u, rem);
                if (rem != 0u) spawnNow = 1;
                else ew_w16(ewram, r7 + 0u, 0x10u);
            }
        }
        if (spawnNow) {
            u8 col = 1u, row = 1u;
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            if ((st & 0x0000A000u) != 0u) {
                col = (u8)(((cbs && cbs->rng) ? (cbs->rng(cbs->ctx) % 6u) : 0u) + 1u);
                row = (u8)(((cbs && cbs->rng) ? (cbs->rng(cbs->ctx) % 3u) : 0u) + 1u);
            } else if (cbs && cbs->enemy_player_panel) {
                cbs->enemy_player_panel(cbs->ctx, actorAddr, &col, &row);
            }
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080DB6CEu, actorAddr, col, row,
                               ew_r32(ewram, r7 + 8u), 0u, 0u);
            }
            ew_w8(ewram, r7 + 1u, 4u);
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F22FC / BM 0x080F2308 — ThunderMan state 9 executor (Front-Row Shockwave, 8 substates). */
void RomGbaThunderManExecShockwave(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);

    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 col = ew_r8(ewram, r7 + 0x16u);
            u8 row = ew_r8(ewram, r7 + 0x17u);
            ew_w8(ewram, actorAddr + 0x12u, col);
            ew_w8(ewram, actorAddr + 0x13u, row);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 8u);
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            ew_w16(ewram, r7 + 0x10u, 4u);
            ew_w8(ewram, r7 + 1u, 4u);
            ew_w16(ewram, r7 + 0x12u, 8u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x12u) - 1;
            ew_w16(ewram, r7 + 0x12u, (u16)t);
            if (t == 0) {
                s32 cycles = (s32)(u32)ew_r16(ewram, r7 + 0x10u);
                if (cycles == 2 && cbs && cbs->set_counter_window) {
                    cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Fu);
                }
                cycles -= 1;
                ew_w16(ewram, r7 + 0x10u, (u16)cycles);
                if (cycles > 0) ew_w16(ewram, r7 + 0x12u, 8u);
                else ew_w16(ewram, r7 + 0u, 0x0Cu);
            } else if (t >= 4 && cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080DB4CCu, actorAddr, 0u, 0u, 0u, 0u, 0u);
            }
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x0Du);
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080DB524u, actorAddr,
                               ew_r8(ewram, actorAddr + 0x12u),
                               ew_r8(ewram, actorAddr + 0x13u),
                               ew_r32(ewram, r7 + 8u), 0u, 0u);
            }
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x10u);
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                RomGbaThunderManSetMoveDelay(ewram, actorAddr, cbs);
                ew_w16(ewram, r7 + 0u, 0x14u);
            }
        }
    } else if (sub == 0x14u || sub == 0x18u || sub == 0x1Cu) {
        /* Substates 5, 6, 7 share sub_080F2120 / sub_080F214C / sub_080F218C directly. */
        if (sub == 0x14u) {
            if (ew_r8(ewram, r7 + 1u) == 0u) {
                ew_w8(ewram, actorAddr + 0x10u, 4u);
                ew_w16(ewram, r7 + 0x10u, 3u);
                if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w8(ewram, r7 + 1u, 4u);
            } else {
                s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)t);
                if (t <= 0) ew_w16(ewram, r7 + 0u, 0x18u);
            }
        } else if (sub == 0x18u) {
            if (ew_r8(ewram, r7 + 1u) == 0u) {
                u8 col = ew_r8(ewram, actorAddr + 0x14u);
                u8 row = ew_r8(ewram, actorAddr + 0x15u);
                ew_w8(ewram, actorAddr + 0x12u, col);
                ew_w8(ewram, actorAddr + 0x13u, row);
                if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, col, row);
                if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
                if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
                ew_w8(ewram, actorAddr + 0x10u, 3u);
                ew_w16(ewram, r7 + 0x10u, 3u);
                ew_w8(ewram, r7 + 1u, 4u);
            } else {
                s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)t);
                if (t <= 0) {
                    if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                    ew_w16(ewram, r7 + 0u, 0x1Cu);
                }
            }
        } else {
            if (ew_r8(ewram, r7 + 1u) == 0u) {
                ew_w16(ewram, r7 + 0x10u, (u16)ew_r8(ewram, r7 + 0x18u));
                ew_w8(ewram, actorAddr + 0x10u, 0u);
                ew_w8(ewram, r7 + 1u, 4u);
            } else {
                s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)t);
                if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
            }
        }
    }
}

/* RS 0x080C38D4 / BM 0x080C38E0 — ThunderMan_Decision (dispatches sub_080C38F0). */
void RomGbaThunderManDecision(u8 *ewram, u32 actorAddr,
                              const u8 *rom, u32 romSize,
                              const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r6 = actorAddr + 0x74u;
    if (!ewram || !ew_ok(r6, 0x0Cu, 1u)) return;
    if (ew_r8(ewram, r6 + 0u) != 0u) return;

    /* sub_080C38F0 */
    if ((s32)(u32)ew_r8(ewram, r6 + 8u) >= 2) {
        u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        if ((st & (1u << 0x0E)) == 0u && RomGbaThunderManPickMovePanel(ewram, actorAddr, cbs)) {
            ew_w8(ewram, r6 + 8u, 0u);
            RomGbaThunderManSetupAttackDmg(ewram, actorAddr, 4u, rom, romSize);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
            RomGbaThunderManExecBolt(ewram, actorAddr, cbs);
            return;
        }
    } else if ((s32)(u32)ew_r8(ewram, r6 + 9u) >= 5) {
        u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        if ((st & 0x0000E000u) == 0u && RomGbaThunderManPickLightningTarget(ewram, actorAddr, cbs)) {
            ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) + 1u));
            ew_w8(ewram, r6 + 9u, 0u);
            RomGbaThunderManSetupAttackDmg(ewram, actorAddr, 0u, rom, romSize);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 9u);
            RomGbaThunderManExecShockwave(ewram, actorAddr, cbs);
            return;
        }
    } else {
        ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
    }

    if (RomGbaThunderManPickMovePanel(ewram, actorAddr, cbs)) {
        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
        RomGbaThunderManExecMove(ewram, actorAddr, cbs);
    }
}

/* ============================================================================
 * cprep33b — SearchMan, ProtoMan, and NumberMan (30 functions, BM = RS + 0x0C)
 * ============================================================================ */

/* --- 4. SearchMan (T1 0x2B, IDs 0x8C..0x8F, HP 900/1200/1500/1800) --- */

/* RS 0x080C11F8 / BM 0x080C1204 — BN4_SEARCHMAN type routine. */
u32 RomGbaSearchManTypeRoutine(const u8 *ewram, u32 actorAddr,
                               const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kTable[3] = { 0x080C121Cu, 0x080C1276u, 0x08010F60u };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) return 0u;
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) == 0u && (u32)(st >> 2) < 3u) {
        target = kTable[st >> 2];
        if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    }
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C1276 / BM 0x080C1282 — SearchMan_Update (state table 0x080C128C). */
void RomGbaSearchManUpdate(u8 *ewram, u32 actorAddr,
                           const struct RomGbaNaviBoss2Cbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080C128Cu);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C13F4 / BM 0x080C1400 — SearchMan_SetupAttackDmg (0=Grenade, 4=ScopeGun, 8=SearchEye). */
void RomGbaSearchManSetupAttackDmg(u8 *ewram, u32 actorAddr, u32 attackOff,
                                   const u8 *rom, u32 romSize) {
    static const u8 kDmg[12] = {
        0x1Eu, 0x3Cu, 0x78u, 0xC8u,
        0x0Au, 0x14u, 0x28u, 0x3Cu,
        0x1Eu, 0x3Cu, 0x78u, 0xC8u
    };
    static const u8 kTmr[3] = { 0x1Eu, 0x0Au, 0x28u };
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 lvl = ew_r8(ewram, actorAddr + 4u);
    u8 dmg = b2_rom_u8(rom, romSize, 0x080C141Cu, attackOff + lvl, kDmg, 12u);
    u8 tmr = b2_rom_u8(rom, romSize, 0x080C142Cu, attackOff >> 2, kTmr, 3u);
    ew_w32(ewram, r7 + 8u, ((u32)tmr << 16) | (u32)dmg);
}

/* RS 0x080C1430 / BM 0x080C143C — SearchMan_PickBackPanel (col 6 or 1, reserves panel). */
u32 RomGbaSearchManPickBackPanel(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kMasks[2][2] = {
        { 0x00000010u, 0x0F8800A0u },
        { 0x00000030u, 0x0F880080u }
    };
    u8 side, col, buf[24];
    u32 cnt;
    if (!ewram || !cbs || !cbs->can_move || !cbs->can_move(cbs->ctx, actorAddr)) return 0u;
    side = ew_r8(ewram, actorAddr + 0x16u);
    col = (side != 0u) ? 6u : 1u;
    if (!cbs->free_panels_row) return 0u;
    cnt = cbs->free_panels_row(cbs->ctx, col, kMasks[side & 1u][0], kMasks[side & 1u][1], buf);
    if (cnt == 0u) return 0u;
    {
        u32 rng = cbs->rng ? cbs->rng(cbs->ctx) : 0u;
        u8 packed = buf[rng % cnt];
        u8 c = (u8)(packed & 7u), r = (u8)(packed >> 4);
        ew_w8(ewram, actorAddr + 0x14u, c);
        ew_w8(ewram, actorAddr + 0x15u, r);
        if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
        return 1u;
    }
}

/* RS 0x080C148C / BM 0x080C1498 — SearchMan_PickFrontPanel. */
u8 RomGbaSearchManPickFrontPanel(const u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss2Cbs *cbs,
                                 u8 *outCol, u8 *outRow) {
    static const u32 kMasks[2][2] = {
        { 0x00000010u, 0x0F8800A0u },
        { 0x00000030u, 0x0F880080u }
    };
    u8 side, buf[24];
    u32 cnt = 0u;
    if (outCol) *outCol = 0u;
    if (outRow) *outRow = 0u;
    if (!ewram || !cbs || !cbs->can_move_kin || !cbs->can_move_kin(cbs->ctx, actorAddr)) return 0u;
    side = ew_r8(ewram, actorAddr + 0x16u);
    if (cbs->free_panels_all) {
        cnt = cbs->free_panels_all(cbs->ctx, kMasks[side & 1u][0], kMasks[side & 1u][1], buf);
    }
    if (cnt == 0u) {
        u8 c = ew_r8(ewram, actorAddr + 0x12u), r = ew_r8(ewram, actorAddr + 0x13u);
        if (outCol) *outCol = c;
        if (outRow) *outRow = r;
        return c;
    }
    {
        u32 rng = cbs->rng ? cbs->rng(cbs->ctx) : 0u;
        u8 packed = buf[rng % cnt];
        u8 c = (u8)(packed & 7u), r = (u8)(packed >> 4);
        if (outCol) *outCol = c;
        if (outRow) *outRow = r;
        return c;
    }
}

/* RS 0x080F0F64 / BM 0x080F0F70 — SearchMan state 7 executor (Move, 3 substates). */
void RomGbaSearchManExecMove(u8 *ewram, u32 actorAddr,
                             const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            u16 w = ew_r16(ewram, r7 + 0x18u);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            if ((st & (1u << 0x0E)) != 0u) w = 0x3Cu;
            if ((st & 0x0000A000u) != 0u) w = (u16)(w + 0x1Eu);
            ew_w16(ewram, r7 + 0x10u, w);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F1030 / BM 0x080F103C — SearchMan state 8 executor (Hide + Grenades, 5 substates). */
void RomGbaSearchManExecGrenade(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 0x0Eu, 1u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            if (cbs && cbs->hide_collision) cbs->hide_collision(cbs->ctx, actorAddr);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x109u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                ew_w8(ewram, r7 + 0x0Eu, 0u);
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 8u);
                ew_w8(ewram, r7 + 0x0Cu, 0u);
            }
        }
    } else if (sub == 8u) {
        u8 step = ew_r8(ewram, r7 + 1u);
        if (step == 0u) {
            if (ew_r8(ewram, r7 + 0x0Cu) == 0u) {
                ew_w16(ewram, r7 + 0x10u, 0x1Eu);
                ew_w8(ewram, r7 + 0x0Cu, 1u);
            }
            if (ew_r16(ewram, r7 + 0x10u) == 0x14u && cbs && cbs->set_counter_window) {
                cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            }
            {
                s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)t);
                if (t <= 0) {
                    ew_w32(ewram, r7 + 0x1Cu, 0u);
                    ew_w8(ewram, r7 + 1u, 4u);
                    ew_w8(ewram, r7 + 0x0Cu, 0u);
                }
            }
        } else if (step == 4u) {
            int fire = 0;
            if (ew_r8(ewram, r7 + 0x0Cu) == 0u) {
                fire = 1;
            } else {
                s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)t);
                if (t <= 0) {
                    u8 rem = (u8)(ew_r8(ewram, r7 + 0x0Du) - 1u);
                    ew_w8(ewram, r7 + 0x0Du, rem);
                    if (rem != 0u) fire = 1;
                    else { ew_w8(ewram, r7 + 1u, 8u); ew_w8(ewram, r7 + 0x0Cu, 0u); }
                }
            }
            if (fire) {
                u8 tc = 2u, tr = 2u;
                ew_w16(ewram, r7 + 0x10u, 0x28u);
                if (cbs && cbs->enemy_player_panel) cbs->enemy_player_panel(cbs->ctx, actorAddr, &tc, &tr);
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080D7D70u, actorAddr,
                                   ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u),
                                   ((u32)tr << 8) | (u32)tc, ew_r32(ewram, r7 + 8u), 0u);
                }
                if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x90u);
                ew_w8(ewram, r7 + 0x0Cu, 1u);
            }
        } else if (step == 8u) {
            if (ew_r8(ewram, r7 + 0x0Cu) == 0u) {
                ew_w16(ewram, r7 + 0x10u, 0x1Eu);
                ew_w8(ewram, r7 + 0x0Cu, 0x1Eu);
            }
            {
                s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)t);
                if (t <= 0) ew_w16(ewram, r7 + 0u, 0x0Cu);
            }
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 2u);
            ew_w8(ewram, r7 + 1u, 2u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
                if (cbs && cbs->show_collision) cbs->show_collision(cbs->ctx, actorAddr, 1u);
                ew_w8(ewram, r7 + 0x0Eu, 1u);
                ew_w16(ewram, r7 + 0u, 0x10u);
            }
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
            }
        }
    }
}

/* RS 0x080F12E6 / BM 0x080F12F2 — SearchMan state 9 executor (ScopeGun 3-shot, 5 substates). */
void RomGbaSearchManExecScopeGun(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u || sub == 4u) {
        RomGbaSearchManExecMove(ewram, actorAddr, cbs);
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 tc = 2u, tr = 2u;
            ew_w8(ewram, actorAddr + 0x10u, 0x0Fu);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 1u, 4u);
            if (cbs && cbs->enemy_player_panel) cbs->enemy_player_panel(cbs->ctx, actorAddr, &tc, &tr);
            ew_w8(ewram, r7 + 0x16u, tc);
            ew_w8(ewram, r7 + 0x17u, tr);
            if (cbs && cbs->spawn_obj) cbs->spawn_obj(cbs->ctx, 0x080E5B34u, actorAddr, tc, tr, 0x000A0000u, 0u, 0u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) { ew_w8(ewram, r7 + 0x0Du, 3u); ew_w16(ewram, r7 + 0u, 0x0Cu); }
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Au);
            ew_w8(ewram, actorAddr + 0x11u, 0x0Bu);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xBBu);
            ew_w16(ewram, r7 + 0x10u, 0x0Au);
            ew_w8(ewram, r7 + 0x0Eu, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t;
            if (ew_r16(ewram, r7 + 0x10u) == 7u && ew_r8(ewram, r7 + 0x0Eu) == 0u && cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080D8854u, actorAddr,
                               ew_r8(ewram, r7 + 0x16u), ew_r8(ewram, r7 + 0x17u),
                               0x19u, ew_r32(ewram, r7 + 8u), 0u);
            }
            t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                s32 rem = (s32)(u32)ew_r8(ewram, r7 + 0x0Du) - 1;
                ew_w8(ewram, r7 + 0x0Du, (u8)rem);
                if (rem > 0) ew_w8(ewram, r7 + 1u, 0u);
                else ew_w16(ewram, r7 + 0u, 0x10u);
            }
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F1448 / BM 0x080F1454 — SearchMan state 10 executor (SearchEye Scope, 5 substates). */
void RomGbaSearchManExecSearchEye(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        RomGbaSearchManExecGrenade(ewram, actorAddr, cbs);
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x109u);
            if (cbs && cbs->hide_collision) cbs->hide_collision(cbs->ctx, actorAddr);
            ew_w8(ewram, r7 + 0x0Eu, 0u);
            if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 1u, 0x14u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080E5728u, actorAddr,
                                   ew_r8(ewram, r7 + 0x0Du), ew_r32(ewram, r7 + 8u), 0u, 0u, 0u);
                }
                ew_w8(ewram, r7 + 0x0Cu, 0u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0xF0u);
            ew_w8(ewram, r7 + 1u, 0xF0u);
        } else {
            u8 flag = ew_r8(ewram, r7 + 0x0Cu);
            if (flag == 0u) {
                s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)t);
                if (t > 0) return;
            }
            ew_w16(ewram, r7 + 0u, (flag == 1u) ? 0x0Cu : 0x10u);
        }
    } else if (sub == 0x0Cu || sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            if (cbs && cbs->show_collision) cbs->show_collision(cbs->ctx, actorAddr, 1u);
            ew_w8(ewram, r7 + 0x0Eu, 1u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
            }
        }
    }
}

/* RS 0x080C12C0 / BM 0x080C12CC — SearchMan_Decision (dispatches sub_080C12DC). */
void RomGbaSearchManDecision(u8 *ewram, u32 actorAddr,
                             const u8 *rom, u32 romSize,
                             const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kDelay[4] = { 0x1Au, 0x18u, 0x16u, 0x14u };
    u32 r6 = actorAddr + 0x74u;
    u32 r7;
    u32 st;
    if (!ewram || !ew_ok(r6, 0x0Cu, 1u)) return;
    if (ew_r8(ewram, r6 + 0u) != 0u) return;
    r7 = b2_ai_r7(ewram, actorAddr);
    st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;

    if ((s32)(u32)ew_r8(ewram, r6 + 8u) >= 4 && (st & (1u << 0x0E)) == 0u &&
        RomGbaSearchManPickBackPanel(ewram, actorAddr, cbs)) {
        ew_w8(ewram, r6 + 8u, 0u);
        ew_w8(ewram, r7 + 0x0Du, ew_r8(ewram, actorAddr + 4u));
        RomGbaSearchManSetupAttackDmg(ewram, actorAddr, 8u, rom, romSize);
        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Au);
        RomGbaSearchManExecSearchEye(ewram, actorAddr, cbs);
        return;
    }
    if ((s32)(u32)ew_r8(ewram, r6 + 9u) >= 2) {
        u8 c = 0u, r = 0u;
        if (RomGbaSearchManPickFrontPanel(ewram, actorAddr, cbs, &c, &r)) {
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) + 1u));
            ew_w8(ewram, r6 + 9u, 0u);
            RomGbaSearchManSetupAttackDmg(ewram, actorAddr, 4u, rom, romSize);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 9u);
            RomGbaSearchManExecScopeGun(ewram, actorAddr, cbs);
            return;
        }
    }
    if ((s32)(u32)ew_r8(ewram, r6 + 0x0Au) >= 6 && (st & (1u << 0x0E)) == 0u &&
        RomGbaSearchManPickBackPanel(ewram, actorAddr, cbs)) {
        ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
        ew_w8(ewram, r6 + 0x0Au, 0u);
        ew_w8(ewram, r7 + 0x0Du, (ew_r8(ewram, actorAddr + 4u) == 0u) ? 2u : 3u);
        RomGbaSearchManSetupAttackDmg(ewram, actorAddr, 0u, rom, romSize);
        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
        RomGbaSearchManExecGrenade(ewram, actorAddr, cbs);
        return;
    }
    {
        u8 c = 0u, r = 0u;
        if (cbs && cbs->pick_panel) cbs->pick_panel(cbs->ctx, 0x080F15F2u, actorAddr, &c, &r);
        if (c != 0u) {
            u8 lvl = ew_r8(ewram, actorAddr + 4u);
            ew_w8(ewram, actorAddr + 0x14u, c);
            ew_w8(ewram, actorAddr + 0x15u, r);
            if (cbs && cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
            if ((st & 0x0000A000u) == 0u || ((cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 1u) : 0u) == 0u) {
                u8 c10 = ew_r8(ewram, r6 + 0x0Au);
                if ((s32)(u32)c10 < 6) ew_w8(ewram, r6 + 0x0Au, (u8)(c10 + 1u));
            }
            ew_w16(ewram, r7 + 0x18u, b2_rom_u8(rom, romSize, 0x080C13F0u, lvl, kDelay, 4u));
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
            RomGbaSearchManExecMove(ewram, actorAddr, cbs);
        }
    }
}

/* --- 5. ProtoMan (T1 0x38, IDs 0x98..0x9B, HP 1000/1300/1600/1800) --- */

/* RS 0x080C5B84 / BM 0x080C5B90 — BN4_PROTOMAN type routine. */
u32 RomGbaProtoManTypeRoutine(const u8 *ewram, u32 actorAddr,
                              const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kTable[3] = { 0x080C5BA8u, 0x080C5C02u, 0x08010F60u };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) return 0u;
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) == 0u && (u32)(st >> 2) < 3u) {
        target = kTable[st >> 2];
        if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    }
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C5FA4 / BM 0x080C5FB0 — ProtoMan_SetupAttackDmg (0/4/8/C/10). */
void RomGbaProtoManSetupAttackDmg(u8 *ewram, u32 actorAddr, u32 attackOff,
                                  const u8 *rom, u32 romSize) {
    static const u8 kDmg[20] = {
        0x28u, 0x50u, 0x78u, 0xC8u,
        0x28u, 0x50u, 0x78u, 0xC8u,
        0x28u, 0x50u, 0x78u, 0xC8u,
        0x50u, 0xA0u, 0xC8u, 0x97u,
        0x50u, 0xA0u, 0xC8u, 0x97u
    };
    static const u8 kTmr[5] = { 0x1Eu, 0x14u, 0x1Eu, 0x32u, 0x32u };
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u32 lvl = ew_r32(ewram, actorAddr + 0x64u);
    u32 raw = b2_rom_u8(rom, romSize, 0x080C5FDCu, attackOff + lvl, kDmg, 20u);
    /* ROM bit-0 flag: if odd, (raw >> 1) << 2 = (raw & ~1) * 2 (0x97 -> 300)! */
    u32 dmg = ((raw & 1u) != 0u) ? ((raw >> 1) << 2) : (raw & ~1u);
    u32 tmr = b2_rom_u8(rom, romSize, 0x080C5FF4u, attackOff >> 2, kTmr, 5u);
    ew_w32(ewram, r7 + 8u, (tmr << 16) | dmg);
}

/* RS 0x080C5FFC / BM 0x080C6008 — ProtoMan_CounterPoll (own counter-hit path, [coll+0x0D]&1). */
void RomGbaProtoManCounterPoll(u8 *ewram, u32 actorAddr, u32 timeStop,
                               const struct RomGbaNaviBoss2Cbs *cbs) {
    if (!ewram || !ew_ok(actorAddr + 0x54u, 0x20u, 4u)) return;
    if (timeStop == 0u) {
        u32 cd = ew_r32(ewram, actorAddr + 0x6Cu);
        if (cd != 0u) ew_w32(ewram, actorAddr + 0x6Cu, cd - 1u);
    }
    {
        u32 armed = ew_r32(ewram, actorAddr + 0x68u);
        if (armed != 0u) {
            u32 coll = ew_r32(ewram, actorAddr + 0x54u);
            if (coll != 0u && ew_ok(coll + 0x0Du, 1u, 1u) && (ew_r8(ewram, coll + 0x0Du) & 1u) != 0u) {
                if (armed == 2u || (cbs && cbs->can_move_kin && cbs->can_move_kin(cbs->ctx, actorAddr))) {
                    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x08013568u, actorAddr);
                    ew_w32(ewram, actorAddr + 0x6Cu, 2u);
                }
            }
            if (timeStop == 0u) ew_w32(ewram, actorAddr + 0x68u, 0u);
        }
    }
}

/* RS 0x080C5C02 / BM 0x080C5C0E — ProtoMan_Update. */
void RomGbaProtoManUpdate(u8 *ewram, u32 actorAddr, u32 timeStop,
                          const struct RomGbaNaviBoss2Cbs *cbs) {
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (ewram && ew_r8(ewram, actorAddr + 4u) != 0u) {
        RomGbaProtoManCounterPoll(ewram, actorAddr, timeStop, cbs);
    }
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080C5C24u);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C5C54 / BM 0x080C5C60 — ProtoMan_State1. */
void RomGbaProtoManState1(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                          const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, 0x08010FA6u, actorAddr);
    if (!ewram || !ew_ok(actorAddr + 0x60u, 0x10u, 4u)) return;
    ew_w32(ewram, actorAddr + 0x64u, (u32)ew_r8(ewram, actorAddr + 4u));
    RomGbaProtoManSetupAttackDmg(ewram, actorAddr, 8u, rom, romSize);
    r7 = b2_ai_r7(ewram, actorAddr);
    ew_w32(ewram, actorAddr + 0x60u, ew_r32(ewram, r7 + 8u));
    ew_w32(ewram, actorAddr + 0x6Cu, 0u);
}

/* RS 0x080C5E28 / BM 0x080C5E34 — ProtoMan_SetupGuardTimers. */
void RomGbaProtoManSetupGuardTimers(u8 *ewram, u32 actorAddr,
                                    const u8 *rom, u32 romSize,
                                    const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kTbl[12] = {
        0x14u, 0x0Eu, 0x0Au, 0x0Au,
        0x28u, 0x1Eu, 0x14u, 0x14u,
        0x0Au, 0x08u, 0x06u, 0x04u
    };
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u32 lvl = ew_r32(ewram, actorAddr + 0x64u);
    u32 rng = (cbs && cbs->rng) ? cbs->rng(cbs->ctx) : 0u;
    u8 t0 = b2_rom_u8(rom, romSize, 0x080C5E5Cu, lvl + (((rng & 4u) != 0u) ? 4u : 0u), kTbl, 12u);
    u8 t1 = b2_rom_u8(rom, romSize, 0x080C5E5Cu, lvl + 8u, kTbl, 12u);
    u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    ew_w8(ewram, r7 + 0x0Cu, t0);
    ew_w8(ewram, r7 + 0x0Du, ((st & 0x0000A000u) != 0u) ? t0 : t1);
}

/* RS 0x080C5D74 / BM 0x080C5D80 — ProtoMan_PickMovePanel (cols 5..6 other rows, fallback 5/6). */
u32 RomGbaProtoManPickMovePanel(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kMasks[2][2] = {
        { 0x00000010u, 0x0F8800A0u },
        { 0x00000030u, 0x0F880080u }
    };
    u8 c = ew_r8(ewram, actorAddr + 0x12u), r = ew_r8(ewram, actorAddr + 0x13u);
    u32 st;
    if (!ewram || !cbs || !cbs->can_move_kin || !cbs->can_move_kin(cbs->ctx, actorAddr)) return 0u;
    st = cbs->get_status ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    if ((st & (1u << 0x0E)) == 0u) {
        u8 side = ew_r8(ewram, actorAddr + 0x16u);
        u8 buf[8];
        u32 cnt = 0u, cc, rr;
        for (cc = 5u; cc <= 6u; cc++) {
            for (rr = 1u; rr <= 3u; rr++) {
                u8 testC;
                if (rr == (u32)r) continue;
                testC = (side != 0u) ? (u8)cc : (u8)(7u - cc);
                if (cbs->check_panel &&
                    cbs->check_panel(cbs->ctx, testC, (u8)rr,
                                     kMasks[side & 1u][0], kMasks[side & 1u][1])) {
                    buf[cnt++] = (u8)((rr << 4) | testC);
                }
            }
        }
        if (cnt > 0u) {
            u32 rng = cbs->rng ? cbs->rng(cbs->ctx) : 0u;
            u8 p = buf[rng % cnt];
            c = (u8)(p & 7u); r = (u8)(p >> 4);
        }
    }
    ew_w8(ewram, actorAddr + 0x14u, c);
    ew_w8(ewram, actorAddr + 0x15u, r);
    if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, c, r);
    return 1u;
}

/* RS 0x080F250C / BM 0x080F2518 — ProtoMan state 7 executor (Move + Shield Guard bit 1). */
void RomGbaProtoManExecMoveGuard(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u || sub == 4u) {
        RomGbaSearchManExecMove(ewram, actorAddr, cbs);
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, (u16)ew_r8(ewram, r7 + 0x0Cu));
            ew_w16(ewram, r7 + 0x12u, (u16)ew_r8(ewram, r7 + 0x0Du));
            ew_w8(ewram, r7 + 0x0Cu, 0u);
            ew_w32(ewram, r7 + 0x30u, 0u);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            u16 gT = ew_r16(ewram, r7 + 0x12u);
            if (gT == 0u) {
                if (ew_r32(ewram, r7 + 0x30u) == 0u) {
                    ew_w32(ewram, r7 + 0x30u, 1u);
                    if (cbs && cbs->spawn_obj) {
                        cbs->spawn_obj(cbs->ctx, 0x080E1678u, actorAddr,
                                       r7 + 0x0Cu, ew_r16(ewram, r7 + 0x10u), 0u, 0u, 0u);
                    }
                }
                if (ew_r8(ewram, r7 + 0x0Cu) != 0u) {
                    ew_w8(ewram, r7 + 0x0Cu, 0u);
                    if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u);
                    if (cbs && cbs->spawn_obj) {
                        u32 sh = cbs->spawn_obj(cbs->ctx, 0x080E5B34u, actorAddr, 3u, 0u, 0u, 0u, 0u);
                        ew_w32(ewram, actorAddr + 0x4Cu, sh);
                    }
                    ew_w8(ewram, actorAddr + 0x10u, 7u);
                }
            } else {
                ew_w16(ewram, r7 + 0x12u, (u16)(gT - 1u));
            }
            {
                s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)t);
                if (t <= 0) {
                    if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 1u);
                    ew_w32(ewram, actorAddr + 0x4Cu, 0u);
                    if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                }
            }
        }
    }
}

/* RS 0x080F2670 / BM 0x080F267C — ProtoMan state 8 executor (WideSword + Counter). */
void RomGbaProtoManExecWideSword(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        ew_w8(ewram, r7 + 0x0Du, 0u);
        ew_w16(ewram, r7 + 0u, 4u);
        sub = 4u;
    }
    if (sub == 4u || sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, (sub == 4u) ? 4u : 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (sub == 4u && cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            if (sub == 8u) {
                ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, actorAddr + 0x14u));
                ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, actorAddr + 0x15u));
                if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            }
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (sub == 8u && cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, (u16)(sub + 4u));
            }
        }
    } else if (sub == 0x0Cu || sub == 0x14u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            u16 cur = ew_r16(ewram, r7 + 0x10u);
            if (cur <= 0x0Au && cur > 1u) ew_w32(ewram, actorAddr + 0x68u, 1u);
            if (ew_r32(ewram, actorAddr + 0x6Cu) != 0u) {
                ew_w16(ewram, r7 + 0u, 0x1Cu);
                if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
                return;
            }
            {
                s32 t = (s32)(u32)cur - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)t);
                if (t <= 0) ew_w16(ewram, r7 + 0u, (u16)(sub + 4u));
            }
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            if (cbs && cbs->spawn_obj) cbs->spawn_obj(cbs->ctx, 0x080F2966u, actorAddr, 0u, 0u, 0u, 0u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
            ew_w16(ewram, r7 + 0u, 0x14u);
        }
    } else if (sub == 0x18u || sub == 0x1Cu || sub == 0x20u || sub == 0x24u || sub == 0x28u) {
        if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
    }
}

/* RS 0x080F2A40 / BM 0x080F2A4C — ProtoMan state 9 executor (StepSword + Counter). */
void RomGbaProtoManExecStepSword(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            if (cbs && cbs->spawn_obj) cbs->spawn_obj(cbs->ctx, 0x080F2966u, actorAddr, 1u, 0u, 0u, 0u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
            ew_w16(ewram, r7 + 0u, 0x10u);
        }
    } else {
        RomGbaProtoManExecWideSword(ewram, actorAddr, cbs);
    }
}

/* RS 0x080F2B74 / BM 0x080F2B80 — ProtoMan state 10 executor (StepCross, 6 substates). */
void RomGbaProtoManExecStepCross(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        RomGbaSearchManExecMove(ewram, actorAddr, cbs);
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            if (cbs && cbs->hide_collision) cbs->hide_collision(cbs->ctx, actorAddr);
            ew_w32(ewram, actorAddr + 0x3Cu, 0x00C80000u);
            ew_w16(ewram, r7 + 0x10u, 0x28u);
            ew_w16(ewram, actorAddr + 0x22u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 8u);
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 5u);
            if (cbs && cbs->spawn_obj) cbs->spawn_obj(cbs->ctx, 0x080F2966u, actorAddr, 2u, 0u, 0u, 0u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
            ew_w16(ewram, r7 + 0u, 0x14u);
        }
    } else {
        if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
    }
}

/* RS 0x080F2D42 / BM 0x080F2D4E — ProtoMan state 11 executor (DeltaRay 3-slash, 8 substates). */
void RomGbaProtoManExecDeltaRay(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Fu);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w16(ewram, r7 + 0x10u, 0x10u);
            ew_w16(ewram, r7 + 0x2Au, 0u);
            if (cbs && cbs->spawn_obj) cbs->spawn_obj(cbs->ctx, 0x080E18EEu, actorAddr, 3u, 0u, 0u, 0u, 0u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x77u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else {
        if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
    }
}

/* RS 0x080C5C74 / BM 0x080C5C80 — ProtoMan_Decision (dispatches sub_080C5C90). */
void RomGbaProtoManDecision(u8 *ewram, u32 actorAddr, u32 oppKarma,
                            const u8 *rom, u32 romSize,
                            const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r6 = actorAddr + 0x74u;
    u32 r7;
    if (!ewram || !ew_ok(r6, 0x0Cu, 1u)) return;
    if (ew_r8(ewram, r6 + 0u) != 0u) return;
    r7 = b2_ai_r7(ewram, actorAddr);

    if ((s32)(u32)ew_r8(ewram, r6 + 8u) >= 3) {
        u16 hp = ew_r16(ewram, actorAddr + 0x24u);
        u16 maxHp = ew_r16(ewram, actorAddr + 0x26u);
        if ((s32)(u32)hp <= (s32)(u32)(maxHp >> 1)) {
            if ((s32)oppKarma >= 0x1F4) {
                RomGbaProtoManSetupAttackDmg(ewram, actorAddr, 0x10u, rom, romSize);
                ew_w8(ewram, r7 + 0x1Au, 7u);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Bu);
                RomGbaProtoManExecDeltaRay(ewram, actorAddr, cbs);
            } else {
                RomGbaProtoManSetupAttackDmg(ewram, actorAddr, 0x0Cu, rom, romSize);
                ew_w8(ewram, r7 + 0x1Au, 7u);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Au);
                RomGbaProtoManExecStepCross(ewram, actorAddr, cbs);
            }
        }
        ew_w8(ewram, r6 + 8u, 0u);
        return;
    }
    if ((s32)(u32)ew_r8(ewram, r6 + 9u) >= 3) {
        u32 bit = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 1u) : 0u;
        ew_w8(ewram, r6 + 0x0Au, (u8)bit);
        ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) + 1u));
        ew_w8(ewram, r6 + 9u, 0u);
        if (bit == 0u) {
            RomGbaProtoManSetupAttackDmg(ewram, actorAddr, 0u, rom, romSize);
            ew_w8(ewram, r7 + 0x1Au, 7u);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
            RomGbaProtoManExecWideSword(ewram, actorAddr, cbs);
        } else {
            RomGbaProtoManSetupAttackDmg(ewram, actorAddr, 4u, rom, romSize);
            ew_w8(ewram, r7 + 0x1Au, 7u);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 9u);
            RomGbaProtoManExecStepSword(ewram, actorAddr, cbs);
        }
        return;
    }
    ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
    if (RomGbaProtoManPickMovePanel(ewram, actorAddr, cbs)) {
        RomGbaProtoManSetupGuardTimers(ewram, actorAddr, rom, romSize, cbs);
        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
        RomGbaProtoManExecMoveGuard(ewram, actorAddr, cbs);
    }
}

/* --- 6. NumberMan (T1 0x03, IDs 0x9C..0x9F, HP 500/900/1300/1600) --- */

/* RS 0x080B3C44 / BM 0x080B3C50 — BN4_NUMBERMAN type routine. */
u32 RomGbaNumberManTypeRoutine(const u8 *ewram, u32 actorAddr,
                               const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kTable[3] = { 0x080B3C68u, 0x080B3CCEu, 0x08010F60u };
    u8 st;
    u32 target = 0u;
    if (!ewram || !ew_ok(actorAddr, 0x0Cu, 1u)) return 0u;
    st = ew_r8(ewram, actorAddr + 8u);
    if ((st & 3u) == 0u && (u32)(st >> 2) < 3u) {
        target = kTable[st >> 2];
        if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    }
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080B3CCE / BM 0x080B3CDA — NumberMan_Update (state table 0x080B3CE4; reuses 080EE752 & 080EDD2E). */
void RomGbaNumberManUpdate(u8 *ewram, u32 actorAddr,
                           const struct RomGbaNaviBoss2Cbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080B3CE4u);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080B40A0 / BM 0x080B40AC — NumberMan_MoveDelay (30/26/22/16). */
u8 RomGbaNumberManMoveDelay(const u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize) {
    static const u8 kDelay[4] = { 0x1Eu, 0x1Au, 0x16u, 0x10u };
    if (!ewram || !ew_ok(actorAddr + 4u, 1u, 1u)) return 0u;
    return b2_rom_u8(rom, romSize, 0x080B40ACu, ew_r8(ewram, actorAddr + 4u), kDelay, 4u);
}

/* RS 0x080B3D14 / BM 0x080B3D20 — NumberMan_Decision (7 phases; ALL RNG calls use primary RNG 0x02001790). */
void RomGbaNumberManDecision(u8 *ewram, u32 actorAddr,
                             const u8 *rom, u32 romSize,
                             const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kDiceVsBall[32] = {
        0,0,0,0,0,0,1,1,
        0,0,0,0,0,1,1,1,
        0,0,0,0,1,1,1,1,
        0,0,0,0,1,1,1,1
    };
    static const u8 kTimeBombDmg[5] = { 0x14u, 0x50u, 0x78u, 0xC8u, 0x14u };
    static const u8 kNumBallDmg[4]  = { 0x14u, 0x50u, 0x78u, 0xC8u };
    static const u8 kDiceBaseDmg[4] = { 0x0Au, 0x1Eu, 0x32u, 0x3Cu };
    static const u8 kDiceCnt[4]     = { 1u, 2u, 3u, 3u };
    u32 r6, r7;
    u8 phase, lvl;

    if (!b2_ai_ptrs(ewram, actorAddr, &r6, &r7)) return;
    phase = ew_r8(ewram, r6 + 0u);
    lvl = ew_r8(ewram, actorAddr + 4u);

    if (phase == 0u) {
        u8 sub = ew_r8(ewram, r6 + 1u);
        if (sub == 0u) {
            u8 cnt9 = ew_r8(ewram, r6 + 9u);
            if ((s32)(u32)cnt9 < 3) {
                u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
                ew_w8(ewram, r6 + 9u, (u8)(cnt9 + 1u));
                if ((st & (1u << 0x0E)) != 0u) ew_w32(ewram, r6 + 0u, 0x10u);
                else if ((st & 0x0000A000u) != 0u) ew_w32(ewram, r6 + 0u, 0x18u);
                else ew_w8(ewram, r6 + 0u, 0x14u);
                ew_w16(ewram, r6 + 2u, 0u);
            } else {
                u16 hp = ew_r16(ewram, actorAddr + 0x24u);
                u16 maxHp = ew_r16(ewram, actorAddr + 0x26u);
                if ((s32)(u32)hp > (s32)(u32)(maxHp >> 1)) {
                    ew_w8(ewram, r6 + 1u, 8u);
                    ew_w8(ewram, r6 + 0u, 4u);
                    ew_w16(ewram, r6 + 2u, 0u);
                    ew_w8(ewram, r6 + 8u, 0u);
                } else {
                    ew_w8(ewram, r6 + 1u, 4u);
                    ew_w8(ewram, r6 + 0u, 0x0Cu);
                    ew_w16(ewram, r6 + 2u, 0u);
                }
            }
        } else if (sub == 4u) {
            u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 7u) : 0u;
            u8 pick = b2_rom_u8(rom, romSize, 0x080B3E14u, ((u32)lvl << 3) + rng, kDiceVsBall, 32u);
            ew_w8(ewram, r6 + 1u, 0u);
            if (pick == 0u) {
                ew_w8(ewram, r6 + 9u, 0u);
                ew_w8(ewram, r6 + 0u, 8u);
                ew_w16(ewram, r6 + 2u, 0u);
            } else {
                ew_w8(ewram, r6 + 0u, 4u);
                ew_w16(ewram, r6 + 2u, 0u);
                ew_w8(ewram, r6 + 8u, 0u);
            }
        } else if (sub == 8u) {
            ew_w8(ewram, r6 + 1u, 0u);
            ew_w8(ewram, r6 + 9u, 0u);
            ew_w8(ewram, r6 + 0u, 8u);
            ew_w16(ewram, r6 + 2u, 0u);
        }
    } else if (phase == 4u) {
        u8 step = ew_r8(ewram, r6 + 2u);
        if (step == 0u) {
            if (ew_r8(ewram, r6 + 3u) == 0u) {
                ew_w8(ewram, r6 + 3u, 4u);
                ew_w32(ewram, r7 + 0x1Cu, 0x080F33F9u);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
            } else if (ew_r8(ewram, r7 + 0x1Au) == 0u) {
                ew_w8(ewram, r6 + 0u, 0u); ew_w16(ewram, r6 + 2u, 0u);
            } else {
                ew_w16(ewram, r6 + 2u, 4u);
            }
        } else if (step == 4u) {
            ew_w32(ewram, r7 + 0x20u, actorAddr + 7u);
            ew_w8(ewram, r7 + 0x0Cu, lvl);
            ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080B3EDCu, lvl, kTimeBombDmg, 5u));
            ew_w16(ewram, r7 + 0x0Au, 0x1Eu);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 9u);
            ew_w16(ewram, r6 + 2u, 8u);
        } else if (step == 8u) {
            u8 cnt = (u8)(ew_r8(ewram, r6 + 8u) + 1u);
            ew_w8(ewram, r6 + 8u, cnt);
            if ((s32)(u32)cnt >= 3) ew_w8(ewram, r6 + 0u, 0u);
            ew_w16(ewram, r6 + 2u, 0u);
        }
    } else if (phase == 8u) {
        if (ew_r8(ewram, r6 + 2u) == 0u) {
            ew_w32(ewram, r7 + 0x1Cu, 0x080F34D1u);
            ew_w16(ewram, r7 + 0x18u, 0u);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
            ew_w16(ewram, r6 + 2u, 4u);
        } else {
            static const u8 kKind[4] = { 0u, 0u, 1u, 2u };
            u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 3u) : 0u;
            ew_w8(ewram, r7 + 0x0Cu, kKind[rng]);
            ew_w8(ewram, r7 + 0x0Du, lvl);
            ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080B3F7Cu, lvl, kNumBallDmg, 4u));
            ew_w16(ewram, r7 + 0x0Au, 0x1Eu);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Au);
            ew_w8(ewram, r6 + 0u, 0u); ew_w16(ewram, r6 + 2u, 0u);
        }
    } else if (phase == 0x0Cu) {
        u8 step = ew_r8(ewram, r6 + 2u);
        if (step == 0u) {
            if (ew_r8(ewram, r6 + 3u) == 0u) {
                ew_w8(ewram, r6 + 3u, 4u);
                ew_w32(ewram, r7 + 0x1Cu, 0x080F35B1u);
                ew_w8(ewram, r7 + 0x18u, 0u);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
            } else if (ew_r8(ewram, r7 + 0x1Au) == 0u) {
                ew_w8(ewram, r6 + 0u, 0u); ew_w16(ewram, r6 + 2u, 0u);
            } else {
                ew_w16(ewram, r6 + 2u, 4u);
            }
        } else if (step == 4u) {
            ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080B4000u, lvl, kDiceBaseDmg, 4u));
            ew_w16(ewram, r7 + 0x0Au, 0x32u);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Bu);
            ew_w16(ewram, r6 + 2u, 8u);
        } else if (step == 8u) {
            u8 cnt = (u8)(ew_r8(ewram, r6 + 8u) + 1u);
            u8 lim = b2_rom_u8(rom, romSize, 0x080B402Cu, lvl, kDiceCnt, 4u);
            ew_w8(ewram, r6 + 8u, cnt);
            if ((s32)(u32)cnt >= (s32)(u32)lim) ew_w8(ewram, r6 + 0u, 0u);
            ew_w16(ewram, r6 + 2u, 0u);
        }
    } else if (phase == 0x10u) {
        ew_w8(ewram, r6 + 0u, 0u); ew_w16(ewram, r6 + 2u, 0u);
        ew_w16(ewram, r7 + 0x10u, 0x3Cu);
        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
    } else if (phase == 0x14u) {
        ew_w8(ewram, r6 + 0u, 0u); ew_w16(ewram, r6 + 2u, 0u);
        ew_w32(ewram, r7 + 0x1Cu, 0x080F338Bu);
        ew_w8(ewram, r7 + 0x18u, RomGbaNumberManMoveDelay(ewram, actorAddr, rom, romSize));
        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
    } else if (phase == 0x18u) {
        if (ew_r8(ewram, r6 + 2u) == 0u) {
            ew_w8(ewram, r6 + 8u, 3u); ew_w8(ewram, r7 + 0x1Au, 0u); ew_w8(ewram, r6 + 2u, 4u);
        }
        {
            s32 rem = (s32)(u32)ew_r8(ewram, r6 + 8u) - 1;
            ew_w8(ewram, r6 + 8u, (u8)rem);
            if (rem < 0 || ew_r8(ewram, r7 + 0x1Au) == 0u) {
                ew_w8(ewram, r6 + 0u, 0u); ew_w16(ewram, r6 + 2u, 0u);
            } else {
                ew_w32(ewram, r7 + 0x1Cu, 0x080F338Bu);
                ew_w8(ewram, r7 + 0x18u, RomGbaNumberManMoveDelay(ewram, actorAddr, rom, romSize));
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
            }
        }
    }
}

/* RS 0x080F30EC / BM 0x080F30F8 — NumberMan state 9 executor (3x TimeBomb 0x080CEA44). */
void RomGbaNumberManExecTimeBomb(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x16);
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) { ew_w16(ewram, r7 + 0x12u, 0u); ew_w16(ewram, r7 + 0u, 4u); }
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u16 idx = ew_r16(ewram, r7 + 0x12u);
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
            u8 bRow = ew_r8(ewram, r7 + 0x24u + (u32)idx * 2u + 1u);
            u8 bFlag = ew_r8(ewram, r7 + 0x24u + (u32)idx * 2u);
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            if (cbs && cbs->spawn_obj) {
                u32 param = ((((u32)bFlag << 8) + (u32)((2 - (s32)idx) * 8 + 0x14)) << 8) + ew_r8(ewram, r7 + 0x0Cu);
                cbs->spawn_obj(cbs->ctx, 0x080CEA44u, actorAddr, col, bRow, 0x00100000u, param, ew_r32(ewram, r7 + 8u));
            }
            ew_w16(ewram, r7 + 0x10u, 8u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                u16 idx = (u16)(ew_r16(ewram, r7 + 0x12u) + 1u);
                ew_w16(ewram, r7 + 0x12u, idx);
                if ((s32)(u32)idx < 3) ew_w8(ewram, r7 + 1u, 0u);
                else ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x14u); ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 1u << 0x16);
                ew_w8(ewram, actorAddr + 0x10u, 0u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
            }
        }
    }
}

/* RS 0x080F31E6 / BM 0x080F31F2 — NumberMan state 10 executor (NumberBall 0x080CEE94). */
void RomGbaNumberManExecNumberBall(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x16);
            ew_w16(ewram, r7 + 0x10u, 0x0Au); ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Au);
            ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
            ew_w16(ewram, r7 + 0x10u, 0x15u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 0x0Bu) {
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u8 col = (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xABu);
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080CEE94u, actorAddr, col, ew_r8(ewram, actorAddr + 0x13u),
                               0x00100000u, ew_r32(ewram, r7 + 0x0Cu), ew_r32(ewram, r7 + 8u));
            }
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x14u); ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 1u << 0x16);
                ew_w8(ewram, actorAddr + 0x10u, 0u);
                ew_w32(ewram, actorAddr + 0x4Cu, 0u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
            }
        }
    }
}

/* RS 0x080F32B0 / BM 0x080F32BC — NumberMan state 11 executor (Dice 0x080CDCB8, primary GetRNG 0x02001790). */
void RomGbaNumberManExecDice(u8 *ewram, u32 actorAddr,
                             const u8 *rom, u32 romSize,
                             const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kDieFace[16] = {
        1u, 1u, 2u, 2u, 2u, 3u, 3u, 3u,
        3u, 4u, 4u, 4u, 4u, 5u, 5u, 6u
    };
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x16);
            ew_w8(ewram, actorAddr + 0x10u, 6u);
            ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            ew_w16(ewram, r7 + 0x10u, 0x15u);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x90u);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        if (ew_r16(ewram, r7 + 0x10u) == 0x0Bu) {
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u32 tCol = (u32)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir * 3);
            u32 tRow = ew_r8(ewram, actorAddr + 0x13u);
            u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 0u;
            u8 face = b2_rom_u8(rom, romSize, 0x080F3350u, rng, kDieFace, 16u);
            u32 param = (((tRow << 8) + tCol) << 16) + face;
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080CDCB8u, actorAddr,
                               ew_r32(ewram, actorAddr + 0x34u),
                               ew_r32(ewram, actorAddr + 0x38u),
                               ew_r32(ewram, actorAddr + 0x3Cu) + 0x00180000u,
                               param, ew_r32(ewram, r7 + 8u));
            }
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x1Eu); ew_w8(ewram, r7 + 1u, 4u);
        }
        {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 1u << 0x16);
                ew_w8(ewram, actorAddr + 0x10u, 0u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
            }
        }
    }
}


/* ============================================================================
 * cprep33c — MetalMan (0x080C7868), JunkMan (0x080C91A8), WoodMan (0x080C8EC0)
 * Completes all 12 Soul Navis! All addresses RS; BM = RS + 0x0C.
 * WoodMan state 7 reuses shared RomGbaNaviWaitChipEnd (0x080EE752).
 * ============================================================================ */

/* --- MetalMan (T1 = 0x3F, enemies 0xA0..0xA3) --- */

/* RS 0x080C7868 / BM 0x080C7874 — MetalMan_TypeRoutine. */
u32 RomGbaMetalManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kJump[3] = { 0x080C788Cu, 0x080C7908u, 0x08010F60u };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C7C98 / BM 0x080C7CA4 — MetalMan_CrackTick. */
void RomGbaMetalManCrackTick(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kMask[2] = { 0x3C05FF82u, 0x3C05FF81u };
    u32 t = ew_r32(ewram, actorAddr + 0x70u);
    if (t == 0u) return;
    ew_w32(ewram, actorAddr + 0x70u, t - 1u);
    if (cbs && cbs->spawn_obj) {
        u8 side = ew_r8(ewram, actorAddr + 0x16u);
        cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr, 1u, 1u, kMask[side & 1u], 0u, 0x4000u);
    }
}

/* RS 0x080C7908 / BM 0x080C7914 — MetalMan_Update. */
void RomGbaMetalManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    RomGbaMetalManCrackTick(ewram, actorAddr, cbs);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080C7924u);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C7B48 / BM 0x080C7B54 — MetalMan_CheckResetFlag6D (leaf). */
u32 RomGbaMetalManCheckResetFlag6D(u8 *ewram, u32 actorAddr) {
    if (ew_r8(ewram, actorAddr + 0x6Du) == 0u) return 0u;
    ew_w8(ewram, actorAddr + 0x6Du, 0u);
    return 1u;
}

/* RS 0x080C7C58 / BM 0x080C7C64 — MetalMan_ToggleGearLane (leaf). */
void RomGbaMetalManToggleGearLane(u8 *ewram, u32 actorAddr) {
    ew_w32(ewram, actorAddr + 0x64u, ew_r32(ewram, actorAddr + 0x64u) ^ 1u);
}

/* RS 0x080C7C68 / BM 0x080C7C74 — MetalMan_ToggleGearSide (leaf). */
void RomGbaMetalManToggleGearSide(u8 *ewram, u32 actorAddr) {
    ew_w8(ewram, actorAddr + 0x6Cu, (u8)(ew_r8(ewram, actorAddr + 0x6Cu) ^ 1u));
}

/* RS 0x080C7CD4 / BM 0x080C7CE0 — MetalMan_SetupAttackDmg (bit-0 x2 encoding). */
void RomGbaMetalManSetupAttackDmg(u8 *ewram, u32 actorAddr, u32 attackOff,
                                  const u8 *rom, u32 romSize) {
    static const u8 kDmg[16] = {
        0x1Eu, 0x3Cu, 0x78u, 0xC8u,
        0x1Eu, 0x3Cu, 0x78u, 0xC8u,
        0x32u, 0x64u, 0xC8u, 0x97u,
        0x1Eu, 0x3Cu, 0x78u, 0xC8u
    };
    static const u8 kHi[4] = { 0x1Eu, 0x1Eu, 0x32u, 0x1Eu };
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u32 tier = ew_r32(ewram, actorAddr + 0x60u);
    u8 raw = b2_rom_u8(rom, romSize, 0x080C7D08u, attackOff + tier, kDmg, 16u);
    u32 dmg = ((u32)(raw >> 1)) << ((raw & 1u) ? 2u : 1u);
    u8 hi = b2_rom_u8(rom, romSize, 0x080C7D1Cu, attackOff >> 2, kHi, 4u);
    ew_w32(ewram, r7 + 8u, ((u32)hi << 16) | dmg);
}

/* RS 0x080C7A90 / BM 0x080C7A9C — MetalMan_PickMovePanel. */
u32 RomGbaMetalManPickMovePanel(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kDelay[4] = { 0x32u, 0x2Au, 0x22u, 0x1Eu };
    u8 buf[24];
    u32 cnt;
    u8 col, row;
    if (!cbs || !cbs->can_move || cbs->can_move(cbs->ctx, actorAddr) == 0u) return 0u;
    {
        u8 side = ew_r8(ewram, actorAddr + 0x16u);
        u32 want = (side == 0u) ? 0x00000000u : 0x00000020u;
        u32 refuse = (side == 0u) ? 0x0F8800A0u : 0x0F880080u;
        cnt = cbs->free_panels_all ? cbs->free_panels_all(cbs->ctx, want, refuse, buf) : 0u;
    }
    if (cnt == 0u) {
        col = ew_r8(ewram, actorAddr + 0x12u);
        row = ew_r8(ewram, actorAddr + 0x13u);
    } else {
        u32 idx = cbs->rng ? (cbs->rng(cbs->ctx) % cnt) : 0u;
        u8 pk = buf[idx];
        col = (u8)(pk & 7u);
        row = (u8)(pk >> 4);
    }
    ew_w8(ewram, actorAddr + 0x14u, col);
    ew_w8(ewram, actorAddr + 0x15u, row);
    if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
    {
        u32 r7 = b2_ai_r7(ewram, actorAddr);
        u32 tier = ew_r32(ewram, actorAddr + 0x60u);
        ew_w16(ewram, r7 + 0x18u, b2_rom_u8(rom, romSize, 0x080C7AECu, tier, kDelay, 4u));
    }
    return 1u;
}

/* RS 0x080C7AF0 / BM 0x080C7AFC — MetalMan_PickGearRowPanel. */
u32 RomGbaMetalManPickGearRowPanel(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    u8 buf[24];
    u32 cnt;
    if (!cbs || !cbs->can_move || cbs->can_move(cbs->ctx, actorAddr) == 0u) return 0u;
    {
        u8 side = ew_r8(ewram, actorAddr + 0x16u);
        u32 want = (side == 0u) ? 0x00000000u : 0x00000020u;
        u32 refuse = (side == 0u) ? 0x0F8800A0u : 0x0F880080u;
        if (ew_r32(ewram, actorAddr + 0x64u) == 0u) {
            cnt = cbs->free_panels_row ? cbs->free_panels_row(cbs->ctx, 2u, want, refuse, buf) : 0u;
        } else {
            cnt = cbs->free_panels_other_rows ? cbs->free_panels_other_rows(cbs->ctx, 2u, want, refuse, buf) : 0u;
        }
    }
    if (cnt == 0u) return 0u;
    {
        u32 idx = cbs->rng ? (cbs->rng(cbs->ctx) % cnt) : 0u;
        u8 pk = buf[idx];
        u8 col = (u8)(pk & 7u), row = (u8)(pk >> 4);
        ew_w8(ewram, actorAddr + 0x14u, col);
        ew_w8(ewram, actorAddr + 0x15u, row);
        if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, col, row);
    }
    return 1u;
}

/* RS 0x080C7B5A / BM 0x080C7B66 — MetalMan_PickFistTarget. */
u32 RomGbaMetalManPickFistTarget(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7;
    u32 st;
    if (!cbs || !cbs->can_move || cbs->can_move(cbs->ctx, actorAddr) == 0u) return 0u;
    if (ew_r32(ewram, actorAddr + 0x60u) == 0u) return 0u;
    r7 = b2_ai_r7(ewram, actorAddr);
    st = cbs->get_status ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    if ((st & 0x0000A000u) != 0u) {
        u8 buf[24];
        u32 cnt = cbs->free_panels_all ? cbs->free_panels_all(cbs->ctx, 0u, 0x0F880080u, buf) : 0u;
        if (cnt == 0u) return 0u;
        {
            u32 idx = cbs->rng ? (cbs->rng(cbs->ctx) % cnt) : 0u;
            u8 pk = buf[idx];
            ew_w8(ewram, r7 + 0x16u, (u8)(pk & 7u));
            ew_w8(ewram, r7 + 0x17u, (u8)(pk >> 4));
            ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x12u));
            ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x13u));
            if (cbs->reserve_panel) {
                cbs->reserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u));
            }
            ew_w8(ewram, actorAddr + 0x6Du, 1u);
            return 1u;
        }
    }
    {
        u8 pc = 0u, pr = 0u;
        s32 step = -(cbs->facing_dir ? cbs->facing_dir(cbs->ctx, actorAddr) : -1);
        u32 tries;
        if (cbs->enemy_player_panel) cbs->enemy_player_panel(cbs->ctx, actorAddr, &pc, &pr);
        ew_w8(ewram, r7 + 0x16u, pc);
        ew_w8(ewram, r7 + 0x17u, pr);
        for (tries = 0u; tries < 2u; tries++) {
            u8 nc = (u8)((s32)ew_r8(ewram, r7 + 0x16u) + step);
            ew_w8(ewram, r7 + 0x16u, nc);
            if (nc < 1u || nc > 6u || pr < 1u || pr > 3u) return 0u;
            if (cbs->check_panel && cbs->check_panel(cbs->ctx, nc, pr, 0u, 0x0F880080u) != 0u) {
                ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x12u));
                ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x13u));
                if (cbs->reserve_panel) {
                    cbs->reserve_panel(cbs->ctx, actorAddr, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u));
                }
                ew_w8(ewram, actorAddr + 0x6Du, 1u);
                return 1u;
            }
        }
    }
    return 0u;
}

/* RS 0x080C79E0 / BM 0x080C79EC — MetalMan_Decision. */
void RomGbaMetalManDecision(u8 *ewram, u32 actorAddr, u32 timeStop, u32 gearBlocked,
                            const u8 *rom, u32 romSize, const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r6 = actorAddr + 0x74u;
    if (RomGbaMetalManCheckResetFlag6D(ewram, actorAddr) != 0u) {
        if (timeStop == 0u && gearBlocked == 0u) {
            RomGbaMetalManSetupAttackDmg(ewram, actorAddr, 0x0Cu, rom, romSize);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Bu);
        }
        ew_w8(ewram, r6 + 8u, 0u);
        return;
    }
    if (ew_r8(ewram, r6 + 8u) >= 3u) {
        u16 hp = ew_r16(ewram, actorAddr + 0x24u);
        u16 maxHp = ew_r16(ewram, actorAddr + 0x26u);
        if (hp <= (u16)(maxHp >> 1) && RomGbaMetalManPickFistTarget(ewram, actorAddr, cbs) != 0u) {
            RomGbaMetalManSetupAttackDmg(ewram, actorAddr, 8u, rom, romSize);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Au);
            RomGbaMetalManExecMetalFist(ewram, actorAddr, cbs);
            ew_w8(ewram, r6 + 8u, 0u);
            return;
        }
        if (timeStop == 0u && gearBlocked == 0u) {
            RomGbaMetalManSetupAttackDmg(ewram, actorAddr, 0x0Cu, rom, romSize);
            if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Bu);
        }
        ew_w8(ewram, r6 + 8u, 0u);
        return;
    }
    if (ew_r8(ewram, r6 + 9u) >= 2u) {
        u32 rng = (cbs && cbs->rng) ? cbs->rng(cbs->ctx) : 0u;
        if ((rng & 1u) == 0u) {
            if (RomGbaMetalManPickGearRowPanel(ewram, actorAddr, cbs) != 0u) {
                RomGbaMetalManSetupAttackDmg(ewram, actorAddr, 0u, rom, romSize);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
                RomGbaMetalManExecBlade(ewram, actorAddr, cbs);
                ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) + 1u));
                ew_w8(ewram, r6 + 9u, 0u);
                return;
            }
        } else {
            if (RomGbaMetalManPickMovePanel(ewram, actorAddr, rom, romSize, cbs) != 0u) {
                RomGbaMetalManSetupAttackDmg(ewram, actorAddr, 4u, rom, romSize);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 9u);
                RomGbaMetalManExecMissile(ewram, actorAddr, rom, romSize, cbs);
                ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) + 1u));
                ew_w8(ewram, r6 + 9u, 0u);
                return;
            }
        }
    } else {
        ew_w8(ewram, r6 + 9u, (u8)(ew_r8(ewram, r6 + 9u) + 1u));
    }
    if (RomGbaMetalManPickMovePanel(ewram, actorAddr, rom, romSize, cbs) != 0u) {
        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
        RomGbaMetalManExecMove(ewram, actorAddr, cbs);
    }
}

/* Shared 2-step teleport helper used by MetalMan & JunkMan code_09 execs. */
static void b2_c33c_teleport_sub(u8 *ewram, u32 actorAddr, u32 r7, u8 sub,
                                 const struct RomGbaNaviBoss2Cbs *cbs) {
    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    }
}

/* RS 0x080F3A04 / BM 0x080F3A10 — MetalMan_ExecMove (state 7). */
void RomGbaMetalManExecMove(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u || sub == 4u) {
        b2_c33c_teleport_sub(ewram, actorAddr, r7, sub, cbs);
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, ew_r8(ewram, r7 + 0x18u));
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F3AB4 / BM 0x080F3AC0 — MetalMan_ExecBlade (state 8). */
void RomGbaMetalManExecBlade(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u || sub == 4u) {
        b2_c33c_teleport_sub(ewram, actorAddr, r7, sub, cbs);
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            ew_w16(ewram, r7 + 0x10u, 0x19u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x10u);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Fu);
            ew_w16(ewram, r7 + 0x10u, 0x3Cu);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            u16 cur = ew_r16(ewram, r7 + 0x10u);
            s32 t;
            if (cur == 0x33u) {
                if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xABu);
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080DF344u, actorAddr,
                                   ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u),
                                   ew_r32(ewram, r7 + 8u), ew_r32(ewram, actorAddr + 0x60u), 0u);
                }
            }
            t = (s32)(u32)cur - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F3BAA / BM 0x080F3BB6 — MetalMan_ExecMissile (state 9). */
void RomGbaMetalManExecMissile(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                               const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kPostWait[4] = { 0x32u, 0x28u, 0x1Eu, 0x14u };
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u || sub == 4u) {
        b2_c33c_teleport_sub(ewram, actorAddr, r7, sub, cbs);
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x19u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 8u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
            ew_w16(ewram, r7 + 0x12u, 0u);
        } else {
            s32 d = (s32)(u32)ew_r16(ewram, r7 + 0x12u) - 1;
            ew_w16(ewram, r7 + 0x12u, (u16)d);
            if (d <= 0) {
                s32 rem;
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080DF4BCu, actorAddr,
                                   ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u),
                                   ew_r32(ewram, r7 + 8u), ew_r32(ewram, actorAddr + 0x60u), 0u);
                }
                if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x8Du);
                ew_w8(ewram, actorAddr + 0x11u, (u8)(ew_r8(ewram, actorAddr + 0x10u) + 1u));
                ew_w16(ewram, r7 + 0x12u, 0x0Au);
                rem = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)rem);
                if (rem <= 0) ew_w16(ewram, r7 + 0u, 0x10u);
            }
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u32 tier = ew_r32(ewram, actorAddr + 0x60u);
            ew_w16(ewram, r7 + 0x10u, b2_rom_u8(rom, romSize, 0x080F3CDCu, tier, kPostWait, 4u));
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F3CE0 / BM 0x080F3CEC — MetalMan_ExecMetalFist (state 10). */
void RomGbaMetalManExecMetalFist(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        b2_c33c_teleport_sub(ewram, actorAddr, r7, 0u, cbs);
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x12u, ew_r8(ewram, r7 + 0x16u));
            ew_w8(ewram, actorAddr + 0x13u, ew_r8(ewram, r7 + 0x17u));
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 8u);
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            ew_w8(ewram, actorAddr + 0x10u, 0x0Fu);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xB7u);
            ew_w16(ewram, r7 + 0x10u, 4u);
            ew_w8(ewram, r7 + 0x16u, (u8)((s32)ew_r8(ewram, actorAddr + 0x12u) + dir));
            ew_w8(ewram, r7 + 1u, 4u);
            ew_w16(ewram, r7 + 0x12u, 8u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x12u) - 1;
            ew_w16(ewram, r7 + 0x12u, (u16)t);
            if (t == 0) {
                s32 rem = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)rem);
                if (rem > 0) ew_w16(ewram, r7 + 0x12u, 8u);
                else ew_w16(ewram, r7 + 0u, 0x0Cu);
            } else if (t >= 4 && cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x08009DA0u, actorAddr,
                               ew_r8(ewram, r7 + 0x16u), ew_r8(ewram, actorAddr + 0x13u), 0u, 0u, 0u);
            }
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Au);
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
            ew_w16(ewram, r7 + 0x10u, 0x3Cu);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            u16 cur = ew_r16(ewram, r7 + 0x10u);
            s32 t;
            if (cur == 0x38u) {
                u8 tc = ew_r8(ewram, r7 + 0x16u), tr = ew_r8(ewram, actorAddr + 0x13u);
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080CD7E2u, actorAddr, tc, tr, 0x15050A01u, ew_r32(ewram, r7 + 8u), 3u);
                }
                if (tc >= 1u && tc <= 6u && tr >= 1u && tr <= 3u) {
                    ew_w32(ewram, actorAddr + 0x70u, 0x14u);
                    if (cbs && cbs->spawn_obj) {
                        cbs->spawn_obj(cbs->ctx, 0x08009BACu, actorAddr, tc, tr, 0x47u, 0x28u, 0u);
                    }
                    if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xA2u);
                }
            }
            t = (s32)(u32)cur - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x10u);
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x14u);
        }
    } else if (sub == 0x14u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
            ew_w8(ewram, actorAddr + 0x12u, c);
            ew_w8(ewram, actorAddr + 0x13u, r);
            if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
            if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            ew_w8(ewram, actorAddr + 0x10u, 3u);
            ew_w16(ewram, r7 + 0x10u, 3u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
            }
        }
    }
}

/* RS 0x080F3EB6 / BM 0x080F3EC2 — MetalMan_ExecGearSpawn (state 11). */
void RomGbaMetalManExecGearSpawn(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        if (cbs && cbs->spawn_obj) cbs->spawn_obj(cbs->ctx, 0x080E93E4u, actorAddr, 0u, 0u, 0u, 0u, 0u);
        ew_w16(ewram, r7 + 0u, 4u);
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* --- JunkMan (T1 = 0x42, enemies 0xA4..0xA7) --- */

/* RS 0x080C91A8 / BM 0x080C91B4 — JunkMan_TypeRoutine. */
u32 RomGbaJunkManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kJump[3] = { 0x080C91CCu, 0x080C9226u, 0x08010F60u };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C9498 / BM 0x080C94A4 — BN4_JUNKMAN_CLEAR (leaf). */
void RomGbaJunkManClearFlag73(u8 *ewram, u32 actorAddr, u8 expectAction) {
    if (ew_r8(ewram, actorAddr + 0x73u) != 0u && ew_r8(ewram, actorAddr + 9u) != expectAction) {
        ew_w8(ewram, actorAddr + 0x73u, 0u);
    }
}

/* RS 0x080C94AE / BM 0x080C94BA — BN4_JUNKMAN_JUNK (falling junk-cube obstacle spawner; NOT JunkSoul used-chip list). */
void RomGbaJunkManJunkTick(u8 *ewram, u32 actorAddr, u32 battleActive, u32 timeStop,
                           u32 slowFlag, const u8 *rom, u32 romSize,
                           const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kCd[4] = { 0x1Eu, 0x1Eu, 0x1Eu, 0x1Eu };
    static const u8 kBias[16] = { 1,0,1,1, 1,1,0,1, 0,1,1,1, 1,0,1,1 };
    u32 t, row = 0u;
    if ((battleActive & 1u) == 0u || timeStop != 0u) return;
    t = ew_r32(ewram, actorAddr + 0x64u) - 1u;
    ew_w32(ewram, actorAddr + 0x64u, t);
    if (t != 0u) return;
    {
        u32 tier = ew_r32(ewram, actorAddr + 0x60u);
        u32 nextCd = (slowFlag != 0u) ? 0x78u : b2_rom_u8(rom, romSize, 0x080C9570u, tier, kCd, 4u);
        ew_w32(ewram, actorAddr + 0x64u, nextCd);
    }
    {
        u8 oldRow = ew_r8(ewram, actorAddr + 0x71u);
        if (oldRow != 0u && cbs && cbs->rng) {
            u8 b = b2_rom_u8(rom, romSize, 0x080C9578u, cbs->rng(cbs->ctx) & 0x0Fu, kBias, 16u);
            if (b != 0u && oldRow <= 3u && ew_r8(ewram, actorAddr + 0x6Bu + oldRow) == 0u) {
                row = oldRow;
            }
        }
    }
    if (row == 0u) {
        u8 freeRows[3];
        u32 cnt = 0u, r;
        for (r = 1u; r <= 3u; r++) {
            if (ew_r8(ewram, actorAddr + 0x6Bu + r) == 0u) freeRows[cnt++] = (u8)r;
        }
        if (cnt == 0u) return;
        if (cnt == 1u) {
            row = freeRows[0];
        } else {
            u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 0xFFu) : 0u;
            row = freeRows[rng % cnt];
        }
    }
    {
        u8 col = (ew_r8(ewram, actorAddr + 0x16u) == 0u) ? 2u : 5u;
        ew_w8(ewram, actorAddr + 0x71u, ew_r8(ewram, actorAddr + 0x70u));
        ew_w8(ewram, actorAddr + 0x70u, ew_r8(ewram, actorAddr + 0x6Fu));
        ew_w8(ewram, actorAddr + 0x6Fu, (u8)row);
        if (cbs && cbs->spawn_obj) {
            cbs->spawn_obj(cbs->ctx, 0x080DFF60u, actorAddr, col, row,
                           ew_r32(ewram, actorAddr + 0x68u), actorAddr + 0x6Bu + row, 0u);
        }
    }
}

/* RS 0x080C9226 / BM 0x080C9232 — JunkMan_Update. */
void RomGbaJunkManUpdate(u8 *ewram, u32 actorAddr, u32 battleActive, u32 timeStop,
                         u32 slowFlag, const u8 *rom, u32 romSize,
                         const struct RomGbaNaviBoss2Cbs *cbs) {
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    RomGbaJunkManClearFlag73(ewram, actorAddr, 9u);
    RomGbaJunkManJunkTick(ewram, actorAddr, battleActive, timeStop, slowFlag, rom, romSize, cbs);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080C9248u);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C9588 / BM 0x080C9594 — JunkMan_SetupAttackDmg (bit-0 x2 encoding). */
void RomGbaJunkManSetupAttackDmg(u8 *ewram, u32 actorAddr, u32 attackOff,
                                 const u8 *rom, u32 romSize) {
    static const u8 kDmg[12] = {
        0x28u, 0x50u, 0x78u, 0xC8u,
        0x3Cu, 0x78u, 0xB4u, 0x97u,
        0x28u, 0x50u, 0x78u, 0xC8u
    };
    static const u8 kHi[4] = { 0x1Eu, 0x28u, 0x1Eu, 0x00u };
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u32 tier = ew_r32(ewram, actorAddr + 0x60u);
    u8 raw = b2_rom_u8(rom, romSize, 0x080C95B8u, attackOff + tier, kDmg, 12u);
    u32 dmg = ((u32)(raw >> 1)) << ((raw & 1u) ? 2u : 1u);
    u8 hi = b2_rom_u8(rom, romSize, 0x080C95C8u, attackOff >> 2, kHi, 4u);
    ew_w32(ewram, r7 + 8u, ((u32)hi << 16) | dmg);
}

/* RS 0x080C9408 / BM 0x080C9414 — JunkMan_SetMoveDelay. */
void RomGbaJunkManSetMoveDelay(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                               const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kDelay[4] = { 0x46u, 0x3Cu, 0x32u, 0x28u };
    u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
    u32 extra = ((st & 0x0000A000u) != 0u) ? 0x1Eu : 0u;
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u32 tier = ew_r32(ewram, actorAddr + 0x60u);
    ew_w16(ewram, r7 + 0x18u, (u16)(b2_rom_u8(rom, romSize, 0x080C9430u, tier, kDelay, 4u) + extra));
}

/* RS 0x080C92C8 / BM 0x080C92D4 — JunkMan_Decision. */
void RomGbaJunkManDecision(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                           const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r6 = actorAddr + 0x74u;
    if (ew_r8(ewram, r6 + 8u) >= 4u) {
        u16 hp = ew_r16(ewram, actorAddr + 0x24u);
        u16 maxHp = ew_r16(ewram, actorAddr + 0x26u);
        if (hp <= (u16)(maxHp >> 1) && cbs && cbs->rng && (cbs->rng(cbs->ctx) & 1u) != 0u) {
            if (cbs->can_move_kin && cbs->can_move_kin(cbs->ctx, actorAddr) != 0u) {
                RomGbaJunkManSetupAttackDmg(ewram, actorAddr, 4u, rom, romSize);
                if (cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 9u);
                RomGbaJunkManExecPoltergeist(ewram, actorAddr, 0u, cbs);
                ew_w8(ewram, r6 + 8u, 0u);
                return;
            }
        }
        if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
            RomGbaJunkManSetupAttackDmg(ewram, actorAddr, 0u, rom, romSize);
            if (cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
            RomGbaJunkManExecCubeThrow(ewram, actorAddr, cbs);
            ew_w8(ewram, r6 + 8u, 0u);
            return;
        }
    } else {
        u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
        if ((st & 0x0000A000u) == 0u || !cbs || !cbs->rng || (cbs->rng(cbs->ctx) & 1u) == 0u) {
            ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) + 1u));
        }
    }
    if (cbs && cbs->can_move && cbs->can_move(cbs->ctx, actorAddr) != 0u) {
        RomGbaJunkManSetMoveDelay(ewram, actorAddr, rom, romSize, cbs);
        if (cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
        RomGbaJunkManExecMove(ewram, actorAddr, cbs);
    }
}

/* RS 0x080F401C / BM 0x080F4028 — JunkMan_ExecMove (state 7). */
void RomGbaJunkManExecMove(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    RomGbaMetalManExecMove(ewram, actorAddr, cbs);
}

/* RS 0x080F40CC / BM 0x080F40D8 — JunkMan_ExecCubeThrow (state 8). */
void RomGbaJunkManExecCubeThrow(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u || sub == 4u) {
        b2_c33c_teleport_sub(ewram, actorAddr, r7, sub, cbs);
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, 0x14u);
            ew_w32(ewram, actorAddr + 0x64u, 0xFAu);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x12u);
            ew_w16(ewram, r7 + 0x10u, (u16)(3u + ew_r32(ewram, actorAddr + 0x60u)));
            ew_w8(ewram, r7 + 1u, 4u);
            ew_w16(ewram, r7 + 0x12u, 0u);
        } else {
            s32 d = (s32)(u32)ew_r16(ewram, r7 + 0x12u) - 1;
            ew_w16(ewram, r7 + 0x12u, (u16)d);
            if (d <= 0) {
                s32 rem;
                if (cbs && cbs->spawn_obj) {
                    cbs->spawn_obj(cbs->ctx, 0x080E0170u, actorAddr,
                                   ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u),
                                   ew_r32(ewram, r7 + 8u), 0u, 0u);
                }
                if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xC0u);
                ew_w8(ewram, actorAddr + 0x11u, (u8)(ew_r8(ewram, actorAddr + 0x10u) + 1u));
                if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x0Au);
                ew_w16(ewram, r7 + 0x12u, 0x1Eu);
                rem = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
                ew_w16(ewram, r7 + 0x10u, (u16)rem);
                if (rem <= 0) ew_w16(ewram, r7 + 0u, 0x10u);
            }
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w16(ewram, r7 + 0x10u, 0x1Eu);
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F4200 / BM 0x080F420C — JunkMan_ExecPoltergeist (state 9). */
void RomGbaJunkManExecPoltergeist(u8 *ewram, u32 actorAddr, u32 animStatus,
                                  const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u || sub == 4u) {
        b2_c33c_teleport_sub(ewram, actorAddr, r7, sub, cbs);
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 7u);
            ew_w16(ewram, r7 + 0x10u, 0x28u);
            ew_w32(ewram, actorAddr + 0x64u, 0xFAu);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Au);
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x014Au);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            if ((animStatus & 0x80u) != 0u) ew_w16(ewram, r7 + 0u, 0x10u);
        }
    } else if (sub == 0x10u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Fu);
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080E02F4u, actorAddr,
                               ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u),
                               ew_r32(ewram, r7 + 8u), actorAddr + 0x73u, 0u);
            }
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x10u);
            ew_w16(ewram, r7 + 0x10u, 0x32u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            u16 cur = ew_r16(ewram, r7 + 0x10u);
            s32 t;
            if (cur == 0x1Cu && cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xA2u);
            t = (s32)(u32)cur - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                ew_w8(ewram, actorAddr + 0x73u, 0u);
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
            }
        }
    }
}

/* --- WoodMan (T1 = 0x41, enemies 0xAC..0xAF) --- */

/* RS 0x080C8EC0 / BM 0x080C8ECC — BN4_WOODMAN type routine. */
u32 RomGbaWoodManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u32 kJump[3] = { 0x080C8EE4u, 0x080C8F3Eu, 0x08010F60u };
    u32 idx = ew_r8(ewram, actorAddr + 8u) >> 2;
    u32 target = (idx < 3u) ? kJump[idx] : 0u;
    if (cbs && cbs->dispatch) cbs->dispatch(cbs->ctx, target, actorAddr);
    if (cbs && cbs->after_step) cbs->after_step(cbs->ctx, actorAddr);
    return target;
}

/* RS 0x080C8F3E / BM 0x080C8F4A — WoodMan_Update (state 7 = shared RomGbaNaviWaitChipEnd 0x080EE752). */
void RomGbaWoodManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    (void)ewram;
    if (cbs && cbs->navi_prestep) cbs->navi_prestep(cbs->ctx, actorAddr);
    if (cbs && cbs->navi_runner) cbs->navi_runner(cbs->ctx, actorAddr, 0x080C8F54u);
    if (cbs && cbs->collision_present) cbs->collision_present(cbs->ctx, actorAddr);
}

/* RS 0x080C8FA0 / BM 0x080C8FAC — WoodMan_Decision (subs 0x080C8FC0, 0x080C8FEE, 0x080C900C). */
void RomGbaWoodManDecision(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                           const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kShotDmg[4]   = { 0x0Au, 0x14u, 0x28u, 0x3Cu };
    static const u8 kJumpDelay[4] = { 0x3Cu, 0x28u, 0x1Eu, 0x14u };
    static const u8 kTowerDmg[4]  = { 0x1Eu, 0x3Cu, 0x78u, 0xC8u };
    static const u8 kSlamDmg[4]   = { 0x1Eu, 0x3Cu, 0x78u, 0xC8u };
    u32 ai = ew_r32(ewram, actorAddr + 0x58u);
    u32 r6 = ai + 0x64u;
    u32 r7 = ai + 0x70u;
    u8 sub = ew_r8(ewram, r6 + 1u);
    u8 tier = ew_r8(ewram, actorAddr + 4u);

    if (sub == 0u) {
        if (ew_r8(ewram, r6 + 8u) < 2u) {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            u8 inc = 1u;
            if ((st & 0x4000u) != 0u) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                ew_w32(ewram, r7 + 0x10u, 0x3Cu);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
            } else {
                u32 extra = 0u;
                if ((st & 0x0000A000u) != 0u) {
                    inc = (u8)((cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 1u) : 0u);
                    extra = 0x1Eu;
                }
                ew_w32(ewram, r7 + 0x18u, b2_rom_u8(rom, romSize, 0x080C9088u, tier, kJumpDelay, 4u) + extra);
                ew_w32(ewram, r7 + 0x20u, r6 + 0x0Bu);
                ew_w16(ewram, r7 + 0x0Au, 0x14u);
                ew_w8(ewram, r7 + 0x0Cu, tier);
                ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080C9194u, tier, kSlamDmg, 4u));
                ew_w32(ewram, r7 + 0x1Cu, 0x0800F734u);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
            }
            ew_w8(ewram, r6 + 8u, (u8)(ew_r8(ewram, r6 + 8u) + inc));
            ew_w8(ewram, r6 + 1u, 4u);
        } else {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            if ((st & 0x4000u) != 0u) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                ew_w32(ewram, r7 + 0x10u, 0x3Cu);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
            } else {
                ew_w32(ewram, r7 + 0x18u, 0x28u);
                ew_w8(ewram, r7 + 0x0Cu, (u8)((ew_r8(ewram, r6 + 9u) & 2u) + 1u));
                ew_w8(ewram, r7 + 2u, 4u);
                ew_w16(ewram, r7 + 0x0Au, 0x28u);
                ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080C90D8u, tier, kTowerDmg, 4u));
                ew_w32(ewram, r7 + 0x1Cu, 0x0800F734u);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 9u);
            }
            ew_w8(ewram, r6 + 8u, 0u);
            {
                u8 c9 = (u8)(ew_r8(ewram, r6 + 9u) + 1u);
                ew_w8(ewram, r6 + 9u, (c9 >= 3u) ? 0u : c9);
            }
        }
    } else if (sub == 4u) {
        u32 rng = (cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 0x0Fu) : 15u;
        if (rng < 6u) {
            u32 st = (cbs && cbs->get_status) ? cbs->get_status(cbs->ctx, actorAddr) : 0u;
            ew_w8(ewram, r7 + 0x0Cu, 0u);
            if ((st & 0x4000u) != 0u) {
                ew_w32(ewram, r7 + 0x10u, 0x14u);
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 7u);
            } else {
                ew_w32(ewram, r7 + 0x1Cu, ((st & 0x0000A000u) != 0u) ? 0x0800F734u : 0x080C9120u);
                ew_w32(ewram, r7 + 0x18u, 0x14u);
                ew_w32(ewram, r7 + 0x20u, r6 + 0x0Bu);
                ew_w16(ewram, r7 + 0x0Au, 0x14u);
                ew_w8(ewram, r7 + 0x0Cu, tier);
                ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080C9194u, tier, kSlamDmg, 4u));
                if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 8u);
            }
            ew_w8(ewram, r6 + 1u, 8u);
        } else {
            ew_w8(ewram, r6 + 1u, 0u);
        }
    } else if (sub == 8u) {
        ew_w32(ewram, r7 + 0x18u, 0x1Eu);
        ew_w16(ewram, r7 + 0x0Au, 0x0Au);
        ew_w8(ewram, r7 + 0x0Cu, tier);
        ew_w16(ewram, r7 + 8u, b2_rom_u8(rom, romSize, 0x080C9030u, tier, kShotDmg, 4u));
        if (cbs && cbs->set_action) cbs->set_action(cbs->ctx, actorAddr, 0x0Au);
        ew_w8(ewram, r6 + 1u, 0u);
    }
}

/* RS 0x080F4C00 / BM 0x080F4C0C — WoodMan_ExecJumpSlam (state 8). */
void RomGbaWoodManExecJumpSlam(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 nc = 0u, nr = 0u;
            if (!cbs || !cbs->can_move || cbs->can_move(cbs->ctx, actorAddr) == 0u) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                return;
            }
            if (cbs->pick_panel) cbs->pick_panel(cbs->ctx, ew_r32(ewram, r7 + 0x1Cu), actorAddr, &nc, &nr);
            if (nc == 0u) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                return;
            }
            ew_w8(ewram, actorAddr + 0x14u, nc);
            ew_w8(ewram, actorAddr + 0x15u, nr);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, nc, nr);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            if (cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
            ew_w8(ewram, r7 + 0x1Au, 1u);
            ew_w32(ewram, actorAddr + 0x40u, (u32)(((s32)nc - (s32)ew_r8(ewram, actorAddr + 0x12u)) * (s32)0x00012492u));
            ew_w32(ewram, actorAddr + 0x44u, (u32)(((s32)nr - (s32)ew_r8(ewram, actorAddr + 0x13u)) * (s32)0x0000AF8Au));
            ew_w8(ewram, r7 + 0x16u, ew_r8(ewram, actorAddr + 0x12u));
            ew_w8(ewram, r7 + 0x17u, ew_r8(ewram, actorAddr + 0x13u));
            ew_w16(ewram, r7 + 0x10u, 6u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        u8 step = ew_r8(ewram, r7 + 1u);
        if (step == 2u) {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) {
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
                ew_w16(ewram, r7 + 0u, 8u);
            }
            return;
        }
        if (step == 0u) {
            ew_w32(ewram, actorAddr + 0x48u, 0x00088000u);
            ew_w16(ewram, r7 + 0x10u, 0x23u);
            ew_w8(ewram, r7 + 1u, 1u);
        }
        {
            u32 vz = ew_r32(ewram, actorAddr + 0x48u);
            u16 rem;
            ew_w32(ewram, actorAddr + 0x3Cu, ew_r32(ewram, actorAddr + 0x3Cu) + vz);
            ew_w32(ewram, actorAddr + 0x48u, vz + 0xFFFF8000u);
            ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
            ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
            if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
            rem = (u16)(ew_r16(ewram, r7 + 0x10u) - 1u);
            ew_w16(ewram, r7 + 0x10u, rem);
            if (rem == 0u) {
                u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
                ew_w8(ewram, actorAddr + 0x12u, c);
                ew_w8(ewram, actorAddr + 0x13u, r);
                if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
                if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
                if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
                ew_w32(ewram, actorAddr + 0x3Cu, 0u);
                if (cbs && cbs->show_collision) cbs->show_collision(cbs->ctx, actorAddr, 1u);
                if (cbs && cbs->clear_status_bits) cbs->clear_status_bits(cbs->ctx, actorAddr, 0x20u);
                {
                    u32 flagPtr = ew_r32(ewram, r7 + 0x20u);
                    if (flagPtr != 0u && ew_ok(flagPtr, 1u, 1u) && ew_r8(ewram, flagPtr) == 0u && cbs && cbs->spawn_obj) {
                        cbs->spawn_obj(cbs->ctx, 0x080DFA38u, actorAddr, ew_r8(ewram, r7 + 0x0Cu),
                                       ew_r32(ewram, r7 + 8u), flagPtr, 0u, 0u);
                    }
                }
                if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xA2u);
                ew_w8(ewram, actorAddr + 0x10u, 3u);
                ew_w16(ewram, r7 + 0x10u, 9u);
                ew_w8(ewram, r7 + 1u, 2u);
            }
        }
    } else if (sub == 8u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0u);
            ew_w16(ewram, r7 + 0x10u, ew_r8(ewram, r7 + 0x18u));
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F4DA0 / BM 0x080F4DAC — WoodMan_ExecWoodTower (state 9). */
void RomGbaWoodManExecWoodTower(u8 *ewram, u32 actorAddr, u32 animStatus,
                                const struct RomGbaNaviBoss2Cbs *cbs) {
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 nc = 0u, nr = 0u;
            if (!cbs || !cbs->can_move || cbs->can_move(cbs->ctx, actorAddr) == 0u) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                return;
            }
            if (cbs->pick_panel) cbs->pick_panel(cbs->ctx, ew_r32(ewram, r7 + 0x1Cu), actorAddr, &nc, &nr);
            if (nc == 0u) {
                ew_w8(ewram, r7 + 0x1Au, 0u);
                if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
                return;
            }
            ew_w8(ewram, actorAddr + 0x14u, nc);
            ew_w8(ewram, actorAddr + 0x15u, nr);
            if (cbs->reserve_panel) cbs->reserve_panel(cbs->ctx, actorAddr, nc, nr);
            ew_w8(ewram, actorAddr + 0x10u, 4u);
            if (cbs->set_status_bits) {
                cbs->set_status_bits(cbs->ctx, actorAddr, 0x40u);
                cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x16);
            }
            ew_w8(ewram, r7 + 0x1Au, 1u);
            ew_w32(ewram, actorAddr + 0x40u, (u32)(((s32)nc - (s32)ew_r8(ewram, actorAddr + 0x12u)) * (s32)0x0000BDA1u));
            ew_w32(ewram, actorAddr + 0x44u, (u32)(((s32)nr - (s32)ew_r8(ewram, actorAddr + 0x13u)) * (s32)0x000071C7u));
            ew_w16(ewram, r7 + 0x10u, 6u);
            ew_w8(ewram, r7 + 1u, 4u);
        } else {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t <= 0) ew_w16(ewram, r7 + 0u, 4u);
        }
    } else if (sub == 4u) {
        if (ew_r8(ewram, r7 + 1u) != 1u) {
            ew_w32(ewram, actorAddr + 0x48u, 0x001B0000u);
            ew_w16(ewram, r7 + 0x10u, 0x36u);
            ew_w8(ewram, r7 + 1u, 1u);
        }
        {
            u32 vz = ew_r32(ewram, actorAddr + 0x48u);
            u32 nvz = vz + 0xFFFF0000u;
            u16 rem;
            ew_w32(ewram, actorAddr + 0x3Cu, ew_r32(ewram, actorAddr + 0x3Cu) + vz);
            ew_w32(ewram, actorAddr + 0x48u, nvz);
            if (nvz == 0u) ew_w8(ewram, actorAddr + 0x10u, 0x0Fu);
            ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x34u) + ew_r32(ewram, actorAddr + 0x40u));
            ew_w32(ewram, actorAddr + 0x38u, ew_r32(ewram, actorAddr + 0x38u) + ew_r32(ewram, actorAddr + 0x44u));
            rem = (u16)(ew_r16(ewram, r7 + 0x10u) - 1u);
            ew_w16(ewram, r7 + 0x10u, rem);
            if (rem == 0u) {
                u8 c = ew_r8(ewram, actorAddr + 0x14u), r = ew_r8(ewram, actorAddr + 0x15u);
                ew_w8(ewram, actorAddr + 0x12u, c);
                ew_w8(ewram, actorAddr + 0x13u, r);
                if (cbs && cbs->unreserve_panel) cbs->unreserve_panel(cbs->ctx, actorAddr, c, r);
                if (cbs && cbs->snap_to_panel) cbs->snap_to_panel(cbs->ctx, actorAddr);
                if (cbs && cbs->update_occupant) cbs->update_occupant(cbs->ctx, actorAddr);
                ew_w32(ewram, actorAddr + 0x3Cu, 0u);
                if (cbs && cbs->clear_status_bits) {
                    cbs->clear_status_bits(cbs->ctx, actorAddr, 0x20u);
                    cbs->clear_status_bits(cbs->ctx, actorAddr, 0x40u);
                }
                if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x13);
                if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0xA2u);
                ew_w8(ewram, actorAddr + 0x10u, 7u);
                ew_w16(ewram, r7 + 0u, 8u);
            }
        }
    } else if (sub == 8u) {
        if ((animStatus & 0x80u) != 0u) {
            ew_w8(ewram, actorAddr + 0x10u, 0x0Au);
            ew_w8(ewram, r7 + 0x0Du, 1u);
            ew_w16(ewram, r7 + 0u, 0x0Cu);
        }
    } else if (sub == 0x0Cu) {
        s32 t;
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            if (ew_r8(ewram, r7 + 0x0Du) != 0u) {
                if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
                ew_w8(ewram, r7 + 0x0Du, 0u);
            }
            ew_w16(ewram, r7 + 0x10u, 0x0Au);
            ew_w8(ewram, r7 + 1u, 1u);
        }
        t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) ew_w16(ewram, r7 + 0u, 0x10u);
    } else if (sub == 0x10u) {
        s32 t;
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            u8 waves = (u8)(ew_r8(ewram, r7 + 0x0Cu) - 1u);
            u8 buf[24];
            u32 cnt, maxTowers;
            ew_w8(ewram, r7 + 1u, 1u);
            ew_w8(ewram, r7 + 0x0Cu, waves);
            ew_w16(ewram, r7 + 0x10u, (waves != 0u) ? 0x3Cu : (u16)ew_r32(ewram, r7 + 0x18u));
            maxTowers = ((cbs && cbs->rng) ? (cbs->rng(cbs->ctx) & 1u) : 0u) + 3u;
            {
                u8 side = ew_r8(ewram, actorAddr + 0x16u);
                u32 want = (side == 0u) ? 0x20u : 0u;
                u32 refuse = (side == 0u) ? 0u : 0x20u;
                cnt = (cbs && cbs->free_panels_all) ? cbs->free_panels_all(cbs->ctx, want, refuse, buf) : 0u;
            }
            if (cnt > 0u) {
                if (cnt > maxTowers) cnt = maxTowers;
                while (cnt > 0u) {
                    u8 pk = buf[cnt - 1u];
                    if (cbs && cbs->spawn_obj) {
                        cbs->spawn_obj(cbs->ctx, 0x080CE052u, actorAddr,
                                       (u8)(pk & 7u), (u8)(pk >> 4),
                                       ew_r8(ewram, r7 + 2u), ew_r32(ewram, r7 + 8u), (cnt == 1u) ? 0u : 1u);
                    }
                    cnt--;
                }
            }
        }
        t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) {
            if (ew_r8(ewram, r7 + 0x0Cu) != 0u) ew_w16(ewram, r7 + 0u, 0x0Cu);
            else if (cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}

/* RS 0x080F5024 / BM 0x080F5030 — WoodMan_ExecWoodShot (state 10). */
void RomGbaWoodManExecWoodShot(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                               const struct RomGbaNaviBoss2Cbs *cbs) {
    static const u8 kKinds[4] = { 0x10u, 0x11u, 0x12u, 0x12u };
    u32 r7 = b2_ai_r7(ewram, actorAddr);
    u8 sub = ew_r8(ewram, r7 + 0u);
    if (sub == 0u) {
        s32 t;
        if (ew_r8(ewram, r7 + 1u) == 0u) {
            if (cbs && cbs->set_counter_window) cbs->set_counter_window(cbs->ctx, actorAddr, 0x14u);
            ew_w8(ewram, actorAddr + 0x10u, 0x12u);
            if (cbs && cbs->set_status_bits) cbs->set_status_bits(cbs->ctx, actorAddr, 1u << 0x16);
            ew_w16(ewram, r7 + 0x12u, 3u);
            ew_w16(ewram, r7 + 0x10u, 0x0Au);
            ew_w8(ewram, r7 + 1u, 4u);
        }
        ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
        t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
        ew_w16(ewram, r7 + 0x10u, (u16)t);
        if (t < 0) ew_w16(ewram, r7 + 0u, 4u);
    } else if (sub == 4u) {
        u8 step = ew_r8(ewram, r7 + 1u);
        if (step == 0u) {
            s32 dir = (cbs && cbs->facing_dir) ? cbs->facing_dir(cbs->ctx, actorAddr) : -1;
            u32 x = ew_r32(ewram, actorAddr + 0x34u) + (u32)(dir * (s32)0x00200000u);
            u32 y = ew_r32(ewram, actorAddr + 0x38u);
            u8 kind = b2_rom_u8(rom, romSize, 0x080F50E4u, ew_r8(ewram, r7 + 0x0Cu), kKinds, 4u);
            u16 rem;
            if (cbs && cbs->spawn_obj) {
                cbs->spawn_obj(cbs->ctx, 0x080CE80Eu, actorAddr, x, y, 0x00200000u, kind, ew_r32(ewram, r7 + 8u));
            }
            if (cbs && cbs->play_sfx) cbs->play_sfx(cbs->ctx, 0x8Fu);
            ew_w8(ewram, actorAddr + 0x11u, 0xFFu);
            rem = (u16)(ew_r16(ewram, r7 + 0x12u) - 1u);
            ew_w16(ewram, r7 + 0x12u, rem);
            if (rem != 0u) {
                ew_w16(ewram, r7 + 0x10u, 0x0Fu);
                ew_w8(ewram, r7 + 1u, 4u);
            } else {
                ew_w8(ewram, r7 + 1u, 8u);
                ew_w16(ewram, r7 + 0x10u, (u16)ew_r32(ewram, r7 + 0x18u));
            }
        } else if (step == 4u) {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0) ew_w8(ewram, r7 + 1u, 0u);
        } else if (step == 8u) {
            s32 t = (s32)(u32)ew_r16(ewram, r7 + 0x10u) - 1;
            ew_w16(ewram, r7 + 0x10u, (u16)t);
            if (t < 0 && cbs && cbs->attack_end) cbs->attack_end(cbs->ctx, actorAddr);
        }
    }
}
