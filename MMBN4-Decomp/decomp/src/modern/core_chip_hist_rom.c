/*
 * core_chip_hist_rom.c — ROM-traced chip combo history flush and the Program
 * Advance hand collapse (batch N14; pieces the hook wrappers needed that had
 * no C yet). Both work on GBA EWRAM addresses via core_ewram_rom.h.
 *
 *   code_00.s 0x0800ED46  RomGbaChipHistFlushPlan / Select / Reset
 *   code_01.s 0x0801F408..0x0801F44C (inside BN4_PA_CHECK 0x0801F390)
 *                         RomGbaPaCollapse
 */

#include "core_ewram_rom.h"
#include "core_chip_hist_rom.h"

#define HIST_REFS  0x02037A90u /* 2 sides x 12: two (x, y) pairs, x = 0xFF = none */
#define HIST_BUF   0x02037C60u /* 2 sides x 16: count, timer, tile, chip ids */

static u32 abs_u32(u32 v) { return (s32)v < 0 ? 0u - v : v; }

/* 0x0800ED6E..0x0800EDE0: the eight stack words and which pair wins */
void RomGbaChipHistFlushPlan(const u8 *ewram, u32 actorAddr, struct RomChipHistPlan *out) {
    u32 side = ew_r8(ewram, actorAddr + 0x16u);
    u32 refs = HIST_REFS + side * 12u;
    u32 x = ew_r8(ewram, actorAddr + 0x12u);
    u32 y = ew_r8(ewram, actorAddr + 0x13u);
    u32 i;

    for (i = 0u; i < 8u; ++i) {
        out->local[i] = 0u;
        out->written[i] = 0u;
    }
    for (i = 0u; i < 2u; ++i) { /* [sp+0], [sp+4], [sp+0x10], [sp+0x14] = 0xFF */
        out->local[i] = out->local[i + 4u] = 0xFFu;
        out->written[i] = out->written[i + 4u] = 1u;
    }
    for (i = 0u; i < 2u; ++i) {
        u32 px = ew_r8(ewram, refs + 2u * i);
        u32 base = i * 4u;
        if (px != 0xFFu) {
            u32 dx = px - x;
            u32 dy = ew_r8(ewram, refs + 2u * i + 1u) - y;
            out->local[base + 2u] = dx;
            out->local[base + 3u] = dy;
            out->written[base + 2u] = out->written[base + 3u] = 1u;
            out->local[base] = abs_u32(dx);
            out->local[base + 1u] = abs_u32(dy);
        }
    }
    {
        s32 ady0 = (s32)out->local[1], ady1 = (s32)out->local[5];
        out->sel = 0u;
        out->none = (ady0 == 0xFF && ady1 == 0xFF) ? 1u : 0u;
        if (ady0 > ady1 || (ady0 == ady1 && (s32)out->local[0] >= (s32)out->local[4])) {
            out->sel = 0x10u;
        }
    }
}

/* 0x0800EDE6..0x0800EDFA: [hist+2] = -(AB88) * dx, [hist+3] = dy of the winner */
void RomGbaChipHistFlushSelect(u8 *ewram, u32 actorAddr, const struct RomChipHistPlan *plan) {
    u32 side = ew_r8(ewram, actorAddr + 0x16u);
    u32 hist = HIST_BUF + side * 16u;
    u32 w = plan->sel >> 2;
    u32 sign = 2u * side - 1u; /* -(sub_0800AB88()) */

    ew_w8(ewram, hist + 2u, plan->local[w + 2u]);
    ew_w8(ewram, hist + 3u, plan->local[w + 3u]);
    ew_w8(ewram, hist + 2u, (u32)((s32)(s8)ew_r8(ewram, hist + 2u) * (s32)sign));
}

/* 0x0800EE18..0x0800EE28: empty the history and the two reference pairs */
void RomGbaChipHistFlushReset(u8 *ewram, u32 actorAddr) {
    u32 side = ew_r8(ewram, actorAddr + 0x16u);
    u32 hist = HIST_BUF + side * 16u;
    u32 refs = HIST_REFS + side * 12u;
    u32 i;

    ew_w16(ewram, hist, 0u);
    for (i = 4u; i < 16u; i += 4u) {
        ew_w32(ewram, hist + i, 0xFFFFFFFFu);
    }
    for (i = 0u; i < 12u; i += 4u) {
        ew_w32(ewram, refs + i, 0xFFFFFFFFu);
    }
}

/* 0x0801F408..0x0801F44C: after a match of `len` chips at hand position
 * `start` (entry address `at`, `rest` = chips from there to the end), moves
 * the later entries down behind the result and empties the tail. The asm
 * subtracts start and len from rest to count the entries that still exist,
 * so a match that does not start the hand also drops `start` of them. */
void RomGbaPaCollapse(u8 *ewram, u32 at, u32 rest, u32 len, u32 start) {
    s32 left = (s32)(rest - start - len);
    u32 src = at + 2u * len;
    u32 dst = at + 2u;
    u32 n = rest;

    do {
        if (left >= 0) {
            ew_w16(ewram, dst + 0x0Cu, ew_r16(ewram, src + 0x0Cu));
            ew_w16(ewram, dst + 0x24u, ew_r16(ewram, src + 0x24u));
            ew_w16(ewram, dst + 0x30u, ew_r16(ewram, src + 0x30u));
            ew_w16(ewram, dst + 0x3Cu, ew_r16(ewram, src + 0x3Cu));
            ew_w16(ewram, dst, ew_r16(ewram, src));
        } else {
            ew_w16(ewram, dst + 0x0Cu, 0u);
            ew_w16(ewram, dst + 0x24u, 0u);
            ew_w16(ewram, dst + 0x30u, 0u);
            ew_w16(ewram, dst + 0x3Cu, 0u);
            ew_w16(ewram, dst, 0xFFFFu);
        }
        --left;
        src += 2u;
        dst += 2u;
    } while (--n != 0u);
}
