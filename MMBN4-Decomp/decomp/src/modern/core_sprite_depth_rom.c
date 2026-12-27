/*
 * core_sprite_depth_rom.c — ROM-traced OBJ depth cues, OAM queue, and IWRAM sprite cull (cprep46).
 *
 * Covers:
 *   - SpriteObj_SetBlendMode       (RS/BM 0x08002CEA)
 *   - SpriteObj_SetSemiTransparent (RS/BM 0x08002D22)
 *   - OamQueue_Push                (RS/BM 0x080078A8)
 *   - OamQueue_Reset               (RS/BM 0x080078CC)
 *   - IwramSpriteCull_Point        (IWRAM 0x03005E86 / ROM 0x08212D86)
 *   - IwramSpriteCull_SubOamMask   (IWRAM 0x03005E32 / ROM 0x08212D32)
 */

#include "modern_api.h"
#include "core_ewram_rom.h"

static inline u32 sprite_sub_addr(const u8 *ewram, u32 actorAddr) {
    u8 off = (u8)(ew_r8(ewram, actorAddr + 2u) & 0xF0u);
    return actorAddr + (u32)off;
}

/* RS/BM 0x08002CEA — SpriteObj_SetBlendMode:
 * Sets OAM Attr0 mode bits (bits 2..3 of [sprite+0x11]) and writes blend shadow at [sl+0x20]:
 * BLDCNT = 0x3F00, BLDALPHA = (eva | ((16 - eva) << 8)). */
void RomGbaSpriteObjSetBlendMode(u8 *ewram, u32 actorAddr, u32 slAddr,
                                 u8 eva, u8 modeBits) {
    u32 sp, bld;
    if (!ewram || !ew_ok(actorAddr + 2u, 1u, 1u)) return;
    sp = sprite_sub_addr(ewram, actorAddr);
    if (ew_ok(sp + 0x11u, 1u, 1u)) {
        u8 v = ew_r8(ewram, sp + 0x11u);
        v = (u8)((v & ~0x0Cu) | modeBits);
        ew_w8(ewram, sp + 0x11u, v);
    }
    if (ew_ok(slAddr + 0x20u, 4u, 4u)) {
        bld = ew_r32(ewram, slAddr + 0x20u);
        if (bld != 0u && ew_ok(bld, 4u, 1u)) {
            ew_w8(ewram, bld + 0u, 0x00u);
            ew_w8(ewram, bld + 1u, 0x3Fu);
            ew_w8(ewram, bld + 2u, eva);
            ew_w8(ewram, bld + 3u, (u8)(0x10u - eva));
        }
    }
}

/* RS/BM 0x08002D22 — SpriteObj_SetSemiTransparent: sets [sprite+0x11] mode bits to 0x04. */
void RomGbaSpriteObjSetSemiTransparent(u8 *ewram, u32 actorAddr) {
    u32 sp;
    if (!ewram || !ew_ok(actorAddr + 2u, 1u, 1u)) return;
    sp = sprite_sub_addr(ewram, actorAddr);
    if (ew_ok(sp + 0x11u, 1u, 1u)) {
        u8 v = ew_r8(ewram, sp + 0x11u);
        ew_w8(ewram, sp + 0x11u, (u8)((v & ~0x0Cu) | 0x04u));
    }
}

/* RS/BM 0x080078A8 — OamQueue_Push: appends 16-byte entry {w0,w1,w2,w3} at 0x03003260 + count*16,
 * incrementing count at 0x03002038. Bounded to 128 entries for host safety. */
u32 RomGbaOamQueuePush(u8 *iwram, u32 w0, u32 w1, u32 w2, u32 w3) {
    u32 cnt, off;
    if (!iwram) return 0u;
    cnt = (u32)iwram[0x2038u] | ((u32)iwram[0x2039u] << 8) |
          ((u32)iwram[0x203Au] << 16) | ((u32)iwram[0x203Bu] << 24);
    if (cnt >= 128u) return cnt;
    off = 0x3260u + (cnt << 4);
    iwram[off + 0u]  = (u8)(w0 & 0xFFu);        iwram[off + 1u]  = (u8)((w0 >> 8) & 0xFFu);
    iwram[off + 2u]  = (u8)((w0 >> 16) & 0xFFu); iwram[off + 3u]  = (u8)((w0 >> 24) & 0xFFu);
    iwram[off + 4u]  = (u8)(w1 & 0xFFu);        iwram[off + 5u]  = (u8)((w1 >> 8) & 0xFFu);
    iwram[off + 6u]  = (u8)((w1 >> 16) & 0xFFu); iwram[off + 7u]  = (u8)((w1 >> 24) & 0xFFu);
    iwram[off + 8u]  = (u8)(w2 & 0xFFu);        iwram[off + 9u]  = (u8)((w2 >> 8) & 0xFFu);
    iwram[off + 10u] = (u8)((w2 >> 16) & 0xFFu); iwram[off + 11u] = (u8)((w2 >> 24) & 0xFFu);
    iwram[off + 12u] = (u8)(w3 & 0xFFu);        iwram[off + 13u] = (u8)((w3 >> 8) & 0xFFu);
    iwram[off + 14u] = (u8)((w3 >> 16) & 0xFFu); iwram[off + 15u] = (u8)((w3 >> 24) & 0xFFu);
    cnt += 1u;
    iwram[0x2038u] = (u8)(cnt & 0xFFu);        iwram[0x2039u] = (u8)((cnt >> 8) & 0xFFu);
    iwram[0x203Au] = (u8)((cnt >> 16) & 0xFFu); iwram[0x203Bu] = (u8)((cnt >> 24) & 0xFFu);
    return cnt;
}

/* RS/BM 0x080078CC — OamQueue_Reset: zeroes OAM queue count at 0x03002038. */
void RomGbaOamQueueReset(u8 *iwram) {
    if (!iwram) return;
    iwram[0x2038u] = 0u; iwram[0x2039u] = 0u;
    iwram[0x203Au] = 0u; iwram[0x203Bu] = 0u;
}

/* IWRAM 0x03005E86 (ROM copy 0x08212D86) — IwramSpriteCull_Point:
 * Returns 1 if (x, y) is inside [screenX - 64, screenX + 305) x [-32, 193), else 0. */
u32 RomGbaIwramSpriteCullPoint(s32 x, s32 y, s32 screenX) {
    if (x < screenX - 64 || x >= screenX + 240 + 65) return 0u;
    if (y < -32 || y >= 160 + 33) return 0u;
    return 1u;
}

/* IWRAM 0x03005E32 (ROM copy 0x08212D32) — IwramSpriteCull_SubOamMask:
 * Evaluates up to 32 5-byte sub-OAM entries (terminated by byte0 == 0xFF), returning
 * a 32-bit visibility bitmask (bit 31 = entry 0, bit 30 = entry 1, ...). */
u32 RomGbaIwramSpriteCullSubOamMask(const u8 *subOamTable, u32 maxEntries,
                                    s32 baseX, s32 baseY, s32 screenX,
                                    u8 hflip, u8 vflip) {
    u32 mask = 0u, bit = 0x80000000u, i;
    if (!subOamTable) return 0u;
    if (maxEntries > 32u) maxEntries = 32u;
    for (i = 0u; i < maxEntries; i++) {
        const u8 *e = subOamTable + i * 5u;
        s32 dx, dy, px, py;
        if (e[0] == 0xFFu) break;
        dx = (s32)(s8)e[1];
        if (hflip != 0u) dx = -dx;
        px = baseX + dx;
        if (px >= screenX - 64 && px < screenX + 240 + 65) {
            dy = (s32)(s8)e[2];
            if (vflip != 0u) dy = -dy;
            py = baseY + dy;
            if (py >= -32 && py < 160 + 33) {
                mask |= bit;
            }
        }
        bit >>= 1;
    }
    return mask;
}
