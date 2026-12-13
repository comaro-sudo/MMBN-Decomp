@ Macros for tools/emit_b8_12.py (batch 8, task 12: small tables in code_09 / code_10, RS 0x08103E98..0x081121C2).
@ Element types and strides come from the reading routines (ldrb/ldrh/ldrsh/ldr with the index scaled);
@ field meanings are tentative unless a comment says verified.
.macro u8_row vals:vararg
    .byte \vals
.endm
.macro u16_row vals:vararg
    .hword \vals
.endm
.macro s16_row vals:vararg
    .hword \vals
.endm
.macro u32_row vals:vararg
    .4byte \vals
.endm
@ (x, y) screen-position pairs stored to [obj+0xC], [obj+0xE] (u16 or s16 halfwords, stride 4).
.macro xy16 x, y
    .hword \x, \y
.endm
@ (x, y) byte pairs (stride 2).
.macro xy8 x, y
    .byte \x, \y
.endm
@ OAM attribute triple pushed through the IWRAM routine at 0x030064CC by sub_08025C84 (r0 = attr0 | attr1 << 16, r1 = attr2); 8 B stride.
.macro oam_arg attr0, attr1, attr2
    .hword \attr0, \attr1, \attr2, 0
.endm
@ code_10 dat_0810FD00 / dat_0810FD30 palette-animation program for BN4_PALETTE_ANIM (tentative): header, steps, end word.
.macro pal_head dst, b0, b1, b2, b3
    .4byte 0, \dst
    .byte \b0, \b1, \b2, \b3
.endm
.macro pal_step color_flags, frames
    .4byte \color_flags, \frames
.endm
