#include "core_ewram_rom.h"

/*
 * core_cutscene_leaf_rom.c (cprep63 Part A)
 *
 * ROM-traced cutscene & map-script callee leaves and small composites:
 *   code_06.s (BM = RS + 0x0C, verified against build/bm/bn4_bm.map):
 *     0x080A6E28 / 0x080A6E34  RomGbaMoveStepsSetSpeed
 *     0x080A6E38 / 0x080A6E44  RomGbaSub080A6E38
 *     0x080A6ED2 / 0x080A6EDE  RomGbaPlayerSetFacingByte
 *     0x080A6EE6 / 0x080A6EF2  RomGbaPlayerAffineReset (falls through to 0x080A6EEC)
 *     0x080A6EEC / 0x080A6EF8  RomGbaPlayerAffineSet
 *     0x080A6F00 / 0x080A6F0C  RomGbaPlayerAffineAdd
 *     0x080A6F18 / 0x080A6F24  RomGbaPlayerFlashClear  (falls through to 0x080A6F1A)
 *     0x080A6F1A / 0x080A6F26  RomGbaPlayerFlashSet
 *     0x080A6F4C / 0x080A6F58  RomGbaPlayerGetAnimFrameStatusCb
 *     0x080A6FF4 / 0x080A7000  RomGbaMoveStepsSetPtr
 *   code_02.s (BM = RS + 4, verified against build/bm/bn4_bm.map):
 *     0x0802DA1C / 0x0802DA20  RomGbaCam2DA1CTestMask
 *     0x0802BCCC / 0x0802BCD0  RomGbaMapMusicLookup
 *     0x0802BD00 / 0x0802BD04  RomGbaMapMusicPlayCb
 *     0x080273E0 / 0x080273E4  RomGbaMapColCellIndex
 *     0x08026806 / 0x0802680A  RomGbaMapColBinSearch
 *     0x080276F2 / 0x080276F6  RomGbaMapColQueryCb
 *     0x080297AC / 0x080297B0  RomGbaMapHelper297ACCb
 *     0x0802D4C4 / 0x0802D4C8  RomGbaHealFullHp
 *     0x0802D508 / 0x0802D50C  RomGbaApplyHpMemItemCb
 */

static u32 cl_read_u32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr)
{
    if (ewram && ew_ok(addr, 4u, 4u)) { return ew_r32(ewram, addr); }
    if (rom && addr >= 0x08000000u && (addr - 0x08000000u) + 4u <= romSize) {
        u32 o = addr - 0x08000000u;
        return ((u32)rom[o]) | ((u32)rom[o + 1u] << 8) | ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
    }
    return 0u;
}

static u16 cl_read_u16(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr)
{
    if (ewram && ew_ok(addr, 2u, 2u)) { return ew_r16(ewram, addr); }
    if (rom && addr >= 0x08000000u && (addr - 0x08000000u) + 2u <= romSize) {
        u32 o = addr - 0x08000000u;
        return (u16)((u16)rom[o] | ((u16)rom[o + 1u] << 8));
    }
    return 0u;
}

static u8 cl_read_u8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr)
{
    if (ewram && ew_ok(addr, 1u, 1u)) { return ew_r8(ewram, addr); }
    if (rom && addr >= 0x08000000u && (addr - 0x08000000u) < romSize) {
        return rom[addr - 0x08000000u];
    }
    return 0u;
}

/* 0x080A6E28 RS / 0x080A6E34 BM (op 3F): if [0x0200B1F0+0x15]!=0, [0x0200B1F0+0x1A]=(u16)speed */
void RomGbaMoveStepsSetSpeed(u8 *ewram, u16 speed)
{
    if (!ewram || !ew_ok(0x0200B1F0u, 0x1Cu, 2u)) { return; }
    if (ew_r8(ewram, 0x0200B1F0u + 0x15u) != 0u) {
        ew_w16(ewram, 0x0200B1F0u + 0x1Au, speed);
    }
}

/* 0x080A6E38 RS / 0x080A6E44 BM (op 06): leaf returning 0 in r0 */
u32 RomGbaSub080A6E38(void)
{
    return 0u;
}

/* 0x080A6ED2 RS / 0x080A6EDE BM (op 44): [[[sl+0x40]+0x28]+0x10] = facing */
void RomGbaPlayerSetFacingByte(u8 *ewram, u32 slAddr, u8 facing)
{
    u32 gs, pl;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) { return; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 0x28u, 4u, 4u)) { return; }
    pl = ew_r32(ewram, gs + 0x28u);
    if (ew_ok(pl + 0x10u, 1u, 1u)) {
        ew_w8(ewram, pl + 0x10u, facing);
    }
}

/* 0x080A6EEC RS / 0x080A6EF8 BM (op 41): [0x02000890..+2] = {sx, sy, rot} */
void RomGbaPlayerAffineSet(u8 *ewram, u8 sx, u8 sy, u8 rot)
{
    if (!ewram || !ew_ok(0x02000890u, 3u, 1u)) { return; }
    ew_w8(ewram, 0x02000890u, sx);
    ew_w8(ewram, 0x02000891u, sy);
    ew_w8(ewram, 0x02000892u, rot);
}

/* 0x080A6EE6 RS / 0x080A6EF2 BM (op 41): falls through into 0x080A6EEC with (0x40, 0x40, 0) */
void RomGbaPlayerAffineReset(u8 *ewram)
{
    RomGbaPlayerAffineSet(ewram, 0x40u, 0x40u, 0u);
}

/* 0x080A6F00 RS / 0x080A6F0C BM (op 41): [0x02000890..+2] += {dx, dy, dr} */
void RomGbaPlayerAffineAdd(u8 *ewram, s8 dx, s8 dy, s8 dr)
{
    if (!ewram || !ew_ok(0x02000890u, 3u, 1u)) { return; }
    ew_w8(ewram, 0x02000890u, (u8)(ew_r8(ewram, 0x02000890u) + (u8)dx));
    ew_w8(ewram, 0x02000891u, (u8)(ew_r8(ewram, 0x02000891u) + (u8)dy));
    ew_w8(ewram, 0x02000892u, (u8)(ew_r8(ewram, 0x02000892u) + (u8)dr));
}

/* 0x080A6F1A RS / 0x080A6F26 BM (op 42): [0x02000890+6] = timer */
void RomGbaPlayerFlashSet(u8 *ewram, u16 timer)
{
    if (!ewram || !ew_ok(0x02000896u, 2u, 2u)) { return; }
    ew_w16(ewram, 0x02000896u, timer);
}

/* 0x080A6F18 RS / 0x080A6F24 BM (op 42): falls through into 0x080A6F1A with 0 */
void RomGbaPlayerFlashClear(u8 *ewram)
{
    RomGbaPlayerFlashSet(ewram, 0u);
}

/* 0x080A6F4C RS / 0x080A6F58 BM (op 05): calls SpriteObj_GetAnimFrameStatus(playerObj) */
u32 RomGbaPlayerGetAnimFrameStatusCb(const u8 *ewram, u32 slAddr,
                                     u32 (*getAnimFrameStatusFn)(void *ctx, u32 playerObj),
                                     void *ctx)
{
    u32 gs, pl;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) { return 0u; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 0x28u, 4u, 4u)) { return 0u; }
    pl = ew_r32(ewram, gs + 0x28u);
    return getAnimFrameStatusFn ? getAnimFrameStatusFn(ctx, pl) : 0u;
}

/* 0x080A6FF4 RS / 0x080A7000 BM (op 40): [0x0200B1F0+0x20] = ptr */
void RomGbaMoveStepsSetPtr(u8 *ewram, u32 ptr)
{
    if (!ewram || !ew_ok(0x0200B1F0u + 0x20u, 4u, 4u)) { return; }
    ew_w32(ewram, 0x0200B1F0u + 0x20u, ptr);
}

/* 0x0802DA1C RS / 0x0802DA20 BM (op 0C): tests [0x0200F770+8] & mask (asm sets Z flag) */
u32 RomGbaCam2DA1CTestMask(const u8 *ewram, u32 mask)
{
    if (!ewram || !ew_ok(0x0200F778u, 4u, 4u)) { return 0u; }
    return ew_r32(ewram, 0x0200F778u) & mask;
}

/* 0x0802BCCC RS / 0x0802BCD0 BM (op 4A): looks up area music in BN4_MAP_MUSIC, stores at [prog+5] */
u8 RomGbaMapMusicLookup(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 mapMusicTableAddr)
{
    u32 gs, prog, grp, map, slot, listPtr, i;
    if (!ewram || !ew_ok(slAddr + 0x40u, 8u, 4u)) { return 0xFFu; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    prog = ew_r32(ewram, slAddr + 0x44u);
    if (!ew_ok(gs + 4u, 4u, 1u) || !ew_ok(prog + 5u, 1u, 1u)) { return 0xFFu; }
    grp = (u32)ew_r8(ewram, gs + 4u);
    map = (u32)ew_r8(ewram, gs + 5u);
    slot = (u32)ew_r8(ewram, gs + 7u);
    listPtr = cl_read_u32(ewram, rom, romSize, mapMusicTableAddr + (slot << 2));
    for (i = 0u; i < 256u; i++) {
        u8 entGrp = cl_read_u8(ewram, rom, romSize, listPtr + i * 8u);
        if (entGrp == 0xFFu) {
            ew_w8(ewram, prog + 5u, 0xFFu);
            return 0xFFu;
        }
        if ((u32)entGrp == grp) {
            u32 mapArr = cl_read_u32(ewram, rom, romSize, listPtr + i * 8u + 4u);
            u8 song = cl_read_u8(ewram, rom, romSize, mapArr + map);
            ew_w8(ewram, prog + 5u, song);
            return song;
        }
    }
    ew_w8(ewram, prog + 5u, 0xFFu);
    return 0xFFu;
}

/* 0x0802BD00 RS / 0x0802BD04 BM (op 4A): calls BN4_PLAY_MUSIC([prog+5]) */
void RomGbaMapMusicPlayCb(const u8 *ewram, u32 slAddr,
                          void (*playMusicFn)(void *ctx, u32 songId), void *ctx)
{
    u32 prog;
    if (!ewram || !ew_ok(slAddr + 0x44u, 4u, 4u)) { return; }
    prog = ew_r32(ewram, slAddr + 0x44u);
    if (!ew_ok(prog + 5u, 1u, 1u)) { return; }
    if (playMusicFn) {
        playMusicFn(ctx, (u32)ew_r8(ewram, prog + 5u));
    }
}

/* 0x080273E0 RS / 0x080273E4 BM: computes collision cell index from [pos+2]/[pos+6] into [r5+8],
 * aligned coords into [r5+0xC]/[r5+0x10]; returns r1 = [r5+8] (u16). */
u16 RomGbaMapColCellIndex(u8 *ewram, u32 colStateAddr, u32 posAddr)
{
    s32 x, y, cx, cy, hw, hh, idx;
    if (!ewram || !ew_ok(colStateAddr, 0x14u, 4u) || !ew_ok(posAddr, 8u, 2u)) { return 0u; }
    x = (s32)(s16)ew_r16(ewram, posAddr + 2u);
    y = (s32)(s16)ew_r16(ewram, posAddr + 6u);
    cx = x >> 3;
    cy = y >> 3;
    hh = (s32)((u32)ew_r8(ewram, colStateAddr + 7u) >> 1);
    hw = (s32)((u32)ew_r8(ewram, colStateAddr + 6u) >> 1);
    cy += hh;
    cx += hw;
    idx = cy * (hw << 1) + cx;
    ew_w16(ewram, colStateAddr + 8u, (u16)idx);
    ew_w32(ewram, colStateAddr + 0x0Cu, (u32)(x & ~7));
    ew_w32(ewram, colStateAddr + 0x10u, (u32)(y & ~7));
    return ew_r16(ewram, colStateAddr + 8u);
}

/* 0x08026806 RS / 0x0802680A BM: binary search for u16 cellIdx in sorted 4-byte table [r5] (count [r5+4]);
 * walks back to first match; returns entry GBA addr in r2 (0 if not found). */
u32 RomGbaMapColBinSearch(const u8 *ewram, const u8 *rom, u32 romSize, u32 colStateAddr, u16 cellIdx)
{
    u32 base, lo, hi, mid, addr = 0u;
    u16 cur = 0u;
    if (!ewram || !ew_ok(colStateAddr, 6u, 2u)) { return 0u; }
    hi = (u32)ew_r16(ewram, colStateAddr + 4u);
    if (hi == 0u) { return 0u; }
    base = ew_r32(ewram, colStateAddr);
    lo = 0u;
    while (lo < hi) {
        mid = (lo + hi) >> 1;
        addr = base + (mid << 2);
        cur = cl_read_u16(ewram, rom, romSize, addr);
        if (cellIdx == cur) {
            break;
        }
        if ((s32)(u32)cellIdx > (s32)(u32)cur) {
            lo = mid + 1u;
        } else {
            hi = mid;
        }
    }
    if (cellIdx != cur) {
        return 0u;
    }
    while (addr >= base + 4u) {
        if (cl_read_u16(ewram, rom, romSize, addr - 4u) != cellIdx) {
            break;
        }
        addr -= 4u;
    }
    return addr;
}

/* 0x080276F2 RS / 0x080276F6 BM: MapColQuery (callback form).
 * Returns r0; writes r1 and r2 to outR1/outR2 if non-NULL. */
u32 RomGbaMapColQueryCb(u8 *ewram, const u8 *rom, u32 romSize, u32 posAddr,
                        const u32 *shapeTable, u32 shapeTableLen,
                        const struct RomGbaMapColQueryCalls *calls, void *ctx,
                        u32 *outR1, u32 *outR2)
{
    const u32 colState = 0x0200D8A0u;
    u16 cellIdx;
    u32 entryAddr;

    if (outR1) { *outR1 = 0u; }
    if (outR2) { *outR2 = 0u; }
    if (!ewram || !ew_ok(0x02010BF0u, 4u, 4u) || !ew_ok(colState, 0x18u, 4u)) { return 0u; }

    ew_w32(ewram, 0x02010BF0u, posAddr);
    cellIdx = (calls && calls->cellIndex) ? calls->cellIndex(ctx, colState, posAddr) : 0u;
    entryAddr = (calls && calls->binSearch) ? calls->binSearch(ctx, colState, cellIdx) : 0u;
    if (entryAddr == 0u) {
        return 0u;
    }

    for (;;) {
        u16 key = cl_read_u16(ewram, rom, romSize, entryAddr);
        u16 relOff;
        u32 shapeAddr;
        s32 zMin, zMax, posZ;
        u8 shapeType;
        u32 hitRes = 0u;

        if (key != cellIdx) {
            return 0u;
        }
        relOff = cl_read_u16(ewram, rom, romSize, entryAddr + 2u);
        shapeAddr = ew_r32(ewram, colState) + (u32)relOff;
        zMin = (s32)(s8)cl_read_u8(ewram, rom, romSize, shapeAddr);
        posZ = (s32)(s16)cl_read_u16(ewram, rom, romSize, posAddr + 0x0Au);
        if (posZ >= zMin) {
            zMax = zMin + (s32)(u32)cl_read_u8(ewram, rom, romSize, shapeAddr + 2u);
            if (posZ <= zMax) {
                ew_w32(ewram, colState + 0x14u, shapeAddr);
                shapeType = cl_read_u8(ewram, rom, romSize, shapeAddr + 3u);
                if (shapeTable && (u32)shapeType < shapeTableLen && calls && calls->indirectShapeFn) {
                    hitRes = calls->indirectShapeFn(ctx, shapeTable[shapeType], posAddr, shapeAddr);
                }
                if (hitRes != 0u) {
                    u32 r0 = hitRes;
                    if (outR1) { *outR1 = hitRes; }
                    if (outR2) { *outR2 = (u32)shapeType; }
                    if ((s32)r0 <= 0x0E) {
                        u32 flagSet = (calls && calls->testEventFlag)
                                          ? calls->testEventFlag(ctx, r0 + 0x114Fu)
                                          : 0u;
                        if (flagSet == 0u) {
                            r0 = 0u;
                        }
                    }
                    return r0;
                }
            }
        }
        entryAddr += 4u;
    }
}

/* 0x080297AC RS / 0x080297B0 BM (op 4F): [0x0200B120+7]=0, [0x0200B120+4]=val; if (s32)val >= 3 -> PlaySfx(0x9C) */
void RomGbaMapHelper297ACCb(u8 *ewram, u32 val, void (*playSfxFn)(void *ctx, u32 sfxId), void *ctx)
{
    if (!ewram || !ew_ok(0x0200B120u, 8u, 1u)) { return; }
    ew_w8(ewram, 0x0200B120u + 7u, 0u);
    ew_w8(ewram, 0x0200B120u + 4u, (u8)(val & 0xFFu));
    if ((s32)val >= 3 && playSfxFn) {
        playSfxFn(ctx, 0x9Cu);
    }
}

/* 0x0802D4C4 RS / 0x0802D4C8 BM (op 61): [prog+0x14] = [gs+0x20] = [gs+0x22] */
void RomGbaHealFullHp(u8 *ewram, u32 slAddr)
{
    u32 gs, prog;
    u16 maxHp;
    if (!ewram || !ew_ok(slAddr + 0x40u, 8u, 4u)) { return; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    prog = ew_r32(ewram, slAddr + 0x44u);
    if (!ew_ok(gs + 0x20u, 4u, 2u) || !ew_ok(prog + 0x14u, 2u, 2u)) { return; }
    maxHp = ew_r16(ewram, gs + 0x22u);
    ew_w16(ewram, prog + 0x14u, maxHp);
    ew_w16(ewram, gs + 0x20u, maxHp);
}

/* 0x0802D508 RS / 0x0802D50C BM (under InventoryAddItem): HP Memory (itemId == 0xA0) boost. */
void RomGbaApplyHpMemItemCb(u8 *ewram, u32 slAddr, u32 shift, u32 qty, u32 itemId,
                            u32 (*testEventFlagHLFn)(void *ctx, u32 hi, u32 lo), void *ctx)
{
    u32 gs, prog;
    u32 addBase, addCur, v;
    if (!ewram || itemId != 0xA0u || !ew_ok(slAddr + 0x40u, 8u, 4u)) { return; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    prog = ew_r32(ewram, slAddr + 0x44u);
    if (!ew_ok(gs + 0x20u, 4u, 2u) || !ew_ok(prog + 0x14u, 4u, 2u)) { return; }

    addBase = (0x14u >> shift) * qty;
    v = (u32)ew_r16(ewram, prog + 0x16u) + addBase;
    if ((s32)v > 0x270F) { v = 0x270Fu; }
    ew_w16(ewram, prog + 0x16u, (u16)v);

    {
        u32 half = (testEventFlagHLFn && testEventFlagHLFn(ctx, 0x0Cu, 0x49u) != 0u) ? 1u : 0u;
        addCur = 0x14u >> half;
    }
    v = (u32)ew_r16(ewram, gs + 0x20u) + addCur;
    if ((s32)v > 0x270F) { v = 0x270Fu; }
    ew_w16(ewram, gs + 0x20u, (u16)v);

    v = (u32)ew_r16(ewram, gs + 0x22u) + addCur;
    if ((s32)v > 0x270F) { v = 0x270Fu; }
    ew_w16(ewram, gs + 0x22u, (u16)v);

    v = (u32)ew_r16(ewram, prog + 0x14u) + addCur;
    if ((s32)v > 0x270F) { v = 0x270Fu; }
    ew_w16(ewram, prog + 0x14u, (u16)v);
}
