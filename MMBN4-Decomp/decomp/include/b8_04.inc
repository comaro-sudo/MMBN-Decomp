@ Macros of batch-8 task 4 (Claude, 2026-12-13). tools/emit_b8_04.py.
@ Add `.include "include/b8_04.inc"` at the end of include/data_macros.inc (the main session does).

@ A 16-byte per-map row: argument passed to BN4_START_CUTSCENE for map object 0xF0+slot (sub_0802A28C
@ via dat_08029C7C/dat_08029D6C); listed values fill slots 0.., the rest are 0xFF (none).
.macro map_obj_row a=0xFF, b=0xFF, c=0xFF, d=0xFF, e=0xFF, f=0xFF, g=0xFF, h=0xFF, i=0xFF, j=0xFF, k=0xFF, l=0xFF, m=0xFF, n=0xFF, o=0xFF, p=0xFF
    .byte \a, \b, \c, \d, \e, \f, \g, \h, \i, \j, \k, \l, \m, \n, \o, \p
.endm
