/*
 * cprep94: Graphics loads and collision geometry (ROM-traced EWRAM + callback C).
 * Covers 23 ROM functions from asm/code_02.s (0x08025318..0x080275F8 RS; BM = RS + 4).
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static inline s32 asr32(u32 v, u32 shift) {
    if (shift == 0u) return (s32)v;
    if (shift >= 32u) return (v & 0x80000000u) ? -1 : 0;
    if (v & 0x80000000u) {
        return (s32)((v >> shift) | (~0u << (32u - shift)));
    }
    return (s32)(v >> shift);
}

static inline u32 mem_r8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram != NULL && ew_ok(addr, 1u, 1u)) {
        return ew_r8(ewram, addr);
    }
    if (rom != NULL && addr >= ROM_BASE && (addr - ROM_BASE) < romSize) {
        return rom[addr - ROM_BASE];
    }
    return 0u;
}

static inline u32 mem_r16(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram != NULL && ew_ok(addr, 2u, 1u)) {
        return ew_r8(ewram, addr) | (ew_r8(ewram, addr + 1u) << 8);
    }
    if (rom != NULL && addr >= ROM_BASE && (addr - ROM_BASE) + 2u <= romSize) {
        u32 off = addr - ROM_BASE;
        return (u32)rom[off] | ((u32)rom[off + 1u] << 8);
    }
    return 0u;
}

static inline u32 mem_r32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram != NULL && ew_ok(addr, 4u, 1u)) {
        return ew_r8(ewram, addr)
             | (ew_r8(ewram, addr + 1u) << 8)
             | (ew_r8(ewram, addr + 2u) << 16)
             | (ew_r8(ewram, addr + 3u) << 24);
    }
    if (rom != NULL && addr >= ROM_BASE && (addr - ROM_BASE) + 4u <= romSize) {
        u32 off = addr - ROM_BASE;
        return (u32)rom[off]
             | ((u32)rom[off + 1u] << 8)
             | ((u32)rom[off + 2u] << 16)
             | ((u32)rom[off + 3u] << 24);
    }
    return 0u;
}

/* 1. RS 0x08025318, BM 0x0802531C: Zero-fills 0x28 bytes at 0x0200B220 via 0x08000938. */
void RomGbaMapWorkClear28Cb(const struct RomGbaMapWorkClear28Calls *calls, void *ctx) {
    if (calls != NULL && calls->zeroFillByWord != NULL) {
        calls->zeroFillByWord(ctx, 0x0200B220u, 0x28u);
    }
}

/* 2. RS 0x080256C0, BM 0x080256C4: Title/link wait-advance tick. */
void RomGbaTextWaitAdvanceTickCb(u8 *ewram, u32 r5,
                                 const struct RomGbaTextWaitAdvanceTickCalls *calls, void *ctx) {
    u32 val;
    if (ewram == NULL || !ew_ok(r5, 0x1Au, 1u)) return;
    if (ew_r8(ewram, r5 + 0x10u) != 0u) {
        if (calls != NULL && calls->readStatus41394 != NULL) {
            (void)calls->readStatus41394(ctx);
        }
        return;
    }
    val = ew_r8(ewram, r5 + 0x19u);
    if (val != 0u) {
        val = (val - 1u) & 0xFFu;
        ew_w8(ewram, r5 + 0x19u, val);
        if (val != 0u) return;
        if (calls != NULL && calls->onTimerZero3B304 != NULL) {
            calls->onTimerZero3B304(ctx);
        }
    }
    val = (calls != NULL && calls->readStatus41394 != NULL) ? calls->readStatus41394(ctx) : 0x80u;
    if (val == 0u) {
        ew_w8(ewram, r5 + 0x10u, 1u);
    } else if (val == 0x80u) {
        return;
    }
    ew_w8(ewram, r5 + 0x19u, 0xF0u);
    if (calls != NULL && calls->onResetDelay110C08 != NULL) {
        calls->onResetDelay110C08(ctx);
    }
}

/* 3. RS 0x080259B0, BM 0x080259B4: Walks zero-ended graphics load list + dstList. */
void RomGbaGraphicsLoadListCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 listAddr, u32 dstListAddr, u32 workBufAddr,
                              const struct RomGbaGraphicsLoadListCalls *calls, void *ctx) {
    u32 r6 = listAddr;
    u32 r7 = dstListAddr;
    u32 r5 = workBufAddr;
    u32 r4 = 0u;
    for (;;) {
        u32 r0 = mem_r32(ewram, rom, romSize, r6 + r4);
        u32 r1;
        u32 r2;
        if (r0 == 0u) break;
        if ((r0 & 0x80000000u) != 0u) {
            r0 &= 0x7FFFFFFFu;
            r1 = mem_r32(ewram, rom, romSize, r7 + r4);
            if (r1 != 0u) {
                r6 += 4u;
                r2 = mem_r32(ewram, rom, romSize, r6 + r4);
                if (calls != NULL && calls->copyByEightWords != NULL) {
                    calls->copyByEightWords(ctx, r0, r1, r2);
                }
            }
        } else {
            if (calls != NULL && calls->lz77UncompVram != NULL) {
                calls->lz77UncompVram(ctx, r0, r5);
            }
            r2 = mem_r32(ewram, rom, romSize, r5);
            r0 = r5 + 4u;
            r1 = mem_r32(ewram, rom, romSize, r7 + r4);
            if (r1 != 0u) {
                r2 = (r2 >> 12) << 4;
                if (calls != NULL && calls->copyByEightWords != NULL) {
                    calls->copyByEightWords(ctx, r0, r1, r2);
                }
            }
        }
        r4 += 4u;
    }
}

/* Shared body RS 0x08025A22 (BM 0x08025A26) for 0x08025A0A and 0x08025A14. */
static void sprite_load_tile_run_body(const u8 *rom, u32 romSize,
                                      u32 x, u32 y, u32 recAddr, u32 palOff,
                                      const struct RomGbaSpriteLoadBySlotCalls *calls, void *ctx) {
    u8 sp0 = (u8)x;
    u8 sp1 = (u8)y;
    u16 sp2 = (u16)mem_r16(NULL, rom, romSize, recAddr + 2u);
    u8 sp4 = (u8)palOff;
    u8 sp5 = 0u;
    u32 r5 = 0u;
    u32 r6 = x;
    u32 count = mem_r8(NULL, rom, romSize, recAddr);
    u32 wideFlag = mem_r8(NULL, rom, romSize, recAddr + 1u);
    u32 palBase = mem_r8(NULL, rom, romSize, recAddr + 4u);
    u32 row2Delta = mem_r8(NULL, rom, romSize, recAddr + 5u);

    for (;;) {
        u32 a0 = (r6 << 16) | (u32)sp1;
        u32 a1 = (u32)sp2;
        if (wideFlag != 0u) {
            a0 |= 0x8000u;
            a1 += r5;
        } else {
            if ((s32)(count - r5) >= 2) {
                a0 |= 0x4000u;
                r5 += 1u;
                a1 -= 1u;
                r6 += 8u;
            }
        }
        a1 += r5;
        a1 |= ((palBase + (u32)sp4) << 12);
        if (calls != NULL && calls->queueOam25C84 != NULL) {
            calls->queueOam25C84(ctx, a0, a1, 0u, 0u);
        }
        r6 += 8u;
        r5 += 1u;
        if ((s32)r5 < (s32)count) {
            continue;
        }
        if (row2Delta != 0u && sp5 == 0u) {
            sp5 = 1u;
            sp2 = (u16)(sp2 + row2Delta);
            r5 = 0u;
            r6 = (u32)sp0;
            sp1 = (u8)(sp1 + 8u);
            continue;
        }
        break;
    }
}

/* 4. RS 0x08025A0A, BM 0x08025A0E: Queue title tile-run sprite by slot with palette offset.
 * tableAddr = 0x08025AB0 (RS) / 0x08025AB4 (BM). */
void RomGbaSpriteLoadBySlotCb(const u8 *rom, u32 romSize, u32 tableAddr,
                              u32 x, u32 y, u32 slot, u32 palOff,
                              const struct RomGbaSpriteLoadBySlotCalls *calls, void *ctx) {
    u32 recAddr = mem_r32(NULL, rom, romSize, tableAddr + (slot << 2));
    sprite_load_tile_run_body(rom, romSize, x, y, recAddr, palOff, calls, ctx);
}

/* 5. RS 0x08025A14, BM 0x08025A18: Same as 0x08025A0A with palOff = 0. */
void RomGbaSpriteLoadBySlotNoOffsetCb(const u8 *rom, u32 romSize, u32 tableAddr,
                                      u32 x, u32 y, u32 slot,
                                      const struct RomGbaSpriteLoadBySlotCalls *calls, void *ctx) {
    u32 recAddr = mem_r32(NULL, rom, romSize, tableAddr + (slot << 2));
    sprite_load_tile_run_body(rom, romSize, x, y, recAddr, 0u, calls, ctx);
}

/* 6. RS 0x08025C10, BM 0x08025C14: Reset sprite slot pool (entry index 1 of dat_08025C50).
 * tableAddr = 0x08025C50 (RS) / 0x08025C54 (BM). */
void RomGbaSpriteSlotPoolResetCb(const u8 *rom, u32 romSize, u32 tableAddr,
                                 const struct RomGbaSpriteSlotPoolResetCalls *calls, void *ctx) {
    u32 rangeTableAddr = mem_r32(NULL, rom, romSize, tableAddr + 4u);
    u32 i;
    if (calls != NULL && calls->copyWords != NULL) {
        calls->copyWords(ctx, rangeTableAddr, 0x03003670u, 0x20u);
    }
    for (i = 0u; i < 4u; i++) {
        u32 dst = mem_r32(NULL, rom, romSize, rangeTableAddr + i * 8u);
        u32 len = mem_r32(NULL, rom, romSize, rangeTableAddr + i * 8u + 4u);
        if (calls != NULL && calls->wordFill != NULL) {
            calls->wordFill(ctx, dst, len, 0xFFFFFFFFu);
        }
    }
    if (calls != NULL && calls->zeroFillByEightWords != NULL) {
        calls->zeroFillByEightWords(ctx, 0x03002240u, 0x400u);
    }
    if (calls != NULL && calls->writeIwram32 != NULL) {
        calls->writeIwram32(ctx, 0x03002A40u, 0u);
    }
}

/* 7. RS 0x08026A8A, BM 0x08026A8E: Push map tile entry to queue at 0x0200AD30.
 * Preserves r0, r4, r5, r7. Returns 1 if pushed, 0 if skipped. */
u32 RomGbaMapTileQueuePush(u8 *ewram, s32 x, s32 y) {
    const u32 base = 0x0200AD30u;
    s32 tx;
    s32 ty;
    u32 h2;
    u32 w2;
    u32 tileIdx;
    u32 cnt;
    u32 entryAddr;

    if (ewram == NULL || !ew_ok(base, 0x118u, 4u)) return 0u;
    tx = asr32((u32)x, 3u);
    ty = asr32((u32)y, 3u);
    h2 = ew_r8(ewram, base + 9u) >> 1;
    ty += (s32)h2;
    w2 = ew_r8(ewram, base + 8u) >> 1;
    tx += (s32)w2;
    tileIdx = (u32)(ty * (s32)(w2 << 1) + tx);
    if (ew_r16(ewram, base + 6u) == tileIdx) {
        return 0u;
    }
    cnt = ew_r8(ewram, base + 0xAu);
    if ((s32)(cnt + 1u) >= 0x10) {
        return 0u;
    }
    ew_w16(ewram, base + 6u, tileIdx);
    ew_w8(ewram, base + 0xAu, cnt + 1u);
    ew_w32(ewram, base + 0x14u, ew_r32(ewram, base + 0x14u) + 0x10u);
    entryAddr = base + 0x18u + cnt * 0x10u;
    ew_w16(ewram, entryAddr, tileIdx);
    ew_w32(ewram, entryAddr + 4u, (u32)x & ~7u);
    ew_w32(ewram, entryAddr + 8u, (u32)y & ~7u);
    return 1u;
}

/* Shared body for 0x08026AFC, 0x08026B74 (invert=0) and 0x08026BEC, 0x08026C64 (invert=1). */
static void col_clip_segment_common(const u8 *ewram, u32 edgeAddr,
                                    s32 r2, s32 r3, s32 r4, s32 r5, u32 r6Mode,
                                    u8 invertCmp,
                                    const struct RomGbaColClipSegmentCalls *calls, void *ctx,
                                    s32 *outR0, s32 *outR1) {
    s32 dx;
    s32 dy;
    s32 c;
    s32 e0;
    s32 e1;
    s32 val;
    s32 q1;
    s32 q2;
    s32 pushY;
    s32 pushX;

    if (outR0 != NULL) *outR0 = 0;
    if (outR1 != NULL) *outR1 = 0;
    if (ewram == NULL || !ew_ok(edgeAddr, 0x14u, 4u)) return;

    dy = r5 - r4;
    dx = r2 - r3;
    c = (s32)((u32)(r4 * r3) - (u32)(r5 * r2));
    e0 = (s32)ew_r32(ewram, edgeAddr);
    e1 = (s32)ew_r32(ewram, edgeAddr + 4u);
    val = (s32)((u32)c + (u32)(dy * e0 + dx * e1));
    if (invertCmp == 0u) {
        if (val >= 0) return;
    } else {
        if (val <= 0) return;
    }
    if (r6Mode != 1u) {
        s32 e3 = (s32)ew_r32(ewram, edgeAddr + 0xCu);
        s32 e4 = (s32)ew_r32(ewram, edgeAddr + 0x10u);
        s32 val2 = (s32)((u32)c + (u32)(dy * e3 + dx * e4));
        if (invertCmp == 0u) {
            if (val2 < 0) return;
        } else {
            if (val2 > 0) return;
        }
    }

    {
        s32 num1 = -(s32)((u32)(dy * (s32)ew_r32(ewram, edgeAddr)) + (u32)c);
        q1 = (calls != NULL && calls->divideBySub != NULL)
             ? calls->divideBySub(ctx, num1, dx) : 0;
        pushY = q1 - (s32)ew_r32(ewram, edgeAddr + 4u);
    }
    {
        s32 num2 = -(s32)((u32)(dx * (s32)ew_r32(ewram, edgeAddr + 4u)) + (u32)c);
        q2 = (calls != NULL && calls->divideBySub != NULL)
             ? calls->divideBySub(ctx, num2, dy) : 0;
        pushX = q2 - (s32)ew_r32(ewram, edgeAddr);
    }
    if (outR0 != NULL) *outR0 = pushX;
    if (outR1 != NULL) *outR1 = pushY;
}

/* 8. RS 0x08026AFC, BM 0x08026B00 */
void RomGbaColClipSegmentACb(const u8 *ewram, u32 edgeAddr,
                             s32 r2, s32 r3, s32 r4, s32 r5, u32 r6Mode,
                             const struct RomGbaColClipSegmentCalls *calls, void *ctx,
                             s32 *outR0, s32 *outR1) {
    col_clip_segment_common(ewram, edgeAddr, r2, r3, r4, r5, r6Mode, 0u, calls, ctx, outR0, outR1);
}

/* 9. RS 0x08026B74, BM 0x08026B78 (identical asm to 0x08026AFC) */
void RomGbaColClipSegmentBCb(const u8 *ewram, u32 edgeAddr,
                             s32 r2, s32 r3, s32 r4, s32 r5, u32 r6Mode,
                             const struct RomGbaColClipSegmentCalls *calls, void *ctx,
                             s32 *outR0, s32 *outR1) {
    col_clip_segment_common(ewram, edgeAddr, r2, r3, r4, r5, r6Mode, 0u, calls, ctx, outR0, outR1);
}

/* 10. RS 0x08026BEC, BM 0x08026BF0 (inverted <= 0 / > 0 comparison) */
void RomGbaColClipSegmentCCb(const u8 *ewram, u32 edgeAddr,
                             s32 r2, s32 r3, s32 r4, s32 r5, u32 r6Mode,
                             const struct RomGbaColClipSegmentCalls *calls, void *ctx,
                             s32 *outR0, s32 *outR1) {
    col_clip_segment_common(ewram, edgeAddr, r2, r3, r4, r5, r6Mode, 1u, calls, ctx, outR0, outR1);
}

/* 11. RS 0x08026C64, BM 0x08026C68 (identical asm to 0x08026BEC) */
void RomGbaColClipSegmentDCb(const u8 *ewram, u32 edgeAddr,
                             s32 r2, s32 r3, s32 r4, s32 r5, u32 r6Mode,
                             const struct RomGbaColClipSegmentCalls *calls, void *ctx,
                             s32 *outR0, s32 *outR1) {
    col_clip_segment_common(ewram, edgeAddr, r2, r3, r4, r5, r6Mode, 1u, calls, ctx, outR0, outR1);
}

/* 12. RS 0x08026D30, BM 0x08026D34: Sign-aware divide by repeated subtraction.
 * Returns r7 (quotient); writes r6 (remainder with quotient's sign) to *outRem if non-null. */
s32 RomGbaColDivideBySubtraction(s32 dividend, s32 divisor, s32 *outRem) {
    u32 q = 0u;
    u32 neg = 0u;
    u32 a = (u32)dividend;
    u32 b = (u32)divisor;

    if (b != 0u) {
        if ((s32)a < 0) {
            a = 0u - a;
            neg = ~neg;
        }
        if ((s32)b < 0) {
            b = 0u - b;
            neg = ~neg;
        }
        while ((s32)a >= (s32)b) {
            a -= b;
            q += 1u;
        }
    }
    if (neg != 0u) {
        q = 0u - q;
        a = 0u - a;
    }
    if (outRem != NULL) {
        *outRem = (s32)a;
    }
    return (s32)q;
}

/* 13. RS 0x08026DD4, BM 0x08026DD8: Project 16.16 pos & prev pos relative to [r5+0x10].
 * Returns r7 (last stored word [outAddr+0x10]). */
s32 RomGbaColRecordProject(u8 *ewram, u32 outAddr, u32 r5, u32 r6) {
    u32 boxAddr;
    s32 bx;
    s32 by;
    s32 v0;
    s32 v1;
    s32 v2;
    s32 v3;

    if (ewram == NULL || !ew_ok(r5 + 0x10u, 4u, 4u) ||
        !ew_ok(outAddr, 0x20u, 4u) || !ew_ok(r6, 0x14u, 4u)) {
        return 0;
    }
    boxAddr = ew_r32(ewram, r5 + 0x10u);
    if (!ew_ok(boxAddr, 0xCu, 4u)) return 0;

    bx = (s32)(ew_r32(ewram, boxAddr + 4u) << 2);
    by = (s32)(ew_r32(ewram, boxAddr + 8u) << 2);

    v0 = asr32(ew_r32(ewram, r6) + ew_r32(ewram, outAddr + 0x18u), 14u) - bx;
    ew_w32(ewram, outAddr, (u32)v0);

    v1 = asr32(ew_r32(ewram, r6 + 4u) + ew_r32(ewram, outAddr + 0x1Cu), 14u) - by;
    ew_w32(ewram, outAddr + 4u, (u32)v1);

    v2 = asr32(ew_r32(ewram, r6 + 0xCu), 14u) - bx;
    ew_w32(ewram, outAddr + 0xCu, (u32)v2);

    v3 = asr32(ew_r32(ewram, r6 + 0x10u), 14u) - by;
    ew_w32(ewram, outAddr + 0x10u, (u32)v3);

    return v3;
}

/* 14. RS 0x08026E0A, BM 0x08026E0E: Zeroes delta at 0x02010C18/1C and calls 0x08026DD4. */
s32 RomGbaColProjectNoDeltaCb(u8 *ewram, u32 r0Src, u32 r5,
                              const struct RomGbaColProjectDeltaCalls *calls, void *ctx) {
    const u32 outAddr = 0x02010C00u;
    if (ewram == NULL || !ew_ok(outAddr, 0x20u, 4u)) return 0;
    ew_w32(ewram, outAddr + 0x18u, 0u);
    ew_w32(ewram, outAddr + 0x1Cu, 0u);
    if (calls != NULL && calls->colRecordProject != NULL) {
        return calls->colRecordProject(ctx, outAddr, r5, r0Src);
    }
    return 0;
}

/* 15. RS 0x08026E1E, BM 0x08026E22: Keeps delta only if dx > 0 && dy > 0 && dx == dy. */
s32 RomGbaColProjectDiagonalPositiveCb(u8 *ewram, u32 r0Src, u32 r5,
                                       const struct RomGbaColProjectDeltaCalls *calls, void *ctx) {
    const u32 outAddr = 0x02010C00u;
    s32 dx;
    s32 dy;
    if (ewram == NULL || !ew_ok(outAddr, 0x20u, 4u) || !ew_ok(r0Src, 0x14u, 4u)) return 0;
    dx = (s32)(ew_r32(ewram, r0Src) - ew_r32(ewram, r0Src + 0xCu));
    ew_w32(ewram, outAddr + 0x18u, (u32)dx);
    dy = (s32)(ew_r32(ewram, r0Src + 4u) - ew_r32(ewram, r0Src + 0x10u));
    ew_w32(ewram, outAddr + 0x1Cu, (u32)dy);
    if (dx > 0 && dy > 0 && dx == dy) {
        ew_w32(ewram, outAddr + 0x18u, (u32)dx);
        ew_w32(ewram, outAddr + 0x1Cu, (u32)dy);
    } else {
        ew_w32(ewram, outAddr + 0x18u, 0u);
        ew_w32(ewram, outAddr + 0x1Cu, 0u);
    }
    if (calls != NULL && calls->colRecordProject != NULL) {
        return calls->colRecordProject(ctx, outAddr, r5, r0Src);
    }
    return 0;
}

/* 16. RS 0x08026E5E, BM 0x08026E62: Keeps delta only if dx < 0 && dy < 0 && dx == dy. */
s32 RomGbaColProjectDiagonalNegativeCb(u8 *ewram, u32 r0Src, u32 r5,
                                       const struct RomGbaColProjectDeltaCalls *calls, void *ctx) {
    const u32 outAddr = 0x02010C00u;
    s32 dx;
    s32 dy;
    if (ewram == NULL || !ew_ok(outAddr, 0x20u, 4u) || !ew_ok(r0Src, 0x14u, 4u)) return 0;
    dx = (s32)(ew_r32(ewram, r0Src) - ew_r32(ewram, r0Src + 0xCu));
    ew_w32(ewram, outAddr + 0x18u, (u32)dx);
    dy = (s32)(ew_r32(ewram, r0Src + 4u) - ew_r32(ewram, r0Src + 0x10u));
    ew_w32(ewram, outAddr + 0x1Cu, (u32)dy);
    if (dx < 0 && dy < 0 && dx == dy) {
        ew_w32(ewram, outAddr + 0x18u, (u32)dx);
        ew_w32(ewram, outAddr + 0x1Cu, (u32)dy);
    } else {
        ew_w32(ewram, outAddr + 0x18u, 0u);
        ew_w32(ewram, outAddr + 0x1Cu, 0u);
    }
    if (calls != NULL && calls->colRecordProject != NULL) {
        return calls->colRecordProject(ctx, outAddr, r5, r0Src);
    }
    return 0;
}

/* 17. RS 0x08026E9E, BM 0x08026EA2: Keeps delta only if dx == 0 || dy == 0. */
s32 RomGbaColProjectAxisOnlyCb(u8 *ewram, u32 r0Src, u32 r5,
                               const struct RomGbaColProjectDeltaCalls *calls, void *ctx) {
    const u32 outAddr = 0x02010C00u;
    s32 dx;
    s32 dy;
    if (ewram == NULL || !ew_ok(outAddr, 0x20u, 4u) || !ew_ok(r0Src, 0x14u, 4u)) return 0;
    dx = (s32)(ew_r32(ewram, r0Src) - ew_r32(ewram, r0Src + 0xCu));
    ew_w32(ewram, outAddr + 0x18u, (u32)dx);
    dy = (s32)(ew_r32(ewram, r0Src + 4u) - ew_r32(ewram, r0Src + 0x10u));
    ew_w32(ewram, outAddr + 0x1Cu, (u32)dy);
    if (dx == 0 || dy == 0) {
        ew_w32(ewram, outAddr + 0x18u, (u32)dx);
        ew_w32(ewram, outAddr + 0x1Cu, (u32)dy);
    } else {
        ew_w32(ewram, outAddr + 0x18u, 0u);
        ew_w32(ewram, outAddr + 0x1Cu, 0u);
    }
    if (calls != NULL && calls->colRecordProject != NULL) {
        return calls->colRecordProject(ctx, outAddr, r5, r0Src);
    }
    return 0;
}

static s32 col_edge_eval(const u8 *ewram, u32 edgeAddr, s32 r2, s32 r3, s32 r4, s32 r5) {
    s32 dy = r5 - r4;
    s32 dx = r2 - r3;
    s32 c = (s32)((u32)(r4 * r3) - (u32)(r5 * r2));
    s32 e0 = (s32)ew_r32(ewram, edgeAddr);
    s32 e1 = (s32)ew_r32(ewram, edgeAddr + 4u);
    return (s32)((u32)c + (u32)(dy * e0 + dx * e1));
}

/* 18. RS 0x08027258, BM 0x0802725C */
u32 RomGbaColEdgeTestLtA(const u8 *ewram, u32 edgeAddr, s32 r2, s32 r3, s32 r4, s32 r5) {
    if (ewram == NULL || !ew_ok(edgeAddr, 8u, 4u)) return 0u;
    return (col_edge_eval(ewram, edgeAddr, r2, r3, r4, r5) < 0) ? 1u : 0u;
}

/* 19. RS 0x0802727C, BM 0x08027280 (identical to 0x08027258) */
u32 RomGbaColEdgeTestLtB(const u8 *ewram, u32 edgeAddr, s32 r2, s32 r3, s32 r4, s32 r5) {
    if (ewram == NULL || !ew_ok(edgeAddr, 8u, 4u)) return 0u;
    return (col_edge_eval(ewram, edgeAddr, r2, r3, r4, r5) < 0) ? 1u : 0u;
}

/* 20. RS 0x080272A0, BM 0x080272A4 */
u32 RomGbaColEdgeTestGtA(const u8 *ewram, u32 edgeAddr, s32 r2, s32 r3, s32 r4, s32 r5) {
    if (ewram == NULL || !ew_ok(edgeAddr, 8u, 4u)) return 0u;
    return (col_edge_eval(ewram, edgeAddr, r2, r3, r4, r5) > 0) ? 1u : 0u;
}

/* 21. RS 0x080272C4, BM 0x080272C8 (identical to 0x080272A0) */
u32 RomGbaColEdgeTestGtB(const u8 *ewram, u32 edgeAddr, s32 r2, s32 r3, s32 r4, s32 r5) {
    if (ewram == NULL || !ew_ok(edgeAddr, 8u, 4u)) return 0u;
    return (col_edge_eval(ewram, edgeAddr, r2, r3, r4, r5) > 0) ? 1u : 0u;
}

/* 22. RS 0x08027448, BM 0x0802744C: Read shape record bytes from [0x0200A100+0x14].
 * Returns r0 (signed byte +0); fills out (r0, r1 if mode==1, r3, r5=0x0200A100). */
s32 RomGbaColShapeRead(const u8 *ewram, const u8 *rom, u32 romSize, u32 mode,
                       struct RomGbaColShapeReadOut *out) {
    const u32 base = 0x0200A100u;
    u32 recAddr;
    s32 b0;
    u32 b1;
    u32 b2 = 0u;

    if (ewram == NULL || !ew_ok(base + 0x14u, 4u, 4u)) {
        if (out != NULL) {
            out->r0 = 0;
            out->r1 = 0u;
            out->r3 = 0u;
            out->r5 = base;
        }
        return 0;
    }
    recAddr = ew_r32(ewram, base + 0x14u);
    b0 = (s32)(s8)mem_r8(ewram, rom, romSize, recAddr);
    b1 = mem_r8(ewram, rom, romSize, recAddr + 1u);
    if (mode == 1u) {
        b2 = mem_r8(ewram, rom, romSize, recAddr + 2u);
    }
    if (out != NULL) {
        out->r0 = b0;
        if (mode == 1u) {
            out->r1 = b2;
        }
        out->r3 = b1;
        out->r5 = base;
    }
    return b0;
}

/* 23. RS 0x080275F8, BM 0x080275FC: r5 = 0x0200D8C0; r0 = (mode == 1) ? 3 : 2. */
u32 RomGbaColModeSelect(u32 mode, u32 *outR5) {
    if (outR5 != NULL) {
        *outR5 = 0x0200D8C0u;
    }
    return (mode == 1u) ? 3u : 2u;
}
