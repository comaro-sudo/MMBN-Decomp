@ Batch 8 task 11 (code_08 0x080D340C .. code_09 0x08103E64): typed rows for enemy/attack data tables.
@ Word pair {r2, r3} loaded by the spawn / sprite helpers (sub_08009EAC, sub_0800A10E, sub_080B3878 callers); index << 3.
.macro wpair a, b
    .4byte \a, \b
.endm
@ Typed arrays, read by ldr / ldrh / ldrb / ldrsb with a register index.
.macro u32_tab vals:vararg
    .4byte \vals
.endm
.macro u16_tab vals:vararg
    .2byte \vals
.endm
.macro u8_tab vals:vararg
    .byte \vals
.endm
.macro s8_tab vals:vararg
    .byte \vals
.endm
@ Byte records (stride 3 / 4), fields read with ldrb [r7, #n].
.macro byte3 a, b, c
    .byte \a, \b, \c
.endm
.macro byte4 a, b, c, d
    .byte \a, \b, \c, \d
.endm
@ code_08 0x080D6480: {byte, byte, hword} record.
.macro rec_bbh a, b, h
    .byte \a, \b
    .2byte \h
.endm
@ code_08 0x080D82E8: 8-byte sprite record (sprite list, sprite number, ?, animation, hword timer, pad).
.macro sprec8 b0, b1, b2, b3, h4, h6
    .byte \b0, \b1, \b2, \b3
    .2byte \h4, \h6
.endm
@ 12-byte DMA/copy descriptor loaded with ldm {src, dst, ctrl}.
.macro dma3 src, dst, ctrl
    .4byte \src, \dst, \ctrl
.endm
