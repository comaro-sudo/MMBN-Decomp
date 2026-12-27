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
#include <string.h>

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

/* 0x080205B8 (RS == BM, cprep25 Part B): Select-button hide Custom Screen preview (pure leaf). */
void RomCustomHidePreview(u8 *ewram, u32 customAddr) {
    if (!ewram || !ew_ok(customAddr, 0x1Au, 2u)) {
        return;
    }
    ew_w8(ewram, customAddr + 0x18u, ew_r8(ewram, customAddr + 2u));
    ew_w8(ewram, customAddr + 1u, 0x0Cu);
    ew_w16(ewram, customAddr + 2u, 0u);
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

/* ============================================================================
 * cprep12 Part C1 & C2: Custom Screen functions
 *   C1: 0x0801EA1E (RomCustomApplyNaviCustomBuffs)
 *   C2: 0x0801F242, 0x0801F226, 0x0801F29A, 0x0801F674, 0x0801F1FE, 0x0801F210, 0x0801F034
 * ============================================================================ */

/* 0x0801EA1E (RS == BM): apply NaviCust chip-queue buffs (0xBB..0xC2) for `side` */
void RomCustomApplyNaviCustomBuffs(u8 *ewram, u32 slAddr, u32 side, u32 r5ActorAddr) {
    /* dat_0801EAF4 (8 pairs of statIdx, defaultVal) + dat_0801EB04 (0x0E, 0x0A) */
    static const u8 s_buffTable[8][2] = {
        { 0x0Au, 0x21u }, { 0x0Du, 0x10u }, { 0x0Du, 0x20u }, { 0x40u, 0x40u },
        { 0x0Fu, 0x06u }, { 0x1Bu, 0x04u }, { 0x12u, 0x01u }, { 0x0Fu, 0x06u }
    };
    u32 qBase = RomBattleChipQueueAddr(side);
    u32 chipPtr = qBase + 2u;
    u32 flagPtr = qBase + 0x44u;

    if (!ewram || !ew_ok(qBase, 0x60u, 2u)) {
        return;
    }
    for (;;) {
        u16 chipId;
        u8 flg;
        if (!ew_ok(chipPtr, 2u, 2u) || !ew_ok(flagPtr, 1u, 1u)) {
            break;
        }
        chipId = ew_r16(ewram, chipPtr);
        if (chipId == 0xFFFFu) {
            break;
        }
        flg = (u8)ew_r8(ewram, flagPtr);
        if ((flg & 4u) == 0u) {
            ew_w8(ewram, flagPtr, (u32)(flg | 4u));
            if ((s32)chipId >= 0xBB && (s32)chipId <= 0xC2) {
                u32 idx = (u32)(chipId - 0xBBu);
                u32 statIdx = s_buffTable[idx][0];
                if (statIdx == 0x40u) {
                    if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
                        u32 bState = ew_r32(ewram, slAddr + 0x18u);
                        if (ew_ok(bState, 0x4Cu, 4u)) {
                            u32 pSide = (u32)ew_r8(ewram, bState + 0x0Du);
                            u32 actorAddr = ew_r32(ewram, bState + 0x44u + ((side ^ pSide) << 2));
                            RomStatusApplyAilmentCode(ewram, actorAddr, r5ActorAddr, 0x21u);
                        }
                    }
                } else {
                    u32 val = RomCustomClampNaviStatOverride(ewram, side, statIdx, s_buffTable[idx][1]);
                    RomGbaNaviStatSetU8(ewram, 0x0203BEC0u, side, statIdx, (u8)val);
                    if (ew_r16(ewram, chipPtr) == 0xC2u) {
                        u32 val2 = RomCustomClampNaviStatOverride(ewram, side, 0x0Eu, 0x0Au);
                        RomGbaNaviStatSetU8(ewram, 0x0203BEC0u, side, 0x0Eu, (u8)val2);
                    }
                }
            }
        }
        flagPtr += 1u;
        chipPtr += 2u;
    }
}

/* 0x0801F242 (RS == BM): fold next slot (+2) into `slotAddr` if subKind==0xC and flags09&2 */
void RomCustomMergeSinglePlusChip(u8 *ewram, u32 slotAddr,
                                  const struct RomChipRecord44 *chipTable, u32 chipCount) {
    u32 next = slotAddr + 2u;
    u16 nextChip;
    u16 subKind;
    const struct RomChipRecord44 *rec;
    u32 src;
    u32 dst;

    if (!ewram || !chipTable || !ew_ok(slotAddr, 0x34u, 2u)) {
        return;
    }
    nextChip = ew_r16(ewram, next);
    if (nextChip == 0xFFFFu) {
        return;
    }
    subKind = ew_r16(ewram, next + 0x24u);
    if (subKind != 0x0Cu) {
        return;
    }
    rec = RomGetChipRecord(chipTable, chipCount, nextChip);
    if (!rec || (rec->flags09 & 2u) == 0u) {
        return;
    }
    ew_w16(ewram, slotAddr + 0x0Cu, (u16)(ew_r16(ewram, slotAddr + 0x0Cu) + ew_r16(ewram, next + 0x0Cu)));
    ew_w16(ewram, slotAddr + 0x18u, (u16)(ew_r16(ewram, slotAddr + 0x18u) + ew_r16(ewram, next + 0x18u)));

    dst = next;
    src = next + 2u;
    for (;;) {
        u16 movedChip;
        if (!ew_ok(src, 0x32u, 2u) || !ew_ok(dst, 0x32u, 2u)) {
            break;
        }
        ew_w16(ewram, dst + 0x0Cu, ew_r16(ewram, src + 0x0Cu));
        ew_w16(ewram, dst + 0x24u, ew_r16(ewram, src + 0x24u));
        ew_w16(ewram, dst + 0x30u, ew_r16(ewram, src + 0x30u));
        movedChip = ew_r16(ewram, src);
        ew_w16(ewram, dst, movedChip);
        src += 2u;
        dst += 2u;
        if (movedChip == 0xFFFFu) {
            break;
        }
    }
}

/* 0x0801F226 (RS == BM): scan 0x02033000 list, call 0x0801F242 for each slot with subKind==3 */
void RomCustomMergeAllPlusChips(u8 *ewram, const struct RomChipRecord44 *chipTable, u32 chipCount) {
    u32 addr = 0x02033000u;
    if (!ewram || !chipTable) {
        return;
    }
    while (ew_ok(addr, 0x26u, 2u)) {
        if (ew_r16(ewram, addr) == 0xFFFFu) {
            break;
        }
        if (ew_r16(ewram, addr + 0x24u) == 3u) {
            RomCustomMergeSinglePlusChip(ewram, addr, chipTable, chipCount);
        }
        addr += 2u;
    }
}

/* 0x0801F29A (RS == BM): compute Soul element bonus (+10 or +30) for queued chip slot */
u32 RomCustomSoulElementBonus(const u8 *ewram, u32 customAddr, u32 slotAddr,
                              const struct RomChipRecord44 *chipTable, u32 chipCount) {
    u32 bonus = 0u;
    u8 soul;
    u16 subKind;
    const struct RomChipRecord44 *rec;

    if (!ewram || !chipTable || !ew_ok(customAddr + 0x0Fu, 1u, 1u) || !ew_ok(slotAddr, 0x26u, 2u)) {
        return 0u;
    }
    soul = (u8)ew_r8(ewram, customAddr + 0x0Fu);
    subKind = ew_r16(ewram, slotAddr + 0x24u);
    if (soul == 8u) {
        if (subKind == 0x0Cu) { bonus = 0x0Au; }
    } else if (soul == 2u) {
        if (subKind == 0x0Cu || subKind == 8u) { bonus = 0x1Eu; }
    } else if (soul == 3u) {
        if (subKind == 0x0Au) { bonus = 0x0Au; }
    }
    if (bonus == 0u) {
        return 0u;
    }
    rec = RomGetChipRecord(chipTable, chipCount, ew_r16(ewram, slotAddr));
    if (!rec || (rec->flags09 & 2u) == 0u) {
        return 0u;
    }
    return bonus;
}

/* Helper wrappers over RomCustomSlotReadChip / RomCustomSlotConsume using GBA EWRAM pools */
static u16 cs_slot_read(const u8 *ewram, u32 customAddr, u8 slotOff, u8 *outFromDark) {
    return RomCustomSlotReadChip(ewram + (customAddr - EW_BASE), slotOff,
                                 (const u16 *)(const void *)(ewram + (0x0203BE80u - EW_BASE)),
                                 (const u16 *)(const void *)(ewram + (0x0203DB70u - EW_BASE)),
                                 (const u16 *)(const void *)(ewram + (0x02036440u - EW_BASE)),
                                 outFromDark);
}

static void cs_slot_consume(u8 *ewram, u32 customAddr, u8 slotOff) {
    u8 extraCnt = (u8)ew_r8(ewram, customAddr + 0x15u);
    RomCustomSlotConsume(ewram + (customAddr - EW_BASE), slotOff,
                         (u16 *)(void *)(ewram + (0x0203BE80u - EW_BASE)),
                         (u16 *)(void *)(ewram + (0x0203DB70u - EW_BASE)),
                         &extraCnt);
    ew_w8(ewram, customAddr + 0x15u, extraCnt);
}

/* 0x0801F674 (RS == BM): upload all 10 hand slot icons & codes via DMA queue */
void RomCustomUploadHandSlotIconsDma(const u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                                     u32 chipTableAddr, u32 blankIconAddr,
                                     u32 codeTableAddr, u32 darkTileAddr,
                                     u32 emptyHandTileAddr, u32 darkSoulIconBaseAddr,
                                     const struct RomChipRecord44 *chipTable, u32 chipCount,
                                     u8 isBlueMoon, RomDmaPushFn dmaPushFn, void *ctx) {
    const u32 customAddr = 0x02036440u;
    const u32 deckAddr = 0x0203BE80u;
    u32 dstVram = 0x06009BC0u;
    u32 r3;

    if (!ewram || !ew_ok(customAddr, 0x40u, 2u) || !ew_ok(deckAddr, 0x40u, 2u)) {
        return;
    }
    for (r3 = 0u; r3 < 0x14u; r3 += 2u) {
        u16 slotFlags = ew_r16(ewram, customAddr + 0x20u + r3);
        if ((slotFlags & 0x0800u) != 0u) {
            u32 idx = (u32)ew_r8(ewram, customAddr + 0x13u);
            if (dmaPushFn) {
                dmaPushFn(darkSoulIconBaseAddr + idx * 0x180u, dstVram, 0x180u, ctx);
            }
            return;
        }
        if ((slotFlags & 0x0200u) != 0u) {
            u16 chip = cs_slot_read(ewram, customAddr, (u8)(0x20u + r3), NULL);
            dstVram = RomCustomGateAndPushChipIconDma(ewram, slAddr, customAddr, 0x01FFu, dstVram,
                                                      rom, romSize, chipTableAddr, blankIconAddr,
                                                      chipTable, chipCount, isBlueMoon, dmaPushFn, ctx);
            dstVram = RomCustomPushChipCodeDma((s32)(chip >> 9), dstVram, codeTableAddr, darkTileAddr,
                                               dmaPushFn, ctx);
            continue;
        }
        if ((slotFlags & 0x0100u) != 0u) {
            u8 fromDark = 0u;
            u16 chip = cs_slot_read(ewram, customAddr, (u8)(0x20u + r3), &fromDark);
            if (fromDark != 0u && ew_r8(ewram, customAddr + 0x1Du) >= 0x46u) {
                dstVram = RomCustomPushChipIconDma((u32)(chip & 0x01FFu), dstVram, rom, romSize,
                                                   chipTableAddr, blankIconAddr, dmaPushFn, ctx);
            } else {
                dstVram = RomCustomGateAndPushChipIconDma(ewram, slAddr, customAddr, (u16)(chip & 0x01FFu), dstVram,
                                                          rom, romSize, chipTableAddr, blankIconAddr,
                                                          chipTable, chipCount, isBlueMoon, dmaPushFn, ctx);
            }
            chip = cs_slot_read(ewram, customAddr, (u8)(0x20u + r3), NULL);
            dstVram = RomCustomPushChipCodeDma((s32)(chip >> 9), dstVram, codeTableAddr, darkTileAddr,
                                               dmaPushFn, ctx);
            continue;
        }
        if (r3 >= 0x10u) {
            RomCustomPushDmaRepeat64(emptyHandTileAddr, dstVram, 3u, dmaPushFn, ctx);
            dstVram += 0xC0u;
        } else {
            dstVram = RomCustomGateAndPushChipIconDma(ewram, slAddr, customAddr, 0x01FFu, dstVram,
                                                      rom, romSize, chipTableAddr, blankIconAddr,
                                                      chipTable, chipCount, isBlueMoon, dmaPushFn, ctx);
            dstVram = RomCustomPushChipCodeDma(0x01FF, dstVram, codeTableAddr, darkTileAddr,
                                               dmaPushFn, ctx);
        }
    }
}

/* 0x0801F1FE (RS == BM): mark used dark-chip bit (1 << r7) >> 1 into [0x0203BF88] */
void RomCustomMarkDarkChipBit(u8 *ewram, u32 darkSlotIdx) {
    if (!ewram || !ew_ok(0x0203BF88u, 4u, 4u)) {
        return;
    }
    ew_w32(ewram, 0x0203BF88u, ew_r32(ewram, 0x0203BF88u) | ((1u << (darkSlotIdx & 0xFFu)) >> 1));
}

/* 0x0801F210 (RS == BM): consume reg-chip flag [bState+0x17] and mark [slotAddr+0x3C] = 1 */
void RomCustomConsumeRegFlagToSlot(u8 *ewram, u32 slAddr, u32 slotAddr) {
    u32 bState;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u) || !ew_ok(slotAddr + 0x3Cu, 2u, 2u)) {
        return;
    }
    bState = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(bState + 0x17u, 1u, 1u)) {
        return;
    }
    if (ew_r8(ewram, bState + 0x17u) != 0u) {
        ew_w8(ewram, bState + 0x17u, 0u);
        ew_w16(ewram, slotAddr + 0x3Cu, 1u);
    }
}

/* 0x0801F034 (RS == BM): commit picked chips from custom screen into battle chip queue
 * `0x02037A10` & `0x02037A4E`. Calls existing C for all helpers; `chipPowerFn` (0x08019348)
 * and `paCheckFn` (0x0801F390) are passed as callbacks only because they need ROM tables.
 * Returns 1 if tutorial step intercepted (r0=1), else 0 (and writes *outNextState = [r5+0xA]). */
u32 RomCustomCommitPickedChips(u8 *ewram, u32 slAddr, u32 customAddr,
                               const struct RomChipRecord44 *chipTable, u32 chipCount,
                               u8 isBlueMoon,
                               u32 (*chipPowerFn)(u16 chipId, u32 side, void *ctx),
                               u32 (*paCheckFn)(void *ctx),
                               void *ctx, u8 *outNextState) {
    u32 bState;
    u32 i;
    u32 r4;
    u32 r6;
    u32 r2;
    u8 pickCount;

    if (!ewram || !chipTable || !ew_ok(slAddr + 0x18u, 4u, 4u) || !ew_ok(customAddr, 0x70u, 4u)) {
        return 0u;
    }
    bState = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(bState, 0x20u, 1u) || !ew_ok(0x02033000u, 0x48u, 2u) || !ew_ok(0x02037A10u, 0x50u, 2u)) {
        return 0u;
    }

    /* Tutorial branch (_0801F2E2) when [bState+8]==1 and [r5+0x1D] in 0x40..0x43 */
    if (ew_r8(ewram, bState + 8u) == 1u) {
        u8 mode = (u8)ew_r8(ewram, customAddr + 0x1Du);
        if (mode >= 0x40u && mode <= 0x43u) {
            u32 tut = customAddr + 0x60u;
            u8 step = (u8)ew_r8(ewram, tut);
            if (mode == 0x40u) {
                if (step == 3u) {
                    ew_w8(ewram, tut + 1u, 0x20u);
                    ew_w8(ewram, tut + 4u, 8u);
                    ew_w8(ewram, tut + 5u, 0u);
                    ew_w8(ewram, customAddr + 0x17u, 0xFFu);
                    ew_w16(ewram, customAddr + 2u, 0x20u);
                    /* falls through to normal commit */
                } else {
                    u8 msg = (u8)(((step - 1u) << 1) + 0x1Au);
                    if (msg == 0x1Au && ew_r8(ewram, customAddr + 0x12u) != 0u) { msg = 0x1Eu; }
                    ew_w8(ewram, tut + 1u, msg);
                    ew_w8(ewram, tut + 4u, ew_r8(ewram, customAddr + 1u));
                    ew_w8(ewram, tut + 5u, ew_r8(ewram, customAddr + 2u));
                    ew_w16(ewram, customAddr + 2u, 0x20u);
                    return 1u;
                }
            } else if (mode == 0x41u) {
                if (step == 3u) {
                    ew_w8(ewram, tut + 1u, 0x1Cu);
                    ew_w8(ewram, tut + 4u, 8u);
                    ew_w8(ewram, tut + 5u, 0u);
                    ew_w8(ewram, customAddr + 0x17u, 0xFFu);
                    ew_w16(ewram, customAddr + 2u, 0x20u);
                } else {
                    u8 msg = (u8)(((step - 1u) << 1) + 0x16u);
                    if (msg == 0x16u && ew_r8(ewram, customAddr + 0x12u) == 2u &&
                        ew_r8(ewram, customAddr + 0x48u) == 0x22u &&
                        ew_r8(ewram, customAddr + 0x49u) == 0x20u) {
                        msg = 0x1Au;
                    }
                    ew_w8(ewram, tut + 1u, msg);
                    ew_w8(ewram, tut + 4u, ew_r8(ewram, customAddr + 1u));
                    ew_w8(ewram, tut + 5u, ew_r8(ewram, customAddr + 2u));
                    ew_w16(ewram, customAddr + 2u, 0x20u);
                    return 1u;
                }
            } else if (mode == 0x43u && step != 3u) {
                u8 msg = (u8)(((step - 1u) << 1) + 0x0Au);
                ew_w8(ewram, tut + 1u, msg);
                ew_w8(ewram, tut + 4u, ew_r8(ewram, customAddr + 1u));
                ew_w8(ewram, tut + 5u, ew_r8(ewram, customAddr + 2u));
                ew_w16(ewram, customAddr + 2u, 0x20u);
                return 1u;
            }
        }
    }

    ew_w8(ewram, customAddr + 0x0Au, 0x18u);
    memset(ewram + (0x02033000u - EW_BASE), 0, 0x48u);
    for (i = 0u; i < 6u; i++) {
        ew_w16(ewram, 0x02033000u + (i << 1), 0xFFFFu);
        ew_w16(ewram, 0x02037A10u + 0x32u + (i << 1), 0xFFFFu);
    }

    if (ew_r8(ewram, customAddr + 0x0Cu) == 2u) {
        u8 sacSlot = (u8)ew_r8(ewram, customAddr + 0x0Eu);
        cs_slot_consume(ewram, customAddr, sacSlot);
        if (ew_r8(ewram, customAddr + 0x0Eu) == 0x20u && ew_r8(ewram, bState + 0x17u) != 0u) {
            ew_w8(ewram, bState + 0x17u, 0u);
        }
    }

    r4 = 0x02033000u;
    pickCount = (u8)ew_r8(ewram, customAddr + 0x12u);
    for (i = 0u; i < (u32)pickCount; i++) {
        u8 slotIdx = (u8)ew_r8(ewram, customAddr + 0x48u + i);
        u16 packed = 0u;
        int skipGate = 0;

        if (slotIdx < 0x20u) {
            RomCustomMarkDarkChipBit(ewram, slotIdx);
            packed = (u16)((u32)slotIdx + 0x61u + 0xFFu);
        } else {
            u8 fromDark = 0u;
            if (slotIdx == 0x20u) {
                RomCustomConsumeRegFlagToSlot(ewram, slAddr, r4);
            }
            packed = cs_slot_read(ewram, customAddr, slotIdx, &fromDark);
            if (fromDark != 0u) {
                ew_w16(ewram, r4 + 0x3Cu, (u16)(ew_r16(ewram, r4 + 0x3Cu) + 2u));
                skipGate = 1;
            }
        }
        if (!skipGate) {
            u32 gatePassed = 0u;
            u16 gated = (u16)RomGbaPickGateCheckIcon(ewram, slAddr, packed, chipTable, chipCount,
                                                     isBlueMoon, &gatePassed);
            packed = RomCustomPickGate(packed, gatePassed, (gated != 0u) ? 1u : 0u);
            if (packed == 0x3784u) {
                ew_w16(ewram, r4 + 0x3Cu, 0u);
                continue;
            }
        }
        ew_w16(ewram, r4, packed);
        {
            u16 cid = (u16)(packed & 0x01FFu);
            u32 pSide = (u32)ew_r8(ewram, bState + 0x0Du);
            u32 pwr = chipPowerFn ? chipPowerFn(cid, pSide, ctx) : 0u;
            const struct RomChipRecord44 *rec = RomGetChipRecord(chipTable, chipCount, cid);
            ew_w16(ewram, r4 + 0x0Cu, (u16)pwr);
            ew_w16(ewram, r4 + 0x24u, rec ? (u16)rec->subKind : 0u);
        }
        if (slotIdx >= 0x20u) {
            cs_slot_consume(ewram, customAddr, slotIdx);
        }
        r4 += 2u;
    }

    /* Compact dark pool (0x0801EFE8) */
    {
        u8 darkCnt = (u8)ew_r8(ewram, customAddr + 0x15u);
        RomDarkPoolCompact((u16 *)(void *)(ewram + (customAddr + 0x54u - EW_BASE)), 6u, &darkCnt);
        ew_w8(ewram, customAddr + 0x15u, darkCnt);
    }

    /* Copy non-dark, non-subKind-0xF chips into [0x02037A10 + 0x32..] */
    r4 = 0x02033000u;
    r6 = 0x02037A10u;
    while (ew_ok(r4, 0x3Eu, 2u) && ew_ok(r6, 0x34u, 2u) &&
           (r4 - 0x02033000u) < 0x80u && ew_r16(ewram, r4) != 0xFFFFu) {
        if ((s16)ew_r16(ewram, r4 + 0x3Cu) < 2 && ew_r16(ewram, r4 + 0x24u) != 0x0Fu) {
            ew_w16(ewram, r6 + 0x32u, ew_r16(ewram, r4));
            r6 += 2u;
        }
        r4 += 2u;
    }

    /* Program Advance check (0x0801F390) */
    if (paCheckFn && paCheckFn(ctx) != 0u) {
        ew_w8(ewram, customAddr + 0x0Au, 0x10u);
    }

    /* Fold Atk+10 (0x95), Navi+20 (0x96), ColorPt/etc (0xCD) into preceding chip */
    r4 = 0x02033000u;
    {
        u32 foldSteps = 0u;
        while (foldSteps < 64u && ew_ok(r4, 0x3Eu, 2u) &&
               (r4 - 0x02033000u) < 0x80u && ew_r16(ewram, r4) != 0xFFFFu) {
            u16 cid = ew_r16(ewram, r4);
            foldSteps++;
            if ((cid == 0x95u || cid == 0x96u || cid == 0xCDu) && (r4 & 0x0Fu) != 0u) {
                u16 prevCid = ew_r16(ewram, r4 - 2u);
                const struct RomChipRecord44 *prevRec = RomGetChipRecord(chipTable, chipCount, prevCid);
                u8 needBit = (cid == 0x96u) ? 4u : 2u;
                if (prevRec && (prevRec->flags09 & needBit) != 0u) {
                    u32 dst = r4;
                    u32 src = r4 + 2u;
                    u32 shSteps = 0u;
                    ew_w16(ewram, r4 + 0x16u, (u16)(ew_r16(ewram, r4 + 0x0Cu) + ew_r16(ewram, r4 + 0x16u)));
                    ew_w16(ewram, r4 + 0x3Au, (u16)(ew_r16(ewram, r4 + 0x3Au) | (ew_r16(ewram, r4 + 0x3Cu) & 1u)));
                    while (shSteps < 64u && ew_ok(src, 0x3Eu, 2u) && ew_ok(dst, 0x3Eu, 2u)) {
                        u16 mv;
                        ew_w16(ewram, dst + 0x3Cu, ew_r16(ewram, src + 0x3Cu));
                        ew_w16(ewram, dst + 0x0Cu, ew_r16(ewram, src + 0x0Cu));
                        ew_w16(ewram, dst + 0x24u, ew_r16(ewram, src + 0x24u));
                        mv = ew_r16(ewram, src);
                        ew_w16(ewram, dst, mv);
                        src += 2u;
                        dst += 2u;
                        shSteps++;
                        if (mv == 0xFFFFu) { break; }
                    }
                    continue; /* re-check same r4 after shift */
                }
            }
            r4 += 2u;
        }
    }

    if (ew_r8(ewram, customAddr + 0x0Fu) == 0x0Cu) {
        RomCustomMergeAllPlusChips(ewram, chipTable, chipCount);
    }

    r2 = 0x02033000u;
    r6 = 0x02037A10u;
    r4 = 0x02037A4Eu;
    ew_w8(ewram, r6, (ew_r8(ewram, customAddr + 0x12u) != 0u) ? 0u : 0xFFu);
    {
        u8 bMode = (u8)(ew_r8(ewram, bState + 8u) - 1u);
        for (i = 0u; i < 6u; i++) {
            u32 bonus = RomCustomSoulElementBonus(ewram, customAddr, r2, chipTable, chipCount);
            ew_w16(ewram, r6 + 2u, ew_r16(ewram, r2));
            ew_w16(ewram, r6 + 0x0Eu, ew_r16(ewram, r2 + 0x0Cu));
            ew_w16(ewram, r6 + 0x1Au, ew_r16(ewram, r2 + 0x18u));
            ew_w16(ewram, r6 + 0x26u, (u16)bonus);
            ew_w8(ewram, r4, bMode);
            ew_w8(ewram, r4 + 6u, (u8)ew_r16(ewram, r2 + 0x3Cu));
            r6 += 2u;
            r4 += 1u;
            r2 += 2u;
        }
    }
    if (outNextState) {
        *outNextState = (u8)ew_r8(ewram, customAddr + 0x0Au);
    }
    return 0u;
}

/* ============================================================================
 * cprep12 Part C3, C4, C5 & D1 leaves:
 *   C3: 0x0805397C (IWRAM 0x0300677D / ROM 0x0821367C), 0x0801FC40, 0x0801FC00
 *   C4: 0x0801F73C, 0x0801F8D6
 *   C5: 0x08020350 (with 0x080205B8, 0x080205C6)
 *   D1: 0x0801599C, 0x080159A6
 * ============================================================================ */

/* 0x0805397C -> IWRAM 0x0300677D (Thumb, ROM 0x0821367C):
 * Renders 4bpp text glyphs from ROM `fontAddr` (64B/glyph) into EWRAM buffer `dstEwramAddr`
 * (ZERO VRAM writes!), then queues one DmaQueue_PushMode2(dstEwramAddr, vramDstAddr, bytes).
 * Supports plain glyphs (0x00..0xE3), 2-byte extended glyphs (0xE4 <ext>), 0xE5 (end + pad),
 * and 0xE8 (newline + pad). Returns glyph count (>= 0), or -1 if an unsupported control code
 * (>= 0xE6 other than 0xE8) is encountered so a hook can decline it cleanly. */
s32 RomGbaIwramHudRenderText(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                             u32 textAddr, u32 dstEwramAddr, u32 vramDstAddr,
                             u8 width, u8 height, u32 fontAddr, u8 colorIdx,
                             RomDmaPushFn dmaPushFn, void *ctx) {
    static const u32 s_colorAdd[4] = { 0x00000000u, 0x44444444u, 0x88888888u, 0xCCCCCCCCu };
    u32 totalTiles = (u32)(u8)(width * height);
    u32 col = 0u;
    u32 tileCount = 0u;
    u32 charCount = 0u;
    u32 curDst = dstEwramAddr;
    u32 colorAdd;
    u32 textState = 0u;
    int running = 1;

    if (!ewram || !rom || fontAddr < 0x08000000u) {
        return -1;
    }
    if (ew_ok(slAddr + 0x38u, 4u, 4u)) {
        textState = ew_r32(ewram, slAddr + 0x38u);
        if (ew_ok(textState, 0x34u, 4u)) {
            ew_w8(ewram, textState + 0u, width);
            ew_w8(ewram, textState + 1u, (u8)totalTiles);
            ew_w8(ewram, textState + 2u, colorIdx);
            ew_w32(ewram, textState + 0x2Cu, 0u);
            ew_w32(ewram, textState + 0x30u, 0u);
        }
    }
    colorAdd = s_colorAdd[(colorIdx >> 2) & 3u];

    while (running) {
        u8 b;
        u32 glyph;
        if (textAddr >= 0x08000000u && (textAddr - 0x08000000u) < romSize) {
            b = rom[textAddr - 0x08000000u];
        } else if (ew_ok(textAddr, 1u, 1u)) {
            b = (u8)ew_r8(ewram, textAddr);
        } else {
            return -1;
        }
        if (b == 0xE5u) {
            /* End of string: pad remaining tiles up to width*height with glyph 0 */
            while (tileCount < totalTiles) {
                u32 gOff = (fontAddr - 0x08000000u);
                u32 k;
                if (gOff + 64u > romSize || !ew_ok(curDst, 64u, 4u)) { return -1; }
                for (k = 0u; k < 64u; k += 4u) {
                    u32 w = ((u32)rom[gOff + k]) | ((u32)rom[gOff + k + 1u] << 8) |
                            ((u32)rom[gOff + k + 2u] << 16) | ((u32)rom[gOff + k + 3u] << 24);
                    ew_w32(ewram, curDst + k, w + colorAdd);
                }
                curDst += 64u;
                col += 1u;
                tileCount += 1u;
            }
            running = 0;
        } else if (b == 0xE8u) {
            /* Newline: pad remaining columns in row with glyph 0 */
            while (col < (u32)width) {
                u32 gOff = (fontAddr - 0x08000000u);
                u32 k;
                if (gOff + 64u > romSize || !ew_ok(curDst, 64u, 4u)) { return -1; }
                for (k = 0u; k < 64u; k += 4u) {
                    u32 w = ((u32)rom[gOff + k]) | ((u32)rom[gOff + k + 1u] << 8) |
                            ((u32)rom[gOff + k + 2u] << 16) | ((u32)rom[gOff + k + 3u] << 24);
                    ew_w32(ewram, curDst + k, w + colorAdd);
                }
                curDst += 64u;
                col += 1u;
                tileCount += 1u;
            }
            col = 0u;
            textAddr += 1u;
        } else if (b >= 0xE6u) {
            return -1;
        } else {
            if (b == 0xE4u) {
                u8 ext = 0u;
                if (textAddr + 1u >= 0x08000000u && (textAddr + 1u - 0x08000000u) < romSize) {
                    ext = rom[textAddr + 1u - 0x08000000u];
                } else if (ew_ok(textAddr + 1u, 1u, 1u)) {
                    ext = (u8)ew_r8(ewram, textAddr + 1u);
                } else {
                    return -1;
                }
                glyph = 0xE4u + (u32)ext;
                textAddr += 2u;
            } else {
                glyph = (u32)b;
                textAddr += 1u;
            }
            {
                u32 gOff = (fontAddr - 0x08000000u) + (glyph << 6);
                u32 k;
                if (gOff + 64u > romSize || !ew_ok(curDst, 64u, 4u)) { return -1; }
                for (k = 0u; k < 64u; k += 4u) {
                    u32 w = ((u32)rom[gOff + k]) | ((u32)rom[gOff + k + 1u] << 8) |
                            ((u32)rom[gOff + k + 2u] << 16) | ((u32)rom[gOff + k + 3u] << 24);
                    ew_w32(ewram, curDst + k, w + colorAdd);
                }
                curDst += 64u;
                col += 1u;
                tileCount += 1u;
                charCount += 1u;
            }
        }
    }

    if (dmaPushFn) {
        dmaPushFn(dstEwramAddr, vramDstAddr, curDst - dstEwramAddr, ctx);
    }
    return (s32)charCount;
}

/* 0x0801FC40 (RS == BM): render preview pane (chip name, art, code, element, power digits) */
void RomCustomDrawChipPreviewDma(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                                 u32 customAddr, u16 packedChip,
                                 const struct RomCustomPreviewAssets *a,
                                 const struct RomChipRecord44 *chipTable, u32 chipCount,
                                 u8 isBlueMoon,
                                 u32 (*chipPowerFn)(u16 chipId, u32 side, void *ctx),
                                 RomDmaPushFn dmaPushFn, void *ctx) {
    u32 gatePassed = 0u;
    u16 gated;
    u16 chipId;
    u32 power = 0u;
    const struct RomChipRecord44 *rec;
    u32 nameIdx = 0u;
    u32 nameBankAddr;
    u32 nameTextAddr = 0u;
    u32 dmgFlags;
    u32 digits = 0u;
    u32 bcdVal = 0u;

    if (!ewram || !rom || !a || !chipTable) {
        return;
    }
    gated = (u16)RomGbaPickGateCheckIcon(ewram, slAddr, packedChip, chipTable, chipCount, isBlueMoon, &gatePassed);
    packedChip = RomCustomPickGate(packedChip, gatePassed, (gated != 0u) ? 1u : 0u);
    if (packedChip == 0x3784u) {
        RomCustomUploadHandSlotIconsDma(ewram, rom, romSize, slAddr,
                                        a->chipTableAddr, a->blankIconAddr,
                                        a->codeTableAddr, a->darkTileAddr,
                                        a->emptyHandTileAddr, a->darkSoulIconBaseAddr,
                                        chipTable, chipCount, isBlueMoon, dmaPushFn, ctx);
    }
    nameBankAddr = RomCustomChipNameBank(packedChip, a->nameBank0Addr, a->nameBank1Addr, &nameIdx);
    if (nameBankAddr >= 0x08000000u) {
        u32 bankOff = nameBankAddr - 0x08000000u;
        if (bankOff + (nameIdx << 1) + 2u <= romSize) {
            u16 rel = (u16)((u16)rom[bankOff + (nameIdx << 1)] | ((u16)rom[bankOff + (nameIdx << 1) + 1u] << 8));
            nameTextAddr = nameBankAddr + (u32)rel;
        }
    }
    if (nameTextAddr != 0u) {
        RomGbaIwramHudRenderText(ewram, rom, romSize, slAddr, nameTextAddr,
                                 0x0203E590u, 0x06009380u, 8u, 1u, a->fontAddr, 8u, dmaPushFn, ctx);
    }
    chipId = (u16)(packedChip & 0x01FFu);
    if (chipPowerFn && ew_ok(slAddr + 0x18u, 4u, 4u)) {
        u32 bState = ew_r32(ewram, slAddr + 0x18u);
        u32 pSide = ew_ok(bState + 0x0Du, 1u, 1u) ? (u32)ew_r8(ewram, bState + 0x0Du) : 0u;
        power = chipPowerFn(chipId, pSide, ctx);
    }
    rec = RomGetChipRecord(chipTable, chipCount, chipId);
    if (rec && dmaPushFn) {
        /* Chip art + palette from ROM chip record (+0x24 art ptr, +0x28 pal ptr) */
        u32 recOff = (a->chipTableAddr >= 0x08000000u) ? (a->chipTableAddr - 0x08000000u + (u32)chipId * 0x2Cu) : 0xFFFFFFFFu;
        if (recOff + 0x2Cu <= romSize) {
            u32 artPtr = ((u32)rom[recOff + 0x24u]) | ((u32)rom[recOff + 0x25u] << 8) |
                         ((u32)rom[recOff + 0x26u] << 16) | ((u32)rom[recOff + 0x27u] << 24);
            u32 palPtr = ((u32)rom[recOff + 0x28u]) | ((u32)rom[recOff + 0x29u] << 8) |
                         ((u32)rom[recOff + 0x2Au] << 16) | ((u32)rom[recOff + 0x2Bu] << 24);
            if (artPtr != 0u) {
                dmaPushFn(artPtr, 0x06009580u, 0x540u, ctx);
                dmaPushFn(palPtr, 0x03002B90u, 0x20u, ctx);
            }
        }
        /* Chip code tile (0x40B to 0x06009AC0) */
        dmaPushFn(a->codeTableAddr + ((u32)(packedChip >> 9) * 0x40u), 0x06009AC0u, 0x40u, ctx);
        /* Element icon (0x80B to 0x06016E40) */
        {
            u32 elem = (rec->subKind < 0x0Du) ? (u32)rec->subKind : 0x0Cu;
            dmaPushFn(a->elemTableAddr + elem * 0x80u, 0x06016E40u, 0x80u, ctx);
        }
        dmgFlags = (u32)(rec->flags09 & 0x12u);
        if (dmgFlags != 0u) {
            if ((dmgFlags & 0x10u) != 0u) {
                bcdVal = 0xAAAu;
                digits = 3u;
            } else {
                bcdVal = RomBcdConvert((s32)power);
                digits = RomCountBcdDigits(bcdVal);
            }
        }
        if (digits < 3u) {
            RomCustomPushDmaRepeat64(a->blankDigitAddr, 0x06009B00u, 3u - digits, dmaPushFn, ctx);
        }
        if (digits > 0u) {
            u32 dst = 0x06009B80u;
            u32 d;
            for (d = 0u; d < digits; d++) {
                u32 nib = bcdVal & 0x0Fu;
                bcdVal >>= 4;
                dmaPushFn(a->digitTableAddr + nib * 0x40u, dst, 0x40u, ctx);
                dst -= 0x40u;
            }
        }
    }
    (void)customAddr;
}

/* 0x0801FC00 (RS == BM): dispatch preview draw by [custom+2] (4=hand/add, 8=frame, else=OK) */
void RomCustomDrawSelectedPreview(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                                  u32 customAddr, const struct RomCustomPreviewAssets *a,
                                  const struct RomChipRecord44 *chipTable, u32 chipCount,
                                  u8 isBlueMoon,
                                  u32 (*chipPowerFn)(u16 chipId, u32 side, void *ctx),
                                  RomDmaPushFn dmaPushFn, void *ctx) {
    u8 phase;
    if (!ewram || !a || !ew_ok(customAddr, 0x20u, 1u)) {
        return;
    }
    phase = (u8)ew_r8(ewram, customAddr + 2u);
    if (phase == 4u) {
        if (ew_r8(ewram, customAddr + 0x14u) != 0u) {
            RomCustomPushPreviewAddDma(ewram, customAddr, a->blankTileAddr, a->addGfxEmptyAddr,
                                       a->addPalAddr, a->padTileAddr, a->digitTableAddr,
                                       dmaPushFn, ctx);
        } else {
            u8 col = (u8)ew_r8(ewram, customAddr + 0x0Au);
            u8 row = (u8)ew_r8(ewram, customAddr + 0x0Bu);
            u8 slotOff = (u8)(((row * 5u + col) << 1) + 0x20u);
            u16 chip = cs_slot_read(ewram, customAddr, slotOff, NULL);
            RomCustomDrawChipPreviewDma(ewram, rom, romSize, slAddr, customAddr, chip, a,
                                        chipTable, chipCount, isBlueMoon, chipPowerFn, dmaPushFn, ctx);
        }
    } else if (phase == 8u) {
        RomCustomPushPreviewFrameDma(ewram, customAddr, a->blankTileAddr, a->frameGfxEmptyAddr,
                                     a->frameGfxPickedAddr, a->framePalAddr, a->padTileAddr, dmaPushFn, ctx);
    } else {
        RomCustomPushPreviewOkDma(a->blankTileAddr, a->okGfxAddr, a->okPalAddr, a->padTileAddr, dmaPushFn, ctx);
    }
}

/* 0x0801F73C (RS/BM, C4): pick currently highlighted hand chip (returns 0=picked, 1=rejected, 2=tutorial) */
u32 RomCustomPickCurrentChip(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 customAddr,
                             u32 chipTableAddr, u32 blankIconAddr,
                             const struct RomChipRecord44 *chipTable, u32 chipCount, u8 isBlueMoon,
                             void (*recomputeFn)(void *ctx),
                             void (*uniteCheckFn)(void *ctx),
                             void (*buttonStateFn)(void *ctx),
                             RomDmaPushFn dmaPushFn, void *ctx) {
    u8 mode;
    u32 bState = 0u;
    u8 col, row, idx, slotOff;
    u16 chip, slotFlags;
    u32 gatePassed = 0u;
    u16 gated;

    if (!ewram || !ew_ok(customAddr, 0x68u, 2u) || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return 1u;
    }
    bState = ew_r32(ewram, slAddr + 0x18u);
    mode = (u8)ew_r8(ewram, customAddr + 0x1Du);

    if (mode == 0x43u && ew_ok(bState + 8u, 1u, 1u) && ew_r8(ewram, bState + 8u) == 1u) {
        u8 step = (u8)ew_r8(ewram, customAddr + 0x60u);
        if (step == 2u) {
            ew_w8(ewram, customAddr + 0x61u, 0x0Cu);
            ew_w8(ewram, customAddr + 0x64u, ew_r8(ewram, customAddr + 1u));
            ew_w8(ewram, customAddr + 0x65u, ew_r8(ewram, customAddr + 2u));
            ew_w16(ewram, customAddr + 2u, 0x20u);
            return 2u;
        }
        if (step == 1u) {
            u8 c0 = (u8)ew_r8(ewram, customAddr + 0x0Au);
            u8 r0 = (u8)ew_r8(ewram, customAddr + 0x0Bu);
            u8 sOff = (u8)(((r0 * 5u + c0) << 1) + 0x20u);
            u8 deckOff = (u8)ew_r8(ewram, customAddr + sOff);
            u8 cidLo = (u8)(ew_r16(ewram, 0x0203BE80u + deckOff) & 0xFFu);
            u8 expectCid = isBlueMoon ? 0x16u : 0x5Bu;
            if (cidLo != expectCid) {
                ew_w8(ewram, customAddr + 0x61u, 8u);
                ew_w8(ewram, customAddr + 0x64u, ew_r8(ewram, customAddr + 1u));
                ew_w8(ewram, customAddr + 0x65u, ew_r8(ewram, customAddr + 2u));
                ew_w16(ewram, customAddr + 2u, 0x20u);
                return 2u;
            }
        }
    }

    if (ew_r8(ewram, customAddr + 0x12u) >= 5u) {
        return 1u;
    }
    col = (u8)ew_r8(ewram, customAddr + 0x0Au);
    row = (u8)ew_r8(ewram, customAddr + 0x0Bu);
    idx = (u8)(row * 5u + col);
    slotOff = (u8)((idx << 1) + 0x20u);
    chip = cs_slot_read(ewram, customAddr, slotOff, NULL);
    gated = (u16)RomGbaPickGateCheckIcon(ewram, slAddr, chip, chipTable, chipCount, isBlueMoon, &gatePassed);
    if (RomCustomPickGate(chip, gatePassed, (gated != 0u) ? 1u : 0u) == 0x3784u) {
        return 1u;
    }
    slotFlags = ew_r16(ewram, customAddr + slotOff);
    if ((slotFlags & 0x0400u) != 0u || (slotFlags & 0x0200u) != 0u) {
        return 1u;
    }
    ew_w16(ewram, customAddr + slotOff, (u16)(slotFlags | 0x0200u));
    {
        u8 newCnt = (u8)(ew_r8(ewram, customAddr + 0x12u) + 1u);
        ew_w8(ewram, customAddr + 0x12u, newCnt);
        ew_w8(ewram, customAddr + 0x47u + newCnt, slotOff);
        RomCustomPushPickedSlotIconDma(ewram, slAddr, customAddr, chip, (u32)(newCnt - 1u),
                                       rom, romSize, chipTableAddr, blankIconAddr,
                                       chipTable, chipCount, isBlueMoon, dmaPushFn, ctx);
    }
    RomCustomGateAndPushChipIconDma(ewram, slAddr, customAddr, 0x01FFu,
                                    0x06009BC0u + (u32)idx * 0xC0u,
                                    rom, romSize, chipTableAddr, blankIconAddr,
                                    chipTable, chipCount, isBlueMoon, dmaPushFn, ctx);
    RomCustomRefreshAllSelectionUi(ewram, slAddr, customAddr, recomputeFn, uniteCheckFn, buttonStateFn, ctx);

    if (mode >= 0x40u && mode <= 0x43u && ew_ok(bState + 8u, 1u, 1u) && ew_r8(ewram, bState + 8u) == 1u) {
        u8 step = (u8)ew_r8(ewram, customAddr + 0x60u);
        u8 msg = 0u;
        int showTut = 0;
        if (mode == 0x40u) {
            msg = (step == 1u) ? ((idx == 0u || idx == 2u) ? 0x10u : 0x14u) : 0x12u;
            showTut = 1;
        } else if (mode == 0x41u) {
            if (step == 1u) {
                if (idx == 0u) {
                    if (ew_r8(ewram, customAddr + 0x12u) == 1u) { msg = 0x0Au; showTut = 1; }
                } else if (idx == 1u) {
                    msg = 0x0Cu; showTut = 1;
                } else {
                    msg = 0x0Eu; showTut = 1;
                }
            } else {
                msg = 0x10u; showTut = 1;
            }
        } else if (mode == 0x43u && step == 1u) {
            ew_w8(ewram, customAddr + 0x60u, 2u);
        }
        if (showTut) {
            ew_w8(ewram, customAddr + 0x61u, msg);
            ew_w8(ewram, customAddr + 0x64u, ew_r8(ewram, customAddr + 1u));
            ew_w8(ewram, customAddr + 0x65u, ew_r8(ewram, customAddr + 2u));
            ew_w16(ewram, customAddr + 2u, 0x20u);
            return 2u;
        }
    }
    return 0u;
}

/* 0x0801F8D6 (RS/BM, C4): unpick last picked chip (returns 0=unpicked, 1=empty or tutorial) */
u32 RomCustomUnpickLastChip(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 customAddr,
                            u32 chipTableAddr, u32 blankIconAddr,
                            const struct RomChipRecord44 *chipTable, u32 chipCount, u8 isBlueMoon,
                            void (*recomputeFn)(void *ctx),
                            void (*uniteCheckFn)(void *ctx),
                            void (*buttonStateFn)(void *ctx),
                            RomDmaPushFn dmaPushFn, void *ctx) {
    u32 bState;
    u8 pickCnt, slotOff;
    if (!ewram || !ew_ok(customAddr, 0x68u, 2u) || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return 1u;
    }
    bState = ew_r32(ewram, slAddr + 0x18u);
    if (ew_ok(bState + 8u, 1u, 1u) && ew_r8(ewram, bState + 8u) == 1u) {
        u8 mode = (u8)ew_r8(ewram, customAddr + 0x1Du);
        if (mode >= 0x40u && mode <= 0x43u) {
            u8 step = (u8)ew_r8(ewram, customAddr + 0x60u);
            u8 msg = 0u;
            int blockTut = 0;
            if (mode == 0x40u && step != 1u) {
                msg = (u8)(((step - 2u) << 1) + 0x16u); blockTut = 1;
            } else if (mode == 0x41u && step != 1u) {
                msg = (u8)(((step - 2u) << 1) + 0x12u); blockTut = 1;
            } else if (mode == 0x43u && step != 1u) {
                u8 lastOff = (u8)ew_r8(ewram, customAddr + 0x47u + ew_r8(ewram, customAddr + 0x12u));
                if (step == 2u) {
                    u16 ch = cs_slot_read(ewram, customAddr, lastOff, NULL);
                    if ((u8)(ch & 0xFFu) == (isBlueMoon ? 0x16u : 0x5Bu)) {
                        msg = 0x0Eu; blockTut = 1;
                    }
                } else if (lastOff < 0x20u) {
                    msg = 0x10u; blockTut = 1;
                }
            }
            if (blockTut) {
                ew_w8(ewram, customAddr + 0x61u, msg);
                ew_w8(ewram, customAddr + 0x64u, ew_r8(ewram, customAddr + 1u));
                ew_w8(ewram, customAddr + 0x65u, ew_r8(ewram, customAddr + 2u));
                ew_w16(ewram, customAddr + 2u, 0x20u);
                return 1u;
            }
        }
    }

    pickCnt = (u8)ew_r8(ewram, customAddr + 0x12u);
    if (pickCnt == 0u) {
        return 1u;
    }
    slotOff = (u8)ew_r8(ewram, customAddr + 0x47u + pickCnt);
    if (slotOff < 0x20u) {
        u8 sacSlot = (u8)ew_r8(ewram, customAddr + 0x0Eu);
        u16 chip;
        ew_w8(ewram, customAddr + 0x0Cu, 1u);
        ew_w8(ewram, customAddr + 0x47u + pickCnt, sacSlot);
        chip = cs_slot_read(ewram, customAddr, sacSlot, NULL);
        RomCustomPushPickedSlotIconDma(ewram, slAddr, customAddr, chip, (u32)(pickCnt - 1u),
                                       rom, romSize, chipTableAddr, blankIconAddr,
                                       chipTable, chipCount, isBlueMoon, dmaPushFn, ctx);
    } else {
        u8 fromDark = 0u;
        u32 vramDst = 0x06009BC0u + (u32)(slotOff - 0x20u) * 0x60u;
        u16 chip = cs_slot_read(ewram, customAddr, slotOff, &fromDark);
        ew_w16(ewram, customAddr + slotOff, (u16)(ew_r16(ewram, customAddr + slotOff) ^ 0x0200u));
        if (fromDark == 0u) {
            RomCustomGateAndPushChipIconDma(ewram, slAddr, customAddr, chip, vramDst,
                                            rom, romSize, chipTableAddr, blankIconAddr,
                                            chipTable, chipCount, isBlueMoon, dmaPushFn, ctx);
        } else {
            RomCustomPushChipIconDma((u32)(chip & 0x01FFu), vramDst, rom, romSize,
                                     chipTableAddr, blankIconAddr, dmaPushFn, ctx);
        }
        pickCnt -= 1u;
        ew_w8(ewram, customAddr + 0x12u, pickCnt);
        RomCustomPushPickedSlotIconDma(ewram, slAddr, customAddr, 0x01FFu, (u32)pickCnt,
                                       rom, romSize, chipTableAddr, blankIconAddr,
                                       chipTable, chipCount, isBlueMoon, dmaPushFn, ctx);
    }
    if (recomputeFn) { recomputeFn(ctx); }
    if (uniteCheckFn) { uniteCheckFn(ctx); }
    if (buttonStateFn) { buttonStateFn(ctx); }
    RomCustomRefreshHandTilemap(ewram, slAddr, customAddr);
    pickCnt = (u8)ew_r8(ewram, customAddr + 0x12u);
    if (pickCnt != 5u) {
        RomCustomDrawPickedSlotFrame(ewram, slAddr, pickCnt, 0u, 0u);
    }
    return 0u;
}

/* 0x080205B8 (RS == BM, C5 helper): save [r5+2] to [r5+0x18], set [r5+1]=0xC, [r5+2..3]=0 */
void RomCustomOpenSubmenuState(u8 *ewram, u32 customAddr) {
    if (!ewram || !ew_ok(customAddr, 0x1Au, 2u)) { return; }
    ew_w8(ewram, customAddr + 0x18u, ew_r8(ewram, customAddr + 2u));
    ew_w8(ewram, customAddr + 1u, 0x0Cu);
    ew_w16(ewram, customAddr + 2u, 0u);
}

/* 0x08020350 (RS/BM, C5, ~3,600 calls/battle): Custom Screen input loop.
 * Uses callbacks ONLY for PlaySoundEffect (0x08000560), OpenCustomDialogue (0x0804E3B4),
 * addShuffleFn (0x0802019E), and preview/recompute/DMA helpers. */
void RomCustomHandleInput(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 customAddr,
                          u16 keysNew, u16 keysRepeat,
                          u32 chipTableAddr, u32 blankIconAddr,
                          u32 descBank0Addr, u32 descBank1Addr, u32 fleeDialogueAddr,
                          const struct RomChipRecord44 *chipTable, u32 chipCount, u8 isBlueMoon,
                          const struct RomCustomInputCallbacks *cb) {
    static const u8 s_sfxPick[3] = { 0x7Eu, 0x69u, 0x7Fu };
    static const u8 s_upDown0[] = { 0x0u, 0xFu };
    static const u8 s_upDown1[] = { 0x1u, 0x0u, 0xFu };
    static const u8 s_upDown2[] = { 0x2u, 0x1u, 0x0u, 0xFu };
    static const u8 s_upDown3[] = { 0x3u, 0x2u, 0x1u, 0x0u, 0xFu };
    static const u8 s_upDown4[] = { 0x4u, 0x3u, 0x2u, 0x1u, 0x0u, 0xFu };
    static const u8 s_upDown5[] = { 0x5u, 0x8u, 0xFu };
    static const u8 s_upDown6[] = { 0x6u, 0x5u, 0x8u, 0xFu };
    static const u8 s_upDown7[] = { 0x7u, 0x6u, 0x8u, 0x5u, 0xFu };
    static const u8 s_upDown8[] = { 0x8u, 0x7u, 0x6u, 0x5u, 0xFu };
    static const u8 s_upDown9[] = { 0x9u, 0x8u, 0x7u, 0x6u, 0x5u, 0xFu };
    static const u8 *const s_upDown[10] = {
        s_upDown0, s_upDown1, s_upDown2, s_upDown3, s_upDown4,
        s_upDown5, s_upDown6, s_upDown7, s_upDown8, s_upDown9
    };
    static const u8 s_r0[] = { 0x1u, 0x2u, 0x3u, 0x4u, 0x8u, 0xFu };
    static const u8 s_r1[] = { 0x2u, 0x3u, 0x4u, 0x8u, 0xFu };
    static const u8 s_r2[] = { 0x3u, 0x4u, 0x8u, 0xFu };
    static const u8 s_r3[] = { 0x4u, 0xFu };
    static const u8 s_r4[] = { 0xFu };
    static const u8 s_r5[] = { 0x6u, 0x7u, 0x8u, 0x9u, 0xFu };
    static const u8 s_r6[] = { 0x7u, 0x8u, 0x9u, 0xFu };
    static const u8 s_r7[] = { 0x8u, 0x9u, 0xFu };
    static const u8 s_r8[] = { 0x9u, 0xFu };
    static const u8 s_r9[] = { 0xFu };
    static const u8 *const s_right[10] = { s_r0, s_r1, s_r2, s_r3, s_r4, s_r5, s_r6, s_r7, s_r8, s_r9 };
    static const u8 s_l0[] = { 0xFu };
    static const u8 s_l1[] = { 0x0u, 0xFu };
    static const u8 s_l2[] = { 0x1u, 0x0u, 0xFu };
    static const u8 s_l3[] = { 0x2u, 0x1u, 0x0u, 0xFu };
    static const u8 s_l4[] = { 0x3u, 0x2u, 0x1u, 0x0u, 0xFu };
    static const u8 s_l5[] = { 0xFu };
    static const u8 s_l6[] = { 0x5u, 0xFu };
    static const u8 s_l7[] = { 0x6u, 0x5u, 0xFu };
    static const u8 s_l8[] = { 0x7u, 0x6u, 0x5u, 0x2u, 0x1u, 0x0u, 0xFu };
    static const u8 s_l9[] = { 0x8u, 0x7u, 0x6u, 0x5u, 0x3u, 0x2u, 0x1u, 0x0u, 0xFu };
    static const u8 *const s_left[10] = { s_l0, s_l1, s_l2, s_l3, s_l4, s_l5, s_l6, s_l7, s_l8, s_l9 };
    u16 origCursor;

    if (!ewram || !ew_ok(customAddr, 0x68u, 2u)) {
        return;
    }
    origCursor = ew_r16(ewram, customAddr + 0x0Au);

    if ((keysNew & 1u) != 0u) { /* A button */
        if (ew_r8(ewram, customAddr + 0x14u) == 0u) {
            u32 r = RomCustomPickCurrentChip(ewram, rom, romSize, slAddr, customAddr,
                                             chipTableAddr, blankIconAddr, chipTable, chipCount, isBlueMoon,
                                             cb ? cb->recomputeFn : NULL,
                                             cb ? cb->uniteCheckFn : NULL,
                                             cb ? cb->buttonStateFn : NULL,
                                             cb ? cb->dmaPushFn : NULL, cb ? cb->ctx : NULL);
            if (r == 2u) { r = 0u; }
            if (cb && cb->playSfxFn) { cb->playSfxFn(s_sfxPick[r < 3u ? r : 1u], cb->ctx); }
        } else {
            u8 addRem = (u8)ew_r8(ewram, customAddr + 0x1Au);
            if (addRem != 0u) {
                ew_w8(ewram, customAddr + 0x1Au, (u8)(addRem - 1u));
                ew_w16(ewram, customAddr + 2u, 0x14u);
                if (cb && cb->addShuffleFn) { cb->addShuffleFn(cb->ctx); }
            } else if (cb && cb->playSfxFn) {
                cb->playSfxFn(0x69u, cb->ctx);
            }
        }
        return;
    }
    if ((keysNew & 2u) != 0u) { /* B button */
        u32 r = RomCustomUnpickLastChip(ewram, rom, romSize, slAddr, customAddr,
                                        chipTableAddr, blankIconAddr, chipTable, chipCount, isBlueMoon,
                                        cb ? cb->recomputeFn : NULL,
                                        cb ? cb->uniteCheckFn : NULL,
                                        cb ? cb->buttonStateFn : NULL,
                                        cb ? cb->dmaPushFn : NULL, cb ? cb->ctx : NULL);
        u32 idx = 2u - r;
        if (cb && cb->playSfxFn) { cb->playSfxFn(s_sfxPick[idx < 3u ? idx : 1u], cb->ctx); }
        return;
    }
    if ((keysNew & 0x100u) != 0u) { /* R button: chip description dialogue */
        if (ew_r8(ewram, customAddr + 0x14u) == 0u) {
            u32 descIdx = 0u;
            u8 slotOff = (u8)(0x20u + (((u32)ew_r8(ewram, customAddr + 0x0Bu) * 5u + (u32)ew_r8(ewram, customAddr + 0x0Au)) << 1));
            u16 rawChip = cs_slot_read(ewram, customAddr, slotOff, NULL);
            u32 gatePassed = 0u;
            u32 fbValid = (RomGbaPickGateCheckIcon(ewram, slAddr, rawChip, chipTable, chipCount, isBlueMoon, &gatePassed) != 0u) ? 1u : 0u;
            u32 descBank = RomCustomGetCursorDescBank(ewram + (customAddr - EW_BASE),
                                                      (const u16 *)(const void *)(ewram + (0x0203BE80u - EW_BASE)),
                                                      (const u16 *)(const void *)(ewram + (0x0203DB70u - EW_BASE)),
                                                      (const u16 *)(const void *)(ewram + (0x02036440u - EW_BASE)),
                                                      gatePassed, fbValid,
                                                      descBank0Addr, descBank1Addr, &descIdx);
            if (cb && cb->openDialogueFn) { cb->openDialogueFn(descBank, descIdx, cb->ctx); }
            ew_w8(ewram, customAddr + 2u, 0x18u);
            if (cb && cb->playSfxFn) { cb->playSfxFn(0x66u, cb->ctx); }
        }
        return;
    }
    if ((keysNew & 0x200u) != 0u) { /* L button: flee (0x080205C6) */
        u8 mode = (u8)ew_r8(ewram, customAddr + 0x1Du);
        if (mode >= 0x40u && mode <= 0x43u) {
            static const u8 s_fleeTut[4] = { 0x0Eu, 0x08u, 0x0Au, 0x06u };
            ew_w8(ewram, customAddr + 0x61u, s_fleeTut[mode - 0x40u]);
            ew_w8(ewram, customAddr + 0x64u, ew_r8(ewram, customAddr + 1u));
            ew_w8(ewram, customAddr + 0x65u, ew_r8(ewram, customAddr + 2u));
            ew_w16(ewram, customAddr + 2u, 0x20u);
        } else {
            u8 bModeId = 0u;
            u32 mFlags;
            if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
                u32 bSt = ew_r32(ewram, slAddr + 0x18u);
                if (ew_ok(bSt + 8u, 1u, 1u)) { bModeId = (u8)ew_r8(ewram, bSt + 8u); }
            }
            mFlags = (u32)RomBattleGetModeFlags(bModeId);
            ew_w8(ewram, customAddr + 0x18u, ew_r8(ewram, customAddr + 2u));
            ew_w8(ewram, customAddr + 2u, 0x1Cu);
            if ((mFlags & 0x20u) != 0u) {
                ew_w8(ewram, customAddr + 3u, 0u);
                if (cb && cb->openDialogueFn) { cb->openDialogueFn(fleeDialogueAddr, 3u, cb->ctx); }
            } else {
                ew_w8(ewram, customAddr + 3u, 1u);
                if (cb && cb->openDialogueFn) { cb->openDialogueFn(fleeDialogueAddr, 0u, cb->ctx); }
            }
        }
        return;
    }
    if ((keysNew & 8u) != 0u) { /* START: move to OK button */
        ew_w8(ewram, customAddr + 0x0Bu, 0u);
        ew_w8(ewram, customAddr + 2u, 8u);
        goto check_moved;
    }
    if ((keysNew & 4u) != 0u) { /* SELECT: submenu */
        RomCustomOpenSubmenuState(ewram, customAddr);
        return;
    }

    /* D-pad repeat navigation */
    if ((keysRepeat & 0xC0u) != 0u) {
        u32 rowDir = ((keysRepeat & 0x40u) != 0u) ? 0u : 1u;
        u32 col = (u32)ew_r8(ewram, customAddr + 0x0Au);
        u32 next = RomCustomScanActiveSlot(ewram + (customAddr - EW_BASE), s_upDown[(rowDir * 5u + col) % 10u]);
        if (next == 0xFFFFFFFFu) { return; }
        ew_w16(ewram, customAddr + 0x0Au, (u16)next);
    } else if ((keysRepeat & 0x10u) != 0u) {
        if (ew_r8(ewram, customAddr + 0x14u) != 0u) {
            ew_w8(ewram, customAddr + 0x0Bu, 0u);
            ew_w8(ewram, customAddr + 2u, 8u);
            goto check_moved;
        }
        {
            u32 idx = (u32)ew_r8(ewram, customAddr + 0x0Bu) * 5u + (u32)ew_r8(ewram, customAddr + 0x0Au);
            u32 next = RomCustomScanActiveSlot(ewram + (customAddr - EW_BASE), s_right[idx % 10u]);
            if (next == 0xFFFFFFFFu) {
                ew_w8(ewram, customAddr + 0x0Bu, 0u);
                ew_w8(ewram, customAddr + 2u, 8u);
                goto check_moved;
            }
            ew_w16(ewram, customAddr + 0x0Au, (u16)next);
        }
    } else if ((keysRepeat & 0x20u) != 0u) {
        u32 idx = (ew_r8(ewram, customAddr + 0x14u) != 0u)
                  ? 8u
                  : ((u32)ew_r8(ewram, customAddr + 0x0Bu) * 5u + (u32)ew_r8(ewram, customAddr + 0x0Au));
        u32 next = RomCustomScanActiveSlot(ewram + (customAddr - EW_BASE), s_left[idx % 10u]);
        if (next == 0xFFFFFFFFu) {
            ew_w8(ewram, customAddr + 0x0Bu, 0u);
            ew_w8(ewram, customAddr + 2u, 8u);
            goto check_moved;
        }
        ew_w16(ewram, customAddr + 0x0Au, (u16)next);
    } else {
        return;
    }

    {
        u32 idx = (u32)ew_r8(ewram, customAddr + 0x0Bu) * 5u + (u32)ew_r8(ewram, customAddr + 0x0Au);
        u8 hi = (u8)ew_r8(ewram, customAddr + (idx << 1) + 0x21u);
        ew_w8(ewram, customAddr + 0x14u, ((hi & 8u) != 0u) ? 1u : 0u);
    }

check_moved:
    if (ew_r8(ewram, customAddr + 2u) != 4u || ew_r16(ewram, customAddr + 0x0Au) != origCursor) {
        if (cb && cb->playSfxFn) { cb->playSfxFn(0x7Du, cb->ctx); }
        if (cb && cb->drawPreviewFn) { cb->drawPreviewFn(cb->ctx); }
    }
}

/* 0x0801599C (RS == BM, D1 leaf): [0x020363F0 + 0x48] |= mask */
void RomBattleHudSetFlags(u8 *ewram, u32 mask) {
    if (ewram && ew_ok(0x020363F0u + 0x48u, 4u, 4u)) {
        ew_w32(ewram, 0x020363F0u + 0x48u, ew_r32(ewram, 0x020363F0u + 0x48u) | mask);
    }
}

/* 0x080159A6 (RS == BM, D1 leaf): [0x020363F0 + 0x48] &= ~mask */
void RomBattleHudClearFlags(u8 *ewram, u32 mask) {
    if (ewram && ew_ok(0x020363F0u + 0x48u, 4u, 4u)) {
        ew_w32(ewram, 0x020363F0u + 0x48u, ew_r32(ewram, 0x020363F0u + 0x48u) & ~mask);
    }
}

/* ============================================================================
 * cprep18 Part A: Custom Screen slot-8/9 owners & hand-size init (RS == BM)
 *   0x0801DC90..0x0801DCB4  RomCustomInitHandSize
 *   0x0801DD18..0x0801DD46  RomCustomInitSearchSoulShuffle
 *   0x0801DE90              RomCustomCheckDarkChips
 *   0x0801DF38              RomCustomSpawnDarkChips
 *   0x0801DFBC              RomCustomSpawnJunkSoulChips (+ 0x0801E040, 0x0801E064)
 * All EWRAM-only (zero VRAM, OAM, or I/O writes; zero new cross-file C deps).
 * ============================================================================ */

static u32 cs18_test_flag(const u8 *ewram, u32 flagsBaseAddr, u32 flag) {
    u32 byteOff = flag >> 3;
    u8 mask = (u8)(0x80u >> (flag & 7u));
    if (!ewram || !ew_ok(flagsBaseAddr + byteOff, 1u, 1u)) { return 0u; }
    return (ew_r8(ewram, flagsBaseAddr + byteOff) & mask) != 0u ? 1u : 0u;
}

static u32 cs18_rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    u32 o;
    if (!rom || addr < 0x08000000u) { return 0u; }
    o = addr - 0x08000000u;
    if (o + 4u > romSize) { return 0u; }
    return ((u32)rom[o]) | ((u32)rom[o + 1u] << 8) |
           ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
}

static u8 cs18_rom_r8(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < 0x08000000u || (addr - 0x08000000u) >= romSize) { return 0u; }
    return rom[addr - 0x08000000u];
}

/* 0x0801DC90..0x0801DCB4 (RS == BM): hand-size decision block from CustomScreen_Init.
 * NumberSoul (form 8) -> 10; tutorial modes 0x40..0x43 -> 5; else battle NaviStat 0x12 (no cap). */
u8 RomCustomInitHandSize(u8 *ewram, u32 slAddr, u32 customAddr) {
    u8 form, mode, handSize;
    if (!ewram || !ew_ok(customAddr, 0x20u, 2u)) { return 0u; }
    form = (u8)ew_r8(ewram, customAddr + 0x0Fu);
    if (form == 8u) {
        handSize = 10u;
    } else {
        mode = (u8)ew_r8(ewram, customAddr + 0x1Du);
        if (mode >= 0x40u && mode <= 0x43u) {
            handSize = 5u;
        } else {
            u32 bState, player;
            u8 side = 0u;
            if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
                bState = ew_r32(ewram, slAddr + 0x18u);
                if (ew_ok(bState + 0x44u, 4u, 4u)) {
                    player = ew_r32(ewram, bState + 0x44u);
                    if (ew_ok(player + 0x16u, 1u, 1u)) {
                        side = (u8)ew_r8(ewram, player + 0x16u);
                    }
                }
            }
            handSize = ew_ok(0x0203BEC0u + ((u32)side * 0x40u) + 0x12u, 1u, 1u)
                       ? (u8)ew_r8(ewram, 0x0203BEC0u + ((u32)side * 0x40u) + 0x12u)
                       : 0u;
        }
    }
    ew_w8(ewram, customAddr + 0x11u, handSize);
    return handSize;
}

/* 0x0801DD18..0x0801DD46 (RS == BM): SearchSoul SHUFFLE setup on slots 8 & 9 (+0x31/+0x33). */
u32 RomCustomInitSearchSoulShuffle(u8 *ewram, u32 customAddr) {
    if (!ewram || !ew_ok(customAddr, 0x34u, 2u)) { return 0u; }
    if (ew_r8(ewram, customAddr + 0x0Fu) != 4u) { return 0u; }
    ew_w8(ewram, customAddr + 0x31u, 9u);
    ew_w8(ewram, customAddr + 0x33u, 9u);
    ew_w8(ewram, customAddr + 0x1Au, 3u);
    ew_w8(ewram, customAddr + 0x13u, 0u);
    RomCustomTilemapFillRect(ewram, 7u, 0x10u, 0x910Eu, 4u, 3u, 0u);
    return 1u;
}

/* 0x0801DF38 (RS == BM): CustomScreen_SpawnDarkChips (writes DarkChips into slots 8 & 9). */
void RomCustomSpawnDarkChips(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 slAddr, u32 customAddr,
                             u32 tableIdx, u32 modeR4,
                             RomCustomRngFn rngNextFn, void *ctx) {
    u32 c0, c1, darkCount;
    if (!ewram || !ew_ok(customAddr, 0x34u, 2u)) { return; }
    if (modeR4 == 3u) {
        c0 = 0xBCu;
        c1 = 0xBCu;
        darkCount = 0u;
    } else {
        u32 bState, player, tblAddr, tries;
        u16 curHp = 0u, maxHp = 0u;
        if (!rom || !rngNextFn) { return; }
        if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
            bState = ew_r32(ewram, slAddr + 0x18u);
            if (ew_ok(bState + 0x44u, 4u, 4u)) {
                player = ew_r32(ewram, bState + 0x44u);
                if (ew_ok(player + 0x24u, 4u, 2u)) {
                    curHp = ew_r16(ewram, player + 0x24u);
                    maxHp = ew_r16(ewram, player + 0x26u);
                }
            }
        }
        if ((s32)((u32)curHp << 1) <= (s32)(u32)maxHp) {
            tableIdx += 1u;
        }
        tblAddr = cs18_rom_r32(rom, romSize, 0x0801DF9Cu + (tableIdx << 2));
        if (tblAddr < 0x08000000u) { return; }
        c1 = cs18_rom_r8(rom, romSize, tblAddr + (rngNextFn(ctx) & 0x3Fu));
        c0 = c1;
        for (tries = 0u; tries < 256u; tries++) {
            c0 = cs18_rom_r8(rom, romSize, tblAddr + (rngNextFn(ctx) & 0x3Fu));
            if (c0 != c1) { break; }
        }
        darkCount = ew_ok(0x0203F6D0u, 1u, 1u) ? (u32)ew_r8(ewram, 0x0203F6D0u) : 0u;
        if (darkCount >= 10u) { return; }
    }
    ew_w16(ewram, customAddr + 6u, (u16)(c1 | 0x3600u));
    ew_w16(ewram, customAddr + 8u, (u16)(c0 | 0x3600u));
    if (darkCount == 9u) {
        ew_w16(ewram, customAddr + 0x30u, 0x2106u);
    } else {
        ew_w32(ewram, customAddr + 0x30u, 0x21082106u);
    }
}

/* 0x0801DE90 (RS == BM): CustomScreen_CheckDarkChips.
 * Clamps [customAddr+0x11] to 8 ONLY when [customAddr+0x0F] == 8 (NumberSoul). */
u32 RomCustomCheckDarkChips(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 slAddr, u32 flagsBaseAddr, u32 customAddr,
                            RomCustomRngFn rngNextFn, void *ctx) {
    u32 r4, bState = 0u;
    u8 mode, emo;
    if (!ewram || !ew_ok(customAddr, 0x34u, 2u)) { return 0u; }
    if (!cs18_test_flag(ewram, flagsBaseAddr, 0x0074u)) { return 0u; }
    if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
        bState = ew_r32(ewram, slAddr + 0x18u);
    }
    r4 = 2u;
    mode = (u8)ew_r8(ewram, customAddr + 0x1Du);
    if (mode < 0x46u) {
        r4 = 0u;
        if ((RomBattleGetModeFlags(mode) & 8u) != 0u) {
            u8 enemies[4] = { 0u, 0u, 0u, 0u };
            u32 cnt = 0u, i;
            if (bState != 0u && ew_ok(bState + 0x48u, 16u, 4u)) {
                for (i = 0u; i < 4u; i++) {
                    u32 act = ew_r32(ewram, bState + 0x48u + (i << 2));
                    if (act != 0u && ew_ok(act + 0x0Fu, 1u, 1u)) {
                        enemies[cnt++] = (u8)ew_r8(ewram, act + 0x0Fu);
                    }
                }
            }
            if (enemies[0] < 0xF0u) {
                if (enemies[0] >= 0xE0u && enemies[0] <= 0xE3u) { return 0u; }
                if (enemies[0] >= 0xB4u && enemies[0] <= 0xB6u) {
                    if (!cs18_test_flag(ewram, flagsBaseAddr, 0x0416u)) { return 0u; }
                    r4 = 3u;
                }
            }
        }
    }
    emo = (u8)ew_r8(ewram, customAddr + 0x10u);
    if (emo != 5u) {
        if (r4 == 2u) { return 0u; }
        if (r4 == 1u) {
            u32 clockVal;
            if (emo == 2u || emo == 4u) { return 0u; }
            clockVal = (bState != 0u && ew_ok(bState + 0x40u, 4u, 4u))
                       ? ew_r32(ewram, bState + 0x40u) : 0u;
            if ((s32)clockVal < 0x528) { return 0u; }
        } else if (emo != 1u) {
            u8 turn;
            if (r4 == 0u) { return 0u; }
            turn = (bState != 0u && ew_ok(bState + 8u, 1u, 1u))
                   ? (u8)ew_r8(ewram, bState + 8u) : 0u;
            if ((s32)(u32)turn < 3) { return 0u; }
            if (ew_r8(ewram, customAddr + 0x0Fu) == 8u) {
                ew_w8(ewram, customAddr + 0x11u, 8u);
            }
        }
    }
    RomCustomSpawnDarkChips(ewram, rom, romSize, slAddr, customAddr,
                            r4 << 1, r4, rngNextFn, ctx);
    return 1u;
}

static u32 cs18_junk_pick_class(const u8 counts[3], u32 weightRow,
                                RomCustomRngFn rngNextFn, void *ctx) {
    static const u8 s_weights[2][8] = {
        { 0u, 0u, 0u, 0u, 1u, 1u, 1u, 2u }, /* dat_0801E0A4 (HP > 50%) */
        { 0u, 0u, 0u, 1u, 1u, 1u, 2u, 2u }  /* dat_0801E0AC (HP <= 50%) */
    };
    u32 cls = s_weights[weightRow & 1u][rngNextFn(ctx) & 7u];
    u32 tries;
    for (tries = 0u; tries < 4u; tries++) {
        if (counts[cls] != 0u) { return cls; }
        cls = (cls == 0u) ? 2u : (cls - 1u);
    }
    return cls;
}

static u16 cs18_junk_find_slot(const u8 *ewram, u32 poolAddr, u32 exclOff, u32 wantCls,
                               const struct RomChipRecord44 *chipTable, u32 chipCount) {
    u32 off;
    for (off = 0u; off < 0x100u; off += 2u) {
        u16 entry;
        u16 cid;
        if (off == exclOff) { continue; }
        if (!ew_ok(poolAddr + off, 2u, 2u)) { break; }
        entry = ew_r16(ewram, poolAddr + off);
        if (entry == 0u) { continue; }
        cid = (u16)(entry & 0x01FFu);
        if (cid < chipCount && chipTable[cid].chipClass == wantCls) {
            return (u16)(0x1100u | (off & 0xFFu));
        }
    }
    return 0x1100u;
}

/* 0x0801DFBC (RS == BM): CustomScreen_SpawnJunkSoulChips (+ 0x0801E040 & 0x0801E064). */
void RomCustomSpawnJunkSoulChips(u8 *ewram, u32 slAddr, u32 customAddr,
                                 const struct RomChipRecord44 *chipTable, u32 chipCount,
                                 RomShuffleU16Fn shuffleFn,
                                 RomCustomRngFn rngNextFn, void *ctx) {
    u8 counts[3] = { 0u, 0u, 0u };
    u32 poolAddr = 0x0203DB70u;
    u32 n, i, weightRow = 0u, cls;
    u16 curHp = 0u, maxHp = 0u, slot8;

    if (!ewram || !chipTable || !rngNextFn || !ew_ok(customAddr, 0x34u, 2u)) { return; }
    if (!ew_ok(0x020364A8u, 1u, 1u)) { return; }
    n = ew_r8(ewram, 0x020364A8u);
    if (n == 0u) { return; }

    if (shuffleFn) {
        shuffleFn(poolAddr, n, 0x40u, ctx);
    }
    for (i = 0u; i < n; i++) {
        u16 entry, cid;
        if (!ew_ok(poolAddr + (i << 1), 2u, 2u)) { break; }
        entry = ew_r16(ewram, poolAddr + (i << 1));
        cid = (u16)(entry & 0x01FFu);
        if (cid < chipCount && chipTable[cid].chipClass < 3u) {
            counts[chipTable[cid].chipClass]++;
        }
    }
    if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
        u32 bState = ew_r32(ewram, slAddr + 0x18u);
        if (ew_ok(bState + 0x44u, 4u, 4u)) {
            u32 player = ew_r32(ewram, bState + 0x44u);
            if (ew_ok(player + 0x24u, 4u, 2u)) {
                curHp = ew_r16(ewram, player + 0x24u);
                maxHp = ew_r16(ewram, player + 0x26u);
            }
        }
    }
    if ((s32)((u32)curHp << 1) <= (s32)(u32)maxHp) { weightRow = 1u; }

    cls = cs18_junk_pick_class(counts, weightRow, rngNextFn, ctx);
    if (counts[cls] > 0u) { counts[cls]--; }
    slot8 = cs18_junk_find_slot(ewram, poolAddr, 0xFFFFFFFFu, cls, chipTable, chipCount);
    ew_w16(ewram, customAddr + 0x30u, slot8);

    if (n != 1u) {
        u16 slot9;
        cls = cs18_junk_pick_class(counts, weightRow, rngNextFn, ctx);
        slot9 = cs18_junk_find_slot(ewram, poolAddr, (u32)(slot8 & 0xFFu), cls, chipTable, chipCount);
        ew_w16(ewram, customAddr + 0x32u, slot9);
    }
}
