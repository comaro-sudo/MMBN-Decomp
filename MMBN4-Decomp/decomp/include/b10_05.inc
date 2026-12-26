@ Batch 10 task 5 macros.
.ifndef B10_05_INC
.set B10_05_INC, 1

@ NPC op 0x3F (handler sub_080A8C48): jumps to the target picked by the player's facing ([sl+0x44]+0xC).
.macro npc_switch_facing t0, t1, t2, t3
    .byte 0x3F
    .4byte \t0, \t1, \t2, \t3
.endm

.endif
