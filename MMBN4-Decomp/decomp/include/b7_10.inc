@ Macros for batch-7 task 10 tables in code_06 (tools/emit_b7_10.py). Claude, 2026-12-12.

@ 8-direction step table of a moving object: anim index (bit 8 = flip), 16.16 velocity x, y.
@ Read from [anim]->[obj+0x14], [+4]->[obj+0x40], [+8]->[obj+0x44].
.macro mv_step anim, vx, vy
    .word \anim, \vx, \vy
.endm

@ Cylinder collision shape: offset x, y, z (16.16) and three parameters passed to CylinderCol_Push (sub_080A6910).
.macro cyl_col x, y, z, p3, p4, p5
    .word \x, \y, \z, \p3, \p4, \p5
.endm

@ Unit direction vector, 16.16.
.macro dir_vec x, y
    .word \x, \y
.endm

@ Arc target of a kind-5 object (sub_080A7242: x, y -> CalcArcVelocityByApex), 8 bytes.
.macro arc_target x, y, z, w
    .hword \x, \y, \z, \w
.endm

@ NpcCmd_SetCharSprite table (sub_080A8880): sprite id, [obj+0x68]>>24 byte, [obj+0x16] byte; ended by id 0xFF.
.macro npc_char_sprite id, b68, b16
    .byte \id, \b68, \b16
.endm
.macro npc_char_sprite_end
    .byte 0xFF, 0x00
.endm

@ ObjectKind5 flag props (8 bytes): flag tested, two flags set, 2 unused bytes.
.macro kind5_flags test, set_a, set_b, unused
    .hword \test, \set_a, \set_b, \unused
.endm
@ Same with sub-OAM mask and palette (sub_080AE864 +6, +7).
.macro kind5_flags_spr test, set_a, set_b, mask, pal
    .hword \test, \set_a, \set_b
    .byte \mask, \pal
.endm

@ 6-byte prop (sub_080AF3F0): sprite, animation, priority (0xFF = computed), palette, s16 flag.
.macro prop6 sprite, anim, prio, pal, flag
    .byte \sprite, \anim, \prio, \pal
    .hword \flag
.endm

@ Spawn position of ObjectKind5 spawned by sub_080AF51C: x, y, z (s16).
.macro spawn_pos x, y, z
    .hword \x, \y, \z
.endm

@ Kind-0xB walker path (dat_080AF550 lists): 18-byte record of 9 s16, then a 4-byte tail.
.macro kb_step f0, f1, f2, f3, f4, anim, f6, f7, f8
    .hword \f0, \f1, \f2, \f3, \f4, \anim, \f6, \f7, \f8
.endm
.macro kb_end a, b
    .hword \a, \b
.endm
