#include "modern_api.h"
#include "core_ewram_rom.h"

/*
 * core_timefreeze_rom.c (cprep52 EWRAM rewrite)
 *
 * ROM-traced Time-Freeze / Support-Object Turn Arbiter (0x0203BF90, 2 x 0x50 B)
 * and Support Chip lifecycle state handlers from MMBN4 (RS/BM, RS == BM):
 *   - 0x080090FE (sub_080090FE): RomTimeFreezeSlotGet (20 callers)
 *   - 0x08009108 (sub_08009108): RomTimeFreezeClearAll
 *   - 0x08008B4C (sub_08008B4C): RomTimeFreezeSetState (13 callers)
 *   - 0x08008B5A (sub_08008B5A): RomTimeFreezeGetState (9 callers)
 *   - 0x08008B64 (sub_08008B64): RomTimeFreezeRelease (3 callers)
 *   - 0x08008B74 (sub_08008B74): RomTimeFreezeSetActiveSide (2 callers)
 *   - 0x08008B8A (sub_08008B8A): RomTimeFreezeIsActiveSide (3 callers)
 *   - 0x08008BA0 (sub_08008BA0): RomTimeFreezeIsInitiator (2 callers)
 *   - 0x08008BD8 (sub_08008BD8): RomSupportObjBegin / BN4_SUPPORT_OBJECT_BEGIN
 *   - 0x08008BF8 (sub_08008BF8): RomSupportObjWait / BN4_SUPPORT_OBJECT_WAIT
 *   - 0x08008EB8 (sub_08008EB8): RomSupportObjDone / BN4_SUPPORT_OBJECT_DONE
 *   - 0x08008EEE (sub_08008EEE): RomSupportObjEnd / BN4_SUPPORT_OBJECT_END
 *
 * All slot accesses use EWRAM address 0x0203BF90 + side * 0x50 with ew_r8/ew_w8/ew_r32/ew_w32.
 */

#define ROM_TIMEFREEZE_BASE   0x0203BF90u
#define ROM_TIMEFREEZE_STRIDE 0x50u

/* RS/BM 0x080090FE (sub_080090FE): 0x0203BF90 + side * 0x50 */
u32 RomTimeFreezeSlotGet(u32 side)
{
    return ROM_TIMEFREEZE_BASE + side * ROM_TIMEFREEZE_STRIDE;
}

/* RS/BM 0x08009108 (sub_08009108): zero both 0x50-byte slots (0xA0 bytes at 0x0203BF90) */
void RomTimeFreezeClearAll(u8 *ewram)
{
    u32 i;
    if (!ewram || !ew_ok(ROM_TIMEFREEZE_BASE, 0xA0u, 1u)) {
        return;
    }
    for (i = 0u; i < 0xA0u; i++) {
        ew_w8(ewram, ROM_TIMEFREEZE_BASE + i, 0u);
    }
}

/* RS/BM 0x08008B4C (sub_08008B4C): [slot + 0x01] = state */
void RomTimeFreezeSetState(u8 *ewram, u32 side, u8 state)
{
    u32 slot = RomTimeFreezeSlotGet(side);
    if (!ewram || !ew_ok(slot, 2u, 1u)) {
        return;
    }
    ew_w8(ewram, slot + 1u, state);
}

/* RS/BM 0x08008B5A (sub_08008B5A): return [slot + 0x01] */
u8 RomTimeFreezeGetState(const u8 *ewram, u32 side)
{
    u32 slot = RomTimeFreezeSlotGet(side);
    if (!ewram || !ew_ok(slot, 2u, 1u)) {
        return 0u;
    }
    return ew_r8(ewram, slot + 1u);
}

/* RS/BM 0x08008B64 (sub_08008B64): [slot + 0x01] = 0; [slot + 0x08] = 0 (u32 ownerObj) */
void RomTimeFreezeRelease(u8 *ewram, u32 side)
{
    u32 slot = RomTimeFreezeSlotGet(side);
    if (!ewram || !ew_ok(slot, 0x0Cu, 4u)) {
        return;
    }
    ew_w8(ewram, slot + 1u, 0u);
    ew_w32(ewram, slot + 8u, 0u);
}

/* RS/BM 0x08008B74 (sub_08008B74): set [slot0 + 0] = side and [slot1 + 0] = side */
void RomTimeFreezeSetActiveSide(u8 *ewram, u8 side)
{
    u32 s0 = RomTimeFreezeSlotGet(0u);
    u32 s1 = RomTimeFreezeSlotGet(1u);
    if (!ewram || !ew_ok(s0, 1u, 1u) || !ew_ok(s1, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, s0, side);
    ew_w8(ewram, s1, side);
}

/* RS/BM 0x08008B8A (sub_08008B8A): 1 if [slot + 0x00] == side else 0 */
u32 RomTimeFreezeIsActiveSide(const u8 *ewram, u32 side)
{
    u32 slot = RomTimeFreezeSlotGet(side);
    if (!ewram || !ew_ok(slot, 1u, 1u)) {
        return 0u;
    }
    return ((u32)ew_r8(ewram, slot) == side) ? 1u : 0u;
}

/* RS/BM 0x08008BA0 (sub_08008BA0): 1 if [slot + 0x03] == side else 0 */
u32 RomTimeFreezeIsInitiator(const u8 *ewram, u32 side)
{
    u32 slot = RomTimeFreezeSlotGet(side);
    if (!ewram || !ew_ok(slot, 4u, 1u)) {
        return 0u;
    }
    return ((u32)ew_r8(ewram, slot + 3u) == side) ? 1u : 0u;
}

/* RS/BM 0x08008BD8 (BN4_SUPPORT_OBJECT_BEGIN):
 * Transitions [obj+0x08] = 4. Returns 0x04 if battle time-stop flag should be set. */
u8 RomSupportObjBegin(u8 *ewram, u32 objAddr)
{
    u8 setFlag = 0u;
    if (!ewram || !ew_ok(objAddr, 0x17u, 1u)) {
        return 0u;
    }
    if (RomTimeFreezeIsInitiator(ewram, (u32)ew_r8(ewram, objAddr + 0x16u)) != 0u) {
        setFlag = 0x04u;
    }
    ew_w8(ewram, objAddr + 8u, 4u);
    return setFlag;
}

/* RS/BM 0x08008BF8 (BN4_SUPPORT_OBJECT_WAIT):
 * On first call ([obj+0x0B] == 0): requests dim fade (0x3C, step 4), zeroes [obj+0x20],
 * sets [obj+0x0B] = 4. Increments [obj+0x20]; once fadeBusy == 0, advances [obj+0x09] += 4
 * and clears [obj+0x0A]/[obj+0x0B]. Returns 1 if dim fade was started this frame. */
u8 RomSupportObjWait(u8 *ewram, u32 objAddr, u8 fadeBusy)
{
    u8 startedFade = 0u;
    if (!ewram || !ew_ok(objAddr, 0x22u, 2u)) {
        return 0u;
    }
    if (ew_r8(ewram, objAddr + 0x0Bu) == 0u) {
        startedFade = 1u; /* caller runs ScreenFadeStart(0x3C, 4) */
        ew_w16(ewram, objAddr + 0x20u, 0u);
        ew_w8(ewram, objAddr + 0x0Bu, 4u);
    }
    ew_w16(ewram, objAddr + 0x20u, (u16)(ew_r16(ewram, objAddr + 0x20u) + 1u));
    if (fadeBusy == 0u) {
        ew_w8(ewram, objAddr + 9u, (u8)(ew_r8(ewram, objAddr + 9u) + 4u));
        ew_w8(ewram, objAddr + 0x0Au, 0u);
        ew_w8(ewram, objAddr + 0x0Bu, 0u);
    }
    return startedFade;
}

/* RS/BM 0x08008EB8 (BN4_SUPPORT_OBJECT_DONE):
 * Starts undim fade (0x38, step 4) only if opponent state is 0 or 5; else skips fade
 * straight to [obj+0x08] = 8. Once fadeBusy == 0, sets [obj+0x08] = 8 (clearing +9/+A/+B).
 * Returns 1 if undim fade was started this frame. */
u8 RomSupportObjDone(u8 *ewram, u32 objAddr, u8 fadeBusy)
{
    u8 startedUndim = 0u;
    if (!ewram || !ew_ok(objAddr, 0x17u, 1u)) {
        return 0u;
    }
    if (ew_r8(ewram, objAddr + 0x0Bu) == 0u) {
        u32 oppSide = (u32)(ew_r8(ewram, objAddr + 0x16u) ^ 1u);
        u8 oppState = RomTimeFreezeGetState(ewram, oppSide);
        if (oppState == 5u || oppState == 0u) {
            startedUndim = 1u; /* caller runs ScreenFadeStart(0x38, 4) */
            ew_w8(ewram, objAddr + 0x0Bu, 4u);
        } else {
            ew_w8(ewram, objAddr + 8u, 8u);
            ew_w8(ewram, objAddr + 9u, 0u);
            ew_w8(ewram, objAddr + 0x0Au, 0u);
            ew_w8(ewram, objAddr + 0x0Bu, 0u);
            return 0u;
        }
    }
    if (fadeBusy == 0u) {
        ew_w8(ewram, objAddr + 8u, 8u);
        ew_w8(ewram, objAddr + 9u, 0u);
        ew_w8(ewram, objAddr + 0x0Au, 0u);
        ew_w8(ewram, objAddr + 0x0Bu, 0u);
    }
    return startedUndim;
}

/* RS/BM 0x08008EEE (BN4_SUPPORT_OBJECT_END):
 * Releases time-freeze turn, forces opponent support object to immediate end if initiator,
 * sets *outClearTimeStopFlag = 0x04 when initiator clears time-stop, and returns 1 when
 * the object should be freed (0 if still waiting on opponent). */
u8 RomSupportObjEnd(u8 *ewram, u32 objAddr, u8 *outClearTimeStopFlag)
{
    u32 side;
    u32 oppSide;
    u8 oppState;

    if (outClearTimeStopFlag) {
        *outClearTimeStopFlag = 0u;
    }
    if (!ewram || !ew_ok(objAddr, 0x17u, 1u)) {
        return 1u;
    }
    if (ew_r8(ewram, objAddr + 0x0Bu) != 0u) {
        return 1u; /* immediate free */
    }

    side = (u32)ew_r8(ewram, objAddr + 0x16u);
    RomTimeFreezeSetState(ewram, side, 5u);
    oppSide = side ^ 1u;
    oppState = RomTimeFreezeGetState(ewram, oppSide);
    if (oppState != 5u && oppState != 0u) {
        return 0u; /* wait for opponent counter-dim to finish */
    }

    if (RomTimeFreezeIsInitiator(ewram, side) != 0u) {
        u32 oppSlot = RomTimeFreezeSlotGet(oppSide);
        if (ew_ok(oppSlot, 0x0Cu, 4u)) {
            u32 oppObj = ew_r32(ewram, oppSlot + 8u);
            if (oppObj != 0u && ew_ok(oppObj, 0x0Cu, 1u)) {
                ew_w8(ewram, oppObj + 8u, 8u);
                ew_w8(ewram, oppObj + 9u, 0u);
                ew_w8(ewram, oppObj + 0x0Au, 0u);
                ew_w8(ewram, oppObj + 0x0Bu, 4u);
            }
        }
        RomTimeFreezeRelease(ewram, oppSide);
        if (outClearTimeStopFlag) {
            *outClearTimeStopFlag = 0x04u;
        }
    }

    RomTimeFreezeSetState(ewram, side, 0u);
    RomTimeFreezeRelease(ewram, side);
    return 1u;
}
