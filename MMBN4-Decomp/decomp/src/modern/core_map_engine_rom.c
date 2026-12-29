/*
 * core_map_engine_rom.c — cprep85: ROM-traced EWRAM C for code_02 map-engine
 * functions (16 functions, RS/BM verified against asm/code_02.s).
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static inline int rom_ok(u32 addr, u32 len, u32 romSize, u32 align) {
    return addr >= ROM_BASE && len <= romSize &&
           addr - ROM_BASE <= romSize - len && !(addr & (align - 1u));
}

static inline u32 rom_r8(const u8 *rom, u32 addr) {
    return rom[addr - ROM_BASE];
}

static inline u32 rom_r16(const u8 *rom, u32 addr) {
    return rom_r8(rom, addr) | (rom_r8(rom, addr + 1u) << 8);
}

static inline u32 rom_r32(const u8 *rom, u32 addr) {
    return rom_r16(rom, addr) | (rom_r16(rom, addr + 2u) << 16);
}

static inline int mem_r8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr, u32 *out) {
    if (ewram && ew_ok(addr, 1u, 1u)) { *out = ew_r8(ewram, addr); return 1; }
    if (rom && rom_ok(addr, 1u, romSize, 1u)) { *out = rom_r8(rom, addr); return 1; }
    return 0;
}

static inline int mem_r16(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr, u32 *out) {
    if (ewram && ew_ok(addr, 2u, 2u)) { *out = ew_r16(ewram, addr); return 1; }
    if (rom && rom_ok(addr, 2u, romSize, 2u)) { *out = rom_r16(rom, addr); return 1; }
    return 0;
}

static inline int mem_r32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr, u32 *out) {
    if (ewram && ew_ok(addr, 4u, 4u)) { *out = ew_r32(ewram, addr); return 1; }
    if (rom && rom_ok(addr, 4u, romSize, 4u)) { *out = rom_r32(rom, addr); return 1; }
    return 0;
}

static inline s32 asr32(u32 v, u32 shift) {
    s32 sv = (s32)v;
    return sv >> shift;
}

/* RS 0x08021A02 / BM 0x08021A06 (asm/code_02.s:1609)
 * Copies a width x height rectangle of u16 tiles from srcAddr (EWRAM or ROM)
 * into the 24-tile-wide tilemap buffer at 0x02035D50 at (x, y).
 * Leaves r0 = width, r1 = height, r2 = srcAddr + width*height*2. */
void RomGbaTilemap24CopyRect(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 x, u32 y, u32 srcAddr, u32 width, u32 height) {
    u32 rowDst;
    u32 row;
    if (!ewram || width == 0u || height == 0u) return;
    rowDst = 0x02035D50u + ((x + y * 0x18u) << 1);
    for (row = 0u; row < height; row++) {
        u32 dst = rowDst;
        u32 col;
        for (col = 0u; col < width; col++) {
            u32 val = 0u;
            if (mem_r16(ewram, rom, romSize, srcAddr, &val) && ew_ok(dst, 2u, 2u)) {
                ew_w16(ewram, dst, val);
            }
            dst += 2u;
            srcAddr += 2u;
        }
        rowDst += 0x30u;
    }
}

/* RS 0x08022DBC / BM 0x08022DC0 (asm/code_02.s:3938)
 * Rolls (GetPositiveSignedRNG() & 7) + rom[tableAddr + BN4_NAVI_BYTE(r5, 0x23)].
 * RS tableAddr = 0x08022DD8, BM tableAddr = 0x08022DDC.
 * Leaves result in r0. */
u32 RomGbaNaviWaitRollCb(const u8 *rom, u32 romSize, u32 tableAddr, u32 r5,
                         const struct RomGbaNaviWaitRollCalls *calls, void *ctx) {
    u32 rng = 0u;
    u32 idx = 0u;
    u32 base = 0u;
    if (!calls) return 0u;
    if (calls->getPositiveSignedRng) rng = calls->getPositiveSignedRng(ctx);
    if (calls->naviByte) idx = calls->naviByte(ctx, r5, 0x23u);
    if (rom && rom_ok(tableAddr + idx, 1u, romSize, 1u)) {
        base = rom_r8(rom, tableAddr + idx);
    }
    return (base + (rng & 7u)) & 0xFFFFFFFFu;
}

/* RS 0x08022DE8 / BM 0x08022DEC (asm/code_02.s:3958)
 * Writes arg0, arg1, arg2 into [r5->0x58 + 0x70 + 0x16..0x19].
 * Checks BN4_NAVI_BYTE(r5, 0x23) == 0x0C:
 *   != 0x0C: BN4_SET_ACTION(7), then sub_080EB1D8().
 *   == 0x0C: writes specialCbAddr (RS 0x080EF5D4) to [+0x1C], BN4_SET_ACTION(0x6A). */
void RomGbaNaviActionTriggerCb(u8 *ewram, u32 r5, u8 arg0, u8 arg1, u16 arg2,
                               u32 specialCbAddr,
                               const struct RomGbaNaviActionTriggerCalls *calls, void *ctx) {
    u32 base;
    u32 naviVal = 0u;
    if (!ewram || !ew_ok(r5 + 0x58u, 4u, 4u)) return;
    base = ew_r32(ewram, r5 + 0x58u) + 0x70u;
    if (calls && calls->naviByte) naviVal = calls->naviByte(ctx, r5, 0x23u);
    if (ew_ok(base + 0x16u, 4u, 2u)) {
        ew_w8(ewram, base + 0x16u, arg0);
        ew_w8(ewram, base + 0x17u, arg1);
        ew_w16(ewram, base + 0x18u, arg2);
    }
    if (naviVal != 0x0Cu) {
        if (calls && calls->setAction) calls->setAction(ctx, r5, 7u);
        if (calls && calls->afterAction) calls->afterAction(ctx, r5);
    } else {
        if (ew_ok(base + 0x1Cu, 4u, 4u)) ew_w32(ewram, base + 0x1Cu, specialCbAddr);
        if (calls && calls->setAction) calls->setAction(ctx, r5, 0x6Au);
    }
}

/* RS 0x08022FFA / BM 0x08022FFE (asm/code_02.s:4256)
 * Clears 0x10-byte slot at 0x02037A70 + slotIdx*0x10; if [slot+0xC] != 0,
 * writes 1 to byte [[slot+0xC] + 5] and clears [slot+0xC].
 * Leaves r0 = slot address. */
u32 RomGbaBattleSlotClear(u8 *ewram, u32 slotIdx) {
    u32 slot = 0x02037A70u + slotIdx * 0x10u;
    u32 linked;
    if (!ewram || !ew_ok(slot, 0x10u, 4u)) return slot;
    ew_w16(ewram, slot + 0u, 0u);
    ew_w16(ewram, slot + 4u, 0u);
    ew_w16(ewram, slot + 2u, 0u);
    ew_w32(ewram, slot + 8u, 0u);
    linked = ew_r32(ewram, slot + 0x0Cu);
    if (linked != 0u) {
        if (ew_ok(linked + 5u, 1u, 1u)) ew_w8(ewram, linked + 5u, 1u);
        ew_w32(ewram, slot + 0x0Cu, 0u);
    }
    return slot;
}

/* RS 0x08026144 / BM 0x08026148 (asm/code_02.s:11065)
 * Populates map graphics state at 0x0200D8E0 from ROM map/callback tables.
 * Signed compare areaGroup >= 0x80 selects net tables and subtracts 0x80.
 * Leaves r0 = tilemapHdrAddr, r1 = 0x02014000. */
void RomGbaMapGfxSelectArea(u8 *ewram, const u8 *rom, u32 romSize,
                            s32 areaGroup, u32 subArea,
                            u32 mapTableRwAddr, u32 mapCbTableRwAddr,
                            u32 mapTableNetAddr, u32 mapCbTableNetAddr) {
    u32 mapTbl;
    u32 cbTbl;
    u32 grpIdx;
    u32 mapEntry;
    u32 cbEntry;
    u32 tilemapHdr;
    u32 r5 = 0x0200D8E0u;
    if (!ewram || !rom || !ew_ok(r5, 0x24u, 4u)) return;
    if (areaGroup < 0x80) {
        mapTbl = mapTableRwAddr;
        cbTbl = mapCbTableRwAddr;
        grpIdx = (u32)areaGroup;
    } else {
        mapTbl = mapTableNetAddr;
        cbTbl = mapCbTableNetAddr;
        grpIdx = (u32)(areaGroup - 0x80);
    }
    if (!rom_ok(mapTbl + (grpIdx << 2), 4u, romSize, 4u)) return;
    if (!rom_ok(cbTbl + (grpIdx << 2), 4u, romSize, 4u)) return;
    mapEntry = rom_r32(rom, mapTbl + (grpIdx << 2)) + subArea * 0x0Cu;
    cbEntry  = rom_r32(rom, cbTbl  + (grpIdx << 2)) + subArea * 0x0Cu;
    if (!rom_ok(mapEntry, 0x0Cu, romSize, 4u) || !rom_ok(cbEntry, 0x0Cu, romSize, 4u)) return;

    ew_w32(ewram, r5 + 8u, mapEntry);
    ew_w32(ewram, r5 + 0x18u, rom_r32(rom, cbEntry + 0u));
    ew_w32(ewram, r5 + 0x1Cu, rom_r32(rom, cbEntry + 4u));
    ew_w32(ewram, r5 + 0x20u, rom_r32(rom, cbEntry + 8u));

    tilemapHdr = rom_r32(rom, mapEntry + 8u);
    if (rom_ok(tilemapHdr, 2u, romSize, 1u)) {
        ew_w8(ewram, r5 + 0u, rom_r8(rom, tilemapHdr + 0u));
        ew_w8(ewram, r5 + 1u, rom_r8(rom, tilemapHdr + 1u));
    }
    ew_w32(ewram, r5 + 0x10u, rom_r32(rom, mapEntry + 4u));
    ew_w32(ewram, r5 + 0x14u, rom_r32(rom, mapEntry + 0u));
    ew_w32(ewram, r5 + 0x0Cu, 0x02014000u);
}

/* RS 0x080261BA / BM 0x080261BE (asm/code_02.s:11134)
 * Loads map palette (IWRAM 0x03002A50), 2 LZ77 tileset chunks into VRAM
 * (via staging buffer 0x02014000), tilemap header + LZ77 tilemap data,
 * then dispatches indirect callback [0x0200D8E0 + 0x1C]. */
void RomGbaMapGfxLoadCb(const u8 *ewram, const u8 *rom, u32 romSize,
                        const struct RomGbaMapGfxLoadCalls *calls, void *ctx) {
    u32 r5 = 0x0200D8E0u;
    u32 palPtr;
    u32 descBase;
    u32 desc;
    u32 mapEntry;
    u32 tilemapHdr = 0u;
    u32 cbTarget;
    int i;
    if (!ewram || !calls || !ew_ok(r5, 0x20u, 4u)) return;

    palPtr = ew_r32(ewram, r5 + 0x10u);
    if (calls->copyByEightWords) {
        calls->copyByEightWords(ctx, palPtr + 4u, 0x03002A50u, 0x1A0u);
    }

    descBase = ew_r32(ewram, r5 + 0x14u);
    desc = descBase;
    for (i = 0; i < 2; i++) {
        u32 relOff = 0u;
        u32 vramOff = 0u;
        u32 wordCount = 0u;
        mem_r32(ewram, rom, romSize, desc + 4u, &relOff);
        if (calls->lz77UnCompVram) {
            calls->lz77UnCompVram(ctx, descBase + relOff, 0x02014000u);
        }
        mem_r32(ewram, rom, romSize, desc + 8u, &vramOff);
        mem_r32(ewram, rom, romSize, desc + 0u, &wordCount);
        if (calls->copyByEightWords) {
            calls->copyByEightWords(ctx, 0x02014000u, 0x06000000u + vramOff, wordCount << 2);
        }
        desc += 0x0Cu;
    }

    mapEntry = ew_r32(ewram, r5 + 8u);
    mem_r32(ewram, rom, romSize, mapEntry + 8u, &tilemapHdr);
    if (calls->copyWords) {
        calls->copyWords(ctx, tilemapHdr, 0x02014000u, 0x0Cu);
    }
    if (calls->lz77UnCompVram) {
        calls->lz77UnCompVram(ctx, tilemapHdr + 0x0Cu, 0x0201400Cu);
    }
    cbTarget = ew_r32(ewram, r5 + 0x1Cu);
    if (calls->indirect) {
        calls->indirect(ctx, cbTarget);
    }
}

/* RS 0x08026234 / BM 0x08026238 (asm/code_02.s:11195)
 * If [descAddr + 0] != 0, decompresses overlay tileset and tilemap via
 * SWI_LZ77UnCompVram twice. */
void RomGbaMapOverlayDecompCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 descAddr,
                              const struct RomGbaMapOverlayDecompCalls *calls, void *ctx) {
    u32 r7 = 0u;
    u32 relOff = 0u;
    u32 dst0 = 0u;
    u32 src1 = 0u;
    u32 dst1 = 0u;
    if (!calls) return;
    if (!mem_r32(ewram, rom, romSize, descAddr, &r7) || r7 == 0u) return;
    mem_r32(ewram, rom, romSize, r7 + 4u, &relOff);
    mem_r32(ewram, rom, romSize, descAddr + 4u, &dst0);
    if (calls->lz77UnCompVram) calls->lz77UnCompVram(ctx, r7 + relOff, dst0);
    mem_r32(ewram, rom, romSize, descAddr + 0x0Cu, &src1);
    mem_r32(ewram, rom, romSize, descAddr + 0x10u, &dst1);
    if (calls->lz77UnCompVram) calls->lz77UnCompVram(ctx, src1 + 0x0Cu, dst1);
}

/* RS 0x08026266 / BM 0x0802626A (asm/code_02.s:11223)
 * If [descAddr + 0] != 0, uploads overlay palette, tileset, and tilemap
 * via CopyByEightWords three times. */
void RomGbaMapOverlayUploadCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 descAddr,
                              const struct RomGbaMapOverlayUploadCalls *calls, void *ctx) {
    u32 r7 = 0u;
    u32 palSrc = 0u, palDst = 0u, palSize = 0u;
    u32 tileSrc = 0u, tileDst = 0u, tileWords = 0u;
    u32 mapSrc = 0u, mapDst = 0u, mapHdr = 0u, w = 0u, h = 0u;
    if (!calls) return;
    if (!mem_r32(ewram, rom, romSize, descAddr, &r7) || r7 == 0u) return;

    mem_r32(ewram, rom, romSize, descAddr + 0x18u, &palSrc);
    mem_r32(ewram, rom, romSize, descAddr + 0x1Cu, &palDst);
    mem_r32(ewram, rom, romSize, descAddr + 0x20u, &palSize);
    if (calls->copyByEightWords) calls->copyByEightWords(ctx, palSrc + 4u, palDst, palSize);

    mem_r32(ewram, rom, romSize, descAddr + 4u, &tileSrc);
    mem_r32(ewram, rom, romSize, descAddr + 8u, &tileDst);
    mem_r32(ewram, rom, romSize, r7, &tileWords);
    if (calls->copyByEightWords) calls->copyByEightWords(ctx, tileSrc, tileDst, tileWords << 2);

    mem_r32(ewram, rom, romSize, descAddr + 0x10u, &mapSrc);
    mem_r32(ewram, rom, romSize, descAddr + 0x14u, &mapDst);
    mem_r32(ewram, rom, romSize, descAddr + 0x0Cu, &mapHdr);
    mem_r8(ewram, rom, romSize, mapHdr + 0u, &w);
    mem_r8(ewram, rom, romSize, mapHdr + 1u, &h);
    if (calls->copyByEightWords) calls->copyByEightWords(ctx, mapSrc, mapDst, (w * h) << 1);
}

/* RS 0x0802678C / BM 0x08026790 (asm/code_02.s:11943)
 * Decompresses area coordinate/collision pack into 0x0202A000 and initializes
 * collision (0x080267F4), height (0x080272E8), warp (0x08027514), special (0x080276E0). */
void RomGbaMapCoordLoadCb(const u8 *rom, u32 romSize, s32 areaGroup, u32 subArea,
                          u32 coordTableRwAddr, u32 coordTableNetAddr,
                          const struct RomGbaMapCoordLoadCalls *calls, void *ctx) {
    u32 tbl;
    u32 grpIdx;
    u32 subTbl;
    u32 entryPtr;
    u32 base = 0x0202A000u;
    if (!rom || !calls) return;
    if (areaGroup < 0x80) {
        tbl = coordTableRwAddr;
        grpIdx = (u32)areaGroup;
    } else {
        tbl = coordTableNetAddr;
        grpIdx = (u32)(areaGroup - 0x80);
    }
    if (!rom_ok(tbl + (grpIdx << 2), 4u, romSize, 4u)) return;
    subTbl = rom_r32(rom, tbl + (grpIdx << 2));
    if (!rom_ok(subTbl + (subArea << 2), 4u, romSize, 4u)) return;
    entryPtr = rom_r32(rom, subTbl + (subArea << 2));
    if (!rom_ok(entryPtr, 0x10u, romSize, 4u)) return;

    if (calls->lz77UnCompVram) calls->lz77UnCompVram(ctx, entryPtr + 0x10u, base);
    if (calls->initCollision)  calls->initCollision(ctx, base + rom_r32(rom, entryPtr + 0u));
    if (calls->initHeight)     calls->initHeight(ctx, base + rom_r32(rom, entryPtr + 4u));
    if (calls->initWarp)       calls->initWarp(ctx, base + rom_r32(rom, entryPtr + 8u));
    if (calls->initSpecial)    calls->initSpecial(ctx, base + rom_r32(rom, entryPtr + 0x0Cu));
}

/* RS 0x08026D98 / BM 0x08026D9C (asm/code_02.s:12729)
 * Shifts dx, dy left by 14; if either is non-zero, adds (dx + [0x02010C18]) to
 * [posPtr + 0] and (dy + [0x02010C1C]) to [posPtr + 4] where posPtr = [0x02010BF0]. */
void RomGbaMapCoordApplyDelta(u8 *ewram, u32 dx, u32 dy) {
    u32 sx = dx << 14;
    u32 sy = dy << 14;
    u32 posPtr;
    if (!ewram || (sx == 0u && sy == 0u)) return;
    if (!ew_ok(0x02010BF0u, 4u, 4u) || !ew_ok(0x02010C18u, 8u, 4u)) return;
    posPtr = ew_r32(ewram, 0x02010BF0u);
    if (!ew_ok(posPtr, 8u, 4u)) return;
    ew_w32(ewram, posPtr + 0u, ew_r32(ewram, posPtr + 0u) + sx + ew_r32(ewram, 0x02010C18u));
    ew_w32(ewram, posPtr + 4u, ew_r32(ewram, posPtr + 4u) + sy + ew_r32(ewram, 0x02010C1Cu));
}

/* RS 0x08027416 / BM 0x0802741A (asm/code_02.s:13596)
 * Computes cell-local coordinates into 0x02010C00 (+0,+4,+0xC,+0x10) from
 * posAddr (+0,+4,+0xC,+0x10) shifted >> 15 minus gridCtxAddr (+0xC,+0x10) << 1.
 * Leaves r0 = 0x02010C00. */
u32 RomGbaMapCoordCalcLocalPos(u8 *ewram, u32 posAddr, u32 gridCtxAddr) {
    u32 outAddr = 0x02010C00u;
    u32 ox, oy;
    if (!ewram || !ew_ok(posAddr, 0x14u, 4u) || !ew_ok(gridCtxAddr + 0x0Cu, 8u, 4u) ||
        !ew_ok(outAddr, 0x14u, 4u)) {
        return outAddr;
    }
    ox = ew_r32(ewram, gridCtxAddr + 0x0Cu) << 1;
    oy = ew_r32(ewram, gridCtxAddr + 0x10u) << 1;
    ew_w32(ewram, outAddr + 0x00u, (u32)asr32(ew_r32(ewram, posAddr + 0x00u), 15u) - ox);
    ew_w32(ewram, outAddr + 0x04u, (u32)asr32(ew_r32(ewram, posAddr + 0x04u), 15u) - oy);
    ew_w32(ewram, outAddr + 0x0Cu, (u32)asr32(ew_r32(ewram, posAddr + 0x0Cu), 15u) - ox);
    ew_w32(ewram, outAddr + 0x10u, (u32)asr32(ew_r32(ewram, posAddr + 0x10u), 15u) - oy);
    return outAddr;
}

/* RS 0x08027528 / BM 0x0802752C (asm/code_02.s:13762)
 * Checks warp/trigger cell entries at 0x0200D8C0 for posAddr.
 * Calls calcCell (0x080273E0), binarySearchCell (0x08026806), then scans matching
 * cell entries for zMin <= posZ <= zMin + zSpan and dispatches handlerTableAddr[type].
 * Returns handler's r0, or 2 if no entry matches. */
u32 RomGbaMapWarpCheckCb(u8 *ewram, const u8 *rom, u32 romSize, u32 posAddr,
                         u32 handlerTableAddr,
                         const struct RomGbaMapWarpCheckCalls *calls, void *ctx) {
    u32 r5 = 0x0200D8C0u;
    u32 cellIdx = 0u;
    u32 entryPtr = 0u;
    s32 posZ;
    if (!ewram || !calls || !ew_ok(0x02010BF0u, 4u, 4u) || !ew_ok(r5, 0x18u, 4u)) return 2u;

    ew_w32(ewram, 0x02010BF0u, posAddr);
    if (calls->calcCell) cellIdx = calls->calcCell(ctx, posAddr, r5);
    if (calls->searchCell) entryPtr = calls->searchCell(ctx, cellIdx, r5);
    if (entryPtr == 0u || !ew_ok(posAddr + 0x0Au, 2u, 2u)) return 2u;

    posZ = (s16)ew_r16(ewram, posAddr + 0x0Au);
    for (;;) {
        u32 entryCell = 0u;
        u32 dataOff = 0u;
        u32 recAddr;
        u32 zMinByte = 0u;
        u32 zSpanByte = 0u;
        s32 zMin;
        if (!mem_r16(ewram, rom, romSize, entryPtr, &entryCell)) return 2u;
        if ((cellIdx & 0xFFFFu) != (entryCell & 0xFFFFu)) return 2u;
        if (!mem_r16(ewram, rom, romSize, entryPtr + 2u, &dataOff)) return 2u;
        recAddr = ew_r32(ewram, r5) + dataOff;
        if (!mem_r8(ewram, rom, romSize, recAddr + 0u, &zMinByte)) return 2u;
        zMin = (s8)zMinByte;
        if (posZ >= zMin) {
            if (!mem_r8(ewram, rom, romSize, recAddr + 2u, &zSpanByte)) return 2u;
            if (posZ <= zMin + (s32)zSpanByte) {
                u32 handlerIdx = 0u;
                u32 target = 0u;
                ew_w32(ewram, r5 + 0x14u, recAddr);
                mem_r8(ewram, rom, romSize, recAddr + 3u, &handlerIdx);
                if (rom && rom_ok(handlerTableAddr + (handlerIdx << 2), 4u, romSize, 4u)) {
                    target = rom_r32(rom, handlerTableAddr + (handlerIdx << 2));
                }
                if (calls->indirect) return calls->indirect(ctx, target, posAddr, r5);
                return 0u;
            }
        }
        entryPtr += 4u;
    }
}

/* RS 0x080277F4 / BM 0x080277F8 (asm/code_02.s:14098)
 * If active == 1, returns byte [[0x0200D8A0 + 0x14] + 1]; else 0. */
u32 RomGbaMapSpecialGetParam(const u8 *ewram, u32 active) {
    u32 recAddr;
    if (active != 1u || !ewram || !ew_ok(0x0200D8A0u + 0x14u, 4u, 4u)) return 0u;
    recAddr = ew_r32(ewram, 0x0200D8A0u + 0x14u);
    if (!ew_ok(recAddr + 1u, 1u, 1u)) return 0u;
    return ew_r8(ewram, recAddr + 1u);
}

/* RS 0x080293B4 / BM 0x080293B8 (asm/code_02.s:16028)
 * Checks sub_0802DA1C(1) == 0, then dispatches an indirect handler from
 * rwTableAddr (RS 0x080293FC) or netTableAddr (RS 0x0802941C) indexed by
 * [0x0200B120 + 4] and event flag (0x11, 0x7D) for real-world areas. */
void RomGbaMapWeatherDispatchCb(const u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                u32 rwTableAddr, u32 netTableAddr,
                                const struct RomGbaMapWeatherDispatchCalls *calls, void *ctx) {
    u32 gsAddr;
    u32 areaGroup;
    u32 stateIdx;
    u32 tblAddr;
    u32 off;
    u32 target = 0u;
    if (!ewram || !calls) return;
    if (calls->checkActive && calls->checkActive(ctx, 1u) != 0u) return;
    if (!ew_ok(slAddr + 0x40u, 4u, 4u) || !ew_ok(0x0200B120u + 4u, 1u, 1u)) return;
    gsAddr = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gsAddr + 4u, 1u, 1u)) return;
    areaGroup = ew_r8(ewram, gsAddr + 4u);
    stateIdx = ew_r8(ewram, 0x0200B120u + 4u);

    if (areaGroup < 0x80u) {
        off = 0u;
        if (stateIdx != 0u) {
            off = stateIdx << 3;
            if (!calls->testEventFlag || calls->testEventFlag(ctx, 0x11u, 0x7Du) == 0u) {
                off -= 4u;
            }
        }
        tblAddr = rwTableAddr;
    } else {
        off = stateIdx << 3;
        tblAddr = netTableAddr;
    }
    if (rom && rom_ok(tblAddr + off, 4u, romSize, 4u)) {
        target = rom_r32(rom, tblAddr + off);
    }
    if (calls->indirect) calls->indirect(ctx, target);
}

/* RS 0x0802A338 / BM 0x0802A33C (asm/code_02.s:17804)
 * On area/subarea change, if flag (0x11, 0x64) is clear and script runner is free
 * (0x0802BDA2 == 0), starts scriptAAddr (RS 0x0809D328) if flag (0x11, 0x86) is clear
 * or scriptBAddr (RS 0x0809D358) with arg (curSub - 3) if set. Always clears both flags. */
void RomGbaMapAreaChangeScriptCb(const u8 *ewram, u32 slAddr,
                                 u32 scriptAAddr, u32 scriptBAddr,
                                 const struct RomGbaMapAreaChangeScriptCalls *calls, void *ctx) {
    u32 gsAddr;
    u32 curArea, curSub, prevArea, prevSub;
    if (!ewram || !calls || !ew_ok(slAddr + 0x40u, 4u, 4u)) return;
    gsAddr = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gsAddr + 4u, 0x0Au, 1u)) return;

    curArea  = ew_r8(ewram, gsAddr + 4u);
    curSub   = ew_r8(ewram, gsAddr + 5u);
    prevArea = ew_r8(ewram, gsAddr + 0x0Cu);
    prevSub  = ew_r8(ewram, gsAddr + 0x0Du);

    if (curSub != prevSub || curArea != prevArea) {
        u32 flag64 = calls->testEventFlag ? calls->testEventFlag(ctx, 0x11u, 0x64u) : 1u;
        if (flag64 == 0u) {
            u32 busy = calls->checkScriptFree ? calls->checkScriptFree(ctx) : 1u;
            if (busy == 0u) {
                u32 flag86 = calls->testEventFlag ? calls->testEventFlag(ctx, 0x11u, 0x86u) : 0u;
                if (flag86 == 0u) {
                    if (calls->startScript) calls->startScript(ctx, scriptAAddr, 0x86u);
                } else {
                    u32 arg1 = (curSub - 5u) + 2u;
                    if (calls->startScript) calls->startScript(ctx, scriptBAddr, arg1);
                }
            }
        }
    }
    if (calls->clearEventFlag) {
        calls->clearEventFlag(ctx, 0x11u, 0x64u);
        calls->clearEventFlag(ctx, 0x11u, 0x86u);
    }
}

/* RS 0x0802DF2C / BM 0x0802DF30 (asm/code_02.s:24710)
 * Transitions main state to 4, gameState[0]=0, gameState[0x12]=8, dispState[0]=0x40,
 * then calls SetBgPreset(6), 0x080A8EB0, 0x0804E558, and 0x08053908(0x40). */
void RomGbaMapEnterMenuModeCb(u8 *ewram, u32 slAddr,
                              const struct RomGbaMapEnterMenuModeCalls *calls, void *ctx) {
    u32 mainState, gsAddr, dispState;
    if (!ewram || !ew_ok(slAddr, 0x44u, 4u)) return;
    mainState = ew_r32(ewram, slAddr + 0u);
    gsAddr    = ew_r32(ewram, slAddr + 0x40u);
    dispState = ew_r32(ewram, slAddr + 8u);
    if (ew_ok(mainState, 1u, 1u)) ew_w8(ewram, mainState, 4u);
    if (ew_ok(gsAddr, 0x13u, 1u)) {
        ew_w8(ewram, gsAddr + 0u, 0u);
        ew_w8(ewram, gsAddr + 0x12u, 8u);
    }
    if (ew_ok(dispState, 2u, 2u)) ew_w16(ewram, dispState, 0x40u);
    if (!calls) return;
    if (calls->setBgPreset) calls->setBgPreset(ctx, 6u);
    if (calls->fnA8EB0)     calls->fnA8EB0(ctx);
    if (calls->fn4E558)     calls->fn4E558(ctx);
    if (calls->fn53908)     calls->fn53908(ctx, 0x40u);
}
