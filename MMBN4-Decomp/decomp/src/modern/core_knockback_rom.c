/*
 * core_knockback_rom.c — ROM-traced Knockback/Wind/Push Resolver & Panel Placement Checks
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`):
 *   - 0x0800B148  PanelCanPushTarget        (2/2 CPSR-flag callers: Z=1 when 0)
 *   - 0x0800B170  PanelCanPushTargetStrict  (2/2 CPSR-flag callers: Z=1 when 0)
 *   - 0x0800B198  PanelCanPushTargetAir     (2/2 CPSR-flag callers: Z=1 when 0)
 *   - 0x0800B1C0  BattleResolveKnockback    (dat_0800B218: RS == BM 7 x {dx, dy, maxDist})
 */

#include "modern_api.h"

struct RomKnockbackRow {
    s8 dx;
    s8 dy;
    u8 maxDist;
};

/* dat_0800B218: verified identical in RS & BM */
static const struct RomKnockbackRow sKnockbackTable[7] = {
    {  1,  0, 6u }, /* bit 2: Wind/Blow right (up to 6 panels) */
    { -1,  0, 6u }, /* bit 3: Fan/Pull left (up to 6 panels) */
    {  1,  0, 1u }, /* bit 4: Push right 1 panel */
    { -1,  0, 1u }, /* bit 5: Push left 1 panel */
    {  0, -1, 1u }, /* bit 6: Push up 1 panel */
    {  0,  1, 1u }, /* bit 7: Push down 1 panel */
    {  0,  0, 0u }  /* none */
};

/* 0x0800B148: PanelInBounds && PanelMatchesMasks(req=0x10, forbid=0x03880080) */
u32 RomPanelCanPushTarget(const u32 panelFlags[3][6], s32 col, s32 row) {
    if (!panelFlags || !RomPanelInBounds(col, row)) {
        return 0u;
    }
    return RomPanelMatchesMasks(panelFlags[row - 1][col - 1], 0x00000010u, 0x03880080u);
}

/* 0x0800B170: PanelInBounds && PanelMatchesMasks(req=0x10, forbid=0x0F880080) */
u32 RomPanelCanPushTargetStrict(const u32 panelFlags[3][6], s32 col, s32 row) {
    if (!panelFlags || !RomPanelInBounds(col, row)) {
        return 0u;
    }
    return RomPanelMatchesMasks(panelFlags[row - 1][col - 1], 0x00000010u, 0x0F880080u);
}

/* 0x0800B198: PanelInBounds && PanelMatchesMasks(req=0x10, forbid=0x03800000) */
u32 RomPanelCanPushTargetAir(const u32 panelFlags[3][6], s32 col, s32 row) {
    if (!panelFlags || !RomPanelInBounds(col, row)) {
        return 0u;
    }
    return RomPanelMatchesMasks(panelFlags[row - 1][col - 1], 0x00000010u, 0x03800000u);
}

/*
 * 0x0800B1C0: BattleResolveKnockback
 *   Combines hitsWord54 | hitsWord80:
 *     - (combined & 0x51000000) == 0 -> sign = -1
 *     - (combined & 0x51000000) != 0 && (combined & 0xA2000000) != 0 -> cancels to (0, 0, 0)
 *     - otherwise -> sign = +1
 *   Scans bits 2..7 of dirBits0D (lowest set bit selects row 0..5, else row 6).
 *   Returns (dx * sign, dy, maxDist) in outVec.
 */
void RomBattleResolveKnockback(u32 hitsWord54,
                               u32 hitsWord80,
                               u8 dirBits0D,
                               struct RomKnockbackVec *outVec) {
    u32 combined;
    s32 sign = 1;
    u32 bits;
    u32 idx = 0u;

    if (!outVec) {
        return;
    }
    outVec->dx = 0;
    outVec->dy = 0;
    outVec->maxDist = 0u;

    combined = hitsWord54 | hitsWord80;
    if ((combined & 0x51000000u) == 0u) {
        sign = -1;
    } else if ((combined & 0xA2000000u) != 0u) {
        return; /* opposing forces cancel */
    }

    bits = (u32)dirBits0D >> 2;
    while (idx < 6u) {
        if ((bits & 1u) != 0u) {
            break;
        }
        bits >>= 1;
        idx++;
    }
    outVec->dx = (s8)((s32)sKnockbackTable[idx].dx * sign);
    outVec->dy = sKnockbackTable[idx].dy;
    outVec->maxDist = sKnockbackTable[idx].maxDist;
}
