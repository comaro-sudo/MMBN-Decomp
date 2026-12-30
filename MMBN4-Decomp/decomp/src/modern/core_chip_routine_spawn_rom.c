/*
 * Chip-routine kind-4 spawn wrappers (table BN4_CHIP_ROUTINES 0x080220E0; 71 addresses:
 * 69 identical common wrappers + 2 variants RS 0x080E5516 & RS 0x080E57D8).
 * BM address = RS + 0x0C for all 71 functions.
 * EWRAM-only, ROM-traced C with callback forms for all composites.
 */
#include "core_ewram_rom.h"

struct ChipRoutineSpawnEntry {
    u32 rsAddr;
    u8  typeId;
};

static const struct ChipRoutineSpawnEntry kChipRoutineSpawns[69] = {
    { 0x080E206Cu, 0x03u }, { 0x080E2C02u, 0x0Bu }, { 0x080E2FC8u, 0x0Du },
    { 0x080E309Au, 0x0Eu }, { 0x080E31C4u, 0x0Fu }, { 0x080E3304u, 0x10u },
    { 0x080E3936u, 0x15u }, { 0x080E3A74u, 0x16u }, { 0x080E3B96u, 0x18u },
    { 0x080E3FE4u, 0x1Cu }, { 0x080E45F6u, 0x20u }, { 0x080E4728u, 0x21u },
    { 0x080E4814u, 0x22u }, { 0x080E49DCu, 0x23u }, { 0x080E4B60u, 0x25u },
    { 0x080E4C16u, 0x26u }, { 0x080E4CA6u, 0x27u }, { 0x080E50AEu, 0x29u },
    { 0x080E514Eu, 0x2Au }, { 0x080E5878u, 0x30u }, { 0x080E5BD2u, 0x32u },
    { 0x080E5C6Cu, 0x33u }, { 0x080E5D78u, 0x34u }, { 0x080E5FBAu, 0x36u },
    { 0x080E612Cu, 0x37u }, { 0x080E629Cu, 0x39u }, { 0x080E63FCu, 0x3Bu },
    { 0x080E64DAu, 0x3Du }, { 0x080E666Cu, 0x3Fu }, { 0x080E6B22u, 0x42u },
    { 0x080E6F70u, 0x46u }, { 0x080E72ECu, 0x49u }, { 0x080E73B8u, 0x4Au },
    { 0x080E77C4u, 0x4Du }, { 0x080E7A58u, 0x4Fu }, { 0x080E7C58u, 0x50u },
    { 0x080E7F5Eu, 0x52u }, { 0x080E80CAu, 0x54u }, { 0x080E825Eu, 0x56u },
    { 0x080E8472u, 0x58u }, { 0x080E8510u, 0x59u }, { 0x080E863Au, 0x5Au },
    { 0x080E8760u, 0x5Bu }, { 0x080E8998u, 0x5Cu }, { 0x080E8ADAu, 0x5Du },
    { 0x080E8B84u, 0x5Eu }, { 0x080E8C56u, 0x5Fu }, { 0x080E90AAu, 0x63u },
    { 0x080E91DCu, 0x64u }, { 0x080E94AAu, 0x66u }, { 0x080E954Au, 0x67u },
    { 0x080E96EAu, 0x68u }, { 0x080E9816u, 0x69u }, { 0x080E98BCu, 0x6Au },
    { 0x080E9ABCu, 0x6Du }, { 0x080E9CD4u, 0x6Fu }, { 0x080E9E8Au, 0x70u },
    { 0x080EA118u, 0x72u }, { 0x080EA4A6u, 0x75u }, { 0x080EA576u, 0x76u },
    { 0x080EA646u, 0x77u }, { 0x080EA722u, 0x78u }, { 0x080EA876u, 0x79u },
    { 0x080EAA64u, 0x7Au }, { 0x080EAB36u, 0x7Bu }, { 0x080EABD6u, 0x7Cu },
    { 0x080EAC76u, 0x7Eu }, { 0x080EAD2Eu, 0x7Fu }, { 0x080EADD2u, 0x80u }
};

u32 RomGbaChipRoutineSpawnLookupType(u32 addr, u8 isBlueMoon, u8 *outType) {
    u32 rsAddr = (addr & ~1u) - (isBlueMoon ? 0xCu : 0u);
    u32 i;
    for (i = 0u; i < 69u; i++) {
        if (kChipRoutineSpawns[i].rsAddr == rsAddr) {
            if (outType) {
                *outType = kChipRoutineSpawns[i].typeId;
            }
            return 1u;
        }
    }
    return 0u;
}

/*
 * Common body for all 69 wrappers (model: RS 0x080E206C / BM 0x080E2078, type=3).
 * Asm pushes {r0, r1, r2, r5}, calls BN4_SPAWN_4(type) which returns obj in r5,
 * copies r5 -> r0 (setting Z), pops {r1, r2, r3, r5}, and if obj != 0 stores:
 *   [obj+0x12] = r0, [obj+0x13] = r1, [obj+0x17] = r2,
 *   [obj+0x4C] = r5, [obj+0x16] = [r5+0x16], [obj+0x2C] = r6, [obj+0x30] = r7.
 * Returns obj in r0 (0 on spawn failure).
 */
u32 RomGbaChipRoutineSpawnCb(u8 *ewram, u8 type,
                             u32 r0, u32 r1, u32 r2, u32 r5, u32 r6, u32 r7,
                             const struct RomGbaChipRoutineSpawnCalls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnKind4 || !ew_ok(r5, 0x17u, 1u)) {
        return 0u;
    }
    obj = calls->spawnKind4(ctx, (u32)type);
    if (obj == 0u || !ew_ok(obj, 0x50u, 4u)) {
        return obj;
    }
    ew_w8(ewram, obj + 0x12u, r0 & 0xFFu);
    ew_w8(ewram, obj + 0x13u, r1 & 0xFFu);
    ew_w8(ewram, obj + 0x17u, r2 & 0xFFu);
    ew_w32(ewram, obj + 0x4Cu, r5);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
    ew_w32(ewram, obj + 0x2Cu, r6);
    ew_w32(ewram, obj + 0x30u, r7);
    return obj;
}

u32 RomGbaChipRoutineSpawnByAddrCb(u8 *ewram, u32 addr, u8 isBlueMoon,
                                   u32 r0, u32 r1, u32 r2, u32 r5, u32 r6, u32 r7,
                                   const struct RomGbaChipRoutineSpawnCalls *calls, void *ctx,
                                   u32 *outObj) {
    u8 type = 0u;
    u32 obj;
    if (!RomGbaChipRoutineSpawnLookupType(addr, isBlueMoon, &type)) {
        return 0u;
    }
    obj = RomGbaChipRoutineSpawnCb(ewram, type, r0, r1, r2, r5, r6, r7, calls, ctx);
    if (outObj) {
        *outObj = obj;
    }
    return 1u;
}

/*
 * RS 0x080E5516 / BM 0x080E5522: variant checking BN4_TIME_STOP and opponent chip 0x93.
 * Returns spawned object in r0 (0 on failure).
 */
u32 RomGbaChipRoutineSpawnDarkCheckCb(u8 *ewram,
                                      u32 r0, u32 r1, u32 r2, u32 r5, u32 r6, u32 r7,
                                      const struct RomGbaChipRoutineSpawnDarkCheckCalls *calls,
                                      void *ctx) {
    u32 timeStop = 0u;
    u32 otherChip = 0u;
    if (!ewram || !calls || !ew_ok(r5, 0x17u, 1u)) {
        return 0u;
    }
    if (calls->isTimeStop) {
        timeStop = calls->isTimeStop(ctx);
    }
    if (timeStop == 0u) {
        u32 oppSide = ew_r8(ewram, r5 + 0x16u) ^ 1u;
        if (calls->getSideChip) {
            otherChip = calls->getSideChip(ctx, oppSide);
        }
        if (otherChip == 0x93u) {
            u32 obj = 0u;
            u32 newR6 = (r6 >> 1) * 3u;
            if (calls->panelAction) {
                calls->panelAction(ctx, ew_r8(ewram, r5 + 0x12u), ew_r8(ewram, r5 + 0x13u));
            }
            if (calls->clearSideChip) {
                calls->clearSideChip(ctx, ew_r8(ewram, r5 + 0x16u) ^ 1u);
            }
            if (calls->spawnDarkAlt) {
                obj = calls->spawnDarkAlt(ctx, r0, r1, 0u, r5, newR6, 0x93u);
            }
            if (calls->registerTimeFreeze) {
                calls->registerTimeFreeze(ctx, ew_r8(ewram, r5 + 0x16u), 1u, obj);
            }
            return obj;
        }
    }
    {
        struct RomGbaChipRoutineSpawnCalls sc;
        sc.spawnKind4 = calls->spawnKind4;
        return RomGbaChipRoutineSpawnCb(ewram, 0x2Du, r0, r1, r2, r5, r6, r7, &sc, ctx);
    }
}

/*
 * RS 0x080E57D8 / BM 0x080E57E4: type 0x2F, common body without +0x12/+0x13 panel stores.
 * Live input stored at [obj+0x17] is r2 (pushed in {r0,r1,r2,r5}, popped as r3).
 * Returns spawned object in r0 (0 on failure).
 */
u32 RomGbaChipRoutineSpawnNoPanelCb(u8 *ewram,
                                    u32 r2, u32 r5, u32 r6, u32 r7,
                                    const struct RomGbaChipRoutineSpawnCalls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnKind4 || !ew_ok(r5, 0x17u, 1u)) {
        return 0u;
    }
    obj = calls->spawnKind4(ctx, 0x2Fu);
    if (obj == 0u || !ew_ok(obj, 0x50u, 4u)) {
        return obj;
    }
    ew_w8(ewram, obj + 0x17u, r2 & 0xFFu);
    ew_w32(ewram, obj + 0x4Cu, r5);
    ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
    ew_w32(ewram, obj + 0x2Cu, r6);
    ew_w32(ewram, obj + 0x30u, r7);
    return obj;
}
