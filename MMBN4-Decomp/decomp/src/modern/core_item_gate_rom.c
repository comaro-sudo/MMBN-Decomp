/*
 * core_item_gate_rom.c -- ROM-traced chip/item anti-cheat gates, folder
 *                         unpack, pack counts, and inventory add/get (cprep71).
 *
 * 10 functions (plus 0x0801913E ChipPackAdd discovered after 0x08019130's
 * overlapping literal pool halfword 0xB51001FF):
 *   0x080063C8 (RS == BM)       -> RomGbaChipGate           (key 0x64 RS / 0x47 BM)
 *   0x08006380 (RS == BM)       -> RomGbaWriteItemKey       (key 0x2C RS / 0x71 BM)
 *   0x08006394 (RS == BM)       -> RomGbaItemGate           (key 0x2C RS / 0x71 BM)
 *   0x080063E8 (RS == BM)       -> RomGbaChipCodeGateCb
 *   0x08019130 (RS == BM)       -> RomGbaUnpackFolderEntry  (leaf)
 *   0x0801913E (RS == BM)       -> RomGbaChipPackAddCb      (actual ChipPackAdd body)
 *   0x08019214 (RS == BM)       -> RomGbaChipPackCountCb
 *   0x0801922C (RS == BM)       -> RomGbaChipPackCountByIdCb
 *   0x0802D42C (BM 0x0802D430)  -> RomGbaInventoryAddItemCb
 *   0x0802D4A8 (BM 0x0802D4AC)  -> RomGbaInventoryGetItemCb
 *   0x0802D570 (BM 0x0802D574)  -> RomGbaInventoryRecalcMemory
 */

#include "modern_api.h"

#define IG_EWRAM_BASE 0x02000000u
#define IG_EWRAM_SIZE 0x00040000u
#define IG_ROM_BASE   0x08000000u

static int ig_ew_ok(u32 addr, u32 n) {
    if (addr < IG_EWRAM_BASE) return 0;
    {
        u32 off = addr - IG_EWRAM_BASE;
        return (off <= IG_EWRAM_SIZE && n <= IG_EWRAM_SIZE - off);
    }
}

static u8 ig_rd8(const u8 *ewram, u32 addr) {
    if (!ewram || !ig_ew_ok(addr, 1u)) return 0u;
    return ewram[addr - IG_EWRAM_BASE];
}

static u32 ig_rd32(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !ig_ew_ok(addr, 4u)) return 0u;
    o = addr - IG_EWRAM_BASE;
    return (u32)ewram[o] | ((u32)ewram[o + 1u] << 8) |
           ((u32)ewram[o + 2u] << 16) | ((u32)ewram[o + 3u] << 24);
}

static void ig_wr8(u8 *ewram, u32 addr, u8 v) {
    if (!ewram || !ig_ew_ok(addr, 1u)) return;
    ewram[addr - IG_EWRAM_BASE] = v;
}

static u8 ig_rom_or_ew_rd8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (addr >= IG_ROM_BASE && rom) {
        u32 off = addr - IG_ROM_BASE;
        if (off < romSize) return rom[off];
        return 0u;
    }
    return ig_rd8(ewram, addr);
}

/* 0x080063C8 (RS == BM): BN4_CHIP_GATE
 * key = isBlueMoon ? 0x47 : 0x64.
 * Sets *outMatch = 1 (Z=1) and returns chipId on match; else *outMatch = 0 (Z=0) and returns 1. */
u32 RomGbaChipGate(const u8 *ewram, u32 slAddr, u32 chipId, u8 isBlueMoon, u32 *outMatch) {
    u32 shadow = ig_rd32(ewram, slAddr + 0x84u);
    u8 key = isBlueMoon ? 0x47u : 0x64u;
    u8 lhs = (u8)(ig_rd8(ewram, 0x02000670u + chipId) ^ key);
    u8 rhs = ig_rd8(ewram, shadow + chipId);
    if (lhs == rhs) {
        if (outMatch) *outMatch = 1u;
        return chipId;
    }
    if (outMatch) *outMatch = 0u;
    return 1u;
}

/* 0x08006380 (RS == BM): WriteItemAntiCheatKey
 * key = isBlueMoon ? 0x71 : 0x2C. */
void RomGbaWriteItemKey(u8 *ewram, u32 slAddr, u32 itemId, u8 isBlueMoon) {
    u32 shadow = ig_rd32(ewram, slAddr + 0x80u);
    u8 key = isBlueMoon ? 0x71u : 0x2Cu;
    u8 v = (u8)(ig_rd8(ewram, 0x02000240u + itemId) ^ key);
    ig_wr8(ewram, shadow + itemId, v);
}

/* 0x08006394 (RS == BM): ItemGate
 * key = isBlueMoon ? 0x71 : 0x2C.
 * Sets *outMatch = 1 (Z=1) and returns itemId on match; else *outMatch = 0 (Z=0) and returns 1. */
u32 RomGbaItemGate(const u8 *ewram, u32 slAddr, u32 itemId, u8 isBlueMoon, u32 *outMatch) {
    u32 shadow = ig_rd32(ewram, slAddr + 0x80u);
    u8 key = isBlueMoon ? 0x71u : 0x2Cu;
    u8 lhs = (u8)(ig_rd8(ewram, 0x02000240u + itemId) ^ key);
    u8 rhs = ig_rd8(ewram, shadow + itemId);
    if (lhs == rhs) {
        if (outMatch) *outMatch = 1u;
        return itemId;
    }
    if (outMatch) *outMatch = 0u;
    return 1u;
}

/* 0x080063E8 (RS == BM): ChipCodeGate
 * Returns 0 (Z=1) on pass, 1 (Z=0) on fail. */
u32 RomGbaChipCodeGateCb(const u8 *ewram, const u8 *rom, u32 romSize,
                         u32 chipId, u32 code,
                         const struct RomGbaChipCodeGateCalls *calls,
                         void *ctx) {
    u32 recAddr;
    u32 slotAddr;
    u32 i;
    int found = 0;

    if (!calls || !calls->chipGate || calls->chipGate(ctx, chipId) == 0u) {
        return 1u;
    }
    if (code == 0xFFu) {
        return 0u;
    }
    if (!calls->getChip || !calls->chipPackSlotPtr) {
        return 1u;
    }
    recAddr = calls->getChip(ctx, chipId);
    for (i = 0u; i < 4u; i++) {
        if ((u32)ig_rom_or_ew_rd8(ewram, rom, romSize, recAddr + i) == code) {
            found = 1;
            break;
        }
    }
    if (!found) {
        return 1u;
    }
    slotAddr = calls->chipPackSlotPtr(ctx, chipId, code);
    if (ig_rd8(ewram, slotAddr) == 0u) {
        return 1u;
    }
    return 0u;
}

/* 0x08019130 (RS == BM): leaf, unpacks packed folder entry.
 * Asm: lsrs r1, r0, #9; ldr r2, =0xB51001FF; ands r0, r2; pop {pc}.
 * Returns r0 (chipId & 0xB51001FF) and sets *outCode = packed >> 9. */
u32 RomGbaUnpackFolderEntry(u32 packed, u32 *outCode) {
    if (outCode) *outCode = packed >> 9;
    return packed & 0xB51001FFu;
}

/* 0x0801913E (RS == BM): ChipPackAdd (immediately follows 0x0801913C's
 * overlapping halfword 0xB510 = push {r4, lr}).
 * Calls WriteChipKey, SetEventFlag(0x16C0 + chipId), 0x080192BC, 0x080191AA, 0x080431CC.
 * Returns r0 = 0/1/2 (cap result; 0 if qty == 0). */
u32 RomGbaChipPackAdd71Cb(u32 chipId, u32 code, u32 qty,
                          const struct RomGbaChipPackAdd71Calls *calls,
                          void *ctx) {
    u32 r3Out = 0u;
    u32 slotAddr;
    u32 res;

    if (calls && calls->writeChipKey) {
        calls->writeChipKey(ctx, chipId);
    }
    if (qty == 0u) {
        return 0u;
    }
    if (calls && calls->setEventFlag) {
        calls->setEventFlag(ctx, 0x16C0u + chipId);
    }
    slotAddr = (calls && calls->chipPackSlotPtr)
        ? calls->chipPackSlotPtr(ctx, chipId, code, &r3Out) : 0u;
    res = (calls && calls->chipPackAddCap99)
        ? calls->chipPackAddCap99(ctx, slotAddr, qty) : 0u;
    if (calls && calls->updateChipHistory) {
        calls->updateChipHistory(ctx, slotAddr, r3Out);
    }
    return res;
}

/* 0x08019214 (RS == BM): ChipPackCount */
u32 RomGbaChipPackCountCb(const u8 *ewram, u32 chipId, u32 code,
                          const struct RomGbaChipPackCountCalls *calls,
                          void *ctx) {
    u32 slotAddr;
    if (!calls || !calls->chipCodeGate || calls->chipCodeGate(ctx, chipId, code) != 0u) {
        return 0u;
    }
    if (!calls->chipPackSlotPtr) {
        return 0u;
    }
    slotAddr = calls->chipPackSlotPtr(ctx, chipId, code);
    return (u32)ig_rd8(ewram, slotAddr);
}

/* 0x0801922C (RS == BM): ChipPackCountById */
u32 RomGbaChipPackCountByIdCb(const u8 *ewram, u32 slAddr, u32 chipId,
                              u32 (*chipGate)(void *ctx, u32 chipId),
                              void *ctx) {
    u32 base;
    if (!chipGate || chipGate(ctx, chipId) == 0u) {
        return 0u;
    }
    base = ig_rd32(ewram, slAddr + 0x50u) + chipId * 0x0Cu;
    return (u32)ig_rd8(ewram, base + 0u) + (u32)ig_rd8(ewram, base + 1u) +
           (u32)ig_rd8(ewram, base + 2u) + (u32)ig_rd8(ewram, base + 3u);
}

/* 0x0802D42C (BM 0x0802D430): InventoryAddItem
 * Returns 0 (added), 1 (already at cap), 2 (clamped to cap). */
u32 RomGbaInventoryAddItemCb(u8 *ewram, u32 slAddr, u32 itemId, u32 count,
                             const struct RomGbaInventoryAddCalls *calls,
                             void *ctx) {
    u32 inv;
    u32 cap;
    u32 cur;
    u32 res;

    if (calls && calls->writeItemKey) {
        calls->writeItemKey(ctx, itemId);
    }
    inv = ig_rd32(ewram, slAddr + 0x54u);
    cap = 0xFFu;
    if ((s32)itemId >= 0xB0 && (s32)itemId <= 0xB5) {
        cap = (u32)ig_rd8(ewram, inv + 0xA5u);
    } else if ((s32)itemId >= 0xC0) {
        cap = 9u;
    }

    cur = (u32)ig_rd8(ewram, inv + itemId);
    res = 1u;
    if (cur != cap) {
        res = 0u;
        cur += count;
        if ((s32)cur > (s32)cap) {
            res = 2u;
            cur = cap;
        }
    }
    ig_wr8(ewram, inv + itemId, (u8)(cur & 0xFFu));

    if (calls && calls->recalcHp) {
        calls->recalcHp(ctx);
    }
    if (calls && calls->recalcMemory) {
        calls->recalcMemory(ctx);
    }
    return res;
}

/* 0x0802D4A8 (BM 0x0802D4AC): InventoryGetItem */
u32 RomGbaInventoryGetItemCb(const u8 *ewram, u32 slAddr, u32 itemId,
                             u32 (*itemGate)(void *ctx, u32 itemId),
                             void *ctx) {
    u32 inv;
    if (!itemGate || itemGate(ctx, itemId) == 0u) {
        return 0u;
    }
    inv = ig_rd32(ewram, slAddr + 0x54u);
    return (u32)ig_rd8(ewram, inv + itemId);
}

/* 0x0802D570 (BM 0x0802D574): InventoryRecalcMemory (leaf)
 * Computes [inv+0xA2] + 2*[inv+0xA3] + 3*[inv+0xA4], stores to [gs+0x18]. */
u32 RomGbaInventoryRecalcMemory(u8 *ewram, u32 slAddr) {
    u32 inv = ig_rd32(ewram, slAddr + 0x54u);
    u32 gs = ig_rd32(ewram, slAddr + 0x40u);
    u32 a2 = (u32)ig_rd8(ewram, inv + 0xA2u);
    u32 a3 = (u32)ig_rd8(ewram, inv + 0xA3u);
    u32 a4 = (u32)ig_rd8(ewram, inv + 0xA4u);
    u32 total = a2 + (a3 << 1) + (a4 + (a4 << 1));
    ig_wr8(ewram, gs + 0x18u, (u8)(total & 0xFFu));
    return total;
}
