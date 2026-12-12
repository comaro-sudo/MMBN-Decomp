@ Macros for tools/emit_b7_09.py (code_06 tables, batch 7 task 9; docs/re/code06-tables.md style).
@ Field names are tentative; layouts come from the readers (see the tool's header).

@ 4-byte option record of a pick set (dat_0809F79C -> 8 sets of 4): type, value, time (0x3C), mask (0xFF).
.macro pick_opt kind, val, time, mask
    .byte \kind, \val, \time, \mask
.endm

@ Net scene record, 0x30 B (dat_0809FB9C, sub_0809FC6A: index * 0x30).
@ +0..+0xF small params, +0x10 camera x/y/z (16.16), +0x1C player x/y/z (16.16), +0x28 NpcSpawnList, +0x2C RAM ptr.
.macro net_scene b0, b1, b2, b3, b4, b5, b6, b7, c0, c1, c2, c3, h0, h1, cx, cy, cz, px, py, pz, npcs, ram
    .byte \b0, \b1, \b2, \b3, \b4, \b5, \b6, \b7, \c0, \c1, \c2, \c3
    .2byte \h0, \h1
    .4byte \cx, \cy, \cz, \px, \py, \pz, \npcs, \ram
.endm

@ Spot (x, y, z) as s16 (sets of 16 per map, dat_0809FFDC -> dat_080A0010..).
.macro spot3 x, y, z
    .2byte \x, \y, \z
.endm

@ Two 16.16 values (x, y); the 3x3 grid dat_080A0B04.
.macro pos_pair x, y
    .4byte \x, \y
.endm

@ Two inclusive u16 ranges (lo, hi, lo, hi); dat_080A0E3C, checked against a value in sub_080A0D04's loop.
.macro range2 lo0, hi0, lo1, hi1
    .2byte \lo0, \hi0, \lo1, \hi1
.endm

@ Rectangle in 16.16: x offset, y offset, max dx, max dy (dat_080A20F4, sub_080A20A0).
.macro rect16 x, y, w, h
    .4byte \x, \y, \w, \h
.endm

@ Item spot (dat_080A2420 lists): x, y (s16), event flag tested/cleared, event flag set when found; list ends with 0,0.
.macro item_spot x, y, flag, flag2
    .2byte \x, \y, \flag, \flag2
.endm
.macro item_spot_end
    .4byte 0, 0
.endm

@ Net record 0x2C B (dat_080A2E54, sub_080A2F12): 2 bytes, u16, six 16.16, then 3 s16 and 5 u16.
.macro net_rec2c b0, b1, h2, v0, v1, v2, v3, v4, v5, s0, s1, s2, u0, u1, u2, u3, u4
    .byte \b0, \b1
    .2byte \h2
    .4byte \v0, \v1, \v2, \v3, \v4, \v5
    .2byte \s0, \s1, \s2, \u0, \u1, \u2, \u3, \u4
.endm

@ Net record 0x24 B (dat_080A34A0, sub_080A34FA): four s16 triples, 6 bytes, one more triple.
.macro net_rec24 a0, a1, a2, b0, b1, b2, c0, c1, c2, d0, d1, d2, k0, k1, k2, k3, k4, k5, e0, e1, e2
    .2byte \a0, \a1, \a2, \b0, \b1, \b2, \c0, \c1, \c2, \d0, \d1, \d2
    .byte \k0, \k1, \k2, \k3, \k4, \k5
    .2byte \e0, \e1, \e2
.endm

@ Net record 0x16 B (dat_080A3A40, sub_080A3A96): three s16 triples and 4 bytes.
.macro net_rec16 a0, a1, a2, b0, b1, b2, c0, c1, c2, k0, k1, k2, k3
    .2byte \a0, \a1, \a2, \b0, \b1, \b2, \c0, \c1, \c2
    .byte \k0, \k1, \k2, \k3
.endm

@ Direction/step record 12 B (dat_080A58A4 tables, 8 or 24 each): id, two 16.16 values (stored at obj +0x40/+0x44).
.macro dir_rec id, vx, vy
    .4byte \id, \vx, \vy
.endm
