@ Macros for batch-8 task b8-05 (tools/emit_b8_05.py). Claude, 2026-12-13.

@ 16-byte screen-callback record, indexed by a scene number (e.g. BN4 sub_0806A978 at 0x0806A978):
@ the first three words go to SetHBlankAndVBlankCallbacks (sub_08001E7C: hblank handler, vblank handler,
@ third handler; 0x0300593D is the empty IWRAM handler), the fourth is OR-ed into DISPCNT (0x0800 = BG3 on).
.macro hv_cb_rec hblank, vblank, third, dispcnt
    .4byte \hblank, \vblank, \third, \dispcnt
.endm

@ Last two words of a background-scene descriptor (9 words: LZ77 tile source/dest pairs, then the palette
@ destination in IWRAM and the palette length in bytes). Read by sub_08026234 / sub_08026266.
.macro bg_scene_pal dst, size
    .4byte \dst, \size
.endm

@ Entry of a sprite load list read by SpriteCache_LoadList (sub_08002A4A): sprite list number and sprite
@ index in it; a list ends with a first byte of 0xFF (written as the halfword 0xFFFF).
.macro sprite_load list, id
    .byte \list, \id
.endm

.macro sprite_load_end
    .hword 0xFFFF
.endm
