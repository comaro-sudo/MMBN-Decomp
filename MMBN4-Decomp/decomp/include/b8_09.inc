@ Macros for batch-8 task 9 (tools/emit_b8_09.py), code_06 0x080997EA..0x080A583A. Claude, 2026-12-13.

@ Cutscene movement scripts. Set by cutscene op 0x50 (csc_b1_ptr 0x50, 0, <script>), which stores the pointer
@ at [[sl+0x14]+0x14] (sub_08005664 / sub_0802BDE8); run one op per frame by the interpreter at 0x0802BE0C.
@ Dispatch is table[op] with ops 0x00..0x40 in steps of 4 (table at 0x0802BE2C); only these ops are used here.
@ 0x00 x y z  : set the object's position, three s16 shifted left by 12 (7 bytes).
@ 0x04 t dx dy dz : for t frames, add the three s16 shifted left by 8 each frame (9 bytes).
@ 0x08        : end of script (the interpreter stops).
@ 0x0C t      : wait t frames (3 bytes).
.macro mvs_pos x, y, z
    .byte 0x00
    .hword \x, \y, \z
.endm
.macro mvs_move t, dx, dy, dz
    .byte 0x04
    .hword \t, \dx, \dy, \dz
.endm
.macro mvs_end
    .byte 0x08
.endm
.macro mvs_wait t
    .byte 0x0C
    .hword \t
.endm
@ The first bytes of an op whose opcode (and maybe more) sit in the preceding cutscene decode
@ (a csc_end or csc_op that is really the start of the script).
.macro mvs_tail b:vararg
    .byte \b
.endm

@ 13 bytes between a cutscene script and a movement script: kind byte and three s32 (16.16) values
@ (tentative: position of the object the script moves).
.macro csc_obj_pos kind, x, y, z
    .byte \kind
    .4byte \x, \y, \z
.endm
@ The same with the three bytes before it: a u16 and a byte (16-byte record pointed to by cutscene op 0x48).
.macro csc_obj_rec head, head8, kind, x, y, z
    .hword \head
    .byte \head8
    .byte \kind
    .4byte \x, \y, \z
.endm

@ Tile / palette animation lists (cutscene op 0x33 and movement op 0x20 -> sub_08002048, stepped by sub_080020C0
@ for up to 18 slots of 24 bytes at 0x02009F50). Header 12 bytes: two parameters stored at slot +12/+16
@ (the second is a RAM or VRAM address), then the kind byte (index into the handler table at 0x0800214C,
@ steps of 4) and the slot number; frames follow.
.macro tanim_hdr p0, dest, kind, slot, b10, b11
    .4byte \p0, \dest
    .byte \kind, \slot, \b10, \b11
.endm
@ The last 9 bytes of a header whose first 3 bytes were decoded as cutscene ops (p0 high byte first).
.macro tanim_hdr_tail p0_hi, dest, kind, slot, b10, b11
    .byte \p0_hi
    .4byte \dest
    .byte \kind, \slot, \b10, \b11
.endm
@ A frame: value for the handler (palette color | 0x8000...) and the number of frames it lasts.
.macro tanim_frame value, frames
    .4byte \value, \frames
.endm
@ Ends of a list: 0 stops it, 1 restarts it from the first frame, 2 + pointer continues at the pointer.
.macro tanim_end
    .4byte 0
.endm
.macro tanim_restart
    .4byte 1
.endm
.macro tanim_jump target
    .4byte 2, \target
.endm
