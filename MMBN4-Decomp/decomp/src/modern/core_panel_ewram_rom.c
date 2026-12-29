/*
 * ROM-traced EWRAM + callback implementations of panel mutators, panel
 * collectors, random-panel pickers, and obstacle registry (cprep80, 18 functions).
 *
 * Every function traces its exact loads, stores, branches, BIOS svc #6, and
 * callee order to the RS/BM disassembly.
 */
#include "core_ewram_rom.h"

static inline u32 rom80_r8(const u8 *rom, u32 romSize, u32 off)
{
    return (rom && off < romSize) ? (u32)rom[off] : 0u;
}

static inline u32 rom80_r32(const u8 *rom, u32 romSize, u32 off)
{
    if (!rom || off + 4u > romSize) {
        return 0u;
    }
    return (u32)rom[off]
         | ((u32)rom[off + 1u] << 8)
         | ((u32)rom[off + 2u] << 16)
         | ((u32)rom[off + 3u] << 24);
}

static inline u32 gba_read8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr)
{
    if (addr >= 0x08000000u) {
        return rom80_r8(rom, romSize, addr - 0x08000000u);
    }
    if (ewram && ew_ok(addr, 1u, 1u)) {
        return ew_r8(ewram, addr);
    }
    return 0u;
}

/* RS=0x0800F734, BM=0x0800F734 (BN4_RANDOM_PANEL)
 * Calls: 0x08009FC4, 0x08001B16, svc #6.
 * Returns (col, row) in (r0, r1) via outCol/outRow (and returns col). */
u32 RomGbaBattlePickRandomPanelCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                  u32 *outCol, u32 *outRow,
                                  const struct RomGbaBattlePickRandomPanelCalls *calls,
                                  void *ctx)
{
    u8 buf[24];
    u32 side;
    u32 maskOff;
    u32 reqMask;
    u32 forbidMask;
    u32 count = 0u;
    u32 col = 0u;
    u32 row = 0u;
    if (!ewram || !ew_ok(r5, 0x17u, 1u)) {
        if (outCol) *outCol = 0u;
        if (outRow) *outRow = 0u;
        return 0u;
    }
    side = ew_r8(ewram, r5 + 0x16u);
    maskOff = 0x00F770u + (side << 3);
    reqMask = rom80_r32(rom, romSize, maskOff);
    forbidMask = rom80_r32(rom, romSize, maskOff + 4u);
    if (calls && calls->collectMatchingExcept) {
        count = calls->collectMatchingExcept(ctx, reqMask, forbidMask, r5, buf, 24u);
    }
    if (count != 0u) {
        u32 rng = (calls && calls->rngNext) ? calls->rngNext(ctx) : 0u;
        s32 rem = (calls && calls->biosDivRem)
            ? calls->biosDivRem(ctx, (s32)rng, (s32)count)
            : ((s32)rng % (s32)count);
        u32 idx = (rem >= 0 && (u32)rem < 24u) ? (u32)rem : 0u;
        u32 packed = buf[idx];
        col = packed & 7u;
        row = packed >> 4;
    } else {
        col = ew_r8(ewram, r5 + 0x12u);
        row = ew_r8(ewram, r5 + 0x13u);
    }
    if (outCol) *outCol = col;
    if (outRow) *outRow = row;
    return col;
}

/* RS=0x0800F83C, BM=0x0800F83C
 * Calls: 0x0800AB88, 0x08009EAC (loop), 0x08001B16, svc #6.
 * Returns col in r0 (0 if no panel matched); writes outCol/outRow. */
u32 RomGbaBattlePickRandomRelPatternCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                       u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5,
                                       u32 *outCol, u32 *outRow,
                                       const struct RomGbaBattlePickRandomRelPatternCalls *calls,
                                       void *ctx)
{
    u8 buf[24];
    s32 sign = 1;
    u32 count = 0u;
    u32 ptr = r4;
    u32 col = 0u;
    u32 row = 0u;
    u32 guard;
    if (calls && calls->actorFacingSign) {
        sign = calls->actorFacingSign(ctx, r5);
    }
    for (guard = 0u; guard < 64u; guard++) {
        s32 dx = (s32)(s8)gba_read8(ewram, rom, romSize, ptr);
        s32 dy;
        u32 c;
        u32 r;
        if (dx == 0x7f) {
            break;
        }
        c = (u32)(dx * sign + (s32)r0);
        dy = (s32)(s8)gba_read8(ewram, rom, romSize, ptr + 1u);
        r = (u32)(dy + (s32)r1);
        if (calls && calls->panelMatch && calls->panelMatch(ctx, c, r, r2, r3) != 0u) {
            if (count < 24u) {
                buf[count] = (u8)((c & 0xFFu) | ((r & 0xFFu) << 4));
            }
            count++;
        }
        ptr += 2u;
    }
    if (count != 0u) {
        u32 rng = (calls && calls->rngNext) ? calls->rngNext(ctx) : 0u;
        s32 rem = (calls && calls->biosDivRem)
            ? calls->biosDivRem(ctx, (s32)rng, (s32)count)
            : ((s32)rng % (s32)count);
        u32 idx = (rem >= 0 && (u32)rem < 24u) ? (u32)rem : 0u;
        u32 packed = buf[idx];
        col = packed & 7u;
        row = packed >> 4;
    }
    if (outCol) *outCol = col;
    if (outRow) *outRow = row;
    return col;
}

/* RS=0x08009FC4, BM=0x08009FC4
 * Calls: 0x08009A86 for row=3..1, col=6..1.
 * Returns count in r0. */
u32 RomGbaPanelCollectMatchingExceptCb(const u8 *ewram, u32 r2, u32 r3, u32 r5,
                                       u8 *outBuf, u32 outCap,
                                       const struct RomGbaPanelCollectMatchingExceptCalls *calls,
                                       void *ctx)
{
    u32 count = 0u;
    u32 row;
    u32 col;
    if (!ewram || !ew_ok(r5 + 0x12u, 2u, 1u)) {
        return 0u;
    }
    for (row = 3u; row != 0u; row--) {
        for (col = 6u; col != 0u; col--) {
            u32 flags = (calls && calls->panelFlagsGet)
                ? calls->panelFlagsGet(ctx, col, row) : 0u;
            if ((flags & r3) != 0u) {
                continue;
            }
            if ((flags & r2) != r2) {
                continue;
            }
            if (col == ew_r8(ewram, r5 + 0x12u) && row == ew_r8(ewram, r5 + 0x13u)) {
                continue;
            }
            if (outBuf && count < outCap) {
                outBuf[count] = (u8)((row << 4) | col);
            }
            count++;
        }
    }
    return count;
}

/* RS=0x0800A0A2, BM=0x0800A0A2
 * Calls: 0x08009EAC for row=1..3 (skipping skipRow), col=1..6.
 * Returns count in r0. */
u32 RomGbaPanelCollectExceptRowCb(u32 skipRow, u32 r2, u32 r3,
                                  u8 *outBuf, u32 outCap,
                                  const struct RomGbaPanelMatchCalls *calls,
                                  void *ctx)
{
    u32 count = 0u;
    u32 row;
    u32 col;
    for (row = 1u; row <= 3u; row++) {
        if (row == skipRow) {
            continue;
        }
        for (col = 1u; col <= 6u; col++) {
            if (calls && calls->panelMatch && calls->panelMatch(ctx, col, row, r2, r3) != 0u) {
                if (outBuf && count < outCap) {
                    outBuf[count] = (u8)((row << 4) | col);
                }
                count++;
            }
        }
    }
    return count;
}

/* RS=0x0800A0D8, BM=0x0800A0D8
 * Calls: 0x08009EAC for fixed col, row=1..3.
 * Returns count in r0. */
u32 RomGbaPanelCollectColCb(u32 col, u32 r2, u32 r3,
                            u8 *outBuf, u32 outCap,
                            const struct RomGbaPanelMatchCalls *calls,
                            void *ctx)
{
    u32 count = 0u;
    u32 row;
    for (row = 1u; row <= 3u; row++) {
        if (calls && calls->panelMatch && calls->panelMatch(ctx, col, row, r2, r3) != 0u) {
            if (outBuf && count < outCap) {
                outBuf[count] = (u8)((row << 4) | col);
            }
            count++;
        }
    }
    return count;
}

/* RS=0x0800A10E, BM=0x0800A10E
 * Calls: 0x08009EAC for fixed row, col=1..6.
 * Returns count in r0. */
u32 RomGbaPanelCollectRowCb(u32 row, u32 r2, u32 r3,
                            u8 *outBuf, u32 outCap,
                            const struct RomGbaPanelMatchCalls *calls,
                            void *ctx)
{
    u32 count = 0u;
    u32 col;
    for (col = 1u; col <= 6u; col++) {
        if (calls && calls->panelMatch && calls->panelMatch(ctx, col, row, r2, r3) != 0u) {
            if (outBuf && count < outCap) {
                outBuf[count] = (u8)((row << 4) | col);
            }
            count++;
        }
    }
    return count;
}

/* RS=0x0800A244, BM=0x0800A244 (BN4_FREE_PANELS)
 * Calls: 0x0800AB8A, 0x08009ABC, 0x08009EAC.
 * Returns count in r0. */
u32 RomGbaPanelCollectFrontlineOwnedCb(const u8 *ewram, u32 side, u32 r2, u32 r3,
                                       u8 *outBuf, u32 outCap,
                                       const struct RomGbaPanelCollectFrontlineOwnedCalls *calls,
                                       void *ctx)
{
    u32 count = 0u;
    s32 sign = (calls && calls->sideToFacingSign) ? calls->sideToFacingSign(ctx, side) : 1;
    s32 step = -sign;
    s32 startCol = 6 - 5 * (s32)side;
    u32 row;
    for (row = 1u; row <= 3u; row++) {
        s32 col = startCol;
        u32 guard;
        for (guard = 0u; guard < 16u; guard++) {
            u32 panelAddr = (calls && calls->panelGet)
                ? calls->panelGet(ctx, (u32)col, row) : 0u;
            if (panelAddr == 0u || !ewram || !ew_ok(panelAddr + 1u, 1u, 1u)) {
                break;
            }
            if (ew_r8(ewram, panelAddr + 1u) == side) {
                if (calls && calls->panelMatch
                    && calls->panelMatch(ctx, (u32)col, row, r2, r3) != 0u) {
                    if (outBuf && count < outCap) {
                        outBuf[count] = (u8)((row << 4) | ((u32)col & 0xFu));
                    }
                    count++;
                }
                break;
            }
            col += step;
        }
    }
    return count;
}

/* RS=0x08009AEC, BM=0x08009AEC (BN4_PANEL_CRACK)
 * Calls: 0x08009ABC(col, row), 0x08000560(0x95) on mutation.
 * Returns 1 if mutated, 0 otherwise. */
u32 RomGbaPanelCrackCb(u8 *ewram, u32 col, u32 row,
                       const struct RomGbaPanelMutCalls *calls, void *ctx)
{
    u32 panelAddr = (calls && calls->panelGet) ? calls->panelGet(ctx, col, row) : 0u;
    u32 flags;
    if (panelAddr == 0u || !ewram || !ew_ok(panelAddr, 8u, 4u)) {
        return 0u;
    }
    flags = ew_r32(ewram, panelAddr + 4u);
    if ((flags & 0x10u) == 0u || (flags & 0x20000u) != 0u) {
        return 0u;
    }
    if ((flags & 0x40u) == 0u) {
        flags = ((flags | 0x40u) & ~0x00023F0Fu) + 3u;
        ew_w32(ewram, panelAddr + 4u, flags);
        ew_w8(ewram, panelAddr, 3u);
        if (calls && calls->playSfx) {
            calls->playSfx(ctx, 0x95u);
        }
        return 1u;
    }
    if ((flags & 0x0F8A0080u) != 0u) {
        return 0u;
    }
    flags = (flags & ~0x00023F5Fu) + 1u;
    ew_w32(ewram, panelAddr + 4u, flags);
    ew_w8(ewram, panelAddr, 1u);
    if (calls && calls->playSfx) {
        calls->playSfx(ctx, 0x95u);
    }
    return 1u;
}

/* RS=0x08009BAC, BM=0x08009BAC (BN4_PANEL_BREAK_FREE)
 * Calls: 0x08009ABC(col, row), 0x08000560(0x95) on mutation.
 * Returns 1 if broken, 0 otherwise. */
u32 RomGbaPanelBreakFreeCb(u8 *ewram, u32 col, u32 row,
                           const struct RomGbaPanelMutCalls *calls, void *ctx)
{
    u32 panelAddr = (calls && calls->panelGet) ? calls->panelGet(ctx, col, row) : 0u;
    u32 flags;
    if (panelAddr == 0u || !ewram || !ew_ok(panelAddr, 8u, 4u)) {
        return 0u;
    }
    flags = ew_r32(ewram, panelAddr + 4u);
    if ((flags & 0x10u) == 0u || (flags & 0x20000u) != 0u || (flags & 0x0F8A0080u) != 0u) {
        return 0u;
    }
    flags = (flags & ~0x00023F5Fu) + 1u;
    ew_w32(ewram, panelAddr + 4u, flags);
    ew_w8(ewram, panelAddr, 1u);
    if (calls && calls->playSfx) {
        calls->playSfx(ctx, 0x95u);
    }
    return 1u;
}

/* RS=0x08009C4C, BM=0x08009C4C
 * Calls: 0x08009ABC(col, row), 0x08000560(0x95) on mutation.
 * Returns 1 if broken or cracked, 0 otherwise. */
u32 RomGbaPanelBreakOrCrackCb(u8 *ewram, u32 col, u32 row,
                              const struct RomGbaPanelMutCalls *calls, void *ctx)
{
    u32 panelAddr = (calls && calls->panelGet) ? calls->panelGet(ctx, col, row) : 0u;
    u32 flags;
    if (panelAddr == 0u || !ewram || !ew_ok(panelAddr, 8u, 4u)) {
        return 0u;
    }
    flags = ew_r32(ewram, panelAddr + 4u);
    if ((flags & 0x10u) == 0u || (flags & 0x20000u) != 0u) {
        return 0u;
    }
    if ((flags & 0x0F8A0080u) == 0u) {
        flags = (flags & ~0x00023F5Fu) + 1u;
        ew_w32(ewram, panelAddr + 4u, flags);
        ew_w8(ewram, panelAddr, 1u);
        if (calls && calls->playSfx) {
            calls->playSfx(ctx, 0x95u);
        }
        return 1u;
    }
    flags = ((flags | 0x40u) & ~0x00023F0Fu) + 3u;
    ew_w32(ewram, panelAddr + 4u, flags);
    ew_w8(ewram, panelAddr, 3u);
    if (calls && calls->playSfx) {
        calls->playSfx(ctx, 0x95u);
    }
    return 1u;
}

/* RS=0x08009E00, BM=0x08009E00
 * Calls: 0x08009ABC(col, row), 0x08009ADC(col, row) if panel[0] != 0. */
void RomGbaPanelSetOwnerCb(u8 *ewram, u32 col, u32 row, u32 owner,
                           const struct RomGbaPanelSetOwnerCalls *calls, void *ctx)
{
    u32 panelAddr = (calls && calls->panelGet) ? calls->panelGet(ctx, col, row) : 0u;
    if (panelAddr == 0u || !ewram || !ew_ok(panelAddr, 0x12u, 2u)) {
        return;
    }
    if (ew_r8(ewram, panelAddr) != 0u) {
        ew_w8(ewram, panelAddr + 1u, owner);
        ew_w16(ewram, panelAddr + 0x10u, 0u);
        if (calls && calls->panelRefreshFlags) {
            calls->panelRefreshFlags(ctx, col, row);
        }
    }
}

/* RS=0x08009E38, BM=0x08009E38 (BN4_PANEL_BLINK_SET)
 * Updates 0x02037B36 + col + (row << 3) and +0x28. */
void RomGbaPanelBlinkSet(u8 *ewram, u32 col, u32 row, u32 r2, u32 r3)
{
    u32 addr = 0x02037B36u + col + (row << 3);
    u32 cur;
    if (!ewram || !ew_ok(addr, 0x29u, 1u)) {
        return;
    }
    cur = ew_r8(ewram, addr) & 0xF0u;
    ew_w8(ewram, addr, cur | (r2 | 0x80u));
    ew_w8(ewram, addr + 0x28u, r3 | 0x80u);
}

/* RS=0x08009E74, BM=0x08009E74
 * Clears bit 6 (0x40) at 0x02037B36 + col + (row << 3). */
void RomGbaPanelBlinkClearBit40(u8 *ewram, u32 col, u32 row)
{
    u32 addr = 0x02037B36u + col + (row << 3);
    if (!ewram || !ew_ok(addr, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, addr, ew_r8(ewram, addr) & ~0x40u);
}

/* RS=0x08009ECC, BM=0x08009ECC (BN4_ON_FLOOR)
 * Calls: 0x08009ED8([r5+0x12], [r5+0x13]). Returns r0 (0x10 or 0). */
u32 RomGbaActorOnFloorCb(const u8 *ewram, u32 r5,
                         const struct RomGbaActorOnFloorCalls *calls, void *ctx)
{
    u32 col;
    u32 row;
    if (!ewram || !ew_ok(r5 + 0x12u, 2u, 1u)) {
        return 0u;
    }
    col = ew_r8(ewram, r5 + 0x12u);
    row = ew_r8(ewram, r5 + 0x13u);
    return (calls && calls->panelIsFloor) ? calls->panelIsFloor(ctx, col, row) : 0u;
}

/* RS=0x08009EE4, BM=0x08009EE4
 * Calls: 0x08009EF6([[r5+0x54]+8], [[r5+0x54]+9], [[r5+0x54]+1], [r5+0x16]). */
void RomGbaActorApplyPanelPatternCb(const u8 *ewram, u32 r5,
                                    const struct RomGbaActorApplyPanelPatternCalls *calls,
                                    void *ctx)
{
    u32 sub;
    u32 col;
    u32 row;
    u32 patIdx;
    u32 side;
    if (!ewram || !ew_ok(r5, 0x58u, 4u)) {
        return;
    }
    sub = ew_r32(ewram, r5 + 0x54u);
    if (!ew_ok(sub, 0xau, 1u)) {
        return;
    }
    col = ew_r8(ewram, sub + 8u);
    row = ew_r8(ewram, sub + 9u);
    patIdx = ew_r8(ewram, sub + 1u);
    side = ew_r8(ewram, r5 + 0x16u);
    if (calls && calls->panelPattern) {
        calls->panelPattern(ctx, col, row, patIdx, side);
    }
}

/* RS=0x08009EF6, BM=0x08009EF6 (BN4_PANEL_PATTERN)
 * Reads dat_080125B0[patIdx] from ROM, calls 0x08009DA0(col, row) per entry. */
void RomGbaPanelPatternCb(const u8 *rom, u32 romSize,
                          u32 baseCol, u32 baseRow, u32 patIdx, u32 side,
                          const struct RomGbaPanelPatternCalls *calls, void *ctx)
{
    s32 sign = (side == 0u) ? 1 : -1;
    u32 patPtr = rom80_r32(rom, romSize, 0x0125B0u + (patIdx << 2));
    u32 patOff;
    u32 guard;
    if (patPtr < 0x08000000u) {
        return;
    }
    patOff = patPtr - 0x08000000u;
    for (guard = 0u; guard < 64u; guard++) {
        u32 b0 = rom80_r8(rom, romSize, patOff);
        s32 dx;
        s32 dy;
        if (b0 == 0x7fu) {
            break;
        }
        dx = (s32)(s8)b0;
        dy = (s32)(s8)rom80_r8(rom, romSize, patOff + 1u);
        if (calls && calls->panelApply08009DA0) {
            calls->panelApply08009DA0(ctx, (u32)((s32)baseCol + dx * sign),
                                      (u32)((s32)baseRow + dy));
        }
        patOff += 2u;
    }
}

/* RS=0x0800B230, BM=0x0800B230 (BN4_OBSTACLE_ADD)
 * Registers obstacle actor r0 for side r1, kind r2 (0=2-slot queue, !=0=1-slot). */
void RomGbaObstacleRegistryAdd(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2)
{
    u32 bState;
    u32 slotAddr;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return;
    }
    bState = ew_r32(ewram, slAddr + 0x18u);
    slotAddr = bState + r1 * 0xCu + (r2 << 3) + 0x68u;
    if (r2 == 0u) {
        u32 s0;
        u32 s1;
        if (!ew_ok(slotAddr, 8u, 4u)) {
            return;
        }
        s0 = ew_r32(ewram, slotAddr);
        s1 = ew_r32(ewram, slotAddr + 4u);
        if (s0 == 0u) {
            ew_w32(ewram, slotAddr, r0);
        } else if (s1 == 0u) {
            ew_w32(ewram, slotAddr + 4u, r0);
        } else {
            ew_w32(ewram, slotAddr, s1);
            ew_w32(ewram, slotAddr + 4u, r0);
            if (ew_ok(s0 + 0x24u, 2u, 2u)) {
                ew_w16(ewram, s0 + 0x24u, 0u);
            }
        }
    } else {
        u32 s0;
        if (!ew_ok(slotAddr, 4u, 4u)) {
            return;
        }
        s0 = ew_r32(ewram, slotAddr);
        ew_w32(ewram, slotAddr, r0);
        if (s0 != 0u && ew_ok(s0 + 0x24u, 2u, 2u)) {
            ew_w16(ewram, s0 + 0x24u, 0u);
        }
    }
}

/* RS=0x0800B272, BM=0x0800B272 (BN4_OBSTACLE_REMOVE)
 * Clears any of the 6 obstacle registry slots matching r5. */
void RomGbaObstacleRegistryRemove(u8 *ewram, u32 slAddr, u32 r5)
{
    u32 bState;
    u32 base;
    u32 i;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return;
    }
    bState = ew_r32(ewram, slAddr + 0x18u);
    base = bState + 0x68u;
    if (!ew_ok(base, 24u, 4u)) {
        return;
    }
    for (i = 0u; i < 6u; i++) {
        if (ew_r32(ewram, base + (i << 2)) == r5) {
            ew_w32(ewram, base + (i << 2), 0u);
        }
    }
}
