/*
 * cprep105: Attack-object spawns, part 1 (asm/code_08.s).
 * ROM-traced EWRAM + callback implementations for 26 functions (25 C bodies;
 * 0x080D4660 and 0x080D48E2 are identical and share RomGbaSetByte10ByPhase).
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

static u32 rom_r16(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom_ok(rom, romSize, addr, 2u)) return 0u;
    {
        u32 o = addr - ROM_BASE;
        return (u32)rom[o] | ((u32)rom[o + 1u] << 8);
    }
}

static u32 rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom_ok(rom, romSize, addr, 4u)) return 0u;
    {
        u32 o = addr - ROM_BASE;
        return (u32)rom[o] | ((u32)rom[o + 1u] << 8)
             | ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
    }
}

/* RS 0x080D3130 / BM 0x080D313C (asm/code_08.s:6323)
 * Spawns attack object type 0x31 via 0x080032F0(0x31, r4).
 * Leaves r0 = new object address (or 0 on spawn failure). */
u32 RomGbaSpawnObj31Cb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4,
                       u32 r5, u32 r6,
                       const struct RomGbaSpawnObj31Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj3) return 0u;
    obj = calls->spawnObj3(ctx, 0x31u, r4);
    if (obj != 0u && ew_ok(obj, 0x30u, 4u)) {
        ew_w8(ewram, obj + 0x17u, param17);
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w16(ewram, obj + 0x20u, ew_r16(ewram, obj + 6u));
        ew_w32(ewram, obj + 0x2Cu, r6);
        if (ew_ok(r5, 0x17u, 1u)) {
            ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
        }
    }
    return obj;
}

/* RS 0x080D3B6C / BM 0x080D3B78 (asm/code_08.s:7679)
 * Tests panel (col, row) with 0x08009EAC(col, row, 0x10, 0). If passing,
 * converts panel to world coords (0x0800AB3E), spawns effect (0x080D3EDC) and
 * shockwave shot (0x080CD7E2) from RS/BM ROM tables indexed by [r5+4].
 * Returns r0 = 1 if panel test passed, else 0. */
u32 RomGbaShockwaveSpawnAtCb(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 col, u32 row, u32 r5, u8 isBlueMoon,
                             const struct RomGbaShockwaveSpawnAtCalls *calls, void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 wx = 0u, wy = 0u;
    u32 idx, fxId, fxObj, shotObj;
    u32 r4Val, r6Val, r7Val, r2Val, r3Val;

    if (!ewram || !calls || !calls->panelTest) return 0u;
    if (calls->panelTest(ctx, col, row, 0x10u, 0u) == 0u) {
        return 0u;
    }
    if (calls->panelToWorld) {
        calls->panelToWorld(ctx, col, row, &wx, &wy);
    }
    idx = ew_ok(r5, 5u, 1u) ? ew_r8(ewram, r5 + 4u) : 0u;
    fxId = 0x100u + rom_r8(rom, romSize, (0x080D3BF8u + bmOff) + idx);
    fxObj = calls->spawnEffectClearBit4
          ? calls->spawnEffectClearBit4(ctx, wx, wy, 0u, fxId)
          : 0u;
    if (fxObj != 0u && ew_ok(fxObj, 0x22u, 2u)) {
        u32 idx2 = ew_ok(r5, 5u, 1u) ? ew_r8(ewram, r5 + 4u) : 0u;
        if (idx2 != 1u && idx2 != 2u) {
            ew_w16(ewram, fxObj + 0x20u, 0x28u);
        }
    }
    idx = ew_ok(r5, 5u, 1u) ? ew_r8(ewram, r5 + 4u) : 0u;
    r4Val = rom_r32(rom, romSize, (0x080D3BE4u + bmOff) + (idx << 2));
    r6Val = ew_ok(r5, 0x30u, 4u) ? ew_r32(ewram, r5 + 0x2Cu) : 0u;
    r7Val = rom_r16(rom, romSize, (0x080D3C00u + bmOff) + (idx << 1));
    r2Val = rom_r8(rom, romSize, (0x080D3C0Cu + bmOff) + idx);
    r3Val = ew_ok(r5, 0x40u, 4u) ? ew_r32(ewram, r5 + 0x3Cu) : 0u;
    shotObj = calls->spawnShot
            ? calls->spawnShot(ctx, col, row, r2Val, r3Val, r4Val, r6Val, r7Val)
            : 0u;
    if (shotObj != 0u && ew_ok(shotObj, 0x22u, 2u)) {
        ew_w16(ewram, shotObj + 0x20u, 0x28u);
    }
    return 1u;
}

/* RS 0x080D3CCA / BM 0x080D3CD6 (asm/code_08.s:7867)
 * Converts (col, row) via 0x0800AB3E, spawns effect 0x13B via 0x080D3EDC,
 * and sets [obj+0x20] = 0x23 if non-null. Returns r0 = spawned object. */
u32 RomGbaShockwaveSpawnEffect3BCb(u8 *ewram, u32 col, u32 row,
                                   const struct RomGbaShockwaveSpawnEffectCalls *calls,
                                   void *ctx) {
    u32 wx = 0u, wy = 0u, obj;
    if (!ewram || !calls) return 0u;
    if (calls->panelToWorld) {
        calls->panelToWorld(ctx, col, row, &wx, &wy);
    }
    obj = calls->spawnEffectClearBit4
        ? calls->spawnEffectClearBit4(ctx, wx, wy, 0u, 0x13Bu)
        : 0u;
    if (obj != 0u && ew_ok(obj, 0x22u, 2u)) {
        ew_w16(ewram, obj + 0x20u, 0x23u);
    }
    return obj;
}

/* RS 0x080D3D48 / BM 0x080D3D54 (asm/code_08.s:7937)
 * Converts (col, row) via 0x0800AB3E and spawns effect 0x13D via 0x080D3EDC.
 * Returns r0 = spawned object. */
u32 RomGbaShockwaveSpawnEffect3DCb(u32 col, u32 row,
                                   const struct RomGbaShockwaveSpawnEffectCalls *calls,
                                   void *ctx) {
    u32 wx = 0u, wy = 0u;
    if (!calls) return 0u;
    if (calls->panelToWorld) {
        calls->panelToWorld(ctx, col, row, &wx, &wy);
    }
    return calls->spawnEffectClearBit4
         ? calls->spawnEffectClearBit4(ctx, wx, wy, 0u, 0x13Du)
         : 0u;
}

/* RS 0x080D3DB6 / BM 0x080D3DC2 (asm/code_08.s:7996)
 * Unless [r5+4] == 2, spawns dust effect from ROM table 0x080D3DEC (+0xC BM).
 * Then calls 0x08009DC4(col, row, panelType) from table 0x080D3DF4 (+0xC BM). */
void RomGbaPanelBreakWithDustCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 col, u32 row, u32 r5, u8 isBlueMoon,
                                const struct RomGbaPanelBreakWithDustCalls *calls,
                                void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 idx;
    if (!ewram || !calls) return;
    idx = ew_ok(r5, 5u, 1u) ? ew_r8(ewram, r5 + 4u) : 0u;
    if (idx != 2u) {
        u32 wx = 0u, wy = 0u;
        u32 fxId = 0x100u + rom_r8(rom, romSize, (0x080D3DECu + bmOff) + idx);
        if (calls->panelToWorld) {
            calls->panelToWorld(ctx, col, row, &wx, &wy);
        }
        if (calls->spawnEffectClearBit4) {
            calls->spawnEffectClearBit4(ctx, wx, wy, 0u, fxId);
        }
    }
    idx = ew_ok(r5, 5u, 1u) ? ew_r8(ewram, r5 + 4u) : 0u;
    if (calls->setPanelType) {
        u32 panelType = rom_r8(rom, romSize, (0x080D3DF4u + bmOff) + idx);
        calls->setPanelType(ctx, col, row, panelType);
    }
}

/* RS 0x080D3DF8 / BM 0x080D3E04 (asm/code_08.s:8033)
 * At timer [r5+0x20] == 0xF (and [r5+0x60] != 0) breaks actor's own panel.
 * At timer == 1 breaks ahead panel and its top/bottom neighbours for non-zero
 * [r5+0x64], [r5+0x68], [r5+0x6C]. */
void RomGbaShockwavePanelsStepCb(const u8 *ewram, u32 r5,
                                 const struct RomGbaShockwavePanelsStepCalls *calls,
                                 void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 0x70u, 4u)) return;
    if (ew_r16(ewram, r5 + 0x20u) == 0x0Fu && ew_r32(ewram, r5 + 0x60u) != 0u) {
        if (calls->panelBreakWithDust) {
            calls->panelBreakWithDust(ctx, ew_r8(ewram, r5 + 0x12u), ew_r8(ewram, r5 + 0x13u), r5);
        }
    }
    if (ew_r16(ewram, r5 + 0x20u) == 1u) {
        u32 dir = calls->getFacingDir ? calls->getFacingDir(ctx, r5) : 0u;
        u32 col = (dir + ew_r8(ewram, r5 + 0x12u)) & 0xFFFFFFFFu;
        u32 row = ew_r8(ewram, r5 + 0x13u);
        if (ew_r32(ewram, r5 + 0x64u) != 0u && calls->panelBreakWithDust) {
            calls->panelBreakWithDust(ctx, col, row, r5);
        }
        if (ew_r32(ewram, r5 + 0x68u) != 0u && calls->panelBreakWithDust) {
            calls->panelBreakWithDust(ctx, col, (row - 1u) & 0xFFFFFFFFu, r5);
        }
        if (ew_r32(ewram, r5 + 0x6Cu) != 0u && calls->panelBreakWithDust) {
            calls->panelBreakWithDust(ctx, col, (row + 1u) & 0xFFFFFFFFu, r5);
        }
    }
}

/* RS 0x080D3EDC / BM 0x080D3EE8 (asm/code_08.s:8171)
 * Calls 0x080E18EE(r1, r2, r3, r4), clears flag bit 4 of [r0+0] if non-null.
 * Returns r0 = spawned effect object. */
u32 RomGbaSpawnEffectClearBit4Cb(u8 *ewram, u32 wx, u32 wy, u32 wz, u32 fxId,
                                 const struct RomGbaSpawnEffectClearBit4Calls *calls,
                                 void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnEffect) return 0u;
    obj = calls->spawnEffect(ctx, wx, wy, wz, fxId);
    if (obj != 0u && ew_ok(obj, 1u, 1u)) {
        ew_w8(ewram, obj, ew_r8(ewram, obj) & ~0x10u);
    }
    return obj;
}

/* RS 0x080D4002 / BM 0x080D400E (asm/code_08.s:8334)
 * Calls 0x080DCD3A(r0, r1, r2, 0x00100000, 0x04050101, [r5+0x2C], 3).
 * If non-null: [obj+0x20] = timer (r3), [obj+0x17] = 1, copies [r5+0]&0x10.
 * Returns r0 = spawned object. */
u32 RomGbaShockShotSpawnCb(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 timer, u32 r5,
                           const struct RomGbaShockShotSpawnCalls *calls, void *ctx) {
    u32 obj, r6Val;
    if (!ewram || !calls || !calls->spawnShot) return 0u;
    r6Val = ew_ok(r5, 0x30u, 4u) ? ew_r32(ewram, r5 + 0x2Cu) : 0u;
    obj = calls->spawnShot(ctx, r0, r1, r2, 0x00100000u, 0x04050101u, r6Val, 3u);
    if (obj != 0u && ew_ok(obj, 0x22u, 2u)) {
        ew_w16(ewram, obj + 0x20u, timer);
        ew_w8(ewram, obj + 0x17u, 1u);
        if (ew_ok(r5, 1u, 1u)) {
            u32 f = ew_r8(ewram, obj) | (ew_r8(ewram, r5) & 0x10u);
            ew_w8(ewram, obj, f);
        }
    }
    return obj;
}

/* RS 0x080D4660 / BM 0x080D466C (asm/code_08.s:9204)
 * RS 0x080D48E2 / BM 0x080D48EE (asm/code_08.s:9561) - identical code
 * [r5+0x10] = (u8)(r0 + 3 * [r5+5]). Returns r0 = r0 + 3 * [r5+5]. */
u32 RomGbaSetByte10ByPhase(u8 *ewram, u32 r0, u32 r5) {
    u32 res;
    if (!ewram || !ew_ok(r5, 0x11u, 1u)) return 0u;
    res = r0 + 3u * ew_r8(ewram, r5 + 5u);
    ew_w8(ewram, r5 + 0x10u, res);
    return res;
}

/* RS 0x080D468A / BM 0x080D4696 (asm/code_08.s:9234)
 * Leaves r0 = 0, r1 = sign-extended 2-bit low nibble of [r5+0x13].
 * Returns r1 as s32. */
s32 RomGbaPanelRowSigned2Bit(const u8 *ewram, u32 r5) {
    u32 v;
    if (!ewram || !ew_ok(r5, 0x14u, 1u)) return 0;
    v = ew_r8(ewram, r5 + 0x13u) << 30;
    return (s32)v >> 30;
}

/* RS 0x080D4EC4 / BM 0x080D4ED0 (asm/code_08.s:10314)
 * Reads side mask pair at 0x080D4F10 (+0xC BM), calls 0x0800A10E(r1, mask0, mask1, buf),
 * and calls 0x080D4E9C(col, row, r2, r3, r4, r5, 0) on each panel last-first. */
void RomGbaSpawnOnEachListedPanelCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 r1, u32 r2, u32 r3, u32 r4, u32 r5,
                                    u8 isBlueMoon,
                                    const struct RomGbaSpawnOnEachListedPanelCalls *calls,
                                    void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u8 panelBuf[16];
    u32 side, tabAddr, mask0, mask1, count;
    s32 i;

    if (!ewram || !calls || !calls->listPanels) return;
    side = ew_ok(r5, 0x17u, 1u) ? ew_r8(ewram, r5 + 0x16u) : 0u;
    tabAddr = (0x080D4F10u + bmOff) + (side << 3);
    mask0 = rom_r32(rom, romSize, tabAddr);
    mask1 = rom_r32(rom, romSize, tabAddr + 4u);
    count = calls->listPanels(ctx, r1, mask0, mask1, panelBuf);
    if (count == 0u) return;
    if (count > 16u) count = 16u;
    for (i = (s32)count - 1; i >= 0; i--) {
        u32 b = panelBuf[i];
        u32 row = b >> 4;
        u32 col = b & 7u;
        if (calls->spawnOnPanel) {
            calls->spawnOnPanel(ctx, col, row, r2, r3, r4, r5, 0u);
        }
    }
}

/* RS 0x080D68AC / BM 0x080D68B8 (asm/code_08.s:13742)
 * Spawns attack object type 0x49 via 0x080032F0(0x49, r4).
 * Stores col, row, side (orig r2), [obj+0x2C]=r6, [obj+0x64]=r7, [r7]=1.
 * Returns r0 = spawned object. */
u32 RomGbaGustSpawnCb(u8 *ewram, u32 col, u32 row, u32 side, u32 r4,
                      u32 r6, u32 r7,
                      const struct RomGbaGustSpawnCalls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj3) return 0u;
    obj = calls->spawnObj3(ctx, 0x49u, r4);
    if (obj != 0u && ew_ok(obj, 0x68u, 4u)) {
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w8(ewram, obj + 0x16u, side);
        ew_w32(ewram, obj + 0x2Cu, r6);
        ew_w32(ewram, obj + 0x64u, r7);
        if (ew_ok(r7, 4u, 4u)) {
            ew_w32(ewram, r7, 1u);
        }
    }
    return obj;
}

static u32 spawn_obj_panel_param17_side(u8 *ewram, u32 typeId, u32 col, u32 row,
                                        u32 param17, u32 r4, u32 r5, u32 r6,
                                        u32 (*spawnObj3)(void *ctx, u32 type, u32 r4),
                                        void *ctx) {
    u32 obj;
    if (!ewram || !spawnObj3) return 0u;
    obj = spawnObj3(ctx, typeId, r4);
    if (obj != 0u && ew_ok(obj, 0x30u, 4u)) {
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w8(ewram, obj + 0x17u, param17);
        ew_w32(ewram, obj + 0x2Cu, r6);
        if (ew_ok(r5, 0x17u, 1u)) {
            ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
        }
    }
    return obj;
}

/* RS 0x080D7522 / BM 0x080D752E (asm/code_08.s:15401)
 * Spawns attack object type 0x4F. Returns r0 = spawned object. */
u32 RomGbaSpawnObj4FCb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4,
                       u32 r5, u32 r6,
                       const struct RomGbaSpawnObj31Calls *calls, void *ctx) {
    if (!calls) return 0u;
    return spawn_obj_panel_param17_side(ewram, 0x4Fu, col, row, param17, r4, r5, r6,
                                        calls->spawnObj3, ctx);
}

/* RS 0x080D77F2 / BM 0x080D77FE (asm/code_08.s:15799)
 * Tests column r0 across rows 3, 2, 1 via 0x08009EAC(col, row, r2, r3).
 * Returns r0 = 1 if any passes, else 0. */
u32 RomGbaPanelAnyOfThreeTestsCb(u32 col, u32 r2, u32 r3,
                                 const struct RomGbaPanelAnyOfThreeTestsCalls *calls,
                                 void *ctx) {
    u32 row;
    if (!calls || !calls->panelTest) return 0u;
    for (row = 3u; row != 0u; row--) {
        if (calls->panelTest(ctx, col, row, r2, r3) != 0u) {
            return 1u;
        }
    }
    return 0u;
}

/* RS 0x080D877C / BM 0x080D8788 (asm/code_08.s:17874)
 * Spawns attack object type 0x56. Returns r0 = spawned object. */
u32 RomGbaSpawnObj56Cb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4,
                       u32 r5, u32 r6,
                       const struct RomGbaSpawnObj31Calls *calls, void *ctx) {
    if (!calls) return 0u;
    return spawn_obj_panel_param17_side(ewram, 0x56u, col, row, param17, r4, r5, r6,
                                        calls->spawnObj3, ctx);
}

/* RS 0x080D899E / BM 0x080D89AA (asm/code_08.s:18155)
 * Spawns attack object type 0x58, also storing owner r5 at [obj+0x4C].
 * Returns r0 = spawned object. */
u32 RomGbaSpawnObj58Cb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4,
                       u32 r5, u32 r6,
                       const struct RomGbaSpawnObj31Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj3) return 0u;
    obj = calls->spawnObj3(ctx, 0x58u, r4);
    if (obj != 0u && ew_ok(obj, 0x50u, 4u)) {
        ew_w8(ewram, obj + 0x17u, param17);
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w32(ewram, obj + 0x2Cu, r6);
        if (ew_ok(r5, 0x17u, 1u)) {
            ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
        }
        ew_w32(ewram, obj + 0x4Cu, r5);
    }
    return obj;
}

/* RS 0x080D8B9E / BM 0x080D8BAA (asm/code_08.s:18404)
 * Spawns attack object type 0x59, sets panel/side/r6/flag bit 4, then calls
 * 0x0800B230(obj, side, [obj+5]). Returns spawned object (0 on failure). */
u32 RomGbaSpawnObj59Cb(u8 *ewram, u32 col, u32 row, u32 side, u32 r4, u32 r6,
                       const struct RomGbaSpawnObj59Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj3) return 0u;
    obj = calls->spawnObj3(ctx, 0x59u, r4);
    if (obj != 0u && ew_ok(obj, 0x30u, 4u)) {
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w8(ewram, obj + 0x16u, side);
        ew_w32(ewram, obj + 0x2Cu, r6);
        ew_w8(ewram, obj, ew_r8(ewram, obj) | 0x10u);
        if (calls->obstacleAdd) {
            calls->obstacleAdd(ctx, obj, side, ew_r8(ewram, obj + 5u));
        }
    }
    return obj;
}

/* RS 0x080D926A / BM 0x080D9276 (asm/code_08.s:19328)
 * If [r5+6] == 0 calls 0x080CD7E2(..., r4=0x04050001, r7=1),
 * else calls 0x080CD81E(..., r4=0x04050001, r7=3). Returns r0 from callee. */
u32 RomGbaSpawnShotByByte6Cb(const u8 *ewram, u32 col, u32 row, u32 r5,
                             const struct RomGbaSpawnShotByByte6Calls *calls,
                             void *ctx) {
    u32 r6Val, r2Val, r3Val, b6;
    if (!ewram || !calls || !ew_ok(r5, 0x40u, 4u)) return 0u;
    r6Val = ew_r32(ewram, r5 + 0x2Cu);
    r2Val = ew_r8(ewram, r5 + 0x17u);
    r3Val = ew_r32(ewram, r5 + 0x3Cu);
    b6 = ew_r8(ewram, r5 + 6u);
    if (b6 == 0u) {
        return calls->spawnShot
             ? calls->spawnShot(ctx, col, row, r2Val, r3Val, 0x04050001u, r6Val, 1u)
             : 0u;
    }
    return calls->spawnShotFrozen
         ? calls->spawnShotFrozen(ctx, col, row, r2Val, r3Val, 0x04050001u, r6Val, 3u)
         : 0u;
}

/* RS 0x080D97F8 / BM 0x080D9804 (asm/code_08.s:20072)
 * Adds delta (negated when [r5+0x16] == 0) to halfword [r5+0x36].
 * Returns r0 = effective (possibly negated) delta. */
u32 RomGbaNudgeX(u8 *ewram, u32 delta, u32 r5) {
    u32 x;
    if (!ewram || !ew_ok(r5, 0x38u, 2u)) return 0u;
    if (ew_r8(ewram, r5 + 0x16u) == 0u) {
        delta = (u32)(-(s32)delta);
    }
    x = (ew_r16(ewram, r5 + 0x36u) + delta) & 0xFFFFu;
    ew_w16(ewram, r5 + 0x36u, x);
    return delta;
}

/* RS 0x080D9C40 / BM 0x080D9C4C (asm/code_08.s:20659)
 * Calls 0x080CD7E2(col, row, [r5+0x17], [r5+0x3C], 0x21050001, [r5+0x2C], 3).
 * Returns r0 from callee. */
u32 RomGbaSpawnShot21Cb(const u8 *ewram, u32 col, u32 row, u32 r5,
                        const struct RomGbaSpawnShot21Calls *calls, void *ctx) {
    u32 r6Val, r2Val, r3Val;
    if (!ewram || !calls || !calls->spawnShot || !ew_ok(r5, 0x40u, 4u)) return 0u;
    r6Val = ew_r32(ewram, r5 + 0x2Cu);
    r2Val = ew_r8(ewram, r5 + 0x17u);
    r3Val = ew_r32(ewram, r5 + 0x3Cu);
    return calls->spawnShot(ctx, col, row, r2Val, r3Val, 0x21050001u, r6Val, 3u);
}

/* RS 0x080DBA60 / BM 0x080DBA6C (asm/code_08.s:24622)
 * Calls 0x08009A86([r5+0x12], [r5+0x13]); if (flags & 0x10) == 0 sets
 * [r5+9] = 0xC and halfword [r5+0xA] = 0. */
void RomGbaPanelCheckHoleStateCb(u8 *ewram, u32 r5,
                                 const struct RomGbaPanelCheckHoleStateCalls *calls,
                                 void *ctx) {
    u32 flags;
    if (!ewram || !calls || !calls->getPanelFlags || !ew_ok(r5, 0x14u, 2u)) return;
    flags = calls->getPanelFlags(ctx, ew_r8(ewram, r5 + 0x12u), ew_r8(ewram, r5 + 0x13u));
    if ((flags & 0x10u) == 0u) {
        ew_w8(ewram, r5 + 9u, 0x0Cu);
        ew_w16(ewram, r5 + 0x0Au, 0u);
    }
}

/* RS 0x080DBB84 / BM 0x080DBB90 (asm/code_08.s:24768)
 * When [r5+0x64] == 2, increments [r5+0x68]; at >= 6 calls 0x080E5020 at
 * ([r5+0x34], [r5+0x38], [r5+0x3C]) with packed r4, r6=0xA94A, r7=0xC and resets to 0. */
void RomGbaObjTrailEvery6Cb(u8 *ewram, u32 r5,
                            const struct RomGbaObjTrailEvery6Calls *calls,
                            void *ctx) {
    u32 cnt;
    if (!ewram || !calls || !ew_ok(r5, 0x6Cu, 4u)) return;
    if (ew_r32(ewram, r5 + 0x64u) != 2u) return;
    cnt = ew_r32(ewram, r5 + 0x68u) + 1u;
    if ((s32)cnt >= 6) {
        u32 packed = (ew_r8(ewram, r5 + 0x16u) << 24)
                   | (ew_r8(ewram, r5 + 0x10u) << 16)
                   | (0x19u << 8)
                   | 8u;
        if (calls->spawnTrail) {
            calls->spawnTrail(ctx,
                              ew_r32(ewram, r5 + 0x34u),
                              ew_r32(ewram, r5 + 0x38u),
                              ew_r32(ewram, r5 + 0x3Cu),
                              packed, 0x0000A94Au, 0x0000000Cu);
        }
        cnt = 0u;
    }
    ew_w32(ewram, r5 + 0x68u, cnt);
}

/* RS 0x080DBD72 / BM 0x080DBD7E (asm/code_08.s:25040)
 * Spawns attack object type 0x75 via 0x080032F0(0x75, r4).
 * Sets velX/velY, +0x17, +0x2C, side from r5, +0x60 = r7, +0x4C = r5.
 * Returns r0 = spawned object. */
u32 RomGbaBoltSpawnCb(u8 *ewram, u32 velX, u32 velY, u32 param17, u32 r4,
                      u32 r5, u32 r6, u32 r7,
                      const struct RomGbaSpawnObj31Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj3) return 0u;
    obj = calls->spawnObj3(ctx, 0x75u, r4);
    if (obj != 0u && ew_ok(obj, 0x64u, 4u)) {
        ew_w32(ewram, obj + 0x40u, velX);
        ew_w32(ewram, obj + 0x44u, velY);
        ew_w8(ewram, obj + 0x17u, param17);
        ew_w32(ewram, obj + 0x2Cu, r6);
        if (ew_ok(r5, 0x17u, 1u)) {
            ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
        }
        ew_w32(ewram, obj + 0x60u, r7);
        ew_w32(ewram, obj + 0x4Cu, r5);
    }
    return obj;
}

/* RS 0x080DC006 / BM 0x080DC012 (asm/code_08.s:25386)
 * Spawns attack object type 0x76 via 0x080032F0(0x76, r4).
 * Sets panel, +0x17, side (orig r3), +0x2C, flags |= 0x14, +0x60 = r7,
 * byte [r7] = 1 if r7 != 0, and calls 0x0800B230(obj, side, 1) if [obj+4] == 1.
 * Returns spawned object (0 on failure). */
u32 RomGbaSpawnObj76Cb(u8 *ewram, u32 col, u32 row, u32 param17, u32 side,
                       u32 r4, u32 r6, u32 r7,
                       const struct RomGbaSpawnObj59Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj3) return 0u;
    obj = calls->spawnObj3(ctx, 0x76u, r4);
    if (obj != 0u && ew_ok(obj, 0x64u, 4u)) {
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w8(ewram, obj + 0x17u, param17);
        ew_w8(ewram, obj + 0x16u, side);
        ew_w32(ewram, obj + 0x2Cu, r6);
        ew_w8(ewram, obj, ew_r8(ewram, obj) | 0x14u);
        ew_w32(ewram, obj + 0x60u, r7);
        if (r7 != 0u && ew_ok(r7, 1u, 1u)) {
            ew_w8(ewram, r7, 1u);
        }
        if (ew_r8(ewram, obj + 4u) == 1u && calls->obstacleAdd) {
            calls->obstacleAdd(ctx, obj, ew_r8(ewram, obj + 0x16u), 1u);
        }
    }
    return obj;
}

/* RS 0x080DCC2A / BM 0x080DCC36 (asm/code_08.s:26970)
 * Spawns attack object type 0x7B via 0x080032F0(0x7B, r4).
 * Sets panel, +0x17, +0x2C, side from r5, +0x4C = r7, byte [r7] = 1,
 * flags |= 0x10. Returns r0 = spawned object. */
u32 RomGbaPanelShotSpawnCb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4,
                           u32 r5, u32 r6, u32 r7,
                           const struct RomGbaSpawnObj31Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnObj3) return 0u;
    obj = calls->spawnObj3(ctx, 0x7Bu, r4);
    if (obj != 0u && ew_ok(obj, 0x50u, 4u)) {
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w8(ewram, obj + 0x17u, param17);
        ew_w32(ewram, obj + 0x2Cu, r6);
        if (ew_ok(r5, 0x17u, 1u)) {
            ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
        }
        ew_w32(ewram, obj + 0x4Cu, r7);
        if (ew_ok(r7, 1u, 1u)) {
            ew_w8(ewram, r7, 1u);
        }
        ew_w8(ewram, obj, ew_r8(ewram, obj) | 0x10u);
    }
    return obj;
}
