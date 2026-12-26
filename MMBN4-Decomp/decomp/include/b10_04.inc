@ Macros for batch-10 task 4 (tools/emit_b10_04.py): cutscene/camera tails and the scripts and tables that
@ had been read as cutscene commands. Claude, 2026-12-25.

@ A 16.16 fixed-point position (used by obj_rec16 records in code_10).
.macro pos3 x, y, z
    .word \x, \y, \z
.endm

@ Records at [0x0200B1F0+0x20], set by cutscene op 0x40 (sub_080A6FF4), read by sub_080A5FA8:
@ sprite pose/anim byte, a second byte and the 16.16 x/y step (names tentative).
.macro sprite_step pose, flag, dx, dy
    .byte \pose, \flag, 0, 0
    .word \dx, \dy
.endm

@ Bar movement steps read by sub_080A29E4: signed speed and frame count; a zero count ends the list.
.macro bar_step speed, frames
    .byte \speed, \frames
.endm

@ 8-byte rows read by sub_080A51E0: first row whose max >= level (field names tentative).
.macro level_row max, value, count, step
    .hword \max, \value, \count, \step
.endm

@ 8-byte rows read by sub_080A536C: three s16 (tentative position) and the handler offset into dat_080A539C.
.macro fx_step x, y, z, handler
    .hword \x, \y, \z, \handler
.endm
