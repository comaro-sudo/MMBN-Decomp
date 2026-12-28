/*
 * core_camera_rom.c — ROM-traced Camera Shake & Battle Appear-Bits helpers
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon:
 *   - 0x08025FE0  BN4_CAMERA_SHAKE      (`code_02.s`, 2 callers; 0 CPSR-flag callers)
 *   - 0x08026068  BN4_SHAKE_TABLE       (RS == BM: 4 x {mask, centreQ16})
 *   - 0x0802608C  BN4_CAMERA_SHAKE_SET  (`code_02.s`, 53 callers; 0 CPSR-flag callers)
 *   - 0x080019A8  BN4_APPEAR_BITS_SET   (`code_00.s`, 6 callers)
 *   - 0x080019B4  BN4_APPEAR_BITS_CLEAR (`code_00.s`, 1 caller)
 *   - 0x080019C0  BN4_APPEAR_BITS_GET   (`code_00.s`, 19 callers)
 *   - 0x080019C8  BN4_APPEAR_BITS_WRITE (`code_00.s`, 1 caller)
 */

#include "modern_api.h"

struct RomShakeSpec {
    u32 mask;
    s32 centreQ16;
};

/* dat_08026068: BN4_SHAKE_TABLE (verified identical in RS & BM) */
static const struct RomShakeSpec sShakeTable[4] = {
    { 0x1u, 0x00010000 }, /* strength 0: [-1..0] px */
    { 0x3u, 0x00020000 }, /* strength 1: [-2..+1] px */
    { 0x7u, 0x00040000 }, /* strength 2: [-4..+3] px */
    { 0xFu, 0x00080000 }  /* strength 3: [-8..+7] px */
};

/* 0x0802608C: BN4_CAMERA_SHAKE_SET */
void RomCameraShakeSet(struct RomCameraShakeState *cam, u16 strength, u16 frames) {
    if (!cam) {
        return;
    }
    cam->shakeStrength = strength;
    cam->shakeFrames = frames;
}

/*
 * 0x08025FE0: BN4_CAMERA_SHAKE
 *   If paused in battle (inBattle && !timeStopped && battlePaused) or shakeFrames == 0,
 *   resets (outX, outY, outZ) = (baseX, baseY, baseZ) and mirrorDeltaX = 0.
 *   Otherwise decrements shakeFrames, draws two RNG samples masked by BN4_SHAKE_TABLE[strength],
 *   computes Q16.16 jitter offsets, and sets mirrorDeltaX = flipX ? (-2 * dx) : 0.
 */
void RomCameraShakeStep(struct RomCameraShakeState *cam,
                        u8 inBattle,
                        u8 timeStopped,
                        u8 battlePaused,
                        u8 flipX,
                        u32 *rngState) {
    u16 strength;
    u32 mask;
    s32 centre;
    s32 dx;
    s32 dy;

    if (!cam) {
        return;
    }
    if ((inBattle && !timeStopped && battlePaused) || cam->shakeFrames == 0u || !rngState) {
        cam->outX = cam->baseX;
        cam->outY = cam->baseY;
        cam->outZ = cam->baseZ;
        cam->mirrorDeltaX = 0;
        return;
    }

    strength = cam->shakeStrength & 3u;
    mask = sShakeTable[strength].mask;
    centre = sShakeTable[strength].centreQ16;
    cam->shakeFrames = (u16)(cam->shakeFrames - 1u);

    dx = (s32)((StepRNG(rngState) & mask) << 16) - centre;
    cam->outX = cam->baseX + dx;
    cam->mirrorDeltaX = flipX ? (s32)((u32)(-dx) << 1) : 0;

    dy = (s32)((StepRNG(rngState) & mask) << 16) - centre;
    cam->outY = cam->baseY + dy;
    cam->outZ = cam->baseZ;
}

/* 0x080019A8 / 0x080019B4 / 0x080019C0 / 0x080019C8 */
void RomAppearBitsSet(u32 *appearBits, u32 mask) {
    if (appearBits) {
        *appearBits |= mask;
    }
}

void RomAppearBitsClear(u32 *appearBits, u32 mask) {
    if (appearBits) {
        *appearBits &= ~mask;
    }
}

u32 RomAppearBitsGet(const u32 *appearBits) {
    return appearBits ? *appearBits : 0u;
}

void RomAppearBitsWrite(u32 *appearBits, u32 value) {
    if (appearBits) {
        *appearBits = value;
    }
}
