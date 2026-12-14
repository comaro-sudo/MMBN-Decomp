@ Macros of the batch-9 task-1 decoded tables (Claude, 2026-12-14). tools/emit_b9_01.py.
@ Add `.include "include/b9_01.inc"` at the end of include/data_macros.inc.

@ End of a TileAnim_StartList descriptor list (sub_08002500 stops on any negative word).
.macro tile_anim_end
    .4byte 0xFFFFFFFF
.endm

@ A TileAnim frame whose value is a pointer that differs between the versions (RS and BM addresses).
.macro tanim_frame_v rs_value, bm_value, frames
    .if VERSION_BM
    .4byte \bm_value, \frames
    .else
    .4byte \rs_value, \frames
    .endif
.endm
