@ Macros for tools/emit_b7_02.py (batch 7, task 2: code_01 0x0801F508..0x08020CE0, code_02 0x080211B0..0x0802D94C).
@ Claude, 2026-12-12.

@ NPC dialogue script step (dat_08020B30 lists; sub_08020AAC): type 0 opens a dialogue, 1 a DMA, 2 sets the mood,
@ anything else ends. Field meanings are tentative.
.macro dlg_step type, arg
    .byte \type, \arg
.endm

@ FF-terminated list of (a, b) byte pairs behind a 0x50 header byte (dat_08020CC4 groups; read by the loop at 0x08020C9A,
@ each pair becomes (a << 16) | b for sub_080078A8).
.macro pt_list pts:vararg
    .byte 0x50, \pts, 0xFF
.endm

@ Program Advance recipe (BN4_PA_RECIPES): n, kind, PA id, chips (u16: id | code << 9).
@ kind 0: one chip, repeated n times. kind 1: n listed chips, codes not read.
.macro pa_row n, pa, chip
    .byte \n, 0
    .hword \pa, \chip
.endm
.macro pa_ids n, pa, chips:vararg
    .byte \n, 1
    .hword \pa, \chips
.endm

@ Overworld tile-run descriptor (dat_08025AB0 table; sub_08025A20): count, vertical flag, first tile, palette add,
@ second-pass tile offset.
.macro tile_run count, vert, tile, pal, step
    .byte \count, \vert
    .hword \tile
    .byte \pal, \step
.endm

@ WordFill(addr, size) range (dat_08025C50 groups; sub_08025C10 fills each with 0xFFFFFFFF).
.macro fill_range addr, size
    .4byte \addr, \size
.endm

@ Event flag implications and triggers (sub_0802A44C, sub_0802A4C8, sub_0802A540, sub_0802A6C8).
.macro flag_implies if_set, then_set
    .hword \if_set, \then_set
.endm
.macro key_flag key, flag
    .hword \key, \flag
.endm
.macro story_trigger key, set_flag, need_flag
    .hword \key, \set_flag, \need_flag
.endm
.macro cs_trigger need_flag, clear_flag, arg
    .4byte \need_flag, \clear_flag, \arg
.endm

@ Object spawn record (dat_0802D94C, passed to sub_08031710); fields tentative.
.macro obj_rec a, b, c, d, e, f
    .byte \a, \b
    .hword \c
    .byte \d, \e
    .hword \f
.endm
