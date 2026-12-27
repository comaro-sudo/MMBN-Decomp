/*
 * core_comm_rom.c — ROM-traced BN4 Link-Cable Game Protocol Layer (cprep40 Part B).
 *
 * Covers the game's comm wrapper above MultiSio (code_02.s 0x08034F60 BM +0x04;
 * code_03.s 0x080481F0..0x080487D0, all BM = RS + 0x08).
 *
 * Fixed EWRAM structures:
 *   0x0200A340 (0x40 B) : Live raw receive mirror (8 words x 4 players x 2 B)
 *   0x0200A3D0 (0x58 B) : CommState (+0=txMode, +1=rxMode, +2=screenType, +4=nPlayers,
 *                         +5=activeFlag, +6=startReq, +7=errLatch, +8=allReady62,
 *                         +0xA=subCmd, +0xC=waitTimer, +0x10..+0x18=debounce,
 *                         +0x1C/+0x20/+0x44=header fields, +0x34=txPayloadPtr,
 *                         +0x38/+0x3C=rxDeinterleavePtrs, +0x48=lastSioStatus, +0x54=delayCnt)
 *   0x0200A714 (4 B)    : VBlank sync-kick enable flag (1 = active)
 *   0x0200F760 (0x10 B) : Send packet buffer (8 u16 words)
 *   0x02009F10 (0x40 B) : Recv packet buffer (8 words x 4 players x 2 B)
 */

#include "core_ewram_rom.h"

/* RS 0x08034F60 / BM 0x08034F64 — Mirror raw SIOMULTI word into 0x0200A340[wordIdx*8 + playerIdx*2]. */
void RomGbaCommMirrorRecvWord(u8 *ewram, u16 word, u8 playerIdx, u8 wordIdx) {
    u32 addr = 0x0200A340u + ((u32)wordIdx << 3) + ((u32)playerIdx << 1);
    if (ewram && ew_ok(addr, 2u, 2u)) {
        ew_w16(ewram, addr, word);
    }
}

/* RS 0x080481F0 / BM 0x080481F8 — Return local MultiSio ID ([0x0200A3D0+0x48] & 3). */
u32 RomGbaCommGetMyId(const u8 *ewram) {
    return (ewram && ew_ok(0x0200A3D0u + 0x48u, 4u, 4u)) ? (ew_r32(ewram, 0x0200A3D0u + 0x48u) & 3u) : 0u;
}

/* RS 0x08048208 / BM 0x08048210 — Return 1 if child (id != 0), else 0 (parent). */
u32 RomGbaCommIsChild(const u8 *ewram) {
    return (RomGbaCommGetMyId(ewram) != 0u) ? 1u : 0u;
}

/* RS 0x080482A0 / BM 0x080482A8 — Enable VBlank MultiSio sync kick ([0x0200A714] = 1). */
void RomGbaCommEnableVBlankKick(u8 *ewram) {
    if (ewram && ew_ok(0x0200A714u, 4u, 4u)) ew_w32(ewram, 0x0200A714u, 1u);
}

/* RS 0x080482AC / BM 0x080482B4 — Disable VBlank MultiSio sync kick ([0x0200A714] = 0). */
void RomGbaCommDisableVBlankKick(u8 *ewram) {
    if (ewram && ew_ok(0x0200A714u, 4u, 4u)) ew_w32(ewram, 0x0200A714u, 0u);
}

/* RS 0x080482B6 / BM 0x080482BE — VBlank hook: calls MultiSioVBlankSyncKick if [0x0200A714] != 0. */
void RomGbaCommVBlankKick(u8 *ewram, const struct RomGbaSioIoCbs *io) {
    if (ewram && ew_ok(0x0200A714u, 4u, 4u) && ew_r32(ewram, 0x0200A714u) != 0u) {
        RomGbaMultiSioVBlankSyncKick(ewram, io);
    }
}

/* RS 0x080482CC / BM 0x080482D4 — Zero CommState (0x58B), SendBuf (0x10B), RecvBuf (0x40B). */
void RomGbaCommClearBuffers(u8 *ewram) {
    u32 i;
    if (!ewram) return;
    if (ew_ok(0x0200A3D0u, 0x58u, 2u)) {
        for (i = 0u; i < 0x58u; i += 2u) ew_w16(ewram, 0x0200A3D0u + i, 0u);
    }
    if (ew_ok(0x0200F760u, 0x10u, 2u)) {
        for (i = 0u; i < 0x10u; i += 2u) ew_w16(ewram, 0x0200F760u + i, 0u);
    }
    if (ew_ok(0x02009F10u, 0x40u, 2u)) {
        for (i = 0u; i < 0x40u; i += 2u) ew_w16(ewram, 0x02009F10u + i, 0u);
    }
}

/* RS 0x080482E8 / BM 0x080482F0 — Full MultiSio reset wrapper. */
void RomGbaCommResetDriver(u8 *ewram, const struct RomGbaSioIoCbs *io) {
    RomGbaMultiSioReset(ewram, io);
}

/* RS 0x080483D4 / BM 0x080483DC — Decode MultiSio_Main status word into 8-bit comm error flags. */
u32 RomGbaCommDecodeStatusErrors(u32 sioStatus) {
    u32 flags = 0u;
    if (sioStatus & 0x00000100u) flags |= 0x80u;
    if (sioStatus & 0x00400000u) flags |= 0x40u;
    if (sioStatus & 0x00020000u) flags |= 0x02u;
    if (sioStatus & 0x00010000u) flags |= 0x01u;
    if (sioStatus & 0x00040000u) flags |= 0x04u;
    if (sioStatus & 0x00080000u) flags |= 0x08u;
    if (sioStatus & 0x00100000u) flags |= 0x10u;
    if (sioStatus & 0x00200000u) flags |= 0x20u;
    return flags;
}

/* RS 0x08048728 / BM 0x08048730 — Check if 1-based player index is active (state != 2 && != 0xFF). */
u32 RomGbaCommIsPlayerActive(const u8 *ewram, u32 oneBasedIdx) {
    u8 st = RomGbaMultiSioGetPlayerStatus(ewram, (u8)(oneBasedIdx - 1u));
    return (st != 2u && st != 0xFFu) ? 1u : 0u;
}

/* RS 0x08048740 / BM 0x08048748 — Read peer word from 0x0200A340 mirror; *outErr=1 if no peer. */
u16 RomGbaCommReadPeerWord(const u8 *ewram, u32 wordIdx, u32 *outErr) {
    static const u8 kPeerOff[4] = { 0x02u, 0xFFu, 0xFFu, 0x04u }; /* dat_08048798 = 0x04FFFF02 */
    u32 myId = RomGbaCommGetMyId(ewram);
    u8 peerOff = kPeerOff[myId & 3u];
    if (peerOff == 0xFFu) {
        if (outErr) *outErr = 1u;
        return 0u;
    }
    if (outErr) *outErr = 0u;
    {
        u32 addr = 0x0200A340u + (wordIdx << 3) + (u32)peerOff;
        return (ewram && ew_ok(addr, 2u, 2u)) ? (u16)ew_r16(ewram, addr) : 0u;
    }
}

/* RS 0x0804879C / BM 0x080487A4 — 8-frame debounce of peer word in CommState (+0x10..+0x18). */
void RomGbaCommDebouncePeerWord(u8 *ewram, u32 commAddr, u16 word) {
    u16 prev, cnt;
    if (!ewram || !ew_ok(commAddr, 0x1Au, 2u)) return;
    prev = (u16)ew_r16(ewram, commAddr + 0x14u);
    if (word != prev) {
        ew_w16(ewram, commAddr + 0x14u, word);
        ew_w16(ewram, commAddr + 0x18u, 0u);
    }
    cnt = (u16)ew_r16(ewram, commAddr + 0x18u);
    if (cnt != 8u) {
        ew_w16(ewram, commAddr + 0x18u, (u16)(cnt + 1u));
        return;
    }
    if (ew_r16(ewram, commAddr + 0x12u) == 0u) {
        ew_w16(ewram, commAddr + 0x16u, word);
        ew_w16(ewram, commAddr + 0x10u, word);
        ew_w16(ewram, commAddr + 0x12u, word);
    } else {
        ew_w16(ewram, commAddr + 0x12u, ew_r16(ewram, commAddr + 0x10u));
        ew_w16(ewram, commAddr + 0x10u, word);
        ew_w16(ewram, commAddr + 0x16u, 0u);
    }
}

/* RS 0x0804847C / BM 0x08048484 — Pack 16-byte send packet into 0x0200F760 by CommState[+0]. */
void RomGbaCommPackSend(u8 *ewram) {
    const u32 comm = 0x0200A3D0u;
    const u32 sendBuf = 0x0200F760u;
    u8 mode;
    if (!ewram || !ew_ok(comm, 0x58u, 4u) || !ew_ok(sendBuf, 0x10u, 4u)) return;
    mode = (u8)ew_r8(ewram, comm + 0u);
    if (mode == 0u) {
        /* 0x080484B0: 0x0060 session header packet */
        ew_w32(ewram, sendBuf + 0x04u, ew_r32(ewram, comm + 0x1Cu));
        ew_w16(ewram, sendBuf + 0x02u, ew_r16(ewram, comm + 0x0Au));
        ew_w32(ewram, sendBuf + 0x0Cu, ew_r32(ewram, comm + 0x44u));
        ew_w32(ewram, sendBuf + 0x08u, ew_r32(ewram, comm + 0x20u));
        ew_w16(ewram, sendBuf + 0x00u, 0x0060u);
    } else if (mode == 4u) {
        /* 0x080484C8 -> 0x080484F0 / 0x08048504: copy 16B payload from [comm+0x34] */
        u32 src = ew_r32(ewram, comm + 0x34u);
        u32 i;
        for (i = 0u; i < 0x10u; i += 2u) {
            u16 v = ew_ok(src + i, 2u, 2u) ? (u16)ew_r16(ewram, src + i) : 0u;
            ew_w16(ewram, sendBuf + i, v);
        }
    } else if (mode == 8u) {
        /* 0x08048518: 0x0062 ready/barrier packet */
        ew_w16(ewram, sendBuf + 0x02u, ew_r16(ewram, comm + 0x0Au));
        ew_w16(ewram, sendBuf + 0x04u, ew_r16(ewram, comm + 0x1Cu));
        ew_w16(ewram, sendBuf + 0x00u, 0x0062u);
    } else if (mode == 0x0Cu) {
        /* 0x08048528: countdown [comm+0x54] -> mode 4, zero sendBuf */
        u32 cnt = ew_r32(ewram, comm + 0x54u) - 1u;
        u32 i;
        ew_w32(ewram, comm + 0x54u, cnt);
        if (cnt == 0u) ew_w8(ewram, comm + 0u, 4u);
        for (i = 0u; i < 0x10u; i += 2u) ew_w16(ewram, sendBuf + i, 0u);
    }
}

/* RS 0x080485C4 / BM 0x080485CC — Deinterleave 2 active players' recv packets from 0x02009F10. */
u32 RomGbaCommDeinterleaveRecv(u8 *ewram) {
    const u32 comm = 0x0200A3D0u;
    u32 r5 = 0x02009F10u;
    u32 off0 = 0u, off1 = 0u;
    u32 found = 0u;
    u32 pOff;
    if (!ewram || !ew_ok(comm, 0x40u, 4u) || !ew_ok(r5, 0x40u, 2u)) return 0u;

    for (pOff = 0u; pOff < 8u; pOff += 2u) {
        if (RomGbaCommIsPlayerActive(ewram, (pOff >> 1) + 1u)) {
            if (found == 0u) off0 = pOff;
            else off1 = pOff;
            found++;
        }
    }
    {
        u32 dst0 = ew_r32(ewram, comm + 0x38u);
        u32 dst1 = ew_r32(ewram, comm + 0x3Cu);
        s32 rem = (s32)ew_r32(ewram, comm + 0x20u);
        u32 guard = 0u;
        /* Bounded to max 8 words (64-byte recv buffer) to prevent OOB on bad length. */
        do {
            if (ew_ok(r5 + off0, 2u, 2u) && ew_ok(dst0, 2u, 2u)) {
                ew_w16(ewram, dst0, ew_r16(ewram, r5 + off0));
            }
            if (ew_ok(r5 + off1, 2u, 2u) && ew_ok(dst1, 2u, 2u)) {
                ew_w16(ewram, dst1, ew_r16(ewram, r5 + off1));
            }
            r5 += 8u;
            dst0 += 2u;
            dst1 += 2u;
            rem -= 2;
            guard++;
        } while (rem > 0 && guard < 8u);
    }
    return 0u;
}

/* RS 0x08048620 / BM 0x08048628 — Check all active players sent 0x0062, set [comm+8]=1 & dec [+0xC]. */
u32 RomGbaCommWaitReady62(u8 *ewram, s32 nPlayers) {
    const u32 comm = 0x0200A3D0u;
    u32 r5 = 0x02009F10u;
    if (!ewram || !ew_ok(comm, 0x10u, 2u) || !ew_ok(r5, 0x40u, 2u)) return 0u;

    if (ew_r8(ewram, comm + 8u) == 0u) {
        u32 idx = 0u;
        s32 rem = nPlayers;
        u32 guard = 0u;
        while (rem > 0 && guard < 4u) {
            if (RomGbaCommIsPlayerActive(ewram, idx + 1u)) {
                if (ew_r16(ewram, r5) != 0x0062u) {
                    return 0u;
                }
            }
            idx++;
            r5 += 2u;
            rem--;
            guard++;
        }
        ew_w8(ewram, comm + 8u, 1u);
    }
    {
        u16 t = (u16)ew_r16(ewram, comm + 0x0Cu);
        if (t != 0u) ew_w16(ewram, comm + 0x0Cu, (u16)(t - 1u));
    }
    return 0u;
}

/* RS 0x08048548 / BM 0x08048550 — Unpack received packet by CommState[+1] & screenType [+2]. */
u32 RomGbaCommUnpackRecv(u8 *ewram, s32 nPlayers, const struct RomGbaCommCbs *cbs) {
    const u32 comm = 0x0200A3D0u;
    u8 rxMode, screenType;
    if (!ewram || !ew_ok(comm, 0x10u, 1u)) return 0u;
    ew_w8(ewram, comm + 5u, 1u);
    rxMode = (u8)ew_r8(ewram, comm + 1u);
    screenType = (u8)ew_r8(ewram, comm + 2u);

    if (rxMode == 0u) {
        if ((screenType == 1u || screenType == 2u) && cbs && cbs->rx_screen_handler) {
            return cbs->rx_screen_handler(cbs->ctx, 0u, screenType, nPlayers);
        }
        return 0u;
    }
    if (rxMode == 4u) {
        if ((screenType == 1u || screenType == 2u) && cbs && cbs->rx_screen_handler) {
            return cbs->rx_screen_handler(cbs->ctx, 4u, screenType, nPlayers);
        }
        return RomGbaCommDeinterleaveRecv(ewram);
    }
    if (rxMode == 8u) {
        return RomGbaCommWaitReady62(ewram, nPlayers);
    }
    return 0u;
}

/* RS 0x08048440 / BM 0x08048448 — Pack send, check status errors, debounce peer word -> 2/4/8. */
u32 RomGbaCommStepActive(u8 *ewram, u32 sioStatus) {
    u32 errFlags;
    RomGbaCommPackSend(ewram);
    errFlags = RomGbaCommDecodeStatusErrors(sioStatus);
    if ((errFlags & 0x7Fu) != 0u) return 4u;
    if ((errFlags & 0x80u) != 0u) return 8u;
    {
        u32 peerErr = 0u;
        u16 w = RomGbaCommReadPeerWord(ewram, 4u, &peerErr);
        if (peerErr == 0u) {
            RomGbaCommDebouncePeerWord(ewram, 0x0200A3D0u, w);
        }
    }
    return 2u;
}

/* RS 0x080482F0 / BM 0x080482F8 — Top-level per-frame comm step (returns 0/2/4/8/0x10). */
u32 RomGbaCommMainStep(u8 *ewram, const struct RomGbaSioIoCbs *io,
                       const struct RomGbaCommCbs *cbs) {
    const u32 comm = 0x0200A3D0u;
    u32 sioStatus, nPlayers, res = 0u;
    u32 linkState;
    if (!ewram || !ew_ok(comm, 0x58u, 4u)) return 0u;

    sioStatus = (cbs && cbs->multi_sio_main)
        ? cbs->multi_sio_main(cbs->ctx, comm + 6u, 0x0200F760u, 0x02009F10u)
        : 0u;
    ew_w32(ewram, comm + 0x48u, sioStatus);

    linkState = (cbs && cbs->get_link_state)
        ? cbs->get_link_state(cbs->ctx)
        : (u32)RomGbaMultiSioGetState(ewram);
    (void)io;

    if (linkState == 1u) {
        u32 flag118B = (cbs && cbs->test_event_flag_118b) ? cbs->test_event_flag_118b(cbs->ctx) : 0u;
        if (flag118B != 0u && ew_r16(ewram, comm + 0x0Cu) != 0u) {
            ew_w16(ewram, comm + 0x0Cu, (u16)(ew_r16(ewram, comm + 0x0Cu) - 1u));
        } else {
            ew_w8(ewram, comm + 6u, 1u);
        }
    } else if (linkState == 2u) {
        if (ew_r8(ewram, comm + 7u) == 2u) {
            ew_w8(ewram, comm + 7u, 0xFFu);
        } else {
            ew_w8(ewram, comm + 7u, 2u);
            ew_w8(ewram, comm + 6u, 1u);
        }
    }

    nPlayers = (sioStatus & 0x1Cu) >> 2;
    ew_w8(ewram, comm + 4u, (u8)nPlayers);

    if ((sioStatus & 0x20u) != 0u) {
        if (nPlayers < 2u || (sioStatus & 0x40u) == 0u) {
            if ((sioStatus & 0x00200000u) != 0u) res = 4u;
            return res;
        }
    } else if ((sioStatus & 0x40u) == 0u) {
        return res;
    }

    res = RomGbaCommStepActive(ewram, sioStatus);
    if (res == 2u) {
        u32 rxRes = RomGbaCommUnpackRecv(ewram, (s32)nPlayers, cbs);
        if (rxRes != 0u) {
            if (rxRes == 2u) res = 0x10u;
            else if (rxRes == 0x20u) res = 4u;
            else res = 8u;
        }
    }
    return res;
}
