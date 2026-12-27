/*
 * core_util_rom.c — ROM-traced input, BCD, time, sort, shuffle, and weighted RNG
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s:
 *   0x080003B0  Joypad_Poll
 *   0x08000A38  memory_bcdConvert
 *   0x08000AAA  ShuffleByteList_PrimaryRNG / 0x08000ADE SecondaryRNG
 *   0x08000B12  ShuffleHalfwordList_PrimaryRNG / 0x08000B4A SecondaryRNG
 *   0x08000B82  PickRandomByte_PrimaryRNG
 *   0x08000B96  SortByteArrayAscending
 *   0x08000BBC  BN4_BCD_TIME
 *   0x08000C2C  CapIncrementGameTimeFrames
 *   0x08000C6A  FramesToHoursMinutesSeconds
 *   0x08000CA0  WeightedRandomIndex
 */

#include "core_ewram_rom.h"

static const s32 kBcdPowersOfTen[8] = {
    10000000, 1000000, 100000, 10000, 1000, 100, 10, 1
};

static const s32 kBcdTimeDivisors[6] = {
    2160000, 216000, 36000, 3600, 600, 60
};

/* 0x080003B0: Joypad_Poll */
void RomJoypadPoll(struct RomJoypadState *joy, u16 rawKeyInput) {
    u16 cur;
    u16 prev;
    u16 rep;
    u32 btn;

    if (!joy) {
        return;
    }

    joy->repeatTimer = (u8)(joy->repeatTimer + 1u);
    if (joy->repeatTimer > 4u) {
        joy->repeatTimer = 0u;
    }

    cur = (u16)(~rawKeyInput);
    prev = joy->held;
    joy->prevHeld = prev;
    joy->held = cur;

    rep = (u16)(cur & prev);
    for (btn = 0u; btn < 10u; ++btn) {
        u16 mask = (u16)(1u << btn);
        if ((rep & mask) != 0u) {
            if (joy->holdCount[btn] < 16u) {
                joy->holdCount[btn] = (u8)(joy->holdCount[btn] + 1u);
                if (joy->holdCount[btn] != 1u) {
                    rep = (u16)(rep & (u16)(~mask));
                }
            } else if (joy->repeatTimer != 0u) {
                rep = (u16)(rep & (u16)(~mask));
            }
        } else {
            joy->holdCount[btn] = 0u;
        }
    }

    joy->repeat = rep;
    joy->pressed = (u16)(cur & (u16)(~prev));
}

/* 0x08000A38: memory_bcdConvert */
/* The asm's compares are `cmp; bmi`: they test the sign of a - b, not a signed
 * a >= b, so they differ for a - b that overflows (a large negative value). */
static int sub_not_negative(s32 a, s32 b) {
    return !(((u32)a - (u32)b) & 0x80000000u);
}

u32 RomBcdConvert(s32 value) {
    u32 bcd = 0u;
    u32 i;

    if (sub_not_negative(value, 0x05F5E0FF)) {
        return 0x99999999u;
    }
    for (i = 0u; i < 8u; ++i) {
        s32 div = kBcdPowersOfTen[i];
        u32 digit = 0u;
        bcd <<= 4;
        while (sub_not_negative(value, div)) {
            value -= div;
            digit += 1u;
        }
        bcd |= digit;
    }
    return bcd;
}

/* 0x08000AAA / 0x08000ADE: ShuffleByteList_{Primary,Secondary}RNG */
void RomShuffleByteList(u8 *arr, s32 len, u32 swaps, u32 *rngState) {
    u32 n;

    if (!arr || !rngState || len <= 0 || swaps == 0u) {
        return;
    }
    for (n = 0u; n < swaps; ++n) {
        s32 a = StepPositiveSignedRNG(rngState) % len;
        s32 b = StepPositiveSignedRNG(rngState) % len;
        u8 tmp = arr[a];
        arr[a] = arr[b];
        arr[b] = tmp;
    }
}

/* 0x08000B12 / 0x08000B4A: ShuffleHalfwordList_{Primary,Secondary}RNG */
void RomShuffleHalfwordList(u16 *arr, s32 len, u32 swaps, u32 *rngState) {
    u32 n;

    if (!arr || !rngState || len <= 0 || swaps == 0u) {
        return;
    }
    for (n = 0u; n < swaps; ++n) {
        s32 a = StepPositiveSignedRNG(rngState) % len;
        s32 b = StepPositiveSignedRNG(rngState) % len;
        u16 tmp = arr[a];
        arr[a] = arr[b];
        arr[b] = tmp;
    }
}

/* 0x08000B82: PickRandomByte_PrimaryRNG */
u8 RomPickRandomByte(const u8 *arr, s32 len, u32 *rngState) {
    s32 idx;

    if (!arr || !rngState || len <= 0) {
        return 0u;
    }
    idx = StepPositiveSignedRNG(rngState) % len;
    return arr[idx];
}

/* 0x08000B96: SortByteArrayAscending */
void RomSortByteArrayAscending(u8 *arr, s32 len) {
    s32 i;
    s32 j;

    if (!arr || len < 2) {
        return;
    }
    for (i = 1; i < len; ++i) {
        u8 cur = arr[i];
        for (j = 0; j < i; ++j) {
            u8 existing = arr[j];
            if (cur <= existing) {
                arr[j] = cur;
                cur = existing;
            }
        }
        arr[i] = cur;
    }
}

/* 0x08000BBC: BN4_BCD_TIME (HH:MM:SS:CC packed BCD) */
u32 RomBcdTime(s32 frames) {
    u32 bcd = 0u;
    u32 i;
    u32 centis;

    if (sub_not_negative(frames, 0x01499700)) {
        return 0x99595999u;
    }
    for (i = 0u; i < 6u; ++i) {
        s32 div = kBcdTimeDivisors[i];
        u32 digit = 0u;
        bcd <<= 4;
        while (sub_not_negative(frames, div)) {
            frames -= div;
            digit += 1u;
        }
        bcd |= digit;
    }
    bcd <<= 8;
    centis = ((u32)frames * 0x0001AAAAu) >> 16;
    return bcd | RomBcdConvert((s32)centis);
}

/* 0x08000C2C: CapIncrementGameTimeFrames */
u32 RomCapIncrementGameTimeFrames(u32 frames) {
    u32 next = frames + 1u;
    if ((s32)next > 0x014988F0) {
        next = 0x014988F0u;
    }
    return next;
}

/* 0x08000C6A: FramesToHoursMinutesSeconds */
void RomFramesToHms(s32 frames, s32 *outHours, s32 *outMins,
                    s32 *outSecs, s32 *outRemFrames) {
    s32 hours = frames / 0x00034BC0; /* 216000 */
    s32 rem   = frames % 0x00034BC0;
    s32 mins  = rem / 0x00000E10;    /* 3600 */
    rem       = rem % 0x00000E10;
    s32 secs  = rem / 0x0000003C;    /* 60 */
    s32 f     = rem % 0x0000003C;

    if (outHours)     { *outHours     = hours; }
    if (outMins)      { *outMins      = mins;  }
    if (outSecs)      { *outSecs      = secs;  }
    if (outRemFrames) { *outRemFrames = f;     }
}

/* 0x08000CA0: WeightedRandomIndex */
u32 RomWeightedRandomIndex(const u8 *weights, s32 count, u32 *rngState) {
    u32 roll;
    s32 total = 0;
    s32 target;
    s32 acc = 0;
    s32 i;

    if (!weights || !rngState || count <= 0) {
        return 0u;
    }
    roll = StepRNG(rngState) & 0x3FFu;
    for (i = count - 1; i >= 0; --i) {
        total += (s32)weights[i];
    }
    if (total <= 0) {
        return 0u;
    }
    target = (s32)(roll % (u32)total) + 1;
    for (i = 0; i < count; ++i) {
        acc += (s32)weights[i];
        if (acc >= target) {
            return (u32)i;
        }
    }
    return (u32)(count - 1);
}

/* 0x08000918 (RS == BM, cprep6 A1): ZeroFillByHalfword (SWI_CpuSet fill 16-bit, count = byteLen >> 1) */
void RomGbaZeroFillByHalfword(u8 *ewram, u32 dstAddr, u32 byteLen) {
    u32 count = byteLen >> 1;
    u32 aligned = dstAddr & ~1u;
    u32 i;
    if (!ewram || count == 0u || !ew_ok(aligned, count << 1, 2u)) {
        return;
    }
    for (i = 0u; i < count; ++i) {
        ew_w16(ewram, aligned + (i << 1), 0u);
    }
}
