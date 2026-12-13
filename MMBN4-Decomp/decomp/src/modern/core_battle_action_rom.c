#include "modern_api.h"

/*
 * core_battle_action_rom.c
 *
 * ROM-traced Battle Action / Attack-End state machine, AI request bitmask
 * helpers, and Navi palette version multipliers from MMBN4 (RS/BM):
 *   - 0x0800BFB6 (sub_0800BFB6): RomAiRequestsSet (11 callers)
 *   - 0x0800BFC0 (sub_0800BFC0): RomAiRequestsClear / BN4_AI_REQUESTS_CLEAR (15 callers)
 *   - 0x0800BFCA/D0 (sub_0800BFCA/D0): RomAiRequestsGet (17 callers)
 *   - 0x0800C9AC (sub_0800C9AC): RomBattleSetAction / BN4_SET_ACTION (186 callers)
 *   - 0x0800C9BA (sub_0800C9BA): RomBattleQueueAction7 (60 callers)
 *   - 0x0800C9FC (sub_0800C9FC): RomBattleChipAttackEnd / BN4_CHIP_ATTACK_END (65 callers)
 *   - 0x0800CA28 (sub_0800CA28): RomBattleAttackEnd / BN4_ATTACK_END (61 callers)
 *   - 0x0800CA4A (sub_0800CA4A): RomBattleAttackEndBare / BN4_ATTACK_END_BARE (4 callers)
 *   - 0x0800B950 (sub_0800B950): RomNaviPaletteIndex / BN4_NAVI_PALETTE (29 callers)
 *   - 0x0800B95E (sub_0800B95E): RomNaviPaletteIndexForPlayer (1 caller)
 *   - 0x0800B990 (sub_0800B990): RomNaviPaletteBaseStep (3 callers)
 *
 * Total: 452 ROM callers, 0 CPSR-flag callers.
 * Zero incrom blobs committed (BN4_NAVI_PALETTE_NUMBERS passed by caller).
 */

/* dat_0800B9AC (BN4_NAVI_PALETTE_VERSIONS): V1=0, V2=0, V3=0, SP=2, DS=3 */
static const u8 s_bn4_navi_pal_versions[5] = { 0u, 0u, 0u, 2u, 3u };

/* sub_0800BFB6: AI[+0x44] |= mask */
void RomAiRequestsSet(u32 *ioAiRequests, u32 mask)
{
    if (ioAiRequests) {
        *ioAiRequests |= mask;
    }
}

/* sub_0800BFC0 (BN4_AI_REQUESTS_CLEAR): AI[+0x44] &= ~mask */
void RomAiRequestsClear(u32 *ioAiRequests, u32 mask)
{
    if (ioAiRequests) {
        *ioAiRequests &= ~mask;
    }
}

/* sub_0800BFCA / sub_0800BFD0: read AI[+0x44] */
u32 RomAiRequestsGet(const u32 *aiRequests)
{
    return aiRequests ? *aiRequests : 0u;
}

/* sub_0800C9AC (BN4_SET_ACTION): set actor curAction09, zero subState0A & atkVars->state00 */
void RomBattleSetAction(struct RomBattleActionState *act, u8 action)
{
    if (!act) {
        return;
    }
    act->curAction09 = action;
    act->subState0A = 0u;
    act->atkState00 = 0u;
}

/* sub_0800C9BA: store action-7 params (+0x16, +0x17, +0x18) and transition to action 7 */
void RomBattleQueueAction7(struct RomBattleActionState *act, u8 p0, u8 p1, u16 p2)
{
    if (!act) {
        return;
    }
    act->atkParam16 = p0;
    act->atkParam17 = p1;
    act->atkParam18 = p2;
    RomBattleSetAction(act, 7u);
}

/* sub_0800C9FC (BN4_CHIP_ATTACK_END): clear AI requests 0x3F, copy atkLockout05 -> aiTimer3A,
 * clear attack-end fields (sub_0800BDAA), clear status bit 22 (0x00400000), return to action 6. */
void RomBattleChipAttackEnd(struct RomBattleActionState *act,
                            u32 *ioAiRequests,
                            u16 *ioAiTimer3A,
                            u32 *ioStatusBits)
{
    if (!act) {
        return;
    }
    RomAiRequestsClear(ioAiRequests, 0x3Fu);
    if (ioAiTimer3A) {
        *ioAiTimer3A = (u16)act->atkLockout05;
    }
    act->aiField09 = 0u;
    act->aiField0A = 0u;
    act->aiField30 = 0u;
    act->aiField0B = 0u;
    act->aiField32 = 0u;
    if (ioStatusBits) {
        *ioStatusBits &= ~(1u << 22);
    }
    act->actorFlag10 = 0u;
    act->curAction09 = 6u;
    act->atkState00 = 0u;
}

/* sub_0800CA28 (BN4_ATTACK_END): same as ChipAttackEnd without copying atkLockout05 */
void RomBattleAttackEnd(struct RomBattleActionState *act,
                        u32 *ioAiRequests,
                        u32 *ioStatusBits)
{
    if (!act) {
        return;
    }
    RomAiRequestsClear(ioAiRequests, 0x3Fu);
    act->aiField09 = 0u;
    act->aiField0A = 0u;
    act->aiField30 = 0u;
    act->aiField0B = 0u;
    act->aiField32 = 0u;
    if (ioStatusBits) {
        *ioStatusBits &= ~(1u << 22);
    }
    act->actorFlag10 = 0u;
    act->curAction09 = 6u;
    act->atkState00 = 0u;
}

/* sub_0800CA4A (BN4_ATTACK_END_BARE): bare return to action 6 */
void RomBattleAttackEndBare(struct RomBattleActionState *act)
{
    if (!act) {
        return;
    }
    act->actorFlag10 = 0u;
    act->curAction09 = 6u;
    act->atkState00 = 0u;
}

/* sub_0800B950 (BN4_NAVI_PALETTE): naviPaletteNumbers[naviNum] * versionMult[version] */
u32 RomNaviPaletteIndex(u8 naviNum,
                        u8 version,
                        const u8 *naviPaletteNumbers,
                        u32 tableLen)
{
    u32 mult;
    if (!naviPaletteNumbers || (u32)naviNum >= tableLen) {
        return 0u;
    }
    mult = (version < 5u) ? (u32)s_bn4_navi_pal_versions[version] : 0u;
    return (u32)naviPaletteNumbers[naviNum] * mult;
}

/* sub_0800B95E: player Navi palette index (0 in special mode, else version 4 if stat26==1 else 0) */
u32 RomNaviPaletteIndexForPlayer(u8 inSpecialMode,
                                 u8 naviStat23,
                                 u8 naviStat26,
                                 const u8 *naviPaletteNumbers,
                                 u32 tableLen)
{
    u8 verIdx;
    if (inSpecialMode != 0u) {
        return 0u;
    }
    verIdx = (naviStat26 == 1u) ? 4u : 0u;
    return RomNaviPaletteIndex(naviStat23, verIdx, naviPaletteNumbers, tableLen);
}

/* sub_0800B990: base palette step (naviPaletteNumbers[naviStat23] * 1) */
u32 RomNaviPaletteBaseStep(u8 naviStat23,
                           const u8 *naviPaletteNumbers,
                           u32 tableLen)
{
    if (!naviPaletteNumbers || (u32)naviStat23 >= tableLen) {
        return 0u;
    }
    return (u32)naviPaletteNumbers[naviStat23];
}
