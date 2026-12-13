#include "modern_api.h"

/*
 * core_timefreeze_rom.c
 *
 * ROM-traced Time-Freeze / Support-Object Turn Arbiter (0x0203BF90, 2 x 0x50 B)
 * and Support Chip lifecycle state handlers from MMBN4 (RS/BM):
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
 * Total: 52 direct ROM callers + state-table dispatch, 0 CPSR-flag callers.
 */

/* sub_080090FE: 0x0203BF90 + side * 0x50 */
struct RomTimeFreezeSlot *RomTimeFreezeSlotGet(struct RomTimeFreezeSlot slots[2], u8 side)
{
    if (!slots || side >= 2u) {
        return 0;
    }
    return &slots[side];
}

/* sub_08009108: zero both 0x50-byte slots (0xA0 bytes) */
void RomTimeFreezeClearAll(struct RomTimeFreezeSlot slots[2])
{
    u32 i;
    if (!slots) {
        return;
    }
    for (i = 0u; i < 2u; i++) {
        slots[i].activeSide00 = 0u;
        slots[i].state01 = 0u;
        slots[i].initiatorSide03 = 0u;
        slots[i].ownerObj08 = 0;
    }
}

/* sub_08008B4C: slots[side].state01 = state */
void RomTimeFreezeSetState(struct RomTimeFreezeSlot slots[2], u8 side, u8 state)
{
    struct RomTimeFreezeSlot *s = RomTimeFreezeSlotGet(slots, side);
    if (s) {
        s->state01 = state;
    }
}

/* sub_08008B5A: return slots[side].state01 */
u8 RomTimeFreezeGetState(const struct RomTimeFreezeSlot slots[2], u8 side)
{
    if (!slots || side >= 2u) {
        return 0u;
    }
    return slots[side].state01;
}

/* sub_08008B64: slots[side].state01 = 0; slots[side].ownerObj08 = NULL */
void RomTimeFreezeRelease(struct RomTimeFreezeSlot slots[2], u8 side)
{
    struct RomTimeFreezeSlot *s = RomTimeFreezeSlotGet(slots, side);
    if (s) {
        s->state01 = 0u;
        s->ownerObj08 = 0;
    }
}

/* sub_08008B74: set activeSide00 on both sides */
void RomTimeFreezeSetActiveSide(struct RomTimeFreezeSlot slots[2], u8 side)
{
    if (!slots) {
        return;
    }
    slots[0].activeSide00 = side;
    slots[1].activeSide00 = side;
}

/* sub_08008B8A: 1 if slots[side].activeSide00 == side else 0 */
u32 RomTimeFreezeIsActiveSide(const struct RomTimeFreezeSlot slots[2], u8 side)
{
    if (!slots || side >= 2u) {
        return 0u;
    }
    return (slots[side].activeSide00 == side) ? 1u : 0u;
}

/* sub_08008BA0: 1 if slots[side].initiatorSide03 == side else 0 */
u32 RomTimeFreezeIsInitiator(const struct RomTimeFreezeSlot slots[2], u8 side)
{
    if (!slots || side >= 2u) {
        return 0u;
    }
    return (slots[side].initiatorSide03 == side) ? 1u : 0u;
}

/* sub_08008BD8 (BN4_SUPPORT_OBJECT_BEGIN):
 * Transitions obj->state08 = 4. Returns 0x04 if battle time-stop flag should be set. */
u8 RomSupportObjBegin(struct RomSupportObjState *obj,
                      const struct RomTimeFreezeSlot slots[2])
{
    u8 setFlag = 0u;
    if (!obj) {
        return 0u;
    }
    if (RomTimeFreezeIsInitiator(slots, obj->side16) != 0u) {
        setFlag = 0x04u;
    }
    obj->state08 = 4u;
    return setFlag;
}

/* sub_08008BF8 (BN4_SUPPORT_OBJECT_WAIT):
 * On first call (sub0B == 0): requests dim fade (0x3C, step 4), zeroes waitFrames20,
 * sets sub0B = 4. Increments waitFrames20; once fadeBusy == 0, advances step09 += 4
 * and clears sub0A/sub0B. Returns 1 if dim fade was started this frame. */
u8 RomSupportObjWait(struct RomSupportObjState *obj, u8 fadeBusy)
{
    u8 startedFade = 0u;
    if (!obj) {
        return 0u;
    }
    if (obj->sub0B == 0u) {
        startedFade = 1u; /* caller runs ScreenFadeStart(0x3C, 4) */
        obj->waitFrames20 = 0u;
        obj->sub0B = 4u;
    }
    obj->waitFrames20++;
    if (fadeBusy == 0u) {
        obj->step09 = (u8)(obj->step09 + 4u);
        obj->sub0A = 0u;
        obj->sub0B = 0u;
    }
    return startedFade;
}

/* sub_08008EB8 (BN4_SUPPORT_OBJECT_DONE):
 * Starts undim fade (0x38, step 4) only if opponent state is 0 or 5; else skips fade
 * straight to state08 = 8. Once fadeBusy == 0, sets state08 = 8 (clearing step09/sub0A/sub0B).
 * Returns 1 if undim fade was started this frame. */
u8 RomSupportObjDone(struct RomSupportObjState *obj,
                     const struct RomTimeFreezeSlot slots[2],
                     u8 fadeBusy)
{
    u8 startedUndim = 0u;
    if (!obj) {
        return 0u;
    }
    if (obj->sub0B == 0u) {
        u8 oppState = RomTimeFreezeGetState(slots, (u8)(obj->side16 ^ 1u));
        if (oppState == 5u || oppState == 0u) {
            startedUndim = 1u; /* caller runs ScreenFadeStart(0x38, 4) */
            obj->sub0B = 4u;
        } else {
            obj->state08 = 8u;
            obj->step09 = 0u;
            obj->sub0A = 0u;
            obj->sub0B = 0u;
            return 0u;
        }
    }
    if (fadeBusy == 0u) {
        obj->state08 = 8u;
        obj->step09 = 0u;
        obj->sub0A = 0u;
        obj->sub0B = 0u;
    }
    return startedUndim;
}

/* sub_08008EEE (BN4_SUPPORT_OBJECT_END):
 * Releases time-freeze turn, forces opponent support object to immediate end if initiator,
 * sets *outClearTimeStopFlag = 0x04 when initiator clears time-stop, and returns 1 when
 * the object should be freed (0 if still waiting on opponent). */
u8 RomSupportObjEnd(struct RomSupportObjState *obj,
                    struct RomTimeFreezeSlot slots[2],
                    u8 *outClearTimeStopFlag)
{
    u8 oppSide;
    u8 oppState;

    if (outClearTimeStopFlag) {
        *outClearTimeStopFlag = 0u;
    }
    if (!obj) {
        return 1u;
    }
    if (obj->sub0B != 0u) {
        return 1u; /* immediate free */
    }

    RomTimeFreezeSetState(slots, obj->side16, 5u);
    oppSide = (u8)(obj->side16 ^ 1u);
    oppState = RomTimeFreezeGetState(slots, oppSide);
    if (oppState != 5u && oppState != 0u) {
        return 0u; /* wait for opponent counter-dim to finish */
    }

    if (RomTimeFreezeIsInitiator(slots, obj->side16) != 0u) {
        struct RomTimeFreezeSlot *oppSlot = RomTimeFreezeSlotGet(slots, oppSide);
        if (oppSlot && oppSlot->ownerObj08) {
            oppSlot->ownerObj08->state08 = 8u;
            oppSlot->ownerObj08->step09 = 0u;
            oppSlot->ownerObj08->sub0A = 0u;
            oppSlot->ownerObj08->sub0B = 4u;
        }
        RomTimeFreezeRelease(slots, oppSide);
        if (outClearTimeStopFlag) {
            *outClearTimeStopFlag = 0x04u;
        }
    }

    RomTimeFreezeSetState(slots, obj->side16, 0u);
    RomTimeFreezeRelease(slots, obj->side16);
    return 1u;
}
