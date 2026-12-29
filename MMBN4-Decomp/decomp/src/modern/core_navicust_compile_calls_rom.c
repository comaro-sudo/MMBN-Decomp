/*
 * core_navicust_compile_calls_rom.c -- ROM-traced NaviCust bug compile,
 *                                      passes, shape rotate, and helpers
 *                                      in callback form (cprep69).
 *
 * 12 functions (all BM = RS + 8):
 *   0x08047344 (BM 0x0804734C) NaviCustCompileBugs -> RomGbaNaviCustCompileBugsCb
 *   0x080473D4 (BM 0x080473DC)                     -> RomGbaNaviCustBugPass73D4Cb
 *   0x08047458 (BM 0x08047460)                     -> RomGbaNaviCustBugPass7458Cb
 *   0x080474CC (BM 0x080474D4)                     -> RomGbaNaviCustBugPass74CCCb
 *   0x0804753C (BM 0x08047544)                     -> RomGbaNaviCustBugPass753CCb
 *   0x08047588 (BM 0x08047590)                     -> RomGbaNaviCustCollectNeighborsCb
 *   0x08047614 (BM 0x0804761C)                     -> RomGbaNaviCustBugPass7614Cb
 *   0x08047644 (BM 0x0804764C)                     -> RomGbaNaviCustBugPass7644
 *   0x08047006 (BM 0x0804700E)                     -> RomGbaNaviCustRotateShapeCb
 *   0x08046F68 (BM 0x08046F70)                     -> RomGbaNaviCustGetCell
 *   0x080476EC (BM 0x080476F4)                     -> RomGbaNaviCustClearBug
 *   0x08042F60 (BM 0x08042F68)                     -> RomGbaNaviCustValidateRegChipMbCb
 */

#include "modern_api.h"

#define NC_EWRAM_BASE 0x02000000u
#define NC_EWRAM_SIZE 0x00040000u
#define NC_ROM_BASE   0x08000000u

static int nc_ew_ok(u32 addr, u32 n) {
    if (addr < NC_EWRAM_BASE) return 0;
    {
        u32 off = addr - NC_EWRAM_BASE;
        return (off <= NC_EWRAM_SIZE && n <= NC_EWRAM_SIZE - off);
    }
}

static u8 nc_rd8(const u8 *ewram, u32 addr) {
    if (!ewram || !nc_ew_ok(addr, 1u)) return 0u;
    return ewram[addr - NC_EWRAM_BASE];
}

static u16 nc_rd16(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !nc_ew_ok(addr, 2u)) return 0u;
    o = addr - NC_EWRAM_BASE;
    return (u16)((u16)ewram[o] | ((u16)ewram[o + 1u] << 8));
}

static u32 nc_rd32(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !nc_ew_ok(addr, 4u)) return 0u;
    o = addr - NC_EWRAM_BASE;
    return (u32)ewram[o] | ((u32)ewram[o + 1u] << 8) |
           ((u32)ewram[o + 2u] << 16) | ((u32)ewram[o + 3u] << 24);
}

static void nc_wr8(u8 *ewram, u32 addr, u8 v) {
    if (!ewram || !nc_ew_ok(addr, 1u)) return;
    ewram[addr - NC_EWRAM_BASE] = v;
}

static void nc_wr16(u8 *ewram, u32 addr, u16 v) {
    u32 o;
    if (!ewram || !nc_ew_ok(addr, 2u)) return;
    o = addr - NC_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
}

static u8 nc_rom_or_ew_rd8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (addr >= NC_ROM_BASE && rom) {
        u32 off = addr - NC_ROM_BASE;
        if (off < romSize) return rom[off];
        return 0u;
    }
    return nc_rd8(ewram, addr);
}

static u32 nc_rom_rd32(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < NC_ROM_BASE) return 0u;
    {
        u32 off = addr - NC_ROM_BASE;
        if (off > romSize || romSize - off < 4u) return 0u;
        return (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
               ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
    }
}

/* 0x08047344 (BM 0x0804734C): NaviCustCompileBugs
 * ip = [sl + 0x64] is live in every pass. */
void RomGbaNaviCustCompileBugsCb(const u8 *ewram, u32 slAddr,
                                 const struct RomGbaNaviCustCompileCalls *calls,
                                 void *ctx) {
    u32 ip = nc_rd32(ewram, slAddr + 0x64u);
    if (!calls) return;
    if (calls->zeroFillByByte) {
        calls->zeroFillByByte(ctx, ip, 0x10u);
        calls->zeroFillByByte(ctx, 0x02007878u, 0x19u);
        calls->zeroFillByByte(ctx, 0x02007838u, 0x19u);
        calls->zeroFillByByte(ctx, 0x02007858u, 0x19u);
    }
    if (calls->pass73D4) calls->pass73D4(ctx, ip);
    if (calls->pass7458) calls->pass7458(ctx, ip);
    if (calls->pass74CC) calls->pass74CC(ctx, ip);
    if (calls->pass7614) calls->pass7614(ctx, ip);
    if (calls->pass7644) calls->pass7644(ctx, ip);
}

/* 0x080473D4 (BM 0x080473DC): command-line row (y=2, x=4..0) check */
void RomGbaNaviCustBugPass73D4Cb(u8 *ewram, const u8 *rom, u32 romSize, u32 ip,
                                 const struct RomGbaNaviCustPassCalls *calls,
                                 void *ctx) {
    u32 seen[5];
    u32 slot = 0u;
    s32 x;

    seen[0] = seen[1] = seen[2] = seen[3] = seen[4] = 0xFFu;
    if (!calls) return;

    for (x = 4; x >= 0; x--, slot++) {
        u32 cell = calls->getCell ? calls->getCell(ctx, (u32)x, 2u) : 0u;
        u32 k;
        int dup = 0;
        u32 placedAddr;
        u32 progId;
        u32 progAddr;
        u8 kind;

        for (k = 0u; k < 5u; k++) {
            if (cell == seen[k]) { dup = 1; break; }
        }
        if (dup || cell == 0u) continue;
        seen[slot] = cell;

        placedAddr = calls->getPlacedProgram ? calls->getPlacedProgram(ctx, cell - 1u) : 0u;
        progId = (u32)nc_rd8(ewram, placedAddr);
        if (progId == 0u) continue;
        progAddr = calls->getProgram ? calls->getProgram(ctx, progId) : 0u;
        kind = nc_rom_or_ew_rd8(ewram, rom, romSize, progAddr + 1u);
        if (kind == 1u) {
            u32 bugId = (u32)nc_rom_or_ew_rd8(ewram, rom, romSize, progAddr + 4u);
            nc_wr8(ewram, ip + bugId, (u8)(nc_rd8(ewram, ip + bugId) + 1u));
            nc_wr8(ewram, 0x02007858u + (u32)x, (u8)(cell & 0xFFu));
        } else {
            nc_wr8(ewram, 0x02007878u + (u32)x, (u8)(cell & 0xFFu));
        }
    }
}

/* 0x08047458 (BM 0x08047460): off-command-line solid-program check */
void RomGbaNaviCustBugPass7458Cb(u8 *ewram, const u8 *rom, u32 romSize, u32 ip,
                                 const struct RomGbaNaviCustPassCalls *calls,
                                 void *ctx) {
    u32 cmdLine[5];
    u32 x;
    u32 idx;

    if (!calls) return;
    for (x = 0u; x < 5u; x++) {
        u32 cell = calls->getCell ? calls->getCell(ctx, x, 2u) : 0u;
        cmdLine[x] = cell - 1u;
    }
    for (idx = 0u; idx < 25u; idx++) {
        u32 k;
        int onLine = 0;
        u32 placedAddr;
        u32 progId;
        u32 progAddr;
        u8 kind;

        for (k = 0u; k < 5u; k++) {
            if (idx == cmdLine[k]) { onLine = 1; break; }
        }
        if (onLine) continue;
        placedAddr = calls->getPlacedProgram ? calls->getPlacedProgram(ctx, idx) : 0u;
        progId = (u32)nc_rd8(ewram, placedAddr);
        if (progId == 0u) continue;
        progAddr = calls->getProgram ? calls->getProgram(ctx, progId) : 0u;
        kind = nc_rom_or_ew_rd8(ewram, rom, romSize, progAddr + 1u);
        if (kind == 0u) {
            u32 bugId = (u32)nc_rom_or_ew_rd8(ewram, rom, romSize, progAddr + 4u);
            nc_wr8(ewram, ip + bugId, (u8)(nc_rd8(ewram, ip + bugId) + 1u));
        } else {
            nc_wr8(ewram, 0x02007838u + idx, (u8)(idx + 1u));
        }
    }
}

/* 0x080474CC (BM 0x080474D4): adjacent same-color check across all 25 slots */
void RomGbaNaviCustBugPass74CCCb(const u8 *ewram, u32 ip,
                                 const struct RomGbaNaviCustPass74CCCalls *calls,
                                 void *ctx) {
    u32 idx;
    if (!calls) return;

    for (idx = 0u; idx < 25u; idx++) {
        u32 r8 = 0x02007818u;
        u32 sb = 0x02007818u;
        u32 placedAddr;
        u32 progId;
        u32 px, py, rot;

        if (calls->zeroFillByByte) {
            calls->zeroFillByByte(ctx, 0x02007818u, 0x19u);
        }
        placedAddr = calls->getPlacedProgram ? calls->getPlacedProgram(ctx, idx) : 0u;
        progId = (u32)nc_rd8(ewram, placedAddr);
        if (progId == 0u) continue;

        px = (u32)nc_rd8(ewram, placedAddr + 2u);
        py = (u32)nc_rd8(ewram, placedAddr + 3u);
        rot = (u32)nc_rd8(ewram, placedAddr + 4u);
        if (calls->collectNeighbors) {
            calls->collectNeighbors(ctx, progId, px - 1u, py, rot, idx, &r8, sb);
            calls->collectNeighbors(ctx, progId, px + 1u, py, rot, idx, &r8, sb);
            calls->collectNeighbors(ctx, progId, px, py - 1u, rot, idx, &r8, sb);
            calls->collectNeighbors(ctx, progId, px, py + 1u, rot, idx, &r8, sb);
        }
        if (calls->pass753C) {
            calls->pass753C(ctx, progId, idx, ip);
        }
    }
}

/* 0x0804753C (BM 0x08047544): compare colors of collected neighbors in 0x02007818 */
void RomGbaNaviCustBugPass753CCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 progId, u32 selfIdx, u32 ip,
                                 const struct RomGbaNaviCustPassCalls *calls,
                                 void *ctx) {
    u32 progAddr;
    u8 myColor;
    u32 k;

    if (!calls) return;
    progAddr = calls->getProgram ? calls->getProgram(ctx, progId) : 0u;
    myColor = nc_rom_or_ew_rd8(ewram, rom, romSize, progAddr + 3u);

    for (k = 0u; k < 25u; k++) {
        u32 nb = (u32)nc_rd8(ewram, 0x02007818u + k);
        u32 nbPlaced;
        u32 nbProgId;
        u32 nbProgAddr;
        u8 nbColor;

        if (nb == 0u || (nb - 1u) == selfIdx) continue;
        nbPlaced = calls->getPlacedProgram ? calls->getPlacedProgram(ctx, nb - 1u) : 0u;
        nbProgId = (u32)nc_rd8(ewram, nbPlaced);
        if (nbProgId == 0u) continue;
        nbProgAddr = calls->getProgram ? calls->getProgram(ctx, nbProgId) : 0u;
        nbColor = nc_rom_or_ew_rd8(ewram, rom, romSize, nbProgAddr + 3u);
        if (nbColor == myColor) {
            u32 bugId = (u32)nc_rom_or_ew_rd8(ewram, rom, romSize, nbProgAddr + 4u);
            nc_wr8(ewram, ip + bugId, (u8)(nc_rd8(ewram, ip + bugId) + 1u));
        }
    }
}

/* 0x08047588 (BM 0x08047590): collect neighbors overlapping rotated shape at (cx, cy).
 * Live registers: r0=progId, r1=cx, r2=cy, r3=rot, r6=selfIdx, r8=*ioR8 (write cursor), sb=listBase. */
void RomGbaNaviCustCollectNeighborsCb(u8 *ewram, u32 slAddr,
                                      u32 progId, s32 cx, s32 cy, u32 rot,
                                      u32 selfIdx, u32 *ioR8, u32 sb,
                                      u32 (*rotateShape)(void *ctx, u32 progId, u32 rot),
                                      void *ctx) {
    u32 selfCell = selfIdx + 1u;
    u32 shapeAddr = rotateShape ? rotateShape(ctx, progId, rot) : 0x0200A5E0u;
    u32 gridAddr = nc_rd32(ewram, slAddr + 0x5Cu);
    s32 y = cy - 2;
    s32 x0 = cx - 2;
    u32 dy;

    for (dy = 0u; dy < 5u; dy++, y++) {
        if (y >= 0 && y < 5) {
            s32 x = x0;
            u32 dx;
            for (dx = 0u; dx < 5u; dx++, x++) {
                u8 sh;
                u8 cell;
                u32 k;
                int found = 0;

                if (x < 0 || x >= 5) continue;
                sh = nc_rd8(ewram, shapeAddr + dy * 5u + dx);
                if (sh == 0u) continue;
                cell = nc_rd8(ewram, gridAddr + (u32)y * 5u + (u32)x);
                if (cell == 0u || (u32)cell == selfCell) continue;
                for (k = 0u; k < 25u; k++) {
                    if (nc_rd8(ewram, sb + k) == cell) { found = 1; break; }
                }
                if (!found && ioR8) {
                    nc_wr8(ewram, *ioR8, cell);
                    *ioR8 += 1u;
                }
            }
        }
    }
}

/* 0x08047614 (BM 0x0804761C): special progId>>2 == 0x17 bug pass */
void RomGbaNaviCustBugPass7614Cb(u8 *ewram, const u8 *rom, u32 romSize, u32 ip,
                                 const struct RomGbaNaviCustPassCalls *calls,
                                 void *ctx) {
    u32 idx;
    if (!calls) return;

    for (idx = 0u; idx < 25u; idx++) {
        u32 placedAddr = calls->getPlacedProgram ? calls->getPlacedProgram(ctx, idx) : 0u;
        u32 progId = (u32)nc_rd8(ewram, placedAddr);
        if (progId != 0u && (progId >> 2) == 0x17u) {
            u32 progAddr = calls->getProgram ? calls->getProgram(ctx, progId) : 0u;
            u32 bugId = (u32)nc_rom_or_ew_rd8(ewram, rom, romSize, progAddr + 4u);
            nc_wr8(ewram, ip + bugId, (u8)(nc_rd8(ewram, ip + bugId) + 1u));
        }
    }
}

/* 0x08047644 (BM 0x0804764C): leaf, color-count > 4 bug penalty */
void RomGbaNaviCustBugPass7644(u8 *ewram, u32 slAddr, u32 ip) {
    u32 gs = nc_rd32(ewram, slAddr + 0x40u);
    s32 nColors = (s32)nc_rd8(ewram, gs + 0x14u);
    u8 add;
    if (nColors <= 4) return;
    add = (nColors == 5) ? 1u : 2u;
    nc_wr8(ewram, ip + 1u, (u8)(nc_rd8(ewram, ip + 1u) + add));
    nc_wr8(ewram, ip + 3u, (u8)(nc_rd8(ewram, ip + 3u) + add));
}

/* 0x08047006 (BM 0x0804700E): rotate program shape into 0x0200A5E0; returns r7 = 0x0200A5E0 */
u32 RomGbaNaviCustRotateShapeCb(const u8 *rom, u32 romSize,
                                u32 programTableAddr, u32 rotTableAddr,
                                u32 progId, u32 rot,
                                void (*indirectRotate)(void *ctx, u32 rotFn, u32 shapeSrcAddr, u32 dstAddr),
                                void *ctx) {
    u32 shapeSrc = nc_rom_rd32(rom, romSize, programTableAddr + progId * 0x10u + 8u);
    u32 rotFn = nc_rom_rd32(rom, romSize, rotTableAddr + (rot << 2));
    if (indirectRotate) {
        indirectRotate(ctx, rotFn, shapeSrc, 0x0200A5E0u);
    }
    return 0x0200A5E0u;
}

/* 0x08046F68 (BM 0x08046F70): leaf, grid = [sl + 0x5C]; returns [grid + y*5 + x] */
u32 RomGbaNaviCustGetCell(const u8 *ewram, u32 slAddr, u32 x, u32 y) {
    u32 grid = nc_rd32(ewram, slAddr + 0x5Cu);
    return (u32)nc_rd8(ewram, grid + y * 5u + x);
}

/* 0x080476EC (BM 0x080476F4): leaf, [[sl + 0x64] + bugId] = 0 */
void RomGbaNaviCustClearBug(u8 *ewram, u32 slAddr, u32 bugId) {
    u32 ip = nc_rd32(ewram, slAddr + 0x64u);
    nc_wr8(ewram, ip + bugId, 0u);
}

/* 0x08042F60 (BM 0x08042F68): validate regular chip MB against max reg memory */
void RomGbaNaviCustValidateRegChipMbCb(u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                       const struct RomGbaValidateRegMbCalls *calls,
                                       void *ctx) {
    u32 bonus;
    u32 gs;
    u32 maxMb;
    u32 fIdx;
    u32 regOff;
    u8 regSlot;
    u32 folder;
    u32 chipId;
    u32 recAddr;
    u8 chipMb;

    if (!calls) return;
    bonus = calls->varGet8 ? calls->varGet8(ctx, 0x11u) : 0u;
    gs = nc_rd32(ewram, slAddr + 0x40u);
    maxMb = bonus + (u32)nc_rd8(ewram, gs + 0x18u);
    fIdx = (u32)nc_rd8(ewram, gs + 2u);
    regOff = 0x1Du + fIdx;
    regSlot = nc_rd8(ewram, gs + regOff);
    if (regSlot == 0xFFu) return;

    folder = nc_rd32(ewram, slAddr + 0x4Cu) + fIdx * 0x3Cu;
    chipId = (u32)nc_rd16(ewram, folder) & 0x1FFu;
    recAddr = calls->getChip ? calls->getChip(ctx, chipId) : 0u;
    chipMb = nc_rom_or_ew_rd8(ewram, rom, romSize, recAddr + 6u);
    if ((s32)chipMb > (s32)maxMb) {
        u32 slotByteOff = (u32)nc_rd8(ewram, gs + regOff) << 1;
        u16 a = nc_rd16(ewram, folder + slotByteOff);
        u16 b = nc_rd16(ewram, folder);
        nc_wr16(ewram, folder + slotByteOff, b);
        nc_wr16(ewram, folder, a);
        nc_wr8(ewram, gs + regOff, 0xFFu);
        nc_wr8(ewram, gs + 0x1Cu, 0xFFu);
    }
}
