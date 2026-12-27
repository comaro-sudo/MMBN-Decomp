/*
 * core_custom_screen_rom.c — ROM-traced Custom Screen hand dealing, tilemap
 * fill, palette updates, deck shuffle/writeback, and RegChip/Soul-bit leaves.
 *
 * Complements core_custom_pick_rom.c (0x0801F9E0, 0x080202A4, 0x08020306) and
 * core_custom_unite_rom.c (0x0801EF4C..0x0801EFE8, 0x0801FEE4..0x08020028) for
 * C3-B2 hooking, replacing behavioural core_custom_screen.c.
 *
 * Directly translated from MMBN4 US (RS == BM) code_01.s:
 *   0x0801ED30  RomCustomTilemapFillRect       (fill WxH rect in 0x02036170, row/col major)
 *   0x0801F1FE  RomCustomMarkUsedSoulBit       (ORs (1 << soulId) >> 1 into [0x0203BF88])
 *   0x0801F210  RomCustomConsumeRegChipFlag    (clears [[sl+0x18]+0x17] and sets [queue+0x3C]=1)
 *   0x0801F5CC  RomCustomCodeTileAddr          (chip code -> tile address, clamps >0x1B)
 *   0x0801F5EC  RomCustomDealHandFromDeck      (deals non-duplicate chips from 0x0203BE80 to 0x02036440)
 *   0x0801F63C  RomCustomHandHasDeckOff        (tests if active hand slot references deckByteOff)
 *   0x0801FAF8  RomCustomUpdateHandTilePalettes(updates 2x2 tile palettes at 0x020362F8 for 10 slots)
 *   0x0801FD80  RomCustomChipNameBank          (splits 9-bit chipId into bank 0/1 + 8-bit index)
 *   0x080200F4  RomCustomShuffleUnpickedDeck   (compacts locked chips, shuffles tail, restores)
 *   0x0802019E  RomCustomPrepareShuffleScratch (copies unpicked hand+tail to 0x0203AC30 & shuffles)
 *   0x08020232  RomCustomWriteBackShuffledDeck (writes shuffled 0x0203AC30 back into 0x0203BE80)
 */

#include "core_ewram_rom.h"

#define CUSTOM_TILEMAP_ADDR 0x02036170u
#define CUSTOM_HAND_PAL_MAP 0x020362F8u
#define CUSTOM_STATE_ADDR   0x02036440u
#define CUSTOM_SCRATCH_ADDR 0x0203AC30u
#define CUSTOM_DECK_ADDR    0x0203BE80u
#define CUSTOM_USED_SOULS   0x0203BF88u

/* 0x0801FB68: hand tile palette bits (normal=0xB000, greyed=0xC000, selected=0x9000) */
static const u16 s_handPalBits[3] = { 0xB000u, 0xC000u, 0x9000u };

/* 0x08020294: shuffle-prefix offset table indexed by refillCount (0..8) */
static const u8 s_shufflePrefix[12] = {
    0u, 0u, 0u, 1u, 1u, 2u, 2u, 3u, 3u, 0u, 0u, 0u
};

/* 0x0801ED30: fill WxH rect in Custom Screen tilemap 0x02036170 (stride 0x1E bytes) */
void RomCustomTilemapFillRect(u8 *ewram, u32 col, u32 row,
                              u16 baseTile, u32 width, u32 height, u32 colMajor) {
    u32 step = (colMajor == 1u) ? height : 1u;
    u32 rowAddr = CUSTOM_TILEMAP_ADDR + row * 0x1Eu + (col << 1);
    u32 curBase = (u32)baseTile;
    u32 y, x;

    if (!ewram || width == 0u || height == 0u) {
        return;
    }
    for (y = height; y > 0u; --y) {
        u32 p = rowAddr;
        u32 tile = curBase;
        for (x = width; x > 0u; --x) {
            if (!ew_ok(p, 2u, 2u)) {
                return;
            }
            ew_w16(ewram, p, (u16)tile);
            p += 2u;
            tile += step;
        }
        rowAddr += 0x1Eu;
        if (step != 1u) {
            curBase += 1u;
        } else {
            curBase = tile;
        }
    }
}

/* 0x0801F1FE: OR (1 << soulId) >> 1 into [0x0203BF88] (D2: ARM shift >= 32 gives 0) */
void RomCustomMarkUsedSoulBit(u8 *ewram, u32 soulId) {
    u32 sh;
    u32 bit;
    if (!ewram || !ew_ok(CUSTOM_USED_SOULS, 4u, 4u)) {
        return;
    }
    sh = soulId & 0xFFu;
    bit = (sh < 32u) ? ((1u << sh) >> 1) : 0u;
    ew_w32(ewram, CUSTOM_USED_SOULS, ew_r32(ewram, CUSTOM_USED_SOULS) | bit);
}

/* 0x0801F210: if [[sl+0x18]+0x17] != 0, clear it and set [queueAddr+0x3C] = 1 */
void RomCustomConsumeRegChipFlag(u8 *ewram, u32 slAddr, u32 queueAddr) {
    u32 stAddr;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u) || !ew_ok(queueAddr + 0x3Cu, 2u, 2u)) {
        return;
    }
    stAddr = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(stAddr + 0x17u, 1u, 1u)) {
        return;
    }
    if (ew_r8(ewram, stAddr + 0x17u) != 0u) {
        ew_w8(ewram, stAddr + 0x17u, 0u);
        ew_w16(ewram, queueAddr + 0x3Cu, 1u);
    }
}

/* 0x0801F5CC: chip code -> 64-byte tile address (0x1B -> darkTileAddr, >0x1B clamped to 0x1B) */
u32 RomCustomCodeTileAddr(s32 code, u32 codeTableAddr, u32 darkTileAddr) {
    if (code == 0x1B) {
        return darkTileAddr;
    }
    if (code > 0x1B) {
        code = 0x1B;
    }
    return codeTableAddr + ((u32)code << 6);
}

/* 0x0801F63C (D3): returns 1 if any hand slot (& maskR7) holds deckByteOff;
 * exact ROM do-while still reads slot at off=-2 (0x0203645E) when hand size is 0. */
u32 RomCustomHandHasDeckOffEx(const u8 *ewram, u32 deckByteOff, u32 maskR7) {
    s32 off;

    if (!ewram || !ew_ok(CUSTOM_STATE_ADDR, 0x38u, 4u)) {
        return 0u;
    }
    off = (s32)((u32)ew_r8(ewram, CUSTOM_STATE_ADDR + 0x11u) << 1) - 2;
    do {
        u32 addr = (CUSTOM_STATE_ADDR + 0x20u + (u32)off) & ~1u;
        if (ew_ok(addr, 2u, 2u)) {
            u16 slot = ew_r16(ewram, addr);
            if (((u32)slot & maskR7) != 0u && (u32)(slot & 0xFFu) == deckByteOff) {
                return 1u;
            }
        }
        off -= 2;
    } while (off >= 0);
    return 0u;
}

/* 0x0801F63C: default mask 0x0200 wrapper */
u32 RomCustomHandHasDeckOff(const u8 *ewram, u32 deckByteOff) {
    return RomCustomHandHasDeckOffEx(ewram, deckByteOff, 0x0200u);
}

/* 0x0801F5EC: deal non-duplicate chips from deck 0x0203BE80 into empty hand slots */
void RomCustomDealHandFromDeck(u8 *ewram) {
    u32 count;
    u32 endOff;
    u32 deckOff = 0u;
    u32 slotOff = 0u;

    if (!ewram || !ew_ok(CUSTOM_STATE_ADDR, 0x38u, 4u) || !ew_ok(CUSTOM_DECK_ADDR, 0x3Cu, 2u)) {
        return;
    }
    count = (u32)ew_r8(ewram, CUSTOM_STATE_ADDR + 0x11u);
    if (count == 0u) {
        return;
    }
    endOff = count << 1;

    while (deckOff < 0x3Cu) {
        u32 advanceDeck = 0u;
        u16 curSlot = ew_r16(ewram, CUSTOM_STATE_ADDR + 0x20u + slotOff);
        if ((curSlot & 0x0200u) == 0u) {
            u16 deckChip;
            advanceDeck = 2u;
            deckChip = ew_r16(ewram, CUSTOM_DECK_ADDR + deckOff);
            if (deckChip == 0xFFFFu) {
                break;
            }
            if (RomCustomHandHasDeckOff(ewram, deckOff) == 1u) {
                deckOff += advanceDeck;
                continue;
            }
            ew_w16(ewram, CUSTOM_STATE_ADDR + 0x20u + slotOff, (u16)(0x0100u + deckOff));
        }
        slotOff += 2u;
        if (slotOff == endOff) {
            break;
        }
        deckOff += advanceDeck;
    }
}

/* 0x0801FAF8: update palette bits of 2x2 hand icon tile blocks at 0x020362F8 */
void RomCustomUpdateHandTilePalettes(u8 *ewram, u32 customAddr) {
    u32 mapPtr = CUSTOM_HAND_PAL_MAP;
    u32 i;

    if (!ewram || !ew_ok(customAddr, 0x38u, 4u) || !ew_ok(CUSTOM_HAND_PAL_MAP, 0xC0u, 2u)) {
        return;
    }
    for (i = 0u; i < 10u; ++i) {
        u8 fl = ew_r8(ewram, customAddr + 0x21u + (i << 1));
        if ((fl & 1u) != 0u) {
            u32 palIdx = 0u;
            u16 pal;
            if ((fl & 8u) != 0u) {
                break;
            }
            if ((fl & 4u) != 0u) {
                palIdx = 1u;
            }
            if ((fl & 2u) != 0u) {
                palIdx = 2u;
            }
            pal = s_handPalBits[palIdx];
            ew_w16(ewram, mapPtr + 0x00u, (u16)((ew_r16(ewram, mapPtr + 0x00u) & 0x03FFu) | pal));
            ew_w16(ewram, mapPtr + 0x02u, (u16)((ew_r16(ewram, mapPtr + 0x02u) & 0x03FFu) | pal));
            ew_w16(ewram, mapPtr + 0x1Eu, (u16)((ew_r16(ewram, mapPtr + 0x1Eu) & 0x03FFu) | pal));
            ew_w16(ewram, mapPtr + 0x20u, (u16)((ew_r16(ewram, mapPtr + 0x20u) & 0x03FFu) | pal));
        }
        mapPtr += 4u;
        if (i == 4u) {
            mapPtr += 0x46u;
        }
    }
}

/* 0x0801FD80: split 9-bit chipId into name bank0/bank1 address and 8-bit index */
u32 RomCustomChipNameBank(u32 packedChip, u32 bank0Addr, u32 bank1Addr, u32 *outIndex) {
    u32 id = packedChip & 0x01FFu;
    if (id <= 0xFFu) {
        if (outIndex) {
            *outIndex = id;
        }
        return bank0Addr;
    }
    if (outIndex) {
        *outIndex = id & 0xFFu;
    }
    return bank1Addr;
}

/* Internal EWRAM helper matching 0x080202A4 (sets bit 0x8000 on [custom+0x20] if RegChip locked) */
static u32 custom_refill_count_ewram(u8 *ewram, u32 customAddr, u32 slAddr) {
    u32 handSize = (u32)ew_r8(ewram, customAddr + 0x11u);
    u32 deckRem  = (u32)ew_r8(ewram, customAddr + 0x15u);
    u32 avail    = (deckRem < handSize) ? deckRem : handSize;
    u32 picked   = (u32)ew_r8(ewram, customAddr + 0x12u);
    u32 count    = avail - picked;
    u32 stAddr;

    if (count == 0u) {
        return 0u;
    }
    stAddr = ew_r32(ewram, slAddr + 0x18u);
    if (ew_ok(stAddr + 0x17u, 1u, 1u) && ew_r8(ewram, stAddr + 0x17u) != 0u) {
        u16 s0 = ew_r16(ewram, customAddr + 0x20u);
        if ((s0 & 0x0200u) == 0u) {
            ew_w16(ewram, customAddr + 0x20u, (u16)(s0 | 0x8000u));
            count -= 1u;
        }
    }
    return count;
}

/* 0x080200F4: shuffle unpicked deck entries while preserving picked/RegChip slots */
void RomCustomShuffleUnpickedDeck(u8 *ewram, u32 customAddr, u32 slAddr,
                                  RomShuffleU16Fn shuffleFn, void *ctx) {
    u32 stAddr;
    u32 regLocked = 0u;
    u32 lockedCount;
    u32 deckRem;

    if (!ewram || !ew_ok(customAddr, 0x38u, 4u) || !ew_ok(slAddr + 0x18u, 4u, 4u) ||
        !ew_ok(CUSTOM_DECK_ADDR, 0x3Cu, 2u)) {
        return;
    }
    stAddr = ew_r32(ewram, slAddr + 0x18u);
    if (ew_ok(stAddr + 0x17u, 1u, 1u)) {
        regLocked = (u32)ew_r8(ewram, stAddr + 0x17u);
    }
    if (regLocked != 0u) {
        u16 s0 = ew_r16(ewram, customAddr + 0x20u);
        s0 = (u16)(s0 | 0x8000u);
        ew_w16(ewram, customAddr + 0x20u, s0);
        if ((s0 & 0x0200u) != 0u) {
            regLocked = 0u;
        }
    }

    lockedCount = regLocked + (u32)ew_r8(ewram, customAddr + 0x12u);
    if (lockedCount != 0u) {
        u32 slotOff = 0x20u;
        u32 dstOff = 0u;
        u32 rem = lockedCount;
        while (rem != 0u && slotOff < 0x38u) {
            u16 slot = ew_r16(ewram, customAddr + slotOff);
            if ((slot & 0x8200u) != 0u) {
                u32 srcOff = (u32)(slot & 0xFFu);
                u16 a = ew_r16(ewram, CUSTOM_DECK_ADDR + srcOff);
                u16 b = ew_r16(ewram, CUSTOM_DECK_ADDR + dstOff);
                ew_w16(ewram, CUSTOM_DECK_ADDR + srcOff, b);
                ew_w16(ewram, CUSTOM_DECK_ADDR + dstOff, a);
                dstOff += 2u;
                rem -= 1u;
            }
            slotOff += 2u;
        }
    }

    deckRem = (u32)ew_r8(ewram, customAddr + 0x15u);
    if (deckRem > lockedCount && shuffleFn) {
        shuffleFn(CUSTOM_DECK_ADDR + (lockedCount << 1), deckRem - lockedCount, 0x1Eu, ctx);
    }

    if (lockedCount != 0u) {
        s32 slotOff = 0x32;
        u32 dstOff = (lockedCount - 1u) << 1;
        u32 rem = lockedCount;
        while (rem != 0u && slotOff >= 0x20) {
            u16 slot = ew_r16(ewram, customAddr + (u32)slotOff);
            if ((slot & 0x8200u) != 0u) {
                u32 srcOff = (u32)(slot & 0xFFu);
                u16 a = ew_r16(ewram, CUSTOM_DECK_ADDR + srcOff);
                u16 b = ew_r16(ewram, CUSTOM_DECK_ADDR + dstOff);
                ew_w16(ewram, CUSTOM_DECK_ADDR + srcOff, b);
                ew_w16(ewram, CUSTOM_DECK_ADDR + dstOff, a);
                dstOff -= 2u;
                rem -= 1u;
            }
            slotOff -= 2;
        }
    }

    ew_w16(ewram, customAddr + 0x20u,
           (u16)(ew_r16(ewram, customAddr + 0x20u) & (u16)(~0x8000u)));
}

/* 0x0802019E: gather unpicked hand + remaining deck into scratch 0x0203AC30 and shuffle */
void RomCustomPrepareShuffleScratch(u8 *ewram, u32 customAddr, u32 slAddr,
                                    RomShuffleU16Fn shuffleFn, void *ctx) {
    u32 i;
    u32 refill;
    u32 prefix;
    u32 dst = CUSTOM_SCRATCH_ADDR;
    u32 deckPtr = CUSTOM_DECK_ADDR;
    u32 slotPtr;
    u32 rem;
    u32 handSize;
    u32 deckRem;

    if (!ewram || !ew_ok(customAddr, 0x38u, 4u) || !ew_ok(slAddr + 0x18u, 4u, 4u) ||
        !ew_ok(CUSTOM_SCRATCH_ADDR, 0x3Cu, 4u) || !ew_ok(CUSTOM_DECK_ADDR, 0x3Cu, 2u)) {
        return;
    }
    for (i = 0u; i < 0x3Cu; i += 4u) {
        ew_w32(ewram, CUSTOM_SCRATCH_ADDR + i, 0u);
    }
    refill = custom_refill_count_ewram(ewram, customAddr, slAddr);
    if (refill == 0u) {
        return;
    }
    prefix = (refill < 12u) ? (u32)s_shufflePrefix[refill] : 0u;
    slotPtr = customAddr + 0x20u;
    rem = refill;
    while (rem != 0u) {
        if ((ew_r16(ewram, slotPtr) & 0x8200u) == 0u) {
            ew_w16(ewram, dst, ew_r16(ewram, deckPtr));
            dst += 2u;
            rem -= 1u;
        }
        slotPtr += 2u;
        deckPtr += 2u;
    }

    handSize = (u32)ew_r8(ewram, customAddr + 0x11u);
    deckRem  = (u32)ew_r8(ewram, customAddr + 0x15u);
    if (deckRem > handSize) {
        u32 tailCount = deckRem - handSize;
        for (i = 0u; i < tailCount; ++i) {
            ew_w16(ewram, dst + (i << 1), ew_r16(ewram, CUSTOM_DECK_ADDR + ((handSize + i) << 1)));
        }
        if (shuffleFn) {
            u32 tailShuffle = deckRem - (handSize - refill) - prefix;
            shuffleFn(CUSTOM_SCRATCH_ADDR, refill, refill, ctx);
            shuffleFn(CUSTOM_SCRATCH_ADDR + (prefix << 1), tailShuffle, tailShuffle, ctx);
        }
    }
    if (shuffleFn) {
        shuffleFn(CUSTOM_SCRATCH_ADDR, refill, refill, ctx);
    }
    ew_w16(ewram, customAddr + 0x20u,
           (u16)(ew_r16(ewram, customAddr + 0x20u) & (u16)(~0x8000u)));
}

/* 0x08020232: write shuffled scratch 0x0203AC30 back into unpicked deck slots */
void RomCustomWriteBackShuffledDeck(u8 *ewram, u32 customAddr, u32 slAddr) {
    u32 refill;
    u32 src = CUSTOM_SCRATCH_ADDR;
    u32 deckPtr = CUSTOM_DECK_ADDR;
    u32 slotPtr;
    u32 rem;
    u32 handSize;
    u32 deckRem;
    u32 i;

    if (!ewram || !ew_ok(customAddr, 0x38u, 4u) || !ew_ok(slAddr + 0x18u, 4u, 4u) ||
        !ew_ok(CUSTOM_SCRATCH_ADDR, 0x3Cu, 2u) || !ew_ok(CUSTOM_DECK_ADDR, 0x3Cu, 2u)) {
        return;
    }
    refill = custom_refill_count_ewram(ewram, customAddr, slAddr);
    if (refill == 0u) {
        return;
    }
    slotPtr = customAddr + 0x20u;
    rem = refill;
    while (rem != 0u) {
        if ((ew_r16(ewram, slotPtr) & 0x8200u) == 0u) {
            ew_w16(ewram, deckPtr, ew_r16(ewram, src));
            src += 2u;
            rem -= 1u;
        }
        slotPtr += 2u;
        deckPtr += 2u;
    }

    handSize = (u32)ew_r8(ewram, customAddr + 0x11u);
    deckRem  = (u32)ew_r8(ewram, customAddr + 0x15u);
    if (deckRem > handSize) {
        u32 tailCount = deckRem - handSize;
        for (i = 0u; i < tailCount; ++i) {
            ew_w16(ewram, CUSTOM_DECK_ADDR + ((handSize + i) << 1), ew_r16(ewram, src + (i << 1)));
        }
    }
    ew_w16(ewram, customAddr + 0x20u,
           (u16)(ew_r16(ewram, customAddr + 0x20u) & (u16)(~0x8000u)));
}

/* 0x0801FACC (cprep3 B1): returns 1 if chip record subKind (+0x07) == 0x0F (Soul pseudo-chip), else 0 */
u32 RomCustomChipIsSoulKind(const struct RomChipRecord44 *rec) {
    return (rec && rec->subKind == 0x0Fu) ? 1u : 0u;
}

/* 0x0801FAB8 (cprep3 B2): read slotOff = customRam[fieldOff]; if < 0x20 return slotOff + 0x160
 * (asm: adds #0x61; adds #0xFF), else delegate to RomCustomSlotReadChip (0x0801EF4C). */
u16 RomCustomReadHandOrSpecialChip(const u8 *customRam,
                                   u8 fieldOff,
                                   const u16 *deck,
                                   const u16 *darkPool,
                                   const u16 *extraPool,
                                   u8 *outFromDarkPool) {
    u8 slotOff;
    if (!customRam) {
        if (outFromDarkPool) {
            *outFromDarkPool = 0u;
        }
        return 0u;
    }
    slotOff = customRam[fieldOff];
    if (slotOff < 0x20u) {
        if (outFromDarkPool) {
            *outFromDarkPool = 0u;
        }
        return (u16)((u32)slotOff + 0x160u);
    }
    return RomCustomSlotReadChip(customRam, slotOff, deck, darkPool, extraPool, outFromDarkPool);
}

/* --- cprep5 A1/A2 additions --- */
#define IW_BASE 0x03000000u
#define IW_LEN  0x00008000u
#define DRAW_CMD_QUEUE_ADDR 0x03003260u
#define DRAW_CMD_COUNT_ADDR 0x03002038u

static int iw_ok(u32 addr, u32 len) {
    return addr >= IW_BASE && len <= IW_LEN && (addr - IW_BASE) <= (IW_LEN - len);
}

static u32 iw_r32(const u8 *iw, u32 addr) {
    u32 o = addr - IW_BASE;
    return (u32)iw[o] | ((u32)iw[o + 1u] << 8) | ((u32)iw[o + 2u] << 16) | ((u32)iw[o + 3u] << 24);
}

static void iw_w32(u8 *iw, u32 addr, u32 v) {
    u32 o = addr - IW_BASE;
    iw[o]      = (u8)(v & 0xFFu);
    iw[o + 1u] = (u8)((v >> 8) & 0xFFu);
    iw[o + 2u] = (u8)((v >> 16) & 0xFFu);
    iw[o + 3u] = (u8)((v >> 24) & 0xFFu);
}

static u32 cs_rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    u32 o;
    if (!rom || addr < 0x08000000u) return 0u;
    o = addr - 0x08000000u;
    if (o + 4u > romSize) return 0u;
    return (u32)rom[o] | ((u32)rom[o + 1u] << 8) | ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
}

/* 0x080078A8 (RS == BM): push 4-word draw command to IWRAM queue 0x03003260 (count at 0x03002038) */
void RomGbaDrawCmdQueuePush(u8 *iwram, u32 w0, u32 w1, u32 w2, u32 w3) {
    u32 count, dst;
    if (!iwram || !iw_ok(DRAW_CMD_COUNT_ADDR, 4u)) {
        return;
    }
    count = iw_r32(iwram, DRAW_CMD_COUNT_ADDR);
    dst = DRAW_CMD_QUEUE_ADDR + (count << 4);
    if (!iw_ok(dst, 16u)) {
        return;
    }
    iw_w32(iwram, dst + 0u,  w0);
    iw_w32(iwram, dst + 4u,  w1);
    iw_w32(iwram, dst + 8u,  w2);
    iw_w32(iwram, dst + 12u, w3);
    iw_w32(iwram, DRAW_CMD_COUNT_ADDR, count + 1u);
}

/* 0x0801EE38 (RS == BM): push 4 cursor OAM entries from 2x4-word ROM table */
void RomCustomPushCursorOam(const u8 *ewram, u8 *iwram, const u8 *rom, u32 romSize,
                            u32 customAddr, u32 x, u32 y, u32 tableRomAddr) {
    u32 frame;
    u32 baseXY;
    u32 attr1;
    u32 tbl;
    s32 off;

    if (!ewram || !iwram || !ew_ok(customAddr + 0x40u, 4u, 4u)) {
        return;
    }
    frame = (ew_r32(ewram, customAddr + 0x40u) >> 3) & 1u;
    baseXY = (((x - 3u) << 16) + (y - 3u));
    attr1 = 0x0000D360u + frame;
    tbl = tableRomAddr + (frame << 4);
    for (off = 12; off >= 0; off -= 4) {
        u32 entry = cs_rom_r32(rom, romSize, tbl + (u32)off);
        RomGbaDrawCmdQueuePush(iwram, entry + baseXY, attr1, 0u, 0u);
    }
}

/* 0x0801ED74 (RS == BM): push main cursor OAM (uses dat_0801ED84) */
void RomCustomDrawCursorMain(const u8 *ewram, u8 *iwram, const u8 *rom, u32 romSize,
                             u32 customAddr, u32 x, u32 y) {
    RomCustomPushCursorOam(ewram, iwram, rom, romSize, customAddr, x, y, 0x0801ED84u);
}

/* 0x0801EDA4 (RS == BM): push sub cursor OAM (uses dat_0801EDB4) */
void RomCustomDrawCursorSub(const u8 *ewram, u8 *iwram, const u8 *rom, u32 romSize,
                            u32 customAddr, u32 x, u32 y) {
    RomCustomPushCursorOam(ewram, iwram, rom, romSize, customAddr, x, y, 0x0801EDB4u);
}

/* 0x0801EECC (RS == BM): push Custom Screen gauge-scroll OAM when [[sl+8]+0x18] <= 0x28 */
void RomCustomDrawGaugeScroll(const u8 *ewram, u8 *iwram, u32 slAddr) {
    u32 p8;
    s32 v;
    if (!ewram || !iwram || !ew_ok(slAddr + 8u, 4u, 4u)) {
        return;
    }
    p8 = ew_r32(ewram, slAddr + 8u);
    if (!ew_ok(p8 + 0x18u, 2u, 2u)) {
        return;
    }
    v = (s32)ew_r16(ewram, p8 + 0x18u);
    if (v <= 0x28) {
        u32 w0 = (((u32)(0x18 - v) & 0x01FFu) << 16) + 0x40000050u;
        RomGbaDrawCmdQueuePush(iwram, w0, 0x0000B372u, 0u, 0u);
    }
}

/* 0x0801EF00 (RS == BM): Custom Screen OK/ADD button blink DMA + OAM push */
void RomCustomDrawOkButton(const u8 *ewram, u8 *iwram, u32 customAddr,
                           u32 gfxSrcAddr, RomDmaPushFn dmaPushFn, void *ctx) {
    u8 state;
    u32 tick;
    if (!ewram || !iwram || !ew_ok(customAddr, 0x44u, 4u)) {
        return;
    }
    state = ew_r8(ewram, customAddr + 2u);
    if (state == 0x18u || state == 0x1Cu) {
        return;
    }
    tick = ew_r32(ewram, customAddr + 0x40u);
    if ((tick & 7u) == 1u && dmaPushFn) {
        u32 off = (tick & 8u) << 6;
        dmaPushFn(gfxSrcAddr + off, 0x06016C40u, 0x200u, ctx);
    }
    RomGbaDrawCmdQueuePush(iwram, 0x80010064u, 0x0000D362u, 0u, 0u);
}

/* 0x0801FDEC (RS == BM): push `count` consecutive 0x40-byte DMAs (do-while) */
void RomCustomPushDmaRepeat64(u32 srcAddr, u32 dstAddr, u32 count,
                              RomDmaPushFn dmaPushFn, void *ctx) {
    if (!dmaPushFn) {
        return;
    }
    do {
        dmaPushFn(srcAddr, dstAddr, 0x40u, ctx);
        dstAddr += 0x40u;
    } while (--count != 0u);
}

/* 0x0801F59C (RS == BM): chipIdRaw & 0x1FF -> icon ROM addr (0x1FF -> blankIconAddr) */
u32 RomCustomGetChipIconAddr(u32 chipIdRaw, const u8 *rom, u32 romSize,
                             u32 chipTableAddr, u32 blankIconAddr) {
    u32 id = chipIdRaw & 0x01FFu;
    if (id == 0x01FFu) {
        return blankIconAddr;
    }
    return cs_rom_r32(rom, romSize, chipTableAddr + id * 0x2Cu + 0x20u);
}

/* 0x0801F58C (RS == BM): push 0x80-byte chip icon DMA, return dstVramAddr + 0x80 */
u32 RomCustomPushChipIconDma(u32 chipIdRaw, u32 dstVramAddr, const u8 *rom, u32 romSize,
                             u32 chipTableAddr, u32 blankIconAddr,
                             RomDmaPushFn dmaPushFn, void *ctx) {
    u32 src = RomCustomGetChipIconAddr(chipIdRaw, rom, romSize, chipTableAddr, blankIconAddr);
    if (dmaPushFn) {
        dmaPushFn(src, dstVramAddr, 0x80u, ctx);
    }
    return dstVramAddr + 0x80u;
}

/* 0x0801FDA4 (RS == BM, cprep6 A6): cursor chip -> description bank0/bank1 + 8-bit index */
u32 RomCustomGetCursorDescBank(const u8 *customRam,
                               const u16 *deck,
                               const u16 *darkPool,
                               const u16 *extraPool,
                               u32 gatePassed,
                               u32 fallbackValid,
                               u32 bank0Addr,
                               u32 bank1Addr,
                               u32 *outIndex) {
    u8 slotOff;
    u16 raw;
    if (!customRam) {
        if (outIndex) *outIndex = 0u;
        return bank0Addr;
    }
    slotOff = (u8)(0x20u + (((u32)customRam[0x0B] * 5u + (u32)customRam[0x0A]) << 1));
    raw = RomCustomSlotReadChip(customRam, slotOff, deck, darkPool, extraPool, 0);
    raw = RomCustomPickGate(raw, gatePassed, fallbackValid);
    if (raw == 0x3784u) {
        raw = (u16)(raw - 0x14u);
    }
    return RomCustomChipNameBank((u32)raw, bank0Addr, bank1Addr, outIndex);
}

/* 0x0801FE44 (RS == BM, cprep6 A7): push OK-button preview DMA batch */
void RomCustomPushPreviewOkDma(u32 blankTileAddr, u32 previewGfxAddr, u32 previewPalAddr,
                               u32 padTileAddr, RomDmaPushFn dmaPushFn, void *ctx) {
    if (!dmaPushFn) {
        return;
    }
    RomCustomPushDmaRepeat64(blankTileAddr, 0x06009380u, 8u, dmaPushFn, ctx);
    dmaPushFn(previewGfxAddr, 0x06009580u, 0x0540u, ctx);
    dmaPushFn(previewPalAddr, 0x03002B90u, 0x0020u, ctx);
    RomCustomPushDmaRepeat64(padTileAddr, 0x06009AC0u, 4u, dmaPushFn, ctx);
}

/* 0x0801FE78 (RS == BM, cprep6 A7): push ADD-button preview DMA batch (includes remaining-count digit) */
void RomCustomPushPreviewAddDma(const u8 *ewram, u32 customAddr,
                                u32 blankTileAddr, u32 previewGfxAddr, u32 previewPalAddr,
                                u32 padTileAddr, u32 digitTableAddr,
                                RomDmaPushFn dmaPushFn, void *ctx) {
    u32 count;
    if (!ewram || !dmaPushFn || !ew_ok(customAddr + 0x1Au, 1u, 1u)) {
        return;
    }
    RomCustomPushDmaRepeat64(blankTileAddr, 0x06009380u, 8u, dmaPushFn, ctx);
    dmaPushFn(previewGfxAddr, 0x06009580u, 0x0540u, ctx);
    dmaPushFn(previewPalAddr, 0x03002B90u, 0x0020u, ctx);
    RomCustomPushDmaRepeat64(padTileAddr, 0x06009AC0u, 3u, dmaPushFn, ctx);
    count = (u32)ew_r8(ewram, customAddr + 0x1Au);
    dmaPushFn(digitTableAddr + (count << 6), 0x06009B80u, 0x0040u, ctx);
}

/* --- cprep10 Part D: missing Custom Screen leaf / hooked-callee functions (RS == BM) --- */

/* 0x0801EDD4: draw main cursor OAM at fixed (0x38, 0x80) using dat_0801EDE8 */
void RomCustomDrawCursorMainAt38_80(const u8 *ewram, u8 *iwram, const u8 *rom, u32 romSize,
                                    u32 customAddr) {
    RomCustomPushCursorOam(ewram, iwram, rom, romSize, customAddr, 0x38u, 0x80u, 0x0801EDE8u);
}

/* 0x0801EE08: draw sub cursor OAM at (x, y) using dat_0801EE18 */
void RomCustomDrawCursorSubAt(const u8 *ewram, u8 *iwram, const u8 *rom, u32 romSize,
                              u32 customAddr, u32 x, u32 y) {
    RomCustomPushCursorOam(ewram, iwram, rom, romSize, customAddr, x, y, 0x0801EE18u);
}

/* 0x0801F580 (0/15/15 calls): gate chip via 0x080202D6 and push 0x80B icon DMA via 0x0801F58C */
u32 RomCustomGateAndPushChipIconDma(const u8 *ewram, u32 slAddr, u32 customAddr,
                                    u16 packedChip, u32 dstVramAddr,
                                    const u8 *rom, u32 romSize,
                                    u32 chipTableAddr, u32 blankIconAddr,
                                    const struct RomChipRecord44 *chipTable, u32 chipCount,
                                    u8 isBlueMoon,
                                    RomDmaPushFn dmaPushFn, void *ctx) {
    u16 gated = RomGbaCustomIconGate(ewram, slAddr, customAddr, packedChip, chipTable, chipCount, isBlueMoon);
    return RomCustomPushChipIconDma((u32)gated, dstVramAddr, rom, romSize, chipTableAddr, blankIconAddr, dmaPushFn, ctx);
}

/* 0x0801F5BC (0/8/8 calls): push 0x40B chip code tile DMA via 0x0801F5CC + DmaQueue_PushMode2 */
u32 RomCustomPushChipCodeDma(s32 code, u32 dstVramAddr,
                             u32 codeTableAddr, u32 darkTileAddr,
                             RomDmaPushFn dmaPushFn, void *ctx) {
    u32 src = RomCustomCodeTileAddr(code, codeTableAddr, darkTileAddr);
    if (dmaPushFn) {
        dmaPushFn(src, dstVramAddr, 0x40u, ctx);
    }
    return dstVramAddr + 0x40u;
}

/* 0x0801F728 (0/6/6 calls): push picked-slot chip icon DMA to 0x0600A340 + slotIdx*0x80 */
void RomCustomPushPickedSlotIconDma(const u8 *ewram, u32 slAddr, u32 customAddr,
                                    u16 packedChip, u32 slotIdx,
                                    const u8 *rom, u32 romSize,
                                    u32 chipTableAddr, u32 blankIconAddr,
                                    const struct RomChipRecord44 *chipTable, u32 chipCount,
                                    u8 isBlueMoon,
                                    RomDmaPushFn dmaPushFn, void *ctx) {
    RomCustomGateAndPushChipIconDma(ewram, slAddr, customAddr, packedChip,
                                    0x0600A340u + (slotIdx << 7),
                                    rom, romSize, chipTableAddr, blankIconAddr,
                                    chipTable, chipCount, isBlueMoon, dmaPushFn, ctx);
}

/* 0x0801F8BC: pure leaf — activate Soul Unison phase (2) if uniteSoul (+0x0D) != 0 and phase (+0x0C) != 2 */
u32 RomCustomTryActivateUnitePhase(u8 *ewram, u32 customAddr) {
    if (!ewram || !ew_ok(customAddr + 0x0Eu, 1u, 1u)) {
        return 1u;
    }
    if (ew_r8(ewram, customAddr + 0x0Du) != 0u && ew_r8(ewram, customAddr + 0x0Cu) != 2u) {
        ew_w8(ewram, customAddr + 0x0Cu, 2u);
        return 0u;
    }
    return 1u;
}

/* 0x0801FDFE (0/20/0 calls): push preview frame DMA batch (0x0801FDEC + DmaQueue_PushMode2) */
void RomCustomPushPreviewFrameDma(const u8 *ewram, u32 customAddr,
                                  u32 blankTileAddr, u32 frameGfxEmptyAddr, u32 frameGfxPickedAddr,
                                  u32 framePalAddr, u32 padTileAddr,
                                  RomDmaPushFn dmaPushFn, void *ctx) {
    u32 gfxSrc;
    if (!ewram || !dmaPushFn || !ew_ok(customAddr + 0x13u, 1u, 1u)) {
        return;
    }
    RomCustomPushDmaRepeat64(blankTileAddr, 0x06009380u, 8u, dmaPushFn, ctx);
    gfxSrc = (ew_r8(ewram, customAddr + 0x12u) == 0u) ? frameGfxEmptyAddr : frameGfxPickedAddr;
    dmaPushFn(gfxSrc, 0x06009580u, 0x0540u, ctx);
    dmaPushFn(framePalAddr, 0x03002B90u, 0x0020u, ctx);
    RomCustomPushDmaRepeat64(padTileAddr, 0x06009AC0u, 4u, dmaPushFn, ctx);
}

/* 0x08007ECA: pure EWRAM leaf — OR bits into [[sl+0x18]+0x11] */
void RomBattleStateSetFlags11(u8 *ewram, u32 slAddr, u8 mask) {
    u32 st;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return;
    }
    st = ew_r32(ewram, slAddr + 0x18u);
    if (ew_ok(st + 0x11u, 1u, 1u)) {
        ew_w8(ewram, st + 0x11u, (u8)(ew_r8(ewram, st + 0x11u) | mask));
    }
}

/* 0x08020340 (0/1/1 calls): restore custom state [+2] from [+0x18] and set battle state [+0x11] |= 1 */
void RomCustomExitRestoreState(u8 *ewram, u32 slAddr, u32 customAddr) {
    if (!ewram || !ew_ok(customAddr + 0x19u, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, customAddr + 2u, ew_r8(ewram, customAddr + 0x18u));
    RomBattleStateSetFlags11(ewram, slAddr, 1u);
}

/* --- cprep11 Part A3: 5 Custom Screen functions unblocked by EWRAM IWRAM tilemap routines --- */

/* 0x0801EEB8 (RS == BM): clear 7x2 ADD button tilemap rect in BG3 shadow buffer (pure EWRAM) */
void RomCustomClearAddButtonTilemap(u8 *ewram, u32 slAddr) {
    RomGbaIwramBgFillRect(ewram, slAddr, 0x0F, 4, 3u, 0u, 7, 2);
}

/* 0x0801EE6C (RS == BM, 0/3674/2955 calls): blink ADD button in BG3 shadow buffer (pure EWRAM/ROM) */
void RomCustomUpdateAddButtonBlink(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 slAddr, u32 flagsBaseAddr, u32 customAddr) {
    if (!ewram || !ew_ok(customAddr + 0x44u, 4u, 4u)) {
        return;
    }
    if (RomBattleCanShowAddButton(ewram, slAddr, flagsBaseAddr) == 0u) {
        return;
    }
    if ((ew_r32(ewram, customAddr + 0x40u) & 0x1Fu) >= 0x1Cu) {
        RomCustomClearAddButtonTilemap(ewram, slAddr);
    } else {
        RomGbaIwramBgCopyTilemap1(ewram, rom, romSize, slAddr, 0x0F, 4, 3u, 0x0801EE9Cu, 7, 2);
    }
}

/* 0x0801FAE0 (RS == BM): update hand tile palettes (0x0801FAF8) + copy 15x6 rect to BG3 shadow */
void RomCustomRefreshHandTilemap(u8 *ewram, u32 slAddr, u32 customAddr) {
    RomCustomUpdateHandTilePalettes(ewram, customAddr);
    RomGbaIwramBgCopyTilemap1(ewram, NULL, 0u, slAddr, 0, 0x0D, 3u, 0x020362F6u, 0x0F, 6);
}

/* 0x0801FB6E (RS == BM): update picked-slot border tiles & palette in 0x02036170, optionally copy to BG3 */
void RomCustomDrawPickedSlotFrame(u8 *ewram, u32 slAddr, u32 slotIdx, u32 isHighlighted, u32 skipCopy) {
    static const u16 s_borderPairs[8] = {
        0x0000u, 0x9000u,
        0x001Eu, 0x9001u,
        0x0006u, 0x9400u,
        0x0024u, 0x9401u
    }; /* dat_0801FBDC */
    static const u16 s_palBits[2] = { 0x9000u, 0xB000u }; /* dat_0801FBF4 */
    u32 tileAdd = 0x43u + (isHighlighted << 1);
    u32 base = 0x02036170u + ((slotIdx << 1) + 3u) * 0x1Eu + 0x16u;
    u16 pal;
    u32 i;

    if (!ewram || !ew_ok(base, 0x26u, 2u)) {
        return;
    }
    for (i = 0u; i < 8u; i += 2u) {
        ew_w16(ewram, base + (u32)s_borderPairs[i], (u16)(s_borderPairs[i + 1u] + tileAdd));
    }
    pal = s_palBits[isHighlighted & 1u];
    ew_w16(ewram, base + 0x02u, (u16)((ew_r16(ewram, base + 0x02u) & 0x03FFu) | pal));
    ew_w16(ewram, base + 0x04u, (u16)((ew_r16(ewram, base + 0x04u) & 0x03FFu) | pal));
    ew_w16(ewram, base + 0x20u, (u16)((ew_r16(ewram, base + 0x20u) & 0x03FFu) | pal));
    ew_w16(ewram, base + 0x22u, (u16)((ew_r16(ewram, base + 0x22u) & 0x03FFu) | pal));
    if (skipCopy == 0u) {
        RomGbaIwramBgCopyTilemap1(ewram, NULL, 0u, slAddr, 0, 3, 3u, 0x020361CAu, 0x0F, 0x0A);
    }
}

/* 0x0801F898 (RS == BM): refresh all selection UI (1F9E0, 1FF84, 1FF14, 1FAE0, 1FB6E, +0x1F = 1) */
void RomCustomRefreshAllSelectionUi(u8 *ewram, u32 slAddr, u32 customAddr,
                                    void (*recomputeFn)(void *ctx),
                                    void (*uniteCheckFn)(void *ctx),
                                    void (*buttonStateFn)(void *ctx),
                                    void *ctx) {
    u32 pickCount;
    if (!ewram || !ew_ok(customAddr + 0x20u, 1u, 1u)) {
        return;
    }
    if (recomputeFn) { recomputeFn(ctx); }
    if (uniteCheckFn) { uniteCheckFn(ctx); }
    if (buttonStateFn) { buttonStateFn(ctx); }
    RomCustomRefreshHandTilemap(ewram, slAddr, customAddr);
    pickCount = (u32)ew_r8(ewram, customAddr + 0x12u);
    RomCustomDrawPickedSlotFrame(ewram, slAddr, pickCount - 1u, 1u, 0u);
    ew_w8(ewram, customAddr + 0x1Fu, 1u);
}

/* --- cprep11 Part B1: quick deferred Custom Screen functions --- */

/* 0x0801E89C: wait for screen fade, then advance custom state */
void RomCustomWaitFadeStep(u8 *ewram, u32 customAddr, u32 fadeBusy) {
    if (!ewram || fadeBusy != 0u || !ew_ok(customAddr + 0x54u, 4u, 4u)) {
        return;
    }
    if (ew_r32(ewram, customAddr + 0x50u) == 0x10u) {
        ew_w8(ewram, customAddr + 1u, 0x18u);
        ew_w8(ewram, customAddr + 2u, 0u);
    } else {
        ew_w32(ewram, customAddr, 8u);
    }
}

/* 0x0801EA9A: clamp navi stat override value for stats 0x12, 0x0E, 0x0F (pure EWRAM leaf) */
u32 RomCustomClampNaviStatOverride(const u8 *ewram, u32 side, u32 statIdx, u32 defaultVal) {
    u32 cur;
    if (statIdx == 0x12u) {
        cur = RomGbaNaviStatGetU8(ewram, 0x0203BEC0u, side, statIdx);
        return ((s32)cur > 2) ? (cur - 1u) : cur;
    }
    if (statIdx == 0x0Eu) {
        cur = RomGbaNaviStatGetU8(ewram, 0x0203BEC0u, side, statIdx);
        if (cur == 0u) { return defaultVal; }
        return ((s32)cur > 0x0A) ? 3u : 6u;
    }
    if (statIdx == 0x0Fu) {
        cur = RomGbaNaviStatGetU8(ewram, 0x0203BEC0u, side, statIdx);
        if (cur == 0u) { return defaultVal; }
        return ((s32)cur > 6) ? 3u : 4u;
    }
    return defaultVal;
}

/* 0x0801EB06: count non-Dark chips of class 0..2 in 0x02037A42 into 0x02037BD8[class] */
void RomCustomCountFolderChipClasses(u8 *ewram, const struct RomChipRecord44 *chipTable, u32 chipCount) {
    u32 addr = 0x02037A42u;
    if (!ewram || !chipTable) {
        return;
    }
    while (ew_ok(addr, 2u, 2u)) {
        u16 entry = ew_r16(ewram, addr);
        if (entry == 0xFFFFu) {
            break;
        }
        if ((entry >> 9) != 0x1Bu) {
            const struct RomChipRecord44 *rec = RomGetChipRecord(chipTable, chipCount, (u16)(entry & 0x01FFu));
            if (rec && rec->chipClass <= 2u && ew_ok(0x02037BD8u + (u32)rec->chipClass, 1u, 1u)) {
                ew_w8(ewram, 0x02037BD8u + (u32)rec->chipClass,
                      (u8)(ew_r8(ewram, 0x02037BD8u + (u32)rec->chipClass) + 1u));
            }
        }
        addr += 2u;
    }
}

/* 0x0801F548: copy 0xFFFF-terminated chip list to 0x02033000, set [0x02033060+0x12]=len, call 0x0801F390 */
u32 RomCustomCheckPaFromList(u8 *ewram, u32 listAddr, u32 (*paCheckFn)(void *ctx), void *ctx,
                             u16 *outPaChipId, u8 *outStart, u8 *outLen) {
    u32 off = 0u;
    if (!ewram || !ew_ok(0x02033000u, 0xA0u, 2u)) {
        return 0u;
    }
    for (;;) {
        u16 v = ew_ok(listAddr + off, 2u, 2u) ? ew_r16(ewram, listAddr + off) : 0xFFFFu;
        ew_w16(ewram, 0x02033000u + off, v);
        off += 2u;
        if (v == 0xFFFFu || off >= 0x40u) {
            break;
        }
    }
    ew_w8(ewram, 0x02033060u + 0x12u, (u8)((off >> 1) - 1u));
    if (paCheckFn && paCheckFn(ctx) != 0u) {
        if (outPaChipId) { *outPaChipId = ew_r16(ewram, 0x02033060u + 0x3Eu); }
        if (outStart) { *outStart = ew_r8(ewram, 0x02033060u + 0x1Bu); }
        if (outLen) { *outLen = ew_r8(ewram, 0x02033060u + 0x1Cu); }
        return 1u;
    }
    return 0u;
}
