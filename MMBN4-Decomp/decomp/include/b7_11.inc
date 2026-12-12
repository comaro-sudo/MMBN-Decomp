@ Batch-7 task 11 macros (code_07/08/09 tables; tools/emit_b7_11.py). Claude, 2026-12-12.

@ code_07 0x080B0380: per-index spawn position of a kind-5 type-0xD object (sub_080B070C).
.macro spawn_pos3 x, y, z
    .hword \x, \y, \z
.endm
@ code_07 0x080B0494: path steps (dx, dy) walked by those objects (pointer table 0x080B0428).
.macro path_step dx, dy
    .hword \dx, \dy
.endm
@ 16-entry random-pick row: `zeros` entries of 0 then `ones` entries of 1 (indexed by RNG & 15).
.macro pick16 zeros, ones
    .fill \zeros, 1, 0
    .fill \ones, 1, 1
.endm
@ code_07 0x080CD2A8 (third kind's type 1, sub_080CD330): 9-byte kind row.
.macro t3_01_kind a, b, c, d, e, list, num, anim, ptype
    .byte \a, \b, \c, \d, \e, \list, \num, \anim, \ptype
.endm
@ code_07 0x080CD524 (BN4_T3_02_KINDS): sprite list offset, sprite number, palette, +0xC.
.macro t3_02_kind list, num, pal, c
    .byte \list, \num, \pal, \c
.endm
@ code_07 0x080CE5B0 (BN4_T3_0B_KINDS): 16-byte row; speed is 16.16.
.macro t3_0b_kind a, b, c, element, e, list, num, anim, f, g, pause, speed
    .byte \a, \b, \c, \element, \e, \list, \num, \anim, \f, \g, \pause, 0
    .word \speed
.endm
@ code_07 0x080CF3DC (BN4_SPREAD_SHOT_KINDS): shape, collision argument, effect, sound.
.macro spread_kind shape, coll, effect, sound
    .byte \shape, \coll, \effect, \sound
.endm
@ code_08 0x080D31EC (BN4_BOOMERANG_FLIGHTS): two timer bytes, speed along / across the rows (16.16).
.macro boomerang_flight t1, t2, along, across
    .byte 0, \t1, \t2, 0
    .word \along, \across
.endm
@ code_08 0x080E0F64: 10-halfword list (0xFF skip, 0xFE special) per kind of the 0x080E0F4C table.
.macro hw10 a, b, c, d, e, f, g, h, i, j
    .hword \a, \b, \c, \d, \e, \f, \g, \h, \i, \j
.endm
@ code_08 0x080E1698 (BN4_EFFECTS): one effect.
.macro effect list, sprite, anim, pal
    .byte (\list) << 2, \sprite, \anim, \pal
.endm
@ code_08 0x080E23D8: sprite row of 8 bytes: list offset, number, animation, palette, sub-OAM mask.
.macro spr_kind8 list, num, anim, pal, mask
    .byte \list, \num, \anim, \pal
    .word \mask
.endm
@ code_08 0x080E409C: 3 records of 6 words.
.macro word6 a, b, c, d, e, f
    .word \a, \b, \c, \d, \e, \f
.endm
@ code_08 0x080E423C (BN4_PANEL_CHANGER_KINDS): 20-byte row.
.macro panel_changer_kind ptype, shape, skip, frames, w0, w1, w2, w3
    .byte \ptype, \shape, \skip, \frames
    .word \w0, \w1, \w2, \w3
.endm
@ code_09 0x080F3550 (6-byte rows) and 0x080F3598 (8-byte rows of row numbers).
.macro byte6 a, b, c, d, e, f
    .byte \a, \b, \c, \d, \e, \f
.endm
.macro byte8 a, b, c, d, e, f, g, h
    .byte \a, \b, \c, \d, \e, \f, \g, \h
.endm
@ code_09 0x08103150: 16-byte slot record, x/y/z are 16.16 fixed point (written as integers).
.macro ui_slot a, b, c, d, x, y, z
    .byte \a, \b, \c, \d
    .word (\x) << 16, (\y) << 16, (\z) << 16
.endm
@ code_09 0x081032DE: (x, y) screen position.
.macro xy_pair x, y
    .hword \x, \y
.endm
@ code_09 0x0810337A: neighbour record of four item numbers (0xFF none).
.macro nav4 a, b, c, d
    .byte \a, \b, \c, \d
.endm
