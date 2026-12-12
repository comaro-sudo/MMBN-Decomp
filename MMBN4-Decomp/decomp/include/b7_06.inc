@ Macros for the batch-7 task 6 tables (tools/emit_b7_06.py). Claude, 2026-12-12.

@ One TileAnim_StartList step list: three halfwords, the last 0xFFFF (6 bytes), listed in dat_080758BC.
.macro tile_anim_row a, b, end
    .hword \a, \b, \end
.endm
