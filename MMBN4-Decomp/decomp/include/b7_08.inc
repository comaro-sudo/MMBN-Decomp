@ Macros for tools/emit_b7_08.py (batch 7, task 8: code_06 0x0809D4CC..0x0809EFB0).
.ifndef B7_08_INC
.set B7_08_INC, 1

@ Actor placement record (32 B), read by sub_0809D9FC: {script ptr stored at obj+0x30 (0 = none),
@ u8 kind -> obj+5, u8 facing, u8 unk (0xFF), u8 enable (0 = skip the rest), start x/y/z, second x/y/z (16.16)}.
.macro evt_actor script, kind, facing, unk, enable, x, y, z, x2, y2, z2
    .word \script
    .byte \kind, \facing, \unk, \enable
    .word \x, \y, \z, \x2, \y2, \z2
.endm

@ Position + facing record (8 B): s16 x, s16 y, u16 z/flag, u16 facing (1,3,5,7). Indexed by n*8
@ (sub_0809F4A8 reads dat_0809EFB0; dat_0809EEB8 is its alternate set).
.macro pos_dir x, y, z, dir
    .hword \x, \y, \z, \dir
.endm

@ NpcRunScript op 0x3F (sub_080A8C48): jump to one of 4 targets, indexed by byte [[sl+0x44]+0xC].
.macro npc_switch4 p0, p1, p2, p3
    .byte 0x3F
    .4byte \p0, \p1, \p2, \p3
.endm

.endif
