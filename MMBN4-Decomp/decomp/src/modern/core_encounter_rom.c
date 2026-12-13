/*
 * core_encounter_rom.c — ROM-traced Overworld/Net Random Encounter Engine
 *
 * Directly translated from MMBN4 US (RS/BM) code_09.s & code_01.s:
 *   0x080F5370  BN4_ENCOUNTER_CHECK  (step delta >= 0x40, class lookup, threshold/32 RNG,
 *                                     SneakRun HP-vs-record reset check; 0 CPSR flag callers)
 *   0x08018960  BN4_ENCOUNTER_CHANCE (17 x 8 thresholds out of 32; RS == BM)
 *   0x080189E8  BN4_ENCOUNTER_RATES  (22 groups 0x80..0x95 x 16 maps rate classes 0..7; RS == BM)
 */

#include "modern_api.h"

/* 0x08018960: 17 rows (min(steps >> 6, 16)) x 8 rate classes (RS == BM) */
static const u8 s_encounterChance[17][8] = {
    {  0u,  0u,  0u,  0u,  0u,  0u,  0u, 0u },
    {  0u,  0u,  0u,  0u,  0u,  0u,  0u, 0u },
    {  6u,  0u,  0u,  0u,  0u,  0u,  0u, 0u },
    {  7u,  1u,  0u,  0u,  0u,  0u,  0u, 0u },
    {  8u,  2u,  1u,  0u,  0u,  0u,  0u, 0u },
    {  9u,  3u,  2u,  1u,  0u,  0u,  0u, 0u },
    { 10u,  4u,  3u,  2u,  1u,  0u,  0u, 0u },
    { 11u,  5u,  4u,  3u,  2u,  0u,  0u, 0u },
    { 12u,  6u,  5u,  4u,  3u,  1u,  0u, 0u },
    { 13u,  8u,  6u,  5u,  4u,  2u,  0u, 0u },
    { 14u, 10u,  8u,  6u,  5u,  3u,  0u, 0u },
    { 15u, 12u, 10u,  8u,  6u,  4u,  0u, 0u },
    { 16u, 14u, 12u, 10u,  8u,  5u,  0u, 0u },
    { 18u, 16u, 14u, 12u, 10u,  6u,  0u, 0u },
    { 20u, 18u, 16u, 14u, 12u,  8u,  2u, 0u },
    { 26u, 20u, 18u, 16u, 14u, 10u,  6u, 0u },
    { 28u, 26u, 20u, 18u, 16u, 12u, 12u, 0u }
};

/* 0x080189E8: 22 net groups (0x80..0x95) x 16 maps (7 = no encounters; RS == BM) */
static const u8 s_encounterRates[22][16] = {
    { 6u, 6u, 5u, 5u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x80 */
    { 6u, 6u, 6u, 6u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x81 */
    { 6u, 6u, 6u, 6u, 6u, 5u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x82 */
    { 6u, 6u, 6u, 6u, 4u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x83 */
    { 6u, 6u, 6u, 6u, 6u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x84 */
    { 6u, 6u, 6u, 6u, 6u, 6u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x85 */
    { 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x86 */
    { 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x87 */
    { 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u }, /* 0x88 */
    { 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x89 */
    { 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x8A */
    { 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x8B */
    { 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 3u, 3u, 3u }, /* 0x8C */
    { 5u, 5u, 5u, 5u, 5u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x8D */
    { 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x8E */
    { 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u }, /* 0x8F */
    { 5u, 5u, 5u, 7u, 7u, 7u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u }, /* 0x90 */
    { 6u, 6u, 6u, 6u, 7u, 7u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u }, /* 0x91 */
    { 6u, 6u, 6u, 7u, 7u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u }, /* 0x92 */
    { 6u, 6u, 6u, 6u, 7u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u }, /* 0x93 */
    { 6u, 6u, 6u, 6u, 6u, 6u, 6u, 6u, 7u, 7u, 7u, 7u, 7u, 5u, 5u, 5u }, /* 0x94 */
    { 6u, 6u, 6u, 7u, 7u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u }  /* 0x95 */
};

/* 0x080189E8 lookup */
u8 RomEncounterGetRateClass(u8 mapGroup, u8 mapId) {
    if (mapGroup < 0x80u || mapGroup >= 0x96u || mapId >= 16u) {
        return 7u;
    }
    return s_encounterRates[mapGroup - 0x80u][mapId];
}

/* 0x08018960 lookup */
u8 RomEncounterGetThreshold(u16 stepCounter, u8 rateClass) {
    u32 row;

    if (rateClass >= 8u) {
        return 0u;
    }
    row = (u32)stepCounter >> 6;
    if (row > 16u) {
        row = 16u;
    }
    return s_encounterChance[row][rateClass];
}

/* 0x080F5370 step 9: level-vs-enemy check for SneakRun / counter reset */
u32 RomEncounterIsEnemyWeak(u16 baseMaxHp, u32 scaledBgOrMode) {
    return ((((u32)baseMaxHp + 4u) / 5u) > scaledBgOrMode) ? 1u : 0u;
}

/* 0x080F5370: BN4_ENCOUNTER_CHECK (returns 1 if encounter triggered, 0 otherwise) */
u32 RomEncounterCheckStep(struct RomEncounterStepState *st,
                          u8 mapGroup, u8 mapId,
                          u8 forceClass0Flag, u32 rngVal) {
    u8 rateClass;
    u8 threshold;

    if (!st || mapGroup < 0x80u) {
        return 0u;
    }
    if ((u16)(st->stepCounter - st->lastCheckStep) < 0x40u) {
        return 0u;
    }
    st->lastCheckStep = st->stepCounter;

    rateClass = RomEncounterGetRateClass(mapGroup, mapId);
    if (rateClass == 7u) {
        return 0u;
    }
    if (forceClass0Flag != 0u) {
        rateClass = 0u;
    }
    threshold = RomEncounterGetThreshold(st->stepCounter, rateClass);
    return ((rngVal & 0x1Fu) < (u32)threshold) ? 1u : 0u;
}
