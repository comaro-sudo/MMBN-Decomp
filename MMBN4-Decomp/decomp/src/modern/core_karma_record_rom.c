/*
 * core_karma_record_rom.c - ROM-traced emotion record arm (MMBN4 US RS/BM, code_00.s 0x0800F480).
 *
 * 0x0800F480 (r0 = value, r1 = word, r5 = actor; leaf): record = 0x0203C030 + actor[0x16] * 0x10;
 * record+4 = (u16)value, record+8 = word, record+0 = (u16)0, record+3 = 0; returns 0.
 * The caller passes the record; the size of the table behind it is not known.
 */

#include "modern_api.h"

void RomEmotionRecordArm(u8 *rec, u16 value, u32 word);

void RomEmotionRecordArm(u8 *rec, u16 value, u32 word) {
    if (!rec) {
        return;
    }
    rec[4] = (u8)value;
    rec[5] = (u8)(value >> 8);
    rec[8] = (u8)word;
    rec[9] = (u8)(word >> 8);
    rec[10] = (u8)(word >> 16);
    rec[11] = (u8)(word >> 24);
    rec[0] = 0;
    rec[1] = 0;
    rec[3] = 0;
}
