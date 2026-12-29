/*
 * core_cutscene_wrap_rom.c -- ROM-traced small cutscene-op callees (cprep72).
 *
 * 10 functions:
 *   0x08043190 (BM 0x08043198) -> RomGbaCsSetFlag1165Cb
 *   0x080431A8 (BM 0x080431B0) -> RomGbaCsClearFlag1165Cb
 *   0x080431B4 (BM 0x080431BC) -> RomGbaCsSetState2
 *   0x0802BDE8 (BM 0x0802BDEC) -> RomGbaCsCamStartCb
 *   0x0802BDFA (BM 0x0802BDFE) -> RomGbaCsCamStopCb
 *   0x08025FCA (BM 0x08025FCE) -> RomGbaCamSetSource
 *   0x0804E558 (BM 0x0804E560) -> RomGbaDialogueCloseCb
 *   0x08053908 (BM 0x08053914) -> RomGbaDialogueClearFlags
 *   0x080A6D7C (BM 0x080A6D88) -> RomGbaCsNpcSetFacingFlagCb
 *   0x0802519C (BM 0x080251A0) -> RomGbaSetEventFlagLogged1200Cb
 */

#include "modern_api.h"

#define CW_EWRAM_BASE 0x02000000u
#define CW_EWRAM_SIZE 0x00040000u

static int cw_ew_ok(u32 addr, u32 n) {
    if (addr < CW_EWRAM_BASE) return 0;
    {
        u32 off = addr - CW_EWRAM_BASE;
        return (off <= CW_EWRAM_SIZE && n <= CW_EWRAM_SIZE - off);
    }
}

static u32 cw_rd32(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !cw_ew_ok(addr, 4u)) return 0u;
    o = addr - CW_EWRAM_BASE;
    return (u32)ewram[o] | ((u32)ewram[o + 1u] << 8) |
           ((u32)ewram[o + 2u] << 16) | ((u32)ewram[o + 3u] << 24);
}

static void cw_wr8(u8 *ewram, u32 addr, u8 v) {
    if (!ewram || !cw_ew_ok(addr, 1u)) return;
    ewram[addr - CW_EWRAM_BASE] = v;
}

static void cw_wr32(u8 *ewram, u32 addr, u32 v) {
    u32 o;
    if (!ewram || !cw_ew_ok(addr, 4u)) return;
    o = addr - CW_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
    ewram[o + 2u] = (u8)((v >> 16) & 0xFFu);
    ewram[o + 3u] = (u8)((v >> 24) & 0xFFu);
}

/* 0x08043190 (BM 0x08043198): SetEventFlagPair(0x11, 0x65), [gs+0x1C]=0xFF, sub_080431B4 */
void RomGbaCsSetFlag1165Cb(u8 *ewram, u32 slAddr,
                           const struct RomGbaCsSetFlag1165Calls *calls,
                           void *ctx) {
    u32 gs;
    if (calls && calls->setEventFlagPair) {
        calls->setEventFlagPair(ctx, 0x11u, 0x65u);
    }
    gs = cw_rd32(ewram, slAddr + 0x40u);
    cw_wr8(ewram, gs + 0x1Cu, 0xFFu);
    if (calls && calls->csSetState2) {
        calls->csSetState2(ctx);
    }
}

/* 0x080431A8 (BM 0x080431B0): ClearEventFlagHL(0x11, 0x65) */
void RomGbaCsClearFlag1165Cb(void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo),
                             void *ctx) {
    if (clearEventFlagHL) {
        clearEventFlagHL(ctx, 0x11u, 0x65u);
    }
}

/* 0x080431B4 (BM 0x080431BC): leaf, [gs+2] = 2; returns r0 = 2 */
u32 RomGbaCsSetState2(u8 *ewram, u32 slAddr) {
    u32 gs = cw_rd32(ewram, slAddr + 0x40u);
    cw_wr8(ewram, gs + 2u, 2u);
    return 2u;
}

/* 0x0802BDE8 (BM 0x0802BDEC): [0x0200A4E0]=scriptPtr, [0x0200A4E4]=0, CamSetSource(0, 0x0200A4E0) */
void RomGbaCsCamStartCb(u8 *ewram, u32 scriptPtr,
                        void (*camSetSource)(void *ctx, u32 mode, u32 ptr),
                        void *ctx) {
    cw_wr32(ewram, 0x0200A4E0u, scriptPtr);
    cw_wr32(ewram, 0x0200A4E4u, 0u);
    if (camSetSource) {
        camSetSource(ctx, 0u, 0x0200A4E0u);
    }
}

/* 0x0802BDFA (BM 0x0802BDFE): CamSetSource(1, [[sl+0x40]+0x28] + 0x24) */
void RomGbaCsCamStopCb(const u8 *ewram, u32 slAddr,
                       void (*camSetSource)(void *ctx, u32 mode, u32 ptr),
                       void *ctx) {
    u32 gs = cw_rd32(ewram, slAddr + 0x40u);
    u32 pl = cw_rd32(ewram, gs + 0x28u);
    if (camSetSource) {
        camSetSource(ctx, 1u, pl + 0x24u);
    }
}

/* 0x08025FCA (BM 0x08025FCE): leaf, cam=[sl+0x0C]; [cam+3]=mode; [cam+0x10]=ptr */
void RomGbaCamSetSource(u8 *ewram, u32 slAddr, u32 mode, u32 ptr) {
    u32 cam = cw_rd32(ewram, slAddr + 0x0Cu);
    cw_wr8(ewram, cam + 3u, (u8)(mode & 0xFFu));
    cw_wr32(ewram, cam + 0x10u, ptr);
}

/* 0x0804E558 (BM 0x0804E560): [[sl+0x2C]] = 0, DialogueClearFlags(0xC8) */
void RomGbaDialogueCloseCb(u8 *ewram, u32 slAddr,
                           void (*dialogueClearFlags)(void *ctx, u32 mask),
                           void *ctx) {
    u32 dlg = cw_rd32(ewram, slAddr + 0x2Cu);
    cw_wr8(ewram, dlg, 0u);
    if (dialogueClearFlags) {
        dialogueClearFlags(ctx, 0xC8u);
    }
}

/* 0x08053908 (BM 0x08053914): leaf, [0x0200A600] &= ~mask
 * (Named *53908 to avoid colliding with existing RomGbaDialogueClearFlags in core_cutscene_vm_rom.c.) */
void RomGbaDialogueClearFlags53908(u8 *ewram, u32 mask) {
    u32 v = cw_rd32(ewram, 0x0200A600u);
    cw_wr32(ewram, 0x0200A600u, v & ~mask);
}

/* 0x080A6D7C (BM 0x080A6D88): [0x0200B1F2] = facing, SetEventFlagPair(0x11, 0x7A) */
void RomGbaCsNpcSetFacingFlagCb(u8 *ewram, u32 facing,
                                void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo),
                                void *ctx) {
    cw_wr8(ewram, 0x0200B1F2u, (u8)(facing & 0xFFu));
    if (setEventFlagPair) {
        setEventFlagPair(ctx, 0x11u, 0x7Au);
    }
}

/* 0x0802519C (BM 0x080251A0): SetEventFlagLogged1200
 * Calls SetEventFlag(flag), SetEventFlag((flag - 0x1200) + 0x1400),
 * then appends (rel & 0x3F) to the 64-byte log ring at 0x020017A0 + ((rel>>6)<<6)
 * with count at 0x02001500 + ((rel>>6)<<2). Returns new count in r0. */
u32 RomGbaSetEventFlagLogged1200Cb(u8 *ewram, u32 flag,
                                   void (*setEventFlag)(void *ctx, u32 flagId),
                                   void *ctx) {
    u32 rel;
    u32 ringOff;
    u32 cntAddr;
    u32 cnt;

    if (setEventFlag) {
        setEventFlag(ctx, flag);
        setEventFlag(ctx, (flag - 0x1200u) + 0x1400u);
    }
    rel = flag - 0x1200u;
    ringOff = (rel >> 6) << 6;
    cntAddr = 0x02001500u + (ringOff >> 4);
    cnt = cw_rd32(ewram, cntAddr);
    cw_wr8(ewram, 0x020017A0u + ringOff + cnt, (u8)(rel & 0x3Fu));
    cnt += 1u;
    cw_wr32(ewram, cntAddr, cnt);
    return cnt;
}
