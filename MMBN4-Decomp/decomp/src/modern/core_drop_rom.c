/*
 * core_drop_rom.c — ROM-traced Post-Battle Reward & Drop Table Engine
 *
 * Directly translated from MMBN4 US (RS/BM) code_09.s & code_01.s:
 *   0x0801881D  BN4_BUSTING_TABLE        (12 busting levels x 16 RNG slots, run-length verified RS == BM)
 *   0x080F5924  RewardRowKindMask        (OR of 1<<(entry>>14) across 20 u16 entries)
 *   0x080F5998  RewardPickBustingOffset  (HP <= (maxHp>>3)*3 adds +0x14; modes 0/1/2)
 *   0x080F5EC4  BN4_REWARD_ROW_OF        (Evil karma<=469 or DarkChip used -> bossIdx + 0x100 DS drop row)
 *   0x080F5F40  RewardGetRowPtr          (20 u16 = 0x28 B per row; bits 14-15: 0=chip, 1=zenny, 2=HP)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across all audited routines.
 */

#include "modern_api.h"

/* 0x0801881D: BN4_BUSTING_TABLE (12 levels x 16 slots = 192 bytes, RS == BM) */
u8 RomRewardBustingTableByte(u32 bustingLevel, u32 subSlot0to15) {
    u32 idx;

    if (bustingLevel >= 12u) {
        bustingLevel = 11u;
    }
    idx = (bustingLevel << 4) | (subSlot0to15 & 0x0Fu);
    if (idx < 72u)  return 0x00u;
    if (idx < 88u)  return 0x04u;
    if (idx < 120u) return 0x08u;
    if (idx < 159u) return 0x0Cu;
    if (idx < 160u) return 0x10u; /* Level 9 slot 15: 1/16 chance of S-tier */
    if (idx < 168u) return 0x0Cu;
    return 0x10u;
}

/* 0x080F5924: RewardRowKindMask (bit 0=chip, bit 1=zenny, bit 2=HP) */
u32 RomRewardRowKindMask(const u16 row[20]) {
    u32 mask = 0u;
    u32 i;

    if (!row) {
        return 0u;
    }
    for (i = 0u; i < 20u; ++i) {
        mask |= (1u << ((row[i] >> 14) & 3u));
    }
    return mask;
}

/* 0x080F5998: RewardPickBustingOffset -> returns byte offset (0..38, even) into 20-u16 row */
u32 RomRewardPickBustingOffset(u32 bustingLevel, u16 curHp, u16 maxHp,
                               u32 mode, u32 rngVal) {
    u32 hpThresh = ((u32)maxHp >> 3) * 3u;
    u32 hpOfs = ((u32)curHp <= hpThresh) ? 0x14u : 0u;
    u32 slotBit = ((rngVal >> 8) & 1u) * 2u;
    u32 subSlot = (rngVal >> 16) & 0x0Fu;

    if (mode == 1u) {
        return slotBit + hpOfs;
    }
    if (mode == 2u) {
        slotBit = 2u;
    }
    return (u32)RomRewardBustingTableByte(bustingLevel, subSlot) + slotBit + hpOfs;
}

/* Decode one u16 entry from BN4_REWARD_ROWS */
struct RomRewardDrop RomRewardDecodeEntry(u16 entry) {
    struct RomRewardDrop d;

    d.kind = (u8)((entry >> 14) & 3u);
    d.code = 0u;
    d.value = 0u;
    if (d.kind == ROM_REWARD_CHIP) {
        d.value = (u16)(entry & 0x01FFu);
        d.code  = (u8)((entry >> 9) & 0x1Fu);
    } else {
        d.value = (u16)(entry & 0x3FFFu);
    }
    return d;
}

/* 0x080F5EC4: BN4_REWARD_ROW_OF (switches to DS Navi drop row when Evil or DarkChip used) */
u32 RomRewardRowForEncounter(u32 baseRow, u8 encounterId, u16 karma,
                             u8 darkAttackUsed, u8 darkSupportUsed) {
    u8 bossIdx = RomBattleFindBossIndex(encounterId);

    if (bossIdx == 0xFFu || bossIdx == 0x14u || bossIdx == 0x15u) {
        return baseRow;
    }
    if (karma <= 0x01D5u || darkAttackUsed != 0u || darkSupportUsed != 0u) {
        return (u32)bossIdx + 0x100u;
    }
    return baseRow;
}
