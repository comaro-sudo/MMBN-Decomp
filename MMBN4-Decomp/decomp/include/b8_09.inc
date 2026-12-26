@ Macros for batch-8 task 9 (tools/emit_b8_09.py), code_06 0x080997EA..0x080A583A. Claude, 2026-12-13.

@ Cutscene movement scripts use the camera-script VM macros cam_* (include/b7_07.inc): op 0x50 of the cutscene
@ engine stores the script pointer at [[sl+0x14]+0x14] (sub_08005664 / sub_0802BDE8); the interpreter at
@ 0x0802BE0C runs one op per frame (table at 0x0802BE2C, ops 0x00..0x40 in steps of 4).
@ The first bytes of an op whose opcode (and maybe more) sit in the preceding cutscene decode
@ (a csc_end or csc_op that is really the start of the script).
.macro cam_tail b:vararg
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
