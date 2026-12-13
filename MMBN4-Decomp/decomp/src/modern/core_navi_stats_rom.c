/*
 * core_navi_stats_rom.c — ROM-traced Per-Side Navi Battle Stats & Passive Flags
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s (0x0800D742..0x0800DB1C):
 *   0x0800D742..0x0800D82A  BN4_NAVI_BYTE_SIDE / BN4_NAVI_BYTE / BN4_NAVI_BYTE_SET (347 ROM callers)
 *   0x0800D8C2              BattleResetFormPassives (clears 0x08000001, applies Undershirt + passives)
 *   0x0800D906              BattleApplyNaviPassives (buster stats + AirShoes/FloatShoes/StatusGuard/SuperArmor)
 *   0x0800D98A              BattleStepFullSynchroAndUndershirt (FullSynchro aura flag +0x22 & Undershirt bit 1)
 *   0x0800DA26..0x0800DAF4  BattleApplySoulPassives (jump table 0x0800DA48 for naviId 0..12)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across all audited routines.
 */

#include <string.h>
#include "modern_api.h"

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

/* 0x0800D764 / 0x0800D7BA: SetNaviStat16 */
void RomNaviStatSetU16(struct RomNaviBattleStatsTable *tbl, u32 side, u32 offset, u16 val) {
    if (!tbl || side >= 2u || offset + 1u >= 0x40u) {
        return;
    }
    tbl->side[side][offset]      = (u8)(val & 0xFFu);
    tbl->side[side][offset + 1u] = (u8)((val >> 8) & 0xFFu);
}

/* 0x0800D77E / 0x0800D7A2 / 0x0800D7D8: GetNaviStat16 */
u16 RomNaviStatGetU16(const struct RomNaviBattleStatsTable *tbl, u32 side, u32 offset) {
    if (!tbl || side >= 2u || offset + 1u >= 0x40u) {
        return 0u;
    }
    return (u16)((u16)tbl->side[side][offset] | ((u16)tbl->side[side][offset + 1u] << 8));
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
            out->statusBits |= 0x00060000u;
            s[0x01u] = 1u;
            s[0x04u] = 1u;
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
