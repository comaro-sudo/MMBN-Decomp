/*
 * core_physics_rom.c — ROM-traced 2D/3D trig, angle, and parabolic trajectory math
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s:
 *   0x08001760  Atan2_8Bit
 *   0x0800176E  VecToCardinalDir4
 *   0x080017A8  PolarToCartesian
 *   0x080017C8  CardinalDirToVec
 *   0x08001834  CalcParabolaVzAndFrames
 *   0x080018AE  CalcParabolaVelFromVz
 *   0x080018EC  CalcArcVelocityByApex
 *   0x08001956  CalcArcVelocityByFrames
 */

#include "modern_api.h"

/* Q8 quarter-wave cosine, trunc(256 * cos(i * pi / 128)) for i in 0..64: the
 * ROM's BN4_COS_TABLE (0x08005E18) is exactly this function over its 320 entries. */
static const s16 kCosQ8Quarter[65] = {
    256, 255, 255, 255, 254, 254, 253, 252,
    251, 249, 248, 246, 244, 243, 241, 238,
    236, 234, 231, 228, 225, 222, 219, 216,
    212, 209, 205, 201, 197, 193, 189, 185,
    181, 176, 171, 167, 162, 157, 152, 147,
    142, 136, 131, 126, 120, 115, 109, 103,
     97,  92,  86,  80,  74,  68,  62,  56,
     49,  43,  37,  31,  25,  18,  12,   6,
      0
};

static s32 cos_q8(u8 a) {
    if (a <= 64u) {
        return (s32)kCosQ8Quarter[a];
    }
    if (a <= 128u) {
        return -(s32)kCosQ8Quarter[128u - a];
    }
    if (a <= 192u) {
        return -(s32)kCosQ8Quarter[a - 128u];
    }
    return (s32)kCosQ8Quarter[256u - a];
}

static s32 sin_q8(u8 a) {
    return cos_q8((u8)(a - 64u));
}

/* GBA BIOS SWI 0x06 Div: truncating; the BIOS gives INT32_MIN / -1 = INT32_MIN
 * (no host trap). The callers here never divide by 0, which hangs the BIOS. */
static s32 bios_div(s32 num, s32 den, s32 *rem) {
    if (den == -1) {
        if (rem) { *rem = 0; }
        return (s32)(0u - (u32)num);
    }
    if (rem) { *rem = num % den; }
    return num / den;
}

/* Exact GBA BIOS SWI 0x08 integer square root: floor(sqrt(v)) */
u32 RomIsqrtU32(u32 v) {
    u32 bit = 1u << 30;
    u32 res = 0u;

    while (bit > v) {
        bit >>= 2;
    }
    while (bit != 0u) {
        if (v >= res + bit) {
            v -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

/* Exact GBA BIOS SWI 0x09 ArcTan polynomial on Q1.14 input [-16384..+16384] -> [-8192..+8192] */
static s32 bios_arctan_q14(s32 x) {
    s32 a = -((x * x) >> 14);
    s32 b = ((0x00A9 * a) >> 14) + 0x0390;
    b = ((b * a) >> 14) + 0x091C;
    b = ((b * a) >> 14) + 0x0FB6;
    b = ((b * a) >> 14) + 0x16AA;
    b = ((b * a) >> 14) + 0x2081;
    b = ((b * a) >> 14) + 0x3651;
    b = ((b * a) >> 14) + 0xA2F9;
    return (x * b) >> 16;
}

/* Exact GBA BIOS SWI 0x0A ArcTan2(x, y) -> u16 [0..65535] */
static u16 bios_arctan2(s32 x, s32 y) {
    if (y == 0) {
        return (x >= 0) ? 0x0000u : 0x8000u;
    }
    if (x == 0) {
        return (y >= 0) ? 0x4000u : 0xC000u;
    }
    if (y >= 0) {
        if (x >= 0) {
            if (x >= y) {
                return (u16)bios_arctan_q14((s32)((u32)y << 14) / x);
            }
            return (u16)(0x4000 - bios_arctan_q14((s32)((u32)x << 14) / y));
        } else {
            if (-x >= y) {
                return (u16)(0x8000 + bios_arctan_q14((s32)((u32)y << 14) / x));
            }
            return (u16)(0x4000 - bios_arctan_q14((s32)((u32)x << 14) / y));
        }
    } else {
        if (x <= 0) {
            if (-x >= -y) {
                return (u16)(0x8000 + bios_arctan_q14((s32)((u32)y << 14) / x));
            }
            return (u16)(0xC000 - bios_arctan_q14((s32)((u32)x << 14) / y));
        } else {
            if (x >= -y) {
                return (u16)(0x10000 + bios_arctan_q14((s32)((u32)y << 14) / x));
            }
            return (u16)(0xC000 - bios_arctan_q14((s32)((u32)x << 14) / y));
        }
    }
}

/* 0x08001760: Atan2_8Bit (r0=dy Q16.16, r1=dx Q16.16 -> u8 [0..255]) */
u8 RomAtan2_8Bit(s32 dyQ16, s32 dxQ16) {
    s32 x = dxQ16 >> 16;
    s32 y = dyQ16 >> 16;
    return (u8)(bios_arctan2(x, y) >> 8);
}

/* 0x0800176E: VecToCardinalDir4 (0 if zero, else 1..4) */
u32 RomVecToCardinalDir4(s32 dyQ16, s32 dxQ16) {
    u8 ang;

    if ((dyQ16 | dxQ16) == 0) {
        return 0u;
    }
    ang = (u8)(RomAtan2_8Bit(dyQ16, dxQ16) + 0x20u);
    return (u32)(ang >> 6) + 1u;
}

/* 0x080017A8: PolarToCartesian (angle8, radius -> dx, dy) */
void RomPolarToCartesian(u8 angle8, s32 radius, s32 *outX, s32 *outY) {
    s32 dx = (radius * cos_q8(angle8)) >> 8;
    s32 dy = (radius * sin_q8(angle8)) >> 8;
    if (outX) { *outX = dx; }
    if (outY) { *outY = dy; }
}

/* 0x080017C8: CardinalDirToVec (dir4=1..4, speed -> dx, dy) */
void RomCardinalDirToVec(u32 dir4, s32 speed, s32 *outX, s32 *outY) {
    if (dir4 == 0u) {
        if (outX) { *outX = 0; }
        if (outY) { *outY = 0; }
        return;
    }
    RomPolarToCartesian((u8)((dir4 - 1u) << 6), speed, outX, outY);
}

/* 0x08001834: CalcParabolaVzAndFrames
 * startPos is x, y, z, and on one path word 4: with a speed whose distance
 * rounds to 0 frames, the asm falls into the no-speed path with its pointer
 * already past x and y (ldm r0!), so it reads z at +0x10, and with the speed
 * halved (lsrs r4, #1). With no speed and a falling target, it takes the BIOS
 * Sqrt of the raw quotient (a negative one reads as a large u32). */
void RomCalcParabolaVzAndFrames(const s32 *startPos,
                                s32 targetX, s32 targetY, s32 targetZ,
                                s32 horizSpeed, s32 gravity,
                                s32 *outVz, s32 *outFrames) {
    const s32 *zp = startPos;
    s32 speed = horizSpeed;
    s32 frames = 0;
    s32 vz = 0;

    if (!startPos) {
        if (outVz)     { *outVz     = 0; }
        if (outFrames) { *outFrames = 0; }
        return;
    }

    if (horizSpeed != 0) {
        s32 dx = (s32)((u32)targetX - (u32)startPos[0]) >> 8;
        s32 dy = (s32)((u32)targetY - (u32)startPos[1]) >> 8;
        u32 dist = RomIsqrtU32((u32)dx * (u32)dx + (u32)dy * (u32)dy) << 8;
        u32 half = (u32)horizSpeed >> 1;
        s32 rem = 0;
        s32 q = bios_div((s32)dist, horizSpeed, &rem);
        if ((s32)((u32)rem - half) >= 0) {   /* cmp r1, r4; bmi */
            q += 1;
        }
        if (q != 0) {
            s32 dz = (s32)((u32)targetZ - (u32)startPos[2]);
            vz = (s32)((u32)bios_div(dz, q, NULL) + (((u32)q * (0u - (u32)gravity)) >> 1));
            if (outVz)     { *outVz     = vz; }
            if (outFrames) { *outFrames = q;  }
            return;
        }
        zp = startPos + 2;
        speed = (s32)half;
    }

    {
        s32 dz = (s32)((u32)targetZ - (u32)zp[2]);
        if (dz >= 0) {
            vz = speed;
            frames = 0;
        } else {
            s32 gShift = (s32)((u32)gravity >> 8);
            if (gShift != 0) {   /* 0 hangs the BIOS Div */
                u32 sq = RomIsqrtU32((u32)bios_div(dz, gShift, NULL));
                frames = (s32)((sq >> 8) + (((sq & 0xFFu) != 0u) ? 1u : 0u));
            }
            vz = 0;
        }
    }

    if (outVz)     { *outVz     = vz;     }
    if (outFrames) { *outFrames = frames; }
}

/* 0x080018AE: CalcParabolaVelFromVz
 * frames = round(2 * vz / -gravity), where the asm's round-up test compares
 * the remainder with |quotient| / 2: the BIOS Div leaves |quotient| in r3,
 * over vz (lsrs r3, r3, #1 after the call). A zero divisor (no gravity, or
 * 0 frames) hangs the BIOS; here frames is then 1. */
void RomCalcParabolaVelFromVz(const s32 startPos[2],
                              s32 targetX, s32 targetY,
                              s32 vz, s32 gravity,
                              s32 *outFrames, s32 *outVx, s32 *outVy) {
    s32 dx;
    s32 dy;
    s32 frames = 1;
    s32 negG = (s32)(0u - (u32)gravity);

    if (!startPos) {
        if (outFrames) { *outFrames = 0; }
        if (outVx)     { *outVx     = 0; }
        if (outVy)     { *outVy     = 0; }
        return;
    }
    dx = (s32)((u32)targetX - (u32)startPos[0]);
    dy = (s32)((u32)targetY - (u32)startPos[1]);
    if (negG != 0) {
        s32 rem = 0;
        s32 q = bios_div((s32)((u32)vz << 1), negG, &rem);
        u32 absq = q < 0 ? 0u - (u32)q : (u32)q;
        if ((s32)((u32)rem - (absq >> 1)) >= 0) {   /* cmp r1, r3; bmi */
            q += 1;
        }
        frames = (q != 0) ? q : 1;
    }
    if (outFrames) { *outFrames = frames; }
    if (outVx)     { *outVx     = bios_div(dx, frames, NULL); }
    if (outVy)     { *outVy     = bios_div(dy, frames, NULL); }
}

/* 0x080018EC: CalcArcVelocityByApex */
void RomCalcArcVelocityByApex(const s32 startPos[3],
                              s32 targetX, s32 targetY,
                              s32 apexHeightPx, s32 halfFrames,
                              s32 *outVx, s32 *outVy, s32 *outVz,
                              s32 *outGravity, u32 *outDir8) {
    s32 dx;
    s32 dy;
    u8 ang;
    u32 dist;
    s32 speed = 0;
    s32 vx = 0;
    s32 vy = 0;
    s32 g = 0;
    s32 vz = 0;

    if (!startPos || halfFrames <= 0) {
        if (outVx)      { *outVx      = 0; }
        if (outVy)      { *outVy      = 0; }
        if (outVz)      { *outVz      = 0; }
        if (outGravity) { *outGravity = 0; }
        if (outDir8)    { *outDir8    = 0u; }
        return;
    }
    dx = targetX - startPos[0];
    dy = targetY - startPos[1];
    ang = RomAtan2_8Bit(dy, dx);
    dist = RomIsqrtU32((u32)(((dy >> 8) * (dy >> 8)) + ((dx >> 8) * (dx >> 8)))) << 8;
    /* halfFrames > 0 is guarded above; cast to u32 avoids signed-shift UB on large values */
    speed = (s32)dist / (s32)((u32)halfFrames << 1);
    RomPolarToCartesian(ang, speed, &vx, &vy);

    g = (s32)((u32)apexHeightPx << 17) / (halfFrames * halfFrames);
    vz = halfFrames * g;

    if (outVx)      { *outVx      = vx; }
    if (outVy)      { *outVy      = vy; }
    if (outVz)      { *outVz      = vz; }
    if (outGravity) { *outGravity = -g; }
    if (outDir8)    { *outDir8    = (u32)(((ang + 0x20u) & 0xE0u) >> 5); }
}

/* 0x08001956: CalcArcVelocityByFrames */
void RomCalcArcVelocityByFrames(const s32 startPos[3],
                                s32 targetX, s32 targetY, s32 targetZ,
                                s32 frames, s32 gravity,
                                s32 *outVx, s32 *outVy, s32 *outVz) {
    s32 dx;
    s32 dy;
    u8 ang;
    u32 dist;
    s32 speed;
    s32 vx = 0;
    s32 vy = 0;
    s32 vz = 0;

    if (!startPos || frames <= 0) {
        if (outVx) { *outVx = 0; }
        if (outVy) { *outVy = 0; }
        if (outVz) { *outVz = 0; }
        return;
    }
    dx = targetX - startPos[0];
    dy = targetY - startPos[1];
    ang = RomAtan2_8Bit(dy, dx);
    dist = RomIsqrtU32((u32)(((dy >> 8) * (dy >> 8)) + ((dx >> 8) * (dx >> 8)))) << 8;
    speed = (s32)dist / frames;
    RomPolarToCartesian(ang, speed, &vx, &vy);

    vz = ((targetZ - startPos[2]) - ((frames * frames * gravity) >> 1)) / frames;

    if (outVx) { *outVx = vx; }
    if (outVy) { *outVy = vy; }
    if (outVz) { *outVz = vz; }
}
