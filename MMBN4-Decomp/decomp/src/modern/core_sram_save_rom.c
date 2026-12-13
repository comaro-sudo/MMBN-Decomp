/*
 * core_sram_save_rom.c — ROM-traced SRAM Save/Load, Checksum, Magic & SystemBlock
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_03.s`):
 *   - 0x08048858  SaveGameKeepPlace  (0/10 CPSR-flag callers)
 *   - 0x0804885C  SaveGame           (0/1 CPSR-flag callers)
 *   - 0x080488EC  LoadGame           (2/2 CPSR-flag callers: Z=1 when r0==0 OK)
 *   - 0x08048960  ComputeSaveChecksum
 *   - 0x0804897C  WriteSaveMagic
 *   - 0x0804898E  VerifySaveChecksum (1/1 CPSR-flag caller: Z=1 when r0==0 OK)
 *   - 0x080489C0  VerifySaveMagic    (1/1 CPSR-flag caller: Z=1 when r0==0 OK)
 *   - 0x080489FC  SaveSystemBlock    (0x020073E0, 0x1C bytes -> SRAM 0x0E007F00)
 *   - 0x08048A5A  LoadSystemBlock    (SRAM 0x0E007F00 -> 0x020073E0, 0x1C bytes)
 *
 * Note: BN4_SAVE_MAGIC (20 bytes at 0x080489E4) is passed in by caller so zero
 * ROM bytes live in C source.
 */

#include <string.h>
#include "modern_api.h"

#define ROM_SAVE_IMAGE_SIZE      0x73D2u
#define ROM_SAVE_CHECKSUM_KEY_RS 0x16u
#define ROM_SAVE_CHECKSUM_KEY_BM 0x22u
#define ROM_SYSBLOCK_SIZE        0x1Cu
#define ROM_SYSBLOCK_SUM_OFF     0x14u /* 0x020073F4 - 0x020073E0 */

static u32 read_le32(const u8 *p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static void write_le32(u8 *p, u32 v) {
    p[0] = (u8)(v & 0xFFu);
    p[1] = (u8)((v >> 8) & 0xFFu);
    p[2] = (u8)((v >> 16) & 0xFFu);
    p[3] = (u8)((v >> 24) & 0xFFu);
}

u8 RomSaveChecksumKey(u8 versionIndex) {
    return versionIndex != 0u ? (u8)ROM_SAVE_CHECKSUM_KEY_BM : (u8)ROM_SAVE_CHECKSUM_KEY_RS;
}

/* 0x08048960: zeroes progress+0x34, sums bytes 0..0x73D1, adds SAVE_CHECKSUM_KEY, stores LE32 */
u32 RomSramComputeSaveChecksum(u8 saveImage[0x73D2],
                               u32 checksumFieldOffset,
                               u8 versionIndex) {
    u32 sum = 0u;
    u32 i;

    if (!saveImage || checksumFieldOffset + 4u > ROM_SAVE_IMAGE_SIZE) {
        return 0u;
    }
    write_le32(&saveImage[checksumFieldOffset], 0u);
    for (i = 0u; i < ROM_SAVE_IMAGE_SIZE; i++) {
        sum += (u32)saveImage[i];
    }
    sum += (u32)RomSaveChecksumKey(versionIndex);
    write_le32(&saveImage[checksumFieldOffset], sum);
    return sum;
}

/* 0x0804898E: returns 0 if stored checksum matches recomputed sum, 1 on mismatch (clears field first, matching ROM) */
u32 RomSramVerifySaveChecksum(u8 saveImage[0x73D2],
                              u32 checksumFieldOffset,
                              u8 versionIndex) {
    u32 stored;
    u32 sum = 0u;
    u32 i;

    if (!saveImage || checksumFieldOffset + 4u > ROM_SAVE_IMAGE_SIZE) {
        return 1u;
    }
    stored = read_le32(&saveImage[checksumFieldOffset]);
    write_le32(&saveImage[checksumFieldOffset], 0u);
    for (i = 0u; i < ROM_SAVE_IMAGE_SIZE; i++) {
        sum += (u32)saveImage[i];
    }
    sum += (u32)RomSaveChecksumKey(versionIndex);
    return (sum == stored) ? 0u : 1u;
}

/* 0x0804897C: copies 20-byte magic to progress+0x54 */
void RomSramWriteSaveMagic(u8 saveImage[0x73D2],
                           u32 magicFieldOffset,
                           const u8 magic20[20]) {
    if (!saveImage || !magic20 || magicFieldOffset + 20u > ROM_SAVE_IMAGE_SIZE) {
        return;
    }
    memcpy(&saveImage[magicFieldOffset], magic20, 20u);
}

/* 0x080489C0: returns 0 if 20-byte magic matches, 1 on mismatch */
u32 RomSramVerifySaveMagic(const u8 saveImage[0x73D2],
                           u32 magicFieldOffset,
                           const u8 magic20[20]) {
    if (!saveImage || !magic20 || magicFieldOffset + 20u > ROM_SAVE_IMAGE_SIZE) {
        return 1u;
    }
    return (memcmp(&saveImage[magicFieldOffset], magic20, 20u) == 0) ? 0u : 1u;
}

/*
 * 0x080489FC: SaveSystemBlock (0x1C bytes at 0x020073E0 -> SRAM 0x0E007F00)
 * Copies magic20 into [0..0x13], zeroes checksum at [0x14..0x17], sums all 0x1C bytes,
 * stores sum at [0x14..0x17], writes to sramSysBlock, sets event flag 0x1188.
 */
u32 RomSramSaveSystemBlock(u8 sysBlock[0x1C],
                           u8 sramSysBlock[0x1C],
                           struct RomEventFlags *ef,
                           const u8 magic20[20]) {
    u32 sum = 0u;
    u32 i;

    if (!sysBlock || !sramSysBlock || !magic20) {
        return 1u;
    }
    if (ef) {
        RomEventFlagClear(ef, 0x1188u);
    }
    memcpy(sysBlock, magic20, 20u);
    write_le32(&sysBlock[ROM_SYSBLOCK_SUM_OFF], 0u);
    for (i = 0u; i < ROM_SYSBLOCK_SIZE; i++) {
        sum += (u32)sysBlock[i];
    }
    write_le32(&sysBlock[ROM_SYSBLOCK_SUM_OFF], sum);
    memcpy(sramSysBlock, sysBlock, ROM_SYSBLOCK_SIZE);
    if (ef) {
        RomEventFlagSet(ef, 0x1188u);
    }
    return 0u;
}

/*
 * 0x08048A5A: LoadSystemBlock (SRAM 0x0E007F00 -> 0x020073E0, 0x1C bytes)
 * Verifies 20-byte magic and byte-sum (with [0x14..0x17] zeroed).
 * Sets flag 0x1188 and returns 0 on OK; clears flag 0x1188 and returns 1 on error.
 */
u32 RomSramLoadSystemBlock(u8 sysBlock[0x1C],
                           const u8 sramSysBlock[0x1C],
                           struct RomEventFlags *ef,
                           const u8 magic20[20]) {
    u32 stored;
    u32 sum = 0u;
    u32 i;

    if (!sysBlock || !sramSysBlock || !magic20) {
        return 1u;
    }
    memcpy(sysBlock, sramSysBlock, ROM_SYSBLOCK_SIZE);
    if (memcmp(sysBlock, magic20, 20u) != 0) {
        if (ef) {
            RomEventFlagClear(ef, 0x1188u);
        }
        return 1u;
    }
    stored = read_le32(&sysBlock[ROM_SYSBLOCK_SUM_OFF]);
    write_le32(&sysBlock[ROM_SYSBLOCK_SUM_OFF], 0u);
    for (i = 0u; i < ROM_SYSBLOCK_SIZE; i++) {
        sum += (u32)sysBlock[i];
    }
    if (sum != stored) {
        if (ef) {
            RomEventFlagClear(ef, 0x1188u);
        }
        return 1u;
    }
    if (ef) {
        RomEventFlagSet(ef, 0x1188u);
    }
    return 0u;
}
