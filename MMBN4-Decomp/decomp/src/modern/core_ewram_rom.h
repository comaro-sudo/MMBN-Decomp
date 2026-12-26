/*
 * GBA-address accessors for ROM-traced C that works on the game's fixed RAM
 * (core_object_list_rom.c, core_sprite_cache_rom.c). `ewram` is a host image
 * of EWRAM (0x02000000..0x0203FFFF); addresses are GBA addresses. Byte-wise
 * little-endian, so the C is the same on any host.
 */
#ifndef CORE_EWRAM_ROM_H
#define CORE_EWRAM_ROM_H

#include "modern_api.h"

#define EW_BASE 0x02000000u
#define EW_LEN  0x40000u

/* len bytes at addr are all in EWRAM and addr is a multiple of align (1, 2, 4) */
static inline int ew_ok(u32 addr, u32 len, u32 align) {
    return addr >= EW_BASE && len <= EW_LEN && addr - EW_BASE <= EW_LEN - len && !(addr & (align - 1u));
}

static inline u32 ew_r8(const u8 *ew, u32 a) { return ew[a - EW_BASE]; }
static inline u32 ew_r16(const u8 *ew, u32 a) { return ew_r8(ew, a) | ew_r8(ew, a + 1u) << 8; }
static inline u32 ew_r32(const u8 *ew, u32 a) { return ew_r16(ew, a) | ew_r16(ew, a + 2u) << 16; }
static inline void ew_w8(u8 *ew, u32 a, u32 v) { ew[a - EW_BASE] = (u8)v; }
static inline void ew_w16(u8 *ew, u32 a, u32 v) { ew_w8(ew, a, v); ew_w8(ew, a + 1u, v >> 8); }
static inline void ew_w32(u8 *ew, u32 a, u32 v) { ew_w16(ew, a, v); ew_w16(ew, a + 2u, v >> 16); }

#endif
