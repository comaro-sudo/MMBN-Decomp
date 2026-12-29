/*
 * cprep97: Mod Card screen and chip detail panels (code_03, 0x08035A94-0x080389B8).
 * EWRAM-only, ROM-traced C with callback structs for all callees.
 */
#include "core_ewram_rom.h"

static u32 mc97_read_u8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram && ew_ok(addr, 1u, 1u)) {
        return ew_r8(ewram, addr);
    }
    if (rom && addr >= 0x08000000u) {
        u32 off = addr - 0x08000000u;
        if (off < romSize) {
            return rom[off];
        }
    }
    return 0u;
}

static u32 mc97_rom_r16(const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u && !(addr & 1u)) {
        u32 off = addr - 0x08000000u;
        if (off + 2u <= romSize) {
            return (u32)rom[off] | ((u32)rom[off + 1u] << 8);
        }
    }
    return 0u;
}

static u32 mc97_rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u && !(addr & 3u)) {
        u32 off = addr - 0x08000000u;
        if (off + 4u <= romSize) {
            return (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
                   ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
        }
    }
    return 0u;
}

/* RS 0x08035A94 / BM 0x08035A9C (sub_08035A94)
 * Maps full 30x20 background tilemap (bgTilemapAddr, RS dat_086EDC48) and
 * 28x17 panel tilemap selected by [r5+0xD] from panelTableAddr (RS dat_08035AD0).
 * Leaves r0..r3 clobbered by IwramBgCopyTilemap1 (0x08001DFC).
 */
void RomGbaModCardScreenDrawFrameCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 r5, u32 bgTilemapAddr, u32 panelTableAddr,
                                    const struct RomGbaModCardScreenDrawFrameCalls *calls,
                                    void *ctx) {
    u32 idx, panelAddr;

    if (!ewram || !calls || !calls->bgCopyTilemap1 || !ew_ok(r5 + 0xDu, 1u, 1u)) {
        return;
    }
    calls->bgCopyTilemap1(ctx, 0u, 0u, 1u, bgTilemapAddr, 0x1Eu, 0x14u);
    idx = ew_r8(ewram, r5 + 0xDu);
    panelAddr = mc97_rom_r32(rom, romSize, panelTableAddr + (idx << 2));
    calls->bgCopyTilemap1(ctx, 1u, 2u, 1u, panelAddr, 0x1Cu, 0x11u);
}

/* RS 0x08035B00 / BM 0x08035B08 (sub_08035B00)
 * Zero-fills 0x2F0 bytes at 0x0201A000, lists program IDs 0xC1..0x17C that are owned,
 * have spare copies after subtracting 25 placed slots, and have non-zero byte +3 in their
 * program record into 0x0201A000 as (u16 id, u16 spareCount), then updates [r5+0x2E]
 * and clamps scroll/cursor fields [r5+0x22/+0x30/+0x40/+0x44].
 */
void RomGbaModCardBuildPartListCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                  const struct RomGbaModCardBuildPartListCalls *calls,
                                  void *ctx) {
    u32 id, off, count;

    if (!ewram || !calls || !calls->byteFill || !calls->getItemCount ||
        !calls->getPlacedProgram || !calls->getProgram ||
        !ew_ok(0x0201A000u, 0x2F0u, 4u) || !ew_ok(r5, 0x48u, 4u)) {
        return;
    }
    calls->byteFill(ctx, 0x0201A000u, 0x2F0u, 0u);
    off = 0u;
    for (id = 0xC1u; id <= 0x17Cu; id++) {
        u32 owned = calls->getItemCount(ctx, id);
        u32 slot, progPtr;
        if (owned == 0u) {
            continue;
        }
        for (slot = 0u; slot < 0x19u; slot++) {
            u32 placedPtr = calls->getPlacedProgram(ctx, slot);
            u32 placedId = mc97_read_u8(ewram, rom, romSize, placedPtr) + 0xC0u;
            if (placedId == id) {
                owned -= 1u;
            }
        }
        if (owned == 0u) {
            continue;
        }
        progPtr = calls->getProgram(ctx, id - 0xC0u);
        if (mc97_read_u8(ewram, rom, romSize, progPtr + 3u) == 0u) {
            continue;
        }
        ew_w16(ewram, 0x0201A000u + off, id);
        ew_w16(ewram, 0x0201A000u + off + 2u, owned);
        off += 4u;
    }
    count = off >> 2;
    ew_w16(ewram, r5 + 0x2Eu, count);
    if ((s32)count < 4) {
        u32 lastIdx = (u32)((s32)count - 1);
        ew_w16(ewram, r5 + 0x22u, 0u);
        ew_w32(ewram, r5 + 0x40u, 0u);
        ew_w16(ewram, r5 + 0x30u, lastIdx);
        ew_w32(ewram, r5 + 0x44u, lastIdx);
    } else {
        s32 curScroll = (s32)ew_r16(ewram, r5 + 0x22u);
        s32 maxScroll = (s32)count - 4;
        if (curScroll > maxScroll) {
            s32 curSel;
            ew_w16(ewram, r5 + 0x22u, (u32)maxScroll);
            ew_w32(ewram, r5 + 0x40u, (u32)maxScroll);
            curSel = (s32)ew_r16(ewram, r5 + 0x30u) - maxScroll;
            if (curSel > 4) {
                ew_w16(ewram, r5 + 0x30u, (u32)curSel);
                ew_w32(ewram, r5 + 0x44u, (u32)curSel);
            }
        }
    }
}

/* RS 0x08035B98 / BM 0x08035BA0 (sub_08035B98)
 * Leaf: returns 0x0201A000 + index * 4 in r0.
 */
u32 RomGbaModCardListEntry(u32 index) {
    return 0x0201A000u + (index << 2);
}

/* RS 0x08035D28 / BM 0x08035D30 (sub_08035D28)
 * Tests (keys & keyMask); if zero returns 0 (r1=0, Z=1).
 * Otherwise saves [r5+0x22], calls sub_08036370(keys, 4, 0) which returns moved flag (r7),
 * stores moved at [r5+0xF], and if moved != 0 plays SFX 0x7D and if [r5+0x22] changed
 * stores scrollDir (r3) at [r5+0xE]. Returns 1 (r1=1, Z=0).
 */
u32 RomGbaModCardScrollOnKeyCb(u8 *ewram, u32 keys, u32 keyMask, u32 scrollDir, u32 r5,
                               const struct RomGbaModCardScrollOnKeyCalls *calls, void *ctx) {
    u32 oldScroll, moved;

    if (!ewram || !calls || !calls->scrollList || !calls->playSoundEffect ||
        !ew_ok(r5, 0x24u, 2u)) {
        return 0u;
    }
    if ((keys & keyMask) == 0u) {
        return 0u;
    }
    oldScroll = ew_r16(ewram, r5 + 0x22u);
    moved = calls->scrollList(ctx, keys, 4u, 0u);
    ew_w8(ewram, r5 + 0xFu, moved);
    if (moved != 0u) {
        calls->playSoundEffect(ctx, 0x7Du);
        if (ew_r16(ewram, r5 + 0x22u) != oldScroll) {
            ew_w8(ewram, r5 + 0xEu, scrollDir);
        }
    }
    return 1u;
}

/* RS 0x08036448 / BM 0x08036450 (sub_08036448)
 * Leaf: reads 2-byte entry [tableAddr + [r5+0xD]*2] (RS dat_08036460) and stores
 * byte 0 to halfword [r5+0x32] and byte 1 to halfword [r5+0x24].
 */
void RomGbaModCardCursorSeed(u8 *ewram, const u8 *rom, u32 romSize, u32 r5, u32 tableAddr) {
    u32 idx, entryAddr, b0, b1;

    if (!ewram || !ew_ok(r5, 0x34u, 2u)) {
        return;
    }
    idx = ew_r8(ewram, r5 + 0xDu);
    entryAddr = tableAddr + (idx << 1);
    b0 = mc97_read_u8(ewram, rom, romSize, entryAddr);
    b1 = mc97_read_u8(ewram, rom, romSize, entryAddr + 1u);
    ew_w16(ewram, r5 + 0x32u, b0);
    ew_w16(ewram, r5 + 0x24u, b1);
}

/* RS 0x08036A18 / BM 0x08036A20 (sub_08036A18)
 * Subtracts delta from halfword [[sl+8]+0x18], reads blink bit (([[sl+0x24]] & 8) >> 3),
 * and calls sub_08046E9C(i, 2, blinkBit) in a do-while loop for i = 0 .. max(1, min([r5+2]>>2, 5))-1.
 */
void RomGbaBattleHudGaugeSubtractCb(u8 *ewram, u32 slAddr, u32 delta, u32 r5,
                                    const struct RomGbaBattleHudGaugeSubtractCalls *calls,
                                    void *ctx) {
    u32 hudPtr, framePtr, blinkBit;
    s32 limit, i;

    if (!ewram || !calls || !calls->drawMark ||
        !ew_ok(slAddr + 0x8u, 4u, 4u) || !ew_ok(slAddr + 0x24u, 4u, 4u) ||
        !ew_ok(r5 + 2u, 1u, 1u)) {
        return;
    }
    hudPtr = ew_r32(ewram, slAddr + 0x8u);
    framePtr = ew_r32(ewram, slAddr + 0x24u);
    if (!ew_ok(hudPtr + 0x18u, 2u, 2u) || !ew_ok(framePtr, 2u, 2u)) {
        return;
    }
    ew_w16(ewram, hudPtr + 0x18u, (ew_r16(ewram, hudPtr + 0x18u) - delta) & 0xFFFFu);
    blinkBit = (ew_r16(ewram, framePtr) & 8u) >> 3;
    limit = (s32)(ew_r8(ewram, r5 + 2u) >> 2);
    if (limit >= 5) {
        limit = 5;
    }
    i = 0;
    do {
        calls->drawMark(ctx, (u32)i, 2u, blinkBit);
        i++;
    } while (i < limit);
}

/* RS 0x08036A50 / BM 0x08036A58 (sub_08036A50)
 * Subtracts delta from halfword [[sl+8]+0x18], then maps a 30x4 tilemap rect at
 * (0, 20 - [r5+0x60]) on BG 0 using barTilemapAddr (RS dat_086F2D84).
 */
void RomGbaBattleHudBarDrawCb(u8 *ewram, u32 slAddr, u32 delta, u32 r5, u32 barTilemapAddr,
                              const struct RomGbaBattleHudBarDrawCalls *calls, void *ctx) {
    u32 hudPtr, row;

    if (!ewram || !calls || !calls->bgCopyTilemap1 ||
        !ew_ok(slAddr + 0x8u, 4u, 4u) || !ew_ok(r5 + 0x60u, 4u, 4u)) {
        return;
    }
    hudPtr = ew_r32(ewram, slAddr + 0x8u);
    if (!ew_ok(hudPtr + 0x18u, 2u, 2u)) {
        return;
    }
    ew_w16(ewram, hudPtr + 0x18u, (ew_r16(ewram, hudPtr + 0x18u) - delta) & 0xFFFFu);
    row = 0x14u - ew_r32(ewram, r5 + 0x60u);
    calls->bgCopyTilemap1(ctx, 0u, row, 0u, barTilemapAddr, 0x1Eu, 4u);
}

static void mc97_chip_detail_draw_full(const u8 *ewram, u32 r5, u32 slotOff, u32 colSub,
                                       u32 colHdrAdd, u32 colBodyAdd, u32 colIconAdd, u32 colCodeAdd,
                                       u32 bufAddr, u32 vramAddr, u32 romDataAddr, u32 r5Param,
                                       int drawHeader, int drawIconAndCode,
                                       const struct RomGbaChipDetailDrawCalls *calls, void *ctx) {
    u32 r4Pal;

    if (drawHeader) {
        calls->drawHeader(ctx, ew_r16(ewram, r5 + slotOff), 0x02016600u);
        calls->copyHeader(ctx, (ew_r8(ewram, r5 + 0xCu) - colSub) + colHdrAdd, 4u, 0x02016600u, 7u);
    }
    r4Pal = calls->loadPaletteIdx(ctx, ew_r16(ewram, r5 + slotOff), bufAddr, 0x02016600u, 0xEu);
    calls->drawBody(ctx, ew_r16(ewram, r5 + slotOff), bufAddr, 0x02016600u, 0xEu, r4Pal, r5Param);
    calls->copyBody(ctx, (ew_r8(ewram, r5 + 0xCu) - colSub) + colBodyAdd, 4u, 0x02016600u, 0xEu);
    if (drawIconAndCode) {
        calls->drawIcon(ctx, ew_r16(ewram, r5 + slotOff), bufAddr, 0x02016600u, romDataAddr, vramAddr);
        calls->copyIcon(ctx, (ew_r8(ewram, r5 + 0xCu) - colSub) + colIconAdd, 4u, 0x02016600u);
        calls->drawCode(ctx, ew_r16(ewram, r5 + slotOff), bufAddr, 0x02016600u);
        calls->copyCode(ctx, (ew_r8(ewram, r5 + 0xCu) - colSub) + colCodeAdd, 4u, 0x02016600u);
    }
}

/* RS 0x08037B50 / BM 0x08037B58 (sub_08037B50)
 * Draws full chip detail panel for halfword [r5+0x18], colBase = [r5+0xC] - 0xA0,
 * buf 0x0201A000, VRAM 0x06006200, romDataAddr = RS dat_08036D64.
 */
void RomGbaChipDetailDrawSlotACb(const u8 *ewram, u32 r5, u32 romDataAddr,
                                 const struct RomGbaChipDetailDrawCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->drawHeader || !calls->copyHeader || !calls->loadPaletteIdx ||
        !calls->drawBody || !calls->copyBody || !calls->drawIcon || !calls->copyIcon ||
        !calls->drawCode || !calls->copyCode || !ew_ok(r5, 0x1Au, 2u)) {
        return;
    }
    mc97_chip_detail_draw_full(ewram, r5, 0x18u, 0xA0u, 0xCu, 0x11u, 0xFu, 0x19u,
                               0x0201A000u, 0x06006200u, romDataAddr, 0x70u, 1, 1, calls, ctx);
}

/* RS 0x08037BE4 / BM 0x08037BEC (sub_08037BE4)
 * Draws full chip detail panel for halfword [r5+0x22], colBase = [r5+0xC] - 0x83,
 * buf 0x0201A800, VRAM 0x06006600, romDataAddr = RS dat_08036D9C.
 */
void RomGbaChipDetailDrawSlotBCb(const u8 *ewram, u32 r5, u32 romDataAddr,
                                 const struct RomGbaChipDetailDrawCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->drawHeader || !calls->copyHeader || !calls->loadPaletteIdx ||
        !calls->drawBody || !calls->copyBody || !calls->drawIcon || !calls->copyIcon ||
        !calls->drawCode || !calls->copyCode || !ew_ok(r5, 0x24u, 2u)) {
        return;
    }
    mc97_chip_detail_draw_full(ewram, r5, 0x22u, 0x83u, 1u, 6u, 4u, 0xEu,
                               0x0201A800u, 0x06006600u, romDataAddr, 0x70u, 1, 1, calls, ctx);
}

/* RS 0x08037D94 / BM 0x08037D9C (sub_08037D94)
 * Draws chip detail panel for halfword [r5+0x36], colBase = [r5+0xC] - 0x5F,
 * buf 0x0201B800, VRAM 0x06006E00, romDataAddr = RS dat_08036E0C.
 * Full form (with header) when [r5+0x50] == 0x38, else shorter form without header.
 */
void RomGbaChipDetailDrawSlotCCb(const u8 *ewram, u32 r5, u32 romDataAddr,
                                 const struct RomGbaChipDetailDrawCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->drawHeader || !calls->copyHeader || !calls->loadPaletteIdx ||
        !calls->drawBody || !calls->copyBody || !calls->drawIcon || !calls->copyIcon ||
        !calls->drawCode || !calls->copyCode || !ew_ok(r5, 0x54u, 4u)) {
        return;
    }
    if (ew_r32(ewram, r5 + 0x50u) == 0x38u) {
        mc97_chip_detail_draw_full(ewram, r5, 0x36u, 0x5Fu, 1u, 6u, 4u, 0xEu,
                                   0x0201B800u, 0x06006E00u, romDataAddr, 0x71u, 1, 1, calls, ctx);
    } else {
        mc97_chip_detail_draw_full(ewram, r5, 0x36u, 0x5Fu, 0u, 3u, 1u, 0xBu,
                                   0x0201B800u, 0x06006E00u, romDataAddr, 0x71u, 0, 1, calls, ctx);
    }
}

/* RS 0x08037E74 / BM 0x08037E7C (sub_08037E74)
 * Draws short chip detail panel for halfword [r5+0x40], colBase = [r5+0xC] - 0x4D,
 * buf 0x0201C000. Includes header when [r5+0x54] == 0x1E.
 */
void RomGbaChipDetailDrawSlotDCb(const u8 *ewram, u32 r5,
                                 const struct RomGbaChipDetailDrawCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->drawHeader || !calls->copyHeader || !calls->loadPaletteIdx ||
        !calls->drawBody || !calls->copyBody || !ew_ok(r5, 0x58u, 4u)) {
        return;
    }
    if (ew_r32(ewram, r5 + 0x54u) == 0x1Eu) {
        mc97_chip_detail_draw_full(ewram, r5, 0x40u, 0x4Du, 1u, 6u, 0u, 0u,
                                   0x0201C000u, 0u, 0u, 0x71u, 1, 0, calls, ctx);
    } else {
        mc97_chip_detail_draw_full(ewram, r5, 0x40u, 0x4Du, 0u, 1u, 0u, 0u,
                                   0x0201C000u, 0u, 0u, 0x71u, 0, 0, calls, ctx);
    }
}

/* RS 0x08037EE4 / BM 0x08037EEC (sub_08037EE4)
 * Same as sub_08037E74 with colBase = [r5+0xC] - 0x5F.
 */
void RomGbaChipDetailDrawSlotECb(const u8 *ewram, u32 r5,
                                 const struct RomGbaChipDetailDrawCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->drawHeader || !calls->copyHeader || !calls->loadPaletteIdx ||
        !calls->drawBody || !calls->copyBody || !ew_ok(r5, 0x58u, 4u)) {
        return;
    }
    if (ew_r32(ewram, r5 + 0x54u) == 0x1Eu) {
        mc97_chip_detail_draw_full(ewram, r5, 0x40u, 0x5Fu, 1u, 6u, 0u, 0u,
                                   0x0201C000u, 0u, 0u, 0x71u, 1, 0, calls, ctx);
    } else {
        mc97_chip_detail_draw_full(ewram, r5, 0x40u, 0x5Fu, 0u, 1u, 0u, 0u,
                                   0x0201C000u, 0u, 0u, 0x71u, 0, 0, calls, ctx);
    }
}

/* RS 0x0803863C / BM 0x08038644 (sub_0803863C; second entry at RS 0x08038640 / BM 0x08038648)
 * Indexes tableAddr (RS dat_0803867C for primary entry, dat_080386BC for second entry) by
 * ([sl+0x24] frameCounter & 0x1F) and pushes one OAM entry via sub_08025C84.
 */
void RomGbaOamBlinkListPushCb(const u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                              u32 r0, u32 r1, u32 r2, u32 tableAddr,
                              const struct RomGbaOamBlinkListPushCalls *calls, void *ctx) {
    u32 framePtr, idx, tile, attr01, attr2;

    if (!ewram || !calls || !calls->oamPush || !ew_ok(slAddr + 0x24u, 4u, 4u)) {
        return;
    }
    framePtr = ew_r32(ewram, slAddr + 0x24u);
    if (!ew_ok(framePtr, 2u, 2u)) {
        return;
    }
    idx = ew_r16(ewram, framePtr) & 0x1Fu;
    tile = mc97_rom_r16(rom, romSize, tableAddr + (idx << 1));
    attr01 = (r0 << 16) | r1;
    attr2 = (tile + (r2 << 1)) | 0x400u;
    calls->oamPush(ctx, attr01, attr2, 0u, 1u);
}

/* RS 0x080389B8 / BM 0x080389C0 (sub_080389B8)
 * Stores nextState at [r5+1], plays SFX 0x7F, and starts fade (0xC, 0x10).
 */
void RomGbaScreenBeginFadeStateCb(u8 *ewram, u32 nextState, u32 r5,
                                  const struct RomGbaScreenBeginFadeStateCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->playSoundEffect || !calls->startFade ||
        !ew_ok(r5 + 1u, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, r5 + 1u, nextState);
    calls->playSoundEffect(ctx, 0x7Fu);
    calls->startFade(ctx, 0xCu, 0x10u);
}
