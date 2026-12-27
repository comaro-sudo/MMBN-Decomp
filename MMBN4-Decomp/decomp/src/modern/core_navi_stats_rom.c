/*
 * core_navi_stats_rom.c — ROM-traced Per-Side Navi Battle Stats & Passive Flags
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s (0x0800D742..0x0800DB1C):
 *   0x0800D742..0x0800D82A  BN4_NAVI_BYTE_SIDE / BN4_NAVI_BYTE / BN4_NAVI_BYTE_SET (347 ROM callers)
 *                           Note: 0x0800D742 uses BN4_BATTLE_NAVI (0x0203BEC0), 0x0800D7A2 uses
 *                           [sl+0x78], and 0x0800D74C/0x0800D82A read a second 2x0x40 stats table
 *                           at 0x0203BCC0 (cprep4 B6).
 *   0x0800D8C2              BattleResetFormPassives (clears 0x08000001, applies Undershirt + passives)
 *   0x0800D906              BattleApplyNaviPassives (buster stats + AirShoes/FloatShoes/StatusGuard/SuperArmor)
 *   0x0800D98A              BattleStepFullSynchroAndUndershirt (FullSynchro aura flag +0x22 & Undershirt bit 1)
 *   0x0800DA26..0x0800DAF4  BattleApplySoulPassives (jump table 0x0800DA48 for naviId 0..12)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across all audited routines.
 */

#include <string.h>
#include "core_ewram_rom.h"

void RomNaviBattleStatsClear(struct RomNaviBattleStatsTable *tbl) {
    if (!tbl) {
        return;
    }
    memset(tbl->side, 0, sizeof(tbl->side));
}

/* 0x0800D756 / 0x0800D7AA: BN4_NAVI_BYTE_SET */
void RomNaviStatSetU8(struct RomNaviBattleStatsTable *tbl, u32 side, u32 offset, u8 val) {
    if (!tbl || side >= 2u || offset >= 0x40u) {
        return;
    }
    tbl->side[side][offset] = val;
}

/* 0x0800D772 / 0x0800D7CA: BN4_NAVI_BYTE_SIDE / BN4_NAVI_BYTE */
u8 RomNaviStatGetU8(const struct RomNaviBattleStatsTable *tbl, u32 side, u32 offset) {
    if (!tbl || side >= 2u || offset >= 0x40u) {
        return 0u;
    }
    return tbl->side[side][offset];
}

/* 0x0800D764 / 0x0800D7BA: SetNaviStat16 (ARM7TDMI strh aligns odd offsets down to offset & ~1) */
void RomNaviStatSetU16(struct RomNaviBattleStatsTable *tbl, u32 side, u32 offset, u16 val) {
    u32 aligned = offset & ~1u;
    if (!tbl || side >= 2u || aligned + 1u >= 0x40u) {
        return;
    }
    tbl->side[side][aligned]      = (u8)(val & 0xFFu);
    tbl->side[side][aligned + 1u] = (u8)((val >> 8) & 0xFFu);
}

/* 0x0800D77E / 0x0800D7A2 / 0x0800D7D8: GetNaviStat16 (ARM7TDMI ldrh rotates on odd offset) */
u32 RomNaviStatGetU16(const struct RomNaviBattleStatsTable *tbl, u32 side, u32 offset) {
    u32 aligned = offset & ~1u;
    u16 hw;
    if (!tbl || side >= 2u || aligned + 1u >= 0x40u) {
        return 0u;
    }
    hw = (u16)((u16)tbl->side[side][aligned] | ((u16)tbl->side[side][aligned + 1u] << 8));
    if ((offset & 1u) != 0u) {
        return (((u32)(hw & 0xFFu)) << 24) | ((u32)hw >> 8);
    }
    return (u32)hw;
}

/* GBA-EWRAM Navi stat accessors (cprep4 B1/B2): accept any side/offset and match ARM7TDMI ldrh/strh */
u32 RomGbaNaviStatAddr(u32 tableBaseAddr, u32 side, u32 offset) {
    return tableBaseAddr + side * 0x40u + offset;
}

u8 RomGbaNaviStatGetU8(const u8 *ewram, u32 tableBaseAddr, u32 side, u32 offset) {
    u32 addr = RomGbaNaviStatAddr(tableBaseAddr, side, offset);
    if (!ewram || !ew_ok(addr, 1u, 1u)) {
        return 0u;
    }
    return ew_r8(ewram, addr);
}

void RomGbaNaviStatSetU8(u8 *ewram, u32 tableBaseAddr, u32 side, u32 offset, u8 val) {
    u32 addr = RomGbaNaviStatAddr(tableBaseAddr, side, offset);
    if (!ewram || !ew_ok(addr, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, addr, val);
}

u32 RomGbaNaviStatGetU16(const u8 *ewram, u32 tableBaseAddr, u32 side, u32 offset) {
    u32 addr = RomGbaNaviStatAddr(tableBaseAddr, side, offset);
    u32 aligned = addr & ~1u;
    u16 hw;
    if (!ewram || !ew_ok(aligned, 2u, 2u)) {
        return 0u;
    }
    hw = ew_r16(ewram, aligned);
    if ((addr & 1u) != 0u) {
        return (((u32)(hw & 0xFFu)) << 24) | ((u32)hw >> 8);
    }
    return (u32)hw;
}

void RomGbaNaviStatSetU16(u8 *ewram, u32 tableBaseAddr, u32 side, u32 offset, u16 val) {
    u32 addr = RomGbaNaviStatAddr(tableBaseAddr, side, offset);
    u32 aligned = addr & ~1u;
    if (!ewram || !ew_ok(aligned, 2u, 2u)) {
        return;
    }
    ew_w16(ewram, aligned, val);
}

static void apply_passives_core(const u8 s[0x40], struct RomNaviPassiveOut *out) {
    out->busterAtk = s[0x0Au];
    out->busterSpd = s[0x0Bu];
    out->busterChg = s[0x0Cu];

    if (s[0x02u] != 0u) {
        out->statusBits |= 0x00000020u; /* AirShoes */
        out->collRegion  = 0x10u;
    } else {
        out->statusBits &= ~0x00000020u;
        out->collRegion  = 0x01u;
    }

    if (s[0x03u] != 0u) {
        out->statusBits |= 0x00000010u; /* FloatShoes */
    } else {
        out->statusBits &= ~0x00000010u;
    }

    out->statusBits |= 0x02000000u;

    if (s[0x04u] != 0u) {
        out->statusBits |= 0x00040000u; /* StatusGuard */
    } else {
        out->statusBits &= ~0x00040000u;
    }

    if (s[0x01u] != 0u) {
        out->statusBits |= 0x00020000u; /* SuperArmor */
    } else {
        out->statusBits &= ~0x00020000u;
    }
}

/* 0x0800D906: BattleApplyNaviPassives */
void RomBattleApplyNaviPassives(const struct RomNaviBattleStatsTable *tbl, u32 side,
                                struct RomNaviPassiveOut *out) {
    if (!tbl || !out || side >= 2u) {
        return;
    }
    apply_passives_core(tbl->side[side], out);
}

/* 0x0800D8C2: BattleResetFormPassives */
void RomBattleResetFormPassives(const struct RomNaviBattleStatsTable *tbl, u32 side,
                                struct RomNaviPassiveOut *out) {
    const u8 *s;

    if (!tbl || !out || side >= 2u) {
        return;
    }
    s = tbl->side[side];
    out->statusBits &= ~0x08000001u;
    if (s[0x28u] == 1u) {
        out->statusBits |= 0x00000001u; /* Undershirt */
    }
    apply_passives_core(s, out);
}

/* 0x0800D98A: BattleStepFullSynchroAndUndershirt (returns 1 if aura should be active) */
u32 RomBattleStepFullSynchroAndUndershirt(struct RomNaviBattleStatsTable *tbl, u32 side,
                                          u8 subState, u16 hp, u16 angerTimer,
                                          u32 *statusBits) {
    u8 *s;
    u32 aura = 0u;

    if (!tbl || side >= 2u) {
        return 0u;
    }
    s = tbl->side[side];
    if (hp == 0u) {
        return 0u;
    }
    if (s[0x23u] == 0u && s[0x24u] == 0u && subState == 0u &&
        RomBattleGetEmotion(s[0x00u], s[0x24u], angerTimer) == ROM_EMOTION_FULL_SYNCHRO) {
        s[0x22u] = 1u;
        aura = 1u;
    } else {
        s[0x22u] = 0u;
    }
    if (s[0x28u] != 0u && statusBits) {
        *statusBits |= 0x00000001u;
    }
    return aura;
}

/* 0x0800DA9A (RS == BM, cprep5 B1): standalone GutsSoul passive (SuperArmor + StatusGuard) */
void RomBattleApplySoulPassives02(struct RomNaviBattleStatsTable *tbl, u32 side,
                                  struct RomNaviPassiveOut *out) {
    u8 *s;
    if (!tbl || !out || side >= 2u) {
        return;
    }
    s = tbl->side[side];
    out->statusBits |= 0x00060000u;
    s[0x01u] = 1u;
    s[0x04u] = 1u;
}

/* 0x0800DA9A (GBA-EWRAM form, cprep5 B1): sets [coll+0x64] |= 0x60000 and NaviStat[side][1,4] = 1 */
void RomGbaApplySoulPassives02(u8 *ewram, u32 actorAddr) {
    u32 coll, side;
    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) {
        return;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll + 0x64u, 4u, 4u)) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) | 0x00060000u);
    }
    side = (u32)ew_r8(ewram, actorAddr + 0x16u);
    RomGbaNaviStatSetU8(ewram, 0x0203BEC0u, side, 1u, 1u);
    RomGbaNaviStatSetU8(ewram, 0x0203BEC0u, side, 4u, 1u);
}

/* 0x0800DA26..0x0800DAF4: BattleApplySoulPassives (jump table 0x0800DA48) */
void RomBattleApplySoulPassives(struct RomNaviBattleStatsTable *tbl, u32 side,
                                struct RomNaviPassiveOut *out) {
    u8 *s;
    u8 naviId;

    if (!tbl || !out || side >= 2u) {
        return;
    }
    s = tbl->side[side];
    out->statusBits &= ~0x00020000u;
    naviId = s[0x23u];

    switch (naviId) {
        case 1u: /* 0x0800DA7E: AirShoes */
            out->statusBits |= 0x00000020u;
            out->collRegion  = 0x10u;
            s[0x02u] = 1u;
            break;
        case 2u: /* 0x0800DA9A: SuperArmor + StatusGuard */
            RomBattleApplySoulPassives02(tbl, side, out);
            break;
        case 3u: /* 0x0800DAB4: AirShoes + FloatShoes */
            out->statusBits |= 0x00000030u;
            out->collRegion  = 0x10u;
            s[0x02u] = 1u;
            s[0x03u] = 1u;
            break;
        case 9u: /* 0x0800DAD8: SuperArmor + AirShoes */
            out->statusBits |= 0x00020020u;
            out->collRegion  = 0x10u;
            s[0x01u] = 1u;
            s[0x02u] = 1u;
            break;
        default: /* 0x0800DA7C: no-op */
            break;
    }
}
