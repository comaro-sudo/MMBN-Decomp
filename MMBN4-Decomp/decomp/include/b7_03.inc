@ Macros for the batch-7 task-3 tables (tools/emit_b7_03.py). Claude, 2026-11-29.
@ For testing, add `.include "include/b7_03.inc"` at the end of include/data_macros.inc.

@ Menu sprite spawn record, 8 B, terminated by 8 x 0xFF (read by sub_08031710, which calls
@ BN4_MENU_SPRITE_SPAWN with r0 = kind, r1 = id, r2 = param word). unk is 0xFFFF in every record.
.macro menu_sprite8 kind, id, unk, param
    .byte \kind, \id
    .hword \unk
    .word \param
.endm

.macro menu_sprite8_end
    .word 0xFFFFFFFF, 0xFFFFFFFF
.endm

@ Menu sprite spawn record, 4 B, terminated by 4 x 0xFF (read by sub_08053F8C: r0 = kind, r1 = id,
@ r2 = u16 param).
.macro menu_sprite4 kind, id, param
    .byte \kind, \id
    .hword \param
.endm

.macro menu_sprite4_end
    .word 0xFFFFFFFF
.endm

@ Ordered list of ids, one byte each (item menu order: sub_08032CA8 walks it and keeps the entries
@ whose owned-count byte is non-zero).
.macro id_bytes ids:vararg
    .byte \ids
.endm

@ Event flag number in a u32 list (sub_080349A0 / sub_0803BEB0 test them with TestEventFlag).
.macro event_flag_word flag
    .word \flag
.endm

@ u16 id followed by a zero u16 (array read with ldrh at 2*index by sub_0803C2D8; tentatively chip ids).
.macro id_hword_pair id
    .hword \id, 0
.endm

@ Header of an animation group at 0x08043814..: destination (RAM palette buffer slot) and byte length (0x40),
@ then anim_frame pairs {0xFFFF0000, source} and an end pair {1, 0}. Tentative reading.
.macro anim_dst dst, len
    .word \dst, \len
.endm
