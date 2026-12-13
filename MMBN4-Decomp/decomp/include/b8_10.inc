@ Batch 8 task 10: typed tables (tools/emit_b8_10.py). One row per line.
.macro tbl_u8 vals:vararg
    .byte \vals
.endm
.macro tbl_s8 vals:vararg
    .byte \vals
.endm
.macro tbl_u16 vals:vararg
    .2byte \vals
.endm
.macro tbl_s16 vals:vararg
    .2byte \vals
.endm
.macro tbl_u32 vals:vararg
    .4byte \vals
.endm
