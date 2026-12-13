/*
 * core_number_trader_rom.c — ROM-traced Event Flag Bitfield Ranges & Number Trader
 *
 * Directly translated from MMBN4 US (RS/BM) code_02.s & code_03.s:
 *   0x08024FFC  ClearAllEventFlags      (zeroes 0x3E0 bytes = 7,936 flags)
 *   0x0802504C  SetEventFlag            (bit 0x80 >> (flag & 7) in bytes[flag >> 3])
 *   0x08025068  ClearEventFlag
 *   0x08025084  ToggleEventFlag
 *   0x080250A0  TestEventFlag
 *   0x080250BA  SetEventFlagRange / 0x080250E4 ClearEventFlagRange / 0x0802510E ToggleEventFlagRange
 *   0x08025138  TestEventFlagRangeAll   (4/4 callers branch on CPSR Z)
 *   0x0802516E  SetEventFlagLogged15C0  (sets flag & flag+0x80, appends flag-0x15C0 to 128B log)
 *   0x0804DFC8  BN4_NUMBER_TRADER_LUT   (10-byte digit encoder, RS == BM)
 *   0x0804DFD4  NumberTraderCheckCode   (matches 8 digits via LUT, checks/sets flag 0x1EC0+idx;
 *                                        returns 0=invalid, 1=ok, 2=already used)
 */

#include <string.h>
#include "modern_api.h"

/* 0x0804DFC8: BN4_NUMBER_TRADER_LUT (0..9 -> scrambled byte, RS == BM) */
static const u8 s_numberTraderLut[10] = {
    0x3Eu, 0x45u, 0xCCu, 0x86u, 0x90u, 0x18u, 0x4Fu, 0x09u, 0x61u, 0xE9u
};

/* 0x08024FFC: ClearAllEventFlags */
void RomEventFlagsClearAll(struct RomEventFlags *ef) {
    if (!ef) return;
    memset(ef->bytes, 0, sizeof(ef->bytes));
}

/* 0x0802504C: SetEventFlag */
void RomEventFlagSet(struct RomEventFlags *ef, u32 flag) {
    if (!ef || (flag >> 3) >= 0x3E0u) return;
    ef->bytes[flag >> 3] = (u8)(ef->bytes[flag >> 3] | (0x80u >> (flag & 7u)));
}

/* 0x08025068: ClearEventFlag */
void RomEventFlagClear(struct RomEventFlags *ef, u32 flag) {
    if (!ef || (flag >> 3) >= 0x3E0u) return;
    ef->bytes[flag >> 3] = (u8)(ef->bytes[flag >> 3] & ~(0x80u >> (flag & 7u)));
}

/* 0x08025084: ToggleEventFlag */
void RomEventFlagToggle(struct RomEventFlags *ef, u32 flag) {
    if (!ef || (flag >> 3) >= 0x3E0u) return;
    ef->bytes[flag >> 3] = (u8)(ef->bytes[flag >> 3] ^ (0x80u >> (flag & 7u)));
}

/* 0x080250A0: TestEventFlag */
u32 RomEventFlagTest(const struct RomEventFlags *ef, u32 flag) {
    if (!ef || (flag >> 3) >= 0x3E0u) return 0u;
    return (ef->bytes[flag >> 3] & (0x80u >> (flag & 7u))) != 0u ? 1u : 0u;
}

/* 0x080250BA: SetEventFlagRange */
void RomEventFlagSetRange(struct RomEventFlags *ef, u32 firstFlag, u32 count) {
    u32 i;
    for (i = 0u; i < count; ++i) {
        RomEventFlagSet(ef, firstFlag + i);
    }
}

/* 0x080250E4: ClearEventFlagRange */
void RomEventFlagClearRange(struct RomEventFlags *ef, u32 firstFlag, u32 count) {
    u32 i;
    for (i = 0u; i < count; ++i) {
        RomEventFlagClear(ef, firstFlag + i);
    }
}

/* 0x0802510E: ToggleEventFlagRange */
void RomEventFlagToggleRange(struct RomEventFlags *ef, u32 firstFlag, u32 count) {
    u32 i;
    for (i = 0u; i < count; ++i) {
        RomEventFlagToggle(ef, firstFlag + i);
    }
}

/* 0x08025138: TestEventFlagRangeAll */
u32 RomEventFlagTestRangeAll(const struct RomEventFlags *ef, u32 firstFlag, u32 count) {
    u32 i;
    u32 setCount = 0u;

    for (i = 0u; i < count; ++i) {
        if (RomEventFlagTest(ef, firstFlag + i) != 0u) {
            setCount++;
        }
    }
    return (setCount == count) ? 1u : 0u;
}

/* 0x0802516E: SetEventFlagLogged15C0 */
void RomEventFlagSetLogged15C0(struct RomEventFlags *ef, u32 flag,
                               u8 logBuf[0x80], u32 *ioLogCount) {
    RomEventFlagSet(ef, flag);
    RomEventFlagSet(ef, flag + 0x80u);
    if (logBuf && ioLogCount && *ioLogCount < 0x80u && flag >= 0x15C0u) {
        logBuf[*ioLogCount] = (u8)((flag - 0x15C0u) & 0xFFu);
        *ioLogCount += 1u;
    }
}

/* 0x0804DFC8: encode a decimal digit (0..9) with BN4_NUMBER_TRADER_LUT */
u8 RomNumberTraderEncodeDigit(u8 digit0to9) {
    if (digit0to9 >= 10u) {
        return 0xFFu;
    }
    return s_numberTraderLut[digit0to9];
}

/* 0x0804DFD4: NumberTraderCheckCode -> 0=invalid, 1=ok (sets flag 0x1EC0+idx), 2=already used */
u32 RomNumberTraderCheckCode(struct RomEventFlags *ef,
                             const u8 digits8[8],
                             const struct RomNumberTraderEntry *table,
                             struct RomNumberTraderResult *outRes) {
    u32 idx = 0u;
    u32 i;

    if (outRes) {
        outRes->kind     = 0xFFu;
        outRes->param    = 0xFFu;
        outRes->rewardId = 0xFFFFu;
        outRes->flagId   = 0xFFFFu;
    }
    if (!ef || !digits8 || !table) {
        return 0u;
    }
    for (i = 0u; i < 8u; ++i) {
        if (digits8[i] >= 10u) {
            return 0u;
        }
    }

    while (table[idx].kind != 0xFFu) {
        u32 match = 1u;
        for (i = 0u; i < 8u; ++i) {
            if (table[idx].encodedCode[i] != s_numberTraderLut[digits8[i]]) {
                match = 0u;
                break;
            }
        }
        if (match != 0u) {
            u32 flagId = 0x1EC0u + idx;
            if (RomEventFlagTest(ef, flagId) != 0u) {
                return 2u; /* already used */
            }
            RomEventFlagSet(ef, flagId);
            if (outRes) {
                outRes->kind     = table[idx].kind;
                outRes->param    = table[idx].param;
                outRes->rewardId = table[idx].rewardId;
                outRes->flagId   = (u16)flagId;
            }
            return 1u;
        }
        idx++;
    }
    return 0u;
}
