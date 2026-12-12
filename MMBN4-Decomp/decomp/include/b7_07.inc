@ Macros for batch-7 task 7 (tools/emit_b7_07.py): palette animations, camera scripts and two small code_05 tables.
@ Claude, 2026-11-29.

@ ---- Tile/palette animation descriptors (TileAnim_Start, sub_08002048; list stepped by TileAnim_UpdateAll) ----
@ Header: +0 word (0 or 4: tentative, a count/size), +4 destination (IWRAM palette buffer 0x0300xxxx),
@ +8 handler type (index*4 into gTileAnimHandlers), +9 slot (0-0x11, one of 18), +10/+11 two more bytes (tentative).
@ Then frames of 8 bytes {value, duration in frames}; value 0 = stop, 1 = loop to the first frame, 2 = jump to {ptr}.
.macro pal_anim w0, dest, type, slot, b10, b11
    .word \w0, \dest
    .byte \type, \slot, \b10, \b11
.endm

@ A frame setting one colour (value = 0x80000000 | RGB555), shown for dur frames.
.macro pal_color rgb, dur
    .word 0x80000000 | (\rgb), \dur
.endm

.macro pal_frame val, dur
    .word \val, \dur
.endm

.macro pal_stop
    .word 0
.endm

.macro pal_loop
    .word 1
.endm

.macro pal_goto ptr
    .word 2, \ptr
.endm

@ ---- Camera scripts (cutscene op 0x50 starts one; interpreter sub_0802BE0C, handlers dat_0802BE2C) ----
@ The command byte is the handler's table offset (index * 4).
.macro cam_set x, y, z
    .byte 0x00
    .hword \x, \y, \z
.endm

.macro cam_pan dur, dx, dy, dz
    .byte 0x04
    .hword \dur, \dx, \dy, \dz
.endm

.macro cam_end
    .byte 0x08
.endm

.macro cam_wait dur
    .byte 0x0C
    .hword \dur
.endm

.macro cam_c10 a, b
    .byte 0x10, \a, \b
.endm

.macro cam_follow
    .byte 0x14
.endm

.macro cam_dialog n, ptr
    .byte 0x18, \n
    .4byte \ptr
.endm

.macro cam_c1c
    .byte 0x1C
.endm

.macro cam_tile_start ptr
    .byte 0x20
    .4byte \ptr
.endm

.macro cam_tile_stop n
    .byte 0x24, \n
.endm

.macro cam_c28 a, b
    .byte 0x28, \a, \b
.endm

.macro cam_c2c
    .byte 0x2C
.endm

.macro cam_c30 v
    .byte 0x30
    .hword \v
.endm

.macro cam_c34 v
    .byte 0x34
    .hword \v
.endm

.macro cam_music_fade a, b
    .byte 0x38, \a, \b
.endm

.macro cam_music song
    .byte 0x3C
    .hword \song
.endm

.macro cam_c40 ptr
    .byte 0x40
    .4byte \ptr
.endm

@ ---- code_05 0x0808D780: 4 cutscene actor positions {x, y, z (16.16), param} (tentative meaning) ----
.macro cs_actor_pos x, y, z, param
    .word \x, \y, \z, \param
.endm

@ ---- code_05 0x0809105C: 4 trigger zones: two corners (16.16 x, y, z), two u16, a pointer (tentative) ----
.macro zone x1, y1, z1, x2, y2, z2, a, b, ptr
    .word \x1, \y1, \z1, \x2, \y2, \z2
    .hword \a, \b
    .4byte \ptr
.endm
