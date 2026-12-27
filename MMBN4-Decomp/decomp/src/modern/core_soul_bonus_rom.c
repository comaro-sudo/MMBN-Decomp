/*
 * core_soul_bonus_rom.c — ROM-traced Battle Player Lookup & DoubleSoul Chip Bonuses
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`):
 *   - 0x0800C43C  BattleApplyAutoBarrier3
 *   - 0x0800C456  BN4_FIND_PLAYER        (54 ROM callers)
 *   - 0x0800C47A  SoulChipSpecialBonus   (Thunder/Metal/Aqua Soul -> 0x8000)
 *   - 0x0800C4C4  SoulProtoSwordBonus    (ProtoSoul Sword -> 0x4000)
 *   - 0x0800C500  BattleIncSoulCounter
 *   - 0x0800C50A  BattleResetSoulCounter
 *
 * Register/CPSR contracts verified via mmbn-contract.exe:
 *   0 callers branch on CPSR flags for all 6 routines.
 */

#include "modern_api.h"

/* 0x0800C43C: if stat24 == 0x0F, sets barrierTimer18 = 3 and statusBits |= 2 */
u32 RomBattleApplyAutoBarrier3(u8 stat24, u16 *ioTimer18, u32 *ioStatusBits) {
    if (stat24 != 0x0Fu || !ioTimer18 || !ioStatusBits) {
        return 0u;
    }
    *ioTimer18 = 3u;
    *ioStatusBits |= 0x02u;
    return 1u;
}

/* 0x0800C456: BN4_FIND_PLAYER — returns playerActor if side==battleSide, else first non-NULL in opponents[0..2] */
void *RomBattleFindPlayer(u8 side,
                          u8 battleSide,
                          void *playerActor,
                          void *const opponents[3]) {
    u32 i;

    if ((side ^ battleSide) == 0u) {
        return playerActor;
    }
    if (!opponents) {
        return 0;
    }
    for (i = 0u; i < 3u; i++) {
        if (opponents[i] != 0) {
            return opponents[i];
        }
    }
    return 0;
}

/* 0x0800C47A: DoubleSoul chip special flag (0x8000 for Thunder/Metal/Aqua matching chip subkind) */
u32 RomSoulChipSpecialBonus(u8 chipSubKind07, u8 soulId) {
    if (soulId == 9u && (chipSubKind07 == 0x0Bu || chipSubKind07 == 0x0Cu)) {
        return 0x00008000u;
    }
    if (soulId == 11u && chipSubKind07 == 1u) {
        return 0x00008000u;
    }
    if (soulId == 7u && chipSubKind07 == 6u) {
        return 0x00008000u;
    }
    return 0u;
}

/* 0x0800C4C4: ProtoSoul Sword bonus flag (0x4000 when soul==6, flags09 has bit 1 & !bit 0, subkind 2 or 0xC) */
u32 RomSoulProtoSwordBonus(u8 chipSubKind07, u8 chipFlags09, u8 soulId) {
    if (soulId != 6u) {
        return 0u;
    }
    if ((chipFlags09 & 0x02u) == 0u || (chipFlags09 & 0x01u) != 0u) {
        return 0u;
    }
    if (chipSubKind07 == 0x0Cu || chipSubKind07 == 2u) {
        return 0x00004000u;
    }
    return 0u;
}

/* 0x0800C500 / 0x0800C50A */
void RomBattleIncSoulCounter(u32 *ioCounter) {
    if (ioCounter) {
        (*ioCounter)++;
    }
}

void RomBattleResetSoulCounter(u32 *ioCounter) {
    if (ioCounter) {
        *ioCounter = 0u;
    }
}

/* --- cprep14 B8: full 32-bit register Ex variants (keep u8 callers working) --- */

/* 0x0800C456: BN4_FIND_PLAYER — full 32-bit r0 side compare (`eors r1, r0`) */
void *RomBattleFindPlayerEx(u32 side,
                            u8 battleSide,
                            void *playerActor,
                            void *const opponents[3]) {
    u32 i;

    if ((side ^ (u32)battleSide) == 0u) {
        return playerActor;
    }
    if (!opponents) {
        return 0;
    }
    for (i = 0u; i < 3u; i++) {
        if (opponents[i] != 0) {
            return opponents[i];
        }
    }
    return 0;
}

/* 0x0800C47A: DoubleSoul chip special flag — full 32-bit soulId compare */
u32 RomSoulChipSpecialBonusEx(u8 chipSubKind07, u32 soulId) {
    if (soulId == 9u && (chipSubKind07 == 0x0Bu || chipSubKind07 == 0x0Cu)) {
        return 0x00008000u;
    }
    if (soulId == 11u && chipSubKind07 == 1u) {
        return 0x00008000u;
    }
    if (soulId == 7u && chipSubKind07 == 6u) {
        return 0x00008000u;
    }
    return 0u;
}

/* 0x0800C4C4: ProtoSoul Sword bonus flag — full 32-bit soulId compare */
u32 RomSoulProtoSwordBonusEx(u8 chipSubKind07, u8 chipFlags09, u32 soulId) {
    if (soulId != 6u) {
        return 0u;
    }
    if ((chipFlags09 & 0x02u) == 0u || (chipFlags09 & 0x01u) != 0u) {
        return 0u;
    }
    if (chipSubKind07 == 0x0Cu || chipSubKind07 == 2u) {
        return 0x00004000u;
    }
    return 0u;
}
