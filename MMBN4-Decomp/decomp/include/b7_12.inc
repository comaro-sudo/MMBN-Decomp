@ Macros for tools/emit_b7_12.py (batch 7, task 12: code_09 / code_10 tables). Field names are tentative
@ unless a comment says "verified" (checked against the reading routine).

@ code_09 dat_081038FC (verified: sub_08103630 loads list[idx] as two u16 and takes the distance to a sprite)
.macro xy_point x, y
    .hword \x, \y
.endm

@ Sprite-position table: per object type [r5+4], 16 B = four (x, y) u16 pairs, picked by the direction mask
@ (code_09 dat_08104590 via sub_08104510, code_10 dat_0810C10C via the routine at 0x0810C092). Verified.
.macro pos4 x0, y0, x1, y1, x2, y2, x3, y3
    .hword \x0, \y0, \x1, \y1, \x2, \y2, \x3, \y3
.endm

@ (EWRAM object pointer, id) pair; lists end with a 0 word (code_10 0x0810A83C..; tentative meaning).
.macro ew_pair ptr, id
    .4byte \ptr, \id
.endm

@ code_10 menu-sprite records (dat_0810D084, 22 B, indexed by [r5+5], read by sub_0810D1D4/sub_0810D252):
@ x, y (screen), b2, five (sprite, delay) pairs at +3..+12 stepped through by sub_0810D252, +0xB/+0xC
@ spawn args, +0xD palette, +0xE flag (picks sub_08002FE2 vs sub_08002EAC), tail 3 u16 (tentative).
.macro menu_sprite_rec x, y, b2, s0, d0, s1, d1, s2, d2, s3, d3, s4, d4, b13, b14, b15, t0, t1, t2
    .byte \x, \y, \b2, \s0, \d0, \s1, \d1, \s2, \d2, \s3, \d3, \s4, \d4, \b13, \b14, \b15
    .hword \t0, \t1, \t2
.endm

@ code_10 dat_0810EB48: 16 B records indexed by [r5+0xC] (stored at [r5+0x18] by sub_0810EBB4): pointer + 3 words.
.macro obj_rec16 ptr, w1, w2, w3
    .4byte \ptr, \w1, \w2, \w3
.endm

@ code_10 dat_0810ED94: 20 B records (stride 0x14 in sub_0810EDE4): 16.16 fixed x, y, z, data pointer, two u16.
@ The table starts before the block and the last record is cut at its end (fx_xyz is the first 12 B of it).
.macro fx_obj20 x, y, z, ptr, lo, hi
    .4byte (\x) << 16, (\y) << 16, (\z) << 16, \ptr
    .hword \lo, \hi
.endm
.macro fx_xyz x, y, z
    .4byte (\x) << 16, (\y) << 16, (\z) << 16
.endm

@ code_10 dat_0810F130: 48 B sprite-load descriptor: 16.16 x, y, z, then words (three data pointers; tentative).
.macro fx_load48 x, y, z, w3, p4, w5, p6, w7, w8, p9, w10, w11
    .4byte (\x) << 16, (\y) << 16, (\z) << 16, \w3, \p4, \w5, \p6, \w7, \w8, \p9, \w10, \w11
.endm

@ code_10 dat_0810F2C0: 40 B: six constants (0x10000, 0x4000, 0x8000, 0x800, 0x60000, 0x8000), 16.16 x, y, z, tail.
.macro fx_const40 x, y, z, tail
    .4byte 0x10000, 0x4000, 0x8000, 0x800, 0x60000, 0x8000
    .4byte (\x) << 16, (\y) << 16, (\z) << 16, \tail
.endm
