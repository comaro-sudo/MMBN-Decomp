/*
 * cprep106: Attack-object spawns, part 2 (asm/code_08.s & asm/code_09.s).
 * ROM-traced EWRAM + callback implementations for 21 functions.
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static int rom_ok(const u8 *rom, u32 romSize, u32 addr, u32 len) {
    return rom && addr >= ROM_BASE && len <= romSize && addr - ROM_BASE <= romSize - len;
}

static u32 rom_r8(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom_ok(rom, romSize, addr, 1u)) return 0u;
    return rom[addr - ROM_BASE];
}

static u32 rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom_ok(rom, romSize, addr, 4u)) return 0u;
    {
        u32 o = addr - ROM_BASE;
        return (u32)rom[o] | ((u32)rom[o + 1u] << 8)
             | ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
    }
}

/* RS 0x080DD73C / BM 0x080DD748 (asm/code_08.s:28463)
 * Calls 0x080019A8(8 if side==0 else 4), then 0x080406A4; if non-zero (link
 * battle) and ([sl+0x18]+0xD ^ [r5+0x16]) != 0, calls 0x08015B9E(0x00020000). */
void RomGbaSoundAndMoodOnHitCb(const u8 *ewram, u32 slAddr, u32 r5,
                               const struct RomGbaSoundAndMoodOnHitCalls *calls,
                               void *ctx) {
    u32 side, arg;
    if (!ewram || !calls || !ew_ok(r5, 0x17u, 1u)) return;
    side = ew_r8(ewram, r5 + 0x16u);
    arg = (side == 0u) ? 8u : 4u;
    if (calls->appearBitsSet) {
        calls->appearBitsSet(ctx, arg);
    }
    if (calls->isLinkBattle && calls->isLinkBattle(ctx) != 0u) {
        if (ew_ok(slAddr, 0x1Cu, 4u)) {
            u32 bstate = ew_r32(ewram, slAddr + 0x18u);
            if (ew_ok(bstate, 0x0Eu, 1u)) {
                u32 localSide = ew_r8(ewram, bstate + 0x0Du);
                u32 curSide = ew_r8(ewram, r5 + 0x16u);
                if ((localSide ^ curSide) != 0u && calls->setMoodFlag) {
                    calls->setMoodFlag(ctx, 0x00020000u);
                }
            }
        }
    }
}

/* RS 0x080DF332 / BM 0x080DF33E (asm/code_08.s:32231)
 * Tests [[r5+0x54]+0x54] against side mask (0x0A800000 if side!=0 else 0x05800000).
 * Asm leaves r0 = [[r5+0x54]+0x54] and sets Z from (r0 & mask).
 * Returns (val & mask) so non-zero means Z==0 (test passed). */
u32 RomGbaSideKeyMaskTest(const u8 *ewram, u32 r5) {
    u32 mask, p54, val;
    if (!ewram || !ew_ok(r5, 0x58u, 4u)) return 0u;
    mask = (ew_r8(ewram, r5 + 0x16u) != 0u) ? 0x0A800000u : 0x05800000u;
    p54 = ew_r32(ewram, r5 + 0x54u);
    if (!ew_ok(p54, 0x58u, 4u)) return 0u;
    val = ew_r32(ewram, p54 + 0x54u);
    return val & mask;
}

/* RS 0x080E1F32 / BM 0x080E1F3E (asm/code_08.s:37933)
 * Calls 0x08003344(2, r4), ORs 4 into [obj+0]. Returns r0 = spawned object. */
u32 RomGbaSpawnEffect02Flag4Cb(u8 *ewram, u32 r4,
                               const struct RomGbaSpawnObj4Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj4) return 0u;
    obj = calls->spawnObj4(ctx, 2u, r4);
    if (obj != 0u && ew_ok(obj, 1u, 1u)) {
        ew_w8(ewram, obj, ew_r8(ewram, obj) | 4u);
    }
    return obj;
}

/* RS 0x080E2622 / BM 0x080E262E (asm/code_08.s:38844)
 * Calls 0x08003344(7, r4), links side/owner/r7, sets flag bit 2 and +0xC = 1.
 * Returns r0 = spawned object (or 0 on failure). */
u32 RomGbaSpawnEffect07LinkedCb(u8 *ewram, u32 r4, u32 r5, u32 r7,
                                const struct RomGbaSpawnObj4Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj4) return 0u;
    obj = calls->spawnObj4(ctx, 7u, r4);
    if (obj != 0u && ew_ok(obj, 0x68u, 4u)) {
        if (ew_ok(r5, 0x17u, 1u)) {
            ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
        }
        ew_w32(ewram, obj + 0x4Cu, r5);
        ew_w32(ewram, obj + 0x64u, r7);
        if (ew_ok(r7, 4u, 4u)) {
            ew_w32(ewram, r7, obj);
        }
        ew_w8(ewram, obj, ew_r8(ewram, obj) | 4u);
        ew_w8(ewram, obj + 0x0Cu, 1u);
    }
    return obj;
}

/* RS 0x080E264A / BM 0x080E2656 (asm/code_08.s:38868)
 * Stores 8 at word [r0+8]. */
void RomGbaObjSetState8C(u8 *ewram, u32 objAddr) {
    if (!ewram || !ew_ok(objAddr, 0x0Cu, 4u)) return;
    ew_w32(ewram, objAddr + 8u, 8u);
}

/* RS 0x080E2D56 / BM 0x080E2D62 (asm/code_08.s:39866)
 * Clears flag bit 1 on obj; for each bit 0..5 that is 0 in skipMask, runs the
 * corresponding teardown step (bhs skips when shifted-out bit is 1). */
void RomGbaAttackObjTeardownCb(u8 *ewram, u32 objAddr, u32 skipMask,
                               const struct RomGbaAttackObjTeardownCalls *calls,
                               void *ctx) {
    u32 r4;
    if (!ewram || !calls || !ew_ok(objAddr, 0x5Cu, 4u)) return;
    r4 = ew_r32(ewram, objAddr + 0x54u);
    ew_w8(ewram, objAddr, ew_r8(ewram, objAddr) & ~2u);

    if ((skipMask & 1u) == 0u) {
        u32 p = ew_r32(ewram, objAddr + 0x50u);
        if (p != 0u && calls->clearByte0C) {
            calls->clearByte0C(ctx, p);
        }
    }
    if ((skipMask & 2u) == 0u && ew_ok(r4, 0x70u, 4u)) {
        u32 p = ew_r32(ewram, r4 + 0x6Cu);
        if (p != 0u && ew_ok(p, 1u, 1u)) {
            ew_w8(ewram, p, ew_r8(ewram, p) & ~2u);
        }
    }
    if ((skipMask & 4u) == 0u && ew_ok(r4, 0x74u, 4u)) {
        u32 p = ew_r32(ewram, r4 + 0x70u);
        if (p != 0u && ew_ok(p, 1u, 1u)) {
            ew_w8(ewram, p, ew_r8(ewram, p) & ~2u);
        }
    }
    if ((skipMask & 8u) == 0u) {
        u32 side = ew_r8(ewram, objAddr + 0x16u);
        u32 res = calls->checkSide7EFA ? calls->checkSide7EFA(ctx, side) : 0u;
        if (res != 1u && calls->setMoodFlag) {
            calls->setMoodFlag(ctx, 8u);
        }
    }
    if ((skipMask & 0x10u) == 0u) {
        u32 p58 = ew_r32(ewram, objAddr + 0x58u);
        if (ew_ok(p58, 0x5Cu, 4u)) {
            u32 p = ew_r32(ewram, p58 + 0x58u);
            if (p != 0u && calls->cleanupE22AC) {
                calls->cleanupE22AC(ctx, p);
            }
        }
    }
    if ((skipMask & 0x20u) == 0u) {
        u32 p58 = ew_r32(ewram, objAddr + 0x58u);
        if (ew_ok(p58, 0x64u, 4u)) {
            u32 p = ew_r32(ewram, p58 + 0x60u);
            if (p != 0u && calls->cleanupCD29C) {
                calls->cleanupCD29C(ctx, p);
            }
        }
    }
}

static u32 spawn_effect_panel_owner(u8 *ewram, u32 typeId, u32 col, u32 row,
                                    u32 param17, u32 r4, u32 r5, u32 r6, u32 r7,
                                    const struct RomGbaSpawnObj4Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj4) return 0u;
    obj = calls->spawnObj4(ctx, typeId, r4);
    if (obj != 0u && ew_ok(obj, 0x50u, 4u)) {
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w8(ewram, obj + 0x17u, param17);
        ew_w32(ewram, obj + 0x4Cu, r5);
        if (ew_ok(r5, 0x17u, 1u)) {
            ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
        }
        ew_w32(ewram, obj + 0x2Cu, r6);
        ew_w32(ewram, obj + 0x30u, r7);
    }
    return obj;
}

/* RS 0x080E407A / BM 0x080E4086 (asm/code_08.s:42703)
 * Spawns effect type 0x1D. Returns r0 = spawned object. */
u32 RomGbaSpawnEffect1DCb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4,
                          u32 r5, u32 r6, u32 r7,
                          const struct RomGbaSpawnObj4Calls *calls, void *ctx) {
    return spawn_effect_panel_owner(ewram, 0x1Du, col, row, param17, r4, r5, r6, r7, calls, ctx);
}

/* RS 0x080E4A9C / BM 0x080E4AA8 (asm/code_08.s:44019)
 * Spawns effect type 0x24, sets [obj+0x22] = r1. If (r0 & 0x80) != 0, clears
 * [obj+0x12..13], reads mask pair from 0x08012618 + ((r0 & 0x7F) << 3), calls
 * 0x08009FC4(obj, mask0, mask1, obj+0x60), and stores count at [obj+5].
 * Returns spawned object (r7 in asm; 0 on failure). */
u32 RomGbaBlastsSpawnCb(u8 *ewram, const u8 *rom, u32 romSize,
                        u32 r0, u32 r1, u32 r4,
                        const struct RomGbaBlastsSpawnCalls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj4) return 0u;
    obj = calls->spawnObj4(ctx, 0x24u, r4);
    if (obj != 0u && ew_ok(obj, 0x64u, 4u)) {
        ew_w16(ewram, obj + 0x22u, r1);
        if ((r0 & 0x80u) != 0u) {
            u32 idx8 = (r0 & 0x7Fu) << 3;
            u32 mask0 = rom_r32(rom, romSize, 0x08012618u + idx8);
            u32 mask1 = rom_r32(rom, romSize, 0x08012618u + idx8 + 4u);
            u32 count;
            ew_w16(ewram, obj + 0x12u, 0u);
            count = calls->buildPanelList
                  ? calls->buildPanelList(ctx, obj, mask0, mask1, obj + 0x60u)
                  : 0u;
            ew_w8(ewram, obj + 5u, count);
        }
    }
    return obj;
}

/* RS 0x080E621C / BM 0x080E6228 (asm/code_08.s:47403)
 * Spawns effect type 0x38 via 0x08003344(0x38, r4). Returns r7 = spawned object. */
u32 RomGbaSpawnEffect38Cb(u32 r4, const struct RomGbaSpawnObj4Calls *calls, void *ctx) {
    if (!calls || !calls->spawnObj4) return 0u;
    return calls->spawnObj4(ctx, 0x38u, r4);
}

/* RS 0x080E68F8 / BM 0x080E6904 (asm/code_08.s:48395)
 * Checks 0x080E69E8(side); if existing obj != 0 and priority < 1, returns 0.
 * Otherwise spawns type 0x41, sets side, clears flag bit 4, and calls 0x080E69C6(obj, side, 1).
 * Returns r0 = spawned object (or 0). */
u32 RomGbaWindSpawnCb(u8 *ewram, u32 r4, u32 r5,
                      const struct RomGbaWindSpawnCalls *calls, void *ctx) {
    u32 side, curObj = 0u, curPrio = 0u, obj;
    if (!ewram || !calls || !ew_ok(r5, 0x17u, 1u)) return 0u;
    side = ew_r8(ewram, r5 + 0x16u);
    if (calls->getWindSlot) {
        calls->getWindSlot(ctx, side, &curObj, &curPrio);
    }
    if (curObj != 0u && (s32)curPrio < 1) {
        return 0u;
    }
    if (!calls->spawnObj4) return 0u;
    obj = calls->spawnObj4(ctx, 0x41u, r4);
    if (obj != 0u && ew_ok(obj, 0x17u, 1u)) {
        u32 curSide = ew_r8(ewram, r5 + 0x16u);
        ew_w8(ewram, obj + 0x16u, curSide);
        ew_w8(ewram, obj, ew_r8(ewram, obj) & ~0x10u);
        if (calls->setWindSlot) {
            calls->setWindSlot(ctx, obj, curSide, 1u);
        }
    }
    return obj;
}

/* RS 0x080E69F8 / BM 0x080E6A04 (asm/code_08.s:48543)
 * For each of the 2 slots at [sl+0x18]+0x88 holding objAddr, clears word +0 and +8. */
void RomGbaBattleSlotsRelease(u8 *ewram, u32 slAddr, u32 objAddr) {
    u32 bstate, base, i;
    if (!ewram || !ew_ok(slAddr, 0x1Cu, 4u)) return;
    bstate = ew_r32(ewram, slAddr + 0x18u);
    base = bstate + 0x88u;
    if (!ew_ok(base, 0x10u, 4u)) return;
    for (i = 0u; i < 2u; i++) {
        u32 slot = base + i * 4u;
        if (ew_r32(ewram, slot) == objAddr) {
            ew_w32(ewram, slot, 0u);
            ew_w32(ewram, slot + 8u, 0u);
        }
    }
}

/* RS 0x080E6D18 / BM 0x080E6D24 (asm/code_08.s:48999)
 * Tests (halfword[[r5+0x58]] & mask) == mask. Returns 1 if Z==1 (all bits set), else 0. */
u32 RomGbaActorRecordMaskAll(const u8 *ewram, u32 mask, u32 r5) {
    u32 rec, val;
    if (!ewram || !ew_ok(r5, 0x5Cu, 4u)) return 0u;
    rec = ew_r32(ewram, r5 + 0x58u);
    if (!ew_ok(rec, 2u, 2u)) return 0u;
    val = ew_r16(ewram, rec);
    return ((val & mask) == mask) ? 1u : 0u;
}

/* RS 0x080E7100 / BM 0x080E710C (asm/code_08.s:49587)
 * Calls 0x080E70D6, then if non-null sets [obj+0x48] = r0, [obj+0x3C] = [r5+0x3C],
 * and [obj+0] |= 0x10. Returns r0 = spawned object. */
u32 RomGbaSpawnEffectWithOffsetCb(u8 *ewram, u32 r0, u32 r5,
                                  const struct RomGbaSpawnEffectWithOffsetCalls *calls,
                                  void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnEffect70D6) return 0u;
    obj = calls->spawnEffect70D6(ctx, r0, r5);
    if (obj != 0u && ew_ok(obj, 0x4Cu, 4u)) {
        ew_w32(ewram, obj + 0x48u, r0);
        if (ew_ok(r5, 0x40u, 4u)) {
            ew_w32(ewram, obj + 0x3Cu, ew_r32(ewram, r5 + 0x3Cu));
        }
        ew_w8(ewram, obj, ew_r8(ewram, obj) | 0x10u);
    }
    return obj;
}

/* RS 0x080E7BC8 / BM 0x080E7BD4 (asm/code_08.s:51121)
 * Calls 0x08009EAC(col, row, mask0, mask1) using side table 0x080E7BE0 (+0xC BM).
 * Returns r0 from 0x08009EAC. */
u32 RomGbaPanelTestBySideCb(const u8 *ewram, const u8 *rom, u32 romSize,
                            u32 col, u32 row, u32 r5, u8 isBlueMoon,
                            const struct RomGbaPanelTestBySideCalls *calls, void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 side, tabAddr, mask0, mask1;
    if (!ewram || !calls || !calls->panelTest || !ew_ok(r5, 0x17u, 1u)) return 0u;
    side = ew_r8(ewram, r5 + 0x16u);
    tabAddr = (0x080E7BE0u + bmOff) + (side << 3);
    mask0 = rom_r32(rom, romSize, tabAddr);
    mask1 = rom_r32(rom, romSize, tabAddr + 4u);
    return calls->panelTest(ctx, col, row, mask0, mask1);
}

/* RS 0x080E89BA / BM 0x080E89C6 (asm/code_08.s:53174)
 * Checks panel flags (0x08009A86) against table 0x080E89F8 (+0xC BM) at byte
 * offset r2; if non-zero, returns first of 4 battle actors at [sl+0x18]+0x44
 * whose [[actor+0x54]+8] == (col | (row << 8)), else 0. */
u32 RomGbaFindActorOnPanelRowCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 slAddr, u32 col, u32 row, u32 maskOff,
                                u8 isBlueMoon,
                                const struct RomGbaFindActorOnPanelRowCalls *calls,
                                void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 packed = ((row << 8) + col) & 0xFFFFu;
    u32 flags, mask, bstate, listBase, i;

    if (!ewram || !calls || !calls->getPanelFlags) return 0u;
    flags = calls->getPanelFlags(ctx, col, row);
    mask = rom_r32(rom, romSize, (0x080E89F8u + bmOff) + maskOff);
    if ((flags & mask) == 0u) return 0u;
    if (!ew_ok(slAddr, 0x1Cu, 4u)) return 0u;
    bstate = ew_r32(ewram, slAddr + 0x18u);
    listBase = bstate + 0x44u;
    if (!ew_ok(listBase, 0x10u, 4u)) return 0u;
    for (i = 0u; i < 4u; i++) {
        u32 actor = ew_r32(ewram, listBase + i * 4u);
        if (actor != 0u && ew_ok(actor, 0x58u, 4u)) {
            u32 rec = ew_r32(ewram, actor + 0x54u);
            if (rec != 0u && ew_ok(rec, 0x0Au, 2u)) {
                if (ew_r16(ewram, rec + 8u) == packed) {
                    return actor;
                }
            }
        }
    }
    return 0u;
}

/* RS 0x080E936A / BM 0x080E9376 (asm/code_08.s:54592)
 * Tries columns 1..6 (or 6..1 when side != 0) with 0x08009EAC and mask pair
 * from 0x080E93A4 (+0xC BM) at maskIdx << 3. Returns first passing col, else 0. */
u32 RomGbaFirstPassingColumnCb(const u8 *rom, u32 romSize,
                               u32 side, u32 row, u32 maskIdx, u8 isBlueMoon,
                               const struct RomGbaPanelTestBySideCalls *calls,
                               void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 tabAddr = (0x080E93A4u + bmOff) + (maskIdx << 3);
    u32 mask0, mask1, c;
    if (!calls || !calls->panelTest) return 0u;
    mask0 = rom_r32(rom, romSize, tabAddr);
    mask1 = rom_r32(rom, romSize, tabAddr + 4u);
    for (c = 1u; c <= 6u; c++) {
        u32 col = (side != 0u) ? (7u - c) : c;
        if (calls->panelTest(ctx, col, row, mask0, mask1) != 0u) {
            return col;
        }
    }
    return 0u;
}

/* RS 0x080EA3D6 / BM 0x080EA3E2 (asm/code_08.s:57046)
 * Spawns effect type 0x74 with same stores as 0x080E407A. Returns r0 = spawned object. */
u32 RomGbaSpawnEffect74Cb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4,
                          u32 r5, u32 r6, u32 r7,
                          const struct RomGbaSpawnObj4Calls *calls, void *ctx) {
    return spawn_effect_panel_owner(ewram, 0x74u, col, row, param17, r4, r5, r6, r7, calls, ctx);
}

/* RS 0x080EF5DA / BM 0x080EF5E6 (asm/code_08.s:67953)
 * Calls 0x08022D8A([r5+0x16]) and returns byte [rec+0x11]. */
u32 RomGbaSideRecordByte11Cb(const u8 *ewram, u32 r5,
                             const struct RomGbaSideRecordByte11Calls *calls,
                             void *ctx) {
    u32 rec;
    if (!ewram || !calls || !calls->getSideRecord || !ew_ok(r5, 0x17u, 1u)) return 0u;
    rec = calls->getSideRecord(ctx, ew_r8(ewram, r5 + 0x16u));
    if (!ew_ok(rec, 0x12u, 1u)) return 0u;
    return ew_r8(ewram, rec + 0x11u);
}

/* RS 0x080EF5EA / BM 0x080EF5F6 (asm/code_08.s:67964)
 * Checks 0x0800AD2A; if movable and targetCol != [r5+0x12], steps 1 col toward
 * targetCol, calls 0x0800C3FC then 0x08009EAC; returns nextCol if passing, else 0. */
u32 RomGbaStepTowardColumnCb(const u8 *ewram, u32 targetCol, u32 r5,
                             const struct RomGbaStepTowardColumnCalls *calls,
                             void *ctx) {
    u32 curCol, nextCol, row, m2 = 0u, m3 = 0u;
    s32 step;
    if (!ewram || !calls || !calls->canMove || !ew_ok(r5, 0x14u, 1u)) return 0u;
    if (calls->canMove(ctx, r5) == 0u) return 0u;
    curCol = ew_r8(ewram, r5 + 0x12u);
    if (targetCol == curCol) return 0u;
    step = ((s32)targetCol > (s32)curCol) ? 1 : -1;
    nextCol = (u32)((s32)curCol + step);
    row = ew_r8(ewram, r5 + 0x13u);
    if (calls->getPanelMasks) {
        calls->getPanelMasks(ctx, nextCol, row, &m2, &m3);
    }
    if (!calls->panelTest || calls->panelTest(ctx, nextCol, row, m2, m3) == 0u) {
        return 0u;
    }
    return nextCol;
}

/* RS 0x080F1262 / BM 0x080F126E (asm/code_09.s:2550)
 * Compares [r7+0x1C] or [r7+0x1D] against (r1 | (r0 << 4)).
 * Returns 1 if matched (Z==1 in asm), else 0. */
u32 RomGbaNaviIdMatchByte1C(const u8 *ewram, u32 r0, u32 r1, u32 r7) {
    u32 target;
    if (!ewram || !ew_ok(r7, 0x1Eu, 1u)) return 0u;
    target = (r1 | (r0 << 4)) & 0xFFFFFFFFu;
    if (ew_r8(ewram, r7 + 0x1Cu) == target) return 1u;
    if (ew_r8(ewram, r7 + 0x1Du) == target) return 1u;
    return 0u;
}

/* RS 0x080F17E4 / BM 0x080F17F0 (asm/code_09.s:3326)
 * Fetches stat 0x25 via 0x0800D7CA, computes (stat * tab1[r0]) | (tab2[r0] << 16)
 * using 0x080F1804/0x080F180C (+0xC BM), stores at [r7+8]. Returns r0 = result. */
u32 RomGbaNaviScaledDamageACb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 r0, u32 r5, u32 r7, u8 isBlueMoon,
                              const struct RomGbaNaviScaledDamageACalls *calls,
                              void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 stat, mulVal, hiVal, res;
    if (!ewram || !calls || !calls->getNaviByte) return 0u;
    stat = calls->getNaviByte(ctx, r0, 0x25u, r5);
    mulVal = rom_r8(rom, romSize, (0x080F1804u + bmOff) + r0);
    hiVal = rom_r8(rom, romSize, (0x080F180Cu + bmOff) + r0);
    res = (stat * mulVal) | (hiVal << 16);
    if (ew_ok(r7, 0x0Cu, 4u)) {
        ew_w32(ewram, r7 + 8u, res);
    }
    return res;
}
