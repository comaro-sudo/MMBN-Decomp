#include "core_ewram_rom.h"

/*
 * core_sprite_loader_rom.c
 *
 * ROM-traced Sprite Cache loaders from MMBN4 (RS/BM) code_00.s:
 *   - 0x08002A4A (SpriteCache_LoadList):      RomGbaSpriteCacheLoadList
 *   - 0x08002AEC (BN4_SPRITE_PRELOAD):        RomGbaSpriteCachePreload
 *   - 0x08002BA6 (SpriteCache_LoadEnemyTemp): RomGbaSpriteCacheLoadEnemyTemp
 *
 * Operates on EWRAM (`0x0200F720` cache header) + ROM image (`0x08000000..`),
 * delegating SWI_LZ77UnCompWram (`0x08111894`) and BN4_ENEMY_RECORD (`0x08011878`)
 * to caller-supplied callbacks so each loader can be hooked independently.
 */

#define ROM_BASE 0x08000000u
#define SPRITE_CACHE_ADDR 0x0200F720u

static int rom_ok(u32 addr, u32 len, u32 romSize) {
    return addr >= ROM_BASE && len <= romSize && (addr - ROM_BASE) <= (romSize - len);
}

static u32 rom_r32(const u8 *rom, u32 addr) {
    u32 o = addr - ROM_BASE;
    return ((u32)rom[o]) | ((u32)rom[o + 1u] << 8) |
           ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
}

static u8 rom_r8(const u8 *rom, u32 addr) {
    return rom[addr - ROM_BASE];
}

static int cache_has_key(const u8 *ewram, u16 key) {
    u32 i;
    for (i = 0u; i < 8u; i++) {
        if (ew_r16(ewram, SPRITE_CACHE_ADDR + 4u + (i << 1)) == key) {
            return 1;
        }
    }
    return 0;
}

/* 0x08002A4A (SpriteCache_LoadList):
 * Walks 0xFF-terminated (u8 listOff, u8 spriteIdx) pairs at `listAddr`.
 * EWRAM budget limit: 0x02040000; max 8 cache slots. Returns 1 on complete, 0 on overflow. */
u32 RomGbaSpriteCacheLoadList(u8 *ewram,
                              const u8 *rom,
                              u32 romSize,
                              u32 spriteListsTableAddr,
                              u32 listAddr,
                              RomLz77DecompFn lz77WramFn,
                              void *ctx)
{
    u32 curDst;
    if (!ewram || !rom || !ew_ok(SPRITE_CACHE_ADDR, 0x38u, 4u)) {
        return 0u;
    }
    curDst = ew_r32(ewram, SPRITE_CACHE_ADDR + 0x34u);

    for (;;) {
        u8 listOff;
        u8 spriteIdx;
        u32 subTableAddr;
        u32 rawEntry;
        u32 srcAddr;
        u32 uncompSize;
        u16 key;
        u8 count;

        if (!rom_ok(listAddr, 2u, romSize)) {
            return 0u;
        }
        listOff = rom_r8(rom, listAddr);
        if (listOff == 0xFFu) {
            return 1u;
        }
        spriteIdx = rom_r8(rom, listAddr + 1u);

        if (!rom_ok(spriteListsTableAddr + (u32)listOff, 4u, romSize)) {
            return 0u;
        }
        subTableAddr = rom_r32(rom, spriteListsTableAddr + (u32)listOff);
        if (!rom_ok(subTableAddr + ((u32)spriteIdx << 2), 4u, romSize)) {
            return 0u;
        }
        rawEntry = rom_r32(rom, subTableAddr + ((u32)spriteIdx << 2));
        srcAddr = rawEntry & 0x7FFFFFFFu;
        if (!rom_ok(srcAddr, 4u, romSize)) {
            return 0u;
        }
        uncompSize = rom_r32(rom, srcAddr) >> 8;
        if ((s32)(curDst + uncompSize) >= (s32)0x02040000u) {
            return 0u;
        }
        count = (u8)ew_r8(ewram, SPRITE_CACHE_ADDR);
        if (count >= 8u) {
            return 0u;
        }

        key = (u16)(((u16)listOff << 8) | (u16)spriteIdx);
        ew_w16(ewram, SPRITE_CACHE_ADDR + 4u + ((u32)count << 1), key);
        ew_w32(ewram, SPRITE_CACHE_ADDR + 0x14u + ((u32)count << 2), curDst + 4u);
        ew_w8(ewram, SPRITE_CACHE_ADDR, (u32)(count + 1u));

        if (lz77WramFn) {
            lz77WramFn(srcAddr, curDst, ctx);
        }
        curDst += uncompSize;
        ew_w32(ewram, SPRITE_CACHE_ADDR + 0x34u, curDst);
        listAddr += 2u;
    }
    return 0u;
}

/* 0x08002AEC (BN4_SPRITE_PRELOAD):
 * Walks 0xFF-terminated 4-byte enemy formation entries at `formationAddr`.
 * EWRAM budget limit: 0x02033000; skips already-cached or uncompressed (bit 31 == 0) sprites. */
u32 RomGbaSpriteCachePreload(u8 *ewram,
                             const u8 *rom,
                             u32 romSize,
                             u32 spriteListsTableAddr,
                             u32 formationAddr,
                             RomEnemySpriteKeyFn enemyKeyFn,
                             RomLz77DecompFn lz77WramFn,
                             void *ctx)
{
    u32 curDst;
    if (!ewram || !rom || !enemyKeyFn || !ew_ok(SPRITE_CACHE_ADDR, 0x38u, 4u)) {
        return 0u;
    }
    curDst = ew_r32(ewram, SPRITE_CACHE_ADDR + 0x34u);

    for (;;) {
        u8 enemyId;
        u8 active;
        u8 listOff = 0u;
        u8 spriteIdx = 0u;
        u16 key;

        if (!rom_ok(formationAddr, 4u, romSize)) {
            return 0u;
        }
        enemyId = rom_r8(rom, formationAddr);
        if (enemyId == 0xFFu) {
            return 1u;
        }
        active = rom_r8(rom, formationAddr + 3u);
        if (active != 0u) {
            enemyKeyFn(enemyId, &listOff, &spriteIdx, ctx);
            if (listOff == 0xFFu) {
                spriteIdx = 0x7Fu;
            }
            key = (u16)(((u16)listOff << 8) | (u16)spriteIdx);
            if (!cache_has_key(ewram, key)) {
                u32 subTableAddr;
                u32 rawEntry;
                if (rom_ok(spriteListsTableAddr + (u32)listOff, 4u, romSize)) {
                    subTableAddr = rom_r32(rom, spriteListsTableAddr + (u32)listOff);
                    if (rom_ok(subTableAddr + ((u32)spriteIdx << 2), 4u, romSize)) {
                        rawEntry = rom_r32(rom, subTableAddr + ((u32)spriteIdx << 2));
                        if ((s32)rawEntry < 0) { /* bit 31 set = LZ77 compressed */
                            u32 srcAddr = rawEntry & 0x7FFFFFFFu;
                            u32 uncompSize;
                            u8 count;
                            if (!rom_ok(srcAddr, 4u, romSize)) {
                                return 0u;
                            }
                            uncompSize = rom_r32(rom, srcAddr) >> 8;
                            if ((s32)(curDst + uncompSize) >= (s32)0x02033000u) {
                                return 0u;
                            }
                            count = (u8)ew_r8(ewram, SPRITE_CACHE_ADDR);
                            if (count >= 8u) {
                                return 0u;
                            }
                            ew_w16(ewram, SPRITE_CACHE_ADDR + 4u + ((u32)count << 1), key);
                            ew_w32(ewram, SPRITE_CACHE_ADDR + 0x14u + ((u32)count << 2), curDst + 4u);
                            ew_w8(ewram, SPRITE_CACHE_ADDR, (u32)(count + 1u));
                            if (lz77WramFn) {
                                lz77WramFn(srcAddr, curDst, ctx);
                            }
                            curDst += uncompSize;
                            ew_w32(ewram, SPRITE_CACHE_ADDR + 0x34u, curDst);
                        }
                    }
                }
            }
        }
        formationAddr += 4u;
    }
    return 0u;
}

/* 0x08002BA6 (SpriteCache_LoadEnemyTemp):
 * Clears next slot (0x08002C54), then loads one enemy's compressed sprite into the
 * next slot WITHOUT incrementing count or advancing [0x0200F720 + 0x34]. */
u32 RomGbaSpriteCacheLoadEnemyTemp(u8 *ewram,
                                   const u8 *rom,
                                   u32 romSize,
                                   u32 spriteListsTableAddr,
                                   u8 enemyId,
                                   RomEnemySpriteKeyFn enemyKeyFn,
                                   RomLz77DecompFn lz77WramFn,
                                   void *ctx)
{
    u32 curDst;
    u8 listOff = 0u;
    u8 spriteIdx = 0u;
    u16 key;
    u32 subTableAddr;
    u32 rawEntry;
    u32 srcAddr;
    u32 uncompSize;
    u8 count;

    if (!ewram || !rom || !enemyKeyFn || !ew_ok(SPRITE_CACHE_ADDR, 0x38u, 4u)) {
        return 0u;
    }
    RomGbaSpriteCacheClearNextSlot(ewram, SPRITE_CACHE_ADDR);
    curDst = ew_r32(ewram, SPRITE_CACHE_ADDR + 0x34u);

    enemyKeyFn(enemyId, &listOff, &spriteIdx, ctx);
    if (listOff == 0xFFu) {
        spriteIdx = 0x7Fu;
    }
    key = (u16)(((u16)listOff << 8) | (u16)spriteIdx);
    if (cache_has_key(ewram, key)) {
        return 0u;
    }
    if (!rom_ok(spriteListsTableAddr + (u32)listOff, 4u, romSize)) {
        return 0u;
    }
    subTableAddr = rom_r32(rom, spriteListsTableAddr + (u32)listOff);
    if (!rom_ok(subTableAddr + ((u32)spriteIdx << 2), 4u, romSize)) {
        return 0u;
    }
    rawEntry = rom_r32(rom, subTableAddr + ((u32)spriteIdx << 2));
    if ((s32)rawEntry >= 0) {
        return 0u;
    }
    srcAddr = rawEntry & 0x7FFFFFFFu;
    if (!rom_ok(srcAddr, 4u, romSize)) {
        return 0u;
    }
    uncompSize = rom_r32(rom, srcAddr) >> 8;
    if ((s32)(curDst + uncompSize) >= (s32)0x02033000u) {
        return 0u;
    }
    count = (u8)ew_r8(ewram, SPRITE_CACHE_ADDR);
    if (count >= 8u) {
        return 0u;
    }
    ew_w16(ewram, SPRITE_CACHE_ADDR + 4u + ((u32)count << 1), key);
    ew_w32(ewram, SPRITE_CACHE_ADDR + 0x14u + ((u32)count << 2), curDst + 4u);
    if (lz77WramFn) {
        lz77WramFn(srcAddr, curDst, ctx);
    }
    return 1u;
}

/* ============================================================================
 * cprep12 Part A1/A2: Bus-callback & rotated-ldr Ex variants
 *
 * Match ARM7TDMI unaligned ldr rotation and arbitrary GBA bus reads (not
 * restricted to ROM) plus full 32-bit r0 enemyId for LoadEnemyTempEx.
 * ============================================================================ */

static u32 bus_ldr32_rot(RomGbaBusRead32Fn read32, u32 addr, void *ctx) {
    u32 word = read32(addr & ~3u, ctx);
    u32 rot = (addr & 3u) * 8u;
    return rot ? ((word >> rot) | (word << (32u - rot))) : word;
}

/* 0x08002A4A (SpriteCache_LoadList) — full GBA bus + rotated ldr */
u32 RomGbaSpriteCacheLoadListEx(u8 *ewram,
                                u32 spriteListsTableAddr,
                                u32 listAddr,
                                RomGbaBusRead8Fn busRead8,
                                RomGbaBusRead32Fn busRead32,
                                RomLz77DecompFn lz77WramFn,
                                void *ctx)
{
    u32 curDst;
    u32 steps;
    if (!ewram || !busRead8 || !busRead32) {
        return 0u;
    }
    curDst = ew_r32(ewram, SPRITE_CACHE_ADDR + 0x34u);

    for (steps = 0u; steps < 256u; steps++) {
        u8 listOff = busRead8(listAddr, ctx);
        u8 spriteIdx;
        u32 subTableAddr;
        u32 rawEntry;
        u32 srcAddr;
        u32 uncompSize;
        u16 key;
        u8 count;

        if (listOff == 0xFFu) {
            return 1u;
        }
        spriteIdx = busRead8(listAddr + 1u, ctx);
        subTableAddr = bus_ldr32_rot(busRead32, spriteListsTableAddr + (u32)listOff, ctx);
        rawEntry = bus_ldr32_rot(busRead32, subTableAddr + ((u32)spriteIdx << 2), ctx);
        srcAddr = rawEntry & 0x7FFFFFFFu;
        uncompSize = bus_ldr32_rot(busRead32, srcAddr, ctx) >> 8;

        if ((s32)(curDst + uncompSize) >= (s32)0x02040000u) {
            return 0u;
        }
        count = (u8)ew_r8(ewram, SPRITE_CACHE_ADDR);
        if (count >= 8u) {
            return 0u;
        }

        key = (u16)(((u16)listOff << 8) | (u16)spriteIdx);
        ew_w16(ewram, SPRITE_CACHE_ADDR + 4u + ((u32)count << 1), key);
        ew_w32(ewram, SPRITE_CACHE_ADDR + 0x14u + ((u32)count << 2), curDst + 4u);
        ew_w8(ewram, SPRITE_CACHE_ADDR, (u32)(count + 1u));

        if (lz77WramFn) {
            lz77WramFn(srcAddr, curDst, ctx);
        }
        curDst += uncompSize;
        ew_w32(ewram, SPRITE_CACHE_ADDR + 0x34u, curDst);
        listAddr += 2u;
    }
    return 0u;
}

/* 0x08002AEC (BN4_SPRITE_PRELOAD) — full GBA bus + rotated ldr + u32 enemyId callback */
u32 RomGbaSpriteCachePreloadEx(u8 *ewram,
                               u32 spriteListsTableAddr,
                               u32 formationAddr,
                               RomGbaBusRead8Fn busRead8,
                               RomGbaBusRead32Fn busRead32,
                               RomEnemySpriteKeyExFn enemyKeyFn,
                               RomLz77DecompFn lz77WramFn,
                               void *ctx)
{
    u32 curDst;
    u32 steps;
    if (!ewram || !busRead8 || !busRead32 || !enemyKeyFn) {
        return 0u;
    }
    curDst = ew_r32(ewram, SPRITE_CACHE_ADDR + 0x34u);

    for (steps = 0u; steps < 256u; steps++) {
        u8 enemyId = busRead8(formationAddr, ctx);
        u8 active;
        u8 listOff = 0u;
        u8 spriteIdx = 0u;
        u16 key;

        if (enemyId == 0xFFu) {
            return 1u;
        }
        active = busRead8(formationAddr + 3u, ctx);
        if (active != 0u) {
            enemyKeyFn((u32)enemyId, &listOff, &spriteIdx, ctx);
            if (listOff == 0xFFu) {
                spriteIdx = 0x7Fu;
            }
            key = (u16)(((u16)listOff << 8) | (u16)spriteIdx);
            if (!cache_has_key(ewram, key)) {
                u32 subTableAddr = bus_ldr32_rot(busRead32, spriteListsTableAddr + (u32)listOff, ctx);
                u32 rawEntry = bus_ldr32_rot(busRead32, subTableAddr + ((u32)spriteIdx << 2), ctx);
                if ((s32)rawEntry < 0) { /* bit 31 set = LZ77 compressed */
                    u32 srcAddr = rawEntry & 0x7FFFFFFFu;
                    u32 uncompSize = bus_ldr32_rot(busRead32, srcAddr, ctx) >> 8;
                    u8 count;
                    if ((s32)(curDst + uncompSize) >= (s32)0x02033000u) {
                        return 0u;
                    }
                    count = (u8)ew_r8(ewram, SPRITE_CACHE_ADDR);
                    if (count >= 8u) {
                        return 0u;
                    }
                    ew_w16(ewram, SPRITE_CACHE_ADDR + 4u + ((u32)count << 1), key);
                    ew_w32(ewram, SPRITE_CACHE_ADDR + 0x14u + ((u32)count << 2), curDst + 4u);
                    ew_w8(ewram, SPRITE_CACHE_ADDR, (u32)(count + 1u));
                    if (lz77WramFn) {
                        lz77WramFn(srcAddr, curDst, ctx);
                    }
                    curDst += uncompSize;
                    ew_w32(ewram, SPRITE_CACHE_ADDR + 0x34u, curDst);
                }
            }
        }
        formationAddr += 4u;
    }
    return 0u;
}

/* 0x08002BA6 (SpriteCache_LoadEnemyTemp) — full 32-bit r0 enemyId + GBA bus + rotated ldr */
u32 RomGbaSpriteCacheLoadEnemyTempEx(u8 *ewram,
                                     u32 spriteListsTableAddr,
                                     u32 enemyId,
                                     RomGbaBusRead32Fn busRead32,
                                     RomEnemySpriteKeyExFn enemyKeyFn,
                                     RomLz77DecompFn lz77WramFn,
                                     void *ctx)
{
    u32 curDst;
    u8 listOff = 0u;
    u8 spriteIdx = 0u;
    u16 key;
    u32 subTableAddr;
    u32 rawEntry;
    u32 srcAddr;
    u32 uncompSize;
    u8 count;

    if (!ewram || !busRead32 || !enemyKeyFn) {
        return 0u;
    }
    RomGbaSpriteCacheClearNextSlot(ewram, SPRITE_CACHE_ADDR);
    curDst = ew_r32(ewram, SPRITE_CACHE_ADDR + 0x34u);

    enemyKeyFn(enemyId, &listOff, &spriteIdx, ctx);
    if (listOff == 0xFFu) {
        spriteIdx = 0x7Fu;
    }
    key = (u16)(((u16)listOff << 8) | (u16)spriteIdx);
    if (cache_has_key(ewram, key)) {
        return 0u;
    }
    subTableAddr = bus_ldr32_rot(busRead32, spriteListsTableAddr + (u32)listOff, ctx);
    rawEntry = bus_ldr32_rot(busRead32, subTableAddr + ((u32)spriteIdx << 2), ctx);
    if ((s32)rawEntry >= 0) {
        return 0u;
    }
    srcAddr = rawEntry & 0x7FFFFFFFu;
    uncompSize = bus_ldr32_rot(busRead32, srcAddr, ctx) >> 8;
    if ((s32)(curDst + uncompSize) >= (s32)0x02033000u) {
        return 0u;
    }
    count = (u8)ew_r8(ewram, SPRITE_CACHE_ADDR);
    if (count >= 8u) {
        return 0u;
    }
    ew_w16(ewram, SPRITE_CACHE_ADDR + 4u + ((u32)count << 1), key);
    ew_w32(ewram, SPRITE_CACHE_ADDR + 0x14u + ((u32)count << 2), curDst + 4u);
    if (lz77WramFn) {
        lz77WramFn(srcAddr, curDst, ctx);
    }
    return 1u;
}
