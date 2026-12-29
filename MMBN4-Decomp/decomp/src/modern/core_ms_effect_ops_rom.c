#include "core_ewram_rom.h"

/*
 * core_ms_effect_ops_rom.c — cprep76
 *
 * ROM-traced EWRAM / callback forms for map-script effect ops (21 functions):
 *   - 0x0802AE2A (BM 0x0802AE2E): RomGbaMsOp29_TileAnimStartCb
 *   - 0x0802AE3E (BM 0x0802AE42): RomGbaMsOp2A_TileAnimStartListCb
 *   - 0x0802AE52 (BM 0x0802AE56): RomGbaMsOp2B_TileAnimStopCb
 *   - 0x0802AE80 (BM 0x0802AE84): RomGbaMsOp32_MapHelper297ACCb
 *   - 0x0802AEC6 (BM 0x0802AECA): RomGbaMsOp3D_ObjectSpawnOrDeleteCb
 *   - 0x0802CD02 (BM 0x0802CD06): RomGbaMsOp2C_PlaySfxCb
 *   - 0x0802CD16 (BM 0x0802CD1A): RomGbaMsOp2D_PlayMusicCb
 *   - 0x0802CD38 (BM 0x0802CD3C): RomGbaMsOp2E_PlayMusicFadedCb
 *   - 0x0802CD5C (BM 0x0802CD60): RomGbaMsOp2F_MusicFadeOutCb
 *   - 0x0802CD80 (BM 0x0802CD84): RomGbaMsOp30_StopAllSoundCb
 *   - 0x0802CD8C (BM 0x0802CD90): RomGbaMsOp31_ItemAddOrRemoveCb
 *   - 0x0802CEB0 (BM 0x0802CEB4): RomGbaMsOp34_ScreenEffectStartCb
 *   - 0x0802CED4 (BM 0x0802CED8): RomGbaMsOp35_ScreenEffectStopCb
 *   - 0x0802CF40 (BM 0x0802CF44): RomGbaMsOp37_OverlayTaskStartCb
 *   - 0x0802CF54 (BM 0x0802CF58): RomGbaMsOp38_OverlayTaskStopCb
 *   - 0x0802CF60 (BM 0x0802CF64): RomGbaMsOp39_Call0800F59CCb
 *   - 0x0802CF6C (BM 0x0802CF70): RomGbaMsOp3A_Call08035130And2D4C4Cb
 *   - 0x0802CF7C (BM 0x0802CF80): RomGbaMsOp3B_Call0800D67ECb
 *   - 0x0802CF8A (BM 0x0802CF8E): RomGbaMsOp3C_Call08036CC0And0F59CCb
 *   - 0x0802CFBA (BM 0x0802CFBE): RomGbaMsOp3E_SetFlagLoggedRangeCb
 *   - 0x0802CFDE (BM 0x0802CFE2): RomGbaMsOp3F_WriteChipKeyCb
 */

static u32 Ms76EwR8(const u8 *ewram, u32 addr)
{
    return (ewram && ew_ok(addr, 1u, 1u)) ? ew_r8(ewram, addr) : 0u;
}

static u32 Ms76EwR32(const u8 *ewram, u32 addr)
{
    return (ewram && ew_ok(addr, 4u, 4u)) ? ew_r32(ewram, addr) : 0u;
}

static void Ms76EwW8(u8 *ewram, u32 addr, u32 val)
{
    if (ewram && ew_ok(addr, 1u, 1u)) {
        ew_w8(ewram, addr, val);
    }
}

static u32 Ms76ReadU8(const u8 *code, u32 pc, u32 off,
                      u32 (*fn)(void *ctx, u32 pc, u32 off), void *ctx)
{
    if (fn) {
        return fn(ctx, pc, off);
    }
    return code ? (u32)code[off] : 0u;
}

static u32 Ms76ReadU16(const u8 *code, u32 pc, u32 off,
                       u32 (*fn)(void *ctx, u32 pc, u32 off), void *ctx)
{
    if (fn) {
        return fn(ctx, pc, off);
    }
    if (!code) {
        return 0u;
    }
    return (u32)code[off] | ((u32)code[off + 1u] << 8);
}

static s32 Ms76ReadS16(const u8 *code, u32 pc, u32 off,
                       s32 (*fn)(void *ctx, u32 pc, u32 off), void *ctx)
{
    u32 u;
    if (fn) {
        return fn(ctx, pc, off);
    }
    if (!code) {
        return 0;
    }
    u = (u32)code[off] | ((u32)code[off + 1u] << 8);
    return (s32)(s16)u;
}

static u32 Ms76ReadU32(const u8 *code, u32 pc, u32 off,
                       u32 (*fn)(void *ctx, u32 pc, u32 off), void *ctx)
{
    if (fn) {
        return fn(ctx, pc, off);
    }
    if (!code) {
        return 0u;
    }
    return ((u32)code[off]) |
           ((u32)code[off + 1u] << 8) |
           ((u32)code[off + 2u] << 16) |
           ((u32)code[off + 3u] << 24);
}

/* 0x0802AE2A (BM 0x0802AE2E): op 0x29 TileAnimStart */
u32 RomGbaMsOp29_TileAnimStartCb(const u8 *code, u32 *ioPc,
                                 const struct RomGbaMsOp29Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 arg0 = Ms76ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);
    if (calls && calls->tileAnimStart) {
        calls->tileAnimStart(ctx, arg0);
    }
    if (ioPc) {
        *ioPc = pc + 5u;
    }
    return 1u;
}

/* 0x0802AE3E (BM 0x0802AE42): op 0x2A TileAnimStartList */
u32 RomGbaMsOp2A_TileAnimStartListCb(const u8 *code, u32 *ioPc,
                                     const struct RomGbaMsOp2ACalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 arg0 = Ms76ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);
    if (calls && calls->tileAnimStartList) {
        calls->tileAnimStartList(ctx, arg0);
    }
    if (ioPc) {
        *ioPc = pc + 5u;
    }
    return 1u;
}

/* 0x0802AE52 (BM 0x0802AE56): op 0x2B TileAnimStop */
u32 RomGbaMsOp2B_TileAnimStopCb(const u8 *code, u32 *ioPc,
                                const struct RomGbaMsOp2BCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 slot = Ms76ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (slot == 0xFFu) {
        u32 i;
        for (i = 0u; i < 0x12u; i++) {
            if (calls && calls->tileAnimStop) {
                calls->tileAnimStop(ctx, i);
            }
        }
    } else {
        if (calls && calls->tileAnimStop) {
            calls->tileAnimStop(ctx, slot);
        }
    }
    if (ioPc) {
        *ioPc = pc + 2u;
    }
    return 1u;
}

/* 0x0802AE80 (BM 0x0802AE84): op 0x32 MapHelper297AC */
u32 RomGbaMsOp32_MapHelper297ACCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                  const struct RomGbaMsOp32Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 off = Ms76ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 val;
    if (off == 0xFFu) {
        val = Ms76ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    } else {
        val = Ms76EwR8(ewram, vmAddr + off);
    }
    if (calls && calls->mapHelper297AC) {
        calls->mapHelper297AC(ctx, val);
    }
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}

/* 0x0802AEC6 (BM 0x0802AECA): op 0x3D ObjectSpawnOrDelete */
u32 RomGbaMsOp3D_ObjectSpawnOrDeleteCb(const u8 *code, u32 *ioPc,
                                       const struct RomGbaMsOp3DCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 mode = Ms76ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (mode == 1u) {
        u32 mask = Ms76ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
        if (calls && calls->objectDeleteKindsByMask) {
            calls->objectDeleteKindsByMask(ctx, mask);
        }
        if (ioPc) {
            *ioPc = pc + 3u;
        }
        return 1u;
    }
    {
        u32 listAddr = Ms76ReadU32(code, pc, 2u, calls ? calls->readU32 : 0, ctx);
        if (calls && calls->objectSpawnList) {
            calls->objectSpawnList(ctx, listAddr);
        }
        if (ioPc) {
            *ioPc = pc + 6u;
        }
    }
    return 1u;
}

/* 0x0802CD02 (BM 0x0802CD06): op 0x2C PlaySfx */
u32 RomGbaMsOp2C_PlaySfxCb(const u8 *code, u32 *ioPc,
                           const struct RomGbaMsOp2CCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 sfxId = Ms76ReadU16(code, pc, 1u, calls ? calls->readU16 : 0, ctx);
    if (calls && calls->playSfx) {
        calls->playSfx(ctx, sfxId);
    }
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}

/* 0x0802CD16 (BM 0x0802CD1A): op 0x2D PlayMusic */
u32 RomGbaMsOp2D_PlayMusicCb(const u8 *code, u32 *ioPc,
                             const struct RomGbaMsOp2DCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    s32 song = Ms76ReadS16(code, pc, 1u, calls ? calls->readS16 : 0, ctx);
    if (song < 0) {
        if (calls && calls->sub2BCCC) {
            calls->sub2BCCC(ctx);
        }
        if (calls && calls->sub2BD00) {
            calls->sub2BD00(ctx);
        }
    } else {
        if (calls && calls->playMusic) {
            calls->playMusic(ctx, (u32)song);
        }
    }
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}

/* 0x0802CD38 (BM 0x0802CD3C): op 0x2E PlayMusicFaded */
u32 RomGbaMsOp2E_PlayMusicFadedCb(const u8 *code, u32 *ioPc,
                                  const struct RomGbaMsOp2ECalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 song = Ms76ReadU16(code, pc, 1u, calls ? calls->readU16 : 0, ctx);
    u32 arg1 = Ms76ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
    u32 arg2 = Ms76ReadU8(code, pc, 4u, calls ? calls->readU8 : 0, ctx);
    if (calls && calls->playMusicFaded) {
        calls->playMusicFaded(ctx, song, arg1, arg2);
    }
    if (ioPc) {
        *ioPc = pc + 5u;
    }
    return 1u;
}

/* 0x0802CD5C (BM 0x0802CD60): op 0x2F MusicFadeOut */
u32 RomGbaMsOp2F_MusicFadeOutCb(u8 *ewram, u32 slAddr, const u8 *code, u32 *ioPc,
                                const struct RomGbaMsOp2FCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 arg1 = Ms76ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 arg0 = Ms76ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 gsAddr;
    if (calls && calls->musicFadeOut) {
        calls->musicFadeOut(ctx, arg0, arg1);
    }
    gsAddr = Ms76EwR32(ewram, slAddr + 0x40u);
    Ms76EwW8(ewram, gsAddr + 0x19u, 0xFFu);
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}

/* 0x0802CD80 (BM 0x0802CD84): op 0x30 StopAllSound */
u32 RomGbaMsOp30_StopAllSoundCb(u32 *ioPc,
                                const struct RomGbaMsOp30Calls *calls, void *ctx)
{
    if (calls && calls->stopAllSound) {
        calls->stopAllSound(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CD8C (BM 0x0802CD90): op 0x31 ItemAddOrRemove */
u32 RomGbaMsOp31_ItemAddOrRemoveCb(const u8 *code, u32 *ioPc,
                                   const struct RomGbaMsOp31Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 itemId = Ms76ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 qty = Ms76ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
    u32 mode = Ms76ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (mode == 1u) {
        if (calls && calls->itemRemove) {
            calls->itemRemove(ctx, itemId, qty);
        }
    } else {
        if (calls && calls->itemAdd) {
            calls->itemAdd(ctx, itemId, qty);
        }
    }
    if (ioPc) {
        *ioPc = pc + 4u;
    }
    return 1u;
}

/* 0x0802CEB0 (BM 0x0802CEB4): op 0x34 ScreenEffectStart */
u32 RomGbaMsOp34_ScreenEffectStartCb(const u8 *code, u32 *ioPc,
                                     const struct RomGbaMsOp34Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 arg0 = Ms76ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);
    u32 arg1 = Ms76ReadU32(code, pc, 5u, calls ? calls->readU32 : 0, ctx);
    u32 arg2 = Ms76ReadU32(code, pc, 9u, calls ? calls->readU32 : 0, ctx);
    if (calls && calls->screenEffectStart) {
        calls->screenEffectStart(ctx, arg0, arg1, arg2);
    }
    if (ioPc) {
        *ioPc = pc + 0x0Du;
    }
    return 1u;
}

/* 0x0802CED4 (BM 0x0802CED8): op 0x35 ScreenEffectStop */
u32 RomGbaMsOp35_ScreenEffectStopCb(u32 *ioPc,
                                    const struct RomGbaMsOp35Calls *calls, void *ctx)
{
    if (calls && calls->screenEffectStop) {
        calls->screenEffectStop(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CF40 (BM 0x0802CF44): op 0x37 OverlayTaskStart */
u32 RomGbaMsOp37_OverlayTaskStartCb(const u8 *code, u32 *ioPc,
                                    const struct RomGbaMsOp37Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 taskId = Ms76ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (calls && calls->overlayTaskStart) {
        calls->overlayTaskStart(ctx, taskId);
    }
    if (ioPc) {
        *ioPc = pc + 2u;
    }
    return 1u;
}

/* 0x0802CF54 (BM 0x0802CF58): op 0x38 OverlayTaskStop */
u32 RomGbaMsOp38_OverlayTaskStopCb(u32 *ioPc,
                                   const struct RomGbaMsOp38Calls *calls, void *ctx)
{
    if (calls && calls->overlayTaskStop) {
        calls->overlayTaskStop(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CF60 (BM 0x0802CF64): op 0x39 Call0800F59C */
u32 RomGbaMsOp39_Call0800F59CCb(u32 *ioPc,
                                const struct RomGbaMsOp39Calls *calls, void *ctx)
{
    if (calls && calls->fn0800F59C) {
        calls->fn0800F59C(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CF6C (BM 0x0802CF70): op 0x3A Call08035130And2D4C4 */
u32 RomGbaMsOp3A_Call08035130And2D4C4Cb(u32 *ioPc,
                                        const struct RomGbaMsOp3ACalls *calls, void *ctx)
{
    if (calls && calls->saveStatsRebuild) {
        calls->saveStatsRebuild(ctx);
    }
    if (calls && calls->sub2D4C4) {
        calls->sub2D4C4(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CF7C (BM 0x0802CF80): op 0x3B Call0800D67E */
u32 RomGbaMsOp3B_Call0800D67ECb(u32 *ioPc,
                                const struct RomGbaMsOp3BCalls *calls, void *ctx)
{
    if (calls && calls->sub0800D67E) {
        calls->sub0800D67E(ctx, 0u);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CF8A (BM 0x0802CF8E): op 0x3C Call08036CC0And0F59C */
u32 RomGbaMsOp3C_Call08036CC0And0F59CCb(u32 *ioPc,
                                        const struct RomGbaMsOp3CCalls *calls, void *ctx)
{
    if (calls && calls->resetPreserve4) {
        calls->resetPreserve4(ctx);
    }
    if (calls && calls->fn0800F59C) {
        calls->fn0800F59C(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CFBA (BM 0x0802CFBE): op 0x3E SetFlagLoggedRange (do-while: count<=0 still runs once) */
u32 RomGbaMsOp3E_SetFlagLoggedRangeCb(const u8 *code, u32 *ioPc,
                                      const struct RomGbaMsOp3ECalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 flagId = Ms76ReadU16(code, pc, 1u, calls ? calls->readU16 : 0, ctx);
    s32 count = (s32)Ms76ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
    do {
        if (calls && calls->setFlagLogged1200) {
            calls->setFlagLogged1200(ctx, flagId);
        }
        flagId += 1u;
        count -= 1;
    } while (count > 0);
    if (ioPc) {
        *ioPc = pc + 4u;
    }
    return 1u;
}

/* 0x0802CFDE (BM 0x0802CFE2): op 0x3F WriteChipKey */
u32 RomGbaMsOp3F_WriteChipKeyCb(const u8 *code, u32 *ioPc,
                                const struct RomGbaMsOp3FCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 keyId = Ms76ReadU16(code, pc, 1u, calls ? calls->readU16 : 0, ctx);
    if (calls && calls->writeChipKey) {
        calls->writeChipKey(ctx, keyId);
    }
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}
