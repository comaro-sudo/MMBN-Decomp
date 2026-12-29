/*
 * ROM-traced battle HUD and Navi attack record helpers (cprep93).
 * EWRAM-only C with explicit callback structs for every composite call.
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static int rom_ok(u32 addr, u32 len, u32 romSize) {
    return addr >= ROM_BASE && len <= romSize && addr - ROM_BASE <= romSize - len;
}

static u32 rom_r8(const u8 *rom, u32 a) { return rom[a - ROM_BASE]; }
static u32 rom_r16(const u8 *rom, u32 a) { return rom_r8(rom, a) | (rom_r8(rom, a + 1u) << 8); }
static u32 rom_r32(const u8 *rom, u32 a) { return rom_r16(rom, a) | (rom_r16(rom, a + 2u) << 16); }

/* RS/BM 0x080159B0 (asm/code_01.s:11364)
 * Clears u16 [0x020363F0 + 0x24] and calls sub_08007A80(2).
 * Asm leaves r0 from sub_08007A80 (ignored by callers). */
void RomGbaBattleGaugeResetCb(u8 *ewram, const struct RomGbaBattleGaugeResetCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->clearBattleFlag) return;
    ew_w16(ewram, 0x020363F0u + 0x24u, 0u);
    calls->clearBattleFlag(ctx, 2u);
}

/* RS/BM 0x08015AF4 (asm/code_01.s:11477)
 * Scans 3 x 0x14-byte entries at 0x0203DC90..0x0203DCCC.
 * If an entry has bit 0 of byte 0 set and word +4 == actorAddr, clears byte 0 and returns 0; else 1. */
u32 RomGbaBattleObjectListDeactivate(u8 *ewram, u32 actorAddr) {
    u32 cur;
    if (!ewram) return 1u;
    for (cur = 0x0203DC90u; cur != 0x0203DCCCu; cur += 0x14u) {
        if ((ew_r8(ewram, cur) & 1u) != 0u && ew_r32(ewram, cur + 4u) == actorAddr) {
            ew_w8(ewram, cur, 0u);
            return 0u;
        }
    }
    return 1u;
}

/* RS/BM 0x08015B6E (asm/code_01.s:11547)
 * Copies u16 [[[slAddr+0x18]+0x44]+0x24] into [0x020363F0+0x22], stores r0/r1 at +7/+8,
 * then calls sub_0801599C(1) and sub_08015E78(1). */
void RomGbaHudStartNumberChangeCb(u8 *ewram, u32 slAddr, u32 r0, u32 r1,
                                  const struct RomGbaHudStartNumberChangeCalls *calls, void *ctx) {
    u32 p1, p2;
    if (!ewram || !calls || !calls->hudSetFlag || !calls->hudUpdate) return;
    if (!ew_ok(slAddr + 0x18u, 4u, 4u)) return;
    p1 = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(p1 + 0x44u, 4u, 4u)) return;
    p2 = ew_r32(ewram, p1 + 0x44u);
    if (!ew_ok(p2 + 0x24u, 2u, 2u)) return;
    ew_w16(ewram, 0x020363F0u + 0x22u, ew_r16(ewram, p2 + 0x24u));
    ew_w8(ewram, 0x020363F0u + 7u, r0);
    ew_w8(ewram, 0x020363F0u + 8u, r1);
    calls->hudSetFlag(ctx, 1u);
    calls->hudUpdate(ctx, 1u);
}

/* RS/BM 0x08016148 (asm/code_01.s:12393)
 * Returns 0 if ([0x020363F0+0x48] & 0x20) == 0; else 2 if [0x02037CE0+8]==2 && [0x02037CE0]==4; else 1. */
u32 RomGbaHudFlag20State(const u8 *ewram) {
    if (!ewram) return 0u;
    if ((ew_r32(ewram, 0x020363F0u + 0x48u) & 0x20u) == 0u) return 0u;
    if (ew_r8(ewram, 0x02037CE0u + 8u) == 2u && ew_r8(ewram, 0x02037CE0u) == 4u) return 2u;
    return 1u;
}

/* RS/BM 0x0801617E (asm/code_01.s:12430)
 * Shows portrait message in HUD record 0x02037CE0.
 * msgTableAddr = 0x08016C04 (RS/BM), digitTableAddr = 0x08017A28 (RS/BM),
 * palSrcAddr = dat_08750E40 (RS 0x08750E40, BM 0x087508D0).
 * Returns 0 on success, 1 if busy or slot allocation returns 0xFF. */
u32 RomGbaHudShowPortraitMessageCb(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 msgOff, u32 numVal,
                                   u32 msgTableAddr, u32 digitTableAddr, u32 palSrcAddr,
                                   const struct RomGbaHudShowPortraitMessageCalls *calls, void *ctx) {
    const u32 rec = 0x02037CE0u;
    u32 entryAddr, slot, tilePtr, dst, row, col;
    if (!ewram || !rom || !calls || !calls->hudBusyMask || !calls->allocSlot ||
        !calls->configSlot || !calls->dmaQueuePushMode2 || !calls->bcdConvert ||
        !calls->hudSetFlag || !calls->hudUpdate || !calls->hudClearFlag) return 1u;
    if (calls->hudBusyMask(ctx) != 0u) return 1u;
    ew_w8(ewram, rec + 7u, 0u);
    ew_w8(ewram, rec, 0u);
    ew_w8(ewram, rec + 9u, numVal);
    if (numVal != 0u && msgOff == 0u) msgOff = 0x30u;
    ew_w8(ewram, rec + 1u, msgOff);
    if (!rom_ok(msgTableAddr + msgOff, 4u, romSize)) return 1u;
    entryAddr = rom_r32(rom, msgTableAddr + msgOff);
    if (!rom_ok(entryAddr, 4u, romSize)) return 1u;
    ew_w16(ewram, rec + 2u, rom_r16(rom, entryAddr));
    ew_w8(ewram, rec + 8u, rom_r8(rom, entryAddr + 2u));
    slot = calls->allocSlot(ctx);
    if (slot == 0xFFu) return 1u;
    ew_w8(ewram, rec + 6u, slot);
    calls->configSlot(ctx, 0u, 0x40u, 0xD0u, slot);
    tilePtr = entryAddr + 4u;
    dst = 0x06016C00u;
    for (row = 0u; row < 5u; row++) {
        for (col = 0u; col < 4u; col++) {
            u32 src = rom_ok(tilePtr, 4u, romSize) ? rom_r32(rom, tilePtr) : 0u;
            calls->dmaQueuePushMode2(ctx, src, dst, 0x20u);
            calls->dmaQueuePushMode2(ctx, src + 0x20u, dst + 0x80u, 0x20u);
            dst += 0x20u;
            tilePtr += 4u;
        }
        dst += 0x80u;
    }
    if (ew_r8(ewram, rec + 8u) == 1u) {
        u32 bcd, lo, hi, hiSrc, loSrc;
        if (rom_ok(tilePtr, 2u, romSize)) ew_w16(ewram, rec + 4u, rom_r16(rom, tilePtr));
        bcd = calls->bcdConvert(ctx, ew_r8(ewram, rec + 9u));
        lo = bcd & 0xFu;
        hi = bcd >> 4;
        if (hi == 0u) {
            hi = 0xAu;
            ew_w8(ewram, rec + 4u, (ew_r8(ewram, rec + 4u) - 4u) & 0xFFu);
        }
        hiSrc = rom_ok(digitTableAddr + (hi << 2), 4u, romSize) ? rom_r32(rom, digitTableAddr + (hi << 2)) : 0u;
        loSrc = rom_ok(digitTableAddr + (lo << 2), 4u, romSize) ? rom_r32(rom, digitTableAddr + (lo << 2)) : 0u;
        calls->dmaQueuePushMode2(ctx, hiSrc, 0x06017100u, 0x20u);
        calls->dmaQueuePushMode2(ctx, loSrc, 0x06017120u, 0x20u);
        calls->dmaQueuePushMode2(ctx, hiSrc + 0x20u, 0x06017140u, 0x20u);
        calls->dmaQueuePushMode2(ctx, loSrc + 0x20u, 0x06017160u, 0x20u);
    }
    calls->dmaQueuePushMode2(ctx, palSrcAddr, 0x030027A0u, 0x20u);
    calls->hudSetFlag(ctx, 0x20u);
    calls->hudUpdate(ctx, 0x20u);
    if (ew_r8(ewram, rec + 1u) == 0x24u) {
        calls->hudClearFlag(ctx, 0x40u);
    }
    return 0u;
}

/* RS/BM 0x0801627C (asm/code_01.s:12554)
 * Returns [0x020363F0+0x48] & 0x320 (asm returns in r3 and Z flag). */
u32 RomGbaHudBusyMask(const u8 *ewram) {
    if (!ewram) return 0u;
    return ew_r32(ewram, 0x020363F0u + 0x48u) & 0x00000320u;
}

/* RS/BM 0x08016440 (asm/code_01.s:12804)
 * Returns 1 if ([0x020363F0+0x48] & 0x100) != 0, else 0. */
u32 RomGbaHudFlag100Active(const u8 *ewram) {
    if (!ewram) return 0u;
    return (ew_r32(ewram, 0x020363F0u + 0x48u) & 0x00000100u) != 0u ? 1u : 0u;
}

/* RS/BM 0x08016454 (asm/code_01.s:12819)
 * Replaces/shows HUD message 0x100: checks busy mask, frees prior 0x100 slot if active,
 * calls sub_0801650C(r0, r1, r2, 0, 0, 0x02037CE0); on success (!= 1) sets flag 0x100 and returns 0, else 1. */
u32 RomGbaHudCloseMessage100Cb(const u8 *ewram, u32 r0, u32 r1, u32 r2,
                               const struct RomGbaHudCloseMessage100Calls *calls, void *ctx) {
    const u32 rec = 0x02037CE0u;
    u32 busy;
    if (!ewram || !calls || !calls->hudBusyMask || !calls->hudClearFlag || !calls->freeSlot ||
        !calls->hudSetupBanner || !calls->hudSetFlag || !calls->hudClearFlag2) return 1u;
    busy = calls->hudBusyMask(ctx);
    if (busy != 0u) {
        if (busy != 0x100u) return 1u;
        calls->hudClearFlag(ctx, 0x100u);
        if (ew_r8(ewram, rec) != 0xCu) {
            calls->freeSlot(ctx, ew_r8(ewram, rec + 6u));
        }
    }
    if (calls->hudSetupBanner(ctx, r0, r1, r2, 0u, 0u, rec) == 1u) return 1u;
    calls->hudSetFlag(ctx, 0x100u);
    calls->hudClearFlag2(ctx, 0x100u);
    return 0u;
}

/* RS/BM 0x080164A4 (asm/code_01.s:12860)
 * Returns 1 if ([0x020363F0+0x48] & 0x8000) != 0, else 0. (Literal _08016500 is 0x8000.) */
u32 RomGbaHudFlag8000Active(const u8 *ewram) {
    if (!ewram) return 0u;
    return (ew_r32(ewram, 0x020363F0u + 0x48u) & 0x00008000u) != 0u ? 1u : 0u;
}

/* RS/BM 0x08016916 (asm/code_01.s:13437)
 * Draws a HUD glyph via sub_0805397C using tables mapTableAddr (0x08016958) and
 * baseTableAddr (0x080169BC), then stores returned width (+3 if (s32)r1 < 0xD) at [0x020363F0 + 0x2C + r0].
 * textArcAddr = dat_0874A780, fontGfxAddr = dat_0868DF5C (differ RS/BM). */
void RomGbaHudDrawDigitByTableCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 r0, u32 r1, u32 r2, u32 r3, u32 r4,
                                 u32 mapTableAddr, u32 baseTableAddr,
                                 u32 textArcAddr, u32 fontGfxAddr,
                                 const struct RomGbaHudDrawDigitByTableCalls *calls, void *ctx) {
    u32 adj = r4;
    u32 msgId, width;
    if (!ewram || !rom || !calls || !calls->drawText) return;
    if ((s32)r1 == 0xD) {
        adj = rom_ok(mapTableAddr + r4, 1u, romSize) ? rom_r8(rom, mapTableAddr + r4) : 0u;
    } else if ((s32)r1 < 0xD) {
        adj = 0u;
    }
    msgId = (rom_ok(baseTableAddr + (r1 << 1), 2u, romSize) ? rom_r16(rom, baseTableAddr + (r1 << 1)) : 0u) + adj;
    width = calls->drawText(ctx, textArcAddr, msgId, r2, r3, 9u, 2u, fontGfxAddr, 0u);
    if ((s32)r1 < 0xD) width += 3u;
    ew_w8(ewram, 0x020363F0u + 0x2Cu + r0, width);
}

/* RS/BM 0x0801695C (asm/code_01.s:13479)
 * Copies three 0x40-byte digit tiles selected by [[slAddr+0x44] + 0x70 + set*4 + i] (i=0..2)
 * from fontGfxAddr (dat_0868DF5C, differs RS/BM) to dst + row*0x40 + i*0x40 via DmaQueue_PushMode2. */
void RomGbaHudCopyDigitTilesCb(const u8 *ewram, u32 slAddr, u32 fontGfxAddr,
                               u32 row, u32 set, u32 dst,
                               const struct RomGbaHudCopyDigitTilesCalls *calls, void *ctx) {
    u32 base, i;
    if (!ewram || !calls || !calls->dmaQueuePushMode2) return;
    if (!ew_ok(slAddr + 0x44u, 4u, 4u)) return;
    base = ew_r32(ewram, slAddr + 0x44u) + 0x70u + (set << 2);
    if (!ew_ok(base, 3u, 1u)) return;
    dst += (row << 1) * 0x20u;
    for (i = 0u; i < 3u; i++) {
        u32 tileIdx = ew_r8(ewram, base + i);
        calls->dmaQueuePushMode2(ctx, fontGfxAddr + tileIdx * 0x40u, dst, 0x40u);
        dst += 0x40u;
    }
}

/* RS/BM 0x08016A76 (asm/code_01.s:13642)
 * Stores val into [0x020363F0 + 0x16]. */
void RomGbaHudSetByte16(u8 *ewram, u8 val) {
    if (!ewram) return;
    ew_w8(ewram, 0x020363F0u + 0x16u, val);
}

/* RS/BM 0x0801E656 (asm/code_01.s:19894)
 * If ([actorAddr+0x40] & 3) == 0, calls sub_0801E670(v) where v = ([actorAddr+0x40] >> 4) & 3 (3 -> 1). */
void RomGbaActorTickPadEffectCb(const u8 *ewram, u32 actorAddr,
                                const struct RomGbaActorTickPadEffectCalls *calls, void *ctx) {
    u32 flags, v;
    if (!ewram || !calls || !calls->loadPadPalette) return;
    if (!ew_ok(actorAddr + 0x40u, 4u, 4u)) return;
    flags = ew_r32(ewram, actorAddr + 0x40u);
    if ((flags & 3u) != 0u) return;
    v = (flags >> 4) & 3u;
    if (v == 3u) v = 1u;
    calls->loadPadPalette(ctx, v);
}

/* RS/BM 0x08020A0A (asm/code_01.s:24621)
 * Copies [actorAddr+0x18] to [actorAddr+2] and queues 0x20-byte DMA from palSrcAddr (dat_0870C360) to 0x030027E0. */
void RomGbaSpriteLoadPalette2E0Cb(u8 *ewram, u32 actorAddr, u32 palSrcAddr,
                                  const struct RomGbaSpriteLoadPalette2E0Calls *calls, void *ctx) {
    if (!ewram || !calls || !calls->dmaQueuePushMode2) return;
    if (!ew_ok(actorAddr, 0x19u, 1u)) return;
    ew_w8(ewram, actorAddr + 2u, ew_r8(ewram, actorAddr + 0x18u));
    calls->dmaQueuePushMode2(ctx, palSrcAddr, 0x030027E0u, 0x20u);
}

/* RS 0x08020F30 / BM 0x08020F34 (asm/code_02.s:162)
 * Calls ZeroFillByWord(0x0203BC90, 0x10) and writes (u8)r0 to [0x0203BC90 + 4]. */
void RomGbaMapStateResetCb(u8 *ewram, u32 r0,
                           const struct RomGbaMapStateResetCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->zeroFillByWord) return;
    calls->zeroFillByWord(ctx, 0x0203BC90u, 0x10u);
    ew_w8(ewram, 0x0203BC90u + 4u, r0);
}

/* RS 0x08020F42 / BM 0x08020F46 (asm/code_02.s:174)
 * Reads side = [[slAddr+0x18]+0xD], calls sub_0800D742(side), builds msgIdx = r0 + [stats+0x23]*4,
 * and calls OpenCustomDialogue(textArcAddr, msgIdx). textArcAddr = dat_08749294 (differs RS/BM). */
void RomGbaMapShowActorDialogueCb(const u8 *ewram, u32 slAddr, u32 r0, u32 textArcAddr,
                                  const struct RomGbaMapShowActorDialogueCalls *calls, void *ctx) {
    u32 p1, side, statsAddr, v;
    if (!ewram || !calls || !calls->getNaviStats || !calls->openCustomDialogue) return;
    if (!ew_ok(slAddr + 0x18u, 4u, 4u)) return;
    p1 = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(p1 + 0xDu, 1u, 1u)) return;
    side = ew_r8(ewram, p1 + 0xDu);
    statsAddr = calls->getNaviStats(ctx, side);
    if (!ew_ok(statsAddr + 0x23u, 1u, 1u)) return;
    v = ew_r8(ewram, statsAddr + 0x23u);
    calls->openCustomDialogue(ctx, textArcAddr, r0 + v * 4u);
}

/* RS 0x080222B4 / BM 0x080222B8 (asm/code_02.s:2729)
 * Per-navi attack setup: BN4_NAVI_BYTE(0x23) -> naviId, indirect call via fnTableAddr[r0][naviId],
 * BN4_NAVI_BYTE(0x2B) -> shift, damage from dmgTableAddr[r0][naviId] into [[actorAddr+0x58]+0x78],
 * element from elemTableAddr[r0][naviId] to sub_08022D4C (bit 7 clear) or sub_08022D68 (bit 7 set).
 * RS tables: 0x08022324 / 0x08022334 / 0x08022344; BM: +4 each. Returns indirect call result (r0). */
u32 RomGbaNaviSetupAttackRecordCb(u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 r0, u32 actorAddr,
                                  u32 fnTableAddr, u32 dmgTableAddr, u32 elemTableAddr,
                                  const struct RomGbaNaviSetupAttackRecordCalls *calls, void *ctx) {
    u32 naviId, rec, subTbl, target, mode, shift, dmg, elem, side;
    if (!ewram || !rom || !calls || !calls->naviByte || !calls->indirectFn ||
        !calls->setElemLow || !calls->setElemHigh) return 0u;
    if (!ew_ok(actorAddr + 0x58u, 4u, 4u) || !ew_ok(actorAddr + 0x16u, 1u, 1u)) return 0u;
    naviId = calls->naviByte(ctx, actorAddr, 0x23u);
    rec = ew_r32(ewram, actorAddr + 0x58u) + 0x70u;
    if (!ew_ok(rec + 8u, 2u, 2u)) return 0u;
    subTbl = rom_ok(fnTableAddr + (r0 << 2), 4u, romSize) ? rom_r32(rom, fnTableAddr + (r0 << 2)) : 0u;
    target = rom_ok(subTbl + (naviId << 2), 4u, romSize) ? rom_r32(rom, subTbl + (naviId << 2)) : 0u;
    mode = calls->indirectFn(ctx, target, actorAddr, rec);
    shift = calls->naviByte(ctx, actorAddr, 0x2Bu);
    subTbl = rom_ok(dmgTableAddr + (r0 << 2), 4u, romSize) ? rom_r32(rom, dmgTableAddr + (r0 << 2)) : 0u;
    dmg = rom_ok(subTbl + (naviId << 1), 2u, romSize) ? rom_r16(rom, subTbl + (naviId << 1)) : 0u;
    if (mode == 2u) {
        if (shift != 0u) dmg = 0xAu;
    } else {
        dmg = (shift < 32u) ? (dmg << shift) : 0u;
    }
    ew_w16(ewram, rec + 8u, dmg);
    subTbl = rom_ok(elemTableAddr + (r0 << 2), 4u, romSize) ? rom_r32(rom, elemTableAddr + (r0 << 2)) : 0u;
    elem = rom_ok(subTbl + naviId, 1u, romSize) ? rom_r8(rom, subTbl + naviId) : 0u;
    side = ew_r8(ewram, actorAddr + 0x16u);
    if ((elem & 0x80u) == 0u) {
        calls->setElemLow(ctx, side, elem << 8);
    } else {
        calls->setElemHigh(ctx, side, (elem & 0x7Fu) << 8);
    }
    return mode;
}

/* RS 0x08022BA6 / BM 0x08022BAA (asm/code_02.s:3617)
 * Returns 0xFFFF unless [[actorAddr+0x58]+0x3A] == 0 and (sub_08012F96(actorAddr) & 0x1000) == 0,
 * in which case returns u16 [sub_0800BFEA([actorAddr+0x16]) + 2]. */
u32 RomGbaNaviChargeTimeValueCb(const u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviChargeTimeValueCalls *calls, void *ctx) {
    u32 extAddr, sidePtr;
    if (!ewram || !calls || !calls->statusGetBits || !calls->getSideStruct) return 0xFFFFu;
    if (!ew_ok(actorAddr + 0x58u, 4u, 4u) || !ew_ok(actorAddr + 0x16u, 1u, 1u)) return 0xFFFFu;
    extAddr = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(extAddr + 0x3Au, 2u, 2u)) return 0xFFFFu;
    if (ew_r16(ewram, extAddr + 0x3Au) != 0u) return 0xFFFFu;
    if ((calls->statusGetBits(ctx, actorAddr) & 0x1000u) != 0u) return 0xFFFFu;
    sidePtr = calls->getSideStruct(ctx, ew_r8(ewram, actorAddr + 0x16u));
    if (!ew_ok(sidePtr + 2u, 2u, 2u)) return 0xFFFFu;
    return ew_r16(ewram, sidePtr + 2u);
}

/* RS 0x08022CD2 / BM 0x08022CD6 (asm/code_02.s:3795)
 * Fills [[actorAddr+0x58]+0x70] from BN4_GET_CHIP(chipId) with r1 (+8) and r2 (+6),
 * then calls BN4_SET_ACTION(actorAddr, chip[0xB]) and sub_08015B9E(0x10). */
void RomGbaActorLoadChipRecord70FullCb(u8 *ewram, const u8 *rom, u32 romSize,
                                       u32 chipId, u32 r1, u32 r2, u32 actorAddr,
                                       const struct RomGbaActorLoadChipRecord70FullCalls *calls, void *ctx) {
    u32 rec, chipAddr;
    if (!ewram || !rom || !calls || !calls->getChip || !calls->setAction || !calls->hudClearFlag) return;
    if (!ew_ok(actorAddr + 0x58u, 4u, 4u)) return;
    rec = ew_r32(ewram, actorAddr + 0x58u) + 0x70u;
    if (!ew_ok(rec, 0x16u, 2u)) return;
    ew_w16(ewram, rec + 0x14u, chipId);
    chipAddr = calls->getChip(ctx, chipId);
    if (!rom_ok(chipAddr, 0x15u, romSize)) return;
    ew_w16(ewram, rec + 8u, r1);
    ew_w16(ewram, rec + 6u, r2);
    ew_w16(ewram, rec + 0xAu, rom_r8(rom, chipAddr + 0xAu));
    ew_w16(ewram, rec + 2u, rom_r16(rom, chipAddr + 4u));
    ew_w32(ewram, rec + 0xCu, rom_r32(rom, chipAddr + 0x10u));
    ew_w8(ewram, rec + 3u, rom_r8(rom, chipAddr + 0xCu));
    ew_w8(ewram, rec + 5u, rom_r8(rom, chipAddr + 0x14u));
    ew_w16(ewram, rec, 0u);
    ew_w8(ewram, rec + 4u, 0u);
    calls->setAction(ctx, actorAddr, rom_r8(rom, chipAddr + 0xBu));
    calls->hudClearFlag(ctx, 0x10u);
}

/* RS 0x08022FCC / BM 0x08022FD0 (asm/code_02.s:4225)
 * Reads 16-byte EWRAM row at 0x02037A70 + index*0x10:
 * r0 = u16[+0], r1 = u32[+4], r2 = u16[+2], r3 = u32[+8]. */
u32 RomGbaNaviAttackRowRead(const u8 *ewram, u32 index, u32 *outR1, u32 *outR2, u32 *outR3) {
    u32 row = 0x02037A70u + index * 0x10u;
    if (!ewram || !ew_ok(row, 0xCu, 4u)) {
        if (outR1) *outR1 = 0u;
        if (outR2) *outR2 = 0u;
        if (outR3) *outR3 = 0u;
        return 0u;
    }
    if (outR1) *outR1 = ew_r32(ewram, row + 4u);
    if (outR2) *outR2 = ew_r16(ewram, row + 2u);
    if (outR3) *outR3 = ew_r32(ewram, row + 8u);
    return ew_r16(ewram, row);
}

/* RS 0x080230F0 / BM 0x080230F4 (asm/code_02.s:4390)
 * Returns 1 if (sub_08012F96(actorAddr) & 0x20A) == 0, else 0. */
u32 RomGbaActorFlagsNotTestCb(u32 actorAddr, const struct RomGbaActorFlagsNotTestCalls *calls, void *ctx) {
    if (!calls || !calls->statusGetBits) return 0u;
    return (calls->statusGetBits(ctx, actorAddr) & 0x0000020Au) == 0u ? 1u : 0u;
}

/* RS 0x08023106 / BM 0x0802310A (asm/code_02.s:4405)
 * Walks signed (dx, dy) pairs returned by sub_0801DAC8(pattern) until dx == 0x7F.
 * Calls sub_0800AB88(actorAddr) each iteration; returns 1 if actor panel + (dx*dir, dy) == (col, row), else 0. */
u32 RomGbaPanelPatternContainsCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 col, u32 row, u32 pattern, u32 actorAddr,
                                 const struct RomGbaPanelPatternContainsCalls *calls, void *ctx) {
    u32 ptr;
    if (!ewram || !rom || !calls || !calls->getPattern || !calls->getFacingSign) return 0u;
    if (!ew_ok(actorAddr + 0x12u, 2u, 1u)) return 0u;
    ptr = calls->getPattern(ctx, pattern);
    for (;;) {
        s32 dx, dy, dir;
        u32 pCol, pRow;
        if (!rom_ok(ptr, 1u, romSize)) return 0u;
        dx = (s32)(s8)rom_r8(rom, ptr);
        if (dx == 0x7F) return 0u;
        dir = calls->getFacingSign(ctx, actorAddr);
        if (!rom_ok(ptr + 1u, 1u, romSize)) return 0u;
        dy = (s32)(s8)rom_r8(rom, ptr + 1u);
        pCol = (u32)(dx * dir) + ew_r8(ewram, actorAddr + 0x12u);
        pRow = (u32)dy + ew_r8(ewram, actorAddr + 0x13u);
        if (pCol == col && pRow == row) return 1u;
        ptr += 2u;
    }
}
