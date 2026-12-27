/* core_chip_hist_rom.c (batch N14). Kept out of modern_api.h so it does not
 * collide with other prep rounds' additions there. */
#ifndef CORE_CHIP_HIST_ROM_H
#define CORE_CHIP_HIST_ROM_H

#include "modern_api.h"

/* The stack frame of sub_0800ED46: words at sp+0x00..0x1C. */
struct RomChipHistPlan {
    u32 local[8];
    u8 written[8]; /* 0: the asm leaves the stale stack word there */
    u32 sel;       /* 0x00 or 0x10: the winning group of four words */
    u32 none;      /* neither reference pair is usable */
};

void RomGbaChipHistFlushPlan(const u8 *ewram, u32 actorAddr, struct RomChipHistPlan *out);
void RomGbaChipHistFlushSelect(u8 *ewram, u32 actorAddr, const struct RomChipHistPlan *plan);
void RomGbaChipHistFlushReset(u8 *ewram, u32 actorAddr);
void RomGbaPaCollapse(u8 *ewram, u32 at, u32 rest, u32 len, u32 start);

#endif
