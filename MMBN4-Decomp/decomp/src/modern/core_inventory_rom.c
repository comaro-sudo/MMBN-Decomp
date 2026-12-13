/*
 * core_inventory_rom.c — ROM-traced Item/SubChip/NaviCust Bag, RegMem & HubBatch MaxHP
 *
 * Directly translated from MMBN4 US (RS/BM) code_02.s (0x0802D410..0x0802D730):
 *   0x0802D410  InventoryInit       (zeroes 400B items, sets SubMemory 0xA5 = 4)
 *   0x0802D42C  InventoryAddItem    (caps: SubChips 0xB0..0xB5 = items[0xA5], NCP >=0xC0 = 9, else 255)
 *   0x0802D478  InventorySetItem    (zeroes slot then adds)
 *   0x0802D488  InventorySubItem    (0=ok, 1=zero, 2=insufficient)
 *   0x0802D4A8  InventoryGetItem    (returns 0 if tampered; 8/20 callers branch on CPSR Z)
 *   0x0802D4D4  RecomputeEffectiveMaxHp (HubBatch halves baseMaxHp min 1, + NaviCust HP bonus, clamps curHp)
 *   0x0802D570  RecomputeRegMem     (items[0xA2] + 2*items[0xA3] + 3*items[0xA4])
 *   0x0802D710  AddStatCap99        (cap 99 = 0x63; 0=ok, 1=at cap, 2=clamped)
 */

#include <string.h>
#include "modern_api.h"

/* 0x0802D410: InventoryInit */
void RomInventoryInit(struct RomInventoryState *inv) {
    if (!inv) {
        return;
    }
    memset(inv->items, 0, sizeof(inv->items));
    inv->items[0xA5u] = 4u; /* SubMemory default cap = 4 */
    inv->regMem = 0u;
}

/* 0x0802D570: RecomputeRegMem (RegUP1 + 2*RegUP2 + 3*RegUP3) */
u8 RomInventoryRecomputeRegMem(struct RomInventoryState *inv) {
    u32 total;

    if (!inv) {
        return 0u;
    }
    total = (u32)inv->items[0xA2u] +
            ((u32)inv->items[0xA3u] * 2u) +
            ((u32)inv->items[0xA4u] * 3u);
    inv->regMem = (u8)(total & 0xFFu);
    return inv->regMem;
}

/* 0x0802D42C: InventoryAddItem (0=ok, 1=at cap, 2=clamped) */
u32 RomInventoryAddItem(struct RomInventoryState *inv, u32 itemId, u8 qty) {
    u8 cap = 0xFFu;
    u32 cur;
    u32 status;

    if (!inv || itemId >= 0x190u) {
        return 1u;
    }
    if (itemId >= 0xB0u && itemId <= 0xB5u) {
        cap = inv->items[0xA5u]; /* SubChips use SubMemory cap */
    } else if (itemId >= 0xC0u) {
        cap = 9u; /* NaviCust programs capped at 9 */
    }

    cur = (u32)inv->items[itemId];
    if (cur == (u32)cap) {
        status = 1u;
    } else if (cur + (u32)qty > (u32)cap) {
        cur = (u32)cap;
        status = 2u;
    } else {
        cur += (u32)qty;
        status = 0u;
    }
    inv->items[itemId] = (u8)cur;
    RomInventoryRecomputeRegMem(inv);
    return status;
}

/* 0x0802D478: InventorySetItem */
u32 RomInventorySetItem(struct RomInventoryState *inv, u32 itemId, u8 qty) {
    if (!inv || itemId >= 0x190u) {
        return 1u;
    }
    inv->items[itemId] = 0u;
    return RomInventoryAddItem(inv, itemId, qty);
}

/* 0x0802D488: InventorySubItem (0=ok, 1=zero, 2=insufficient) */
u32 RomInventorySubItem(struct RomInventoryState *inv, u32 itemId, u8 qty) {
    u8 cur;

    if (!inv || itemId >= 0x190u) {
        return 2u;
    }
    cur = inv->items[itemId];
    if (cur == 0u) {
        return 1u;
    }
    if (cur < qty) {
        return 2u;
    }
    inv->items[itemId] = (u8)(cur - qty);
    return 0u;
}

/* 0x0802D4A8: InventoryGetItem */
u8 RomInventoryGetItem(const struct RomInventoryState *inv, u32 itemId, u8 shadowValid) {
    if (!inv || itemId >= 0x190u || shadowValid == 0u) {
        return 0u;
    }
    return inv->items[itemId];
}

/* 0x0802D4D4: RecomputeEffectiveMaxHp (HubBatch halves baseMaxHp, min 1, + NaviCust HP bonus) */
u16 RomInventoryRecomputeMaxHp(u16 baseMaxHp, u8 hasHubBatch, u16 navicustHpBonus,
                               u16 *ioCurHp) {
    u32 eff = (u32)baseMaxHp;

    if (hasHubBatch != 0u) {
        eff >>= 1;
        if (eff == 0u) {
            eff = 1u;
        }
    }
    eff += (u32)navicustHpBonus;
    if (ioCurHp && *ioCurHp > (u16)eff) {
        *ioCurHp = (u16)eff;
    }
    return (u16)eff;
}

/* 0x0802D710: AddStatCap99 (cap 99 = 0x63; 0=ok, 1=at cap, 2=clamped) */
u32 RomInventoryAddCap99(u8 *ioVal, u8 delta) {
    u32 cur;

    if (!ioVal) {
        return 1u;
    }
    cur = (u32)(*ioVal);
    if (cur == 99u) {
        return 1u;
    }
    if (cur + (u32)delta > 99u) {
        *ioVal = 99u;
        return 2u;
    }
    *ioVal = (u8)(cur + (u32)delta);
    return 0u;
}
