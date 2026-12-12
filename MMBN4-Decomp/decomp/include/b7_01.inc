@ Macros for the batch-7 task b7-01 tables (tools/emit_b7_01.py). Claude, 2026-12-12.

@ gBgPresets: four BGxCNT values (BG0..BG3), copied to [sl+8]+4 by SetBgPreset.
.macro bg_preset c0, c1, c2, c3
    .hword \c0, \c1, \c2, \c3
.endm

@ gObjectPoolInitDescs record (16 B): RAM block to clear (size bytes), object array, then per object
@ byte +2 = kind, byte +3 = index, stride, count (ObjectPool_ClearKind).
.macro pool_desc clear_ptr, objs_ptr, size, kind, stride, count
    .word \clear_ptr, \objs_ptr
    .hword \size
    .byte \kind, \stride, \count, 0, 0, 0
.endm

@ gOverlayTaskTable record (16 B): update function, word +4 (unused so far), word +8 (copied to task +4), byte +0xC (task +2).
.macro overlay_task fn, w4, w8, bc
    .word \fn, \w4, \w8, \bc
.endm

@ BN4_SAVE_SLOT_OFFSETS entry: offset added to the save base for pointer [sl+0x40+4*i].
.macro save_off ofs
    .word \ofs
.endm

@ Panel pattern lists: (dx, dy) signed byte pairs ended by 0x7F.
.macro pat_cell dx, dy
    .byte \dx, \dy
.endm
.macro pat_end
    .byte 0x7F
.endm

@ BN4_PANEL_MASKS row: two words of panel bits.
.macro panel_mask lo, hi
    .word \lo, \hi
.endm

@ Timed status record (8 B): flag mask set in [obj+0x68], duration in frames stored at obj byte offset `field`.
.macro status_dur mask, frames, field
    .word \mask
    .hword \frames
    .byte \field, 0
.endm

@ BG tilemap rectangle fill (6 B, list ended by 0xFF): sub_0801ED30(x, y, tile|pal<<12, w, h, mode).
.macro bg_rect x, y, w, h, pal, mode
    .byte \x, \y, \w, \h, \pal, \mode
.endm
