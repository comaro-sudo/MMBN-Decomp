#include "core_ewram_rom.h"

/*
 * core_cs_story_ops_rom.c — cprep77
 *
 * ROM-traced EWRAM / callback forms for cutscene dialogue, scene, story and
 * tournament ops + 2 EWRAM leaves (22 functions):
 *   - 0x0802C6DE (BM 0x0802C6E2): RomGbaCsOp36_OpenDialogueCb
 *   - 0x0802C70C (BM 0x0802C710): RomGbaCsOp37_CloseDialogueCb
 *   - 0x0802C718 (BM 0x0802C71C): RomGbaCsOp38_DialogueFlagCb
 *   - 0x0802C73C (BM 0x0802C740): RomGbaCsOp39_JumpChoiceCb
 *   - 0x0802C752 (BM 0x0802C756): RomGbaCsOp3A_LoadTextArchiveCb
 *   - 0x0802CC14 (BM 0x0802CC18): RomGbaCsOp49_SceneOrMapReloadCb
 *   - 0x0802CC84 (BM 0x0802CC88): RomGbaCsOp48_CallNativeCb
 *   - 0x0802CC9C (BM 0x0802CCA0): RomGbaCsOp4A_WarpCb
 *   - 0x0802CDB8 (BM 0x0802CDBC): RomGbaCsOp50_StartOrStopCamSubVmCb
 *   - 0x0802CDEE (BM 0x0802CDF2): RomGbaCsOp51_StoryBattleCb
 *   - 0x0802CE1E (BM 0x0802CE22): RomGbaCsOp52_StartTournamentCb
 *   - 0x0802CE32 (BM 0x0802CE36): RomGbaCsOp53_AdvanceRoundCb
 *   - 0x0802CE4A (BM 0x0802CE4E): RomGbaCsOp54_OpenBracketCb
 *   - 0x0802CEE0 (BM 0x0802CEE4): RomGbaCsOp56_CameraShakeCb
 *   - 0x0802CEFC (BM 0x0802CF00): RomGbaCsOp57_Call080430ACCb
 *   - 0x0802CF10 (BM 0x0802CF14): RomGbaCsOp58_GsSetState2Cb
 *   - 0x0802CF1C (BM 0x0802CF20): RomGbaCsOp59_SetFlag1165Cb
 *   - 0x0802CF28 (BM 0x0802CF2C): RomGbaCsOp5A_ClearFlag1165Cb
 *   - 0x0802CF34 (BM 0x0802CF38): RomGbaCsOp5B_ResetHBlankVBlankCb
 *   - 0x0802CF9A (BM 0x0802CF9E): RomGbaCsOp64_SetTradedNaviCb
 *   - 0x08005792 (BM 0x08005792): RomGbaOpenBracketTransition
 *   - 0x0800EB98 (BM 0x0800EB98): RomGbaBattleSetSideTradedNavi
 */

static u32 Cs77EwR8(const u8 *ewram, u32 addr)
{
    return (ewram && ew_ok(addr, 1u, 1u)) ? ew_r8(ewram, addr) : 0u;
}

static u32 Cs77EwR32(const u8 *ewram, u32 addr)
{
    return (ewram && ew_ok(addr, 4u, 4u)) ? ew_r32(ewram, addr) : 0u;
}

static void Cs77EwW8(u8 *ewram, u32 addr, u32 val)
{
    if (ewram && ew_ok(addr, 1u, 1u)) {
        ew_w8(ewram, addr, val);
    }
}

static void Cs77EwW32(u8 *ewram, u32 addr, u32 val)
{
    if (ewram && ew_ok(addr, 4u, 4u)) {
        ew_w32(ewram, addr, val);
    }
}

static u32 Cs77ReadU8(const u8 *code, u32 pc, u32 off,
                      u32 (*fn)(void *ctx, u32 pc, u32 off), void *ctx)
{
    if (fn) {
        return fn(ctx, pc, off);
    }
    return code ? (u32)code[off] : 0u;
}

static u32 Cs77ReadU32(const u8 *code, u32 pc, u32 off,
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

/* 0x0802C6DE (BM 0x0802C6E2): op 0x36 OpenDialogue */
u32 RomGbaCsOp36_OpenDialogueCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                const struct RomGbaCsOp36Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 off = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (off != 0xFFu) {
        u32 arch = Cs77EwR32(ewram, vmAddr + 0x30u);
        u32 idx = Cs77EwR8(ewram, vmAddr + off);
        if (calls && calls->openCustomDialogue) {
            calls->openCustomDialogue(ctx, arch, idx);
        }
        if (ioPc) {
            *ioPc = pc + 2u;
        }
        return 1u;
    }
    {
        u32 idx = Cs77ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
        u32 arch = Cs77EwR32(ewram, vmAddr + 0x30u);
        if (calls && calls->openCustomDialogue) {
            calls->openCustomDialogue(ctx, arch, idx);
        }
        if (ioPc) {
            *ioPc = pc + 3u;
        }
    }
    return 1u;
}

/* 0x0802C70C (BM 0x0802C710): op 0x37 CloseDialogue */
u32 RomGbaCsOp37_CloseDialogueCb(u32 *ioPc,
                                 const struct RomGbaCsOp37Calls *calls, void *ctx)
{
    if (calls && calls->closeDialogue) {
        calls->closeDialogue(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802C718 (BM 0x0802C71C): op 0x38 DialogueFlag */
u32 RomGbaCsOp38_DialogueFlagCb(const u8 *code, u32 *ioPc,
                                const struct RomGbaCsOp38Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 flag = Cs77ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 mode = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (mode == 1u) {
        if (calls && calls->clearDialogueFlag) {
            calls->clearDialogueFlag(ctx, flag);
        }
    } else {
        if (calls && calls->setDialogueFlag) {
            calls->setDialogueFlag(ctx, flag);
        }
    }
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}

/* 0x0802C73C (BM 0x0802C740): op 0x39 JumpChoice */
u32 RomGbaCsOp39_JumpChoiceCb(const u8 *code, u32 *ioPc,
                              const struct RomGbaCsOp39Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 choice = (calls && calls->getChoiceResult) ? calls->getChoiceResult(ctx) : 0u;
    u32 off = (choice << 2) + 1u;
    u32 target = Cs77ReadU32(code, pc, off, calls ? calls->readU32 : 0, ctx);
    if (ioPc) {
        *ioPc = target;
    }
    return 1u;
}

/* 0x0802C752 (BM 0x0802C756): op 0x3A LoadTextArchive */
u32 RomGbaCsOp3A_LoadTextArchiveCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                   const struct RomGbaCsOp3ACalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 val = Cs77ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);
    if ((s32)val < 0) {
        u32 src = val & 0x7FFFFFFFu;
        if (calls && calls->lz77UnCompVram) {
            calls->lz77UnCompVram(ctx, src, 0x02036800u);
        }
        val = 0x02036800u;
    }
    Cs77EwW32(ewram, vmAddr + 0x30u, val);
    if (ioPc) {
        *ioPc = pc + 5u;
    }
    return 1u;
}

/* 0x0802CC14 (BM 0x0802CC18): op 0x49 SceneOrMapReload */
u32 RomGbaCsOp49_SceneOrMapReloadCb(const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOp49Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 mode = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (mode == 1u) {
        u32 mask = Cs77ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
        if (calls && calls->objectDeleteKindsByMask) {
            calls->objectDeleteKindsByMask(ctx, mask);
        }
        if (ioPc) {
            *ioPc = pc + 3u;
        }
        return 1u;
    }
    if (mode == 2u) {
        u32 arg0 = Cs77ReadU32(code, pc, 2u, calls ? calls->readU32 : 0, ctx);
        if (calls && calls->sub08026748) {
            calls->sub08026748(ctx, arg0);
        }
        if (ioPc) {
            *ioPc = pc + 6u;
        }
        return 1u;
    }
    if (mode == 3u) {
        if (calls && calls->sub0802A3D2) {
            calls->sub0802A3D2(ctx);
        }
        if (ioPc) {
            *ioPc = pc + 2u;
        }
        return 1u;
    }
    if (mode == 4u) {
        if (calls && calls->sub0802A410) {
            calls->sub0802A410(ctx);
        }
        if (ioPc) {
            *ioPc = pc + 2u;
        }
        return 1u;
    }
    if (mode == 5u) {
        if (calls && calls->sub0802A438) {
            calls->sub0802A438(ctx);
        }
        if (ioPc) {
            *ioPc = pc + 2u;
        }
        return 1u;
    }
    {
        u32 listAddr = Cs77ReadU32(code, pc, 2u, calls ? calls->readU32 : 0, ctx);
        if (calls && calls->objectSpawnList) {
            calls->objectSpawnList(ctx, listAddr);
        }
        if (ioPc) {
            *ioPc = pc + 6u;
        }
    }
    return 1u;
}

/* 0x0802CC84 (BM 0x0802CC88): op 0x48 CallNative (returns 1 + pc+=5 when Z=1/0; 0 when nonzero) */
u32 RomGbaCsOp48_CallNativeCb(const u8 *code, u32 *ioPc,
                              const struct RomGbaCsOp48Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 target = Cs77ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);
    u32 res = (calls && calls->indirectFn) ? calls->indirectFn(ctx, target) : 0u;
    if (res != 0u) {
        return 0u;
    }
    if (ioPc) {
        *ioPc = pc + 5u;
    }
    return 1u;
}

/* 0x0802CC9C (BM 0x0802CCA0): op 0x4A Warp */
u32 RomGbaCsOp4A_WarpCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                        const struct RomGbaCsOp4ACalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 flags = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 arg;
    u32 b2;
    u32 w2Ret;

    if ((flags & 0x40u) != 0u) {
        if (calls && calls->warp) {
            calls->warp(ctx, 0u);
        }
        if (ioPc) {
            *ioPc = pc + 2u;
        }
        return 1u;
    }
    arg = Cs77ReadU32(code, pc, 3u, calls ? calls->readU32 : 0, ctx);
    if ((flags & 0x80u) != 0u) {
        arg = Cs77EwR32(ewram, vmAddr + 0x34u);
    }
    w2Ret = (calls && calls->warp2) ? calls->warp2(ctx, arg, 0u) : 0u;
    b2 = Cs77ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    if ((flags & 1u) == 0u) {
        if (calls && calls->warp) {
            calls->warp(ctx, b2);
        }
    } else {
        if (calls && calls->sub08005760) {
            calls->sub08005760(ctx, w2Ret, b2);
        }
    }
    if (ioPc) {
        *ioPc = pc + 7u;
    }
    return 1u;
}

/* 0x0802CDB8 (BM 0x0802CDBC): op 0x50 StartOrStopCamSubVm */
u32 RomGbaCsOp50_StartOrStopCamSubVmCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                       const struct RomGbaCsOp50Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 mode = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (mode == 0u) {
        u32 ptr = Cs77ReadU32(code, pc, 2u, calls ? calls->readU32 : 0, ctx);
        Cs77EwW32(ewram, vmAddr + 0x3Cu, ptr);
        if (calls && calls->camSubVmStart) {
            calls->camSubVmStart(ctx, ptr);
        }
        Cs77EwW8(ewram, vmAddr + 0x13u, 1u);
        if (ioPc) {
            *ioPc = pc + 6u;
        }
        return 1u;
    }
    Cs77EwW32(ewram, vmAddr + 0x3Cu, 0u);
    if (calls && calls->camSubVmStop) {
        calls->camSubVmStop(ctx);
    }
    Cs77EwW8(ewram, vmAddr + 0x13u, 0u);
    if (ioPc) {
        *ioPc = pc + 2u;
    }
    return 1u;
}

/* 0x0802CDEE (BM 0x0802CDF2): op 0x51 StoryBattle */
u32 RomGbaCsOp51_StoryBattleCb(const u8 *code, u32 *ioPc,
                               const struct RomGbaCsOp51Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 id1 = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 battleData = (calls && calls->storyBattle) ? calls->storyBattle(ctx, id1) : 0u;
    u32 arg1 = Cs77ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 id2;

    if (calls && calls->startBattle) {
        calls->startBattle(ctx, battleData, arg1, 0xFFu, 0u);
    }
    id2 = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (calls && calls->sub0802A4C8) {
        calls->sub0802A4C8(ctx, id2);
    }
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}

/* 0x0802CE1E (BM 0x0802CE22): op 0x52 StartTournament */
u32 RomGbaCsOp52_StartTournamentCb(const u8 *code, u32 *ioPc,
                                   const struct RomGbaCsOp52Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 id = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (calls && calls->startTournament) {
        calls->startTournament(ctx, id);
    }
    if (ioPc) {
        *ioPc = pc + 2u;
    }
    return 1u;
}

/* 0x0802CE32 (BM 0x0802CE36): op 0x53 AdvanceRound */
u32 RomGbaCsOp53_AdvanceRoundCb(const u8 *code, u32 *ioPc,
                                const struct RomGbaCsOp53Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 arg0 = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (calls && calls->advanceRound) {
        calls->advanceRound(ctx, arg0);
    }
    if (calls && calls->nextOpponent) {
        calls->nextOpponent(ctx);
    }
    if (ioPc) {
        *ioPc = pc + 2u;
    }
    return 1u;
}

/* 0x0802CE4A (BM 0x0802CE4E): op 0x54 OpenBracket */
u32 RomGbaCsOp54_OpenBracketCb(const u8 *code, u32 *ioPc,
                               const struct RomGbaCsOp54Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 a0 = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 a1 = Cs77ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 a2 = Cs77ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
    if (calls && calls->openBracket) {
        calls->openBracket(ctx, a0, a1, a2);
    }
    if (ioPc) {
        *ioPc = pc + 4u;
    }
    return 1u;
}

/* 0x0802CEE0 (BM 0x0802CEE4): op 0x56 CameraShake (note: pc += 4 in asm) */
u32 RomGbaCsOp56_CameraShakeCb(const u8 *code, u32 *ioPc,
                               const struct RomGbaCsOp56Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 a0 = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 a1 = Cs77ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    if (calls && calls->cameraShake) {
        calls->cameraShake(ctx, a0, a1);
    }
    if (ioPc) {
        *ioPc = pc + 4u;
    }
    return 1u;
}

/* 0x0802CEFC (BM 0x0802CF00): op 0x57 Call080430AC */
u32 RomGbaCsOp57_Call080430ACCb(const u8 *code, u32 *ioPc,
                                const struct RomGbaCsOp57Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 a0 = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (calls && calls->fn080430AC) {
        calls->fn080430AC(ctx, a0);
    }
    if (ioPc) {
        *ioPc = pc + 2u;
    }
    return 1u;
}

/* 0x0802CF10 (BM 0x0802CF14): op 0x58 GsSetState2 */
u32 RomGbaCsOp58_GsSetState2Cb(u32 *ioPc,
                               const struct RomGbaCsOp58Calls *calls, void *ctx)
{
    if (calls && calls->fn080431B4) {
        calls->fn080431B4(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CF1C (BM 0x0802CF20): op 0x59 SetFlag1165 */
u32 RomGbaCsOp59_SetFlag1165Cb(u32 *ioPc,
                               const struct RomGbaCsOp59Calls *calls, void *ctx)
{
    if (calls && calls->fn08043190) {
        calls->fn08043190(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CF28 (BM 0x0802CF2C): op 0x5A ClearFlag1165 */
u32 RomGbaCsOp5A_ClearFlag1165Cb(u32 *ioPc,
                                 const struct RomGbaCsOp5ACalls *calls, void *ctx)
{
    if (calls && calls->fn080431A8) {
        calls->fn080431A8(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CF34 (BM 0x0802CF38): op 0x5B ResetHBlankVBlank */
u32 RomGbaCsOp5B_ResetHBlankVBlankCb(u32 *ioPc,
                                     const struct RomGbaCsOp5BCalls *calls, void *ctx)
{
    if (calls && calls->resetHBlankVBlank) {
        calls->resetHBlankVBlank(ctx);
    }
    if (ioPc) {
        *ioPc += 1u;
    }
    return 1u;
}

/* 0x0802CF9A (BM 0x0802CF9E): op 0x64 SetTradedNavi */
u32 RomGbaCsOp64_SetTradedNaviCb(const u8 *code, u32 *ioPc,
                                 const struct RomGbaCsOp64Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 a2 = Cs77ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 a3 = Cs77ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    if (calls && calls->setTradedNavi) {
        calls->setTradedNavi(ctx, 1u, 0u, a2, a3);
    }
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}

/* 0x08005792 (BM 0x08005792): BN4_OPEN_BRACKET */
void RomGbaOpenBracketTransition(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2)
{
    u32 gsAddr;
    u32 plAddr;
    Cs77EwW8(ewram, 0x02006130u + r0, 1u);
    Cs77EwW8(ewram, 0x0200ACC5u, r0);
    Cs77EwW8(ewram, 0x0200ACC6u, r1);
    Cs77EwW8(ewram, 0x0200ACC7u, r2);
    gsAddr = Cs77EwR32(ewram, slAddr + 0x40u);
    plAddr = Cs77EwR32(ewram, gsAddr + 0x28u);
    Cs77EwW32(ewram, gsAddr + 0x38u, Cs77EwR32(ewram, plAddr + 0x24u));
    Cs77EwW32(ewram, gsAddr + 0x3Cu, Cs77EwR32(ewram, plAddr + 0x28u));
    Cs77EwW32(ewram, gsAddr + 0x40u, Cs77EwR32(ewram, plAddr + 0x2Cu));
    Cs77EwW32(ewram, gsAddr + 0x44u, Cs77EwR8(ewram, plAddr + 0x10u));
    Cs77EwW8(ewram, gsAddr, 0x1Cu);
}

/* 0x0800EB98 (BM 0x0800EB98): BattleSetSideTradedNavi (returns r0 = 0x0200AB10 + side * 4) */
u32 RomGbaBattleSetSideTradedNavi(u8 *ewram, u32 side, u32 slot, u32 naviId, u32 extra)
{
    u32 addr = 0x0200AB10u + side * 4u;
    Cs77EwW8(ewram, addr + 1u, slot);
    Cs77EwW8(ewram, addr, naviId);
    Cs77EwW8(ewram, addr + 2u, extra);
    return addr;
}
