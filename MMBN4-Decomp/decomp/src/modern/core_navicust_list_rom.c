/*
 * cprep101: NaviCust map tests, shop and pack lists, text drawing (code_03.s, code_04.s).
 * EWRAM-only, ROM-traced C; every bl / indirect / BIOS svc goes through a callback.
 */
#include "core_ewram_rom.h"

static inline u32 rom_r8_s(const u8 *rom, u32 romSize, u32 gbaAddr) {
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) return 0u;
    off = gbaAddr - 0x08000000u;
    if (off >= romSize) return 0u;
    return rom[off];
}

static inline u32 rom_r16_s(const u8 *rom, u32 romSize, u32 gbaAddr) {
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) return 0u;
    off = gbaAddr - 0x08000000u;
    if (off + 2u > romSize) return 0u;
    return (u32)rom[off] | ((u32)rom[off + 1u] << 8);
}

static inline u32 rom_r32_s(const u8 *rom, u32 romSize, u32 gbaAddr) {
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) return 0u;
    off = gbaAddr - 0x08000000u;
    if (off + 4u > romSize) return 0u;
    return (u32)rom[off] | ((u32)rom[off + 1u] << 8)
         | ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
}

static inline u32 read8_any(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u) return rom_r8_s(rom, romSize, addr);
    if (ewram && ew_ok(addr, 1u, 1u)) return ew_r8(ewram, addr);
    return 0u;
}

static inline u32 read16_any(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u) return rom_r16_s(rom, romSize, addr);
    if (ewram && ew_ok(addr, 2u, 2u)) return ew_r16(ewram, addr);
    return 0u;
}

static inline u32 read32_any(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u) return rom_r32_s(rom, romSize, addr);
    if (ewram && ew_ok(addr, 4u, 4u)) return ew_r32(ewram, addr);
    return 0u;
}

static inline u32 arm_shl32(u32 v, u32 s) {
    return (s >= 32u) ? 0u : (v << s);
}

static inline u32 arm_shr32(u32 v, u32 s) {
    return (s >= 32u) ? 0u : (v >> s);
}

/*
 * RS 0x08047000 / BM 0x08047008 (code_03.s)
 * Loads rotation selector from [0x0200A198], looks up 5x5 shape from
 * BN4_NAVICUST_PROGRAMS (RS 0x0804563C / BM 0x08045644), rotates via
 * RomNaviCustRotateShape5x5 into 0x0200A5E0.
 * Register outputs: r7 = 0x0200A5E0.
 */
u32 RomGbaNaviCustMemMapByte(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 progId, u8 isBlueMoon) {
    u32 rot, tblAddr, shapeAddr, off;
    if (!ewram || !rom) return 0x0200A5E0u;
    if (!ew_ok(0x0200A198u, 1u, 1u) || !ew_ok(0x0200A5E0u, 25u, 1u)) return 0x0200A5E0u;
    rot = ew_r8(ewram, 0x0200A198u);
    tblAddr = isBlueMoon ? 0x08045644u : 0x0804563Cu;
    shapeAddr = rom_r32_s(rom, romSize, tblAddr + progId * 0x10u + 8u);
    if (shapeAddr >= 0x08000000u) {
        off = shapeAddr - 0x08000000u;
        if (off + 25u <= romSize) {
            RomNaviCustRotateShape5x5(&rom[off], rot, &ewram[0x0200A5E0u - EW_BASE]);
        }
    }
    return 0x0200A5E0u;
}

/*
 * RS 0x080470A8 / BM 0x080470B0 (code_03.s)
 * Stores r0 into rotation selector byte at 0x0200A198.
 * Register outputs: none.
 */
void RomGbaNaviCustMapSelect(u8 *ewram, u32 r0) {
    if (!ewram || !ew_ok(0x0200A198u, 1u, 1u)) return;
    ew_w8(ewram, 0x0200A198u, r0);
}

/*
 * RS 0x080470B8 / BM 0x080470C0 (code_03.s)
 * Calls 0x08047000(progId) to get 5x5 map address r7, then computes empty
 * margins: r0=left, r1=right, r2=top, r3=bottom.
 * Register outputs: r0, r1, r2, r3 via out struct.
 */
void RomGbaNaviCustPieceMarginsCb(const u8 *ewram, u32 progId,
                                  struct RomGbaNaviCustMargins *out,
                                  const struct RomGbaNaviCustPieceMarginsCalls *calls,
                                  void *ctx) {
    u32 mapAddr, row, col, best;
    if (!out) return;
    out->left = out->right = out->top = out->bottom = 5u;
    if (!ewram || !calls || !calls->memMapByte) return;
    mapAddr = calls->memMapByte(ctx, progId);
    if (!ew_ok(mapAddr, 25u, 1u)) return;

    /* Left margin (r0) */
    best = 5u;
    for (row = 0u; row < 5u; row++) {
        u32 cnt = 0u, seen = 0u;
        for (col = 0u; col < 5u; col++) {
            if (ew_r8(ewram, mapAddr + row * 5u + col) != 0u) seen = 1u;
            if (!seen) cnt++;
        }
        if (cnt <= best) best = cnt;
    }
    out->left = best;

    /* Right margin (r1) */
    best = 5u;
    for (row = 0u; row < 5u; row++) {
        u32 cnt = 0u, seen = 0u;
        s32 c;
        for (c = 4; c >= 0; c--) {
            if (ew_r8(ewram, mapAddr + row * 5u + (u32)c) != 0u) seen = 1u;
            if (!seen) cnt++;
        }
        if (cnt <= best) best = cnt;
    }
    out->right = best;

    /* Top margin (r2) */
    best = 5u;
    for (col = 0u; col < 5u; col++) {
        u32 cnt = 0u, seen = 0u;
        for (row = 0u; row < 5u; row++) {
            if (ew_r8(ewram, mapAddr + row * 5u + col) != 0u) seen = 1u;
            if (!seen) cnt++;
        }
        if (cnt <= best) best = cnt;
    }
    out->top = best;

    /* Bottom margin (r3) */
    best = 5u;
    for (col = 0u; col < 5u; col++) {
        u32 cnt = 0u, seen = 0u;
        s32 r;
        for (r = 4; r >= 0; r--) {
            if (ew_r8(ewram, mapAddr + (u32)r * 5u + col) != 0u) seen = 1u;
            if (!seen) cnt++;
        }
        if (cnt <= best) best = cnt;
    }
    out->bottom = best;
}

/*
 * RS 0x080471AC / BM 0x080471B4 (code_03.s)
 * Calls 0x080471C6(r0,r1,r2,r3); if 0, calls 0x08047216(r0,r1,r2,r3).
 * Register outputs: r0 = hit flag (Z set iff r0==0), r1 = occupant id if overlap.
 */
u32 RomGbaNaviCustCollisionTestCb(u32 r0, u32 r1, u32 r2, u32 r3,
                                  u32 *outPart,
                                  const struct RomGbaNaviCustCollisionTestCalls *calls,
                                  void *ctx) {
    u32 hit = 0u;
    if (outPart) *outPart = 0u;
    if (!calls) return 0u;
    if (calls->boundsTest) {
        hit = calls->boundsTest(ctx, r0, r1, r2, r3);
    }
    if (hit == 0u && calls->overlapTest) {
        hit = calls->overlapTest(ctx, r0, r1, r2, r3, outPart);
    }
    return hit;
}

/*
 * RS 0x08047216 / BM 0x0804721E (code_03.s)
 * Overlays 5x5 map (from 0x08047000(r0)) at (r2-2, r3-2) on board [sl+0x5C].
 * Note: asm reads x from input r2 and y from input r3 (r1 is unused).
 * Register outputs: r0 = 1 and r1 (*outOccupant) = occupant on overlap; else r0 = 0.
 */
u32 RomGbaNaviCustOverlapTestCb(const u8 *ewram, u32 slAddr,
                                u32 r0, u32 r1, u32 r2, u32 r3,
                                u32 *outOccupant,
                                const struct RomGbaNaviCustOverlapTestCalls *calls,
                                void *ctx) {
    u32 mapAddr, boardAddr;
    s32 baseX = (s32)r2 - 2;
    s32 baseY = (s32)r3 - 2;
    s32 row, col;
    (void)r1;
    if (outOccupant) *outOccupant = 0u;
    if (!ewram || !calls || !calls->memMapByte) return 0u;
    mapAddr = calls->memMapByte(ctx, r0);
    if (!ew_ok(slAddr + 0x5Cu, 4u, 4u) || !ew_ok(mapAddr, 25u, 1u)) return 0u;
    boardAddr = ew_r32(ewram, slAddr + 0x5Cu);
    if (!ew_ok(boardAddr, 25u, 1u)) return 0u;

    for (row = 0; row < 5; row++) {
        s32 gy = baseY + row;
        if (gy < 0 || gy >= 5) continue;
        for (col = 0; col < 5; col++) {
            s32 gx = baseX + col;
            if (gx < 0 || gx >= 5) continue;
            if (ew_r8(ewram, mapAddr + (u32)(row * 5 + col)) != 0u) {
                u32 occ = ew_r8(ewram, boardAddr + (u32)(gy * 5 + gx));
                if (occ != 0u) {
                    if (outOccupant) *outOccupant = occ;
                    return 1u;
                }
            }
        }
    }
    return 0u;
}

/*
 * RS 0x08047788 / BM 0x08047790 (code_03.s)
 * Returns 1 if any non-zero cell of 5x5 map (0x08047000(r0)) placed at (r1-2, r2-2)
 * falls on board row 2 (with 0 <= gx < 5), else 0.
 * Register outputs: r0 = 0 or 1.
 */
u32 RomGbaNaviCustOnCommandLineCb(const u8 *ewram, u32 r0, u32 r1, u32 r2,
                                  const struct RomGbaNaviCustOnCommandLineCalls *calls,
                                  void *ctx) {
    u32 mapAddr;
    s32 baseX = (s32)r1 - 2;
    s32 baseY = (s32)r2 - 2;
    s32 row, col;
    if (!ewram || !calls || !calls->memMapByte) return 0u;
    mapAddr = calls->memMapByte(ctx, r0);
    if (!ew_ok(mapAddr, 25u, 1u)) return 0u;

    for (row = 0; row < 5; row++) {
        s32 gy = baseY + row;
        if (gy < 0 || gy >= 5) continue;
        for (col = 0; col < 5; col++) {
            s32 gx = baseX + col;
            if (gx < 0 || gx >= 5) continue;
            if (ew_r8(ewram, mapAddr + (u32)(row * 5 + col)) != 0u && gy == 2) {
                return 1u;
            }
        }
    }
    return 0u;
}

/*
 * RS 0x08048044 / BM 0x0804804C (code_03.s)
 * Queues OAM via 0x08025C84 using frame from table (RS 0x080480D8 / BM 0x080480E0)
 * indexed by ([r5+2] & 0xF), then increments [r5+2] mod 16.
 * Register outputs: none.
 */
void RomGbaDotCursorDrawCb(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 r0, u32 r1, u32 r2, u32 r5, u8 isBlueMoon,
                           const struct RomGbaDotCursorDrawCalls *calls,
                           void *ctx) {
    u32 tblAddr = isBlueMoon ? 0x080480E0u : 0x080480D8u;
    u32 idx, arg0, arg1;
    if (!ewram || !rom || !ew_ok(r5 + 2u, 1u, 1u)) return;
    idx = ew_r8(ewram, r5 + 2u) & 0xFu;
    arg0 = (r0 << 16) | r1 | 0x40000000u | (r2 << 28);
    arg1 = rom_r16_s(rom, romSize, tblAddr + (idx << 1));
    if (calls && calls->queueOam) {
        calls->queueOam(ctx, arg0, arg1, 0u, 2u);
    }
    ew_w8(ewram, r5 + 2u, (ew_r8(ewram, r5 + 2u) + 1u) & 0xFu);
}

/*
 * RS 0x08048072 / BM 0x0804807A (code_03.s)
 * Plays SFX 0x79 when ([r5+3] & 0xF) == 0, increments [r5+3], tests key via
 * 0x08048130(2, 8, r5); clamps to 0x4F and sets event flag (0, 0x27) when done.
 * Register outputs: r0 = 1 when done, else 0 (Z flag set from r0).
 */
u32 RomGbaTextRevealStepCb(u8 *ewram, u32 r5,
                           const struct RomGbaTextRevealStepCalls *calls,
                           void *ctx) {
    u32 step, done = 0u, keyHit = 0u;
    if (!ewram || !ew_ok(r5 + 3u, 1u, 1u)) return 0u;
    step = ew_r8(ewram, r5 + 3u);
    if ((step & 0xFu) == 0u && calls && calls->playSoundEffect) {
        calls->playSoundEffect(ctx, 0x79u);
    }
    step += 1u;
    if (calls && calls->keyTest) {
        keyHit = calls->keyTest(ctx, 2u, 8u, r5);
    }
    if ((keyHit != 0u && (s32)step >= 0x20) || (s32)step > 0x4F) {
        done = 1u;
        step = 0x4Fu;
        if (calls && calls->setEventFlagPair) {
            calls->setEventFlagPair(ctx, 0u, 0x27u);
        }
    }
    ew_w8(ewram, r5 + 3u, step);
    return done;
}

/*
 * RS 0x080480B4 / BM 0x080480BC (code_03.s)
 * Clears [r5+2], [r5+3] and event flags (0, 0x26) and (0, 0x27).
 * Register outputs: none.
 */
void RomGbaTextRevealResetCb(u8 *ewram, u32 r5,
                             const struct RomGbaTextRevealResetCalls *calls,
                             void *ctx) {
    if (!ewram || !ew_ok(r5 + 2u, 2u, 1u)) return;
    ew_w8(ewram, r5 + 2u, 0u);
    ew_w8(ewram, r5 + 3u, 0u);
    if (calls && calls->clearEventFlagHL) {
        calls->clearEventFlagHL(ctx, 0u, 0x26u);
        calls->clearEventFlagHL(ctx, 0u, 0x27u);
    }
}

/*
 * RS 0x08048130 / BM 0x08048138 (code_03.s)
 * Tests u16 [r5 + off] against u16 table (RS 0x08048144 / BM 0x0804814C)[byteOff].
 * Note: r0 is a byte offset into the u16 table (ldrh r0, [r2, r0]).
 * Register outputs: Z flag (returns mask & val; 0 means Z=1, non-zero means Z=0).
 */
u32 RomGbaKeyTestByTable(const u8 *ewram, const u8 *rom, u32 romSize,
                         u32 byteOff, u32 fieldOff, u32 r5, u8 isBlueMoon) {
    u32 tblAddr = isBlueMoon ? 0x0804814Cu : 0x08048144u;
    u32 mask, val;
    if (!ewram || !rom || !ew_ok(r5 + fieldOff, 2u, 2u)) return 0u;
    mask = rom_r16_s(rom, romSize, tblAddr + byteOff);
    val = ew_r16(ewram, r5 + fieldOff);
    return mask & val;
}

/*
 * RS 0x0804823C / BM 0x08048244 (code_03.s)
 * Writes state 8 at 0x0200A3D0 and timer 0x10 at 0x0200A3DC.
 * Register outputs: none.
 */
void RomGbaLinkWorkStartWait(u8 *ewram) {
    if (!ewram || !ew_ok(0x0200A3D0u, 0xEu, 2u)) return;
    ew_w8(ewram, 0x0200A3D0u, 8u);
    ew_w16(ewram, 0x0200A3D0u + 0x0Cu, 0x10u);
}

/*
 * RS 0x080487F0 / BM 0x080487F8 (code_03.s)
 * When [r5+0xC] > 5 or [r5+0xE] > 5, stores max+8 at [0x0200A3D0+0x54] and 0xC at [0x0200A3D0].
 * Register outputs: none (r0, r1, r2, r7 preserved).
 */
void RomGbaSaveCopyCheckCountA(u8 *ewram, u32 r5) {
    u32 c1, c2, m;
    if (!ewram || !ew_ok(r5 + 0x0Cu, 3u, 1u) || !ew_ok(0x0200A3D0u, 0x58u, 4u)) return;
    c1 = ew_r8(ewram, r5 + 0x0Cu);
    c2 = ew_r8(ewram, r5 + 0x0Eu);
    if (c1 > 5u || c2 > 5u) {
        m = (c1 >= c2) ? c1 : c2;
        ew_w32(ewram, 0x0200A3D0u + 0x54u, m + 8u);
        ew_w8(ewram, 0x0200A3D0u, 0x0Cu);
    }
}

/*
 * RS 0x08048818 / BM 0x08048820 (code_03.s)
 * Same as 0x080487F0, but keeps the larger of (max+8) and existing [0x0200A3D0+0x54].
 * Register outputs: none (r0, r1, r2, r7 preserved).
 */
void RomGbaSaveCopyCheckCountB(u8 *ewram, u32 r5) {
    u32 c1, c2, val;
    s32 oldVal;
    if (!ewram || !ew_ok(r5 + 0x0Cu, 3u, 1u) || !ew_ok(0x0200A3D0u, 0x58u, 4u)) return;
    c1 = ew_r8(ewram, r5 + 0x0Cu);
    c2 = ew_r8(ewram, r5 + 0x0Eu);
    if (c1 > 5u || c2 > 5u) {
        val = ((c1 >= c2) ? c1 : c2) + 8u;
        oldVal = (s32)ew_r32(ewram, 0x0200A3D0u + 0x54u);
        if ((s32)val < oldVal) val = (u32)oldVal;
        ew_w32(ewram, 0x0200A3D0u + 0x54u, val);
        ew_w8(ewram, 0x0200A3D0u, 0x0Cu);
    }
}

/*
 * RS 0x080494FC / BM 0x08049504 (code_03.s)
 * Menu sprites run/draw, optional list redraw on [r5+0xB], conditional cursor,
 * 0x0804978C, 0x08049914, and scroll bar 0x080385FC.
 * Register outputs: none.
 */
void RomGbaLinkListTickCb(u8 *ewram, u32 slAddr, u32 r5,
                          const struct RomGbaLinkListTickCalls *calls,
                          void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 0x1Au, 2u)) return;
    if (calls->sub08053FA8) calls->sub08053FA8(ctx);
    if (calls->sub08053FE4) calls->sub08053FE4(ctx);
    if (ew_r8(ewram, r5 + 0x0Bu) != 0u) {
        ew_w8(ewram, r5 + 0x0Bu, 0u);
        if (calls->redrawList) calls->redrawList(ctx, ew_r16(ewram, r5 + 0x18u), r5);
    }
    if (ew_r16(ewram, r5 + 0x12u) != 0u && ew_r8(ewram, r5) != 0x18u
        && ew_ok(slAddr + 0x1Cu, 4u, 4u)) {
        u32 subPtr = ew_r32(ewram, slAddr + 0x1Cu);
        if (ew_ok(subPtr + 7u, 1u, 1u)) {
            u32 st = ew_r8(ewram, subPtr + 7u);
            if (st == 0x50u || st == 0xFFu || st == 0u) {
                u32 cy = (ew_r16(ewram, r5 + 0x14u) << 4) + 0x18u;
                u32 newR2 = ew_r8(ewram, r5 + 9u);
                if (calls->drawCursor) {
                    newR2 = calls->drawCursor(ctx, 4u, cy, newR2, 0u);
                }
                if (ew_r8(ewram, r5) != 0x10u) {
                    ew_w8(ewram, r5 + 9u, newR2);
                }
            }
        }
    }
    if (calls->sub0804978C) calls->sub0804978C(ctx, r5);
    if (calls->sub08049914) calls->sub08049914(ctx);
    if (calls->drawScrollBar) {
        calls->drawScrollBar(ctx, 0xE5u, 0x15u,
                             ew_r16(ewram, r5 + 0x12u), ew_r16(ewram, r5 + 0x18u),
                             8u, 3u, 0x80u);
    }
}

/*
 * RS 0x08049A9C / BM 0x08049AA4 (code_03.s)
 * DmaQueue_PushMode2(RS 0x08048F8C / BM 0x08048F94, [sl+0x28]+0x180, 0x80).
 * Register outputs: none.
 */
void RomGbaMenuTilesCopyStaticCb(const u8 *ewram, u32 slAddr, u8 isBlueMoon,
                                 const struct RomGbaMenuTilesCopyStaticCalls *calls,
                                 void *ctx) {
    u32 srcAddr = isBlueMoon ? 0x08048F94u : 0x08048F8Cu;
    u32 dstAddr;
    if (!ewram || !calls || !calls->dmaQueuePushMode2 || !ew_ok(slAddr + 0x28u, 4u, 4u)) return;
    dstAddr = ew_r32(ewram, slAddr + 0x28u) + 0x180u;
    calls->dmaQueuePushMode2(ctx, srcAddr, dstAddr, 0x80u);
}

/*
 * RS 0x08049AB8 / BM 0x08049AC0 (code_03.s)
 * CopyWords(RS 0x086FA78C / BM 0x086FA280, 0xC, 0x20).
 * Register outputs: none.
 */
void RomGbaMenuPaletteCopyCb(u8 isBlueMoon,
                             const struct RomGbaMenuPaletteCopyCalls *calls,
                             void *ctx) {
    u32 srcAddr = isBlueMoon ? 0x086FA280u : 0x086FA78Cu;
    if (!calls || !calls->copyWords) return;
    calls->copyWords(ctx, srcAddr, 0x0Cu, 0x20u);
}

/*
 * RS 0x0804A3EC / BM 0x0804A3F4 (code_03.s)
 * Draws non-zero random byte from 0x08001B16, folds with r0, stores bitwise NOT at [r5+0x30].
 * Register outputs: none (r0-r4 preserved).
 */
void RomGbaScrambledValueStoreCb(u8 *ewram, u32 r0, u32 r5,
                                 const struct RomGbaScrambledValueStoreCalls *calls,
                                 void *ctx) {
    u32 key = 0u, hi, lo, packed;
    if (!ewram || !calls || !calls->getPositiveRng || !ew_ok(r5 + 0x30u, 4u, 4u)) return;
    while (key == 0u) {
        key = calls->getPositiveRng(ctx) & 0xFFu;
    }
    hi = key >> 4;
    lo = (key & 0xFu) ^ hi;
    packed = (((r0 + key) << 8) | (hi << 28) | lo);
    ew_w32(ewram, r5 + 0x30u, ~packed);
}

/*
 * RS 0x0804A418 / BM 0x0804A420 (code_03.s)
 * Decodes [r5+0x30] and compares with r0 (cmp decoded, r0).
 * Register outputs: flags from cmp (returns 1 if decoded == r0 [Z=1], else 0).
 */
u32 RomGbaScrambledValueCompare(const u8 *ewram, u32 r0, u32 r5) {
    u32 v, mid, lo, hi, key, decoded;
    if (!ewram || !ew_ok(r5 + 0x30u, 4u, 4u)) return 0u;
    v = ~ew_r32(ewram, r5 + 0x30u);
    mid = (v << 4) >> 12;
    lo = v & 0xFu;
    hi = v >> 28;
    key = (hi << 4) | (lo ^ hi);
    decoded = mid - key;
    return (decoded == r0) ? 1u : 0u;
}

/*
 * RS 0x0804A438 / BM 0x0804A440 (code_03.s)
 * Shop purchase validation: currency type 2 uses 0x08006462; otherwise checks
 * 0x0804A4F4 and 0x0804A510. On refusal: ZeroFillByWord(0x0201A000, 0x80),
 * [0x0200A740+0x12]=0, [r5+0xE]=1, returns 1 (Z=0). On success: returns 0 (Z=1).
 */
u32 RomGbaShopTryPurchaseCb(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 r0, u32 r1, u32 r5, u8 isBlueMoon,
                            const struct RomGbaShopTryPurchaseCalls *calls,
                            void *ctx) {
    u32 descAddr, currencyType, refused = 0u;
    if (!ewram || !calls || !ew_ok(r5, 0x20u, 4u)) return 1u;
    descAddr = ew_r32(ewram, r5 + 0x1Cu);
    currencyType = read32_any(ewram, rom, romSize, descAddr);
    if (currencyType == 2u) {
        if (calls->checkType2) {
            refused = calls->checkType2(ctx, r0, r1);
        }
    } else {
        u32 count = read32_any(ewram, rom, romSize, descAddr + 0x0Cu);
        u32 stockBase = isBlueMoon ? 0x0804ADA8u : 0x0804ADA0u;
        u32 recAddr = read32_any(ewram, rom, romSize, descAddr + 8u) + stockBase;
        u32 recCost1 = read16_any(ewram, rom, romSize, recAddr + 2u);
        u32 recCost2 = read8_any(ewram, rom, romSize, recAddr + 4u);
        if (calls->checkCost1) {
            refused = calls->checkCost1(ctx, r0, recCost1, count, recAddr);
        }
        if (refused == 0u && calls->checkCost2) {
            refused = calls->checkCost2(ctx, r1, recCost2, count, recAddr);
        }
    }
    if (refused != 0u) {
        if (calls->zeroFillByWord) {
            calls->zeroFillByWord(ctx, 0x0201A000u, 0x80u);
        }
        if (ew_ok(0x0200A740u + 0x12u, 2u, 2u)) {
            ew_w16(ewram, 0x0200A740u + 0x12u, 0u);
        }
        ew_w16(ewram, r5 + 0x0Eu, 1u);
        return 1u;
    }
    return 0u;
}

/*
 * RS 0x0804A870 / BM 0x0804A878 (code_03.s)
 * Calls 0x0804ACF4, stores returned r1 at [[sl+0x38]+4], picks colour
 * (0xF / 0xD / 0x10 / 0x11) by shop type, flag (r3+0x1CC0), and input r2,
 * then calls 0x0805397C with font (RS 0x086C7C50 / BM 0x086C7744).
 * Register outputs: none (r0, r5, r7 preserved).
 */
void RomGbaShopEntryDrawCb(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 slAddr, u32 r0, u32 r2, u32 r4, u32 r5,
                           u8 isBlueMoon,
                           const struct RomGbaShopEntryDrawCalls *calls,
                           void *ctx) {
    u32 r7 = r4 << 3;
    u32 outR0 = 0u, outR1 = 0u, outR3 = 0u;
    u32 vramOff, textPtr, colour, descAddr, shopType;
    u32 didSet10 = 0u;
    u32 fontAddr = isBlueMoon ? 0x086C7744u : 0x086C7C50u;
    if (!ewram || !calls || !ew_ok(r5, 0x28u, 4u) || !ew_ok(slAddr + 0x38u, 4u, 4u)) return;
    if (calls->sub0804ACF4) {
        calls->sub0804ACF4(ctx, r0, r2, r4, r5, &outR0, &outR1, &outR3);
    }
    vramOff = outR0 * 0x400u;
    {
        u32 p38 = ew_r32(ewram, slAddr + 0x38u);
        if (ew_ok(p38 + 4u, 4u, 4u)) ew_w32(ewram, p38 + 4u, outR1);
    }
    textPtr = ew_r32(ewram, r5 + 0x24u);
    colour = 0x0Fu;
    descAddr = ew_r32(ewram, r5 + 0x1Cu);
    shopType = read32_any(ewram, rom, romSize, descAddr);
    if (shopType == 1u) {
        colour = 0x0Du;
    }
    if (shopType == 2u && r7 != 0u) {
        u32 flagRes = 0u;
        if (calls->testEventFlag) {
            flagRes = calls->testEventFlag(ctx, outR3 + 0x1CC0u);
        }
        if (flagRes == 0u) {
            colour = 0x10u;
            didSet10 = 1u;
        }
    }
    if (!didSet10 && r2 == 0u) {
        colour = 0x11u;
    }
    if (calls->drawTextRect) {
        calls->drawTextRect(ctx, textPtr, colour,
                            0x02014240u + vramOff, 0x06008640u + vramOff,
                            7u, 1u, fontAddr, 0u);
    }
}

/*
 * RS 0x0804C260 / BM 0x0804C268 (code_03.s)
 * Runs menu sprites (0x08053FA8, 0x08053FE4); if [r5+0x11] != 0, clears it
 * and calls 0x0804C4D0, 0x0804C54C, 0x0804C5FC, 0x0804C638.
 * Register outputs: none.
 */
void RomGbaPackViewTickCb(u8 *ewram, u32 r5,
                          const struct RomGbaPackViewTickCalls *calls,
                          void *ctx) {
    if (!ewram || !calls || !ew_ok(r5 + 0x11u, 1u, 1u)) return;
    if (calls->sub08053FA8) calls->sub08053FA8(ctx);
    if (calls->sub08053FE4) calls->sub08053FE4(ctx);
    if (ew_r8(ewram, r5 + 0x11u) != 0u) {
        ew_w8(ewram, r5 + 0x11u, 0u);
        if (calls->sub0804C4D0) calls->sub0804C4D0(ctx, r5);
        if (calls->sub0804C54C) calls->sub0804C54C(ctx, r5);
        if (calls->sub0804C5FC) calls->sub0804C5FC(ctx, r5);
        if (calls->sub0804C638) calls->sub0804C638(ctx, r5);
    }
}

/*
 * RS 0x0804C286 / BM 0x0804C28E (code_03.s)
 * Draws cursor unless menu obj 2 (0x080540AA), scroll bar (0x080385FC),
 * and down arrow (0x0804A334) when [r5+0x12] >= 7 and [r5+0x18] != 0.
 * Register outputs: none.
 */
void RomGbaPackViewCursorsCb(u8 *ewram, u32 r5,
                             const struct RomGbaPackViewCursorsCalls *calls,
                             void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 0x24u, 2u)) return;
    if (!calls->checkMenuObj || calls->checkMenuObj(ctx, 2u) == 0u) {
        u32 cy = (ew_r16(ewram, r5 + 0x1Eu) << 4) + 0x20u;
        u32 newR2 = ew_r8(ewram, r5 + 0x0Du);
        if (calls->drawCursor) {
            newR2 = calls->drawCursor(ctx, 0u, cy, newR2, 0u);
        }
        if (ew_r8(ewram, r5) == 4u) {
            ew_w8(ewram, r5 + 0x0Du, newR2);
        }
    }
    if (calls->drawScrollBar) {
        calls->drawScrollBar(ctx, 0x90u, 0x24u,
                             ew_r16(ewram, r5 + 0x1Cu), ew_r16(ewram, r5 + 0x22u),
                             7u, 3u, 0x64u);
    }
    if ((s32)ew_r16(ewram, r5 + 0x12u) >= 7 && ew_r16(ewram, r5 + 0x18u) != 0u) {
        if (calls->drawDownArrow) {
            calls->drawDownArrow(ctx, 0xE8u, 0x20u, 0u);
        }
    }
}

/*
 * RS 0x0804C6F8 / BM 0x0804C700 (code_03.s)
 * Two indirect calls through tables (RS 0x0804C738/0x0804C758, BM 0x0804C740/0x0804C760)
 * indexed by r1 with r0=0x0201C000, with 0x0804C6C0(r1) between them.
 * Register outputs: none.
 */
void RomGbaScriptCommandPairCb(const u8 *rom, u32 romSize,
                               u32 r0, u32 r1, u8 isBlueMoon,
                               const struct RomGbaScriptCommandPairCalls *calls,
                               void *ctx) {
    u32 t1 = isBlueMoon ? 0x0804C740u : 0x0804C738u;
    u32 t2 = isBlueMoon ? 0x0804C760u : 0x0804C758u;
    u32 fn1, fn2;
    if (!rom || !calls) return;
    fn1 = rom_r32_s(rom, romSize, t1 + (r1 << 2));
    if (calls->indirectFn) calls->indirectFn(ctx, fn1, 0x0201C000u, r0);
    if (calls->sub0804C6C0) calls->sub0804C6C0(ctx, r1);
    fn2 = rom_r32_s(rom, romSize, t2 + (r1 << 2));
    if (calls->indirectFn) calls->indirectFn(ctx, fn2, 0x0201C000u, r0);
}

/*
 * RS 0x0804DB6C / BM 0x0804DB74 (code_03.s)
 * Sums count bytes at weightsAddr, takes (GetRNG() & 0x3FF) mod sum via svc #6,
 * returns first index whose cumulative weight >= remainder.
 * Register outputs: r0 = chosen index.
 */
u32 RomGbaWeightedPickCb(const u8 *rom, u32 romSize,
                         u32 weightsAddr, u32 count,
                         const struct RomGbaWeightedPickCalls *calls,
                         void *ctx) {
    u32 rng = 0u, sum = 0u, rem = 0u, acc = 0u, i;
    if (!rom || !calls || count == 0u) return 0u;
    if (calls->getRng) rng = calls->getRng(ctx) & 0x3FFu;
    for (i = 0u; i < count; i++) {
        sum += rom_r8_s(rom, romSize, weightsAddr + i);
    }
    if (calls->swiDivMod) {
        rem = calls->swiDivMod(ctx, rng, sum);
    } else if (sum != 0u) {
        rem = rng % sum;
    }
    for (i = 0u; i < count; i++) {
        acc += rom_r8_s(rom, romSize, weightsAddr + i);
        if ((s32)acc >= (s32)rem) return i;
    }
    return count - 1u;
}

/*
 * RS 0x080539E4 / BM 0x080539F0 (code_04.s)
 * Queues a cols x rows grid of 16px sprites via 0x08025C84 from 8-byte
 * descriptor table (RS 0x08053A68 / BM 0x08053A74)[style].
 * Register outputs: none.
 */
void RomGbaOamTextGridDrawCb(const u8 *rom, u32 romSize,
                             u32 style, u32 cols, u32 rows, u32 x, u32 y,
                             u8 isBlueMoon,
                             const struct RomGbaOamTextGridDrawCalls *calls,
                             void *ctx) {
    u32 descBase = (isBlueMoon ? 0x08053A74u : 0x08053A68u) + style * 8u;
    u32 tileAttr, b4, b5, b6, curY;
    s32 r, c;
    if (!rom || !calls || !calls->queueOam) return;
    tileAttr = rom_r32_s(rom, romSize, descBase);
    b4 = rom_r8_s(rom, romSize, descBase + 4u);
    b5 = rom_r8_s(rom, romSize, descBase + 5u);
    b6 = rom_r8_s(rom, romSize, descBase + 6u);
    curY = y;
    r = (s32)rows;
    do {
        u32 curX = x;
        c = (s32)cols;
        do {
            u32 arg0 = 0x40000000u | (curX << 16) | curY;
            u32 arg1 = tileAttr | (b5 << 10);
            calls->queueOam(ctx, arg0, arg1, b4, b6);
            curX += 0x10u;
            tileAttr += 4u;
            c--;
        } while (c > 0);
        curY += 0x10u;
        r--;
    } while (r > 0);
}

/*
 * RS 0x08053B74 / BM 0x08053B80 (code_04.s)
 * Draws a 12-row (0xB down to 0) 4bpp glyph shifted by bit offset into buffer
 * described at 0x0200A6C0 and advances bit pen by width_table[font][glyphId]*4.
 * Register outputs: none (r0, r3, r8, sl preserved).
 */
void RomGbaTextDrawGlyphShifted(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 glyphId, u8 isBlueMoon) {
    u32 st = 0x0200A6C0u;
    u32 bitPen, dstPtr, bitOff, glyphPtr, widthTblPtrs, fontIdx, widthTbl;
    u32 glyphBits, maskShift, totalBits, stride;
    s32 row;
    if (!ewram || !rom || !ew_ok(st, 0x35u, 4u)) return;
    bitPen = ew_r32(ewram, st + 0x18u);
    dstPtr = ew_r32(ewram, st + 0x1Cu) + ((bitPen >> 5) << 2);
    bitOff = bitPen & 0x1Fu;
    glyphPtr = ew_r32(ewram, st + 0x14u) + glyphId * 0x60u;
    widthTblPtrs = isBlueMoon ? 0x08053C24u : 0x08053C18u;
    fontIdx = ew_r8(ewram, st + 0x34u);
    widthTbl = rom_r32_s(rom, romSize, widthTblPtrs + (fontIdx << 2));
    glyphBits = rom_r32_s(rom, romSize, widthTbl + (glyphId << 2)) << 2;
    ew_w32(ewram, st + 0x18u, bitPen + glyphBits);
    maskShift = (0x40u - glyphBits) & 0xFFu;
    totalBits = glyphBits + bitOff;
    stride = ew_r8(ewram, st);

    for (row = 0x0B; row >= 0; row--) {
        u32 w0 = rom_r32_s(rom, romSize, glyphPtr);
        u32 w1 = rom_r32_s(rom, romSize, glyphPtr + 4u);
        u32 invOff = 32u - bitOff;
        u32 out2, out1, out0, old0;
        w1 = arm_shr32(arm_shl32(w1, maskShift), maskShift);
        out2 = arm_shr32(w1, invOff);
        out1 = arm_shl32(w1, bitOff) | arm_shr32(w0, invOff);
        if (ew_ok(dstPtr, 4u, 4u)) {
            old0 = ew_r32(ewram, dstPtr);
            old0 = arm_shr32(arm_shl32(old0, invOff), invOff);
            out0 = arm_shl32(w0, bitOff) | old0;
            ew_w32(ewram, dstPtr, out0);
        }
        if ((s32)totalBits - 32 > 0) {
            if (ew_ok(dstPtr + 4u, 4u, 4u)) ew_w32(ewram, dstPtr + 4u, out1);
            if ((s32)totalBits - 64 > 0) {
                if (ew_ok(dstPtr + 8u, 4u, 4u)) ew_w32(ewram, dstPtr + 8u, out2);
            }
        }
        glyphPtr += 8u;
        dstPtr += stride;
    }
}
