#include "core_ewram_rom.h"
#include <string.h>

/*
 * core_kind2_spawn_rom.c (cprep62 Part B, code_00.s, RS == BM)
 *
 *   - 0x08004224: ObjectKind2_Spawn (16 slots x 0xD8 at 0x02006140..0x02006EC0, mask 0x020015D0;
 *                 calls ByteFill(r5+4, 0x9C, 0x7E); returns r5, 0 if full)
 *   - 0x08003856: OverlayTask_ResetIfTransient (0x020004D0, size 0x48; calls ZeroFillByWord when [0x020004D2]==0)
 */

/* 0x08004224 (RS == BM): ObjectKind2_Spawn (callback form; returns r5, 0 if full). */
u32 RomGbaObjKind2SpawnCb(u8 *ewram, const u32 params[5],
                          void (*byteFillFn)(void *ctx, u32 dstAddr, u32 size, u8 val),
                          void *ctx)
{
    const u32 maskAddr = 0x020015D0u;
    const u32 poolStart = 0x02006140u;
    const u32 poolEnd = 0x02006EC0u;
    u32 mask, bit = 0x80000000u, obj = poolStart;

    if (!ewram || !params || !ew_ok(maskAddr, 4u, 4u)) {
        return 0u;
    }
    mask = ew_r32(ewram, maskAddr);
    while ((mask & bit) != 0u) {
        bit >>= 1;
        obj += 0xD8u;
        if (obj >= poolEnd) {
            return 0u;
        }
    }
    if (!ew_ok(obj, 0xA0u, 4u)) {
        return 0u;
    }
    ew_w32(ewram, maskAddr, mask | bit);
    if (byteFillFn) {
        byteFillFn(ctx, obj + 4u, 0x9Cu, 0x7Eu);
    }
    ew_w8(ewram, obj + 0x00u, 9u);
    ew_w8(ewram, obj + 0x01u, (u8)(params[0] & 0xFFu));
    ew_w32(ewram, obj + 0x24u, params[1]);
    ew_w32(ewram, obj + 0x28u, params[2]);
    ew_w32(ewram, obj + 0x2Cu, params[3]);
    ew_w32(ewram, obj + 0x04u, params[4]);
    ew_w32(ewram, obj + 0x08u, 0u);
    ew_w32(ewram, obj + 0x54u, 0u);
    ew_w32(ewram, obj + 0x5Cu, 0u);
    ew_w8(ewram, obj + 0x1Fu, 0u);
    ew_w32(ewram, obj + 0x80u, 0u);
    ew_w32(ewram, obj + 0x8Cu, 0u);
    return obj;
}

static void k2_plain_byte_fill(void *vctx, u32 dstAddr, u32 size, u8 val)
{
    (void)RomGbaByteFill((u8 *)vctx, dstAddr, size, val);
}

/* 0x08004224 (RS == BM): ObjectKind2_Spawn (plain EWRAM form). */
u32 RomGbaObjKind2Spawn(u8 *ewram, const u32 params[5])
{
    return RomGbaObjKind2SpawnCb(ewram, params, k2_plain_byte_fill, ewram);
}

/* 0x08003856 (RS == BM): OverlayTask_ResetIfTransient (callback form; leaves r0 = 1). */
u32 RomGbaOverlayTaskResetIfTransientCb(u8 *ewram,
                                        void (*zeroFillByWordFn)(void *ctx, u32 dstAddr, u32 size),
                                        void *ctx)
{
    const u32 base = 0x020004D0u;
    if (!ewram || !ew_ok(base, 0x48u, 4u)) {
        return 0u;
    }
    if (ew_r8(ewram, base + 2u) == 0u) {
        if (zeroFillByWordFn) {
            zeroFillByWordFn(ctx, base, 0x48u);
        }
    }
    ew_w8(ewram, base + 3u, 1u);
    return 1u;
}

static void ovl_plain_zero_word(void *vctx, u32 dstAddr, u32 size)
{
    u8 *ewram = (u8 *)vctx;
    if (ewram && ew_ok(dstAddr, size, 4u)) {
        memset(ewram + (dstAddr - EW_BASE), 0, size);
    }
}

/* 0x08003856 (RS == BM): OverlayTask_ResetIfTransient (plain EWRAM form). */
u32 RomGbaOverlayTaskResetIfTransient(u8 *ewram)
{
    return RomGbaOverlayTaskResetIfTransientCb(ewram, ovl_plain_zero_word, ewram);
}
