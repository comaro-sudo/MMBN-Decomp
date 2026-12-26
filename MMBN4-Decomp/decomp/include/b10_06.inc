@ Batch 10 task 6 (tools/emit_b10_06.py): records and lists the code reads directly.

@ Panel offset list: signed (column, row) pairs ended by 0x7F, walked by sub_0800F83C (and its copies) from
@ the actor's panel; the column offset is multiplied by the actor's facing direction.
.macro panel_offset dx, dy
    .byte \dx, \dy
.endm

.macro panel_offset_end
    .byte 0x7F
.endm

@ Three event-flag ids (and, in the 8-byte form, a fourth) at the head of a map-object record.
.macro flag_rec3 a, b, c
    .hword \a, \b, \c
.endm

.macro flag_rec4 a, b, c, d
    .hword \a, \b, \c, \d
.endm
