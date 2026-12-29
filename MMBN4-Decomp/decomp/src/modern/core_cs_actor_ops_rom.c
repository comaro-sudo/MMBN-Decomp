#include "core_ewram_rom.h"

/*
 * core_cs_actor_ops_rom.c — cprep78
 *
 * ROM-traced EWRAM / callback forms for cutscene actor ops, kind-5 object
 * sub-handlers, and 2 player leaves (20 functions):
 *   - 0x0802C6A2 (BM 0x0802C6A6): RomGbaCsOp34_WriteNpcPtrByteCb
 *   - 0x0802C6C6 (BM 0x0802C6CA): RomGbaCsOp35_WriteVmByteCb
 *   - 0x0802C778 (BM 0x0802C77C): RomGbaCsOp3B_NpcActionTable15Cb
 *   - 0x0802C7D0 (BM 0x0802C7D4): RomGbaCsOp3C_NpcParamTable4Cb
 *   - 0x0802C810 (BM 0x0802C814): RomGbaCsOp3D_MoveOrSetPosCb
 *   - 0x0802C8A0 (BM 0x0802C8A4): RomGbaCsOp3E_MoveAlongFacingCb
 *   - 0x0802C920 (BM 0x0802C924): RomGbaCsOp3F_SetMoveStepsSpeedCb
 *   - 0x0802C940 (BM 0x0802C944): RomGbaCsOp40_SetMoveStepsPtrCb
 *   - 0x0802C954 (BM 0x0802C958): RomGbaCsOp41_PlayerScaleAffineCb
 *   - 0x0802C9DC (BM 0x0802C9E0): RomGbaCsOp42_PlayerFlashTimerCb
 *   - 0x0802CA08 (BM 0x0802CA0C): RomGbaCsOp_SetPlayerFacingCb
 *   - 0x0802CA3C (BM 0x0802CA40): RomGbaCsOp_CopyNpcPosToPlayerCb
 *   - 0x0802CA74 (BM 0x0802CA78): RomGbaCsOp_ObjKind5DispatchCb
 *   - 0x0802CAA8 (BM 0x0802CAAC): RomGbaCsOp43_SpawnObjKind5Cb
 *   - 0x0802CAF2 (BM 0x0802CAF6): RomGbaCsOp44_SpawnObjKind5RelCb
 *   - 0x0802CB56 (BM 0x0802CB5A): RomGbaCsOp45_SpawnObjKind5AtSlotCb
 *   - 0x0802CBCA (BM 0x0802CBCE): RomGbaCsOp46_DeleteObjKind5Cb
 *   - 0x0802CBEC (BM 0x0802CBF0): RomGbaCsOp47_DeleteObjKind5AllCb
 *   - 0x080A6EDC (BM 0x080A6EE8): RomGbaPlayerGetFacing
 *   - 0x080A6DDA (BM 0x080A6DE6): RomGbaPlayerGetPos
 */

static u32 Cs78EwR8(const u8 *ewram, u32 addr)
{
    return (ewram && ew_ok(addr, 1u, 1u)) ? ew_r8(ewram, addr) : 0u;
}

static u32 Cs78EwR32(const u8 *ewram, u32 addr)
{
    return (ewram && ew_ok(addr, 4u, 4u)) ? ew_r32(ewram, addr) : 0u;
}

static void Cs78EwW8(u8 *ewram, u32 addr, u32 val)
{
    if (ewram && ew_ok(addr, 1u, 1u)) {
        ew_w8(ewram, addr, val);
    }
}

static void Cs78EwW32(u8 *ewram, u32 addr, u32 val)
{
    if (ewram && ew_ok(addr, 4u, 4u)) {
        ew_w32(ewram, addr, val);
    }
}

static u32 Cs78RomR32(const u8 *rom, u32 romSize, u32 gbaAddr)
{
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) {
        return 0u;
    }
    off = gbaAddr - 0x08000000u;
    if (off > romSize || romSize - off < 4u) {
        return 0u;
    }
    return ((u32)rom[off]) |
           ((u32)rom[off + 1u] << 8) |
           ((u32)rom[off + 2u] << 16) |
           ((u32)rom[off + 3u] << 24);
}

static s32 Cs78RomRS8(const u8 *rom, u32 romSize, u32 gbaAddr)
{
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) {
        return 0;
    }
    off = gbaAddr - 0x08000000u;
    if (off >= romSize) {
        return 0;
    }
    return (s32)(s8)rom[off];
}

static u32 Cs78ReadU8(const u8 *code, u32 pc, u32 off,
                      u32 (*fn)(void *ctx, u32 pc, u32 off), void *ctx)
{
    if (fn) {
        return fn(ctx, pc, off);
    }
    return code ? (u32)code[off] : 0u;
}

static s32 Cs78ReadS8(const u8 *code, u32 pc, u32 off,
                      s32 (*fn)(void *ctx, u32 pc, u32 off), void *ctx)
{
    if (fn) {
        return fn(ctx, pc, off);
    }
    return code ? (s32)(s8)code[off] : 0;
}

static u32 Cs78ReadU16(const u8 *code, u32 pc, u32 off,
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

static s32 Cs78ReadS16(const u8 *code, u32 pc, u32 off,
                       s32 (*fn)(void *ctx, u32 pc, u32 off), void *ctx)
{
    if (fn) {
        return fn(ctx, pc, off);
    }
    if (!code) {
        return 0;
    }
    return (s32)(s16)((u32)code[off] | ((u32)code[off + 1u] << 8));
}

static u32 Cs78ReadU32(const u8 *code, u32 pc, u32 off,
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

/* 0x0802C6A2 (BM 0x0802C6A6): WriteNpcPtrByte */
u32 RomGbaCsOp34_WriteNpcPtrByteCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                   const struct RomGbaCsOp34Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 slot = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 ptrOff = (slot << 2) + 0x44u;
    u32 fieldOff = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 objAddr = Cs78EwR32(ewram, vmAddr + ptrOff);
    u32 val = Cs78ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
    Cs78EwW8(ewram, objAddr + fieldOff, val);
    if (ioPc) {
        *ioPc = pc + 4u;
    }
    return 1u;
}

/* 0x0802C6C6 (BM 0x0802C6CA): WriteVmByte */
u32 RomGbaCsOp35_WriteVmByteCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                               const struct RomGbaCsOp35Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 val = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 off = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    Cs78EwW8(ewram, vmAddr + off, val);
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}

/* 0x0802C778 (BM 0x0802C77C): NpcActionTable15 (dat_0802C794 RS / 0x0802C798 BM) */
u32 RomGbaCsOp3B_NpcActionTable15Cb(const u8 *code, u32 *ioPc,
                                    const u8 *rom, u32 romSize, u8 isBlueMoon,
                                    const struct RomGbaCsOp3BCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 idx = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 tableAddr = (isBlueMoon != 0u) ? 0x0802C798u : 0x0802C794u;
    u32 target = Cs78RomR32(rom, romSize, tableAddr + idx);
    if (calls && calls->indirectFn) {
        calls->indirectFn(ctx, target);
    }
    if (ioPc) {
        *ioPc = pc + 2u;
    }
    return 1u;
}

/* 0x0802C7D0 (BM 0x0802C7D4): NpcParamTable4 (dat_0802C800 RS / 0x0802C804 BM) */
u32 RomGbaCsOp3C_NpcParamTable4Cb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                  const u8 *rom, u32 romSize, u8 isBlueMoon,
                                  const struct RomGbaCsOp3CCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 idx = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 tableAddr = (isBlueMoon != 0u) ? 0x0802C804u : 0x0802C800u;
    u32 target = Cs78RomR32(rom, romSize, tableAddr + idx);
    u32 off = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 arg0;
    if (off == 0xFFu) {
        arg0 = Cs78ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
    } else {
        arg0 = Cs78EwR8(ewram, vmAddr + off);
    }
    if (calls && calls->indirectFn) {
        calls->indirectFn(ctx, target, arg0);
    }
    if (ioPc) {
        *ioPc = pc + 4u;
    }
    return 1u;
}

/* 0x0802C810 (BM 0x0802C814): MoveOrSetPos (dat_0802C890 RS / 0x0802C894 BM) */
u32 RomGbaCsOp3D_MoveOrSetPosCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                const u8 *rom, u32 romSize, u8 isBlueMoon,
                                const struct RomGbaCsOp3DCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 sub = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 x, y, z, sub2, target;
    s32 rem;

    if ((s32)sub >= 8) {
        if (Cs78EwR8(ewram, vmAddr + 0x12u) == 0u) {
            return 0u;
        }
    }
    if (!calls || !calls->testWaitBit || calls->testWaitBit(ctx, 8u) == 0u) {
        u32 off, frames;
        if (calls && calls->setWaitBit) {
            calls->setWaitBit(ctx, 8u);
        }
        off = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
        if (off == 0xFFu) {
            frames = Cs78ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
        } else {
            frames = Cs78EwR8(ewram, vmAddr + off);
        }
        Cs78EwW8(ewram, vmAddr + 0x10u, frames);
    }
    x = ((u32)Cs78ReadS16(code, pc, 4u, calls ? calls->readS16 : 0, ctx)) << 12;
    y = ((u32)Cs78ReadS16(code, pc, 6u, calls ? calls->readS16 : 0, ctx)) << 12;
    z = ((u32)Cs78ReadS16(code, pc, 8u, calls ? calls->readS16 : 0, ctx)) << 12;
    sub2 = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    target = Cs78RomR32(rom, romSize, ((isBlueMoon != 0u) ? 0x0802C894u : 0x0802C890u) + sub2);
    if (calls && calls->indirectFn) {
        calls->indirectFn(ctx, target, x, y, z);
    }
    rem = (s32)Cs78EwR8(ewram, vmAddr + 0x10u) - 1;
    Cs78EwW8(ewram, vmAddr + 0x10u, (u32)rem);
    if (rem > 0) {
        return 0u;
    }
    if (calls && calls->clearWaitBit) {
        calls->clearWaitBit(ctx, 8u);
    }
    if (ioPc) {
        *ioPc = pc + 0x0Au;
    }
    return 1u;
}

/* 0x0802C8A0 (BM 0x0802C8A4): MoveAlongFacing (dat_0802C910 RS / 0x0802C914 BM) */
u32 RomGbaCsOp3E_MoveAlongFacingCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                   const u8 *rom, u32 romSize, u8 isBlueMoon,
                                   const struct RomGbaCsOp3ECalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 facing;
    u32 spd;
    u32 tableAddr;
    s32 dx, dy;
    s32 rem;

    if (Cs78EwR8(ewram, vmAddr + 0x12u) == 0u) {
        return 0u;
    }
    facing = (calls && calls->getPlayerFacing) ? calls->getPlayerFacing(ctx) : 0u;
    if (!calls || !calls->testWaitBit || calls->testWaitBit(ctx, 8u) == 0u) {
        u32 off, frames;
        if (calls && calls->setWaitBit) {
            calls->setWaitBit(ctx, 8u);
        }
        off = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
        if (off == 0xFFu) {
            frames = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
        } else {
            frames = Cs78EwR8(ewram, vmAddr + off);
        }
        Cs78EwW8(ewram, vmAddr + 0x10u, frames);
    }
    spd = Cs78ReadU16(code, pc, 3u, calls ? calls->readU16 : 0, ctx) << 8;
    tableAddr = (isBlueMoon != 0u) ? 0x0802C914u : 0x0802C910u;
    dx = Cs78RomRS8(rom, romSize, tableAddr + (facing << 1)) * (s32)spd;
    dy = Cs78RomRS8(rom, romSize, tableAddr + (facing << 1) + 1u) * (s32)spd;
    if (calls && calls->movePlayer) {
        calls->movePlayer(ctx, (u32)dx, (u32)dy, 0u);
    }
    rem = (s32)Cs78EwR8(ewram, vmAddr + 0x10u) - 1;
    Cs78EwW8(ewram, vmAddr + 0x10u, (u32)rem);
    if (rem > 0) {
        return 0u;
    }
    if (calls && calls->clearWaitBit) {
        calls->clearWaitBit(ctx, 8u);
    }
    if (ioPc) {
        *ioPc = pc + 5u;
    }
    return 1u;
}

/* 0x0802C920 (BM 0x0802C924): SetMoveStepsSpeed */
u32 RomGbaCsOp3F_SetMoveStepsSpeedCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                     const struct RomGbaCsOp3FCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 val = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 off = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (off != 0xFFu) {
        val = Cs78EwR8(ewram, vmAddr + off);
    }
    if (calls && calls->setMoveStepsSpeed) {
        calls->setMoveStepsSpeed(ctx, val);
    }
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}

/* 0x0802C940 (BM 0x0802C944): SetMoveStepsPtr */
u32 RomGbaCsOp40_SetMoveStepsPtrCb(const u8 *code, u32 *ioPc,
                                   const struct RomGbaCsOp40Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 ptr = Cs78ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);
    if (calls && calls->setMoveStepsPtr) {
        calls->setMoveStepsPtr(ctx, ptr);
    }
    if (ioPc) {
        *ioPc = pc + 5u;
    }
    return 1u;
}

/* 0x0802C954 (BM 0x0802C958): PlayerScaleAffine */
u32 RomGbaCsOp41_PlayerScaleAffineCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                     const struct RomGbaCsOp41Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 mode = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 a0, a1, a2;
    s32 rem;

    if (mode == 0u) {
        a0 = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
        a1 = Cs78ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
        a2 = Cs78ReadU8(code, pc, 4u, calls ? calls->readU8 : 0, ctx);
        if (calls && calls->setScale) {
            calls->setScale(ctx, a0, a1, a2);
        }
        if (ioPc) {
            *ioPc = pc + 5u;
        }
        return 1u;
    }
    if (mode == 1u) {
        if (calls && calls->resetScale) {
            calls->resetScale(ctx);
        }
        if (ioPc) {
            *ioPc = pc + 2u;
        }
        return 1u;
    }
    if (!calls || !calls->testWaitBit || calls->testWaitBit(ctx, 9u) == 0u) {
        if (calls && calls->setWaitBit) {
            calls->setWaitBit(ctx, 9u);
        }
        Cs78EwW8(ewram, vmAddr + 0x11u, Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx));
    }
    a0 = (u32)Cs78ReadS8(code, pc, 3u, calls ? calls->readS8 : 0, ctx);
    a1 = (u32)Cs78ReadS8(code, pc, 4u, calls ? calls->readS8 : 0, ctx);
    a2 = (u32)Cs78ReadS8(code, pc, 5u, calls ? calls->readS8 : 0, ctx);
    if (calls && calls->addScale) {
        calls->addScale(ctx, a0, a1, a2);
    }
    rem = (s32)Cs78EwR8(ewram, vmAddr + 0x11u) - 1;
    Cs78EwW8(ewram, vmAddr + 0x11u, (u32)rem);
    if (rem > 0) {
        return 0u;
    }
    if (calls && calls->clearWaitBit) {
        calls->clearWaitBit(ctx, 9u);
    }
    if (ioPc) {
        *ioPc = pc + 6u;
    }
    return 1u;
}

/* 0x0802C9DC (BM 0x0802C9E0): PlayerFlashTimer */
u32 RomGbaCsOp42_PlayerFlashTimerCb(const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOp42Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 mode = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (mode == 1u) {
        if (calls && calls->clearFlash) {
            calls->clearFlash(ctx);
        }
        if (ioPc) {
            *ioPc = pc + 2u;
        }
        return 1u;
    }
    {
        u32 timer = Cs78ReadU16(code, pc, 2u, calls ? calls->readU16 : 0, ctx);
        if (calls && calls->setFlash) {
            calls->setFlash(ctx, timer);
        }
        if (ioPc) {
            *ioPc = pc + 4u;
        }
    }
    return 1u;
}

/* 0x0802CA08 (BM 0x0802CA0C): SetPlayerFacing */
u32 RomGbaCsOp_SetPlayerFacingCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                 const struct RomGbaCsOpFacingCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 off = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 val;
    u32 mode;

    if (off == 0xFFu) {
        val = Cs78ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
    } else {
        val = Cs78EwR8(ewram, vmAddr + off);
    }
    mode = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    if (mode != 0u) {
        u32 cur = (calls && calls->getPlayerFacing) ? calls->getPlayerFacing(ctx) : 0u;
        val = cur + val;
    }
    if (calls && calls->setPlayerFacing) {
        calls->setPlayerFacing(ctx, val);
    }
    if (ioPc) {
        *ioPc = pc + 4u;
    }
    return 1u;
}

/* 0x0802CA3C (BM 0x0802CA40): CopyNpcPosToPlayer */
u32 RomGbaCsOp_CopyNpcPosToPlayerCb(const u8 *ewram, const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOpCopyNpcCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 npcIdx = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 npcAddr = 0x02006140u + npcIdx * 0xD8u;
    u32 b2;

    if (calls && calls->setPlayerPos) {
        calls->setPlayerPos(ctx,
                            Cs78EwR32(ewram, npcAddr + 0x24u),
                            Cs78EwR32(ewram, npcAddr + 0x28u),
                            Cs78EwR32(ewram, npcAddr + 0x2Cu));
    }
    if (calls && calls->setPlayerFacing) {
        calls->setPlayerFacing(ctx, Cs78EwR8(ewram, npcAddr + 0x14u));
    }
    b2 = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    if (calls && calls->sub080A6ED2) {
        calls->sub080A6ED2(ctx, b2);
    }
    if (ioPc) {
        *ioPc = pc + 3u;
    }
    return 1u;
}

/* 0x0802CA74 (BM 0x0802CA78): ObjKind5Dispatch (dat_0802CA94 RS / 0x0802CA98 BM) */
u32 RomGbaCsOp_ObjKind5DispatchCb(const u8 *code, u32 *ioPc,
                                  const u8 *rom, u32 romSize, u8 isBlueMoon,
                                  const struct RomGbaCsOpObj5DispCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 param = Cs78ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 idx = (param & 0xF0u) >> 2;
    u32 tableAddr = (isBlueMoon != 0u) ? 0x0802CA98u : 0x0802CA94u;
    u32 target = Cs78RomR32(rom, romSize, tableAddr + idx);
    if (calls && calls->indirectFn) {
        return calls->indirectFn(ctx, target, param);
    }
    return 0u;
}

/* 0x0802CAA8 (BM 0x0802CAAC): SpawnObjKind5 */
u32 RomGbaCsOp43_SpawnObjKind5Cb(u8 *ewram, u32 vmAddr, u32 r4Param, const u8 *code, u32 *ioPc,
                                 const struct RomGbaCsOp43Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 slotPtrAddr = vmAddr + ((r4Param & 0xFu) << 2) + 0x44u;
    u32 a0 = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 x = Cs78ReadU16(code, pc, 3u, calls ? calls->readU16 : 0, ctx) << 16;
    u32 y = Cs78ReadU16(code, pc, 5u, calls ? calls->readU16 : 0, ctx) << 16;
    u32 z = Cs78ReadU16(code, pc, 7u, calls ? calls->readU16 : 0, ctx) << 16;
    u32 a4 = Cs78ReadU32(code, pc, 9u, calls ? calls->readU32 : 0, ctx);
    u32 objAddr = (calls && calls->spawnObjKind5)
        ? calls->spawnObjKind5(ctx, a0, x, y, z, a4) : 0u;

    Cs78EwW32(ewram, slotPtrAddr, objAddr);
    if (ioPc) {
        *ioPc = pc + 0x0Du;
    }
    return 1u;
}

/* 0x0802CAF2 (BM 0x0802CAF6): SpawnObjKind5Rel */
u32 RomGbaCsOp44_SpawnObjKind5RelCb(u8 *ewram, u32 vmAddr, u32 r4Param, const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOp44Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 slotPtrAddr = vmAddr + ((r4Param & 0xFu) << 2) + 0x44u;
    u32 px = 0u, py = 0u, pz = 0u;
    u32 x, y, z, a0, a4, objAddr;

    if (calls && calls->getPlayerPos) {
        calls->getPlayerPos(ctx, &px, &py, &pz);
    }
    x = (Cs78ReadU16(code, pc, 3u, calls ? calls->readU16 : 0, ctx) << 16) + px;
    y = (Cs78ReadU16(code, pc, 5u, calls ? calls->readU16 : 0, ctx) << 16) + py;
    z = (Cs78ReadU16(code, pc, 7u, calls ? calls->readU16 : 0, ctx) << 16) + pz;
    a0 = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    a4 = Cs78ReadU32(code, pc, 9u, calls ? calls->readU32 : 0, ctx);
    objAddr = (calls && calls->spawnObjKind5)
        ? calls->spawnObjKind5(ctx, a0, x, y, z, a4) : 0u;

    Cs78EwW32(ewram, slotPtrAddr, objAddr);
    if (ioPc) {
        *ioPc = pc + 0x0Du;
    }
    return 1u;
}

/* 0x0802CB56 (BM 0x0802CB5A): SpawnObjKind5AtSlot */
u32 RomGbaCsOp45_SpawnObjKind5AtSlotCb(u8 *ewram, u32 vmAddr, u32 r4Param, const u8 *code, u32 *ioPc,
                                       const struct RomGbaCsOp43Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 slotPtrAddr = vmAddr + ((r4Param & 0xFu) << 2) + 0x44u;
    u32 npcIdx = Cs78ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    u32 npcAddr = 0x02006140u + npcIdx * 0xD8u;
    u32 nx = Cs78EwR32(ewram, npcAddr + 0x24u);
    u32 ny = Cs78EwR32(ewram, npcAddr + 0x28u);
    u32 nz = Cs78EwR32(ewram, npcAddr + 0x2Cu);
    u32 x = (Cs78ReadU16(code, pc, 4u, calls ? calls->readU16 : 0, ctx) << 16) + nx;
    u32 y = (Cs78ReadU16(code, pc, 6u, calls ? calls->readU16 : 0, ctx) << 16) + ny;
    u32 z = (Cs78ReadU16(code, pc, 8u, calls ? calls->readU16 : 0, ctx) << 16) + nz;
    u32 a0 = Cs78ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
    u32 a4 = Cs78ReadU32(code, pc, 0x0Au, calls ? calls->readU32 : 0, ctx);
    u32 objAddr = (calls && calls->spawnObjKind5)
        ? calls->spawnObjKind5(ctx, a0, x, y, z, a4) : 0u;

    Cs78EwW32(ewram, slotPtrAddr, objAddr);
    if (ioPc) {
        *ioPc = pc + 0x0Eu;
    }
    return 1u;
}

/* 0x0802CBCA (BM 0x0802CBCE): DeleteObjKind5 (preserves ROM quirk: writes 0 to [objAddr + slotOff]) */
u32 RomGbaCsOp46_DeleteObjKind5Cb(u8 *ewram, u32 vmAddr, u32 r4Param, u32 *ioPc,
                                  const struct RomGbaCsOp46Calls *calls, void *ctx)
{
    u32 slotOff = ((r4Param & 0xFu) << 2) + 0x44u;
    u32 objAddr = Cs78EwR32(ewram, vmAddr + slotOff);
    if (objAddr != 0u) {
        Cs78EwW32(ewram, objAddr + slotOff, 0u);
        if (calls && calls->deleteObjKind5) {
            calls->deleteObjKind5(ctx, objAddr);
        }
    }
    if (ioPc) {
        *ioPc += 2u;
    }
    return 1u;
}

/* 0x0802CBEC (BM 0x0802CBF0): DeleteObjKind5All */
u32 RomGbaCsOp47_DeleteObjKind5AllCb(u8 *ewram, u32 vmAddr, u32 *ioPc,
                                     const struct RomGbaCsOp46Calls *calls, void *ctx)
{
    u32 off;
    for (off = 0x44u; off <= 0x60u; off += 4u) {
        u32 objAddr = Cs78EwR32(ewram, vmAddr + off);
        if (objAddr != 0u) {
            Cs78EwW32(ewram, vmAddr + off, 0u);
            if (calls && calls->deleteObjKind5) {
                calls->deleteObjKind5(ctx, objAddr);
            }
        }
    }
    if (ioPc) {
        *ioPc += 2u;
    }
    return 1u;
}

/* 0x080A6EDC (BM 0x080A6EE8): PlayerGetFacing */
u32 RomGbaPlayerGetFacing(const u8 *ewram, u32 slAddr)
{
    u32 gsAddr = Cs78EwR32(ewram, slAddr + 0x40u);
    u32 plAddr = Cs78EwR32(ewram, gsAddr + 0x28u);
    return Cs78EwR8(ewram, plAddr + 0x10u);
}

/* 0x080A6DDA (BM 0x080A6DE6): PlayerGetPos (returns r0=X, writes outX/outY/outZ) */
u32 RomGbaPlayerGetPos(const u8 *ewram, u32 slAddr, u32 *outX, u32 *outY, u32 *outZ)
{
    u32 gsAddr = Cs78EwR32(ewram, slAddr + 0x40u);
    u32 plAddr = Cs78EwR32(ewram, gsAddr + 0x28u);
    u32 x = Cs78EwR32(ewram, plAddr + 0x24u);
    u32 y = Cs78EwR32(ewram, plAddr + 0x28u);
    u32 z = Cs78EwR32(ewram, plAddr + 0x2Cu);
    if (outX) {
        *outX = x;
    }
    if (outY) {
        *outY = y;
    }
    if (outZ) {
        *outZ = z;
    }
    return x;
}
