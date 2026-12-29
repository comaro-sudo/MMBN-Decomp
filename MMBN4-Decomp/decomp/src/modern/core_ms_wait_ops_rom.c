#include "core_ewram_rom.h"

/*
 * core_ms_wait_ops_rom.c — cprep75
 *
 * ROM-traced EWRAM / callback forms for map-script and cutscene condition/wait ops
 * and their two EWRAM status leaves (19 functions):
 *   - 0x0802AA24 (BM 0x0802AA28): RomGbaMsOp08_JumpIfItemCountInRangeCb
 *   - 0x0802AA5A (BM 0x0802AA5E): RomGbaMsOp09_JumpIfChipPackCountInRangeCb
 *   - 0x0802AAAA (BM 0x0802AAAE): RomGbaMsOp0C_JumpIfMapColEqCb
 *   - 0x0802AADA (BM 0x0802AADE): RomGbaMsOp0D_JumpIfMapColNeCb
 *   - 0x0802AC1A (BM 0x0802AC1E): RomGbaMsOp17_JumpIfFadeNotBusyCb
 *   - 0x0802AC34 (BM 0x0802AC38): RomGbaMsOp18_JumpIfScreenEffectActiveCb
 *   - 0x0802AC4E (BM 0x0802AC52): RomGbaMsOp19_JumpIfCamWaitActiveCb
 *   - 0x0802AC6A (BM 0x0802AC6E): RomGbaMsOp1A_StartScreenFadeCb
 *   - 0x0802AD74 (BM 0x0802AD78): RomGbaMsOp22_CallNativeCb
 *   - 0x0802AD8E (BM 0x0802AD92): RomGbaMsOp23_StartCutsceneCb
 *   - 0x0802C478 (BM 0x0802C47C): RomGbaCsOp04_WaitDialogueMaskCb
 *   - 0x0802C49E (BM 0x0802C4A2): RomGbaCsOp05_WaitSubA6F4CEqCb
 *   - 0x0802C4B8 (BM 0x0802C4BC): RomGbaCsOp06_WaitSubA6E38ZeroCb
 *   - 0x0802C4CC (BM 0x0802C4D0): RomGbaCsOp07_WaitFadeDoneCb
 *   - 0x0802C528 (BM 0x0802C52C): RomGbaCsOp0B_WaitScreenEffectDoneCb
 *   - 0x0802C53A (BM 0x0802C53E): RomGbaCsOp0C_WaitCam2DA1CCb
 *   - 0x0802C582 (BM 0x0802C586): RomGbaCsOp0F_WaitOverlayTaskDoneCb
 *   - 0x0800266C (BM 0x0800266C): RomGbaScreenFxIsActive
 *   - 0x080038C0 (BM 0x080038C0): RomGbaOverlayTaskIsActive
 */

static u32 Ms75EwR8(const u8 *ewram, u32 addr)
{
    return (ewram && ew_ok(addr, 1u, 1u)) ? ew_r8(ewram, addr) : 0u;
}

static u32 Ms75EwR32(const u8 *ewram, u32 addr)
{
    return (ewram && ew_ok(addr, 4u, 4u)) ? ew_r32(ewram, addr) : 0u;
}

static u32 Ms75ReadU8(const u8 *code, u32 pc, u32 off,
                      u32 (*fn)(void *ctx, u32 pc, u32 off), void *ctx)
{
    if (fn) {
        return fn(ctx, pc, off);
    }
    return code ? (u32)code[off] : 0u;
}

static u32 Ms75ReadU16(const u8 *code, u32 pc, u32 off,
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

static u32 Ms75ReadU32(const u8 *code, u32 pc, u32 off,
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

/* 0x0802AA24 (BM 0x0802AA28): op 0x08 JumpIfItemCountInRange */
u32 RomGbaMsOp08_JumpIfItemCountInRangeCb(const u8 *code, u32 *ioPc,
                                          const struct RomGbaMsOp08Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 itemId = Ms75ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    s32 count = (calls && calls->getItemCount) ? (s32)calls->getItemCount(ctx, itemId) : 0;
    s32 lo = (s32)Ms75ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
    s32 hi = (s32)Ms75ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);

    if (count < lo || count > hi) {
        if (ioPc) {
            *ioPc = pc + 8u;
        }
        return 1u;
    }
    if (ioPc) {
        *ioPc = Ms75ReadU32(code, pc, 4u, calls ? calls->readU32 : 0, ctx);
    } else {
        (void)Ms75ReadU32(code, pc, 4u, calls ? calls->readU32 : 0, ctx);
    }
    return 1u;
}

/* 0x0802AA5A (BM 0x0802AA5E): op 0x09 JumpIfChipPackCountInRange */
u32 RomGbaMsOp09_JumpIfChipPackCountInRangeCb(const u8 *code, u32 *ioPc,
                                              const struct RomGbaMsOp09Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 chipCode = Ms75ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
    u32 chipId;
    s32 count;
    s32 lo;
    s32 hi;

    if (chipCode == 0xFFu) {
        chipId = Ms75ReadU16(code, pc, 1u, calls ? calls->readU16 : 0, ctx);
        count = (calls && calls->chipPackCountById)
            ? (s32)calls->chipPackCountById(ctx, chipId) : 0;
    } else {
        chipId = Ms75ReadU16(code, pc, 1u, calls ? calls->readU16 : 0, ctx);
        count = (calls && calls->chipPackCount)
            ? (s32)calls->chipPackCount(ctx, chipId, chipCode) : 0;
    }

    lo = (s32)Ms75ReadU8(code, pc, 4u, calls ? calls->readU8 : 0, ctx);
    hi = (s32)Ms75ReadU8(code, pc, 5u, calls ? calls->readU8 : 0, ctx);
    if (count < lo || count > hi) {
        if (ioPc) {
            *ioPc = pc + 0x0Au;
        }
        return 1u;
    }
    {
        u32 target = Ms75ReadU32(code, pc, 6u, calls ? calls->readU32 : 0, ctx);
        if (ioPc) {
            *ioPc = target;
        }
    }
    return 1u;
}

/* 0x0802AAAA (BM 0x0802AAAE): op 0x0C JumpIfMapColEq */
u32 RomGbaMsOp0C_JumpIfMapColEqCb(const u8 *ewram, u32 slAddr, const u8 *code, u32 *ioPc,
                                  const struct RomGbaMsOp0CCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 gsAddr = Ms75EwR32(ewram, slAddr + 0x40u);
    u32 playerAddr = Ms75EwR32(ewram, gsAddr + 0x28u);
    u32 r1 = 0u;
    u32 r0 = (calls && calls->getMapCol) ? calls->getMapCol(ctx, playerAddr + 0x24u, &r1) : 0u;
    u32 val = (r0 != 0u) ? r0 : r1;
    u32 expected = Ms75ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);

    if (val != expected) {
        if (ioPc) {
            *ioPc = pc + 6u;
        }
        return 1u;
    }
    {
        u32 target = Ms75ReadU32(code, pc, 2u, calls ? calls->readU32 : 0, ctx);
        if (ioPc) {
            *ioPc = target;
        }
    }
    return 1u;
}

/* 0x0802AADA (BM 0x0802AADE): op 0x0D JumpIfMapColNe */
u32 RomGbaMsOp0D_JumpIfMapColNeCb(const u8 *ewram, u32 slAddr, const u8 *code, u32 *ioPc,
                                  const struct RomGbaMsOp0CCalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 gsAddr = Ms75EwR32(ewram, slAddr + 0x40u);
    u32 playerAddr = Ms75EwR32(ewram, gsAddr + 0x28u);
    u32 r1 = 0u;
    u32 r0 = (calls && calls->getMapCol) ? calls->getMapCol(ctx, playerAddr + 0x24u, &r1) : 0u;
    u32 val = (r0 != 0u) ? r0 : r1;
    u32 expected = Ms75ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);

    if (val == expected) {
        if (ioPc) {
            *ioPc = pc + 6u;
        }
        return 1u;
    }
    {
        u32 target = Ms75ReadU32(code, pc, 2u, calls ? calls->readU32 : 0, ctx);
        if (ioPc) {
            *ioPc = target;
        }
    }
    return 1u;
}

/* 0x0802AC1A (BM 0x0802AC1E): op 0x17 JumpIfFadeNotBusy */
u32 RomGbaMsOp17_JumpIfFadeNotBusyCb(const u8 *code, u32 *ioPc,
                                     const struct RomGbaMsOp17Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 target = Ms75ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);
    u32 res = (calls && calls->screenFadeCheck) ? calls->screenFadeCheck(ctx) : 0u;

    if (res == 0u) {
        if (ioPc) {
            *ioPc = target;
        }
        return 1u;
    }
    if (ioPc) {
        *ioPc = pc + 5u;
    }
    return 1u;
}

/* 0x0802AC34 (BM 0x0802AC38): op 0x18 JumpIfScreenEffectActive */
u32 RomGbaMsOp18_JumpIfScreenEffectActiveCb(const u8 *code, u32 *ioPc,
                                            const struct RomGbaMsOp18Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 target = Ms75ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);
    u32 active = (calls && calls->screenEffectIsActive) ? calls->screenEffectIsActive(ctx) : 0u;

    if (active != 0u) {
        if (ioPc) {
            *ioPc = target;
        }
        return 1u;
    }
    if (ioPc) {
        *ioPc = pc + 5u;
    }
    return 1u;
}

/* 0x0802AC4E (BM 0x0802AC52): op 0x19 JumpIfCamWaitActive */
u32 RomGbaMsOp19_JumpIfCamWaitActiveCb(const u8 *code, u32 *ioPc,
                                       const struct RomGbaMsOp19Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 target = Ms75ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);
    u32 active = (calls && calls->camWaitCheck) ? calls->camWaitCheck(ctx, 1u) : 0u;

    if (active != 0u) {
        if (ioPc) {
            *ioPc = target;
        }
        return 1u;
    }
    if (ioPc) {
        *ioPc = pc + 5u;
    }
    return 1u;
}

/* 0x0802AC6A (BM 0x0802AC6E): op 0x1A StartScreenFade */
u32 RomGbaMsOp1A_StartScreenFadeCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                   const struct RomGbaMsOp1ACalls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 off = Ms75ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 mode;
    u32 speed;

    if (off != 0xFFu) {
        mode = Ms75EwR8(ewram, vmAddr + off);
        speed = Ms75EwR8(ewram, vmAddr + off + 1u);
    } else {
        mode = Ms75ReadU8(code, pc, 2u, calls ? calls->readU8 : 0, ctx);
        speed = Ms75ReadU8(code, pc, 3u, calls ? calls->readU8 : 0, ctx);
    }
    if (calls && calls->screenFadeStart) {
        calls->screenFadeStart(ctx, mode, speed);
    }
    if (ioPc) {
        *ioPc = pc + 4u;
    }
    return 1u;
}

/* 0x0802AD74 (BM 0x0802AD78): op 0x22 CallNative */
u32 RomGbaMsOp22_CallNativeCb(const u8 *code, u32 *ioPc,
                              const struct RomGbaMsOp22Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 arg0 = Ms75ReadU32(code, pc, 5u, calls ? calls->readU32 : 0, ctx);
    u32 target = Ms75ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);

    if (calls && calls->indirectFn) {
        calls->indirectFn(ctx, target, arg0);
    }
    if (ioPc) {
        *ioPc = pc + 9u;
    }
    return 1u;
}

/* 0x0802AD8E (BM 0x0802AD92): op 0x23 StartCutscene */
u32 RomGbaMsOp23_StartCutsceneCb(const u8 *code, u32 *ioPc,
                                 const struct RomGbaMsOp23Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 arg1 = Ms75ReadU32(code, pc, 5u, calls ? calls->readU32 : 0, ctx);
    u32 arg0 = Ms75ReadU32(code, pc, 1u, calls ? calls->readU32 : 0, ctx);

    if (calls && calls->startCutscene) {
        calls->startCutscene(ctx, arg0, arg1);
    }
    if (ioPc) {
        *ioPc = pc + 9u;
    }
    return 1u;
}

/* 0x0802C478 (BM 0x0802C47C): cutscene op 0x04 WaitDialogueMask */
u32 RomGbaCsOp04_WaitDialogueMaskCb(const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOp04Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 mask = Ms75ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 res1 = (calls && calls->dialogueIsBusy) ? calls->dialogueIsBusy(ctx, mask & 0x80u) : 0u;

    if (res1 != 0u) {
        u32 res2 = (calls && calls->dialogueIsBusy) ? calls->dialogueIsBusy(ctx, mask & 0x38u) : 0u;
        if (res2 == 0u) {
            return 0u;
        }
    }
    if (ioPc) {
        *ioPc = pc + 2u;
    }
    return 1u;
}

/* 0x0802C49E (BM 0x0802C4A2): cutscene op 0x05 WaitSubA6F4CEq */
u32 RomGbaCsOp05_WaitSubA6F4CEqCb(const u8 *code, u32 *ioPc,
                                  const struct RomGbaCsOp05Calls *calls, void *ctx)
{
    u32 pc = ioPc ? *ioPc : 0u;
    u32 expected = Ms75ReadU8(code, pc, 1u, calls ? calls->readU8 : 0, ctx);
    u32 val = (calls && calls->getSubA6F4C) ? calls->getSubA6F4C(ctx) : 0u;

    if (val == expected) {
        if (ioPc) {
            *ioPc = pc + 2u;
        }
        return 1u;
    }
    return 0u;
}

/* 0x0802C4B8 (BM 0x0802C4BC): cutscene op 0x06 WaitSubA6E38Zero */
u32 RomGbaCsOp06_WaitSubA6E38ZeroCb(u32 *ioPc,
                                    const struct RomGbaCsOp06Calls *calls, void *ctx)
{
    u32 val = (calls && calls->getSubA6E38) ? calls->getSubA6E38(ctx) : 0u;

    if (val == 0u) {
        if (ioPc) {
            *ioPc += 1u;
        }
        return 1u;
    }
    return 0u;
}

/* 0x0802C4CC (BM 0x0802C4D0): cutscene op 0x07 WaitFadeDone */
u32 RomGbaCsOp07_WaitFadeDoneCb(u32 *ioPc,
                                const struct RomGbaCsOp07Calls *calls, void *ctx)
{
    u32 res = (calls && calls->screenFadeCheck) ? calls->screenFadeCheck(ctx) : 0u;

    if (res != 0u) {
        if (ioPc) {
            *ioPc += 1u;
        }
        return 1u;
    }
    return 0u;
}

/* 0x0802C528 (BM 0x0802C52C): cutscene op 0x0B WaitScreenEffectDone */
u32 RomGbaCsOp0B_WaitScreenEffectDoneCb(u32 *ioPc,
                                        const struct RomGbaCsOp0BCalls *calls, void *ctx)
{
    u32 active = (calls && calls->screenEffectIsActive) ? calls->screenEffectIsActive(ctx) : 0u;

    if (active == 0u) {
        if (ioPc) {
            *ioPc += 1u;
        }
        return 1u;
    }
    return 0u;
}

/* 0x0802C53A (BM 0x0802C53E): cutscene op 0x0C WaitCam2DA1C */
u32 RomGbaCsOp0C_WaitCam2DA1CCb(u32 *ioPc,
                                const struct RomGbaCsOp0CCalls *calls, void *ctx)
{
    u32 active = (calls && calls->camWaitCheck) ? calls->camWaitCheck(ctx, 1u) : 0u;

    if (active == 0u) {
        if (ioPc) {
            *ioPc += 1u;
        }
        return 1u;
    }
    return 0u;
}

/* 0x0802C582 (BM 0x0802C586): cutscene op 0x0F WaitOverlayTaskDone */
u32 RomGbaCsOp0F_WaitOverlayTaskDoneCb(u32 *ioPc,
                                       const struct RomGbaCsOp0FCalls *calls, void *ctx)
{
    u32 active = (calls && calls->overlayTaskIsActive) ? calls->overlayTaskIsActive(ctx) : 0u;

    if (active == 0u) {
        if (ioPc) {
            *ioPc += 1u;
        }
        return 1u;
    }
    return 0u;
}

/* 0x0800266C (BM 0x0800266C): ScreenEffect_IsActive (r0 = byte at 0x0200AAC0, Z set) */
u32 RomGbaScreenFxIsActive(const u8 *ewram)
{
    return Ms75EwR8(ewram, 0x0200AAC0u);
}

/* 0x080038C0 (BM 0x080038C0): OverlayTask_IsActive (r0 = byte at 0x020004D0, Z set) */
u32 RomGbaOverlayTaskIsActive(const u8 *ewram)
{
    return Ms75EwR8(ewram, 0x020004D0u);
}
