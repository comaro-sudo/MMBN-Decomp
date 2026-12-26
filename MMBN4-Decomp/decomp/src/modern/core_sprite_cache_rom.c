/*
 * ROM-traced sprite cache on the game's own RAM (code_00.s; RS and BM
 * addresses are identical).
 *
 *   0x08002A18  SpriteCache_Init
 *   0x08002ACA  BN4_SPRITE_CACHED (lookup)
 *   0x08002C54  SpriteCache_ClearNextSlot
 *
 * The cache (normally at 0x0200F720): +0x00 count, +0x04 eight u16 keys,
 * +0x14 eight u32 data pointers, +0x34 the next free data address. Unlike
 * RomSpriteCache in core_oam_rom.c (host pointers, count and NULL), these work
 * on GBA addresses in an EWRAM image. Each returns 0 and writes nothing if the
 * cache is not in EWRAM.
 */
#include "core_ewram_rom.h"

/* 0x08002A18: clear 0x38 bytes, set the data address, keys 0x7FFF, pointers -1 */
int RomGbaSpriteCacheInit(u8 *ewram, u32 cache, u32 dataAddr) {
    u32 i;

    if (!ew_ok(cache, 0x38u, 4u)) {
        return 0;
    }
    for (i = 0u; i < 0x38u; ++i) {
        ew_w8(ewram, cache + i, 0u);
    }
    ew_w32(ewram, cache + 0x34u, dataAddr);
    for (i = 0u; i < 8u; ++i) {
        ew_w16(ewram, cache + 4u + 2u * i, 0x7FFFu);
    }
    for (i = 0u; i < 0x20u; ++i) {
        ew_w8(ewram, cache + 0x14u + i, 0xFFu);
    }
    return 1;
}

/* 0x08002ACA: the first slot whose key equals `key` (the whole register, so a
 * key above 0xFFFF never matches). Returns the slot, or 8 if none. *dataOut =
 * the slot's pointer (0 if none); *lastKeyOut = the last key compared. */
int RomGbaSpriteCacheLookup(const u8 *ewram, u32 cache, u32 key, u32 *dataOut, u32 *lastKeyOut) {
    u32 i, k = 0u, data = 0u;

    if (!ew_ok(cache, 0x34u, 4u)) {
        return -1;
    }
    for (i = 0u; i < 8u; ++i) {
        k = ew_r16(ewram, cache + 4u + 2u * i);
        if (k == key) {
            data = ew_r32(ewram, cache + 0x14u + 4u * i);
            break;
        }
    }
    if (dataOut) {
        *dataOut = data;
    }
    if (lastKeyOut) {
        *lastKeyOut = k;
    }
    return (int)i;
}

/* 0x08002C54: reset the slot at index `count` (key 0xFF7F, pointer -1). The
 * count itself (0..255, not bounds-checked by the asm) is left as it is. */
int RomGbaSpriteCacheClearNextSlot(u8 *ewram, u32 cache) {
    u32 n;

    if (!ew_ok(cache, 0x414u, 4u)) {
        return 0;
    }
    n = ew_r8(ewram, cache);
    ew_w16(ewram, cache + 4u + 2u * n, 0xFF7Fu);
    ew_w32(ewram, cache + 0x14u + 4u * n, 0xFFFFFFFFu);
    return 1;
}
