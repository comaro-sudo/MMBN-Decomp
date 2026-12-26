@ Data-table macros for the decoded tables (Claude, 2026-11-27). Loaded once, by include/macros.inc,
@ before every segment: GNU as needs a macro defined before its first use, and rom.s assembles
@ the segments in address order. Used by the decomp/tools/emit_*.py table emitters.

.macro chip_code id, code
    .hword (\id) | ((\code) << 9)
.endm

.macro formation id, col, row, kind
    .byte \id, \col, \row, \kind
.endm

.macro formation_end
    .byte 0xFF
.endm

.macro chip_codes id, c0, c1, c2, c3
    .hword \id
    .byte \c0, \c1, \c2, \c3
.endm

.macro event_spawn x, y, z, unk, params
    .hword \x, \y, \z, \unk
    .word \params
.endm

.macro event_spawn_end
    .word 0, 0, 0
.endm

.macro flag_prop list, sprite, anim, pal, attr, test, flag_a, flag_b, unk
    .byte \list, \sprite, \anim, \pal
    .word \attr
    .hword \test, \flag_a, \flag_b, \unk
.endm

.macro obj_spawn kind, arg, unk, x, y, z, param
    .byte \kind, \arg
    .hword \unk
    .word \x, \y, \z, \param
.endm

.macro obj_spawn_end
    .word 0xFF
.endm

@ NaviCust program-part shape: 5 rows of 5 cells, one byte per cell (1 = filled), top row first.
@ Each row is written as a 5-bit binary number, leftmost cell = highest bit (tools/emit_ncp_shapes.py).
.macro ncp_row bits
    .byte (\bits >> 4) & 1, (\bits >> 3) & 1, (\bits >> 2) & 1, (\bits >> 1) & 1, \bits & 1
.endm

.macro ncp_shape r0, r1, r2, r3, r4
    ncp_row \r0
    ncp_row \r1
    ncp_row \r2
    ncp_row \r3
    ncp_row \r4
.endm

@ Battle-field panel layout: 3 rows of 6 panels, each row written as 6 hex digits in column order (left
@ first); stored as one word per row with column 0 in the lowest nibble (sub_080091BC, tools/emit_field_layouts.py).
.macro field_row cells
    .word ((\cells >> 20) & 15) | (((\cells >> 16) & 15) << 4) | (((\cells >> 12) & 15) << 8) | (((\cells >> 8) & 15) << 12) | (((\cells >> 4) & 15) << 16) | ((\cells & 15) << 20)
.endm

.macro field_layout r0, r1, r2
    field_row \r0
    field_row \r1
    field_row \r2
.endm

@ FireBstr fire-event points (BN4_FIRE_EVENT_POINTS, tools/emit_map_event_points.py): per net map, a list of fire spots.
.macro map_event_map map, list, flag_a, flag_b, flag_c
    .word \map, \list, \flag_a, \flag_b, \flag_c
.endm

.macro map_event_map_end
    .word 0, 0, 0, 0
.endm

.macro map_event_point x, y, z, group, index
    .hword \x, \y, \z
    .byte \group, \index
.endm

.macro map_event_point_end
    .hword 0, 0, 0
    .byte 0xFF, 0
.endm

@ Overworld prop sprite (BN4_PROP_SPRITES, object kind 5 type 0; tools/emit_prop_sprites.py).
@ priority 0xFF = computed from the position; flag < 0 = always shown, else shown while the flag is set;
@ pal_alt replaces pal while flag 0x117C is set.
.macro prop_sprite list, sprite, anim, priority, oam_mask, pal, pal_alt, flag
    .byte \list, \sprite, \anim, \priority
    .word \oam_mask
    .byte \pal, \pal_alt
    .hword \flag
.endm

@ NaviCust program record (BN4_NAVICUST_PROGRAMS, 16 B; docs/re/navicust-programs.md, tools/emit_ncp_programs.py).
@ Groups of 4 records = one program in up to 4 colours. excl_group: programs sharing a non-zero value bug
@ when placed together; is_plus: plus part; colour: 1 White, 2 Pink, 3 Yellow, 4 Red, 5 Blue, 6 Green
@ (0 = this variant doesn't exist; Red/Blue order tentative); effect: effect class 0-10.
.macro ncp_program excl_group, is_plus, flag2, colour, effect, shape, shape_alt
    .byte \excl_group, \is_plus, \flag2, \colour
    .byte \effect, 0xFF, 0xFF, 0xFF
    .word \shape, \shape_alt
.endm

@ Homepage link destination (BN4_HP_LINKS, 16 B; tools/emit_hp_links.py): group, map, kind (0x08 a position,
@ 0x10 a transition with no position), facing, then x, y, z in 16.16 fixed point.
.macro hp_link group, map, kind, facing, x, y, z
    .byte \group, \map, \kind, \facing
    .word \x, \y, \z
.endm

@ Map warp record (16 B; docs/re/code05-tables.md, tools/emit_warps.py): destination group (bit 7 = net), map,
@ flags (0x08 position, 0x0C same map, 0x10 null/transition, ...), facing on arrival, then x, y, z in 16.16.
@ Each map group's setup routine stores table[map] at [[sl+0x14]+0x14]; ScriptCmd_startWarp picks record n.
.macro warp group, map, flags, facing, x, y, z
    .byte \group, \map, \flags, \facing
    .word \x, \y, \z
.endm

@ Collision region (BN4_COLL_MASKS, tools/emit_coll_masks.py): the u32 mask for side 0 and for side 1.
.macro coll_region side0, side1
    .word \side0, \side1
.endm

@ Random spawn spot (BN4_SPAWN_SPOTS, tools/emit_spawn_spots.py): an (x, y) s16 pair.
.macro spawn_spot x, y
    .hword \x, \y
.endm

@ FireBstr fire-event cluster parameters (BN4_FIRE_EVENT_PARAMS, 32 B; tools/emit_fire_params.py,
@ docs/re/code06-tables.md block 2). b0-b5: tag, pose0, pose_ok, pose_end, sprite_arg, speed_row (names
@ tentative), h6, then two (x, y, z) 16.16 positions: camera (tentative) and player (tentative).
.macro fire_param b0, b1, b2, b3, b4, b5, h6, cx, cy, cz, px, py, pz
    .byte \b0, \b1, \b2, \b3, \b4, \b5
    .hword \h6
    .word \cx, \cy, \cz, \px, \py, \pz
.endm

@ Shop item-row BG map (BN4_SHOP_ROW_MAPS, tools/emit_shop_rows.py): 18 x 2 tiles, palette `pal`, tiles
@ base, base+2, ... on the top row and base+1, base+3, ... below; columns 8 and 10 are blank (0).
.macro shop_row_half pal, base, lo
    .irp k, 0, 1, 2, 3, 4, 5, 6, 7
        .hword (\pal << 12) | (\base + 2 * \k + \lo)
    .endr
    .hword 0, (\pal << 12) | (\base + 16 + \lo), 0
    .irp k, 9, 10, 11, 12, 13, 14, 15
        .hword (\pal << 12) | (\base + 2 * \k + \lo)
    .endr
.endm

.macro shop_row_map pal, base
    shop_row_half \pal, \base, 0
    shop_row_half \pal, \base, 1
.endm

@ Follower-sprite path step (BN4_FOLLOWER_PATHS, 7 s16; tools/emit_follower_paths.py,
@ docs/re/code06-tables.md block 1): dx0, dy0, dx4, dy6, turn, ox, oy (field names tentative).
.macro follower_step dx0, dy0, dx4, dy6, turn, ox, oy
    .hword \dx0, \dy0, \dx4, \dy6, \turn, \ox, \oy
.endm

@ Roaming-sprite movement script (BN4_ROAM_SCRIPTS; tools/emit_roam_scripts.py, docs/re/code06-tables.md
@ block 4). Interpreter sub_080A3FF8; the opcode is a byte offset into dat_080A402C.
.macro rm_set x, y
    .2byte 0x00, \x, \y
.endm
.macro rm_glide x, y, frames
    .2byte 0x04, \x, \y, \frames
.endm
.macro rm_chase n, frames
    .2byte 0x08, \n, \frames
.endm
.macro rm_end
    .2byte 0x0C
.endm
.macro rm_idle
    .2byte 0x10
.endm
.macro rm_wait frames
    .2byte 0x14, \frames
.endm
.macro rm_face2
    .2byte 0x18
.endm

@ Slide-show script ops (BN4_SLIDE_SCRIPT, code_10; tools/emit_code10_tables.py, docs/re/m4a-tables.md).
@ Interpreter sub_0811034C; the op byte is a byte offset into dat_08110364.
.macro slide_img id, col, tiles
    .byte 0x00, \id, \col, \tiles
.endm
.macro slide_img_p op, id, col, tiles
    .byte \op, \id, \col, \tiles
.endm
.macro slide_wait64 n
    .byte 0x04, \n
.endm
.macro slide_wait n
    .byte 0x08, \n
.endm
.macro slide_end
    .byte 0x0C
.endm
.macro slide_close
    .byte 0x10
.endm
.include "include/b7_03.inc"
.include "include/b7_02.inc"
.include "include/b7_04.inc"
.include "include/b7_06.inc"
.include "include/b7_01.inc"
.include "include/b7_07.inc"
.include "include/b7_08.inc"
.include "include/b7_10.inc"
.include "include/b7_09.inc"
.include "include/b7_11.inc"
.include "include/b7_12.inc"
.include "include/b8_01_tables.inc"
.include "include/b8_05.inc"
.include "include/b8_01.inc"
.include "include/b8_02.inc"
.include "include/b8_04.inc"
.include "include/b8_10.inc"
.include "include/b8_11.inc"
.include "include/b8_06.inc"
.include "include/b8_09.inc"
.include "include/b8_12.inc"
.include "include/b9_01.inc"
.include "include/b9_02.inc"
.include "include/b10_03.inc"
.include "include/b10_05.inc"
.include "include/b10_06.inc"
.include "include/b10_04.inc"
