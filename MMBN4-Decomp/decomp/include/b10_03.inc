@ Macros for batch-10 task 3 (tools/emit_b10_03.py). Claude, 2026-12-25.

@ Map music: one song number per map of a group. Reader at 0x0802BCCC (BN4_MAP_MUSIC, docs/re/songs.md):
@ {group | 0xFFFFFF00, pointer to these bytes} records, indexed by the map number.
.macro map_songs a:vararg
    .byte \a
.endm

@ 16.16 fixed-point (x, y) point (table at 0x08073468, 8 bytes a row).
.macro fx_xy x, y
    .4byte \x, \y
.endm
@ 16.16 (x, y, z) positions (dat_080898E4) use fx_xyz of include/b7_12.inc.
