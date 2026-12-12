@ Macros of the batch-7 task-4 decoded tables (Claude, 2026-12-12). tools/emit_b7_04.py.
@ Add `.include "include/b7_04.inc"` at the end of include/data_macros.inc (the main session does).

@ A pair list of two-byte items (kind, value), ended by 0xFF 0xFF (code_04b 0x0805D530, six lists).
.macro kv_pair kind, value
    .byte \kind, \value
.endm

.macro kv_end
    .byte 0xFF, 0xFF
.endm

@ A row of up to eight ids, padded with 0xFF (code_04c 0x08062C50, ten rows).
.macro id_row8 a=0xFF, b=0xFF, c=0xFF, d=0xFF, e=0xFF, f=0xFF, g=0xFF, h=0xFF
    .byte \a, \b, \c, \d, \e, \f, \g, \h
.endm
