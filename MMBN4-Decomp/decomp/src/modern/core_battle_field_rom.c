/*
 * core_battle_field_rom.c — ROM-traced battle panel crack/break, obstacle slots, and barriers
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s & code_01.s:
 *   0x08009AEC  BN4_PANEL_CRACK
 *   0x08009B50  BN4_PANEL_CRACK_IGNORE_METAL
 *   0x08009BAC  BN4_PANEL_BREAK_FREE
 *   0x08009BF0  BN4_PANEL_BREAK
 *   0x0800B230  BN4_OBSTACLE_ADD
 *   0x0800B272  BN4_OBSTACLE_REMOVE
 *   0x080185E0  BN4_BARRIER_KINDS (8 x {hp, auraThreshold, durationFrames})
 */

#include <string.h>
#include "modern_api.h"

/* 0x080185E0: BN4_BARRIER_KINDS */
static const struct RomBarrierSpec kRomBarrierKinds[8] = {
    {   0u,   0u, 0xFFFFu }, /* 0: None */
    {  10u,   0u, 0xFFFFu }, /* 1: Barrier */
    { 100u,   0u, 0xFFFFu }, /* 2: Barrier100 */
    { 200u,   0u, 0xFFFFu }, /* 3: Barrier200 */
    { 150u,   0u, 0xFFFFu }, /* 4: Barrier150 */
    {   1u,   0u, 0xFFFFu }, /* 5: BubbleWrap */
    {   1u, 200u, 0x0BB8u }, /* 6: LifeAura (3000 frames) */
    {   1u, 300u, 0x0BB8u }  /* 7: BassAura300 (3000 frames) */
};

/* 0x08009AEC / 0x08009B50: BN4_PANEL_CRACK (ignoreMetal=0 -> 0x08009AEC, 1 -> 0x08009B50) */
u32 RomPanelCrack(u8 *panelType, u32 *panelFlags, u8 ignoreMetal) {
    u32 f;

    if (!panelType || !panelFlags) {
        return 0u;
    }
    f = *panelFlags;
    if ((f & 0x10u) == 0u) {
        return 0u;
    }
    if (!ignoreMetal && (f & 0x00020000u) != 0u) {
        return 0u;
    }
    if ((f & 0x40u) == 0u) {
        f = ((f | 0x40u) & ~0x00023F0Fu) + 3u;
        *panelFlags = f;
        *panelType  = (u8)ROM_PANEL_CRACKED;
        return 1u;
    }
    if ((f & 0x0F8A0080u) != 0u) {
        return 0u;
    }
    f = (f & ~0x00023F5Fu) + 1u;
    *panelFlags = f;
    *panelType  = (u8)ROM_PANEL_BROKEN;
    return 1u;
}

/* 0x08009BAC: BN4_PANEL_BREAK_FREE */
u32 RomPanelBreakFree(u8 *panelType, u32 *panelFlags) {
    u32 f;

    if (!panelType || !panelFlags) {
        return 0u;
    }
    f = *panelFlags;
    if ((f & 0x10u) == 0u || (f & 0x00020000u) != 0u || (f & 0x0F8A0080u) != 0u) {
        return 0u;
    }
    *panelFlags = (f & ~0x00023F5Fu) + 1u;
    *panelType  = (u8)ROM_PANEL_BROKEN;
    return 1u;
}

/* 0x08009BF0: BN4_PANEL_BREAK (returns 1 if broken, 0 if cracked due to occupant or refused) */
u32 RomPanelBreak(u8 *panelType, u32 *panelFlags) {
    u32 f;

    if (!panelType || !panelFlags) {
        return 0u;
    }
    f = *panelFlags;
    if ((f & 0x10u) == 0u || (f & 0x00020000u) != 0u) {
        return 0u;
    }
    if ((f & 0x0F0A0080u) == 0u) {
        *panelFlags = (f & ~0x00023F5Fu) + 1u;
        *panelType  = (u8)ROM_PANEL_BROKEN;
        return 1u;
    }
    *panelFlags = ((f | 0x40u) & ~0x00023F0Fu) + 3u;
    *panelType  = (u8)ROM_PANEL_CRACKED;
    return 0u;
}

void RomObstacleRegistryClear(struct RomObstacleRegistry *reg) {
    if (!reg) {
        return;
    }
    memset(reg, 0, sizeof(*reg));
}

/* 0x0800B230: BN4_OBSTACLE_ADD (returns evicted obstacle pointer if a slot overflowed, else NULL) */
void *RomObstacleRegistryAdd(struct RomObstacleRegistry *reg, void *obj,
                             u32 side, u32 specialSlot) {
    void **base;

    if (!reg || side >= 2u) {
        return NULL;
    }
    base = &reg->slots[side * 3u];
    if (specialSlot == 0u) {
        if (base[0] == NULL) {
            base[0] = obj;
            return NULL;
        }
        if (base[1] == NULL) {
            base[1] = obj;
            return NULL;
        }
        {
            void *evicted = base[0];
            base[0] = base[1];
            base[1] = obj;
            return evicted;
        }
    } else {
        void *evicted = base[2];
        base[2] = obj;
        return evicted;
    }
}

/* 0x0800B272: BN4_OBSTACLE_REMOVE */
u32 RomObstacleRegistryRemove(struct RomObstacleRegistry *reg, const void *obj) {
    u32 i;
    u32 removed = 0u;

    if (!reg || !obj) {
        return 0u;
    }
    for (i = 0u; i < 6u; ++i) {
        if (reg->slots[i] == obj) {
            reg->slots[i] = NULL;
            removed += 1u;
        }
    }
    return removed;
}

/* 0x080185E0: BN4_BARRIER_KINDS lookup */
struct RomBarrierSpec RomBarrierGetSpec(u8 kind) {
    if (kind < 8u) {
        return kRomBarrierKinds[kind];
    }
    return kRomBarrierKinds[0];
}
