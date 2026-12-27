#include "core_ewram_rom.h"

/*
 * core_sio_rom.c — ROM-traced Nintendo AGB MultiSio (16-bit Multi-Play SIO) Driver
 *   (code_10.s 0x08110C08..0x08111864, all BM = RS + 0x14; cprep39)
 *
 * All GBA I/O register accesses (0x0400010C..0x04000208) go through RomGbaSioIoCbs
 * so the PC/console ports can swap the link cable for network transport without
 * touching raw 0x04000xxx pointers.
 *
 * EWRAM layout (0x02010D00..0x02011698):
 *   0x020078B0..0x020078BC : IME backup & IRQ scratch flags
 *   0x02010CF0 / 0x02010CF4: send / recv error counters (> 5 => link error)
 *   0x02010CF8 (4 B)       : saved transfer state
 *   0x02010CFC (1 B)       : retry / frame counter
 *   0x02010D00 (0x998 B)   : MultiSioArea (state, id, send ring 8x30 u16, recv ring 4x8x30 u16)
 */

static u16 sio_io_r16(const struct RomGbaSioIoCbs *io, u32 regAddr) {
    return (io && io->read16) ? io->read16(regAddr, io->ctx) : 0u;
}

static void sio_io_w16(const struct RomGbaSioIoCbs *io, u32 regAddr, u16 val) {
    if (io && io->write16) {
        io->write16(regAddr, val, io->ctx);
    }
}

static void sio_io_w32(const struct RomGbaSioIoCbs *io, u32 regAddr, u32 val) {
    if (io && io->write32) {
        io->write32(regAddr, val, io->ctx);
    } else if (io && io->write16) {
        io->write16(regAddr, (u16)(val & 0xFFFFu), io->ctx);
        io->write16(regAddr + 2u, (u16)(val >> 16), io->ctx);
    }
}

static void sio_zero_ewram(u8 *ewram, u32 addr, u32 byteLen) {
    u32 i;
    if (!ewram || !ew_ok(addr, byteLen, 1u)) {
        return;
    }
    for (i = 0u; i < byteLen; ++i) {
        ew_w8(ewram, addr + i, 0u);
    }
}

/* 0x08110C08 (BM 0x08110C1C): disables Serial & Timer 3 IRQs, resets SIOCNT=0x2000, zeroes MultiSioArea. */
void RomGbaMultiSioDisable(u8 *ewram, const struct RomGbaSioIoCbs *io) {
    u16 ime, ie;
    if (!ewram || !ew_ok(0x020078B0u, 2u, 2u) || !ew_ok(0x02010CF8u, 0x9A0u, 4u)) {
        return;
    }
    ime = sio_io_r16(io, 0x04000208u);
    ew_w16(ewram, 0x020078B0u, ime);
    sio_io_w16(io, 0x04000208u, 0u);
    ie = sio_io_r16(io, 0x04000200u);
    sio_io_w16(io, 0x04000200u, (u16)(ie & 0xFF3Fu));
    sio_io_w16(io, 0x04000208u, ime);

    sio_io_w16(io, 0x04000128u, 0x2000u); /* SIOCNT: multi-play idle */
    sio_io_w16(io, 0x0400010Eu, 0u);      /* TM3CNT_H: stop timer 3 */
    sio_io_w16(io, 0x04000202u, 0x00C0u); /* IF: ack Timer3 + Serial */

    sio_zero_ewram(ewram, 0x02010D00u, 0x0998u); /* CpuSet 0x05000266 = 0x266 u32s */
    sio_zero_ewram(ewram, 0x02010CF8u, 4u);
    ew_w8(ewram, 0x02010CF9u, 0u);
}

/* 0x08110C88 (BM 0x08110C9C): configures 16-bit Multi-Play SIO (115200 bps, SIOCNT=0x6003, RCNT=0, IE|=0x80). */
void RomGbaMultiSioInit(u8 *ewram, const struct RomGbaSioIoCbs *io) {
    u16 ime, ie, siocnt;
    if (!ewram || !ew_ok(0x020078B0u, 0x0Cu, 2u) || !ew_ok(0x02010CF0u, 0x9A8u, 4u)) {
        return;
    }
    ime = sio_io_r16(io, 0x04000208u);
    sio_io_w16(io, 0x04000208u, 0u);
    ie = sio_io_r16(io, 0x04000200u);
    sio_io_w16(io, 0x04000200u, (u16)(ie & 0xFF3Fu));
    sio_io_w16(io, 0x04000208u, ime);

    sio_io_w16(io, 0x04000134u, 0u);      /* RCNT = 0 (normal/multi-play mode) */
    sio_io_w16(io, 0x04000128u, 0x2000u); /* SIOCNT = multi-play */
    siocnt = sio_io_r16(io, 0x04000128u);
    sio_io_w16(io, 0x04000128u, (u16)(siocnt | 0x4003u)); /* IRQ enable + 115200 bps */

    ime = sio_io_r16(io, 0x04000208u);
    ew_w16(ewram, 0x020078B0u, ime);
    sio_io_w16(io, 0x04000208u, 0u);
    ie = sio_io_r16(io, 0x04000200u);
    sio_io_w16(io, 0x04000200u, (u16)(ie | 0x0080u)); /* enable Serial IRQ */
    sio_io_w16(io, 0x04000208u, ime);

    sio_io_w16(io, 0x0400012Au, 0u); /* SIOMLT_SEND = 0 */
    sio_io_w32(io, 0x04000120u, 0u); /* SIOMULTI0..1 = 0 */
    sio_io_w32(io, 0x04000124u, 0u); /* SIOMULTI2..3 = 0 */

    sio_zero_ewram(ewram, 0x02010D00u, 0x0998u);
    sio_zero_ewram(ewram, 0x02010CF8u, 4u);
    ew_w8(ewram, 0x020078B2u, 0u);
    ew_w8(ewram, 0x020078B3u, 0u);
    ew_w8(ewram, 0x020078B5u, 0u);
    ew_w8(ewram, 0x02010CF0u, 0u);
    ew_w8(ewram, 0x02010CF4u, 0u);
    ew_w8(ewram, 0x020078B6u, 0u);
    ew_w16(ewram, 0x020078B8u, 0u);
    ew_w16(ewram, 0x020078BAu, 0u);
}

/* 0x08110D70 (BM 0x08110D84): full reset (MultiSioInit followed by MultiSioDisable). */
void RomGbaMultiSioReset(u8 *ewram, const struct RomGbaSioIoCbs *io) {
    RomGbaMultiSioInit(ewram, io);
    RomGbaMultiSioDisable(ewram, io);
}

/* 0x08110EA0 (BM 0x08110EB4): checks SIOCNT bits 2..3 == 8 (parent & all ready) and id==0. */
void RomGbaMultiSioCheckParent(u8 *ewram, const struct RomGbaSioIoCbs *io) {
    u32 bits;
    if (!ewram || !ew_ok(0x02010D00u, 4u, 1u)) {
        return;
    }
    bits = (u32)sio_io_r16(io, 0x04000128u) & 0x0Cu;
    if (bits == 8u && ew_r8(ewram, 0x02010D02u) == 0u) {
        ew_w8(ewram, 0x02010D00u, 8u);
    } else {
        ew_w8(ewram, 0x02010D00u, 0u);
    }
}

/* 0x08110ECC (BM 0x08110EE0): arms Timer 3 (TM3CNT_L=0xFF7C, TM3CNT_H=0x0041, IE|=0x40) if parent. */
void RomGbaMultiSioTimerInit(u8 *ewram, const struct RomGbaSioIoCbs *io) {
    u16 ime, ie;
    if (!ewram || !ew_ok(0x02010D00u, 1u, 1u) || !ew_ok(0x020078B0u, 2u, 2u)) {
        return;
    }
    if (ew_r8(ewram, 0x02010D00u) == 0u) {
        return;
    }
    sio_io_w16(io, 0x0400010Cu, 0xFF7Cu);
    sio_io_w16(io, 0x0400010Eu, 0x0041u);
    ime = sio_io_r16(io, 0x04000208u);
    ew_w16(ewram, 0x020078B0u, ime);
    sio_io_w16(io, 0x04000208u, 0u);
    ie = sio_io_r16(io, 0x04000200u);
    sio_io_w16(io, 0x04000200u, (u16)(ie | 0x0040u));
    sio_io_w16(io, 0x04000208u, ime);
}

/* 0x08110D80 (BM 0x08110D94): per-frame MultiSio state machine (states 0..4), returns packed status word. */
u32 RomGbaMultiSioMain(u8 *ewram, u32 cmdAddr, u32 sendBufAddr, u32 recvBufAddr,
                       const struct RomGbaSioIoCbs *io,
                       RomGbaSioBufCopyFn sendCopyFn,
                       RomGbaSioBufCopyFn recvCopyFn, void *ctx) {
    u8 state, cmd;
    u32 res;
    if (!ewram || !ew_ok(0x02010D00u, 0x20u, 1u) || !ew_ok(cmdAddr, 1u, 1u)) {
        return 0u;
    }
    state = ew_r8(ewram, 0x02010D01u);
    switch (state) {
    case 0u:
        RomGbaMultiSioDisable(ewram, io);
        ew_w8(ewram, 0x02010D01u, 1u);
        break;
    case 1u:
        if (ew_r8(ewram, cmdAddr) == 1u) {
            RomGbaMultiSioInit(ewram, io);
            ew_w8(ewram, 0x02010D01u, 2u);
        }
        break;
    case 2u:
        cmd = ew_r8(ewram, cmdAddr);
        if (cmd == 1u) {
            if (ew_r8(ewram, 0x02010D00u) != 0u && ew_r8(ewram, 0x02010D03u) > 1u) {
                ew_w8(ewram, 0x02010D10u, 1u);
            }
        } else if (cmd == 2u) {
            ew_w8(ewram, 0x02010D01u, 0u);
            sio_io_w16(io, 0x0400012Au, 0u);
        } else {
            RomGbaMultiSioCheckParent(ewram, io);
        }
        break;
    case 3u:
        RomGbaMultiSioTimerInit(ewram, io);
        ew_w8(ewram, 0x02010D01u, 4u);
        /* fallthrough to state 4 */
        if (sendCopyFn) sendCopyFn(sendBufAddr, ctx);
        if (recvCopyFn) recvCopyFn(recvBufAddr, ctx);
        break;
    case 4u:
        if (sendCopyFn) sendCopyFn(sendBufAddr, ctx);
        if (recvCopyFn) recvCopyFn(recvBufAddr, ctx);
        break;
    default:
        break;
    }
    ew_w8(ewram, cmdAddr, 0u);

    res = (u32)ew_r8(ewram, 0x02010D02u) | ((u32)ew_r8(ewram, 0x02010D03u) << 2);
    if (ew_r8(ewram, 0x02010D00u) == 8u) {
        res |= 0x20u;
    }
    if (ew_r8(ewram, 0x02010D01u) == 4u) {
        res |= 0x40u;
    }
    res |= ((u32)ew_r8(ewram, 0x02010D0Cu) << 8);
    res |= ((u32)ew_r8(ewram, 0x02010D11u) << 9);
    res |= ((u32)ew_r8(ewram, 0x02010D12u) << 16);
    res |= ((u32)ew_r8(ewram, 0x02010D13u) << 17);
    res |= ((u32)ew_r8(ewram, 0x02010D14u) << 18);
    res |= ((u32)ew_r8(ewram, 0x02010D15u) << 20);
    if (ew_r8(ewram, 0x02010D02u) > 3u) {
        res |= 0x00400000u; /* 0x80 << 15 */
    }
    return res;
}

/* 0x0811126C (BM 0x08111280): sets SIOCNT bit 7 (Start/Busy) to trigger multi-play transfer. */
void RomGbaMultiSioStartTransfer(const struct RomGbaSioIoCbs *io) {
    u16 siocnt = sio_io_r16(io, 0x04000128u);
    sio_io_w16(io, 0x04000128u, (u16)(siocnt | 0x0080u));
}

/* 0x081116DC (BM 0x081116F0): stops Timer 3 (clears bit 7 of TM3CNT_H) and reloads TM3CNT_L=0xFF7C if parent. */
void RomGbaMultiSioTimerStop(const u8 *ewram, const struct RomGbaSioIoCbs *io) {
    u16 tm3h;
    if (!ewram || !ew_ok(0x02010D00u, 1u, 1u)) {
        return;
    }
    if (ew_r8(ewram, 0x02010D00u) == 0u) {
        return;
    }
    tm3h = sio_io_r16(io, 0x0400010Eu);
    sio_io_w16(io, 0x0400010Eu, (u16)(tm3h & 0xFF7Fu));
    sio_io_w16(io, 0x0400010Cu, 0xFF7Cu);
}

/* 0x081111BC (BM 0x081111D0): Timer 3 IRQ handler — stops timer and starts next SIO transfer. */
void RomGbaMultiSioTimerIntr(const u8 *ewram, const struct RomGbaSioIoCbs *io) {
    RomGbaMultiSioTimerStop(ewram, io);
    RomGbaMultiSioStartTransfer(io);
}

/* 0x08111710 (BM 0x08111724): resets send/recv idx when recvIdx==8, else starts Timer 3 if parent. */
void RomGbaMultiSioTimerRestartOrReset(u8 *ewram, const struct RomGbaSioIoCbs *io) {
    if (!ewram || !ew_ok(0x02010D00u, 0x2Au, 1u)) {
        return;
    }
    if (ew_r8(ewram, 0x02010D29u) == 8u) {
        ew_w8(ewram, 0x02010D28u, 0u);
        ew_w8(ewram, 0x02010D29u, 0u);
    } else if (ew_r8(ewram, 0x02010D00u) != 0u) {
        u16 tm3h = sio_io_r16(io, 0x0400010Eu);
        sio_io_w16(io, 0x0400010Eu, (u16)(tm3h | 0x0080u));
    }
}

/* 0x08111744 (BM 0x08111758): clears send ring indices and fills 8x30 u16 send ring at 0x02010D30 with 0xEFFF. */
void RomGbaMultiSioClearSendBuf(u8 *ewram) {
    u32 r, c;
    if (!ewram || !ew_ok(0x02010D00u, 0x214u, 2u)) {
        return;
    }
    ew_w8(ewram, 0x02010D00u + 0x211u, 0u);
    ew_w8(ewram, 0x02010D00u + 0x210u, 0u);
    for (r = 0u; r < 8u; ++r) {
        for (c = 0u; c < 30u; ++c) {
            ew_w16(ewram, 0x02010D30u + r * 60u + c * 2u, 0xEFFFu);
        }
    }
}

/* 0x08111794 (BM 0x081117A8): clears recv ring indices and fills 4x8x30 u16 recv ring at 0x02010F14 with 0xEFFF. */
void RomGbaMultiSioClearRecvBuf(u8 *ewram) {
    u32 p, r, c;
    if (!ewram || !ew_ok(0x02010D00u, 0x998u, 2u)) {
        return;
    }
    ew_w8(ewram, 0x02010D00u + 0x995u, 0u);
    ew_w8(ewram, 0x02010D00u + 0x994u, 0u);
    for (p = 0u; p < 4u; ++p) {
        for (r = 0u; r < 8u; ++r) {
            for (c = 0u; c < 30u; ++c) {
                ew_w16(ewram, 0x02010F14u + p * 480u + r * 60u + c * 2u, 0xEFFFu);
            }
        }
    }
}

/* 0x08111800 (BM 0x08111814): returns MultiSio state [0x02010D01]. */
u8 RomGbaMultiSioGetState(const u8 *ewram) {
    return (ewram && ew_ok(0x02010D01u, 1u, 1u)) ? ew_r8(ewram, 0x02010D01u) : 0u;
}

/* 0x0811180C (BM 0x08111820): returns recv packet index [0x02010D29]. */
u8 RomGbaMultiSioGetRecvIdx(const u8 *ewram) {
    return (ewram && ew_ok(0x02010D29u, 1u, 1u)) ? ew_r8(ewram, 0x02010D29u) : 0u;
}

/* 0x08111818 (BM 0x0811182C): sets retry/frame counter [0x02010CFC]. */
void RomGbaMultiSioSetRetryCounter(u8 *ewram, u8 val) {
    if (ewram && ew_ok(0x02010CFCu, 1u, 1u)) {
        ew_w8(ewram, 0x02010CFCu, val);
    }
}

/* 0x08111824 (BM 0x08111838): returns per-player status byte [0x02010D2A + idx]. */
u8 RomGbaMultiSioGetPlayerStatus(const u8 *ewram, u8 idx) {
    u32 addr = 0x02010D2Au + (u32)idx;
    return (ewram && ew_ok(addr, 1u, 1u)) ? ew_r8(ewram, addr) : 0u;
}

/* 0x08111838 (BM 0x0811184C): returns send error counter [0x02010CF0]. */
u8 RomGbaMultiSioGetSendErrCount(const u8 *ewram) {
    return (ewram && ew_ok(0x02010CF0u, 1u, 1u)) ? ew_r8(ewram, 0x02010CF0u) : 0u;
}

/* 0x08111844 (BM 0x08111858): returns recv error counter [0x02010CF4]. */
u8 RomGbaMultiSioGetRecvErrCount(const u8 *ewram) {
    return (ewram && ew_ok(0x02010CF4u, 1u, 1u)) ? ew_r8(ewram, 0x02010CF4u) : 0u;
}

/* 0x08111850 (BM 0x08111864): returns 1 if sendErr > 5 or recvErr > 5, else 0. */
u32 RomGbaMultiSioHasLinkError(const u8 *ewram) {
    if (!ewram || !ew_ok(0x02010CF0u, 5u, 1u)) {
        return 0u;
    }
    return (ew_r8(ewram, 0x02010CF0u) > 5u || ew_r8(ewram, 0x02010CF4u) > 5u) ? 1u : 0u;
}
