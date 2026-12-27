/*
 * core_netbattle_rom.c — ROM-traced BN4 NetBattle Lockstep Input, Bulk-Transfer
 *   & RNG Sync Engine (cprep41, all addresses RS == BM).
 *
 * Fixed EWRAM layout:
 *   0x0203F6D4 (4 B)    : NetBattleSyncCtrl (+0=active, +1=lastCommStatus, +2=txFlags, +3=txWordIdx)
 *   0x02037BC0 (0x10 B) : Local per-frame 16B send packet
 *   0x0203AC10 (0x10 B) : P0 (parent) per-frame 16B recv packet
 *   0x0203AC20 (0x10 B) : P1 (child)  per-frame 16B recv packet
 *   0x0203BD40 (0x100 B): Local bulk-transfer staging buffer (4B/frame piggybacked on +0x02/+0x04)
 *   0x0203E390 (0x100 B): P0 bulk-transfer receive buffer (+0=magic, +4=RNG/payload)
 *   0x0203E490 (0x100 B): P1 bulk-transfer receive buffer (+0=magic, +4=RNG/payload)
 */

#include "core_ewram_rom.h"

/* RS/BM 0x08008A00 — Clear both sides' bulk-transfer sync magic words. */
void RomGbaNetBattleClearSyncMagic(u8 *ewram) {
    if (!ewram) return;
    if (ew_ok(0x0203E390u, 4u, 4u)) ew_w32(ewram, 0x0203E390u, 0u);
    if (ew_ok(0x0203E490u, 4u, 4u)) ew_w32(ewram, 0x0203E490u, 0u);
}

/* RS/BM 0x08008A0C — Return 1 iff both P0 (0x0203E390) and P1 (0x0203E490) equal magic. */
u32 RomGbaNetBattleCheckSyncMagic(const u8 *ewram, u32 magic) {
    if (!ewram || !ew_ok(0x0203E390u, 4u, 4u) || !ew_ok(0x0203E490u, 4u, 4u)) return 0u;
    return (ew_r32(ewram, 0x0203E390u) == magic && ew_r32(ewram, 0x0203E490u) == magic) ? 1u : 0u;
}

/* RS/BM 0x08017B12 — Return 1 if NetBattle link sync is active ([0x0203F6D4]). */
u8 RomGbaNetBattleIsActive(const u8 *ewram) {
    return (ewram && ew_ok(0x0203F6D4u, 1u, 1u)) ? (u8)ew_r8(ewram, 0x0203F6D4u) : 0u;
}

/* RS/BM 0x08017B18 — Disable NetBattle link sync ([0x0203F6D4] = 0). */
void RomGbaNetBattleDeactivate(u8 *ewram) {
    if (ewram && ew_ok(0x0203F6D4u, 1u, 1u)) ew_w8(ewram, 0x0203F6D4u, 0u);
}

/* RS/BM 0x08017B88 — Return last Comm_MainStep status ([0x0203F6D5]). */
u8 RomGbaNetBattleGetLastStatus(const u8 *ewram) {
    return (ewram && ew_ok(0x0203F6D5u, 1u, 1u)) ? (u8)ew_r8(ewram, 0x0203F6D5u) : 0u;
}

/* RS/BM 0x08017C58 — Arm bulk-transfer stream of `wordCount` 32-bit words from 0x0203BD40. */
void RomGbaNetBattleArmBulkTx(u8 *ewram, u8 wordCount) {
    if (!ewram || !ew_ok(0x0203F6D4u, 4u, 1u)) return;
    ew_w8(ewram, 0x0203F6D7u, wordCount);
    ew_w8(ewram, 0x0203F6D6u, (u8)(ew_r8(ewram, 0x0203F6D6u) | 1u));
}

/* RS/BM 0x080089BE — Queue 2-word control sync packet (magic + arg) from 0x0203BD40. */
void RomGbaNetBattleQueueCtrlSync(u8 *ewram, u32 magic, u32 word1) {
    if (!ewram || !ew_ok(0x0203BD40u, 8u, 4u)) return;
    ew_w32(ewram, 0x0203BD40u, magic);
    ew_w32(ewram, 0x0203BD44u, word1);
    RomGbaNetBattleArmBulkTx(ewram, 2u);
}

/* RS/BM 0x080088AE — Pack local folder/deck into 0x0203BD40 with magic 0x23456789 (0x39 words). */
void RomGbaNetBattlePackFolderSync(u8 *ewram, u32 slAddr,
                                   RomGbaNetBattlePackDeckFn packDeckFn, void *ctx) {
    if (!ewram || !ew_ok(0x0203BD40u, 4u, 4u)) return;
    ew_w32(ewram, 0x0203BD40u, 0x23456789u);
    if (packDeckFn && ew_ok(slAddr + 0x7Cu, 4u, 4u)) {
        packDeckFn(ew_r32(ewram, slAddr + 0x7Cu), 0x0203BD44u, ctx);
    }
    RomGbaNetBattleArmBulkTx(ewram, 0x39u);
}

/* RS/BM 0x080088CA — Unpack received folders (0xE0 B each) from 0x0203E394/E494 -> 0x020358B0/5990. */
void RomGbaNetBattleUnpackFolderSync(u8 *ewram, u32 battleMode) {
    u32 i;
    if (!ewram) return;
    if (ew_ok(0x0203E394u, 0xE0u, 4u) && ew_ok(0x020358B0u, 0xE0u, 4u)) {
        for (i = 0u; i < 0xE0u; i += 4u) {
            ew_w32(ewram, 0x020358B0u + i, ew_r32(ewram, 0x0203E394u + i));
        }
    }
    if (battleMode >= 0x46u && ew_ok(0x0203E494u, 0xE0u, 4u) && ew_ok(0x02035990u, 0xE0u, 4u)) {
        for (i = 0u; i < 0xE0u; i += 4u) {
            ew_w32(ewram, 0x02035990u + i, ew_r32(ewram, 0x0203E494u + i));
        }
    }
}

/* RS/BM 0x080088EA — Pack Custom-Screen hand/picked state (0x25 words) into 0x0203BD40. */
void RomGbaNetBattlePackCustomSync(u8 *ewram, u32 slAddr, u32 magic,
                                   RomGbaNetBattleSideBufFn getSideBufFn, void *ctx) {
    u32 i, sideBuf;
    if (!ewram || !ew_ok(0x02037A10u, 0x50u, 4u) || !ew_ok(0x0203BD40u, 0x94u, 4u)) return;
    for (i = 0u; i < 0x50u; i += 4u) {
        ew_w32(ewram, 0x0203BD44u + i, ew_r32(ewram, 0x02037A10u + i));
    }
    ew_w32(ewram, 0x0203BD40u, magic);
    if (getSideBufFn && ew_ok(slAddr + 0x18u, 4u, 4u)) {
        u32 bs = ew_r32(ewram, slAddr + 0x18u);
        u8 side = ew_ok(bs + 0x0Du, 1u, 1u) ? (u8)ew_r8(ewram, bs + 0x0Du) : 0u;
        sideBuf = getSideBufFn(side, ctx);
        if (ew_ok(sideBuf, 0x40u, 4u)) {
            for (i = 0u; i < 0x40u; i += 4u) {
                ew_w32(ewram, 0x0203BD94u + i, ew_r32(ewram, sideBuf + i));
            }
        }
    }
    RomGbaNetBattleArmBulkTx(ewram, 0x25u);
}

/* RS/BM 0x080089D4 — Copy 2-byte sync flags from 0x0203E394/E494 into side records (+6/+7). */
void RomGbaNetBattleUnpackSideFlags(u8 *ewram, u32 battleMode) {
    if (!ewram) return;
    if (ew_ok(0x0203E394u, 2u, 1u) && ew_ok(0x020374B0u + 6u, 2u, 1u)) {
        ew_w8(ewram, 0x020374B0u + 6u, ew_r8(ewram, 0x0203E394u));
        ew_w8(ewram, 0x020374B0u + 7u, ew_r8(ewram, 0x0203E395u));
    }
    if (battleMode >= 0x46u && ew_ok(0x0203E494u, 2u, 1u) && ew_ok(0x02037660u + 6u, 2u, 1u)) {
        ew_w8(ewram, 0x02037660u + 6u, ew_r8(ewram, 0x0203E494u));
        ew_w8(ewram, 0x02037660u + 7u, ew_r8(ewram, 0x0203E495u));
    }
}

/* RS/BM 0x08017AE8 — Initialize NetBattle comm link (when mode >= 0x46 or link-eligible). */
void RomGbaNetBattleInitLink(u8 *ewram, u32 slAddr, u32 forceLink,
                             RomGbaNetBattleSetupCommFn setupCommFn, void *ctx) {
    u32 bs;
    u8 mode;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u) || !ew_ok(0x0203F6D4u, 1u, 1u)) return;
    bs = ew_r32(ewram, slAddr + 0x18u);
    mode = ew_ok(bs + 0x0Fu, 1u, 1u) ? (u8)ew_r8(ewram, bs + 0x0Fu) : 0u;
    if (mode >= 0x46u || forceLink != 0u) {
        RomGbaCommClearBuffers(ewram);
        if (setupCommFn) setupCommFn(0x10u, 0u, 2u, 0u, ctx);
        ew_w8(ewram, 0x0203F6D4u, 1u);
    }
}

/* RS/BM 0x08017B20 — Per-frame NetBattle comm step (online: Comm_MainStep + disconnect check;
 * offline: mirrors local 16B packet 0x02037BC0 -> 0x0203AC10 & 0x0203AC20). */
u8 RomGbaNetBattleStepComm(u8 *ewram, u32 slAddr, u32 flag1187,
                           const struct RomGbaSioIoCbs *io,
                           const struct RomGbaCommCbs *commCbs) {
    u32 bs;
    if (!ewram || !ew_ok(0x0203F6D4u, 2u, 1u)) return 2u;
    ew_w8(ewram, 0x0203F6D5u, 2u);
    if (ew_r8(ewram, 0x0203F6D4u) == 0u) {
        u32 i;
        if (ew_ok(0x02037BC0u, 0x10u, 4u) && ew_ok(0x0203AC10u, 0x20u, 4u)) {
            for (i = 0u; i < 0x10u; i += 4u) {
                u32 w = ew_r32(ewram, 0x02037BC0u + i);
                ew_w32(ewram, 0x0203AC10u + i, w);
                ew_w32(ewram, 0x0203AC20u + i, w);
            }
        }
        return 2u;
    }
    {
        u32 st = RomGbaCommMainStep(ewram, io, commCbs);
        ew_w8(ewram, 0x0203F6D5u, (u8)st);
        if (flag1187 != 0u && st == 2u && ew_ok(slAddr + 0x18u, 4u, 4u)) {
            bs = ew_r32(ewram, slAddr + 0x18u);
            if (ew_ok(bs + 0x0Fu, 1u, 1u) && ew_r8(ewram, bs + 0x0Fu) == 0x47u) {
                if (RomGbaMultiSioGetPlayerStatus(ewram, 0u) != 1u ||
                    RomGbaMultiSioGetPlayerStatus(ewram, 3u) != 1u) {
                    ew_w8(ewram, 0x0203F6D5u, 4u);
                    return 4u;
                }
            }
        }
        return (u8)ew_r8(ewram, 0x0203F6D5u);
    }
}

/* RS/BM 0x08017B8E — Per-frame NetBattle packet exchange:
 * If commStatus != 8, unpacks P0 (0x0203AC10) & P1 (0x0203AC20) inputs, battle state,
 * debounce word, and bulk-transfer word; then packs local 16B packet at 0x02037BC0. */
void RomGbaNetBattleExchangeFrame(u8 *ewram, u32 slAddr, u32 commStatus,
                                  const struct RomGbaNetBattleExchangeCbs *cbs) {
    u32 bs;
    if (!ewram || !ew_ok(slAddr, 0x1Cu, 4u) || !ew_ok(0x0203F6D4u, 4u, 1u)) return;
    bs = ew_r32(ewram, slAddr + 0x18u);

    if (commStatus != 8u && ew_ok(0x0203AC10u, 0x20u, 4u) && ew_ok(bs, 0x18u, 1u)) {
        /* Unpack P0 (0x0203AC10 -> 0x0203E390) */
        u16 k0 = (u16)ew_r16(ewram, 0x0203AC10u);
        if ((k0 & 0xFC00u) != 0u) {
            if (cbs && cbs->push_side_input) cbs->push_side_input(0u, k0, cbs->ctx);
            ew_w8(ewram, bs + 0x14u, ew_r8(ewram, 0x0203AC18u));
            if (ew_ok(0x020374B0u + 0x2Cu, 2u, 2u)) {
                ew_w16(ewram, 0x020374B0u + 0x2Cu, ew_r16(ewram, 0x0203AC1Au));
            }
            {
                s8 idx0 = (s8)ew_r8(ewram, 0x0203AC12u);
                if (idx0 >= 0 && ew_ok(0x0203E390u + ((u32)idx0 << 2), 4u, 4u)) {
                    ew_w32(ewram, 0x0203E390u + ((u32)idx0 << 2), ew_r32(ewram, 0x0203AC14u));
                }
            }
        }
        /* Unpack P1 (0x0203AC20 -> 0x0203E490) */
        {
            u16 k1 = (u16)ew_r16(ewram, 0x0203AC20u);
            if (ew_r8(ewram, 0x0203F6D4u) == 0u || (k1 & 0xFC00u) != 0u) {
                if (cbs && cbs->push_side_input) cbs->push_side_input(1u, k1, cbs->ctx);
                ew_w8(ewram, bs + 0x15u, ew_r8(ewram, 0x0203AC28u));
                if (ew_ok(0x02037660u + 0x2Cu, 2u, 2u)) {
                    ew_w16(ewram, 0x02037660u + 0x2Cu, ew_r16(ewram, 0x0203AC2Au));
                }
                {
                    s8 idx1 = (s8)ew_r8(ewram, 0x0203AC22u);
                    if (idx1 >= 0 && ew_ok(0x0203E490u + ((u32)idx1 << 2), 4u, 4u)) {
                        ew_w32(ewram, 0x0203E490u + ((u32)idx1 << 2), ew_r32(ewram, 0x0203AC24u));
                    }
                }
            }
        }
    }

    /* Pack local 16-byte send packet at 0x02037BC0 */
    if (ew_ok(0x02037BC0u, 0x10u, 4u)) {
        u32 joyPtr = ew_r32(ewram, slAddr + 4u);
        u16 localKeys = ew_ok(joyPtr, 2u, 2u) ? (u16)ew_r16(ewram, joyPtr) : 0u;
        ew_w16(ewram, 0x02037BC0u, localKeys);
        if (ew_ok(bs + 0x11u, 1u, 1u)) {
            ew_w8(ewram, 0x02037BC8u, ew_r8(ewram, bs + 0x11u));
        }
        {
            u16 deb = ew_ok(0x0200A3D0u + 0x16u, 2u, 2u) ? (u16)ew_r16(ewram, 0x0200A3D0u + 0x16u) : 0u;
            ew_w16(ewram, 0x02037BCAu, deb);
        }
        ew_w16(ewram, 0x02037BCCu, (u16)RomGbaMultiSioGetSendErrCount(ewram));
        ew_w16(ewram, 0x02037BCEu, (u16)RomGbaMultiSioGetRecvErrCount(ewram));

        if ((ew_r8(ewram, 0x0203F6D6u) & 1u) != 0u) {
            s32 nextIdx = (s32)(s8)ew_r8(ewram, 0x0203F6D7u) - 1;
            ew_w8(ewram, 0x0203F6D7u, (u8)nextIdx);
            if (nextIdx >= 0) {
                ew_w8(ewram, 0x02037BC2u, (u8)nextIdx);
                if (ew_ok(0x0203BD40u + ((u32)nextIdx << 2), 4u, 4u)) {
                    ew_w32(ewram, 0x02037BC4u, ew_r32(ewram, 0x0203BD40u + ((u32)nextIdx << 2)));
                }
                return;
            }
        }
        ew_w8(ewram, 0x0203F6D6u, (u8)(ew_r8(ewram, 0x0203F6D6u) & (u8)~1u));
        ew_w8(ewram, 0x02037BC2u, 0xFFu);
    }
}

/* RS/BM 0x08006BFC — Battle start step 4: assign local side & mirror flag (0x0200A3C8). */
void RomGbaNetBattleAssignLocalSide(u8 *ewram, u32 battleStateAddr, u32 battleMode) {
    u8 side = (battleMode < 0x46u) ? 0u : (u8)RomGbaCommIsChild(ewram);
    if (!ewram) return;
    if (ew_ok(battleStateAddr + 0x0Du, 1u, 1u)) ew_w8(ewram, battleStateAddr + 0x0Du, side);
    if (ew_ok(0x0200A3C8u, 1u, 1u)) ew_w8(ewram, 0x0200A3C8u, side);
}
