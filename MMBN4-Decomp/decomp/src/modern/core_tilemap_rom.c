/*
 * core_tilemap_rom.c — ROM-traced BG tilemap writers, 4bpp tile flip, and TileAnim
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s:
 *   0x08001DE8  SetBgTileEntry
 *   0x08001E34  WriteBgTileRowWrap
 *   0x08001E58  WriteBgTileColWrap
 *   0x08002028  TileAnim_ClearAll
 *   0x08002048  TileAnim_Start
 *   0x08002098  TileAnim_Stop
 *   0x080020B0  TileAnim_IsActive
 *   0x080020C0  TileAnim_UpdateAll
 *   0x08002220  CopyTile4bpp_Normal
 *   0x08002242  CopyTile4bpp_HFlip
 *   0x0800236A  CopyTile4bpp_VFlip
 *   0x0800238C  CopyTile4bpp_HVFlip
 */

#include <string.h>
#include "core_ewram_rom.h"

/* 0x08001DE8: SetBgTileEntry */
void RomBgTilemapSetEntry(u16 tilemaps[4][1024], u32 bg, u32 x, u32 y, u16 entry) {
    if (!tilemaps || bg >= 4u) {
        return;
    }
    tilemaps[bg][((y & 31u) << 5) | (x & 31u)] = entry;
}

/* 0x08001E34: WriteBgTileRowWrap (asm is a do-while: count <= 0 still writes 1 entry) */
void RomBgTilemapWriteRowWrap(u16 tilemaps[4][1024], u32 bg, u32 x, u32 y,
                              const u16 *src, s32 count) {
    u32 rowBase;

    if (!tilemaps || !src || bg >= 4u) {
        return;
    }
    rowBase = (y & 31u) << 5;
    x &= 31u;
    do {
        tilemaps[bg][rowBase | x] = *src++;
        x = (x + 1u) & 31u;
        count -= 1;
    } while (count > 0);
}

/* 0x08001E58: WriteBgTileColWrap (asm is a do-while: count <= 0 still writes 1 entry) */
void RomBgTilemapWriteColWrap(u16 tilemaps[4][1024], u32 bg, u32 x, u32 y,
                              const u16 *src, s32 count) {
    u32 col;

    if (!tilemaps || !src || bg >= 4u) {
        return;
    }
    col = x & 31u;
    y &= 31u;
    do {
        tilemaps[bg][(y << 5) | col] = *src++;
        y = (y + 1u) & 31u;
        count -= 1;
    } while (count > 0);
}

/* Reverse the 8 4-bit nibbles of a 32-bit GBA 4bpp tile row (0x08002242). */
static u32 reverse_nibbles_u32(u32 w) {
    w = ((w & 0x0000FFFFu) << 16) | ((w & 0xFFFF0000u) >> 16);
    w = ((w & 0x00FF00FFu) << 8)  | ((w & 0xFF00FF00u) >> 8);
    w = ((w & 0x0F0F0F0Fu) << 4)  | ((w & 0xF0F0F0F0u) >> 4);
    return w;
}

/* 0x08002220 / 0x08002242 / 0x0800236A / 0x0800238C: CopyTile4bpp_* */
void RomCopyTile4bpp(const u32 src[8], u32 dst[8], u32 flipMode) {
    u32 r;

    if (!src || !dst) {
        return;
    }
    switch (flipMode & 3u) {
    case 0u: /* Normal */
        for (r = 0u; r < 8u; ++r) {
            dst[r] = src[r];
        }
        break;
    case 1u: /* HFlip */
        for (r = 0u; r < 8u; ++r) {
            dst[r] = reverse_nibbles_u32(src[r]);
        }
        break;
    case 2u: /* VFlip */
        for (r = 0u; r < 8u; ++r) {
            dst[r] = src[7u - r];
        }
        break;
    default: /* HVFlip */
        for (r = 0u; r < 8u; ++r) {
            dst[r] = reverse_nibbles_u32(src[7u - r]);
        }
        break;
    }
}

/* 0x08002028: TileAnim_ClearAll (18 slots at 0x02009F50) */
void RomTileAnimClearAll(struct RomTileAnimTable *tbl) {
    if (!tbl) {
        return;
    }
    memset(tbl, 0, sizeof(*tbl));
}

/* 0x08002048: TileAnim_Start */
void RomTileAnimStart(struct RomTileAnimTable *tbl, u8 slot, u8 handlerType,
                      const struct RomTileAnimFrame *frames,
                      RomTileAnimHandlerFn handler, void *userCtx) {
    struct RomTileAnimSlot *s;

    if (!tbl || !frames || slot >= 18u) {
        return;
    }
    s = &tbl->slots[slot];
    s->active      = 1u;
    s->slotIndex   = slot;
    s->handlerType = handlerType;
    s->timer       = (handlerType == 2u) ? 1u : (u16)frames[0].duration;
    s->loopStart   = frames;
    s->current     = frames;
    if (handler) {
        handler(s, s->current, userCtx);
    }
}

/* 0x08002098: TileAnim_Stop */
void RomTileAnimStop(struct RomTileAnimTable *tbl, u8 slot) {
    if (!tbl || slot >= 18u) {
        return;
    }
    tbl->slots[slot].active = 0u;
}

/* 0x080020B0: TileAnim_IsActive */
u32 RomTileAnimIsActive(const struct RomTileAnimTable *tbl, u8 slot) {
    if (!tbl || slot >= 18u) {
        return 0u;
    }
    return (tbl->slots[slot].active != 0u) ? 1u : 0u;
}

/* 0x080020C0: TileAnim_UpdateAll */
u32 RomTileAnimUpdateAll(struct RomTileAnimTable *tbl,
                         RomTileAnimHandlerFn handler, void *userCtx) {
    u32 i;
    u32 fired = 0u;

    if (!tbl) {
        return 0u;
    }
    for (i = 0u; i < 18u; ++i) {
        struct RomTileAnimSlot *s = &tbl->slots[i];
        const struct RomTileAnimFrame *next;

        if (s->active == 0u || !s->current) {
            continue;
        }
        if (s->timer > 0u) {
            s->timer = (u16)(s->timer - 1u);
        }
        if (s->timer > 0u) {
            continue;
        }
        next = s->current + 1;
        if (next->cmdOrData == 0u) {
            s->active = 0u;
            continue;
        }
        if (next->cmdOrData == 1u) {
            next = s->loopStart;
        } else if (next->cmdOrData == 2u && next->jumpTarget) {
            next = next->jumpTarget;
            s->loopStart = next;
        }
        s->current = next;
        s->timer   = (u16)next->duration;
        if (handler) {
            handler(s, s->current, userCtx);
        }
        fired += 1u;
    }
    return fired;
}

/* --- cprep11 Part A: IWRAM tilemap copy & fill routines (ROM dat_08212700 -> IWRAM 0x03005800) --- */

static u16 TmReadSrcU16(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr)
{
    u32 aligned = addr & ~1u;
    if (aligned >= 0x08000000u && rom && (aligned - 0x08000000u + 1u) < romSize) {
        u32 off = aligned - 0x08000000u;
        return (u16)((u16)rom[off] | ((u16)rom[off + 1u] << 8));
    }
    if (ewram && ew_ok(aligned, 2u, 2u)) {
        return ew_r16(ewram, aligned);
    }
    return 0u;
}

/* 0x08001DFC (IwramBgCopyTilemap1 -> IWRAM 0x030059E9 Thumb, ROM 0x082128E8):
 * SUPERSEDED (cprep25 A9): N13 added IWRAM-capable versions in `src/modern/core_tilemap_iwram_rom.c`
 * (`include/modern_tilemap_iwram.h`) because `[sl + 0x28]` points to IWRAM `0x03000000` in-game.
 * Kept here only for existing EWRAM-only unit tests until callers migrate. */
void RomGbaIwramBgCopyTilemap1(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                               s32 x, s32 y, u32 layer, u32 srcAddr, s32 width, s32 height)
{
    u32 dstBase;
    s32 startX = x;
    s32 endX = x + width;
    s32 endY = y + height;

    if (!ewram || !ew_ok(slAddr + 0x28u, 4u, 4u)) {
        return;
    }
    dstBase = ew_r32(ewram, slAddr + 0x28u) + (layer << 11);
    do {
        do {
            if ((((u32)x | (u32)y) & ~31u) == 0u) {
                u32 dst = dstBase + ((u32)y << 6) + ((u32)x << 1);
                u16 val = TmReadSrcU16(ewram, rom, romSize, srcAddr);
                if (ew_ok(dst, 2u, 2u)) {
                    ew_w16(ewram, dst, val);
                }
            }
            srcAddr += 2u;
            x += 1;
        } while (x < endX);
        x = startX;
        y += 1;
    } while (y < endY);
}

/* 0x08001E18 (BgFillRect -> IWRAM 0x03005A5D Thumb, ROM 0x0821295C):
 * Pure EWRAM fill loop! Writes to BG shadow tilemap at [sl + 0x28] + (layer << 11) (ZERO VRAM writes). */
void RomGbaIwramBgFillRect(u8 *ewram, u32 slAddr,
                           s32 x, s32 y, u32 layer, u16 fillTile, s32 width, s32 height)
{
    u32 dstBase;
    s32 startX = x;
    s32 endX = x + width;
    s32 endY = y + height;

    if (!ewram || !ew_ok(slAddr + 0x28u, 4u, 4u)) {
        return;
    }
    dstBase = ew_r32(ewram, slAddr + 0x28u) + (layer << 11);
    do {
        do {
            if ((((u32)x | (u32)y) & ~31u) == 0u) {
                u32 dst = dstBase + ((u32)y << 6) + ((u32)x << 1);
                if (ew_ok(dst, 2u, 2u)) {
                    ew_w16(ewram, dst, fillTile);
                }
            }
            x += 1;
        } while (x < endX);
        x = startX;
        y += 1;
    } while (y < endY);
}
