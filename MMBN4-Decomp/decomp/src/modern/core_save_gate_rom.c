/*
 * core_save_gate_rom.c — ROM-traced Save Scramble, Anti-Tamper Shadows & Chip Gate
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s (0x08006338..0x08006642):
 *   0x08006338  ScrambleSaveImage       (XOR buffer with low byte of BN4_SAVE_KEY, restore key word)
 *   0x08006350  UnscrambleSaveImage     (same symmetric XOR + key word restore)
 *   0x08006380  WriteItemAntiCheatKey   (shadow[id] = keys[id] ^ SAVE_XOR_KEY_0)
 *   0x08006394  CheckItemAntiCheatKey   (0=ok, 1=tampered; 2/2 callers branch on CPSR Z)
 *   0x080063B4  WriteChipKey            (shadow[id] = keys[id] ^ SAVE_XOR_KEY_1)
 *   0x080063C8  BN4_CHIP_GATE           (0=ok, 1=refused; 7/8 callers branch on CPSR Z)
 *   0x080063E8  CheckChipGateCodeOwned  (gate + code match + owned > 0; 2/2 CPSR Z)
 *   0x0800642C  CheckChipGateCode       (gate + code match; 3/4 CPSR Z)
 *   0x08006462  CheckLibChipGateCode    (ChipOrLibGate + code match; 1/1 CPSR Z)
 *   0x08006498  WriteZennyShadow        (value ^ salt; also 0x080064D4 BugFrag, 0x08006558 NaviStat)
 *   0x080064B0  CheckZennyShadow        (0=ok, 1=tampered; 4/4 CPSR Z; also 0x080064EC, 0x08006570)
 *   0x08006510  WriteNcpKey             (shadow[id] = keys[id] ^ SAVE_XOR_KEY_3)
 *   0x08006524  RevokeNcpKey            (shadow[id] = ~(keys[id] ^ SAVE_XOR_KEY_3))
 *   0x0800653A  CheckNcpKey             (0=ok, 1=tampered; 1/1 CPSR Z)
 *   0x080065BE  CheckChipOrLibGate      (BN4_CHIP_GATE || libKeys[id]^KEY_2 == libShadow[id]; 4/4 CPSR Z)
 *   0x080065E2  CheckChipKeys           (audit 3x512 event flag ranges 0x18C0/0x1AC0/0x16C0; 1/1 CPSR Z)
 */

#include "modern_api.h"

/* Version-specific XOR keys from decomp/include/macros.inc */
struct RomSaveXorKeys RomSaveGetXorKeys(u32 isBlueMoon) {
    struct RomSaveXorKeys k;

    if (isBlueMoon != 0u) {
        k.key0 = 0x71u;
        k.key1 = 0x47u;
        k.key2 = 0x8Eu;
        k.key3 = 0x31u;
    } else {
        k.key0 = 0x2Cu;
        k.key1 = 0x64u;
        k.key2 = 0x38u;
        k.key3 = 0x43u;
    }
    return k;
}

/* 0x08006338 / 0x08006350: ScrambleSaveImage / UnscrambleSaveImage */
void RomSaveScrambleImage(u8 *buf, u32 len, u32 keyOffset, u32 keyWord) {
    u8 xorByte = (u8)(keyWord & 0xFFu);
    u32 i;

    if (!buf || len == 0u) {
        return;
    }
    for (i = len; i > 0u; --i) {
        buf[i - 1u] = (u8)(buf[i - 1u] ^ xorByte);
    }
    if (keyOffset + 4u <= len) {
        buf[keyOffset + 0u] = (u8)(keyWord & 0xFFu);
        buf[keyOffset + 1u] = (u8)((keyWord >> 8) & 0xFFu);
        buf[keyOffset + 2u] = (u8)((keyWord >> 16) & 0xFFu);
        buf[keyOffset + 3u] = (u8)((keyWord >> 24) & 0xFFu);
    }
}

/* 0x08006380 / 0x080063B4 / 0x08006510: Write*Key */
void RomSaveWriteXorKey(const u8 *keyTable, u8 *shadowTable, u32 id, u8 xorKey) {
    if (!keyTable || !shadowTable) {
        return;
    }
    shadowTable[id] = (u8)(keyTable[id] ^ xorKey);
}

/* 0x08006524: RevokeNcpKey (stores bitwise NOT of expected shadow) */
void RomSaveRevokeXorKey(const u8 *keyTable, u8 *shadowTable, u32 id, u8 xorKey) {
    if (!keyTable || !shadowTable) {
        return;
    }
    shadowTable[id] = (u8)(~(u32)(keyTable[id] ^ xorKey));
}

/* 0x08006394 / 0x080063C8 (BN4_CHIP_GATE) / 0x0800653A: returns 0 if valid, 1 if mismatch */
u32 RomSaveCheckXorKey(const u8 *keyTable, const u8 *shadowTable, u32 id, u8 xorKey) {
    if (!keyTable || !shadowTable) {
        return 1u;
    }
    return ((u8)(keyTable[id] ^ xorKey) == shadowTable[id]) ? 0u : 1u;
}

static u32 chip_code_matches(const u8 chipCodes[4], u8 code) {
    if (code == 0xFFu) {
        return 1u;
    }
    if (!chipCodes) {
        return 0u;
    }
    return (chipCodes[0] == code || chipCodes[1] == code ||
            chipCodes[2] == code || chipCodes[3] == code) ? 1u : 0u;
}

/* 0x0800642C: CheckChipGateCode (0=ok, 1=refused) */
u32 RomSaveCheckChipGateCode(const u8 *chipKeys, const u8 *chipShadow,
                             u32 chipId, const u8 chipCodes[4], u8 code,
                             u8 xorKey1) {
    if (RomSaveCheckXorKey(chipKeys, chipShadow, chipId, xorKey1) != 0u) {
        return 1u;
    }
    return chip_code_matches(chipCodes, code) ? 0u : 1u;
}

/* 0x080063E8: CheckChipGateCodeOwned (0=ok, 1=refused) */
u32 RomSaveCheckChipGateCodeOwned(const u8 *chipKeys, const u8 *chipShadow,
                                  u32 chipId, const u8 chipCodes[4], u8 code,
                                  u8 ownedCount, u8 xorKey1) {
    if (RomSaveCheckXorKey(chipKeys, chipShadow, chipId, xorKey1) != 0u) {
        return 1u;
    }
    if (code == 0xFFu) {
        return 0u;
    }
    if (!chip_code_matches(chipCodes, code)) {
        return 1u;
    }
    return (ownedCount != 0u) ? 0u : 1u;
}

/* 0x080065BE: CheckChipOrLibGate (0=ok, 1=refused) */
u32 RomSaveCheckChipOrLibGate(const u8 *chipKeys, const u8 *chipShadow,
                              const u8 *libKeys, const u8 *libShadow,
                              u32 chipId, u8 xorKey1, u8 xorKey2) {
    if (RomSaveCheckXorKey(chipKeys, chipShadow, chipId, xorKey1) == 0u) {
        return 0u;
    }
    return RomSaveCheckXorKey(libKeys, libShadow, chipId, xorKey2);
}

/* 0x08006462: CheckLibChipGateCode (0=ok, 1=refused) */
u32 RomSaveCheckLibChipGateCode(const u8 *chipKeys, const u8 *chipShadow,
                                const u8 *libKeys, const u8 *libShadow,
                                u32 chipId, const u8 chipCodes[4], u8 code,
                                u8 xorKey1, u8 xorKey2) {
    if (RomSaveCheckChipOrLibGate(chipKeys, chipShadow, libKeys, libShadow,
                                  chipId, xorKey1, xorKey2) != 0u) {
        return 1u;
    }
    return chip_code_matches(chipCodes, code) ? 0u : 1u;
}

/* 0x08006498 / 0x080064D4 / 0x08006558: Write{Zenny,BugFrag,NaviStat}Shadow */
u32 RomSaveComputeU32Shadow(u32 value, u32 salt) {
    return value ^ salt;
}

/* 0x080064B0 / 0x080064EC / 0x08006570: Check{Zenny,BugFrag,NaviStat}Shadow (0=ok, 1=tampered) */
u32 RomSaveCheckU32Shadow(u32 value, u32 salt, u32 shadow) {
    return ((value ^ salt) == shadow) ? 0u : 1u;
}

/* 0x080065E2: CheckChipKeys (0=all ok, 1=first mismatch) */
u32 RomSaveCheckAllChipKeys(const u8 *chipKeys, const u8 *chipShadow,
                            const u8 *libKeys, const u8 *libShadow,
                            u8 xorKey1, u8 xorKey2,
                            RomTestEventFlagFn testFlag, void *flagCtx) {
    u32 i;

    if (!testFlag) {
        return 1u;
    }
    /* Range 1: flags 0x18C0..0x1ABF (512 entries) -> ChipOrLibGate */
    for (i = 0u; i < 0x200u; ++i) {
        if (testFlag(flagCtx, 0x18C0u + i) != 0u) {
            if (RomSaveCheckChipOrLibGate(chipKeys, chipShadow, libKeys, libShadow,
                                          i, xorKey1, xorKey2) != 0u) {
                return 1u;
            }
        }
    }
    /* Range 2: flags 0x1AC0..0x1CBF (512 entries) -> ChipOrLibGate */
    for (i = 0u; i < 0x200u; ++i) {
        if (testFlag(flagCtx, 0x1AC0u + i) != 0u) {
            if (RomSaveCheckChipOrLibGate(chipKeys, chipShadow, libKeys, libShadow,
                                          i, xorKey1, xorKey2) != 0u) {
                return 1u;
            }
        }
    }
    /* Range 3: flags 0x16C0..0x18BF (512 entries) -> BN4_CHIP_GATE */
    for (i = 0u; i < 0x200u; ++i) {
        if (testFlag(flagCtx, 0x16C0u + i) != 0u) {
            if (RomSaveCheckXorKey(chipKeys, chipShadow, i, xorKey1) != 0u) {
                return 1u;
            }
        }
    }
    return 0u;
}
