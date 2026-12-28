#include "core_ewram_rom.h"

/*
 * core_effect_spawn_rom.c
 *
 * ROM-traced C for code_08.s effect & kind-4 spawners (cprep57 Part B):
 *   - 0x080E18EE RS / 0x080E18FA BM: BN4_SPAWN_EFFECT (calls BN4_SPAWN_4 with r0=0, r4=effectId)
 *   - 0x080E9988 RS / 0x080E9994 BM: sub_080E9988     (calls BN4_SPAWN_4 with r0=0x6B, stores parent at [obj+0x4C])
 *
 * Both provide a plain form (calling Part A's RomGbaSpawn4 directly) and a
 * callback form (for hooking BN4_SPAWN_4 independently).
 */

/* 0x080E18EE RS / 0x080E18FA BM: BN4_SPAWN_EFFECT (callback form).
 * Note: BN4_EFFECTS (RS 0x080E1698) is dispatched later by the kind-4 object runner
 * using [obj + 4] (params[4] = effectId); 0x080E18EE itself only calls BN4_SPAWN_4(0, x, y, z, effectId). */
u32 RomGbaSpawnEffectCb(u32 x, u32 y, u32 z, u32 effectId,
                        u32 (*spawn4Fn)(void *ctx, const u32 params[5]), void *ctx)
{
    u32 params[5];
    params[0] = 0u;
    params[1] = x;
    params[2] = y;
    params[3] = z;
    params[4] = effectId;
    return spawn4Fn ? spawn4Fn(ctx, params) : 0u;
}

/* 0x080E18EE RS / 0x080E18FA BM: BN4_SPAWN_EFFECT (plain form calling RomGbaSpawn4). */
u32 RomGbaSpawnEffect(u8 *ewram, const struct RomGbaObjPool *pool4,
                      u32 x, u32 y, u32 z, u32 effectId)
{
    u32 params[5];
    params[0] = 0u;
    params[1] = x;
    params[2] = y;
    params[3] = z;
    params[4] = effectId;
    return RomGbaSpawn4(ewram, pool4, params);
}

/* 0x080E9988 RS / 0x080E9994 BM: spawn kind-4 type 0x6B and store parentAddr at [obj + 0x4C] (callback form). */
u32 RomGbaSpawnKind4WithParent6BCb(u8 *ewram, u32 x, u32 y, u32 z, u32 param4, u32 parentAddr,
                                   u32 (*spawn4Fn)(void *ctx, const u32 params[5]), void *ctx)
{
    u32 params[5];
    u32 obj;
    params[0] = 0x6Bu;
    params[1] = x;
    params[2] = y;
    params[3] = z;
    params[4] = param4;
    obj = spawn4Fn ? spawn4Fn(ctx, params) : 0u;
    if (obj != 0u && ewram && ew_ok(obj + 0x4Cu, 4u, 4u)) {
        ew_w32(ewram, obj + 0x4Cu, parentAddr);
    }
    return obj;
}

/* 0x080E9988 RS / 0x080E9994 BM: plain form calling RomGbaSpawn4. */
u32 RomGbaSpawnKind4WithParent6B(u8 *ewram, const struct RomGbaObjPool *pool4,
                                 u32 x, u32 y, u32 z, u32 param4, u32 parentAddr)
{
    u32 params[5];
    u32 obj;
    params[0] = 0x6Bu;
    params[1] = x;
    params[2] = y;
    params[3] = z;
    params[4] = param4;
    obj = RomGbaSpawn4(ewram, pool4, params);
    if (obj != 0u && ewram && ew_ok(obj + 0x4Cu, 4u, 4u)) {
        ew_w32(ewram, obj + 0x4Cu, parentAddr);
    }
    return obj;
}
