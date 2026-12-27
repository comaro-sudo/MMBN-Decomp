/*
 * core_navi_pal_rom.c — ROM-traced MegaMan Karma/Color Palette & Side-Slot Address Helpers
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`, 0x0800BFD6..0x0800C078):
 *   - 0x0800BFD6  BattleCurrentQueuedChip  (5 callers; reads u16 at queue[2 + 2*idx])
 *   - 0x0800BFEA  BattleChipQueueAddr      (26 callers; 0x02035CB0 + side * 0x50)
 *   - 0x0800BFF4  BN4_AI_OF_SIDE           (26 callers; 0x02035B20 + side * 0xC0)
 *   - 0x0800BFFE  NaviGetPaletteIndex      (13 callers; karma + NaviCust color*5)
 *   - 0x0800C052  KarmaToPaletteIndex      (2 callers; >=1000->4, >=500->0, >=470->3, <470->2)
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 5 routines.
 */

#include "modern_api.h"

/* 0x0800BFEA: GBA EWRAM address of side's 0x50-byte chip queue (full u32 r0) */
u32 RomBattleChipQueueAddr(u32 side) {
    return 0x02035CB0u + side * 0x50u;
}

/* 0x0800BFF4: BN4_AI_OF_SIDE — GBA EWRAM address of side's 0xC0-byte AI struct (full u32 r0) */
u32 RomBattleAiAddrOfSide(u32 side) {
    return 0x02035B20u + side * 0xC0u;
}

/* 0x0800BFD6: reads current queued chip u16 from 0x50-byte queue buffer */
u16 RomBattleCurrentQueuedChip(const u8 queueBuf[0x50]) {
    u32 idx;
    u32 off;

    if (!queueBuf) {
        return 0xFFFFu;
    }
    idx = (u32)queueBuf[0];
    off = 2u + idx * 2u;
    if (off + 2u > 0x50u) {
        return 0xFFFFu;
    }
    return (u16)((u16)queueBuf[off] | ((u16)queueBuf[off + 1u] << 8));
}

/* 0x0800BFD6 (cprep25 A4): EWRAM-bounded variant — reads [qAddr + 2 + 2*idx] past 0x50 just like asm. */
u16 RomGbaBattleCurrentQueuedChipEx(const u8 *ewram, u32 side) {
    u32 qAddr, idx, off;
    if (!ewram) {
        return 0xFFFFu;
    }
    qAddr = RomBattleChipQueueAddr(side);
    if (qAddr < 0x02000000u || qAddr >= 0x02040000u) {
        return 0xFFFFu;
    }
    idx = (u32)ewram[qAddr - 0x02000000u];
    off = 2u + (idx << 1);
    if (qAddr + off < 0x02000000u || qAddr + off + 2u > 0x02040000u) {
        return 0xFFFFu;
    }
    return (u16)((u16)ewram[(qAddr + off) - 0x02000000u] |
                 ((u16)ewram[(qAddr + off + 1u) - 0x02000000u] << 8));
}

/* 0x0800C052: maps MegaMan karma (0..1000+) to base palette index (4/0/3/2) */
u32 RomKarmaToPaletteIndex(s32 karma) {
    if (karma >= 1000) {
        return 4u; /* Light / Shiny */
    }
    if (karma >= 500) {
        return 0u; /* Normal */
    }
    if (karma >= 470) {
        return 3u; /* Dark-tinted */
    }
    return 2u; /* Full Dark */
}

/*
 * 0x0800BFFE: computes MegaMan's non-Soul palette index (when soulId == 0):
 *   - altFlag != 0 || stat24 == 0x0F -> base = 1
 *   - else if stat24 != 0            -> returns 0 immediately (no color*5)
 *   - else if stat00 == 0xFF         -> base = 4
 *   - else                           -> base = RomKarmaToPaletteIndex(karma)
 *   Result = base + naviColorStat27 * 5.
 */
u32 RomNaviGetBasePaletteIndex(u8 altFlag,
                               u8 stat24,
                               u8 stat00,
                               s32 karma,
                               u8 naviColorStat27) {
    u32 pal = 1u;

    if (altFlag == 0u && stat24 != 0x0Fu) {
        if (stat24 != 0u) {
            return 0u;
        }
        if (stat00 == 0xFFu) {
            pal = 4u;
        } else {
            pal = RomKarmaToPaletteIndex(karma);
        }
    }
    return pal + (u32)naviColorStat27 * 5u;
}
