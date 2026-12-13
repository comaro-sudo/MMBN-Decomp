@ Macros for tools/emit_b8_07.py (batch 8, task 7): camera scripts (cutscene op 0x50 targets) in code_05.
@ Interpreter: sub_0802BE0C, handler table dat_0802BE2C (opcode byte = index * 4). Sizes and operand widths
@ verified against the handlers; op names are tentative.
.macro bcam_set x, y, z
    .byte 0x00
    .hword \x, \y, \z
.endm
.macro bcam_scroll frames, dx, dy, dz
    .byte 0x04
    .hword \frames, \dx, \dy, \dz
.endm
.macro bcam_end
    .byte 0x08
.endm
.macro bcam_wait frames
    .byte 0x0C
    .hword \frames
.endm
.macro bcam_chase
    .byte 0x14
.endm
.macro bcam_text id, ptr
    .byte 0x18, \id
    .4byte \ptr
.endm
.macro bcam_wait_text
    .byte 0x1C
.endm
.macro bcam_tile_anim ptr
    .byte 0x20
    .4byte \ptr
.endm
.macro bcam_tile_stop id
    .byte 0x24, \id
.endm
.macro bcam_music id
    .byte 0x3C
    .hword \id
.endm
.macro bcam_var ptr
    .byte 0x40
    .4byte \ptr
.endm
.macro bcam_h16 op, v
    .byte \op
    .hword \v
.endm
.macro bcam_op op
    .byte \op
.endm
.macro bcam_b2 op, a, b
    .byte \op, \a, \b
.endm
