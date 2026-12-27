; ============================================================
; WP-D6: StatMAX, a one-cell NaviCust plus part (plan/stat-program.md).
; Attack, Speed and Charge +4 (the game caps these 0-based levels at 4, so all three reach level 5)
; and HP +400. White. Given once, for beating Duo (the story's final battle; a save already past the
; ending gets it on its first Duo rematch): wp_d2_duo_story_grant.asm calls stat_program_grant.
;
; It takes over WeapLV+1 (group 40, item ids 0x160-0x163), which no script, shop, trader or Mystery
; Data gives in either version (all four variants have colour 0; Gemini, cprep15 A2).
;   - record 0xA0 (item 0x160): colour White, bug class 6 like the other buster parts, Speed+1's
;     one-cell shape. Variants 0x161-0x163 keep colour 0, so they stay unobtainable.
;   - NCP_HANDLERS[40] -> stat_program_handler (the apply step sub_08041974 calls it with
;     `mov lr, pc; bx r1`, so it returns with pop {pc} like the original handlers; bx lr would
;     switch to ARM state).
;   - name and description: patch/src/scripts/text/navicust_names.tpl, navicust_descs.tpl.
; Flag 0x0E73 = "StatMAX given" (unused by both games; 0x0D00-0x10FF survives New Game+, and so do
; the NaviCust counts at [sl+0x54]+0xC0..; cprep15 A3/A4).
; ============================================================

STAT_PROGRAM_ID         equ 0x160       ; 0xC0 + 4 x 40, variant 0
STAT_PROGRAM_COLOUR     equ 1           ; White
STAT_PROGRAM_GIVEN_FLAG equ 0x0E73

.org NCP_PROGRAMS + (STAT_PROGRAM_ID - 0xC0) * 16
    .byte   0                           ; +0 exclusivity group: none
    .byte   1                           ; +1 plus part (must stay off the Command Line)
    .byte   1                           ; +2 real program
    .byte   STAT_PROGRAM_COLOUR         ; +3 colour
    .byte   6                           ; +4 bug class when misplaced (as Attack/Speed/Charge+)
    .byte   0xFF, 0xFF, 0xFF            ; +5..+7
    .word   NCP_SHAPE_1CELL             ; +8 shape (one cell)
    .word   NCP_SHAPE_1CELL_ALT         ; +C

.org NCP_HANDLERS + 40 * 4
    .word   stat_program_handler | 1

.org FS_STAT_PROGRAM
; Apply-step handler for group 40. Battle vars 5, 6, 7 (Attack, Speed, Charge) live at
; [[sl+0x78] + var] (sub_0800D792 reads, sub_0800D78A writes; both are 4-instruction leaves, inlined
; here); the HP bonus halfword is at [[sl+0x6C]] (as sub_08041DE0..E38). Uses r0-r3 only.
stat_program_handler:
    push    r14
    mov     r3, r10
    ldr     r3, [r3, 0x78]
    mov     r2, 5
@@stat:
    ldrb    r0, [r3, r2]
    add     r0, 4
    cmp     r0, 4
    ble     @@store
    mov     r0, 4
@@store:
    strb    r0, [r3, r2]
    add     r2, 1
    cmp     r2, 7
    ble     @@stat
    mov     r0, r10
    ldr     r0, [r0, 0x6C]
    ldrh    r1, [r0]
    mov     r2, 200
    lsl     r2, r2, 1                   ; 400
    add     r1, r1, r2
    strh    r1, [r0]
    pop     r15

; StatMAX once: if flag 0x0E73 is clear, set it and add one White StatMAX. Called from
; duo_grant_rewards; preserves r4-r7.
stat_program_grant:
    push    r4-r7, r14
    ldr     r0, =STAT_PROGRAM_GIVEN_FLAG
    ldr     r3, =TEST_EVENT_FLAG | 1
    bl      @@call_r3
    bne     @@done
    ldr     r0, =STAT_PROGRAM_GIVEN_FLAG
    ldr     r3, =SET_EVENT_FLAG | 1
    bl      @@call_r3
    ldr     r0, =STAT_PROGRAM_ID
    mov     r1, STAT_PROGRAM_COLOUR
    mov     r2, 1
    ldr     r3, =INVENTORY_ADD_NAVICUST | 1
    bl      @@call_r3
@@done:
    pop     r4-r7, r15
@@call_r3:
    bx      r3
    .pool
.if . > FS_STAT_PROGRAM + FS_STAT_PROGRAM_SIZE
    .error "WP-D6 StatMAX: overruns its free-space slot"
.endif
