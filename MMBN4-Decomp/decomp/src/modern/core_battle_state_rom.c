#include "core_ewram_rom.h"

/*
 * core_battle_state_rom.c
 *
 * ROM-traced BattleState flags (+0x32), battle clock (+0x40), 12-byte
 * Story/Battle record lookup (BN4_STORY_BATTLE), pre-battle meta setup,
 * and per-side appear/action-lockout gates from MMBN4 (RS/BM):
 *   - 0x08007A74 (sub_08007A74): RomBattleFlagsSet (14 callers)
 *   - 0x08007A80 (sub_08007A80): RomBattleFlagsClear (10 callers)
 *   - 0x08007A8C (sub_08007A8C): RomBattleFlagsGet (32 callers)
 *   - 0x08007A94 / 7BEC / 7BF6:  RomBattleRecord12Get / BN4_STORY_BATTLE (5 callers)
 *   - 0x08007AA4 (sub_08007AA4): RomBattleInitMetaFromGameState (1 caller)
 *   - 0x08007BE4 (sub_08007BE4): RomBattleGetClock (20 callers)
 *   - 0x08007C00 (sub_08007C00): RomBattleIsNotFightingMode8 (1 caller)
 *   - 0x08007C20 (sub_08007C20): RomBattleSideCanAppear (10 callers)
 *   - 0x08007C3E (sub_08007C3E): RomBattleSideCanAct (6 callers)
 *
 * Total: 99 ROM callers, 0 CPSR-flag callers.
 */

/* sub_08007A74: BattleState[+0x32] |= mask */
void RomBattleFlagsSet(u16 *ioBattleFlags32, u16 mask)
{
    if (ioBattleFlags32) {
        *ioBattleFlags32 = (u16)(*ioBattleFlags32 | mask);
    }
}

/* sub_08007A80: BattleState[+0x32] &= ~mask */
void RomBattleFlagsClear(u16 *ioBattleFlags32, u16 mask)
{
    if (ioBattleFlags32) {
        *ioBattleFlags32 = (u16)(*ioBattleFlags32 & (u16)~mask);
    }
}

/* sub_08007A8C: read BattleState[+0x32] */
u16 RomBattleFlagsGet(const u16 *battleFlags32)
{
    return battleFlags32 ? *battleFlags32 : 0u;
}

/* sub_08007A94 / sub_08007BEC (BN4_STORY_BATTLE) / sub_08007BF6: 12-byte battle record lookup */
const struct RomBattleRecord12 *RomBattleRecord12Get(const struct RomBattleRecord12 *table,
                                                     u32 count,
                                                     u32 index)
{
    if (!table || index >= count) {
        return 0;
    }
    return &table[index];
}

/* sub_08007AA4: populate pre-battle meta & BattleState bg/bgm fields */
void RomBattleInitMetaFromGameState(struct RomBattleInitMeta *outMeta,
                                    u16 gsField20,
                                    u16 gsField22,
                                    u16 progressVal16,
                                    u8 gsBgmOverride0B,
                                    const struct RomBattleRecord12 *record)
{
    s32 tier;

    if (!outMeta) {
        return;
    }
    outMeta->metaField30 = gsField20;
    outMeta->metaField32 = gsField22;
    outMeta->metaField34 = progressVal16;
    tier = (s32)progressVal16 / 100;
    if (tier < 1) {
        tier = 1;
    }
    outMeta->metaTier25 = (u8)tier;
    outMeta->recordPtr3C = record;
    if (record) {
        outMeta->bgm0F = (gsBgmOverride0B == 0xFFu) ? record->bgm04 : gsBgmOverride0B;
        outMeta->bg06 = record->bg01;
    } else {
        outMeta->bgm0F = gsBgmOverride0B;
        outMeta->bg06 = 0u;
    }
}

/* sub_08007BE4: read BattleState[+0x40] */
u32 RomBattleGetClock(const u32 *battleClock40)
{
    return battleClock40 ? *battleClock40 : 0u;
}

/* sub_08007C00: returns 1 if mainMode != 8 or linkState01 == 2, else 0 */
u32 RomBattleIsNotFightingMode8(u8 mainMode00, u8 linkState01)
{
    if (mainMode00 != 8u || linkState01 == 2u) {
        return 1u;
    }
    return 0u;
}

/* sub_08007C20: test appearBits against bit 0x04 (side 0) or 0x08 (side != 0) */
u32 RomBattleSideCanAppear(u32 appearBits, u8 side)
{
    u32 mask = (side == 0u) ? 0x04u : 0x08u;
    return ((appearBits & mask) != 0u) ? 1u : 0u;
}

/* sub_08007C3E: returns 1 if side has no lockout timer (AI+0x3A == 0) AND can appear */
u32 RomBattleSideCanAct(u32 appearBits, u16 aiLockoutTimer3A, u8 side)
{
    if (aiLockoutTimer3A != 0u) {
        return 0u;
    }
    return RomBattleSideCanAppear(appearBits, side);
}

/* 0x08007A12 (RS == BM, cprep6 A3): returns 0 if [st+0x12]!=0 && [st+0x13]!=0 && [st+0x0B]==0, else 1 */
u32 RomBattleIsBlockedByState(const u8 *ewram, u32 slAddr)
{
    u32 st;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return 1u;
    }
    st = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(st, 0x14u, 4u)) {
        return 1u;
    }
    if (ew_r8(ewram, st + 0x12u) == 0u || ew_r8(ewram, st + 0x13u) == 0u || ew_r8(ewram, st + 0x0Bu) != 0u) {
        return 1u;
    }
    return 0u;
}

/* 0x08007E4E (RS == BM, cprep6 A5): returns 1 if !flag(0x1187) && [st+0x0F] >= 0x46 && [st+8] >= 0x0F */
u32 RomBattleCanShowAddButton(const u8 *ewram, u32 slAddr, u32 flagsBaseAddr)
{
    u32 st;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return 0u;
    }
    if (RomBattleIsDemoOrLockedFlag(ewram, flagsBaseAddr) != 0u) {
        return 0u;
    }
    st = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(st, 0x10u, 4u)) {
        return 0u;
    }
    if (ew_r8(ewram, st + 0x0Fu) < 0x46u || ew_r8(ewram, st + 8u) < 0x0Fu) {
        return 0u;
    }
    return 1u;
}
