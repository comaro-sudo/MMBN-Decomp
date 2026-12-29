/*
 * core_pet_save_ewram_rom.c — EWRAM + callback ROM-traced wallet, pack,
 * inventory, library, save-check, event-log and folder routines (cprep82).
 *
 * Traced directly from MMBN4 US Red Sun / Blue Moon disassembly:
 *   0x0802D478 / 0x0802D47C  RomGbaInventorySetItemCb
 *   0x0802D488 / 0x0802D48C  RomGbaInventorySubItem
 *   0x0802D59A / 0x0802D59E  RomGbaWalletAddZennyCb
 *   0x0802D610 / 0x0802D614  RomGbaWalletGetZennyCb
 *   0x0802D624 / 0x0802D628  RomGbaWalletAddBugFragsCb
 *   0x0802D698 / 0x0802D69C  RomGbaWalletGetBugFragsCb
 *   0x080191E2 / 0x080191E2  RomGbaChipPackTakeCb
 *   0x080373A8 / 0x080373B0  RomGbaLibraryCountStandardCb
 *   0x080373F0 / 0x080373F8  RomGbaLibraryCountMegaCb
 *   0x08037450 / 0x08037458  RomGbaLibraryCountGigaCb
 *   0x080374F0 / 0x080374F8  RomGbaLibraryCountPACb
 *   0x0800642C / 0x0800642C  RomGbaSaveCheckChipGateCodeCb
 *   0x080065BE / 0x080065BE  RomGbaSaveCheckChipOrLibGateCb
 *   0x08006498 / 0x08006498  RomGbaSaveWriteZennyShadow
 *   0x080064B0 / 0x080064B0  RomGbaSaveCheckZennyShadow
 *   0x080064D4 / 0x080064D4  RomGbaSaveWriteBugFragShadow
 *   0x080064EC / 0x080064EC  RomGbaSaveCheckBugFragShadow
 *   0x08006128 / 0x08006128  RomGbaToolkitRelocateSaveBlockCb
 *   0x0802516E / 0x08025172  RomGbaEventFlagSetLogged15C0Cb
 *   0x0802EFB4 / 0x0802EFB8  RomGbaFolderPromoteRegularToTopCb
 *   0x0802F00C / 0x0802F010  RomGbaFolderRestoreRegularFromTopCb
 *   0x08030698 / 0x0803069C  RomGbaFolderBackupAndDeductPackCb
 */

#include "core_ewram_rom.h"

#define ROM_BASE_ADDR 0x08000000u

static inline int rom_ok(u32 addr, u32 len, u32 romSize) {
    return addr >= ROM_BASE_ADDR && len <= romSize && (addr - ROM_BASE_ADDR) <= romSize - len;
}

static inline u32 rom_r8(const u8 *rom, u32 addr) {
    return rom[addr - ROM_BASE_ADDR];
}

/* 0x0802D478 (RS) / 0x0802D47C (BM): InventorySetItem
 * Zeroes inventory[itemId], then delegates to sub_0802D42C(itemId, count).
 * Returns r0 from sub_0802D42C (0=ok, 1=at cap, 2=clamped). */
u32 RomGbaInventorySetItemCb(u8 *ewram, u32 slAddr, u32 itemId, u32 count,
                             const struct RomGbaInventorySetItemCalls *calls, void *ctx) {
    u32 invPtr;
    if (!ewram || !calls || !calls->inventoryAddItem || !ew_ok(slAddr + 0x54u, 4u, 4u)) {
        return 1u;
    }
    invPtr = ew_r32(ewram, slAddr + 0x54u);
    if (!ew_ok(invPtr + itemId, 1u, 1u)) {
        return 1u;
    }
    ew_w8(ewram, invPtr + itemId, 0u);
    return calls->inventoryAddItem(ctx, itemId, count);
}

/* 0x0802D488 (RS) / 0x0802D48C (BM): InventorySubItem
 * Subtracts count from inventory[itemId] if sufficient.
 * Returns r0: 0=ok, 1=already 0, 2=insufficient (value unchanged). */
u32 RomGbaInventorySubItem(u8 *ewram, u32 slAddr, u32 itemId, u32 count) {
    u32 invPtr;
    u32 cur;
    u32 status;
    if (!ewram || !ew_ok(slAddr + 0x54u, 4u, 4u)) {
        return 1u;
    }
    invPtr = ew_r32(ewram, slAddr + 0x54u);
    if (!ew_ok(invPtr + itemId, 1u, 1u)) {
        return 1u;
    }
    cur = ew_r8(ewram, invPtr + itemId);
    status = 1u;
    if (cur != 0u) {
        if ((s32)cur >= (s32)count) {
            cur = cur - count;
            status = 0u;
        } else {
            status = 2u;
        }
    }
    ew_w8(ewram, invPtr + itemId, cur);
    return status;
}

/* 0x0802D59A (RS) / 0x0802D59E (BM): AddZenny
 * Checks zenny shadow (0x080064B0), adds amount clamped to 999999 (0xF423F),
 * writes zenny shadow (0x08006498).
 * Returns r0: 0=ok, 1=at cap or tampered, 2=clamped. */
u32 RomGbaWalletAddZennyCb(u8 *ewram, u32 slAddr, u32 amount,
                           const struct RomGbaWalletAddZennyCalls *calls, void *ctx) {
    u32 savePtr;
    u32 cur;
    u32 status;
    const u32 cap = 0x000F423Fu;
    if (!ewram || !calls || !calls->checkZennyShadow || !calls->writeZennyShadow) {
        return 1u;
    }
    if (calls->checkZennyShadow(ctx) != 0u) {
        return 1u;
    }
    if (!ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 1u;
    }
    savePtr = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(savePtr + 0x74u, 4u, 4u)) {
        return 1u;
    }
    cur = ew_r32(ewram, savePtr + 0x74u);
    status = 1u;
    if (cur != cap) {
        status = 0u;
        cur += amount;
        if ((s32)cur > (s32)cap) {
            status = 2u;
            cur = cap;
        }
    }
    ew_w32(ewram, savePtr + 0x74u, cur);
    calls->writeZennyShadow(ctx);
    return status;
}

/* 0x0802D610 (RS) / 0x0802D614 (BM): GetZenny
 * Checks zenny shadow (0x080064B0); returns zenny or 0 if tampered. */
u32 RomGbaWalletGetZennyCb(const u8 *ewram, u32 slAddr,
                           const struct RomGbaWalletGetZennyCalls *calls, void *ctx) {
    u32 savePtr;
    if (!ewram || !calls || !calls->checkZennyShadow) {
        return 0u;
    }
    if (calls->checkZennyShadow(ctx) != 0u) {
        return 0u;
    }
    if (!ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 0u;
    }
    savePtr = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(savePtr + 0x74u, 4u, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, savePtr + 0x74u);
}

/* 0x0802D624 (RS) / 0x0802D628 (BM): AddBugFrags
 * Checks bugfrag shadow (0x080064EC), adds amount clamped to 9999 (0x270F),
 * writes bugfrag shadow (0x080064D4).
 * Returns r0: 0=ok, 1=at cap or tampered, 2=clamped. */
u32 RomGbaWalletAddBugFragsCb(u8 *ewram, u32 slAddr, u32 amount,
                              const struct RomGbaWalletAddBugFragsCalls *calls, void *ctx) {
    u32 savePtr;
    u32 cur;
    u32 status;
    const u32 cap = 0x0000270Fu;
    if (!ewram || !calls || !calls->checkBugFragShadow || !calls->writeBugFragShadow) {
        return 1u;
    }
    if (calls->checkBugFragShadow(ctx) != 0u) {
        return 1u;
    }
    if (!ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 1u;
    }
    savePtr = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(savePtr + 0x78u, 4u, 4u)) {
        return 1u;
    }
    cur = ew_r32(ewram, savePtr + 0x78u);
    status = 1u;
    if (cur != cap) {
        status = 0u;
        cur += amount;
        if ((s32)cur > (s32)cap) {
            status = 2u;
            cur = cap;
        }
    }
    ew_w32(ewram, savePtr + 0x78u, cur);
    calls->writeBugFragShadow(ctx);
    return status;
}

/* 0x0802D698 (RS) / 0x0802D69C (BM): GetBugFrags
 * Checks bugfrag shadow (0x080064EC); returns bugfrags or 0 if tampered. */
u32 RomGbaWalletGetBugFragsCb(const u8 *ewram, u32 slAddr,
                              const struct RomGbaWalletGetBugFragsCalls *calls, void *ctx) {
    u32 savePtr;
    if (!ewram || !calls || !calls->checkBugFragShadow) {
        return 0u;
    }
    if (calls->checkBugFragShadow(ctx) != 0u) {
        return 0u;
    }
    if (!ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 0u;
    }
    savePtr = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(savePtr + 0x78u, 4u, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, savePtr + 0x78u);
}

/* 0x080191E2 (RS) / 0x080191E2 (BM): ChipPackTake
 * Resolves pack slot via sub_080192BC (r0=slotAddr, r3=codeIdx), subtracts qty
 * if sufficient, and calls sub_080431F0(slotAddr, codeIdx) when new count == 0.
 * Returns r0: 0=ok, 1=already empty, 2=insufficient. */
u32 RomGbaChipPackTakeCb(u8 *ewram, u32 chipId, u32 code, u32 qty,
                         const struct RomGbaChipPackTakeCalls *calls, void *ctx) {
    u32 codeIdx = 0u;
    u32 slotAddr;
    u32 cur;
    u32 status;
    if (!ewram || !calls || !calls->chipPackSlotAddr || !calls->clearPackSlotTag) {
        return 1u;
    }
    slotAddr = calls->chipPackSlotAddr(ctx, chipId, code, &codeIdx);
    if (!ew_ok(slotAddr, 1u, 1u)) {
        return 1u;
    }
    cur = ew_r8(ewram, slotAddr);
    status = 1u;
    if (cur != 0u) {
        if ((s32)cur >= (s32)qty) {
            cur = cur - qty;
            status = 0u;
        } else {
            status = 2u;
        }
    }
    ew_w8(ewram, slotAddr, cur);
    if (cur == 0u) {
        calls->clearPackSlotTag(ctx, slotAddr, codeIdx);
    }
    return status;
}

/* 0x080373A8 (RS) / 0x080373B0 (BM): GetLibraryCountStandard
 * Uses dat_080373EC = { flagBase=0x16C0, maxId=0x013F }.
 * Returns count in r0. */
u32 RomGbaLibraryCountStandardCb(const u8 *rom, u32 romSize,
                                 const struct RomGbaLibraryCountCalls *calls, void *ctx) {
    u32 count = 0u;
    u32 id;
    if (!rom || !calls || !calls->testEventFlag || !calls->getChip) {
        return 0u;
    }
    for (id = 0u; id <= 0x013Fu; id++) {
        u32 chipAddr;
        if (calls->testEventFlag(ctx, 0x16C0u + id) == 0u) {
            continue;
        }
        chipAddr = calls->getChip(ctx, id);
        if (!rom_ok(chipAddr, 0x17u, romSize)) {
            continue;
        }
        if ((rom_r8(rom, chipAddr + 9u) & 0x40u) == 0u) {
            continue;
        }
        if ((rom_r8(rom, chipAddr + 0x16u) & 1u) != 0u) {
            continue;
        }
        if (rom_r8(rom, chipAddr + 8u) != 0u) {
            continue;
        }
        count++;
    }
    return count;
}

/* 0x080373F0 (RS) / 0x080373F8 (BM): GetLibraryCountMega
 * RS vs BM differs at RS 0x0803741A (`movs r1, #VERSION_INDEX`: 0=RS, 1=BM).
 * Uses dat_0803744C = { flagBase=0x16C0, maxId=0x013F }.
 * Returns count in r0. */
u32 RomGbaLibraryCountMegaCb(const u8 *rom, u32 romSize, u8 isBlueMoon,
                             const struct RomGbaLibraryCountCalls *calls, void *ctx) {
    u32 count = 0u;
    u32 id;
    if (!rom || !calls || !calls->testEventFlag || !calls->getChip) {
        return 0u;
    }
    for (id = 0u; id <= 0x013Fu; id++) {
        u32 chipAddr;
        u32 f16;
        if (calls->testEventFlag(ctx, 0x16C0u + id) == 0u) {
            continue;
        }
        chipAddr = calls->getChip(ctx, id);
        if (!rom_ok(chipAddr, 0x17u, romSize)) {
            continue;
        }
        if ((rom_r8(rom, chipAddr + 9u) & 0x40u) == 0u) {
            continue;
        }
        f16 = rom_r8(rom, chipAddr + 0x16u);
        if ((f16 & 1u) != 0u) {
            continue;
        }
        if (isBlueMoon != 0u) {
            if ((f16 & 4u) != 0u) {
                continue;
            }
        } else {
            if ((f16 & 8u) != 0u) {
                continue;
            }
        }
        if (rom_r8(rom, chipAddr + 8u) != 1u) {
            continue;
        }
        count++;
    }
    return count;
}

/* 0x08037450 (RS) / 0x08037458 (BM): GetLibraryCountGiga
 * RS vs BM differs at RS 0x0803747A (`movs r1, #VERSION_INDEX`: 0=RS, 1=BM).
 * Uses dat_080374AC = { flagBase=0x16C0, maxId=0x013F }.
 * Returns count in r0. */
u32 RomGbaLibraryCountGigaCb(const u8 *rom, u32 romSize, u8 isBlueMoon,
                             const struct RomGbaLibraryCountCalls *calls, void *ctx) {
    u32 count = 0u;
    u32 id;
    if (!rom || !calls || !calls->testEventFlag || !calls->getChip) {
        return 0u;
    }
    for (id = 0u; id <= 0x013Fu; id++) {
        u32 chipAddr;
        u32 f16;
        if (calls->testEventFlag(ctx, 0x16C0u + id) == 0u) {
            continue;
        }
        chipAddr = calls->getChip(ctx, id);
        if (!rom_ok(chipAddr, 0x17u, romSize)) {
            continue;
        }
        if ((rom_r8(rom, chipAddr + 9u) & 0x40u) == 0u) {
            continue;
        }
        f16 = rom_r8(rom, chipAddr + 0x16u);
        if ((f16 & 1u) != 0u) {
            continue;
        }
        if (isBlueMoon != 0u) {
            if ((f16 & 4u) != 0u) {
                continue;
            }
        } else {
            if ((f16 & 8u) != 0u) {
                continue;
            }
        }
        if (rom_r8(rom, chipAddr + 8u) != 2u) {
            continue;
        }
        count++;
    }
    return count;
}

/* 0x080374F0 (RS) / 0x080374F8 (BM): GetLibraryCountPA
 * Counts set event flags in [0x1800, 0x181E). Returns count in r0. */
u32 RomGbaLibraryCountPACb(const struct RomGbaLibraryCountPACalls *calls, void *ctx) {
    u32 count = 0u;
    u32 i;
    if (!calls || !calls->testEventFlag) {
        return 0u;
    }
    for (i = 0u; i < 0x1Eu; i++) {
        if (calls->testEventFlag(ctx, 0x1800u + i) != 0u) {
            count++;
        }
    }
    return count;
}

/* 0x0800642C (RS) / 0x0800642C (BM): CheckChipGateCode
 * Calls sub_080063C8(chipId); if 0 and (code==0xFF or code in chip[0..3]),
 * returns 0 (CPSR Z=1), else returns 1 (CPSR Z=0). */
u32 RomGbaSaveCheckChipGateCodeCb(const u8 *rom, u32 romSize, u32 chipId, u32 code,
                                  const struct RomGbaSaveCheckChipGateCodeCalls *calls, void *ctx) {
    u32 chipAddr;
    if (!calls || !calls->chipGate || !calls->getChip) {
        return 1u;
    }
    if (calls->chipGate(ctx, chipId) != 0u) {
        return 1u;
    }
    if (code == 0xFFu) {
        return 0u;
    }
    chipAddr = calls->getChip(ctx, chipId);
    if (!rom || !rom_ok(chipAddr, 4u, romSize)) {
        return 1u;
    }
    if (rom_r8(rom, chipAddr + 0u) == code ||
        rom_r8(rom, chipAddr + 1u) == code ||
        rom_r8(rom, chipAddr + 2u) == code ||
        rom_r8(rom, chipAddr + 3u) == code) {
        return 0u;
    }
    return 1u;
}

/* 0x080065BE (RS) / 0x080065BE (BM): CheckChipOrLibGate
 * RS vs BM differs at RS 0x080065D4 (`movs r2, #SAVE_XOR_KEY_2`: 0x38 RS / 0x8E BM).
 * Asm branches on CPSR Z: returns 0 (Z=1; asm leaves r0=chipId) if chipGate==0
 * or (ewram[0x020019A0 + chipId] ^ key2) == ewram[sl[0x88] + chipId], else 1 (Z=0). */
u32 RomGbaSaveCheckChipOrLibGateCb(const u8 *ewram, u32 slAddr, u32 chipId, u8 isBlueMoon,
                                   const struct RomGbaSaveCheckChipOrLibGateCalls *calls, void *ctx) {
    u32 shadowBase;
    u32 key2;
    if (!calls || !calls->chipGate) {
        return 1u;
    }
    if (calls->chipGate(ctx, chipId) == 0u) {
        return 0u;
    }
    if (!ewram || !ew_ok(slAddr + 0x88u, 4u, 4u) || !ew_ok(0x020019A0u + chipId, 1u, 1u)) {
        return 1u;
    }
    shadowBase = ew_r32(ewram, slAddr + 0x88u);
    if (!ew_ok(shadowBase + chipId, 1u, 1u)) {
        return 1u;
    }
    key2 = (isBlueMoon != 0u) ? 0x8Eu : 0x38u;
    return (((ew_r8(ewram, 0x020019A0u + chipId) ^ key2) & 0xFFu) == ew_r8(ewram, shadowBase + chipId)) ? 0u : 1u;
}

/* 0x08006498 (RS) / 0x08006498 (BM): WriteZennyShadow
 * Writes (sl[0x40]->[0x74] ^ *(u32*)0x02000180) to *(u32*)sl[0x8C].
 * Asm preserves r0-r7. */
void RomGbaSaveWriteZennyShadow(u8 *ewram, u32 slAddr) {
    u32 savePtr, shadowPtr, val, salt;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u) || !ew_ok(slAddr + 0x8Cu, 4u, 4u)) {
        return;
    }
    savePtr = ew_r32(ewram, slAddr + 0x40u);
    shadowPtr = ew_r32(ewram, slAddr + 0x8Cu);
    if (!ew_ok(savePtr + 0x74u, 4u, 4u) || !ew_ok(shadowPtr, 4u, 4u)) {
        return;
    }
    val = ew_r32(ewram, savePtr + 0x74u);
    salt = ew_r32(ewram, 0x02000180u);
    ew_w32(ewram, shadowPtr, val ^ salt);
}

/* 0x080064B0 (RS) / 0x080064B0 (BM): CheckZennyShadow
 * Returns 0 (ok, CPSR Z=1) if (sl[0x40]->[0x74] ^ *(u32*)0x02000180) == *(u32*)sl[0x8C],
 * else 1 (tampered, CPSR Z=0). Asm preserves r0-r7; callers branch on Z. */
u32 RomGbaSaveCheckZennyShadow(const u8 *ewram, u32 slAddr) {
    u32 savePtr, shadowPtr, val, salt;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u) || !ew_ok(slAddr + 0x8Cu, 4u, 4u)) {
        return 1u;
    }
    savePtr = ew_r32(ewram, slAddr + 0x40u);
    shadowPtr = ew_r32(ewram, slAddr + 0x8Cu);
    if (!ew_ok(savePtr + 0x74u, 4u, 4u) || !ew_ok(shadowPtr, 4u, 4u)) {
        return 1u;
    }
    val = ew_r32(ewram, savePtr + 0x74u);
    salt = ew_r32(ewram, 0x02000180u);
    return ((val ^ salt) == ew_r32(ewram, shadowPtr)) ? 0u : 1u;
}

/* 0x080064D4 (RS) / 0x080064D4 (BM): WriteBugFragShadow
 * Writes (sl[0x40]->[0x78] ^ *(u32*)0x02001E94) to *(u32*)sl[0x90].
 * Asm preserves r0-r7. */
void RomGbaSaveWriteBugFragShadow(u8 *ewram, u32 slAddr) {
    u32 savePtr, shadowPtr, val, salt;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u) || !ew_ok(slAddr + 0x90u, 4u, 4u)) {
        return;
    }
    savePtr = ew_r32(ewram, slAddr + 0x40u);
    shadowPtr = ew_r32(ewram, slAddr + 0x90u);
    if (!ew_ok(savePtr + 0x78u, 4u, 4u) || !ew_ok(shadowPtr, 4u, 4u)) {
        return;
    }
    val = ew_r32(ewram, savePtr + 0x78u);
    salt = ew_r32(ewram, 0x02001E94u);
    ew_w32(ewram, shadowPtr, val ^ salt);
}

/* 0x080064EC (RS) / 0x080064EC (BM): CheckBugFragShadow
 * Returns 0 (ok, CPSR Z=1) if (sl[0x40]->[0x78] ^ *(u32*)0x02001E94) == *(u32*)sl[0x90],
 * else 1 (tampered, CPSR Z=0). Asm preserves r0-r7; callers branch on Z. */
u32 RomGbaSaveCheckBugFragShadow(const u8 *ewram, u32 slAddr) {
    u32 savePtr, shadowPtr, val, salt;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u) || !ew_ok(slAddr + 0x90u, 4u, 4u)) {
        return 1u;
    }
    savePtr = ew_r32(ewram, slAddr + 0x40u);
    shadowPtr = ew_r32(ewram, slAddr + 0x90u);
    if (!ew_ok(savePtr + 0x78u, 4u, 4u) || !ew_ok(shadowPtr, 4u, 4u)) {
        return 1u;
    }
    val = ew_r32(ewram, savePtr + 0x78u);
    salt = ew_r32(ewram, 0x02001E94u);
    return ((val ^ salt) == ew_r32(ewram, shadowPtr)) ? 0u : 1u;
}

/* dat_080061AC: 23 save pointer offsets */
static const u32 s_saveSlotOffsets[23] = {
    0x00000000u, 0x00000084u, 0x00000118u, 0x000004FCu,
    0x000005B4u, 0x000014B8u, 0x0000164Cu, 0x00002410u,
    0x00002434u, 0x00002500u, 0x00002514u, 0x00002518u,
    0x0000251Cu, 0x0000252Cu, 0x00002D30u, 0x00002F34u,
    0x00003638u, 0x000037CCu, 0x000039D0u, 0x00003BD4u,
    0x00003BDCu, 0x00003BE4u, 0x00003CE8u
};

/* 0x08006128 (RS) / 0x08006128 (BM): RelocateSaveBlock
 * Picks new offset = rngNext() & 0x1FC, updates *(u32*)0x02001550, calls IWRAM
 * memmove (0x03006FA9) for 0x3CF0 bytes, then rebuilds 23 pointers at sl+0x40..+0x98. */
void RomGbaToolkitRelocateSaveBlockCb(u8 *ewram, u32 slAddr,
                                      const struct RomGbaToolkitRelocateSaveBlockCalls *calls, void *ctx) {
    u32 newOff, oldOff, base, i;
    if (!ewram || !calls || !calls->rngNext || !calls->indirectFn || !ew_ok(slAddr + 0x40u, 0x5Cu, 4u)) {
        return;
    }
    newOff = calls->rngNext(ctx) & 0x1FCu;
    oldOff = ew_r32(ewram, 0x02001550u);
    ew_w32(ewram, 0x02001550u, newOff);
    calls->indirectFn(ctx, 0x03006FA9u, 0x02002130u + oldOff, 0x02002130u + newOff, 0x00003CF0u);
    base = 0x02002130u + ew_r32(ewram, 0x02001550u);
    for (i = 0u; i < 23u; i++) {
        ew_w32(ewram, slAddr + 0x40u + i * 4u, base + s_saveSlotOffsets[i]);
    }
}

/* 0x0802516E (RS) / 0x08025172 (BM): SetEventFlagLogged15C0
 * Calls setEventFlag(flagId) and setEventFlag(flagId + 0x80), appends
 * (u8)(flagId - 0x15C0) to 0x02006EC0[count], increments *(u32*)0x02001600.
 * Returns r0 = new count. */
u32 RomGbaEventFlagSetLogged15C0Cb(u8 *ewram, u32 flagId,
                                   const struct RomGbaEventFlagSetLogged15C0Calls *calls, void *ctx) {
    u32 count;
    if (!ewram || !calls || !calls->setEventFlag) {
        return 0u;
    }
    calls->setEventFlag(ctx, flagId);
    calls->setEventFlag(ctx, flagId + 0x80u);
    count = ew_r32(ewram, 0x02001600u);
    if (ew_ok(0x02006EC0u + count, 1u, 1u)) {
        ew_w8(ewram, 0x02006EC0u + count, (flagId - 0x15C0u) & 0xFFu);
    }
    count += 1u;
    ew_w32(ewram, 0x02001600u, count);
    return count;
}

/* 0x0802EFB4 (RS) / 0x0802EFB8 (BM): FolderPromoteRegularToTop
 * Saves folder[regIdx], shifts folder[0..regIdx-1] right via CopyHalfwords (0x08000982),
 * writes saved halfword at folder[0]. */
void RomGbaFolderPromoteRegularToTopCb(u8 *ewram, u32 slAddr, u32 regIdx, u32 folderIdx,
                                       const struct RomGbaFolderCopyHalfwordsCalls *calls, void *ctx) {
    u32 base, cur, saved;
    if (!ewram || !calls || !calls->copyHalfwords || !ew_ok(slAddr + 0x4Cu, 4u, 4u)) {
        return;
    }
    base = ew_r32(ewram, slAddr + 0x4Cu) + folderIdx * 0x3Cu;
    cur = base + (regIdx << 1);
    if (!ew_ok(base, 2u, 2u) || !ew_ok(cur, 2u, 2u)) {
        return;
    }
    saved = ew_r16(ewram, cur);
    do {
        u32 dst = cur;
        cur -= 2u;
        calls->copyHalfwords(ctx, cur, dst, 2u);
    } while ((s32)cur > (s32)base);
    ew_w16(ewram, base, saved);
}

/* 0x0802F00C (RS) / 0x0802F010 (BM): FolderRestoreRegularFromTop
 * Saves folder[0], shifts folder[1..regIdx] left via CopyHalfwords (0x08000982),
 * writes saved halfword at folder[regIdx]. */
void RomGbaFolderRestoreRegularFromTopCb(u8 *ewram, u32 slAddr, u32 regIdx, u32 folderIdx,
                                         const struct RomGbaFolderCopyHalfwordsCalls *calls, void *ctx) {
    u32 base, cur, target, saved;
    if (!ewram || !calls || !calls->copyHalfwords || !ew_ok(slAddr + 0x4Cu, 4u, 4u)) {
        return;
    }
    base = ew_r32(ewram, slAddr + 0x4Cu) + folderIdx * 0x3Cu;
    cur = base;
    target = base + (regIdx << 1);
    if (!ew_ok(base, 2u, 2u) || !ew_ok(target, 2u, 2u)) {
        return;
    }
    saved = ew_r16(ewram, cur);
    do {
        u32 dst = cur;
        cur += 2u;
        calls->copyHalfwords(ctx, cur, dst, 2u);
    } while ((s32)target > (s32)cur);
    ew_w16(ewram, target, saved);
}

/* 0x08030698 (RS) / 0x0803069C (BM): FolderBackupAndDeductPack
 * Copies 0xF00-byte pack (sl[0x50]) to 0x02026400 via CopyByEightWords (0x080009A8),
 * then deducts each chip across (sl[0x44]->[6] * 30) folder slots using BN4_GET_CHIP (0x080190D0). */
void RomGbaFolderBackupAndDeductPackCb(u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                       const struct RomGbaFolderBackupAndDeductPackCalls *calls, void *ctx) {
    u32 packPtr, idx, totalSlots;
    if (!ewram || !rom || !calls || !calls->copyByEightWords || !calls->getChip) {
        return;
    }
    if (!ew_ok(slAddr + 0x44u, 0x10u, 4u)) {
        return;
    }
    packPtr = ew_r32(ewram, slAddr + 0x50u);
    calls->copyByEightWords(ctx, packPtr, 0x02026400u, 0x0F00u);
    idx = 0u;
    do {
        u32 folderPtr = ew_r32(ewram, slAddr + 0x4Cu);
        u32 entry, code, chipId, chipAddr, c, metaPtr;
        if (ew_ok(folderPtr + idx * 2u, 2u, 2u)) {
            entry = ew_r16(ewram, folderPtr + idx * 2u);
            code = entry >> 9;
            chipId = entry & 0x1FFu;
            chipAddr = calls->getChip(ctx, chipId);
            if (rom_ok(chipAddr, 4u, romSize)) {
                for (c = 0u; c <= 3u; c++) {
                    if (rom_r8(rom, chipAddr + c) == code) {
                        u32 slotAddr = ew_r32(ewram, slAddr + 0x50u) + chipId * 0x0Cu + c;
                        if (ew_ok(slotAddr, 1u, 1u)) {
                            ew_w8(ewram, slotAddr, (ew_r8(ewram, slotAddr) - 1u) & 0xFFu);
                        }
                        break;
                    }
                }
            }
        }
        metaPtr = ew_r32(ewram, slAddr + 0x44u);
        totalSlots = ew_ok(metaPtr + 6u, 1u, 1u) ? (ew_r8(ewram, metaPtr + 6u) * 0x1Eu) : 0u;
        idx++;
    } while ((s32)idx < (s32)totalSlots);
}
