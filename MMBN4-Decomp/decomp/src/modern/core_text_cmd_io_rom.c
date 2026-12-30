/*
 * ROM-traced EWRAM/callback C for text-window command handlers, part 2
 * (print, sound, call, position, menu/story/input) (cprep110, 69 rows in asm/code_04.s).
 */
#include "core_ewram_rom.h"

#define ROM_BASE       0x08000000u
#define TEXT_BUF_BASE  0x0200B4D0u

static u32 tc2_mem_r8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram != NULL && ew_ok(addr, 1u, 1u)) {
        return ew_r8(ewram, addr);
    }
    if (rom != NULL && addr >= ROM_BASE) {
        u32 off = addr - ROM_BASE;
        if (off < romSize) {
            return rom[off];
        }
    }
    return 0u;
}

static u32 tc2_mem_r16(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    return tc2_mem_r8(ewram, rom, romSize, addr)
         | (tc2_mem_r8(ewram, rom, romSize, addr + 1u) << 8);
}

static u32 tc2_mem_r32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    return tc2_mem_r16(ewram, rom, romSize, addr)
         | (tc2_mem_r16(ewram, rom, romSize, addr + 2u) << 16);
}

/* Helper to push a copied 0x40-byte slot onto the text sub-script stack. */
static u32 tc2_push_slot(u8 *ewram, u32 r4, u32 r5, u32 advance, u32 slotAddr) {
    ew_w16(ewram, r5 + 0x64u, (ew_r16(ewram, r5 + 0x64u) + 1u) & 0xFFFFu);
    ew_w32(ewram, r5 + 0x2Cu, slotAddr);
    ew_w32(ewram, r5 + 0x44u, r4 + advance);
    return slotAddr;
}

/* ==================== PRINT COMMANDS ==================== */

/*
 * RS 0x0804FAD0 / BM 0x0804FADC (asm/code_04.s:1248) - ScriptCmd_printItem
 * Archive table: RS 0x0804FB70 / BM 0x0804FB7C; bias table: RS 0x0804FB98 / BM 0x0804FBA4.
 * Returns 1 in r0; updated r4 (slot address) written to *outR4.
 */
u32 RomGbaTextCmdPrintItemCb(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 arcTableAddr, u32 biasTableAddr, u8 isBlueMoon,
                             u32 r4, u32 r5,
                             const struct RomGbaTextCmdCopyBytesCalls *calls, void *ctx,
                             u32 *outR4) {
    u32 r1, r2, hi, kind, arcTbl, biasTbl, arc, src, slot;

    if (ewram == NULL || !ew_ok(r5, 0x68u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    ew_w8(ewram, r5 + 5u, (ew_r8(ewram, r5 + 5u) + 1u) & 0xFFu);
    r1 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
    r2 = tc2_mem_r8(ewram, rom, romSize, r4 + 3u);
    if (r2 == 4u) {
        r1 &= 0x0Fu;
    }
    hi = r2 >> 4;
    if (hi != 0u) {
        u32 bufOff = 0x4Cu + ((hi - 1u) << 2);
        r1 = ew_ok(r5 + bufOff, 4u, 4u) ? ew_r32(ewram, r5 + bufOff) : 0u;
        if (r2 == 0x14u) {
            r1 &= 0x0Fu;
        }
        r2 += (r1 >> 8) & 0x0Fu;
        kind = r2 & 0x0Fu;
        if (kind != 5u && kind != 6u) {
            r1 &= 0xFFu;
        }
        biasTbl = biasTableAddr ? biasTableAddr : (isBlueMoon ? 0x0804FBA4u : 0x0804FB98u);
        r1 -= tc2_mem_r32(ewram, rom, romSize, biasTbl + (kind << 2));
        if (kind == 5u || kind == 6u) {
            r1 >>= 2;
        }
    }
    kind = r2 & 0x0Fu;
    arcTbl = arcTableAddr ? arcTableAddr : (isBlueMoon ? 0x0804FB7Cu : 0x0804FB70u);
    arc = tc2_mem_r32(ewram, rom, romSize, arcTbl + (kind << 2));
    src = arc + tc2_mem_r16(ewram, rom, romSize, arc + (r1 << 1));
    slot = TEXT_BUF_BASE + (ew_r16(ewram, r5 + 0x64u) << 6);
    if (calls != NULL && calls->copyBytes != NULL) {
        calls->copyBytes(ctx, src, slot, 0x40u);
    }
    r4 = tc2_push_slot(ewram, r4, r5, 4u, slot);
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804FBBC / 0x0804FBC0 (BM 0x0804FBC8 / 0x0804FBCC) - empty push {lr}; pop {pc}.
 */
void RomGbaTextCmdPrintNop(void) {
}

/*
 * RS 0x0804FBC4 / BM 0x0804FBD0 (asm/code_04.s:1367) - ScriptCmd_printZenny
 * Returns 1 in r0; updated r4 (slot address) written to *outR4.
 */
u32 RomGbaTextCmdPrintZennyCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                              const struct RomGbaTextCmdPrintZennyCalls *calls, void *ctx,
                              u32 *outR4) {
    u32 b2, b3, val, slot;

    if (ewram == NULL || !ew_ok(r5, 0x68u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    ew_w8(ewram, r5 + 5u, (ew_r8(ewram, r5 + 5u) + 1u) & 0xFFu);
    b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
    b3 = tc2_mem_r8(ewram, rom, romSize, r4 + 3u);
    if (b3 != 0u) {
        u32 bufOff = 0x4Cu + ((b3 - 1u) << 2);
        val = ew_ok(r5 + bufOff, 4u, 4u) ? ew_r32(ewram, r5 + bufOff) : 0u;
    } else {
        val = (calls != NULL && calls->getZenny != NULL) ? calls->getZenny(ctx) : 0u;
    }
    slot = TEXT_BUF_BASE + (b3 << 6);
    if (calls != NULL && calls->formatZenny != NULL) {
        calls->formatZenny(ctx, val, b2, slot);
    }
    ew_w32(ewram, r5 + 0x2Cu, slot);
    ew_w32(ewram, r5 + 0x44u, r4 + 4u);
    if (outR4 != NULL) *outR4 = slot;
    return 1u;
}

/*
 * RS 0x0804FC10 / BM 0x0804FC1C (asm/code_04.s:1413) - ScriptCmd_printWaitingRoomName
 * Table: RS 0x0804FC78 / BM 0x0804FC84. Returns 1; updated r4 in *outR4.
 */
u32 RomGbaTextCmdPrintWaitingRoomNameCb(u8 *ewram, const u8 *rom, u32 romSize,
                                        u32 tableAddr, u8 isBlueMoon,
                                        u32 slAddr, u32 r4, u32 r5,
                                        const struct RomGbaTextCmdCopyBytesCalls *calls, void *ctx,
                                        u32 *outR4) {
    u32 r1, r2, hi, tbl, base, src, slot;

    if (ewram == NULL || !ew_ok(r5, 0x68u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    ew_w8(ewram, r5 + 5u, (ew_r8(ewram, r5 + 5u) + 1u) & 0xFFu);
    r1 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
    r2 = tc2_mem_r8(ewram, rom, romSize, r4 + 3u);
    hi = r2 >> 4;
    if (hi != 0u) {
        u32 bufOff = 0x4Cu + ((hi - 1u) << 2);
        r1 = ew_ok(r5 + bufOff, 4u, 4u) ? ew_r32(ewram, r5 + bufOff) : 0u;
    }
    tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x0804FC84u : 0x0804FC78u);
    base = tc2_mem_r32(ewram, rom, romSize, tbl + ((r2 & 0x0Fu) << 2));
    if (base == 0u && ew_ok(slAddr, 0x48u, 4u)) {
        base = ew_r32(ewram, slAddr + 0x44u) + 0x70u;
    }
    src = base + (r1 << 2);
    slot = TEXT_BUF_BASE + (ew_r16(ewram, r5 + 0x64u) << 6);
    if (calls != NULL && calls->copyBytes != NULL) {
        calls->copyBytes(ctx, src, slot, 3u);
    }
    if (ew_ok(slot, 4u, 1u)) {
        ew_w8(ewram, slot + 3u, 0xE5u);
    }
    r4 = tc2_push_slot(ewram, r4, r5, 4u, slot);
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804FC80 / BM 0x0804FC8C (asm/code_04.s:1474) - ScriptCmd_printStoryData
 * Row table: RS 0x0804FCD8 / BM 0x0804FCE4; archive: RS 0x086E9AF8 / BM 0x086E95EC.
 */
u32 RomGbaTextCmdPrintStoryDataCb(u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 rowTableAddr, u32 archiveAddr, u8 isBlueMoon,
                                  u32 slAddr, u32 r4, u32 r5,
                                  const struct RomGbaTextCmdCopyBytesCalls *calls, void *ctx,
                                  u32 *outR4) {
    u32 gs, ch, rtbl, arc, idx, src, slot;

    if (ewram == NULL || !ew_ok(r5, 0x68u, 4u) || !ew_ok(slAddr, 0x44u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    ew_w8(ewram, r5 + 5u, (ew_r8(ewram, r5 + 5u) + 1u) & 0xFFu);
    gs = ew_r32(ewram, slAddr + 0x40u);
    ch = ew_ok(gs, 6u, 1u) ? ew_r8(ewram, gs + 5u) : 0u;
    rtbl = rowTableAddr ? rowTableAddr : (isBlueMoon ? 0x0804FCE4u : 0x0804FCD8u);
    idx = tc2_mem_r8(ewram, rom, romSize, rtbl + (ch << 2) + tc2_mem_r8(ewram, rom, romSize, r4 + 2u))
        + tc2_mem_r8(ewram, rom, romSize, r4 + 3u);
    arc = archiveAddr ? archiveAddr : (isBlueMoon ? 0x086E95ECu : 0x086E9AF8u);
    src = arc + tc2_mem_r16(ewram, rom, romSize, arc + (idx << 1));
    slot = TEXT_BUF_BASE + (ew_r16(ewram, r5 + 0x64u) << 6);
    if (calls != NULL && calls->copyBytes != NULL) {
        calls->copyBytes(ctx, src, slot, 0x40u);
    }
    r4 = tc2_push_slot(ewram, r4, r5, 4u, slot);
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804FCE8 / BM 0x0804FCF4 (asm/code_04.s:1528) - ScriptCmd_printStoryDataOption
 * Option rows: RS 0x0804FEC0 / BM 0x0804FECC; row starts: RS 0x0804FEA8 / BM 0x0804FEB4;
 * archive: RS 0x086E9AF8 / BM 0x086E95EC.
 */
u32 RomGbaTextCmdPrintStoryOptionCb(u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 optTableAddr, u32 rowStartsAddr, u32 archiveAddr, u8 isBlueMoon,
                                    u32 slAddr, u32 r4, u32 r5,
                                    const struct RomGbaTextCmdPrintStoryOptionCalls *calls, void *ctx,
                                    u32 *outR4) {
    u32 sr1 = 0u, sr4 = 0u, sr7 = 0u;
    u32 otbl, rtbl, arc, baseOpt, cur, b2, rem, gs, ch, idx, src, slot;

    if (ewram == NULL || !ew_ok(r5, 0x68u, 4u) || !ew_ok(slAddr, 0x44u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    ew_w8(ewram, r5 + 5u, (ew_r8(ewram, r5 + 5u) + 1u) & 0xFFu);
    if (calls != NULL && calls->getStoryInfo != NULL) {
        calls->getStoryInfo(ctx, &sr1, &sr4, &sr7);
    }
    otbl = optTableAddr ? optTableAddr : (isBlueMoon ? 0x0804FECCu : 0x0804FEC0u);
    baseOpt = tc2_mem_r8(ewram, rom, romSize, otbl + (sr7 << 2) + (sr4 - sr1));
    cur = baseOpt;
    b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
    rem = b2;
    while (cur != 0x0Du) {
        u32 set = (calls != NULL && calls->testEventFlag != NULL)
                ? calls->testEventFlag(ctx, 0x131u + cur)
                : 0u;
        if (set != 0u) {
            if (rem == 0u) break;
            rem--;
        }
        cur++;
    }
    ew_w8(ewram, r5 + 0x4Cu + b2, (cur - baseOpt) & 0xFFu);
    gs = ew_r32(ewram, slAddr + 0x40u);
    ch = ew_ok(gs, 6u, 1u) ? ew_r8(ewram, gs + 5u) : 0u;
    rtbl = rowStartsAddr ? rowStartsAddr : (isBlueMoon ? 0x0804FEB4u : 0x0804FEA8u);
    arc = archiveAddr ? archiveAddr : (isBlueMoon ? 0x086E95ECu : 0x086E9AF8u);
    idx = tc2_mem_r32(ewram, rom, romSize, rtbl + (ch << 2)) + cur;
    src = arc + tc2_mem_r16(ewram, rom, romSize, arc + (idx << 1));
    slot = TEXT_BUF_BASE + (ew_r16(ewram, r5 + 0x64u) << 6);
    if (calls != NULL && calls->copyBytes != NULL) {
        calls->copyBytes(ctx, src, slot, 0x40u);
    }
    r4 = tc2_push_slot(ewram, r4, r5, 3u, slot);
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804FD84 / BM 0x0804FD90 (asm/code_04.s:1610) - ScriptCmd_printStoryDataOptionRemaining
 */
u32 RomGbaTextCmdPrintStoryOptionRemainingCb(u8 *ewram, const u8 *rom, u32 romSize,
                                             u32 optTableAddr, u32 rowStartsAddr, u32 archiveAddr, u8 isBlueMoon,
                                             u32 slAddr, u32 r4, u32 r5,
                                             const struct RomGbaTextCmdPrintStoryOptionCalls *calls, void *ctx,
                                             u32 *outR4) {
    u32 sr1 = 0u, sr4 = 0u, sr7 = 0u;
    u32 otbl, rtbl, arc, baseOpt, skipTarget, cur, gs, ch, idx, src, slot;

    if (ewram == NULL || !ew_ok(r5, 0x68u, 4u) || !ew_ok(slAddr, 0x44u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    ew_w8(ewram, r5 + 5u, (ew_r8(ewram, r5 + 5u) + 1u) & 0xFFu);
    skipTarget = ew_r8(ewram, r5 + 0x50u);
    if (calls != NULL && calls->getStoryInfo != NULL) {
        calls->getStoryInfo(ctx, &sr1, &sr4, &sr7);
    }
    otbl = optTableAddr ? optTableAddr : (isBlueMoon ? 0x0804FECCu : 0x0804FEC0u);
    baseOpt = tc2_mem_r8(ewram, rom, romSize, otbl + (sr7 << 2) + (sr4 - sr1));
    skipTarget += baseOpt;
    cur = baseOpt;
    while (cur != 0x0Du) {
        u32 set = (calls != NULL && calls->testEventFlag != NULL)
                ? calls->testEventFlag(ctx, 0x131u + cur)
                : 0u;
        if (set != 0u && cur != skipTarget) {
            break;
        }
        cur++;
    }
    ew_w8(ewram, r5 + 0x51u, (cur - baseOpt) & 0xFFu);
    gs = ew_r32(ewram, slAddr + 0x40u);
    ch = ew_ok(gs, 6u, 1u) ? ew_r8(ewram, gs + 5u) : 0u;
    rtbl = rowStartsAddr ? rowStartsAddr : (isBlueMoon ? 0x0804FEB4u : 0x0804FEA8u);
    arc = archiveAddr ? archiveAddr : (isBlueMoon ? 0x086E95ECu : 0x086E9AF8u);
    idx = tc2_mem_r32(ewram, rom, romSize, rtbl + (ch << 2)) + cur;
    src = arc + tc2_mem_r16(ewram, rom, romSize, arc + (idx << 1));
    slot = TEXT_BUF_BASE + (ew_r16(ewram, r5 + 0x64u) << 6);
    if (calls != NULL && calls->copyBytes != NULL) {
        calls->copyBytes(ctx, src, slot, 0x40u);
    }
    r4 = tc2_push_slot(ewram, r4, r5, 2u, slot);
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804FE24 / BM 0x0804FE30 (asm/code_04.s:1694) - ScriptCmd_printStoryDataChosen
 */
u32 RomGbaTextCmdPrintStoryChosenCb(u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 optTableAddr, u32 rowStartsAddr, u32 archiveAddr, u8 isBlueMoon,
                                    u32 slAddr, u32 r4, u32 r5,
                                    const struct RomGbaTextCmdPrintStoryChosenCalls *calls, void *ctx,
                                    u32 *outR4) {
    u32 sr1 = 0u, sr4 = 0u, sr7 = 0u;
    u32 otbl, rtbl, arc, chosen, cur, gs, ch, idx, src, slot;

    if (ewram == NULL || !ew_ok(r5, 0x68u, 4u) || !ew_ok(slAddr, 0x44u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    ew_w8(ewram, r5 + 5u, (ew_r8(ewram, r5 + 5u) + 1u) & 0xFFu);
    chosen = ew_r8(ewram, r5 + 0x50u + tc2_mem_r8(ewram, rom, romSize, r4 + 2u));
    if (calls != NULL && calls->getStoryInfo != NULL) {
        calls->getStoryInfo(ctx, &sr1, &sr4, &sr7);
    }
    otbl = optTableAddr ? optTableAddr : (isBlueMoon ? 0x0804FECCu : 0x0804FEC0u);
    cur = tc2_mem_r8(ewram, rom, romSize, otbl + (sr7 << 2) + (sr4 - sr1)) + chosen;
    gs = ew_r32(ewram, slAddr + 0x40u);
    ch = ew_ok(gs, 6u, 1u) ? ew_r8(ewram, gs + 5u) : 0u;
    rtbl = rowStartsAddr ? rowStartsAddr : (isBlueMoon ? 0x0804FEB4u : 0x0804FEA8u);
    arc = archiveAddr ? archiveAddr : (isBlueMoon ? 0x086E95ECu : 0x086E9AF8u);
    idx = tc2_mem_r32(ewram, rom, romSize, rtbl + (ch << 2)) + cur;
    src = arc + tc2_mem_r16(ewram, rom, romSize, arc + (idx << 1));
    slot = TEXT_BUF_BASE + (ew_r16(ewram, r5 + 0x64u) << 6);
    if (calls != NULL && calls->copyBytes != NULL) {
        calls->copyBytes(ctx, src, slot, 0x40u);
    }
    r4 = tc2_push_slot(ewram, r4, r5, 3u, slot);
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804FED0 / BM 0x0804FEDC (asm/code_04.s:1777) - ScriptCmd_printBufferedShortString
 */
u32 RomGbaTextCmdPrintBufferedShortCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                      const struct RomGbaTextCmdCopyBytesCalls *calls, void *ctx,
                                      u32 *outR4) {
    u32 b2, src, slot;

    if (ewram == NULL || !ew_ok(r5, 0x68u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    ew_w8(ewram, r5 + 5u, (ew_r8(ewram, r5 + 5u) + 1u) & 0xFFu);
    b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
    src = ew_ok(r5 + 0x4Cu + b2, 4u, 4u) ? ew_r32(ewram, r5 + 0x4Cu + b2) : 0u;
    slot = TEXT_BUF_BASE + (ew_r16(ewram, r5 + 0x64u) << 6);
    if (calls != NULL && calls->copyBytes != NULL) {
        calls->copyBytes(ctx, src, slot, 3u);
    }
    if (ew_ok(slot, 4u, 1u)) {
        ew_w8(ewram, slot + 3u, 0xE5u);
    }
    r4 = tc2_push_slot(ewram, r4, r5, 3u, slot);
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804FF10 / BM 0x0804FF1C (asm/code_04.s:1812) - ScriptCmd_printShortString
 */
u32 RomGbaTextCmdPrintShortCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                              const struct RomGbaTextCmdCopyBytesCalls *calls, void *ctx,
                              u32 *outR4) {
    u32 b2, src, slot;

    if (ewram == NULL || !ew_ok(r5, 0x68u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    ew_w8(ewram, r5 + 5u, (ew_r8(ewram, r5 + 5u) + 1u) & 0xFFu);
    b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
    src = r5 + 0x4Cu + (b2 << 2);
    slot = TEXT_BUF_BASE + (ew_r16(ewram, r5 + 0x64u) << 6);
    if (calls != NULL && calls->copyBytes != NULL) {
        calls->copyBytes(ctx, src, slot, 3u);
    }
    if (ew_ok(slot, 4u, 1u)) {
        ew_w8(ewram, slot + 3u, 0xE5u);
    }
    r4 = tc2_push_slot(ewram, r4, r5, 3u, slot);
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/* ==================== SOUND COMMANDS ==================== */

/* RS 0x08050070 / BM 0x0805007C (PlaySoundEffect) & RS 0x08050084 / BM 0x08050090 (BN4_PLAY_MUSIC) */
u32 RomGbaTextCmdSoundU16Cb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4,
                            void (*soundFn)(void *ctx, u32 id), void *ctx, u32 *outR4) {
    u32 id = tc2_mem_r8(ewram, rom, romSize, r4 + 2u)
           | (tc2_mem_r8(ewram, rom, romSize, r4 + 3u) << 8);
    if (soundFn != NULL) {
        soundFn(ctx, id);
    }
    if (outR4 != NULL) *outR4 = r4 + 4u;
    return 1u;
}

/*
 * RS 0x08050098 (clear 0x40), 0x080500A8 (set 0x40), 0x080500DC (clear 0x80),
 * 0x080500EC (set 0x80), 0x080504EC (set 0x1000) - 2-byte flag toggle commands.
 */
u32 RomGbaTextCmdFlagMask2Cb(u32 r4, u32 mask,
                             void (*flagFn)(void *ctx, u32 mask), void *ctx, u32 *outR4) {
    if (flagFn != NULL) {
        flagFn(ctx, mask);
    }
    if (outR4 != NULL) *outR4 = r4 + 2u;
    return 1u;
}

/* RS 0x080500B8 (soundStop), 0x080504A4 (cancelSonar), 0x080504E0 (giveAllPrograms) */
u32 RomGbaTextCmdCallVoid2Cb(u32 r4, void (*voidFn)(void *ctx), void *ctx, u32 *outR4) {
    if (voidFn != NULL) {
        voidFn(ctx);
    }
    if (outR4 != NULL) *outR4 = r4 + 2u;
    return 1u;
}

/* RS 0x080500C4 / BM 0x080500D0 (asm/code_04.s:2053) - ScriptCmd_soundFadeOut */
u32 RomGbaTextCmdSoundFadeOutCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 r4,
                                void (*fadeOutFn)(void *ctx, u32 a, u32 b), void *ctx, u32 *outR4) {
    u32 b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
    u32 b3 = tc2_mem_r8(ewram, rom, romSize, r4 + 3u);
    if (fadeOutFn != NULL) {
        fadeOutFn(ctx, b2, b3);
    }
    if (ewram != NULL && ew_ok(slAddr, 0x44u, 4u)) {
        u32 gs = ew_r32(ewram, slAddr + 0x40u);
        if (ew_ok(gs, 0x1Au, 1u)) {
            ew_w8(ewram, gs + 0x19u, 0xFFu);
        }
    }
    if (outR4 != NULL) *outR4 = r4 + 4u;
    return 1u;
}

/* RS 0x080500FC / BM 0x08050108 (asm/code_04.s:2090) - ScriptCmd_soundPlayAreaBGM */
u32 RomGbaTextCmdSoundAreaBgmCb(u32 r4, const struct RomGbaTextCmdSoundAreaBgmCalls *calls,
                                void *ctx, u32 *outR4) {
    if (calls != NULL) {
        if (calls->step1 != NULL) calls->step1(ctx);
        if (calls->step2 != NULL) calls->step2(ctx);
    }
    if (outR4 != NULL) *outR4 = r4 + 2u;
    return 1u;
}

/* RS 0x0805010C / BM 0x08050118 (asm/code_04.s:2100) - ScriptCmd_soundFadeInBGM */
u32 RomGbaTextCmdSoundFadeInCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4,
                               void (*fadeInFn)(void *ctx, u32 a, u32 b, u32 vol),
                               void *ctx, u32 *outR4) {
    u32 b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
    u32 b3 = tc2_mem_r8(ewram, rom, romSize, r4 + 3u);
    if (fadeInFn != NULL) {
        fadeInFn(ctx, b2, b3, 0x1Fu);
    }
    if (outR4 != NULL) *outR4 = r4 + 4u;
    return 1u;
}

/* RS 0x08050124 / BM 0x08050130 - Skip sound group by u32 table (RS 0x08050134 / BM 0x08050140) */
u32 RomGbaTextSkipByWordTableB(const u8 *ewram, const u8 *rom, u32 romSize,
                               u32 tableAddr, u8 isBlueMoon, u32 r4) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x08050140u : 0x08050134u);
    u32 sub = tc2_mem_r8(ewram, rom, romSize, r4 + 1u);
    return r4 + tc2_mem_r32(ewram, rom, romSize, tbl + (sub << 2));
}

/* ==================== CALL COMMANDS ==================== */

/* RS 0x08050458 / BM 0x08050464 (asm/code_04.s:2564) - ScriptCmd_callSave */
u32 RomGbaTextCmdCallSaveCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                            const struct RomGbaTextCmdCallSaveCalls *calls, void *ctx, u32 *outR4) {
    u32 res = (calls != NULL && calls->saveGame != NULL) ? calls->saveGame(ctx) : 0u;
    u32 lbl;
    if (res == 0u && calls != NULL && calls->playSfx != NULL) {
        calls->playSfx(ctx, 0x74u);
    }
    lbl = tc2_mem_r8(ewram, rom, romSize, r4 + 2u + res);
    if (lbl != 0xFFu) {
        if (calls != NULL && calls->jumpToLabel != NULL) {
            r4 = calls->jumpToLabel(ctx, lbl, r4, r5);
        }
    } else {
        r4 += 5u;
    }
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/* RS 0x08050488 / BM 0x08050494 (asm/code_04.s:2591) - ScriptCmd_callTournament */
u32 RomGbaTextCmdCallTournamentCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4,
                                  const struct RomGbaTextCmdCallTournamentCalls *calls,
                                  void *ctx, u32 *outR4) {
    if (calls != NULL) {
        if (calls->fade != NULL) calls->fade(ctx, 0x0Cu, 0x10u);
        if (calls->openBracket != NULL) {
            calls->openBracket(ctx,
                               tc2_mem_r8(ewram, rom, romSize, r4 + 2u),
                               tc2_mem_r8(ewram, rom, romSize, r4 + 3u),
                               tc2_mem_r8(ewram, rom, romSize, r4 + 4u));
        }
    }
    if (outR4 != NULL) *outR4 = r4 + 5u;
    return 1u;
}

/* RS 0x080504B0 / BM 0x080504BC (asm/code_04.s:2616) - ScriptCmd_callBufferTerryPassword */
u32 RomGbaTextCmdCallTerryPasswordCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                     u32 tableAddr, u8 isBlueMoon, u32 r4,
                                     void (*indirectFn)(void *ctx, u32 target, u32 arg0),
                                     void *ctx, u32 *outR4) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x080515C0u : 0x080515B4u);
    u32 b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
    u32 b3 = tc2_mem_r8(ewram, rom, romSize, r4 + 3u);
    u32 target = tc2_mem_r32(ewram, rom, romSize, tbl + (b2 << 2));
    if (indirectFn != NULL) {
        indirectFn(ctx, target, b3);
    }
    if (outR4 != NULL) *outR4 = r4 + 4u;
    return 1u;
}

/* RS 0x080504CC / BM 0x080504D8 (asm/code_04.s:2634) - ScriptCmd_callWorldMap */
u32 RomGbaTextCmdCallWorldMapCb(u32 r4, const struct RomGbaTextCmdCallWorldMapCalls *calls,
                                void *ctx, u32 *outR4) {
    if (calls != NULL) {
        if (calls->fade != NULL) calls->fade(ctx, 0x0Cu, 0x0Cu);
        if (calls->openWorldMap != NULL) calls->openWorldMap(ctx);
    }
    if (outR4 != NULL) *outR4 = r4 + 2u;
    return 1u;
}

/* RS 0x08050500 / BM 0x0805050C (asm/code_04.s:2668) - ScriptCmd_callFreeTournament */
u32 RomGbaTextCmdCallFreeTournamentCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                      const struct RomGbaTextCmdCallFreeTournamentCalls *calls,
                                      void *ctx, u32 *outR4) {
    u32 res = (calls != NULL && calls->openFreeBracket != NULL) ? calls->openFreeBracket(ctx) : 0u;
    u32 lbl;
    if (res != 0u) {
        if (calls != NULL && calls->fade != NULL) calls->fade(ctx, 0x0Cu, 0x10u);
        res = 1u;
    }
    lbl = tc2_mem_r8(ewram, rom, romSize, r4 + 2u + res);
    if (lbl != 0xFFu) {
        if (calls != NULL && calls->jumpToLabel != NULL) {
            r4 = calls->jumpToLabel(ctx, lbl, r4, r5);
        }
    } else {
        r4 += 4u;
    }
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/* RS 0x0805052C / BM 0x08050538 (asm/code_04.s:2693) - ScriptCmd_callCheckOutsideJackIn */
u32 RomGbaTextCmdCheckOutsideJackInCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                      const struct RomGbaTextCmdCheckOutsideJackInCalls *calls,
                                      void *ctx, u32 *outR4) {
    u32 v = (calls != NULL && calls->getVar8 != NULL) ? calls->getVar8(ctx, 0x29u) : 0u;
    u32 idx = (v == 1u) ? 0u : 1u;
    u32 lbl = tc2_mem_r8(ewram, rom, romSize, r4 + 2u + idx);
    if (lbl != 0xFFu) {
        if (calls != NULL && calls->jumpToLabel != NULL) {
            r4 = calls->jumpToLabel(ctx, lbl, r4, r5);
        }
    } else {
        r4 += 4u;
    }
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * Byte length-table skip helpers:
 * - RS 0x08050554 (BM 0x08050560): tbl RS 0x08050564 / BM 0x08050570
 * - RS 0x08051460 (BM 0x0805146C): tbl RS 0x08051470 / BM 0x0805147C
 * - RS 0x080514CC (BM 0x080514D8): tbl RS 0x080514DC / BM 0x080514E8
 */
u32 RomGbaTextSkipByByteTableIo(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 tableAddr, u32 r4) {
    u32 sub = tc2_mem_r8(ewram, rom, romSize, r4 + 1u);
    return r4 + tc2_mem_r8(ewram, rom, romSize, tableAddr + sub);
}

/* ==================== POSITION COMMANDS ==================== */

/* RS 0x080505B0 / BM 0x080505BC (asm/code_04.s:2761) - ScriptCmd_positionBox */
u32 RomGbaTextCmdPositionBox(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x20u, 1u)) {
        u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x080505F0u : 0x080505E4u);
        u32 style = tc2_mem_r8(ewram, rom, romSize, r4 + 4u);
        u32 row = tbl + (style << 3);
        u32 x = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
        u32 y = tc2_mem_r8(ewram, rom, romSize, r4 + 3u);
        u32 w = tc2_mem_r32(ewram, rom, romSize, row);
        u32 h = tc2_mem_r32(ewram, rom, romSize, row + 4u);
        ew_w8(ewram, r5 + 0x15u, style);
        ew_w8(ewram, r5 + 0x1Cu, x);
        ew_w8(ewram, r5 + 0x1Eu, w);
        ew_w8(ewram, r5 + 0x1Au, ((x + w - 2u) << 3) & 0xFFu);
        ew_w8(ewram, r5 + 0x1Du, y);
        ew_w8(ewram, r5 + 0x1Fu, h);
        ew_w8(ewram, r5 + 0x1Bu, ((y + h - 2u) << 3) & 0xFFu);
    }
    if (outR4 != NULL) *outR4 = r4 + 5u;
    return 1u;
}

/* RS 0x080505F4, 0x08050620 (+2, r0=1) and 0x08050678, 0x08050680, 0x08050688 (+3, r0=1) */
u32 RomGbaTextCmdPositionSkipN(u32 r4, u32 delta, u32 *outR4) {
    if (outR4 != NULL) *outR4 = r4 + delta;
    return 1u;
}

/* RS 0x080505FC / BM 0x08050608 (asm/code_04.s:2804) - ScriptCmd_positionText */
u32 RomGbaTextCmdPositionText(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x95u, 1u)) {
        u32 x = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
        u32 y = tc2_mem_r8(ewram, rom, romSize, r4 + 3u);
        u32 lines = tc2_mem_r8(ewram, rom, romSize, r4 + 4u);
        ew_w8(ewram, r5 + 0x18u, x);
        ew_w8(ewram, r5 + 0x1Au, (x + 0xA3u) & 0xFFu);
        ew_w8(ewram, r5 + 0x19u, y);
        ew_w8(ewram, r5 + 0x1Bu, (y + lines * 12u) & 0xFFu);
        ew_w8(ewram, r5 + 0x94u, x);
    }
    if (outR4 != NULL) *outR4 = r4 + 5u;
    return 1u;
}

/* RS 0x08050628 / BM 0x08050634 (asm/code_04.s:2834) - ScriptCmd_positionArrow */
u32 RomGbaTextCmdPositionArrow(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x1Cu, 1u)) {
        ew_w8(ewram, r5 + 0x1Au, tc2_mem_r8(ewram, rom, romSize, r4 + 2u));
        ew_w8(ewram, r5 + 0x1Bu, tc2_mem_r8(ewram, rom, romSize, r4 + 3u));
    }
    if (outR4 != NULL) *outR4 = r4 + 4u;
    return 1u;
}

/* RS 0x08050638 / BM 0x08050644 (asm/code_04.s:2846) - ScriptCmd_positionMugshot */
u32 RomGbaTextCmdPositionMugshot(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x8Cu, 4u)) {
        ew_w32(ewram, r5 + 0x84u, tc2_mem_r8(ewram, rom, romSize, r4 + 2u));
        ew_w32(ewram, r5 + 0x88u, tc2_mem_r8(ewram, rom, romSize, r4 + 3u));
    }
    if (outR4 != NULL) *outR4 = r4 + 4u;
    return 1u;
}

/* RS 0x08050690 / BM 0x0805069C (asm/code_04.s:2910) - ScriptCmd_positionTextPrinter */
u32 RomGbaTextCmdPositionTextPrinter(u8 *ewram, const u8 *rom, u32 romSize,
                                     u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x80u, 4u)) {
        u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x0804E054u : 0x0804E04Cu);
        u32 b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
        u32 b3 = tc2_mem_r8(ewram, rom, romSize, r4 + 3u);
        u32 val = tc2_mem_r32(ewram, rom, romSize, tbl + ((b2 - 1u) << 2)) + (b3 << 2);
        ew_w32(ewram, r5 + 0x7Cu, val);
        ew_w32(ewram, r5 + 0x70u, val);
    }
    if (outR4 != NULL) *outR4 = r4 + 4u;
    return 1u;
}

/* RS 0x080506B0 / BM 0x080506BC (asm/code_04.s:2930) - Skip position group */
u32 RomGbaTextSkipPositionGroupCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                                  void (*onTextPrinterFn)(void *ctx, u32 r4, u32 r5), void *ctx) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x080506D4u : 0x080506C8u);
    u32 sub = tc2_mem_r8(ewram, rom, romSize, r4 + 1u);
    u32 len = tc2_mem_r8(ewram, rom, romSize, tbl + sub);
    if (sub == 0x0Au && onTextPrinterFn != NULL) {
        onTextPrinterFn(ctx, r4, r5);
    }
    return r4 + len;
}

/* ==================== MENU / STORY / INPUT COMMANDS ==================== */

/* RS 0x08050BA4 / BM 0x08050BB0 (asm/code_04.s:3625) - ScriptCmd_menuOptionNumberTrader */
u32 RomGbaTextCmdNumberTraderOption(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x58u, 1u)) {
        ew_w8(ewram, r5 + 0x4Cu + tc2_mem_r8(ewram, rom, romSize, r4 + 2u), 0u);
    }
    if (outR4 != NULL) *outR4 = r4 + 3u;
    return 1u;
}

/* RS 0x08050BB4 / BM 0x08050BC0 (asm/code_04.s:3637) - ScriptCmd_menuSelectNumberTrader */
u32 RomGbaTextCmdNumberTraderSelectCb(u8 *ewram, u32 r4, u32 r5,
                                      const struct RomGbaTextCmdNumberTraderSelectCalls *calls,
                                      void *ctx, u32 *outR4) {
    u32 t, st, keys;

    if (ewram == NULL || !ew_ok(r5, 0x7Cu, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 1u);
    t = ew_r16(ewram, r5 + 0x0Cu);
    if ((s32)t > 0) {
        ew_w16(ewram, r5 + 0x0Cu, t - 1u);
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    st = ew_r8(ewram, r5 + 4u);
    if (st != 1u) {
        ew_w8(ewram, r5 + 0x13u, 0u);
        ew_w8(ewram, r5 + 4u, 1u);
        if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 0x10u);
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    keys = ew_r16(ewram, r5 + 0x26u);
    if ((keys & 1u) != 0u) {
        if (ew_r8(ewram, r5 + 0x13u) == 8u) {
            if (calls != NULL && calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Eu));
            if (calls != NULL && calls->clearFlag != NULL) calls->clearFlag(ctx, 0x10u);
            if (calls != NULL && calls->clearWindowFlag != NULL) calls->clearWindowFlag(ctx, 7u);
            if (calls != NULL && calls->setWindowFlag != NULL) calls->setWindowFlag(ctx, ew_r8(ewram, r5 + 0x13u));
            ew_w8(ewram, r5 + 4u, 0u);
            ew_w16(ewram, r5 + 0x0Cu, 0u);
            ew_w32(ewram, r5 + 0x78u, 4u);
            if (calls != NULL && calls->setWindowFlag != NULL) calls->setWindowFlag(ctx, 0x20u);
            r4 += 2u;
        }
    } else if ((keys & 8u) != 0u && ew_r8(ewram, r5 + 0x13u) != 8u) {
        if (calls != NULL && calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
        ew_w8(ewram, r5 + 0x13u, 8u);
    }
    if (outR4 != NULL) *outR4 = r4;
    return 0u;
}

/* RS 0x08050C38 / BM 0x08050C44 (asm/code_04.s:3703) - ScriptCmd_menuOptionNumber */
u32 RomGbaTextCmdMenuOptionNumber(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x58u, 1u)) {
        u32 b1 = tc2_mem_r8(ewram, rom, romSize, r4 + 1u);
        u32 b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
        u32 v = (b1 == 2u) ? 0u : ((b1 == 4u) ? 1u : 0x0Bu);
        ew_w8(ewram, r5 + 0x4Cu + b2, v);
    }
    if (outR4 != NULL) *outR4 = r4 + 3u;
    return 1u;
}

/* RS 0x08050C54 / BM 0x08050C60 (asm/code_04.s:3722) - ScriptCmd_menuOptionName */
u32 RomGbaTextCmdMenuOptionName(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 slAddr, u32 r4, u32 r5, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x58u, 1u) && ew_ok(slAddr, 0x48u, 4u)) {
        u32 b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
        u32 p = ew_r32(ewram, slAddr + 0x44u);
        u32 v = 0x0Bu;
        if (ew_ok(p, 0x71u + b2, 1u) && ew_r8(ewram, p + 0x0Du) != 0u) {
            v = ew_r8(ewram, p + 0x70u + b2);
        }
        ew_w8(ewram, r5 + 0x4Cu + b2, v);
    }
    if (outR4 != NULL) *outR4 = r4 + 3u;
    return 1u;
}

/* RS 0x08050C70 / BM 0x08050C7C (asm/code_04.s:3741) - ScriptCmd_menuSelectBufferedPassword */
u32 RomGbaTextCmdSelectPasswordCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                  const struct RomGbaTextCmdSelectPasswordCalls *calls,
                                  void *ctx, u32 *outR4) {
    u32 t, st, b1, keys, lastSlot, lblOff = 0u;
    int doJump = 0;

    if (ewram == NULL || !ew_ok(r5, 0x84u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 1u);
    t = ew_r16(ewram, r5 + 0x0Cu);
    if ((s32)t > 0) {
        ew_w16(ewram, r5 + 0x0Cu, t - 1u);
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    st = ew_r8(ewram, r5 + 4u);
    if (st != 1u) {
        ew_w8(ewram, r5 + 0x13u, 0u);
        ew_w8(ewram, r5 + 4u, 1u);
        if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 0x10u);
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    b1 = tc2_mem_r8(ewram, rom, romSize, r4 + 1u);
    keys = ew_r16(ewram, r5 + 0x26u);
    if (b1 != 5u && (keys & 2u) != 0u) {
        if (calls != NULL && calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Au));
        lblOff = 4u;
        doJump = 1;
    } else if ((keys & 1u) != 0u) {
        lastSlot = ew_r32(ewram, r5 + 0x80u) - 1u;
        if (ew_r8(ewram, r5 + 0x13u) == lastSlot) {
            u32 ok;
            if (calls != NULL && calls->clearFlag != NULL) calls->clearFlag(ctx, 0x10u);
            ew_w8(ewram, r5 + 4u, 0u);
            ew_w16(ewram, r5 + 0x0Cu, 0u);
            ew_w32(ewram, r5 + 0x78u, 4u);
            if (calls != NULL && calls->setWindowFlag != NULL) calls->setWindowFlag(ctx, 0x20u);
            if (b1 == 3u) {
                ok = (calls != NULL && calls->validateNumber != NULL) ? calls->validateNumber(ctx, r5) : 0u;
            } else {
                ok = (calls != NULL && calls->validateWord != NULL) ? calls->validateWord(ctx, r5) : 0u;
            }
            if (ok != 0u) {
                if (calls != NULL && calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Eu));
                lblOff = 2u;
            } else {
                lblOff = 3u;
            }
            doJump = 1;
        }
    } else if ((keys & 8u) != 0u) {
        lastSlot = ew_r32(ewram, r5 + 0x80u) - 1u;
        if (ew_r8(ewram, r5 + 0x13u) != lastSlot) {
            if (calls != NULL && calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
            ew_w8(ewram, r5 + 0x13u, lastSlot & 0xFFu);
        }
    }

    if (doJump) {
        u32 lbl = tc2_mem_r8(ewram, rom, romSize, r4 + lblOff);
        if (lbl != 0xFFu) {
            ew_w32(ewram, r5 + 0x78u, 6u);
            if (calls != NULL && calls->jumpToLabel != NULL) {
                r4 = calls->jumpToLabel(ctx, lbl, r4, r5);
            }
            if (outR4 != NULL) *outR4 = r4;
            return 1u;
        }
        r4 += 5u;
    }
    if (outR4 != NULL) *outR4 = r4;
    return 0u;
}

/* RS 0x08050DA8 / BM 0x08050DB4 (asm/code_04.s:3911) - ScriptCmd_menuRegisterName */
u32 RomGbaTextCmdRegisterName(u8 *ewram, u32 slAddr, u32 r4, u32 r5, u32 *outR4) {
    if (ewram != NULL && ew_ok(slAddr, 0x48u, 4u) && ew_ok(r5, 0x50u, 4u)) {
        u32 dst = ew_r32(ewram, slAddr + 0x44u);
        if (ew_ok(dst, 0x74u, 4u)) {
            ew_w32(ewram, dst + 0x70u, ew_r32(ewram, r5 + 0x4Cu));
        }
    }
    if (outR4 != NULL) *outR4 = r4 + 2u;
    return 1u;
}

/* RS 0x08050DD0 / BM 0x08050DDC (asm/code_04.s:3938) - ScriptCmd_menuSelectStoryData */
u32 RomGbaTextCmdSelectStoryDataCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                   const struct RomGbaTextCmdSelectStoryDataCalls *calls,
                                   void *ctx, u32 *outR4) {
    u32 t, st, keys, lblOff = 0u;
    int doJump = 0;

    if (ewram == NULL || !ew_ok(r5, 0x7Cu, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 1u);
    t = ew_r16(ewram, r5 + 0x0Cu);
    if ((s32)t > 0) {
        ew_w16(ewram, r5 + 0x0Cu, t - 1u);
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    st = ew_r8(ewram, r5 + 4u);
    if (st != 1u) {
        ew_w8(ewram, r5 + 0x13u, 0u);
        ew_w8(ewram, r5 + 4u, 1u);
        if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 0x10u);
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    keys = ew_r16(ewram, r5 + 0x26u);
    if ((keys & 2u) != 0u) {
        if (calls != NULL && calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Au));
        lblOff = 4u;
        doJump = 1;
    } else if ((keys & 1u) != 0u) {
        if (calls != NULL && calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Eu));
        if (calls != NULL && calls->clearFlag != NULL) calls->clearFlag(ctx, 0x10u);
        ew_w8(ewram, r5 + 4u, 0u);
        ew_w16(ewram, r5 + 0x0Cu, 0u);
        ew_w32(ewram, r5 + 0x78u, 4u);
        if (calls != NULL && calls->setWindowFlag != NULL) calls->setWindowFlag(ctx, 0x20u);
        if (tc2_mem_r8(ewram, rom, romSize, r4 + 2u) == 0u) {
            u32 sel = ew_r8(ewram, r5 + 0x13u);
            ew_w8(ewram, r5 + 0x50u, ew_r8(ewram, r5 + 0x4Cu + sel));
        }
        lblOff = 3u;
        doJump = 1;
    }

    if (doJump) {
        u32 lbl = tc2_mem_r8(ewram, rom, romSize, r4 + lblOff);
        if (lbl != 0xFFu) {
            ew_w32(ewram, r5 + 0x78u, 6u);
            if (calls != NULL && calls->jumpToLabel != NULL) {
                r4 = calls->jumpToLabel(ctx, lbl, r4, r5);
            }
        } else {
            r4 += 5u;
        }
    }
    if (outR4 != NULL) *outR4 = r4;
    return 0u;
}

/* RS 0x08050E70 / BM 0x08050E7C (asm/code_04.s:4023) - ScriptCmd_menuCheckStoryDataInput */
u32 RomGbaTextCmdCheckStoryInputCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                   const struct RomGbaTextCmdCheckStoryInputCalls *calls,
                                   void *ctx, u32 *outR4) {
    u32 res, lbl;
    if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 1u);
    res = (calls != NULL && calls->checkInput != NULL) ? calls->checkInput(ctx, r5) : 0u;
    lbl = tc2_mem_r8(ewram, rom, romSize, r4 + 2u + res);
    if (lbl != 0xFFu) {
        if (calls != NULL && calls->jumpToLabel != NULL) {
            r4 = calls->jumpToLabel(ctx, lbl, r4, r5);
        }
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    if (outR4 != NULL) *outR4 = r4 + 4u;
    return 0u;
}

/* RS 0x08050EA4 / BM 0x08050EB0 (asm/code_04.s:4056) - ScriptCmd_menuBufferCorrectStoryData */
u32 RomGbaTextCmdBufferCorrectStoryCb(u8 *ewram, const u8 *rom, u32 romSize,
                                      u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                                      void (*getStoryInfo)(void *ctx, u32 *outR1, u32 *outR4, u32 *outR7),
                                      void *ctx, u32 *outR4) {
    u32 sr1 = 0u, sr4 = 0u, sr7 = 0u;
    u32 tbl, v;
    if (ewram != NULL && ew_ok(r5, 0x58u, 4u)) {
        ew_w32(ewram, r5 + 0x50u, 0u);
        if (getStoryInfo != NULL) getStoryInfo(ctx, &sr1, &sr4, &sr7);
        tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x08050EE0u : 0x08050ED4u);
        v = tc2_mem_r8(ewram, rom, romSize, tbl + (sr7 << 2) + (sr4 - sr1));
        ew_w32(ewram, r5 + 0x54u, (v == 1u) ? 0u : 0x100u);
    }
    if (outR4 != NULL) *outR4 = r4 + 2u;
    return 1u;
}

/* RS 0x08050EE4 / BM 0x08050EF0 (asm/code_04.s:4091) - ScriptCmd_menuFinishStory */
u32 RomGbaTextCmdFinishStoryCb(const u8 *ewram, const u8 *rom, u32 romSize,
                               u32 tableAddr, u8 isBlueMoon, u32 r4,
                               const struct RomGbaTextCmdFinishStoryCalls *calls,
                               void *ctx, u32 *outR4) {
    u32 sr1 = 0u, sr4 = 0u, sr7 = 0u, r1b = 0u, r4b = 0u, r7b = 0u;
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x08050F60u : 0x08050F54u);
    u32 d1, d2;

    if (calls != NULL && calls->getStoryInfo != NULL) {
        calls->getStoryInfo(ctx, &sr1, &sr4, &sr7);
    }
    d1 = sr4 - sr1;
    if (calls != NULL && calls->setEventFlag != NULL) {
        calls->setEventFlag(ctx, tc2_mem_r16(ewram, rom, romSize, tbl + 4u) + d1);
        calls->setEventFlag(ctx, tc2_mem_r16(ewram, rom, romSize, tbl + 2u) + d1);
    }
    if (calls != NULL && calls->getStoryRank != NULL) {
        calls->getStoryRank(ctx, &r1b, &r4b, &r7b);
    }
    d2 = r4b - r1b;
    if (calls != NULL && calls->setEventFlag != NULL) {
        calls->setEventFlag(ctx, tc2_mem_r16(ewram, rom, romSize, tbl) + d2);
    }
    if (r7b == 3u && calls != NULL) {
        if (calls->clearEventFlagHL != NULL) {
            calls->clearEventFlagHL(ctx, 0x11u, 0u);
            calls->clearEventFlagHL(ctx, 0x11u, 1u);
        }
        if (d2 == 3u && calls->setEventFlagPair != NULL) calls->setEventFlagPair(ctx, 0x11u, 0u);
        if (d2 == 4u && calls->setEventFlagPair != NULL) calls->setEventFlagPair(ctx, 0x11u, 1u);
    }
    if (outR4 != NULL) *outR4 = r4 + 2u;
    return 1u;
}

/* RS 0x08050F5C / BM 0x08050F68 (asm/code_04.s:4149) - ScriptCmd_menuDeleteStoryData */
u32 RomGbaTextCmdDeleteStoryDataCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 tableAddr, u8 isBlueMoon, u32 r4,
                                   const struct RomGbaTextCmdDeleteStoryDataCalls *calls,
                                   void *ctx, u32 *outR4) {
    u32 sr1 = 0u, sr4 = 0u, sr7 = 0u;
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x08050FA8u : 0x08050F9Cu);
    u32 rec, base, cnt, flg;
    s32 k;

    if (calls != NULL && calls->getStoryInfo != NULL) {
        calls->getStoryInfo(ctx, &sr1, &sr4, &sr7);
    }
    rec = tbl + (sr4 << 2);
    base = tc2_mem_r8(ewram, rom, romSize, rec);
    cnt = tc2_mem_r8(ewram, rom, romSize, rec + 1u);
    for (k = (s32)cnt - 1; k >= 0; k--) {
        if (calls != NULL && calls->inventoryTakeItem != NULL) {
            calls->inventoryTakeItem(ctx, base + (u32)k, 1u);
        }
    }
    flg = tc2_mem_r16(ewram, rom, romSize, rec + 2u);
    if (calls != NULL && calls->clearEventFlagRange != NULL) {
        calls->clearEventFlagRange(ctx, flg, cnt);
    }
    if (outR4 != NULL) *outR4 = r4 + 2u;
    return 1u;
}

/* RS 0x08050FD0 / BM 0x08050FDC (asm/code_04.s:4199) - ScriptCmd_menuCancelStory */
u32 RomGbaTextCmdCancelStoryCb(const u8 *ewram, const u8 *rom, u32 romSize,
                               u32 tableAddr, u8 isBlueMoon, u32 r4,
                               const struct RomGbaTextCmdCancelStoryCalls *calls,
                               void *ctx, u32 *outR4) {
    u32 sr1 = 0u, sr4 = 0u, sr7 = 0u;
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x08051000u : 0x08050FF4u);
    if (calls != NULL && calls->getStoryInfo != NULL) {
        calls->getStoryInfo(ctx, &sr1, &sr4, &sr7);
    }
    if (calls != NULL && calls->clearEventFlag != NULL) {
        calls->clearEventFlag(ctx, tc2_mem_r16(ewram, rom, romSize, tbl) + (sr4 - sr1));
    }
    if (outR4 != NULL) *outR4 = r4 + 2u;
    return 1u;
}

/* RS 0x08050FF8 / BM 0x08051004 (asm/code_04.s:4222) - ScriptCmd_menuNextStory */
u32 RomGbaTextCmdNextStoryCb(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 tableAddr, u8 isBlueMoon, u32 r4,
                             const struct RomGbaTextCmdNextStoryCalls *calls,
                             void *ctx, u32 *outR4) {
    u32 r1 = 0u, r3 = 0u, r4b = 0u;
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x08051054u : 0x08051048u);
    u32 d;

    if (calls != NULL && calls->getStoryRank != NULL) {
        calls->getStoryRank(ctx, &r1, &r3, &r4b);
    }
    d = r4b - r1;
    if (calls != NULL && calls->setEventFlag != NULL) {
        calls->setEventFlag(ctx, tc2_mem_r16(ewram, rom, romSize, tbl) + d);
    }
    if (r3 == 3u && calls != NULL) {
        if (calls->clearEventFlagHL != NULL) {
            calls->clearEventFlagHL(ctx, 0x11u, 0u);
            calls->clearEventFlagHL(ctx, 0x11u, 1u);
        }
        if (d == 3u && calls->setEventFlagPair != NULL) calls->setEventFlagPair(ctx, 0x11u, 0u);
        if (d == 4u && calls->setEventFlagPair != NULL) calls->setEventFlagPair(ctx, 0x11u, 1u);
    }
    if (outR4 != NULL) *outR4 = r4 + 2u;
    return 1u;
}

/* RS 0x0805104C / BM 0x08051058 (asm/code_04.s:4265) - ScriptCmd_menuBufferCorrectRiddleAnswer */
u32 RomGbaTextCmdBufferRiddleAnswerCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                      void (*unpackRiddleFn)(void *ctx, u32 packed),
                                      void *ctx, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x54u, 4u)) {
        u32 b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
        u32 packed;
        ew_w32(ewram, r5 + 0x50u, 0u);
        ew_w32(ewram, r5 + 0x4Cu, ew_r8(ewram, 0x02001540u + b2 + 1u));
        packed = ew_r32(ewram, 0x02001540u + (b2 << 2) + 4u);
        if (unpackRiddleFn != NULL) {
            unpackRiddleFn(ctx, packed);
        }
    }
    if (outR4 != NULL) *outR4 = r4 + 3u;
    return 1u;
}

/* Helper for the 4 skip-side input rollers (draw via IWRAM 0x03006A4D). */
static u32 tc2_roller_draw(const u8 *ewram, const u8 *rom, u32 romSize,
                           u32 lineTableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                           u32 addOne, int guardLineZero,
                           const struct RomGbaTextSkipInputRollerCalls *calls, void *ctx) {
    u32 b2 = tc2_mem_r8(ewram, rom, romSize, r4 + 2u);
    u32 glyph = ew_r8(ewram, r5 + 0x4Cu + b2) + addOne;
    u32 tileOff = ew_r32(ewram, r5 + 0x70u) << 2;
    u32 line = ew_r8(ewram, r5 + 0x0Fu);
    u32 lineBase = 0u;
    if (!guardLineZero || line != 0u) {
        u32 tbl = lineTableAddr ? lineTableAddr : (isBlueMoon ? 0x0804E04Cu : 0x0804E044u);
        lineBase = tc2_mem_r32(ewram, rom, romSize, tbl + ((line - 1u) << 2));
    }
    if (calls != NULL && calls->drawGlyphIwram != NULL) {
        calls->drawGlyphIwram(ctx, 0x03006A4Du, 1u, glyph, tileOff + lineBase);
    }
    return r4 + 3u;
}

static u32 tc2_read_input_repeat(const u8 *ewram, u32 slAddr) {
    if (ewram != NULL && ew_ok(slAddr, 8u, 4u)) {
        u32 inPtr = ew_r32(ewram, slAddr + 4u);
        if (ew_ok(inPtr, 6u, 2u)) {
            return ew_r16(ewram, inPtr + 4u);
        }
    }
    return 0u;
}

/* RS 0x080510C4 / BM 0x080510D0 (asm/code_04.s:4318) - NumberTrader digit roller */
u32 RomGbaTextSkipNumberTraderInputCb(u8 *ewram, const u8 *rom, u32 romSize,
                                      u32 lineTableAddr, u8 isBlueMoon,
                                      u32 slAddr, u32 r4, u32 r5,
                                      const struct RomGbaTextSkipInputRollerCalls *calls, void *ctx) {
    if (ewram == NULL || !ew_ok(r5, 0x74u, 4u)) {
        return r4 + 3u;
    }
    if (((ew_r8(ewram, r5 + 0x12u) - 1u) & 0xFFu) == ew_r8(ewram, r5 + 0x13u)
        && calls != NULL && calls->testFlag != NULL && calls->testFlag(ctx, 0x10u) != 0u) {
        u32 sel;
        ew_w8(ewram, r5 + 2u, 1u);
        ew_w8(ewram, r5 + 0x3Du, 1u);
        sel = ew_r8(ewram, r5 + 0x13u);
        if (sel != 8u) {
            s32 val = (s32)ew_r8(ewram, r5 + 0x4Cu + sel);
            u32 rep = tc2_read_input_repeat(ewram, slAddr);
            if ((rep & 0x80u) != 0u) {
                if (calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
                val = (val - 1 < 0) ? 9 : (val - 1);
            } else if ((rep & 0x40u) != 0u) {
                if (calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
                val = (val + 1 > 9) ? 0 : (val + 1);
            }
            ew_w8(ewram, r5 + 0x4Cu + sel, (u32)val);
        }
    }
    return tc2_roller_draw(ewram, rom, romSize, lineTableAddr, isBlueMoon, r4, r5, 1u, 0, calls, ctx);
}

/* RS 0x08051160 / BM 0x0805116C (asm/code_04.s:4404) - Digit roller with [r5+0x80] confirm */
u32 RomGbaTextSkipDigitInputCb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 lineTableAddr, u8 isBlueMoon,
                               u32 slAddr, u32 r4, u32 r5,
                               const struct RomGbaTextSkipInputRollerCalls *calls, void *ctx) {
    if (ewram == NULL || !ew_ok(r5, 0x84u, 4u)) {
        return r4 + 3u;
    }
    if (((ew_r8(ewram, r5 + 0x12u) - 1u) & 0xFFu) == ew_r8(ewram, r5 + 0x13u)
        && calls != NULL && calls->testFlag != NULL && calls->testFlag(ctx, 0x10u) != 0u) {
        u32 sel;
        ew_w8(ewram, r5 + 2u, 1u);
        ew_w8(ewram, r5 + 0x3Du, 1u);
        sel = ew_r8(ewram, r5 + 0x13u);
        if (sel != ew_r32(ewram, r5 + 0x80u)) {
            s32 val = (s32)ew_r8(ewram, r5 + 0x4Cu + sel);
            u32 rep = tc2_read_input_repeat(ewram, slAddr);
            if ((rep & 0x80u) != 0u) {
                if (calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
                val = (val - 1 < 0) ? 9 : (val - 1);
            } else if ((rep & 0x40u) != 0u) {
                if (calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
                val = (val + 1 > 9) ? 0 : (val + 1);
            }
            ew_w8(ewram, r5 + 0x4Cu + sel, (u32)val);
        }
    }
    return tc2_roller_draw(ewram, rom, romSize, lineTableAddr, isBlueMoon, r4, r5, 1u, 0, calls, ctx);
}

/* RS 0x08051250 / BM 0x0805125C (asm/code_04.s:4542) - Password char roller (0xB..0x54) */
u32 RomGbaTextSkipPasswordCharInputCb(u8 *ewram, const u8 *rom, u32 romSize,
                                      u32 lineTableAddr, u8 isBlueMoon,
                                      u32 slAddr, u32 r4, u32 r5,
                                      const struct RomGbaTextSkipInputRollerCalls *calls, void *ctx) {
    if (ewram == NULL || !ew_ok(r5, 0x84u, 4u)) {
        return r4 + 3u;
    }
    if (((ew_r8(ewram, r5 + 0x12u) - 1u) & 0xFFu) == ew_r8(ewram, r5 + 0x13u)
        && calls != NULL && calls->testFlag != NULL && calls->testFlag(ctx, 0x10u) != 0u) {
        u32 sel;
        ew_w8(ewram, r5 + 2u, 1u);
        ew_w8(ewram, r5 + 0x3Du, 1u);
        sel = ew_r8(ewram, r5 + 0x13u);
        if (sel != ew_r32(ewram, r5 + 0x80u)) {
            s32 val = (s32)ew_r8(ewram, r5 + 0x4Cu + sel);
            u32 rep = tc2_read_input_repeat(ewram, slAddr);
            int storeDone = 0;
            if ((rep & 0x80u) != 0u) {
                if (calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
                val += 1;
                if (val <= 0x0B && val >= 2) val -= 2;
                if (val > 0x54) { val = 0x0B; storeDone = 1; }
                else if (val > 0x4F) { val = 0x54; storeDone = 1; }
                else if (val > 0x4E) { storeDone = 1; }
                else if (val > 0x40) { val = 0x4E; storeDone = 1; }
                else if (val > 0x24) { val = 0x0A; storeDone = 1; }
                else if (val >= 0x0B || val >= 1) { storeDone = 1; }
                else { val = 0x40; }
            }
            if (!storeDone) {
                rep = tc2_read_input_repeat(ewram, slAddr);
                if ((rep & 0x40u) != 0u) {
                    if (calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
                    if (val == 0x0B) {
                        val = 0x54;
                    } else {
                        val -= 1;
                        if (val <= 9 && val >= 0) val += 2;
                        if (val >= 0x4F) val = 0x4F;
                        else if (val >= 0x4E) val = 0x4E;
                        else if (val >= 0x40) val = 0x40;
                        else if (val <= 0x0A) { /* keep */ }
                        else if (val > 0x24) val = 1;
                        else if (val < 0x0B) val = 1;
                        else if (ew_r8(ewram, r5 + 0x4Cu + sel) == 0x0Au) val = 0x24;
                    }
                }
            }
            ew_w8(ewram, r5 + 0x4Cu + sel, (u32)val);
        }
    }
    return tc2_roller_draw(ewram, rom, romSize, lineTableAddr, isBlueMoon, r4, r5, 0u, 0, calls, ctx);
}

/* RS 0x08051370 / BM 0x0805137C (asm/code_04.s:4716) - Name char roller (0xB..0x24) */
u32 RomGbaTextSkipNameCharInputCb(u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 lineTableAddr, u8 isBlueMoon,
                                  u32 slAddr, u32 r4, u32 r5,
                                  const struct RomGbaTextSkipInputRollerCalls *calls, void *ctx) {
    if (ewram == NULL || !ew_ok(r5, 0x84u, 4u)) {
        return r4 + 3u;
    }
    if (((ew_r8(ewram, r5 + 0x12u) - 1u) & 0xFFu) == ew_r8(ewram, r5 + 0x13u)
        && calls != NULL && calls->testFlag != NULL && calls->testFlag(ctx, 0x10u) != 0u) {
        u32 sel;
        ew_w8(ewram, r5 + 2u, 0u);
        ew_w8(ewram, r5 + 0x3Du, 1u);
        sel = ew_r8(ewram, r5 + 0x13u);
        if (sel != ew_r32(ewram, r5 + 0x80u)) {
            s32 val = (s32)ew_r8(ewram, r5 + 0x4Cu + sel);
            u32 rep = tc2_read_input_repeat(ewram, slAddr);
            if ((rep & 0x80u) != 0u) {
                if (calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
                val = (val + 1 > 0x24) ? 0x0B : (val + 1);
            } else if ((rep & 0x40u) != 0u) {
                if (calls->playSfx != NULL) calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
                val = (val - 1 < 0x0B) ? 0x24 : (val - 1);
            }
            ew_w8(ewram, r5 + 0x4Cu + sel, (u32)val);
        }
    }
    return tc2_roller_draw(ewram, rom, romSize, lineTableAddr, isBlueMoon, r4, r5, 0u, 1, calls, ctx);
}

/*
 * Constant skip leaves for menu/input group:
 * - +2: RS 0x0805115C, 0x0805136C (BM 0x08051168, 0x08051378)
 * - +3: RS 0x08051414 (BM 0x08051420)
 * - +4: RS 0x08051368 (BM 0x08051374)
 * - +5: RS 0x080511FC, 0x08051364 (BM 0x08051208, 0x08051370)
 */
u32 RomGbaTextSkipConst(u32 r4, u32 delta) {
    return r4 + delta;
}
