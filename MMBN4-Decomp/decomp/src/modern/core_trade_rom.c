/*
 * core_trade_rom.c — ROM-traced BN4 Trades & Waiting Room Layer (cprep42).
 *
 * Covers Waiting Room validation/receive/delete/sync, Free Tournament entrant
 * classifiers, and cross-version chip-key re-signing (code_03.s BM = RS + 0x08;
 * 0x080063B4 RS == BM).
 *
 * Patch interaction note (vanilla C matches vanilla ROM):
 *   - wp_b6_waiting_room_guard.asm patches 0x0803FA90 (WaitingRoomReceiveTradedNavi)
 *     to reject out-of-range slot r6 (0 or > 7) before indexing (r6 - 1).
 */

#include "core_ewram_rom.h"

/* dat_0803FA84 / dat_0803FBC0 (12 Soul Navi enemy IDs, RS == BM; verified in test_modern.c). */
static const u8 kSoulNaviEnemyIds[12] = {
    0x84u, 0x90u, 0x9Cu, 0xA8u, 0x80u, 0x88u,
    0xA0u, 0xACu, 0x94u, 0x8Cu, 0x98u, 0xA4u
};

/* RS 0x0803F948 / BM 0x0803F950 — SyncTradedNavisToPool (0x020014F0 -> 0x02006F40, 7 slots). */
void RomGbaWaitingRoomSyncToPool(u8 *ewram) {
    u32 i;
    if (!ewram || !ew_ok(0x020014F0u, 14u, 1u) || !ew_ok(0x02006F40u, 14u, 1u)) return;
    for (i = 0u; i < 7u; ++i) {
        u8 id = (u8)ew_r8(ewram, 0x020014F0u + (i << 1) + 1u);
        if (id == 0xFFu) break;
        ew_w8(ewram, 0x02006F40u + (i << 1) + 1u, id);
    }
}

/* RS 0x0803F980 / BM 0x0803F988 — WaitingRoomFillDebugPreset (5 Soul Navis into 0x020014F0). */
void RomGbaWaitingRoomFillDebugPreset(u8 *ewram) {
    static const u8 kPreset[5] = { 0x02u, 0x03u, 0x06u, 0x07u, 0x0Au };
    u32 i;
    if (!ewram || !ew_ok(0x020014F0u, 10u, 1u)) return;
    for (i = 0u; i < 5u; ++i) {
        ew_w8(ewram, 0x020014F0u + (i << 1) + 1u, kPreset[i]);
        ew_w8(ewram, 0x020014F0u + (i << 1) + 0u, (u8)(i + 1u));
    }
}

/* RS 0x0803FA38 / BM 0x0803FA40 — Check if (trainerId, incomingEnemyId) already exists in 0x0201A000. */
u32 RomGbaWaitingRoomHasDupTrainer(const u8 *ewram, u32 slAddr, u32 stateAddr, u32 trainerId) {
    u32 pkt, idOff, progBase, i;
    u8 incEnemy;
    if (!ewram || !ew_ok(stateAddr + 0x38u, 4u, 4u) || !ew_ok(slAddr + 0x44u, 4u, 4u)) return 0u;
    pkt = ew_r32(ewram, stateAddr + 0x38u);
    if (!ew_ok(pkt + 0x0Au, 2u, 2u)) return 0u;
    idOff = ew_r16(ewram, pkt + 0x0Au);
    if (!ew_ok(pkt + idOff, 1u, 1u)) return 0u;
    incEnemy = (u8)ew_r8(ewram, pkt + idOff);
    progBase = ew_r32(ewram, slAddr + 0x44u) + 0x70u;

    for (i = 0u; i < 7u; ++i) {
        u32 slotAddr = 0x0201A000u + (i << 1);
        u8 slotIdx, naviIdx;
        if (!ew_ok(slotAddr, 2u, 1u)) break;
        slotIdx = (u8)ew_r8(ewram, slotAddr + 0u);
        naviIdx = (u8)ew_r8(ewram, slotAddr + 1u);
        if (naviIdx == 0xFFu || naviIdx >= 12u) continue;
        if (ew_ok(progBase + ((u32)slotIdx << 2), 4u, 4u)) {
            if (ew_r32(ewram, progBase + ((u32)slotIdx << 2)) == trainerId &&
                kSoulNaviEnemyIds[naviIdx] == incEnemy) {
                return 1u;
            }
        }
    }
    return 0u;
}

/* RS 0x0803F9B0 / BM 0x0803F9B8 — WaitingRoomValidateIncomingNavi:
 * Returns 0 (+ *outSlot 0..6) on valid, 1 on dup/2-copy cap (0xF2/0xF4), 2 on full (0xF3), 3 on invalid ID (0xF2). */
u32 RomGbaWaitingRoomValidateIncoming(u8 *ewram, u32 slAddr, u32 stateAddr, u32 *outSlot) {
    u32 pkt, idOff, i, copies = 0u;
    u8 incEnemy;
    u32 valid = 0u;
    if (!ewram || !ew_ok(stateAddr, 0x5Cu, 4u)) return 3u;
    pkt = ew_r32(ewram, stateAddr + 0x38u);
    if (!ew_ok(pkt + 0x0Au, 2u, 2u)) return 3u;
    idOff = ew_r16(ewram, pkt + 0x0Au);
    if (!ew_ok(pkt + idOff, 1u, 1u)) return 3u;
    incEnemy = (u8)ew_r8(ewram, pkt + idOff);

    for (i = 0u; i < 12u; ++i) {
        if (kSoulNaviEnemyIds[i] == incEnemy) { valid = 1u; break; }
    }
    if (!valid) {
        ew_w32(ewram, stateAddr + 0x58u, 0xF2u);
        return 3u;
    }

    for (i = 0u; i < 7u; ++i) {
        u32 slotAddr = 0x0201A000u + (i << 1);
        u8 naviIdx = ew_ok(slotAddr + 1u, 1u, 1u) ? (u8)ew_r8(ewram, slotAddr + 1u) : 0xFFu;
        if (naviIdx != 0xFFu && naviIdx < 12u && kSoulNaviEnemyIds[naviIdx] == incEnemy) {
            copies++;
            if (copies >= 2u) {
                ew_w32(ewram, stateAddr + 0x58u, 0xF2u);
                return 1u;
            }
        }
    }

    if (copies >= 1u && ew_ok(pkt + 8u, 2u, 2u)) {
        u32 trOff = ew_r16(ewram, pkt + 8u);
        u32 trId = ew_ok(pkt + trOff, 4u, 4u) ? ew_r32(ewram, pkt + trOff) : 0u;
        if (RomGbaWaitingRoomHasDupTrainer(ewram, slAddr, stateAddr, trId) != 0u) {
            ew_w32(ewram, stateAddr + 0x58u, 0xF4u);
            return 1u;
        }
    }

    for (i = 0u; i < 7u; ++i) {
        u32 slotAddr = 0x0201A000u + (i << 1);
        if (ew_ok(slotAddr + 1u, 1u, 1u) && ew_r8(ewram, slotAddr + 1u) == 0xFFu) {
            if (outSlot) *outSlot = i;
            return 0u;
        }
    }
    ew_w32(ewram, stateAddr + 0x58u, 0xF3u);
    return 2u;
}

static void trade_copy_bytes(u8 *ewram, u32 src, u32 dst, u32 len) {
    u32 i;
    if (!ew_ok(src, len, 1u) || !ew_ok(dst, len, 1u)) return;
    for (i = 0u; i < len; ++i) ew_w8(ewram, dst + i, ew_r8(ewram, src + i));
}

/* RS 0x0803FA90 / BM 0x0803FA98 — WaitingRoomReceiveTradedNavi (vanilla; patched by WP-B6 Guard A).
 * Returns 0 on success, 1 if incoming enemy ID is not one of the 12 Soul Navis. */
u32 RomGbaWaitingRoomReceiveTradedNavi(u8 *ewram, u32 slAddr, u32 stateAddr,
                                       RomGbaTradeSaveFn saveFn, void *ctx) {
    u32 slot1, pkt, idOff, i, naviIdx = 0xFFu;
    u8 incEnemy;
    if (!ewram || !ew_ok(stateAddr + 0x34u, 8u, 2u) || !ew_ok(slAddr, 0x80u, 4u)) return 1u;
    slot1 = ew_r16(ewram, stateAddr + 0x34u);
    pkt = ew_r32(ewram, stateAddr + 0x38u);
    if (!ew_ok(pkt, 0x0Eu, 2u)) return 1u;
    idOff = ew_r16(ewram, pkt + 0x0Au);
    if (!ew_ok(pkt + idOff, 1u, 1u)) return 1u;
    incEnemy = (u8)ew_r8(ewram, pkt + idOff);

    for (i = 0u; i < 12u; ++i) {
        if (kSoulNaviEnemyIds[i] == incEnemy) { naviIdx = i; break; }
    }
    if (naviIdx == 0xFFu) return 1u;

    /* Note: vanilla asm computes (slot1 - 1) * 2 without bounds check; ew_ok guards host EWRAM. */
    {
        u32 wrEntry = 0x020014F0u + ((slot1 - 1u) << 1);
        if (ew_ok(wrEntry, 2u, 1u)) {
            ew_w8(ewram, wrEntry + 1u, (u8)naviIdx);
        }
        trade_copy_bytes(ewram, pkt + ew_r16(ewram, pkt + 2u), ew_r32(ewram, slAddr + 0x78u) + slot1 * 0x40u, 0x40u);
        trade_copy_bytes(ewram, pkt + ew_r16(ewram, pkt + 4u), ew_r32(ewram, slAddr + 0x7Cu) + slot1 * 0xE0u, 0xE0u);
        trade_copy_bytes(ewram, pkt + ew_r16(ewram, pkt + 6u), 0x02007230u + slot1 * 0x2Cu, 0x2Cu);
        trade_copy_bytes(ewram, pkt + ew_r16(ewram, pkt + 0x0Cu), 0x02037C80u + slot1 * 0x2Cu, 0x2Cu);
        trade_copy_bytes(ewram, pkt + ew_r16(ewram, pkt + 8u), ew_r32(ewram, slAddr + 0x44u) + 0x70u + (slot1 << 2), 4u);
        if (ew_ok(wrEntry, 2u, 1u)) {
            ew_w8(ewram, wrEntry + 0u, (u8)slot1);
        }
    }
    RomGbaWaitingRoomSyncToPool(ewram);
    if (saveFn) saveFn(ctx);
    return 0u;
}

/* RS 0x0803F15C / BM 0x0803F164 — WaitingRoomDeleteEntry RAM deletion core. */
void RomGbaWaitingRoomDeleteSlotRam(u8 *ewram, u32 slAddr, u16 slotIdx) {
    u32 o = (u32)slotIdx << 1;
    if (!ewram) return;
    if (ew_ok(0x020014F0u + o, 2u, 1u)) {
        ew_w8(ewram, 0x020014F0u + o, 0xFFu);
        ew_w8(ewram, 0x020014F0u + o + 1u, 0xFFu);
    }
    if (ew_ok(0x02006F40u + o, 2u, 1u)) {
        ew_w8(ewram, 0x02006F40u + o, 0xFFu);
        ew_w8(ewram, 0x02006F40u + o + 1u, 0xFFu);
    }
    if (ew_ok(slAddr + 0x44u, 4u, 4u)) {
        u32 trAddr = ew_r32(ewram, slAddr + 0x44u) + 0x70u + (((u32)slotIdx + 1u) << 2);
        if (ew_ok(trAddr, 4u, 4u)) ew_w32(ewram, trAddr, 0xFFFFFFFFu);
    }
}

/* RS 0x0803F450 / BM 0x0803F458 — WaitingRoomClearSlotForSend RAM clear core. */
void RomGbaWaitingRoomClearSlotForSendRam(u8 *ewram, u32 stateAddr, u16 slotIdx) {
    u32 o = (u32)slotIdx << 1;
    if (!ewram) return;
    if (ew_ok(0x02006F40u + o + 1u, 1u, 1u)) ew_w8(ewram, 0x02006F40u + o + 1u, 0xFFu);
    if (ew_ok(stateAddr + 0x34u, 2u, 2u)) ew_w16(ewram, stateAddr + 0x34u, (u16)(slotIdx + 1u));
}

/* RS 0x08044618 / BM 0x08044620 — IsNaviTraded: count matching & total traded Navis in 0x02006F40. */
u32 RomGbaIsNaviTraded(const u8 *ewram, u8 naviIdx, u32 *outTotal) {
    u32 matches = 0u, total = 0u;
    s32 i;
    if (!ewram || !ew_ok(0x02006F40u, 14u, 1u)) {
        if (outTotal) *outTotal = 0u;
        return 0u;
    }
    for (i = 6; i >= 0; --i) {
        u8 v = (u8)ew_r8(ewram, 0x02006F40u + ((u32)i << 1) + 1u);
        if (v != 0xFFu) {
            total++;
            if (v == naviIdx) matches++;
        }
    }
    if (outTotal) *outTotal = total;
    return matches;
}

/* RS 0x08044AFC / BM 0x08044B04 — FreeTournamentClassifyEntrant (0x020014C0 + idx*4). */
u32 RomGbaFreeTournamentClassifyEntrant(const u8 *ewram, u32 entrantIdx,
                                        u8 *outSlot, u8 *outEntrantId) {
    u32 addr = 0x020014C0u + (entrantIdx << 2);
    u8 id;
    if (!ewram || !ew_ok(addr, 4u, 1u)) {
        if (outSlot) *outSlot = 0xFFu;
        if (outEntrantId) *outEntrantId = 0u;
        return 0u;
    }
    id = (u8)ew_r8(ewram, addr);
    if (outEntrantId) *outEntrantId = id;
    if (id == 0x15u) { if (outSlot) *outSlot = 0xFFu; return 2u; }
    if (id == 0x14u) { if (outSlot) *outSlot = 0xFFu; return 1u; }
    if (id == 0x1Eu) { if (outSlot) *outSlot = 0u;    return 3u; }
    if (outSlot) *outSlot = (u8)ew_r8(ewram, addr + 2u);
    return 0u;
}

/* RS 0x08044B40 / BM 0x08044B48 — FreeTournamentNaviOrder (dat_08044B4C). */
u8 RomGbaFreeTournamentNaviOrder(u8 naviIdx) {
    static const u8 kOrder[12] = { 2u, 5u, 8u, 11u, 1u, 3u, 9u, 12u, 6u, 4u, 7u, 10u };
    return (naviIdx < 12u) ? kOrder[naviIdx] : 0u;
}

/* RS/BM 0x080063B4 — WriteChipKey helper: computes anti-cheat XOR byte for receiving console. */
u8 RomGbaTradeComputeChipKey(u16 chipId, u8 isBlueMoon) {
    return (u8)((chipId & 0xFFu) ^ (isBlueMoon ? 0x47u : 0x64u));
}
