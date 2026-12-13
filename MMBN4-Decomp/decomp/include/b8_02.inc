@ Macros for batch-8 task 2 (tools/emit_b8_02.py): small tables in code_02 / code_03 (RS 0x08024424..0x08039004).
@ Claude, 2026-12-13.

@ A run of null pointer-table entries (the gaps between the real pointers of a handler table).
.macro null_ptrs n
    .fill \n, 4, 0
.endm

@ One row of a table of words / halfwords / bytes indexed by a variant number (reader noted at the table).
.macro u32_row vals:vararg
    .word \vals
.endm

.macro u16_row vals:vararg
    .hword \vals
.endm

.macro u8_row vals:vararg
    .byte \vals
.endm

@ Signed (dx, dy) step list read by sub_08024A..: pairs of s8, ended by dx = 0x7F (then 2 pad bytes).
.macro step_off dx, dy
    .byte \dx, \dy
.endm

.macro step_off_end
    .byte 0x7F, 0, 0, 0
.endm

@ {u32 key, u32 value} list searched by key, ended by key 0xFF (the end record is {0xFF, 0xFF}).
.macro key_val key, val
    .word \key, \val
.endm
