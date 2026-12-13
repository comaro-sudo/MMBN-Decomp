/*
 * core_economy_rom.c — ROM-traced Zenny / BugFrag Shadowed Wallet & Shop Stock
 *
 * Directly translated from MMBN4 US (RS/BM) code_02.s & code_03.s:
 *   0x0802D59A  AddZenny          (cap 999999 = 0xF423F; 0=ok, 1=at cap/tampered, 2=clamped)
 *   0x0802D5D0  SetZenny          (updates shadow; no-op if tampered)
 *   0x0802D5E4  SubZenny          (0=ok, 1=balance 0, 2=insufficient/tampered)
 *   0x0802D610  GetZenny          (0 if shadow tampered)
 *   0x0802D624  AddBugFrags       (cap 9999 = 0x270F; same status codes)
 *   0x0802D658  SetBugFrags
 *   0x0802D66C  SubBugFrags
 *   0x0802D698  GetBugFrags
 *   0x0804BB34  ShopHasStock      (1 if any slot has qty != 0)
 *   0x0804BB78  ShopAddStockList  (merge matching (type,id,code) saturating qty to 0xFF, or fill empty)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across all 10 routines.
 */

#include "modern_api.h"

#define ROM_ZENNY_CAP   0x000F423Fu /* 999,999 */
#define ROM_BUGFRAG_CAP 0x0000270Fu /*   9,999 */

void RomWalletInit(struct RomWallet *w, u32 zenny, u32 zennySalt,
                   u32 bugFrags, u32 bugFragSalt) {
    if (!w) {
        return;
    }
    w->zenny         = zenny;
    w->zennySalt     = zennySalt;
    w->zennyShadow   = RomSaveComputeU32Shadow(zenny, zennySalt);
    w->bugFrags      = bugFrags;
    w->bugFragSalt   = bugFragSalt;
    w->bugFragShadow = RomSaveComputeU32Shadow(bugFrags, bugFragSalt);
}

static u32 wallet_add_impl(u32 *val, u32 salt, u32 *shadow, u32 amount, u32 cap) {
    u32 cur;
    u32 status;

    if (RomSaveCheckU32Shadow(*val, salt, *shadow) != 0u) {
        return 1u;
    }
    cur = *val;
    if (cur == cap) {
        status = 1u;
    } else if (amount > cap || cur > cap - amount) {
        cur = cap;
        status = 2u;
    } else {
        cur += amount;
        status = 0u;
    }
    *val = cur;
    *shadow = RomSaveComputeU32Shadow(cur, salt);
    return status;
}

static void wallet_set_impl(u32 *val, u32 salt, u32 *shadow, u32 amount) {
    if (RomSaveCheckU32Shadow(*val, salt, *shadow) != 0u) {
        return;
    }
    *val = amount;
    *shadow = RomSaveComputeU32Shadow(amount, salt);
}

static u32 wallet_sub_impl(u32 *val, u32 salt, u32 *shadow, u32 amount) {
    u32 cur;
    u32 status;

    if (RomSaveCheckU32Shadow(*val, salt, *shadow) != 0u) {
        return 2u;
    }
    cur = *val;
    if (cur == 0u) {
        status = 1u;
    } else if (cur < amount) {
        status = 2u;
    } else {
        cur -= amount;
        status = 0u;
    }
    *val = cur;
    *shadow = RomSaveComputeU32Shadow(cur, salt);
    return status;
}

static u32 wallet_get_impl(u32 val, u32 salt, u32 shadow) {
    if (RomSaveCheckU32Shadow(val, salt, shadow) != 0u) {
        return 0u;
    }
    return val;
}

/* 0x0802D59A: AddZenny */
u32 RomWalletAddZenny(struct RomWallet *w, u32 amount) {
    if (!w) return 1u;
    return wallet_add_impl(&w->zenny, w->zennySalt, &w->zennyShadow, amount, ROM_ZENNY_CAP);
}

/* 0x0802D5D0: SetZenny */
void RomWalletSetZenny(struct RomWallet *w, u32 amount) {
    if (!w) return;
    wallet_set_impl(&w->zenny, w->zennySalt, &w->zennyShadow, amount);
}

/* 0x0802D5E4: SubZenny */
u32 RomWalletSubZenny(struct RomWallet *w, u32 amount) {
    if (!w) return 2u;
    return wallet_sub_impl(&w->zenny, w->zennySalt, &w->zennyShadow, amount);
}

/* 0x0802D610: GetZenny */
u32 RomWalletGetZenny(const struct RomWallet *w) {
    if (!w) return 0u;
    return wallet_get_impl(w->zenny, w->zennySalt, w->zennyShadow);
}

/* 0x0802D624: AddBugFrags */
u32 RomWalletAddBugFrags(struct RomWallet *w, u32 amount) {
    if (!w) return 1u;
    return wallet_add_impl(&w->bugFrags, w->bugFragSalt, &w->bugFragShadow, amount, ROM_BUGFRAG_CAP);
}

/* 0x0802D658: SetBugFrags */
void RomWalletSetBugFrags(struct RomWallet *w, u32 amount) {
    if (!w) return;
    wallet_set_impl(&w->bugFrags, w->bugFragSalt, &w->bugFragShadow, amount);
}

/* 0x0802D66C: SubBugFrags */
u32 RomWalletSubBugFrags(struct RomWallet *w, u32 amount) {
    if (!w) return 2u;
    return wallet_sub_impl(&w->bugFrags, w->bugFragSalt, &w->bugFragShadow, amount);
}

/* 0x0802D698: GetBugFrags */
u32 RomWalletGetBugFrags(const struct RomWallet *w) {
    if (!w) return 0u;
    return wallet_get_impl(w->bugFrags, w->bugFragSalt, w->bugFragShadow);
}

/* 0x0804BB34: ShopHasStock */
u32 RomShopHasStock(const struct RomShopSlot *slots, u32 slotCount) {
    u32 i;

    if (!slots) {
        return 0u;
    }
    for (i = 0u; i < slotCount; ++i) {
        if (slots[i].qty != 0u) {
            return 1u;
        }
    }
    return 0u;
}

/* 0x0804BB78: ShopAddStockEntry (returns 1 if merged/inserted, 0 if full or type==0) */
u32 RomShopAddStockEntry(struct RomShopSlot *slots, u32 slotCount,
                         const struct RomShopSlot *entry) {
    u32 i;

    if (!slots || !entry || entry->type == 0u) {
        return 0u;
    }
    for (i = 0u; i < slotCount; ++i) {
        if (slots[i].type == entry->type &&
            slots[i].id   == entry->id &&
            slots[i].code == entry->code) {
            u32 sum = (u32)slots[i].qty + (u32)entry->qty;
            slots[i].qty = (sum > 0xFFu) ? 0xFFu : (u8)sum;
            return 1u;
        }
    }
    for (i = 0u; i < slotCount; ++i) {
        if (slots[i].type == 0u) {
            slots[i] = *entry;
            return 1u;
        }
    }
    return 0u;
}
