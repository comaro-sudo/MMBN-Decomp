/*
 * cprep107: Navi chip damage and menu sprite plates (asm/code_09.s).
 * ROM-traced EWRAM + callback implementations for 19 functions (17 C bodies;
 * 0x080F30B0, 0x080F3FE8, and 0x080F4400 share RomGbaNaviScaledDamageRecordCb).
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static int rom_ok(const u8 *rom, u32 romSize, u32 addr, u32 len) {
    return rom && addr >= ROM_BASE && len <= romSize && addr - ROM_BASE <= romSize - len;
}

static u32 rom_r8(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom_ok(rom, romSize, addr, 1u)) return 0u;
    return rom[addr - ROM_BASE];
}

static u32 rom_r16(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom_ok(rom, romSize, addr, 2u)) return 0u;
    {
        u32 o = addr - ROM_BASE;
        return (u32)rom[o] | ((u32)rom[o + 1u] << 8);
    }
}

static u32 rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom_ok(rom, romSize, addr, 4u)) return 0u;
    {
        u32 o = addr - ROM_BASE;
        return (u32)rom[o] | ((u32)rom[o + 1u] << 8)
             | ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
    }
}

static u32 read_ew_or_rom8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram && ew_ok(addr, 1u, 1u)) return ew_r8(ewram, addr);
    return rom_r8(rom, romSize, addr);
}

/* RS 0x080F2758 / BM 0x080F2764 (asm/code_09.s:5516)
 * When 1 < halfword [r7+0x10] <= (s32)r0, stores r1 at [r5+0x68]. */
void RomGbaNaviStoreInWindow(u8 *ewram, u32 r0, u32 r1, u32 r5, u32 r7) {
    s32 v;
    if (!ewram || !ew_ok(r7, 0x12u, 2u) || !ew_ok(r5, 0x6Cu, 4u)) return;
    v = (s32)ew_r16(ewram, r7 + 0x10u);
    if (v <= (s32)r0 && v > 1) {
        ew_w32(ewram, r5 + 0x68u, r1);
    }
}

/* RS 0x080F2768 / BM 0x080F2774 (asm/code_09.s:5529)
 * If [r5+0x6C] != 0: stores r0 at halfword [r7+0], calls 0x08012F82(0x40),
 * returns 0. Else returns 1. */
u32 RomGbaNaviWaitFlag40Cb(u8 *ewram, u32 r0, u32 r5, u32 r7,
                           const struct RomGbaNaviWaitFlag40Calls *calls, void *ctx) {
    if (!ewram || !ew_ok(r5, 0x70u, 4u)) return 1u;
    if (ew_r32(ewram, r5 + 0x6Cu) != 0u) {
        if (ew_ok(r7, 2u, 2u)) {
            ew_w16(ewram, r7, r0);
        }
        if (calls && calls->setStatusBits) {
            calls->setStatusBits(ctx, 0x40u);
        }
        return 0u;
    }
    return 1u;
}

/* RS 0x080F30B0 / BM 0x080F30BC (asm/code_09.s:6806) -> mulTab=0x080F30D8(+0xC BM), hiTab=0x080F30E4(+0xC BM)
 * RS 0x080F3FE8 / BM 0x080F3FF4 (asm/code_09.s:8917) -> mulTab=0x080F4014(+0xC BM), hiTab=0x080F4018(+0xC BM)
 * RS 0x080F4400 / BM 0x080F440C (asm/code_09.s:9504) -> mulTab=0x080F442C(+0xC BM), hiTab=0x080F442F(+0xC BM)
 * Shared body: fetches stat 0x25 via 0x0800D7CA, writes (stat*mulTab[r0])|(hiTab[r0]<<16)
 * to [[r5+0x58]+0x78]. Returns r0 = stored value. */
u32 RomGbaNaviScaledDamageRecordCb(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 r0, u32 r5, u32 mulTabAddr, u32 hiTabAddr,
                                   const struct RomGbaNaviScaledDamageRecordCalls *calls,
                                   void *ctx) {
    u32 stat, mulVal, hiVal, res;
    if (!ewram || !calls || !calls->getNaviByte) return 0u;
    stat = calls->getNaviByte(ctx, r0, 0x25u, r5);
    mulVal = rom_r8(rom, romSize, mulTabAddr + r0);
    hiVal = rom_r8(rom, romSize, hiTabAddr + r0);
    res = (stat * mulVal) | (hiVal << 16);
    if (ew_ok(r5, 0x5Cu, 4u)) {
        u32 rec = ew_r32(ewram, r5 + 0x58u) + 0x70u;
        if (ew_ok(rec, 0x0Cu, 4u)) {
            ew_w32(ewram, rec + 8u, res);
        }
    }
    return res;
}

/* RS 0x080F534C / BM 0x080F5358 (asm/code_09.s:11633)
 * Returns r1 = 0 if (s32)r0 <= 3, 1 if <= 6, else 2 (r0 unchanged in asm). */
u32 RomGbaThirdsIndex(s32 r0) {
    if (r0 <= 3) return 0u;
    if (r0 <= 6) return 1u;
    return 2u;
}

/* RS 0x080F5944 / BM 0x080F5950 (asm/code_09.s:12496)
 * If r2 == 0: picks random element of list[0..count-1] via 0x08001B16 and svc #6.
 * Else: filters elements whose 0x080F5924 result has bit 0, then picks random
 * matching element (or returns 0 if none match). */
u32 RomGbaPickFromListFilteredCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 listAddr, u32 count, u32 filterMode,
                                 const struct RomGbaPickFromListFilteredCalls *calls,
                                 void *ctx) {
    if (!calls || !calls->getPosRng || !calls->biosDivRem) return 0u;
    if (filterMode == 0u) {
        u32 rng = calls->getPosRng(ctx);
        u32 rem = calls->biosDivRem(ctx, rng, count);
        return read_ew_or_rom8(ewram, rom, romSize, listAddr + rem);
    }
    {
        u8 filtered[64];
        u32 n = 0u;
        s32 i;
        for (i = 0; i < (s32)count; i++) {
            u32 item = read_ew_or_rom8(ewram, rom, romSize, listAddr + (u32)i);
            u32 ok = calls->filterCheck ? calls->filterCheck(ctx, item) : 0u;
            if ((ok & 1u) != 0u) {
                if (n < 64u) {
                    filtered[n] = (u8)item;
                }
                n++;
            }
        }
        if (n == 0u) return 0u;
        {
            u32 rng = calls->getPosRng(ctx);
            u32 rem = calls->biosDivRem(ctx, rng, n);
            return (rem < 64u) ? (u32)filtered[rem] : 0u;
        }
    }
}

/* RS 0x080F5A68 / BM 0x080F5A74 (asm/code_09.s:12663)
 * Calls 0x08001B00, indexes 0x0801881D[(row<<4) + (rng&0xF)], returns byte >> 2. */
u32 RomGbaRandomRewardNibbleCb(const u8 *rom, u32 romSize, u32 row,
                               const struct RomGbaRandomRewardNibbleCalls *calls,
                               void *ctx) {
    u32 rng, col, b;
    if (!calls || !calls->getRng) return 0u;
    rng = calls->getRng(ctx);
    col = rng & 0x0Fu;
    b = rom_r8(rom, romSize, 0x0801881Du + (row << 4) + col);
    return b >> 2;
}

/* RS 0x08104290 / BM 0x0810429C (asm/code_09.s:26272)
 * Sets up plate sprite object: type bytes, 0x08002908, 0x08002E10, 0x0800283C,
 * 0x08002FE2, optional 0x08002D80 when [r5+5]==0, table fields, 0x08002E80(1). */
void RomGbaPlateSpriteSetupCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 r5, u32 r6, u32 r7, u8 isBlueMoon,
                              const struct RomGbaPlateSpriteSetupCalls *calls,
                              void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 sprType, idx;
    if (!ewram || !calls || !ew_ok(r5, 0x0Cu, 1u) || !ew_ok(r7, 0x16u, 2u)) return;
    ew_w8(ewram, r5, 0x23u);
    ew_w8(ewram, r5 + 8u, 4u);
    sprType = rom_r8(rom, romSize, (0x0810433Fu + bmOff) + r6);
    if (calls->menuSpriteSet) calls->menuSpriteSet(ctx, sprType, r5, r6, r7);
    idx = ew_r8(ewram, r5 + 4u);
    if (calls->setAnimIndex) calls->setAnimIndex(ctx, ew_r8(ewram, r5 + 6u), r5, r7);
    if (calls->iwramSprite632C) calls->iwramSprite632C(ctx, r5, r7);
    if (calls->setFlag3Bit2) calls->setFlag3Bit2(ctx, r5, r7);
    if (ew_r8(ewram, r5 + 5u) == 0u && calls->allocAffine) {
        calls->allocAffine(ctx, r5, r7);
    }
    ew_w8(ewram, r7 + 0x15u, rom_r8(rom, romSize, (0x08104362u + bmOff) + idx));
    ew_w8(ewram, r7 + 4u, ew_r8(ewram, r5 + 7u));
    ew_w8(ewram, r5 + 4u, rom_r8(rom, romSize, (0x0810432Eu + bmOff) + idx));
    ew_w8(ewram, r7 + 0x0Au, rom_r8(rom, romSize, (0x08104384u + bmOff) + idx));
    ew_w16(ewram, r7 + 8u, rom_r16(rom, romSize, (0x0810430Cu + bmOff) + (idx << 1)));
    if (calls->setPriority) calls->setPriority(ctx, 1u, r5, r7);
}

/* RS 0x081043A8 / BM 0x081043B4 (asm/code_09.s:26361)
 * Dispatches handler from 0x081043C0 (+0xC BM) by [r5+9], then calls 0x0800285C. */
void RomGbaPlateStateDispatchCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 r5, u8 isBlueMoon,
                                const struct RomGbaPlateStateDispatchCalls *calls,
                                void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 stateOff, target;
    if (!ewram || !calls || !ew_ok(r5, 0x0Au, 1u)) return;
    stateOff = ew_r8(ewram, r5 + 9u);
    target = rom_r32(rom, romSize, (0x081043C0u + bmOff) + stateOff);
    if (calls->indirectFn) calls->indirectFn(ctx, target, r5);
    if (calls->spriteUpdate) calls->spriteUpdate(ctx, r5);
}

/* RS 0x08104510 / BM 0x0810451C (asm/code_09.s:26569)
 * Reads flag byte from [[sl+0x3C] + 0x20*[0x0200ACC5] + 4*[r5+4] + 1], picks
 * (x, y) from table 0x08104590 (+0xC BM) into [r7+0xC] and [r7+0xE]. */
void RomGbaPlateSetFrameByFlags(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 slAddr, u32 r5, u32 r7, u8 isBlueMoon) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 idx, base3C, page, flagAddr, flags, tabAddr, bit, r4;
    if (!ewram || !ew_ok(slAddr, 0x40u, 4u) || !ew_ok(r5, 0x12u, 1u) || !ew_ok(r7, 0x10u, 2u)) return;
    idx = ew_r8(ewram, r5 + 4u);
    base3C = ew_r32(ewram, slAddr + 0x3Cu);
    page = ew_r8(ewram, 0x0200ACC5u);
    flagAddr = base3C + page * 0x20u + (idx << 2) + 1u;
    if (!ew_ok(flagAddr, 1u, 1u)) return;
    flags = ew_r8(ewram, flagAddr);
    tabAddr = (0x08104590u + bmOff) + (idx << 4);
    if ((flags & 0x0Fu) == 0u) {
        ew_w16(ewram, r7 + 0x0Cu, rom_r16(rom, romSize, tabAddr + 0x0Cu));
        ew_w16(ewram, r7 + 0x0Eu, rom_r16(rom, romSize, tabAddr + 0x0Eu));
        return;
    }
    bit = 4u;
    for (r4 = 0u; r4 <= 2u; r4++, bit >>= 1) {
        if ((flags & bit) != 0u) {
            u32 slot = r4;
            if ((flags & 0x40u) != 0u && ew_r8(ewram, r5 + 0x11u) != 0u) {
                slot++;
            }
            ew_w16(ewram, r7 + 0x0Cu, rom_r16(rom, romSize, tabAddr + (slot << 2)));
            ew_w16(ewram, r7 + 0x0Eu, rom_r16(rom, romSize, tabAddr + (slot << 2) + 2u));
            return;
        }
    }
}

/* RS 0x0810562C / BM 0x08105638 (asm/code_09.s:28872)
 * Slides halfword [r7+0xC] by +2 or -2 toward 0x2E or 0x26 and stores state
 * (1 or 0) at [r5+0xB] upon arrival. */
void RomGbaBracketPlateSlide(u8 *ewram, u32 r5, u32 r6, u32 r7) {
    u32 target = 0x26u, state = 0u;
    if (!ewram || !ew_ok(r5, 0x0Cu, 1u) || !ew_ok(r6, 0x16u, 2u) || !ew_ok(r7, 0x0Eu, 2u)) return;
    if ((ew_r16(ewram, r6 + 0x14u) + 2u) == ew_r8(ewram, r5 + 3u)) {
        target = 0x2Eu;
        state = 1u;
    }
    if (ew_r8(ewram, r5 + 0x0Bu) != state) {
        u32 step = (state != 0u) ? 2u : 0xFFFFFFFEu;
        u32 x = (ew_r16(ewram, r7 + 0x0Cu) + step) & 0xFFFFu;
        ew_w16(ewram, r7 + 0x0Cu, x);
        if (x == target) {
            ew_w8(ewram, r5 + 0x0Bu, state);
        }
    }
}

/* RS 0x0810565C / BM 0x08105668 (asm/code_09.s:28903)
 * For in-range row, tests event flag 0x1640 + [0x02006EC0 + idx] via 0x080250A0,
 * then updates sub-OAM mask (0x08003004 / 0x08002FF8) with blink by [sl+0x24]. */
void RomGbaListArrowSpriteDrawCb(const u8 *ewram, u32 slAddr, u32 r5, u32 r6, u32 r7,
                                 const struct RomGbaListArrowSpriteDrawCalls *calls,
                                 void *ctx) {
    s32 row, idx;
    u32 entryAddr, flagId, flagSet, mask;
    if (!ewram || !calls || !ew_ok(r5, 4u, 1u) || !ew_ok(r6, 0x1Au, 2u)) return;
    row = (s32)ew_r16(ewram, r6 + 0x18u) + (s32)ew_r8(ewram, r5 + 3u) - 2;
    if (row < 0) return;
    idx = (s32)ew_r16(ewram, r6 + 0x12u) - 1 - (s32)ew_r16(ewram, r6 + 0x18u)
        - ((s32)ew_r8(ewram, r5 + 3u) - 2);
    entryAddr = 0x02006EC0u + (u32)idx;
    if (!ew_ok(entryAddr, 1u, 1u)) return;
    flagId = 0x1640u + ew_r8(ewram, entryAddr);
    flagSet = calls->testEventFlag ? calls->testEventFlag(ctx, flagId) : 0u;
    if (!calls->getSubOamMask) return;
    mask = calls->getSubOamMask(ctx, r5, r7);
    if (mask == 0xFFFFFFFFu) return;
    if (flagSet != 0u) {
        mask |= (1u << 27);
        mask |= (1u << 29);
        mask &= ~(1u << 28);
        if (ew_ok(slAddr, 0x28u, 4u)) {
            u32 ctrAddr = ew_r32(ewram, slAddr + 0x24u);
            if (ew_ok(ctrAddr, 2u, 2u)) {
                if ((ew_r16(ewram, ctrAddr) & 0x1Fu) < 0x10u) {
                    mask ^= (3u << 28);
                }
            }
        }
    } else {
        mask &= ~(1u << 27);
        mask |= (3u << 28);
    }
    if (calls->setSubOamMask) {
        calls->setSubOamMask(ctx, mask, r5, r7);
    }
}

/* RS 0x0810583C / BM 0x08105848 (asm/code_09.s:29156)
 * Sets up pack icon sprite object (type 0xA3, sprite 7 @ 0x0202E004, frame
 * halfword from 0x08105884 (+0xC BM) by [r5+4]). */
void RomGbaPackIconSpriteSetupCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 r5, u32 r7, u8 isBlueMoon,
                                 const struct RomGbaPackIconSpriteSetupCalls *calls,
                                 void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 idx;
    if (!ewram || !calls || !ew_ok(r5, 9u, 1u) || !ew_ok(r7, 0x16u, 2u)) return;
    ew_w8(ewram, r5, 0xA3u);
    if (calls->menuSpriteSet) calls->menuSpriteSet(ctx, 7u, 0x0202E004u, r5, r7);
    if (calls->setAnimIndex) calls->setAnimIndex(ctx, ew_r8(ewram, r5 + 4u), r5, r7);
    if (calls->iwramSprite632C) calls->iwramSprite632C(ctx, r5, r7);
    if (calls->setFlag3Bit2) calls->setFlag3Bit2(ctx, r5, r7);
    ew_w8(ewram, r7 + 0x15u, 0x90u);
    ew_w8(ewram, r7 + 0x0Au, 0u);
    ew_w8(ewram, r5 + 8u, 4u);
    if (calls->setPriority) calls->setPriority(ctx, 1u, r5, r7);
    idx = ew_r8(ewram, r5 + 4u);
    ew_w16(ewram, r7 + 8u, rom_r16(rom, romSize, (0x08105884u + bmOff) + (idx << 1)));
}

/* RS 0x08105C3C / BM 0x08105C48 (asm/code_09.s:29734)
 * Copies 6 of 7 bytes from IWRAM 0x03006584 into [r5 + r2*7 + 0xC], toggles
 * bit 2 of the skipped byte [r7+0x1A], and invokes indirect handler from
 * 0x08105C90 (non-zero) or 0x08105C88 (zero) (+0xC BM). */
void RomGbaMenuPageFillCb(u8 *ewram, const u8 *rom, u32 romSize,
                          u32 r0, u32 r1, u32 pageIdx, u32 r5, u32 r7,
                          u8 isBlueMoon,
                          const struct RomGbaMenuPageFillCalls *calls, void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    u32 base, skipIdx, i, toggleAddr, val, target;
    if (!ewram || !calls || !ew_ok(r7, 0x1Bu, 1u)) return;
    base = r5 + pageIdx * 7u;
    if (!ew_ok(base + 0x0Cu, 7u, 1u)) return;
    skipIdx = ew_r8(ewram, r7 + 0x1Au);
    for (i = 0u; i < 7u; i++) {
        if (i != skipIdx) {
            u32 b = calls->iwramRead8 ? calls->iwramRead8(ctx, 0x03006584u + i) : 0u;
            ew_w8(ewram, base + i + 0x0Cu, b);
        }
    }
    toggleAddr = base + skipIdx + 0x0Cu;
    if (!ew_ok(toggleAddr, 1u, 1u)) return;
    val = ew_r8(ewram, toggleAddr) ^ 4u;
    ew_w8(ewram, toggleAddr, val);
    target = rom_r32(rom, romSize, (val != 0u ? 0x08105C90u : 0x08105C88u) + bmOff);
    if (calls->indirectFn) {
        calls->indirectFn(ctx, target, r0, r1, base, r7);
    }
}

/* RS 0x08107E24 / BM 0x08107E30 (asm/code_09.s:34229)
 * byte [r7+4] = [r5+0x14] + ([r6+1] != 4). */
void RomGbaRowStoreTypeByte(u8 *ewram, u32 r5, u32 r6, u32 r7) {
    u32 add;
    if (!ewram || !ew_ok(r5, 0x18u, 4u) || !ew_ok(r6, 2u, 1u) || !ew_ok(r7, 5u, 1u)) return;
    add = (ew_r8(ewram, r6 + 1u) == 4u) ? 0u : 1u;
    ew_w8(ewram, r7 + 4u, ew_r32(ewram, r5 + 0x14u) + add);
}

/* RS 0x08107E38 / BM 0x08107E44 (asm/code_09.s:34244)
 * row = [r6+0x22] + [r5+3] - 2; [r5+0] = 0x23 if 0 <= row < [r6+0x2E], else 1. */
void RomGbaRowVisibleMark(u8 *ewram, u32 r5, u32 r6) {
    s32 row;
    if (!ewram || !ew_ok(r5, 4u, 1u) || !ew_ok(r6, 0x30u, 2u)) return;
    row = (s32)ew_r16(ewram, r6 + 0x22u) + (s32)ew_r8(ewram, r5 + 3u) - 2;
    if (row >= 0 && row < (s32)ew_r16(ewram, r6 + 0x2Eu)) {
        ew_w8(ewram, r5, 0x23u);
    } else {
        ew_w8(ewram, r5, 1u);
    }
}

/* RS 0x08107E58 / BM 0x08107E64 (asm/code_09.s:34266)
 * For a visible row, reads entry at 0x0201A000 + row*4, stores kind at [r5+0x14]
 * and entry halfword at [[sl+0x38]+4], then draws name via 0x0805397C.
 * textArchiveAddr (RS 0x086E7FC8) and fontAddr (RS 0x0868DF5C) are parameters
 * for RS/BM portability; local tables 0x08107EC0/0x08107EE4 shift +0xC in BM. */
void RomGbaFolderRowNameDrawCb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 slAddr, u32 r5, u32 r6,
                               u32 textArchiveAddr, u32 fontAddr, u8 isBlueMoon,
                               const struct RomGbaFolderRowNameDrawCalls *calls,
                               void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    s32 row;
    u32 entryAddr, w0, val2, kind, strIdx, slotIdx, dstEw, dstVram;
    if (!ewram || !calls || !ew_ok(r5, 0x18u, 4u) || !ew_ok(r6, 0x30u, 2u)) return;
    row = (s32)ew_r16(ewram, r6 + 0x22u) + (s32)ew_r8(ewram, r5 + 3u) - 2;
    if (row < 0 || row >= (s32)ew_r16(ewram, r6 + 0x2Eu)) return;
    entryAddr = 0x0201A000u + ((u32)row << 2);
    if (!ew_ok(entryAddr, 4u, 2u)) return;
    w0 = ew_r16(ewram, entryAddr);
    kind = 4u;
    val2 = w0;
    if (w0 != 0x017Cu) {
        val2 = ew_r16(ewram, entryAddr + 2u);
        kind = (val2 != 0u) ? 0u : 2u;
    }
    ew_w32(ewram, r5 + 0x14u, kind);
    if (ew_ok(slAddr, 0x3Cu, 4u)) {
        u32 sl38 = ew_r32(ewram, slAddr + 0x38u);
        if (ew_ok(sl38, 8u, 4u)) {
            ew_w32(ewram, sl38 + 4u, val2);
        }
    }
    strIdx = ((w0 - 0xC0u) & 0xFFFFFFFFu) >> 2;
    slotIdx = ew_r8(ewram, r5 + 3u);
    dstEw = rom_r32(rom, romSize, (0x08107EC0u + bmOff) + (slotIdx << 2));
    dstVram = rom_r32(rom, romSize, (0x08107EE4u + bmOff) + (slotIdx << 2));
    if (calls->drawName) {
        calls->drawName(ctx, textArchiveAddr, strIdx, dstEw, dstVram, 8u, 1u, fontAddr, 0u);
    }
}

/* RS 0x08107F00 / BM 0x08107F0C (asm/code_09.s:34345)
 * For a visible row, calls 0x08002FF8 with mask from 0x08107F30 (+0xC BM)
 * indexed by the second halfword of the entry at 0x0201A000 + row*4. */
void RomGbaFolderRowIconSetCb(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 r5, u32 r6, u8 isBlueMoon,
                              const struct RomGbaFolderRowIconSetCalls *calls,
                              void *ctx) {
    u32 bmOff = isBlueMoon ? 0x0Cu : 0u;
    s32 row;
    u32 entryAddr, iconIdx, mask;
    if (!ewram || !calls || !calls->setSubOamMask || !ew_ok(r5, 4u, 1u) || !ew_ok(r6, 0x30u, 2u)) return;
    row = (s32)ew_r16(ewram, r6 + 0x22u) + (s32)ew_r8(ewram, r5 + 3u) - 2;
    if (row < 0 || row >= (s32)ew_r16(ewram, r6 + 0x2Eu)) return;
    entryAddr = 0x0201A000u + ((u32)row << 2);
    if (!ew_ok(entryAddr, 4u, 2u)) return;
    iconIdx = ew_r16(ewram, entryAddr + 2u);
    mask = rom_r32(rom, romSize, (0x08107F30u + bmOff) + (iconIdx << 2));
    calls->setSubOamMask(ctx, mask, r5, r6);
}
