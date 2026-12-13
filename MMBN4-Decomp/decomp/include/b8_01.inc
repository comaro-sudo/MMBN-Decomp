@ Macros for tools/emit_b8_01.py (batch 8, task 1: code_00..code_02 small tables).
@ Typed arrays: the element width comes from the reading routine (ldrb / ldrsb / ldrh / ldr), noted per table.

.macro byte_row a:vararg
    .byte \a
.endm

.macro half_row a:vararg
    .hword \a
.endm

.macro word_row a:vararg
    .4byte \a
.endm

@ Signed (dx, dy) step plus a third byte (ldrsb, ldrsb, ldrb).
.macro step_rec dx, dy, extra
    .byte \dx, \dy, \extra
.endm

@ 12-byte DMA-queue record read by DmaQueue_PushMode2: source, destination, length in bytes.
.macro dmaq_rec src, dst, len
    .4byte \src, \dst, \len
.endm
