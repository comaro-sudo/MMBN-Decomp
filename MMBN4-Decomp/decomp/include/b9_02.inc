@ Macros for batch-9 task 2 (tools/emit_b9_02.py). Claude, 2026-12-14.

@ One row of the jack-in/marker-trigger tables read by sub_0802A28C: [[sl+0x40]+0xE] - 0xF0 (0..15) is the
@ marker index; the row is found by (group, map) through the two-level tables 0x08029C7C (groups < 0x80) and
@ 0x08029D6C (groups >= 0x80), and a byte other than 0xFF starts the script 0x0809CD84 (tentative: the byte is an
@ index into a small list of marker handlers). 16 bytes, one per marker index.
.macro jackin_row b0, b1, b2, b3, b4, b5, b6, b7, b8, b9, b10, b11, b12, b13, b14, b15
    .byte \b0, \b1, \b2, \b3, \b4, \b5, \b6, \b7, \b8, \b9, \b10, \b11, \b12, \b13, \b14, \b15
.endm
