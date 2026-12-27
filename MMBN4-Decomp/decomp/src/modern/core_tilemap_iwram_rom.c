/* See modern_tilemap_iwram.h. Traced from the IWRAM routines behind
 * 0x08001DFC (copy) and 0x08001E18 (fill). */
#include "modern_tilemap_iwram.h"

static void TmPutCell(u8 *map, s32 x, s32 y, u8 lo, u8 hi)
{
    if ((((u32)x | (u32)y) & ~31u) == 0u) {
        u32 at = ((u32)y << 6) + ((u32)x << 1);
        map[at] = lo;
        map[at + 1u] = hi;
    }
}

void RomGbaBgShadowCopyRect(u8 *map, const u8 *src, s32 x, s32 y, s32 width, s32 height)
{
    s32 row, col;
    if (!map || !src) {
        return;
    }
    for (row = 0; row < height; ++row) {
        for (col = 0; col < width; ++col) {
            TmPutCell(map, x + col, y + row, src[0], src[1]);
            src += 2;
        }
    }
}

void RomGbaBgShadowFillRect(u8 *map, s32 x, s32 y, u16 fillTile, s32 width, s32 height)
{
    s32 row, col;
    if (!map) {
        return;
    }
    for (row = 0; row < height; ++row) {
        for (col = 0; col < width; ++col) {
            TmPutCell(map, x + col, y + row, (u8)fillTile, (u8)(fillTile >> 8));
        }
    }
}
