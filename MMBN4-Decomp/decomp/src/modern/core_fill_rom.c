#include "core_ewram_rom.h"
#include <string.h>

/*
 * core_fill_rom.c (cprep62 Part A, code_00.s, RS == BM for all 5 functions)
 *
 * ROM-traced fill/copy helpers:
 *   - 0x0800090C: ZeroFillByByte       (leaf; preserves r0/r1/r2; size==0 wraps in asm -> decline)
 *   - 0x08000958: ZeroFillByEightWords (SWI_CpuFastSet 0x0811187C; preserves r0-r3)
 *   - 0x080009A8: CopyByEightWords     (SWI_CpuFastSet 0x0811187C; preserves r0-r3)
 *   - 0x080009BC: ByteFill             (leaf; leaves r1=0; size==0 wraps in asm -> decline)
 *   - 0x080009C4: HalfwordFill         (SWI_CpuSet 0x08111880; preserves r0-r3)
 */

/* 0x0800090C (RS == BM): ZeroFillByByte (returns 1 if handled in EWRAM, 0 to decline) */
u32 RomGbaZeroFillByByte(u8 *ewram, u32 dstAddr, u32 size)
{
    if (!ewram || size == 0u || !ew_ok(dstAddr, size, 1u)) {
        return 0u;
    }
    memset(ewram + (dstAddr - EW_BASE), 0, size);
    return 1u;
}

/* 0x080009BC (RS == BM): ByteFill (returns 1 if handled in EWRAM, 0 to decline; asm leaves r1=0) */
u32 RomGbaByteFill(u8 *ewram, u32 dstAddr, u32 size, u8 val)
{
    if (!ewram || size == 0u || !ew_ok(dstAddr, size, 1u)) {
        return 0u;
    }
    memset(ewram + (dstAddr - EW_BASE), (int)val, size);
    return 1u;
}

/* 0x08000958 (RS == BM): ZeroFillByEightWords — callback form for SWI_CpuFastSet (0x0811187C). */
void RomGbaZeroFillByEightWordsCb(u32 dstAddr, u32 size,
                                  void (*cpuFastSetFillFn)(void *ctx, u32 fillVal, u32 dstAddr, u32 ctrlWord),
                                  void *ctx)
{
    u32 ctrl = 0x01000000u | (size >> 2);
    if (cpuFastSetFillFn) {
        cpuFastSetFillFn(ctx, 0u, dstAddr, ctrl);
    }
}

/* 0x08000958 (RS == BM): ZeroFillByEightWords — EWRAM plain form (rounds word count up to 8-word multiple). */
u32 RomGbaZeroFillByEightWords(u8 *ewram, u32 dstAddr, u32 size)
{
    u32 words = (size >> 2) & 0x001FFFFFu;
    u32 roundedWords = (words + 7u) & ~7u;
    u32 bytes = roundedWords << 2;
    if (!ewram || (dstAddr & 3u) != 0u || (bytes > 0u && !ew_ok(dstAddr, bytes, 4u))) {
        return 0u;
    }
    if (bytes > 0u) {
        memset(ewram + (dstAddr - EW_BASE), 0, bytes);
    }
    return 1u;
}

/* 0x080009A8 (RS == BM): CopyByEightWords — callback form for SWI_CpuFastSet (0x0811187C). */
void RomGbaCopyByEightWordsCb(u32 srcAddr, u32 dstAddr, u32 size,
                              void (*cpuFastSetCopyFn)(void *ctx, u32 srcAddr, u32 dstAddr, u32 ctrlWord),
                              void *ctx)
{
    u32 ctrl = size >> 2;
    if (cpuFastSetCopyFn) {
        cpuFastSetCopyFn(ctx, srcAddr, dstAddr, ctrl);
    }
}

/* 0x080009A8 (RS == BM): CopyByEightWords — EWRAM/ROM plain form (rounds word count up to 8-word multiple). */
u32 RomGbaCopyByEightWords(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 srcAddr, u32 dstAddr, u32 size)
{
    u32 words = (size >> 2) & 0x001FFFFFu;
    u32 roundedWords = (words + 7u) & ~7u;
    u32 bytes = roundedWords << 2;
    const u8 *srcPtr = NULL;

    if (!ewram || (srcAddr & 3u) != 0u || (dstAddr & 3u) != 0u) {
        return 0u;
    }
    if (bytes == 0u) {
        return 1u;
    }
    if (!ew_ok(dstAddr, bytes, 4u)) {
        return 0u;
    }
    if (ew_ok(srcAddr, bytes, 4u)) {
        srcPtr = ewram + (srcAddr - EW_BASE);
    } else if (rom && srcAddr >= 0x08000000u && (srcAddr - 0x08000000u) + bytes <= romSize) {
        srcPtr = rom + (srcAddr - 0x08000000u);
    } else {
        return 0u;
    }
    memmove(ewram + (dstAddr - EW_BASE), srcPtr, bytes);
    return 1u;
}

/* 0x080009C4 (RS == BM): HalfwordFill — callback form for SWI_CpuSet (0x08111880). */
void RomGbaHalfwordFillCb(u32 dstAddr, u32 size, u16 val,
                          void (*cpuSetFillFn)(void *ctx, u32 fillVal, u32 dstAddr, u32 ctrlWord),
                          void *ctx)
{
    u32 ctrl = 0x01000000u | (size >> 1);
    if (cpuSetFillFn) {
        cpuSetFillFn(ctx, (u32)val, dstAddr, ctrl);
    }
}

/* 0x080009C4 (RS == BM): HalfwordFill — EWRAM plain form (fills size>>1 halfwords). */
u32 RomGbaHalfwordFill(u8 *ewram, u32 dstAddr, u32 size, u16 val)
{
    u32 count = (size >> 1) & 0x001FFFFFu;
    u32 bytes = count << 1;
    u32 i;
    if (!ewram || (dstAddr & 1u) != 0u || (bytes > 0u && !ew_ok(dstAddr, bytes, 2u))) {
        return 0u;
    }
    for (i = 0u; i < count; i++) {
        ew_w16(ewram, dstAddr + (i << 1), val);
    }
    return 1u;
}
