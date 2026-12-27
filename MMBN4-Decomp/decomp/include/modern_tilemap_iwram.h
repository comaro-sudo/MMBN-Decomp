/* The BG shadow tilemap writers of 0x08001DFC / 0x08001E18 for a shadow map in
 * IWRAM, which is where the game keeps it ([sl + 0x28] = 0x03000000).
 * RomGbaIwramBgCopyTilemap1 / RomGbaIwramBgFillRect (core_tilemap_rom.c) only
 * write EWRAM destinations. */
#ifndef MODERN_TILEMAP_IWRAM_H
#define MODERN_TILEMAP_IWRAM_H

#include "modern_api.h"

/* map = the 32x32 layer in host memory; src = width * height u16 cells, row by
 * row. Cells outside the map are skipped, their source cell consumed. */
void RomGbaBgShadowCopyRect(u8 *map, const u8 *src, s32 x, s32 y, s32 width, s32 height);
void RomGbaBgShadowFillRect(u8 *map, s32 x, s32 y, u16 fillTile, s32 width, s32 height);

#endif
