/*
 * ROM-Traced Core Math, BCD, Geometry & Array Utilities (code_00.s).
 *
 * Every function below is a direct portable C translation of its verified
 * MMBN4 ROM routine (RS & BM addresses identical in code_00.s):
 *   - 0x08000A94: CountBcdDigits
 *   - 0x08000CD6: CompactByteArrayFF
 *   - 0x08000CFC: CompactHalfwordArrayFFFF
 *   - 0x080017DE: IsPointInSquareRadius
 *   - 0x080017F8: IsPointInCircleRadius
 *   - 0x080019A8..0x080019C8: AppearBits_{Set,Clear,Get,Write}
 */
#include "modern_api.h"

/* 0x08000A94: CountBcdDigits (counts non-zero BCD digits; returns 1 for 0) */
u32 RomCountBcdDigits(u32 bcd) {
    u32 shift = 28u;
    u32 digits = 8u;
    while (digits > 1u) {
        if (((bcd >> shift) & 0xFu) != 0u) {
            return digits;
        }
        shift -= 4u;
        digits--;
    }
    return 1u;
}

/* 0x08000CD6: CompactByteArrayFF (packs non-0xFF bytes to front, pads 0xFF) */
void RomCompactByteArrayFF(u8 *arr, u32 len) {
    u32 writeIdx = 0u;
    u32 i;
    for (i = 0u; i < len; i++) {
        if (arr[i] != 0xFFu) {
            arr[writeIdx++] = arr[i];
        }
    }
    while (writeIdx < len) {
        arr[writeIdx++] = 0xFFu;
    }
}

/* 0x08000CFC: CompactHalfwordArrayFFFF (packs non-0xFFFF u16s to front, pads 0xFFFF) */
void RomCompactHalfwordArrayFFFF(u16 *arr, u32 len) {
    u32 writeIdx = 0u;
    u32 i;
    for (i = 0u; i < len; i++) {
        if (arr[i] != 0xFFFFu) {
            arr[writeIdx++] = arr[i];
        }
    }
    while (writeIdx < len) {
        arr[writeIdx++] = 0xFFFFu;
    }
}

/* 0x080017DE: IsPointInSquareRadius (unsigned range check [center - r, center + r)) */
u32 RomIsPointInSquareRadius(s32 x1, s32 y1, s32 x2, s32 y2, u32 halfSize) {
    u32 span = halfSize << 1;
    u32 dx = (u32)(x1 - x2 + (s32)halfSize);
    u32 dy;
    if (dx >= span) {
        return 0u;
    }
    dy = (u32)(y1 - y2 + (s32)halfSize);
    if (dy >= span) {
        return 0u;
    }
    return 1u;
}

/* 0x080017F8: IsPointInCircleRadius ((x1 - x2)^2 + (y1 - y2)^2 <= r^2) */
u32 RomIsPointInCircleRadius(s32 x1, s32 y1, s32 x2, s32 y2, s32 radius) {
    s32 dx = x1 - x2;
    s32 dy = y1 - y2;
    s32 distSq = dx * dx + dy * dy;
    s32 rSq = radius * radius;
    return (rSq >= distSq) ? 1u : 0u;
}
