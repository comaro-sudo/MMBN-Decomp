/*
 * cprep100: menu input, folder counts, text reset (code_03.s).
 * EWRAM-only, ROM-traced C; every bl / indirect call goes through a callback.
 */
#include "core_ewram_rom.h"

static inline u32 rom_r8_safe(const u8 *rom, u32 romSize, u32 gbaAddr) {
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) return 0u;
    off = gbaAddr - 0x08000000u;
    if (off >= romSize) return 0u;
    return rom[off];
}

static inline u32 rom_r16_safe(const u8 *rom, u32 romSize, u32 gbaAddr) {
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) return 0u;
    off = gbaAddr - 0x08000000u;
    if (off + 2u > romSize) return 0u;
    return (u32)rom[off] | ((u32)rom[off + 1u] << 8);
}

static inline u32 rom_r32_safe(const u8 *rom, u32 romSize, u32 gbaAddr) {
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) return 0u;
    off = gbaAddr - 0x08000000u;
    if (off + 4u > romSize) return 0u;
    return (u32)rom[off] | ((u32)rom[off + 1u] << 8)
         | ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
}

/*
 * RS 0x08040134 / BM 0x0804013C (code_03.s)
 * Maps full background (0,0,bg=1,30x20) and panel (2,2,bg=1,26x10).
 * Register outputs: none (r5 preserved).
 */
void RomGbaBoardScreenDrawBgCb(u8 isBlueMoon,
                               const struct RomGbaBoardScreenDrawBgCalls *calls,
                               void *ctx) {
    u32 bgMap  = isBlueMoon ? 0x086DAFC0u : 0x086DB4CCu;
    u32 panMap = isBlueMoon ? 0x086D6910u : 0x086D6E1Cu;
    if (!calls || !calls->bgCopyTilemap1) return;
    calls->bgCopyTilemap1(ctx, 0u, 0u, 1u, bgMap, 0x1Eu, 0x14u);
    calls->bgCopyTilemap1(ctx, 2u, 2u, 1u, panMap, 0x1Au, 0x0Au);
}

/*
 * RS 0x080405F4 / BM 0x080405FC (code_03.s)
 * Saves 5 fields of [sl+0x34] (u16 +0x28, u8 +0x19, u8 +0x17, u8 +0x0D x2),
 * calls 0x080405C8, restores them in order.
 * Register outputs: none (r4-r7 preserved).
 */
void RomGbaNaviSelectRunKeepingFieldsCb(u8 *ewram, u32 slAddr,
                                        const struct RomGbaNaviSelectRunKeepingFieldsCalls *calls,
                                        void *ctx) {
    u32 r7, s0, s1, s2, s3, s4;
    if (!ewram || !ew_ok(slAddr + 0x34u, 4u, 4u)) return;
    r7 = ew_r32(ewram, slAddr + 0x34u);
    if (!ew_ok(r7, 0x2Au, 2u)) return;
    s0 = ew_r16(ewram, r7 + 0x28u);
    s1 = ew_r8(ewram, r7 + 0x19u);
    s2 = ew_r8(ewram, r7 + 0x17u);
    s3 = ew_r8(ewram, r7 + 0x0Du);
    s4 = ew_r8(ewram, r7 + 0x0Du);
    if (calls && calls->run080405C8) {
        calls->run080405C8(ctx);
    }
    ew_w16(ewram, r7 + 0x28u, s0);
    ew_w8(ewram, r7 + 0x19u, s1);
    ew_w8(ewram, r7 + 0x17u, s2);
    ew_w8(ewram, r7 + 0x0Du, s3);
    ew_w8(ewram, r7 + 0x0Du, s4);
}

/*
 * RS 0x080411F8 / BM 0x08041200 (code_03.s)
 * Unless bit 4 of [r5+0x0D] is set: handles Up (0x40), Down (0x80), A (0x01)
 * from [[sl+4]+4]. Up decrements +0x19 (if >0), sets +2=(n+1)*4, +3=0, SFX 0x7D.
 * Down increments +0x19 (if <=1), sets +2=(n+1)*4, SFX 0x7D (does not write +3).
 * A ORs 1 into +0x0D.
 * Register outputs: none.
 */
void RomGbaMenuBoardInputCb(u8 *ewram, u32 slAddr, u32 r5,
                            const struct RomGbaMenuBoardInputCalls *calls,
                            void *ctx) {
    u32 inpPtr, keys, row;
    if (!ewram || !ew_ok(r5, 0x1Au, 1u) || !ew_ok(slAddr + 4u, 4u, 4u)) return;
    if ((ew_r8(ewram, r5 + 0x0Du) & 0x10u) != 0u) return;
    inpPtr = ew_r32(ewram, slAddr + 4u);
    if (!ew_ok(inpPtr + 4u, 2u, 2u)) return;
    keys = ew_r16(ewram, inpPtr + 4u);
    if ((keys & 0x40u) != 0u) {
        row = ew_r8(ewram, r5 + 0x19u);
        if (row == 0u) return;
        row = (row - 1u) & 0xFFu;
        ew_w8(ewram, r5 + 0x19u, row);
        ew_w8(ewram, r5 + 2u, ((row + 1u) << 2) & 0xFFu);
        ew_w8(ewram, r5 + 3u, 0u);
        if (calls && calls->playSoundEffect) {
            calls->playSoundEffect(ctx, 0x7Du);
        }
    } else if ((keys & 0x80u) != 0u) {
        row = ew_r8(ewram, r5 + 0x19u);
        if ((s32)row > 1) return;
        row = (row + 1u) & 0xFFu;
        ew_w8(ewram, r5 + 0x19u, row);
        ew_w8(ewram, r5 + 2u, ((row + 1u) << 2) & 0xFFu);
        if (calls && calls->playSoundEffect) {
            calls->playSoundEffect(ctx, 0x7Du);
        }
    } else if ((keys & 1u) != 0u) {
        ew_w8(ewram, r5 + 0x0Du, ew_r8(ewram, r5 + 0x0Du) | 1u);
    }
}

/*
 * RS 0x0804129C / BM 0x080412A4 (code_03.s)
 * Argument shuffle into 0x0805397C:
 *   (r3, r0, r4+r1, r2+r1, w=0xB, h=2, font=RS:0x086C7C50/BM:0x086C7744, r7=0).
 * Register outputs: none (r4-r7 preserved).
 */
void RomGbaMenuDrawTextRectH2Cb(u32 r0, u32 r1, u32 r2, u32 r3, u32 r4,
                                u8 isBlueMoon,
                                const struct RomGbaMenuDrawTextRectH2Calls *calls,
                                void *ctx) {
    u32 fontAddr = isBlueMoon ? 0x086C7744u : 0x086C7C50u;
    if (!calls || !calls->drawTextRect) return;
    calls->drawTextRect(ctx, r3, r0, r4 + r1, r2 + r1, 0x0Bu, 2u, fontAddr, 0u);
}

/*
 * RS 0x080412F0 / BM 0x080412F8 (code_03.s)
 * When byte [r5+0x19] != [r5+0x1A], copies [r5+0x19] to [r5+0x1A] and calls
 * 0x08041304 with r0 and r5 intact.
 * Register outputs: none.
 */
void RomGbaMenuTextRefreshIfRowChangedCb(u8 *ewram, u32 r0, u32 r5,
                                         const struct RomGbaMenuTextRefreshIfRowChangedCalls *calls,
                                         void *ctx) {
    u32 cur, prev;
    if (!ewram || !ew_ok(r5 + 0x19u, 2u, 1u)) return;
    cur = ew_r8(ewram, r5 + 0x19u);
    prev = ew_r8(ewram, r5 + 0x1Au);
    if (cur != prev) {
        ew_w8(ewram, r5 + 0x1Au, cur);
        if (calls && calls->refreshText) {
            calls->refreshText(ctx, r0, r5);
        }
    }
}

/*
 * RS 0x080413E0 / BM 0x080413E8 (code_03.s)
 * Calls 0x08048764(4): if returned r1 == 0, stores r2 at [r5+0x2C] and
 * r0 at [r5+0x2E]; else stores 0xFFFF in both.
 * Register outputs: none.
 */
void RomGbaMenuQuerySelectionCb(u8 *ewram, u32 r5,
                                const struct RomGbaMenuQuerySelectionCalls *calls,
                                void *ctx) {
    u32 outR0 = 0u, outR1 = 0u, outR2 = 0u;
    if (!ewram || !ew_ok(r5 + 0x2Cu, 4u, 2u)) return;
    if (calls && calls->query08048764) {
        calls->query08048764(ctx, 4u, &outR0, &outR1, &outR2);
    }
    if (outR1 == 0u) {
        ew_w16(ewram, r5 + 0x2Cu, outR2);
        ew_w16(ewram, r5 + 0x2Eu, outR0);
    } else {
        ew_w16(ewram, r5 + 0x2Eu, 0xFFFFu);
        ew_w16(ewram, r5 + 0x2Cu, 0xFFFFu);
    }
}

/*
 * RS 0x080413FC / BM 0x08041404 (code_03.s)
 * With bit 3 of [r5+0x0D] set and bit 4 clear: searches 13-entry u16 table
 * (RS 0x08041448 / BM 0x08041450) for [r5+0x2C]. On match, if (entry - 0x127)
 * != [r5+0x28], stores it at [r5+0x28], sets bit 4 of [r5+0x0D], sets [r5+0x26]=0x1E.
 * Register outputs: r0 is 0xFF if not found (ignored by callers).
 */
void RomGbaMenuChipSelectionApply(u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 r5, u8 isBlueMoon) {
    u32 tblAddr = isBlueMoon ? 0x08041450u : 0x08041448u;
    u32 target, off, entry, diff;
    if (!ewram || !rom || !ew_ok(r5, 0x2Eu, 2u)) return;
    if ((ew_r8(ewram, r5 + 0x0Du) & 8u) == 0u) return;
    if ((ew_r8(ewram, r5 + 0x0Du) & 0x10u) != 0u) return;
    target = ew_r16(ewram, r5 + 0x2Cu);
    for (off = 0u; off < 0x1Au; off += 2u) {
        entry = rom_r16_safe(rom, romSize, tblAddr + off);
        if (entry == target) {
            diff = entry - 0x0127u;
            if (diff != ew_r16(ewram, r5 + 0x28u)) {
                ew_w16(ewram, r5 + 0x28u, diff);
                ew_w8(ewram, r5 + 0x0Du, ew_r8(ewram, r5 + 0x0Du) | 0x10u);
                ew_w16(ewram, r5 + 0x26u, 0x1Eu);
            }
            return;
        }
    }
}

/*
 * RS 0x08041464 / BM 0x0804146C (code_03.s)
 * When u16 [r5+0x2C] == 0, ORs 8 into byte [r5+0x0D].
 * Register outputs: none.
 */
void RomGbaMenuFlagNoSelection(u8 *ewram, u32 r5) {
    if (!ewram || !ew_ok(r5, 0x30u, 2u)) return;
    if (ew_r16(ewram, r5 + 0x2Cu) == 0u) {
        ew_w8(ewram, r5 + 0x0Du, ew_r8(ewram, r5 + 0x0Du) | 8u);
    }
}

/*
 * RS 0x08041490 / BM 0x08041498 (code_03.s)
 * Compares u16 [r5+0x28] against 0xFFFF.
 * Register outputs: Z flag (returns 1 if [r5+0x28] == 0xFFFF, else 0).
 */
u32 RomGbaMenuHasSelection(const u8 *ewram, u32 r5) {
    if (!ewram || !ew_ok(r5 + 0x28u, 2u, 2u)) return 1u;
    return (ew_r16(ewram, r5 + 0x28u) == 0xFFFFu) ? 1u : 0u;
}

/*
 * RS 0x0804153C / BM 0x08041544 (code_03.s)
 * Calls 0x08034F74; compares r0..r3 with 0xA3D0 and returns identically on all paths.
 * Register outputs: none.
 */
void RomGbaLinkScanMagicCb(const struct RomGbaLinkScanMagicCalls *calls, void *ctx) {
    if (calls && calls->scan08034F74) {
        calls->scan08034F74(ctx);
    }
}

/*
 * RS 0x08042FE8 / BM 0x08042FF0 (code_03.s)
 * If [sl+0x40]+4 < 0x80 or curHP([+0x20]) > maxHP([+0x22]), tests event flag
 * 0x117D (0x0802509C(0x11, 0x7D)); if non-zero (Z clear), sets [+0x20] and
 * [[sl+0x44]+0x14] to maxHP.
 * Register outputs: none.
 */
void RomGbaHpClampToMaxCb(u8 *ewram, u32 slAddr,
                          const struct RomGbaHpClampToMaxCalls *calls,
                          void *ctx) {
    u32 r6, r7, maxHp, curHp, b4;
    if (!ewram || !ew_ok(slAddr + 0x40u, 8u, 4u)) return;
    r7 = ew_r32(ewram, slAddr + 0x40u);
    r6 = ew_r32(ewram, slAddr + 0x44u);
    if (!ew_ok(r7, 0x24u, 2u) || !ew_ok(r6 + 0x14u, 2u, 2u)) return;
    maxHp = ew_r16(ewram, r7 + 0x22u);
    curHp = ew_r16(ewram, r7 + 0x20u);
    b4 = ew_r8(ewram, r7 + 4u);
    if (b4 < 0x80u || (s32)maxHp < (s32)curHp) {
        if (calls && calls->testEventFlagHL
            && calls->testEventFlagHL(ctx, 0x11u, 0x7Du) != 0u) {
            ew_w16(ewram, r7 + 0x20u, maxHp);
            ew_w16(ewram, r6 + 0x14u, maxHp);
        }
    }
}

/*
 * RS 0x080431E0 / BM 0x080431E8 (code_03.s)
 * Asm computes r0 = (r0 - r1) + (r1 << 1) [= r0 + r1] and returns u16 [r0 + 4].
 * (Dead load of [0x020073D0] into r3 is unused.)
 * Register outputs: r0 = loaded halfword.
 */
u32 RomGbaChipPackHistoryRead(const u8 *ewram, u32 r0, u32 r1) {
    u32 addr = (r0 - r1) + (r1 << 1) + 4u;
    if (!ewram || !ew_ok(addr, 2u, 2u)) return 0u;
    return ew_r16(ewram, addr);
}

/*
 * RS 0x08043268 / BM 0x08043270 (targetClass=1)
 * RS 0x080432A0 / BM 0x080432A8 (targetClass=2)
 * Counts chips in folder (0xFF = current folder [[sl+0x40]+2]) whose chip
 * record byte +8 (from 0x080190D0) equals targetClass.
 * Register outputs: r0 = count (0..30).
 */
u32 RomGbaFolderCountClassCb(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 slAddr, u32 folder, u8 targetClass,
                             const struct RomGbaFolderCountClassCalls *calls,
                             void *ctx) {
    u32 fIdx = folder, base, off, count = 0u;
    if (!ewram || !calls || !calls->getChip) return 0u;
    if (fIdx == 0xFFu) {
        u32 gs;
        if (!ew_ok(slAddr + 0x40u, 4u, 4u)) return 0u;
        gs = ew_r32(ewram, slAddr + 0x40u);
        if (!ew_ok(gs + 2u, 1u, 1u)) return 0u;
        fIdx = ew_r8(ewram, gs + 2u);
    }
    if (!ew_ok(slAddr + 0x4Cu, 4u, 4u)) return 0u;
    base = ew_r32(ewram, slAddr + 0x4Cu) + fIdx * 0x3Cu;
    if (!ew_ok(base, 0x3Cu, 2u)) return 0u;
    for (off = 0u; off < 0x3Cu; off += 2u) {
        u32 chipId = ew_r16(ewram, base + off) & 0x1FFu;
        u32 chipAddr = calls->getChip(ctx, chipId);
        u32 cls = 0u;
        if (rom && chipAddr >= 0x08000000u) {
            cls = rom_r8_safe(rom, romSize, chipAddr + 8u);
        } else if (ew_ok(chipAddr + 8u, 1u, 1u)) {
            cls = ew_r8(ewram, chipAddr + 8u);
        }
        if (cls == targetClass) {
            count++;
        }
    }
    return count;
}

u32 RomGbaFolderCountClass1Cb(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 slAddr, u32 folder,
                              const struct RomGbaFolderCountClassCalls *calls,
                              void *ctx) {
    return RomGbaFolderCountClassCb(ewram, rom, romSize, slAddr, folder, 1u, calls, ctx);
}

u32 RomGbaFolderCountClass2Cb(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 slAddr, u32 folder,
                              const struct RomGbaFolderCountClassCalls *calls,
                              void *ctx) {
    return RomGbaFolderCountClassCb(ewram, rom, romSize, slAddr, folder, 2u, calls, ctx);
}

/*
 * RS 0x080432DC / BM 0x080432E4 (code_03.s)
 * Zero-fills 8 bytes at 0x0200D908, then calls 0x0804E558, 0x08053908(0x40), 0x08025D88.
 * Register outputs: none.
 */
void RomGbaTextSystemResetCb(const struct RomGbaTextSystemResetCalls *calls, void *ctx) {
    if (!calls) return;
    if (calls->zeroFillByWord) calls->zeroFillByWord(ctx, 0x0200D908u, 8u);
    if (calls->sub0804E558)    calls->sub0804E558(ctx);
    if (calls->sub08053908)    calls->sub08053908(ctx, 0x40u);
    if (calls->sub08025D88)    calls->sub08025D88(ctx);
}

/*
 * RS 0x080434F4 / BM 0x080434FC (code_03.s)
 * Maps 28x9 tile block at (1,12) on BG0 from RS 0x086C4C48 / BM 0x086C478C.
 * Register outputs: none (r1, r5 preserved).
 */
void RomGbaMenuDrawBannerCb(u8 isBlueMoon,
                            const struct RomGbaMenuDrawBannerCalls *calls,
                            void *ctx) {
    u32 srcAddr = isBlueMoon ? 0x086C478Cu : 0x086C4C48u;
    if (!calls || !calls->bgCopyTilemap1) return;
    calls->bgCopyTilemap1(ctx, 1u, 0x0Cu, 0u, srcAddr, 0x1Cu, 9u);
}

/*
 * RS 0x08043BFC / BM 0x08043C04 (code_03.s)
 * Fills 0xA0-entry halfword ring at 0x02009440 from phase fields [r5+0x0C..+0x15],
 * stepping from ROM table (RS 0x08043CB4 / BM 0x08043CBC) and calling indirect
 * handler from table (RS 0x08043C64 / BM 0x08043C6C) until [r5+0x14] == 8.
 * Register outputs: none.
 */
void RomGbaHBlankWaveTableFillCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 r5, u8 isBlueMoon,
                                 const struct RomGbaHBlankWaveTableFillCalls *calls,
                                 void *ctx) {
    u32 ringBase = 0x02009440u;
    u32 handlerTbl = isBlueMoon ? 0x08043C6Cu : 0x08043C64u;
    u32 stepTbl    = isBlueMoon ? 0x08043CBCu : 0x08043CB4u;
    u32 r4;
    if (!ewram || !rom || !calls || !calls->indirectFn) return;
    if (!ew_ok(r5, 0x16u, 2u) || !ew_ok(ringBase, 0x140u, 2u)) return;

    ew_w16(ewram, r5 + 0x0Cu, 0x10u);
    ew_w16(ewram, r5 + 0x0Eu, 0u);
    ew_w8(ewram, r5 + 0x14u, 0u);
    ew_w16(ewram, r5 + 0x12u, 0u);
    ew_w8(ewram, r5 + 0x15u, 1u);
    r4 = ew_r16(ewram, r5 + 0x10u) >> 8;

    for (;;) {
        u32 r1 = ew_r16(ewram, r5 + 0x0Eu);
        u32 r0 = ew_r16(ewram, r5 + 0x0Cu);
        u32 packed = ((r1 << 8) | r0) & 0xFFFFu;
        u32 rem;
        if (r4 < 0xA0u) {
            ew_w16(ewram, ringBase + (r4 << 1), packed);
        }
        r4++;
        if (r4 >= 0xA0u) r4 = 0u;
        rem = (ew_r8(ewram, r5 + 0x15u) - 1u) & 0xFFu;
        ew_w8(ewram, r5 + 0x15u, rem);
        if (rem != 0u) continue;

        {
            u32 idx = ew_r16(ewram, r5 + 0x12u);
            u32 step = rom_r8_safe(rom, romSize, stepTbl + idx);
            u32 state, target;
            idx++;
            if ((s32)idx > 0x20) {
                idx = 0u;
                step = 1u;
            }
            ew_w16(ewram, r5 + 0x12u, idx);
            ew_w8(ewram, r5 + 0x15u, step);
            state = ew_r8(ewram, r5 + 0x14u);
            target = rom_r32_safe(rom, romSize, handlerTbl + state);
            calls->indirectFn(ctx, target, r5);
            if (ew_r8(ewram, r5 + 0x14u) == 8u) break;
        }
    }
}
