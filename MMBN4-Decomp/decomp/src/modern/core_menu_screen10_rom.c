/*
 * ROM-traced EWRAM/callback C for menu screen helpers in code_09 / code_10 (cprep108).
 * Every load, store, branch, and callee call order is traced to the Thumb asm.
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static u32 ms10_mem_r8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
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

static u32 ms10_mem_r32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram != NULL && ew_ok(addr, 4u, 4u)) {
        return ew_r32(ewram, addr);
    }
    if (rom != NULL && addr >= ROM_BASE) {
        u32 off = addr - ROM_BASE;
        if (off + 4u <= romSize) {
            return (u32)rom[off]
                 | ((u32)rom[off + 1u] << 8)
                 | ((u32)rom[off + 2u] << 16)
                 | ((u32)rom[off + 3u] << 24);
        }
    }
    return 0u;
}

/* Shared body for 0x081082A4 (BM 0x081082B0) and 0x08108680 (BM 0x0810868C). */
static void ms10_cursor_ease_to_cell(u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                                     u32 r5, u32 r6, u32 r7,
                                     const struct RomGbaCursorEaseCalls *calls, void *ctx) {
    u32 pairAddr;
    u32 targetX, curX, newX;
    u32 targetY, curY, newY;
    u32 moving;

    if (ewram == NULL || !ew_ok(r5, 8u, 1u) || !ew_ok(r6, 0x34u, 2u) || !ew_ok(r7, 0x10u, 2u)) {
        return;
    }
    pairAddr = tableAddr + (ew_r8(ewram, r6 + 0x0Du) << 1);

    targetX = ew_r16(ewram, r6 + 0x32u) * 0x14u + ms10_mem_r8(ewram, rom, romSize, pairAddr);
    curX = ew_r16(ewram, r7 + 0x0Cu);
    newX = (calls != NULL && calls->easeToward != NULL)
         ? calls->easeToward(ctx, targetX, curX)
         : targetX;
    ew_w16(ewram, r7 + 0x0Cu, newX);

    targetY = ew_r16(ewram, r6 + 0x24u) * 0x14u + ms10_mem_r8(ewram, rom, romSize, pairAddr + 1u);
    curY = ew_r16(ewram, r7 + 0x0Eu);
    newY = (calls != NULL && calls->easeToward != NULL)
         ? calls->easeToward(ctx, targetY, curY)
         : targetY;
    ew_w16(ewram, r7 + 0x0Eu, newY);

    moving = 1u;
    if (ew_r16(ewram, r7 + 0x0Cu) == (targetX & 0xFFFFu)
        && ew_r16(ewram, r7 + 0x0Eu) == (targetY & 0xFFFFu)) {
        moving = 0u;
    }
    ew_w8(ewram, r5 + 4u, moving);
}

/*
 * RS 0x081082A4 / BM 0x081082B0 (asm/code_09.s:34818)
 * Target x/y from dat_081082F0 (BM 0x081082FC) and [r6+0x32]/[r6+0x24] * 20;
 * eases [r7+0xC]/[r7+0xE] via 0x08107F98; stores moving flag (1 or 0) at [r5+4].
 * If tableAddr == 0, selects RS/BM default by isBlueMoon.
 */
void RomGbaCursorEaseToCellACb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 tableAddr, u8 isBlueMoon,
                               u32 r5, u32 r6, u32 r7,
                               const struct RomGbaCursorEaseCalls *calls, void *ctx) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x081082FCu : 0x081082F0u);
    ms10_cursor_ease_to_cell(ewram, rom, romSize, tbl, r5, r6, r7, calls, ctx);
}

/*
 * RS 0x081085DC / BM 0x081085E8 (asm/code_09.s:35241)
 * Looks up NaviCust part ([0x0201A000 + ([r6+0x40]+[r6+0x44])*4] - 0xC0) via 0x08046D9C,
 * reads byte +3 from the returned program record, subtracts 1, and stores at [r7+4].
 * Returns the byte left in r0.
 */
u32 RomGbaPartColourByteCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r6, u32 r7,
                           const struct RomGbaPartColourByteCalls *calls, void *ctx) {
    u32 idx, entryAddr, partId, progAddr, colour;

    if (ewram == NULL || !ew_ok(r6, 0x48u, 4u) || !ew_ok(r7, 8u, 1u)) {
        return 0u;
    }
    idx = ew_r32(ewram, r6 + 0x40u) + ew_r32(ewram, r6 + 0x44u);
    entryAddr = 0x0201A000u + (idx << 2);
    if (!ew_ok(entryAddr, 2u, 2u)) {
        return 0u;
    }
    partId = (ew_r16(ewram, entryAddr) - 0xC0u) & 0xFFFFFFFFu;
    progAddr = (calls != NULL && calls->getProgram != NULL)
             ? calls->getProgram(ctx, partId)
             : 0u;
    colour = (ms10_mem_r8(ewram, rom, romSize, progAddr + 3u) - 1u) & 0xFFu;
    ew_w8(ewram, r7 + 4u, colour);
    return colour;
}

/*
 * RS 0x08108600 / BM 0x0810860C (asm/code_09.s:35262)
 * Fetches the 5x5 shape map via 0x08047006(partId, [r6+0x48]), builds a 25-bit mask
 * starting from 0xFFFFFFFF clearing bit (31 - i) for each nonzero cell i in 0..24,
 * and passes it to 0x08002FF8 (SpriteObj_SetSubOamMask). Returns the mask.
 */
u32 RomGbaPartShapeMaskDrawCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r6,
                              const struct RomGbaPartShapeMaskDrawCalls *calls, void *ctx) {
    u32 idx, entryAddr, partId, rot, mapAddr;
    u32 mask = 0xFFFFFFFFu;
    u32 bit = 0x80000000u;
    u32 i;

    if (ewram == NULL || !ew_ok(r6, 0x4Cu, 4u)) {
        return 0u;
    }
    idx = ew_r32(ewram, r6 + 0x40u) + ew_r32(ewram, r6 + 0x44u);
    entryAddr = 0x0201A000u + (idx << 2);
    if (!ew_ok(entryAddr, 2u, 2u)) {
        return 0u;
    }
    partId = (ew_r16(ewram, entryAddr) - 0xC0u) & 0xFFFFFFFFu;
    rot = ew_r32(ewram, r6 + 0x48u);
    mapAddr = (calls != NULL && calls->getPartShapeMap != NULL)
            ? calls->getPartShapeMap(ctx, partId, rot)
            : 0u;
    for (i = 0u; i < 0x19u; i++) {
        if (ms10_mem_r8(ewram, rom, romSize, mapAddr + i) != 0u) {
            mask &= ~bit;
        }
        bit >>= 1;
    }
    if (calls != NULL && calls->setSubOamMask != NULL) {
        calls->setSubOamMask(ctx, mask);
    }
    return mask;
}

/*
 * RS 0x08108680 / BM 0x0810868C (asm/code_09.s:35334)
 * Same body as 0x081082A4 with dat_081086CC (BM 0x081086D8).
 */
void RomGbaCursorEaseToCellBCb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 tableAddr, u8 isBlueMoon,
                               u32 r5, u32 r6, u32 r7,
                               const struct RomGbaCursorEaseCalls *calls, void *ctx) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x081086D8u : 0x081086CCu);
    ms10_cursor_ease_to_cell(ewram, rom, romSize, tbl, r5, r6, r7, calls, ctx);
}

/*
 * RS 0x081092E0 / BM 0x081092EC (asm/code_09.s:37018)
 * ldr r0, [r6, #0x50]; cmp r0, #0x38.
 * Returns 1 if Z=1 (equal to 0x38), else 0; writes loaded word to *outR0 if non-NULL.
 */
u32 RomGbaScreenStateIs38(const u8 *ewram, u32 r6, u32 *outR0) {
    u32 v = (ewram != NULL && ew_ok(r6, 0x54u, 4u)) ? ew_r32(ewram, r6 + 0x50u) : 0u;
    if (outR0 != NULL) {
        *outR0 = v;
    }
    return (v == 0x38u) ? 1u : 0u;
}

/*
 * RS 0x081093A8 / BM 0x081093B4 (asm/code_09.s:37129)
 * ldr r0, [r6, #0x54]; cmp r0, #0x1E.
 * Returns 1 if Z=1 (equal to 0x1E), else 0; writes loaded word to *outR0 if non-NULL.
 */
u32 RomGbaScreenStateIs1E(const u8 *ewram, u32 r6, u32 *outR0) {
    u32 v = (ewram != NULL && ew_ok(r6, 0x58u, 4u)) ? ew_r32(ewram, r6 + 0x54u) : 0u;
    if (outR0 != NULL) {
        *outR0 = v;
    }
    return (v == 0x1Eu) ? 1u : 0u;
}

/*
 * RS 0x08109AB8 / BM 0x08109AC4 (asm/code_09.s:38055)
 * Resolves chipId via 0x08109A18(r0), fetches chip record via 0x080190D0, searches
 * codes[0..3] for r1; if found and artPtr [rec+0x24] != 0, runs the preview chain:
 * 0x08109804, 0x08109860, 0x08109848, 0x081098B8, 0x08109874 (sets r5), 0x081098A4, 0x081098CC.
 * r8 holds r2 (slot offset) across all calls.
 */
void RomGbaChipCodePreviewBuildCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 r0, u32 r1, u32 r2,
                                  const struct RomGbaChipCodePreviewBuildCalls *calls, void *ctx) {
    u32 resolvedId, chipRecAddr, artPtr, palPtr, r5Out = 0u;
    u32 i;
    int found = 0;

    if (calls == NULL) {
        return;
    }
    resolvedId = (calls->resolveChipId != NULL) ? calls->resolveChipId(ctx, r0) : r0;
    chipRecAddr = (calls->getChipRecord != NULL) ? calls->getChipRecord(ctx, resolvedId) : 0u;
    for (i = 0u; i < 4u; i++) {
        if (ms10_mem_r8(ewram, rom, romSize, chipRecAddr + i) == (r1 & 0xFFu)) {
            found = 1;
            break;
        }
    }
    if (!found) {
        return;
    }
    artPtr = ms10_mem_r32(ewram, rom, romSize, chipRecAddr + 0x24u);
    if (artPtr == 0u) {
        return;
    }
    palPtr = ms10_mem_r32(ewram, rom, romSize, chipRecAddr + 0x28u);
    if (calls->loadChipArt != NULL) {
        calls->loadChipArt(ctx, chipRecAddr, artPtr, palPtr, r2);
    }
    if (calls->loadChipPal != NULL) {
        calls->loadChipPal(ctx, chipRecAddr, artPtr, palPtr, r2);
    }
    if (calls->loadChipCodeGfx != NULL) {
        calls->loadChipCodeGfx(ctx, r1, r2);
    }
    if (calls->loadChipFrameGfx != NULL) {
        calls->loadChipFrameGfx(ctx, r2);
    }
    if (calls->loadChipElemGfx != NULL) {
        r5Out = calls->loadChipElemGfx(ctx, r0, r2);
    }
    if (calls->loadChipOverlayGfx != NULL) {
        calls->loadChipOverlayGfx(ctx, r2);
    }
    if (calls->loadChipAtkDigits != NULL) {
        calls->loadChipAtkDigits(ctx, r0, r5Out, r2);
    }
}

/*
 * RS 0x0810A3F4 / BM 0x0810A408 (asm/code_10.s:670)
 * Reads halfword +2 (r0) and byte +4 (r1) of entry ([r6+0x14] + [r6+0x18])
 * of the 8-byte list at 0x0201A000; sets Z flag on r0.
 */
u32 RomGbaListEntryField2(const u8 *ewram, u32 r6, u32 *outR1, u32 *outZ) {
    u32 idx, entryAddr, r0, r1;

    if (ewram == NULL || !ew_ok(r6, 0x1Au, 2u)) {
        if (outR1 != NULL) *outR1 = 0u;
        if (outZ != NULL) *outZ = 1u;
        return 0u;
    }
    idx = ew_r16(ewram, r6 + 0x14u) + ew_r16(ewram, r6 + 0x18u);
    entryAddr = 0x0201A000u + idx * 8u;
    if (!ew_ok(entryAddr, 8u, 2u)) {
        if (outR1 != NULL) *outR1 = 0u;
        if (outZ != NULL) *outZ = 1u;
        return 0u;
    }
    r0 = ew_r16(ewram, entryAddr + 2u);
    r1 = ew_r8(ewram, entryAddr + 4u);
    if (outR1 != NULL) *outR1 = r1;
    if (outZ != NULL) *outZ = (r0 == 0u) ? 1u : 0u;
    return r0;
}

/*
 * RS 0x0810A534 / BM 0x0810A548 (asm/code_10.s:846)
 * For entry ([r6+0x14]+[r6+0x18]) of the 8-byte list at 0x0201A000:
 * if byte +0 == 3, returns 0x0802D6E8(u16[+2] + 0xC0, u16[+4]); else returns 0.
 */
u32 RomGbaListEntryLookupKind3Cb(const u8 *ewram, u32 r6,
                                 const struct RomGbaListEntryLookupKind3Calls *calls, void *ctx) {
    u32 idx, entryAddr;

    if (ewram == NULL || !ew_ok(r6, 0x1Au, 2u)) {
        return 0u;
    }
    idx = ew_r16(ewram, r6 + 0x14u) + ew_r16(ewram, r6 + 0x18u);
    entryAddr = 0x0201A000u + idx * 8u;
    if (!ew_ok(entryAddr, 8u, 2u)) {
        return 0u;
    }
    if (ew_r8(ewram, entryAddr) != 3u) {
        return 0u;
    }
    if (calls != NULL && calls->lookupKind3 != NULL) {
        return calls->lookupKind3(ctx, ew_r16(ewram, entryAddr + 2u) + 0xC0u, ew_r16(ewram, entryAddr + 4u));
    }
    return 0u;
}

/*
 * RS 0x0810ACA4 / BM 0x0810ACB8 (asm/code_10.s:1809)
 * Returns halfword [r6+6] in r0, byte [r6+5] in *outR1, and Z = (r0 == 0) in *outZ.
 */
u32 RomGbaScreenField6(const u8 *ewram, u32 r6, u32 *outR1, u32 *outZ) {
    u32 r0, r1;

    if (ewram == NULL || !ew_ok(r6, 8u, 2u)) {
        if (outR1 != NULL) *outR1 = 0u;
        if (outZ != NULL) *outZ = 1u;
        return 0u;
    }
    r0 = ew_r16(ewram, r6 + 6u);
    r1 = ew_r8(ewram, r6 + 5u);
    if (outR1 != NULL) *outR1 = r1;
    if (outZ != NULL) *outZ = (r0 == 0u) ? 1u : 0u;
    return r0;
}

/*
 * RS 0x0810D508 / BM 0x0810D51C (asm/code_10.s:7119)
 * By [r5+4]: 0 -> halfword at 0x02019FFC + (([r6+0x18]+[r6+0x14])<<2);
 * 1 -> word [r6+0x28]; else -> word [r6+0x2C]. Value 0xFFFF becomes 0.
 */
u32 RomGbaListCurrentIdOrZero(const u8 *ewram, u32 r5, u32 r6) {
    u32 mode, r0;

    if (ewram == NULL || !ew_ok(r5, 8u, 1u) || !ew_ok(r6, 0x30u, 4u)) {
        return 0u;
    }
    mode = ew_r8(ewram, r5 + 4u);
    if (mode == 0u) {
        u32 idx = ew_r16(ewram, r6 + 0x18u) + ew_r16(ewram, r6 + 0x14u);
        u32 addr = 0x02019FFCu + (idx << 2);
        r0 = ew_ok(addr, 2u, 2u) ? ew_r16(ewram, addr) : 0u;
    } else if (mode == 1u) {
        r0 = ew_r32(ewram, r6 + 0x28u);
    } else {
        r0 = ew_r32(ewram, r6 + 0x2Cu);
    }
    if (r0 == 0xFFFFu) {
        r0 = 0u;
    }
    return r0;
}

/*
 * RS 0x0810D7D4 / BM 0x0810D7E8 (asm/code_10.s:7512)
 * row = [r6+0x18] + [r5+3]; stores 0x23 at [r5] if 0 <= row < [r6+0x12], else 1.
 */
void RomGbaListRowVisibleMark(u8 *ewram, u32 r5, u32 r6) {
    s32 row, cnt;

    if (ewram == NULL || !ew_ok(r5, 4u, 1u) || !ew_ok(r6, 0x1Au, 2u)) {
        return;
    }
    row = (s32)(ew_r16(ewram, r6 + 0x18u) + ew_r8(ewram, r5 + 3u));
    cnt = (s32)ew_r16(ewram, r6 + 0x12u);
    ew_w8(ewram, r5, (row >= 0 && row < cnt) ? 0x23u : 1u);
}

/*
 * RS 0x0810D7F4 / BM 0x0810D808 (asm/code_10.s:7534)
 * Draws row entry name via 0x0805397C (placeholder 0xB1 when entry id == 0).
 * ewBufTableAddr defaults to RS 0x0810D84C / BM 0x0810D860.
 * vramBufTableAddr defaults to RS 0x0810D868 / BM 0x0810D87C.
 */
void RomGbaListRowNameDrawCb(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 ewBufTableAddr, u32 vramBufTableAddr, u8 isBlueMoon,
                             u32 r5, u32 r6,
                             const struct RomGbaListRowNameDrawCalls *calls, void *ctx) {
    s32 row, cnt;
    u32 entryAddr, id, r0, r1, slotOff, ewTbl, vramTbl, r2, r3, r6Arg;

    if (ewram == NULL || !ew_ok(r5, 4u, 1u) || !ew_ok(r6, 0x1Au, 2u)) {
        return;
    }
    row = (s32)(ew_r16(ewram, r6 + 0x18u) + ew_r8(ewram, r5 + 3u));
    cnt = (s32)ew_r16(ewram, r6 + 0x12u);
    if (row < 0 || row >= cnt) {
        return;
    }
    entryAddr = 0x0201A000u + ((u32)row << 2) - 4u;
    if (!ew_ok(entryAddr, 2u, 2u)) {
        return;
    }
    id = ew_r16(ewram, entryAddr);
    if (id != 0u) {
        r1 = ((id - 0xC0u) & 0xFFFFFFFFu) >> 2;
        r0 = isBlueMoon ? 0x086E7ABCu : 0x086E7FC8u;
    } else {
        r1 = 0xB1u;
        r0 = isBlueMoon ? 0x086DEAF0u : 0x086DEFFCu;
    }
    slotOff = ew_r8(ewram, r5 + 3u) << 2;
    ewTbl = ewBufTableAddr ? ewBufTableAddr : (isBlueMoon ? 0x0810D860u : 0x0810D84Cu);
    vramTbl = vramBufTableAddr ? vramBufTableAddr : (isBlueMoon ? 0x0810D87Cu : 0x0810D868u);
    r2 = ms10_mem_r32(ewram, rom, romSize, ewTbl + slotOff);
    r3 = ms10_mem_r32(ewram, rom, romSize, vramTbl + slotOff);
    r6Arg = isBlueMoon ? 0x0868DD44u : 0x0868DF5Cu;
    if (calls != NULL && calls->drawName != NULL) {
        calls->drawName(ctx, r0, r1, r2, r3, 8u, 1u, r6Arg, 0u);
    }
}

/*
 * RS 0x0810D884 / BM 0x0810D898 (asm/code_10.s:7604)
 * Looks up SubOamMask from dat_0810D8B4 (BM 0x0810D8C8) by entry's second halfword
 * and calls 0x08002FF8.
 */
void RomGbaListRowIconSetCb(const u8 *ewram, const u8 *rom, u32 romSize,
                            u32 maskTableAddr, u8 isBlueMoon,
                            u32 r5, u32 r6,
                            const struct RomGbaListRowIconSetCalls *calls, void *ctx) {
    s32 row, cnt;
    u32 entryAddr, idx, tbl, mask;

    if (ewram == NULL || !ew_ok(r5, 4u, 1u) || !ew_ok(r6, 0x1Au, 2u)) {
        return;
    }
    row = (s32)(ew_r16(ewram, r6 + 0x18u) + ew_r8(ewram, r5 + 3u));
    cnt = (s32)ew_r16(ewram, r6 + 0x12u);
    if (row < 0 || row >= cnt) {
        return;
    }
    entryAddr = 0x0201A000u + ((u32)row << 2) - 4u;
    if (!ew_ok(entryAddr, 4u, 2u)) {
        return;
    }
    idx = ew_r16(ewram, entryAddr + 2u);
    tbl = maskTableAddr ? maskTableAddr : (isBlueMoon ? 0x0810D8C8u : 0x0810D8B4u);
    mask = ms10_mem_r32(ewram, rom, romSize, tbl + (idx << 2));
    if (calls != NULL && calls->setSubOamMask != NULL) {
        calls->setSubOamMask(ctx, mask);
    }
}

/*
 * RS 0x0810E6E4 / BM 0x0810E6F8 (asm/code_10.s:9430)
 * Returns halfword [r6+0x56] in r0, byte [r6+0x55] in *outR1, and Z = (r0 == 0) in *outZ.
 */
u32 RomGbaScreenField56(const u8 *ewram, u32 r6, u32 *outR1, u32 *outZ) {
    u32 r0, r1;

    if (ewram == NULL || !ew_ok(r6, 0x58u, 2u)) {
        if (outR1 != NULL) *outR1 = 0u;
        if (outZ != NULL) *outZ = 1u;
        return 0u;
    }
    r0 = ew_r16(ewram, r6 + 0x56u);
    r1 = ew_r8(ewram, r6 + 0x55u);
    if (outR1 != NULL) *outR1 = r1;
    if (outZ != NULL) *outZ = (r0 == 0u) ? 1u : 0u;
    return r0;
}

/*
 * RS 0x0810F292 / BM 0x0810F2A6 (asm/code_10.s:10895)
 * ORs 0x8800 into display shadow [[sl+8]], calls 0x08002684(r7, [r7+0x10], [r7+0x14]<<3, [r7+0x15]<<3),
 * then copies frame counter [[sl+0x24]] to [[sl+8]+0x1A].
 */
void RomGbaBgEnableAndLoadMapCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 slAddr, u32 r7,
                                const struct RomGbaBgLoadMapCalls *calls, void *ctx) {
    u32 disp, framePtr, r1, r2, r3;

    if (ewram == NULL || !ew_ok(slAddr, 0x28u, 4u)) {
        return;
    }
    disp = ew_r32(ewram, slAddr + 8u);
    if (ew_ok(disp, 0x1Cu, 2u)) {
        ew_w16(ewram, disp, ew_r16(ewram, disp) | 0x8800u);
    }
    r1 = ms10_mem_r32(ewram, rom, romSize, r7 + 0x10u);
    r2 = ms10_mem_r8(ewram, rom, romSize, r7 + 0x14u) << 3;
    r3 = ms10_mem_r8(ewram, rom, romSize, r7 + 0x15u) << 3;
    if (calls != NULL && calls->loadBgMap != NULL) {
        calls->loadBgMap(ctx, r7, r1, r2, r3);
    }
    disp = ew_r32(ewram, slAddr + 8u);
    framePtr = ew_r32(ewram, slAddr + 0x24u);
    if (ew_ok(disp, 0x1Cu, 2u) && ew_ok(framePtr, 2u, 2u)) {
        ew_w16(ewram, disp + 0x1Au, ew_r16(ewram, framePtr));
    }
}

/*
 * RS 0x0810F6C2 / BM 0x0810F6D6 (asm/code_10.s:11356)
 * ORs 0x2800 into [[sl+8]], calls 0x08002684(dat_0810F6E4, dat_0868A69C, 0x20, 0xA0).
 */
void RomGbaBgSetupACb(u8 *ewram, u32 slAddr, u8 isBlueMoon,
                      const struct RomGbaBgLoadMapCalls *calls, void *ctx) {
    u32 disp;

    if (ewram == NULL || !ew_ok(slAddr, 0x0Cu, 4u)) {
        return;
    }
    disp = ew_r32(ewram, slAddr + 8u);
    if (ew_ok(disp, 2u, 2u)) {
        ew_w16(ewram, disp, ew_r16(ewram, disp) | 0x2800u);
    }
    if (calls != NULL && calls->loadBgMap != NULL) {
        calls->loadBgMap(ctx,
                         isBlueMoon ? 0x0810F6F8u : 0x0810F6E4u,
                         isBlueMoon ? 0x0868A484u : 0x0868A69Cu,
                         0x20u, 0xA0u);
    }
}

/*
 * RS 0x0810F85A / BM 0x0810F86E (asm/code_10.s:11585)
 * ORs 0x2800 into [[sl+8]], calls 0x08002684(dat_0810F8A0, dat_0868A69C, 0x20, 0xA0).
 */
void RomGbaBgSetupBCb(u8 *ewram, u32 slAddr, u8 isBlueMoon,
                      const struct RomGbaBgLoadMapCalls *calls, void *ctx) {
    u32 disp;

    if (ewram == NULL || !ew_ok(slAddr, 0x0Cu, 4u)) {
        return;
    }
    disp = ew_r32(ewram, slAddr + 8u);
    if (ew_ok(disp, 2u, 2u)) {
        ew_w16(ewram, disp, ew_r16(ewram, disp) | 0x2800u);
    }
    if (calls != NULL && calls->loadBgMap != NULL) {
        calls->loadBgMap(ctx,
                         isBlueMoon ? 0x0810F8B4u : 0x0810F8A0u,
                         isBlueMoon ? 0x0868A484u : 0x0868A69Cu,
                         0x20u, 0xA0u);
    }
}

/*
 * RS 0x081100DA / BM 0x081100EE (asm/code_10.s:12438)
 * ORs 0x0800 into [[sl+8]], calls 0x08001DFC(0, 0, 3, dat_0868CFDC, 0x1E, 0x20).
 */
void RomGbaBgSetupCCb(u8 *ewram, u32 slAddr, u8 isBlueMoon,
                      const struct RomGbaBgSetupCCalls *calls, void *ctx) {
    u32 disp;

    if (ewram == NULL || !ew_ok(slAddr, 0x0Cu, 4u)) {
        return;
    }
    disp = ew_r32(ewram, slAddr + 8u);
    if (ew_ok(disp, 2u, 2u)) {
        ew_w16(ewram, disp, ew_r16(ewram, disp) | 0x0800u);
    }
    if (calls != NULL && calls->loadBgRect != NULL) {
        calls->loadBgRect(ctx, 0u, 0u, 3u,
                          isBlueMoon ? 0x0868CDC4u : 0x0868CFDCu,
                          0x1Eu, 0x20u);
    }
}

/*
 * RS 0x08110388 / BM 0x0811039C (asm/code_10.s:12796)
 * Draws the next character via 0x080539A0, runs 0x081103BC and 0x08110510,
 * advances [r5+0xB] = ([r5+0xB] + 1) & 0xF, stores r3 + 4 at [r5+0x14], returns 0.
 */
u32 RomGbaTextBoxStepDrawCb(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 r3, u32 r5, u8 isBlueMoon,
                            const struct RomGbaTextBoxStepDrawCalls *calls, void *ctx) {
    u32 r0Arg, r1Arg, r6Arg;

    if (ewram == NULL || !ew_ok(r5, 0x18u, 4u)) {
        return 0u;
    }
    r0Arg = isBlueMoon ? 0x087EF304u : 0x087EF860u;
    r1Arg = ms10_mem_r8(ewram, rom, romSize, r3 + 1u);
    r6Arg = isBlueMoon ? 0x08694D44u : 0x08694F5Cu;
    if (calls != NULL && calls->drawChar != NULL) {
        calls->drawChar(ctx, r0Arg, r1Arg, 0x02014000u, 0x02015000u,
                        0x0Cu, 1u, r6Arg, 0x02014600u);
    }
    if (calls != NULL && calls->filterAndDma != NULL) {
        calls->filterAndDma(ctx, r3, r5);
    }
    if (calls != NULL && calls->writeTilemap != NULL) {
        calls->writeTilemap(ctx, r3, r5);
    }
    ew_w8(ewram, r5 + 0x0Bu, (ew_r8(ewram, r5 + 0x0Bu) + 1u) & 0x0Fu);
    ew_w32(ewram, r5 + 0x14u, r3 + 4u);
    return 0u;
}
