@ Macros for batch-8 task 6 (tools/emit_b8_06.py), code_05 0x08073A8C..0x080882A4. Claude, 2026-12-13.

@ Tail (8 B) of a 16-byte record of the screen-setup tables read by sub_080739E4 and its siblings
@ (record index = [[sl+0x40]+5]): words 0 and 1 are the first two SetHBlankAndVBlankCallbacks arguments
@ (the preceding .4byte lines), word 2 is the third argument (an IWRAM Thumb routine, 0x0300593D) and word 3
@ the bits ORed into DISPCNT ([[sl+8]]).
.macro scr_setup_tail cb3, dispcnt_bits
    .4byte \cb3, \dispcnt_bits
.endm

@ Last two words of the 8-word map-backdrop descriptor that follows two dma_desc triples (tentative: an IWRAM
@ address 0x03002A50 and the constant 0x20).
.macro dma_desc_tail a, b
    .4byte \a, \b
.endm

@ Camera script (op 0x50 of the cutscene engine runs it, VM at sub_0802BE0C, dispatch by op byte = 4 * index).
@ 0x00: set the camera position to (x, y, z) << 12.
.macro bcam_pos x, y, z
    .byte 0x00
    .hword \x, \y, \z
.endm
@ 0x04: for `frames` frames add (dx, dy, dz) << 8 to the camera position.
.macro bcam_move frames, dx, dy, dz
    .byte 0x04
    .hword \frames, \dx, \dy, \dz
.endm
@ 0x08: end of the script (the camera stays).
.macro bcam_end
    .byte 0x08
.endm
@ 0x0C: wait `frames` frames.
.macro bcam_wait frames
    .byte 0x0C
    .hword \frames
.endm
@ 0x40: switch the camera to follow-mode with the target data at `ptr` (sub_08025FCA(1, ptr); 0x02006164 is in EWRAM).
.macro bcam_follow ptr
    .byte 0x40
    .4byte \ptr
.endm
