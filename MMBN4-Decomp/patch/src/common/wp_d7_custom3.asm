; ============================================================
; WP-D7: Custom3, a NaviCust program for a 10-chip Custom screen (plan/custom-ten.md).
; Owner decisions 2026-12-27: +5 chips on its own (5 + 5 = 10), Yellow, 2x2, a bug when placed with
; Custom1 or Custom2, given once when the Standard and Mega Libraries are both complete.
;
; The Custom screen already handles 10 chips (NumberSoul deals 10; Gemini cprep17 part C): 10 hand slots
; at +0x20..+0x33, 10 tilemap rects, 10 VRAM icon slots, 10 cursor positions. What changes:
;   1. It takes over Invisibl (group 33, items 0x144-0x147), an old buster-element program that has no
;      colour in either version, so nothing gives it. Record 0x84 (item 0x144) becomes Custom3: Custom2's
;      parameters (solid, Yellow, bug class 3) and ElecWepn's 2x2 shapes. Variants 0x145-0x147 keep
;      colour 0.
;   2. NCP_HANDLERS[33] -> custom3_handler: var 0x12 = min(v + 5, 10).
;   3. The other var 0x12 writers cap at 10 instead of 8 (Custom1/HubBatc, Custom2, ModCard +2/+3), so
;      none of them can cut Custom3's 10 back to 8.
;   4. Bug rule: NaviCustCompileBugs' last rule call goes through VENEER_C3_BUGS to custom3_bug_rule,
;      which runs the original rule, then adds 1 to bug class 3 when Custom3 is placed together with
;      Custom1 or Custom2.
;   5. Hand clamp. Slots 8 and 9 also hold DarkChips, JunkSoul's recycled chips and SearchSoul's SHUFFLE
;      button:
;      - CustomScreen_Init's read of navi stat 0x12 goes through VENEER_C3_HAND; the hand is cut to 8
;        in SearchSoul (Soul state 4) and JunkSoul (0x0A);
;      - CustomScreen_CheckDarkChips cut the hand to 8 only in NumberSoul; now it cuts any hand over 8.
;        Its worried (emotion 1) and dark (5) paths branched past that clamp straight to the DarkChip
;        spawn, so the 10-chip deal overwrote slots 8-9 (found by ncp_test.py -k dark, 2026-12-27);
;        both branches now go through the clamp first.
;   6. Grant: the NaviCust menu init's call to NaviCustLoadToWorkBuf goes through VENEER_C3_MENU; if flag
;      0x0E74 is clear and both Libraries are complete, it sets the flag and adds one Yellow Custom3.
;      Opening the Navi Customizer is enough, so saves that are already complete get it too.
; Flag 0x0E74 = "Custom3 given": 0 hits in script flag opcodes in either ROM; its one aligned literal
; (0x080AC280) is in a data table; inside 0x0D00-0x10FF, which New Game+ keeps.
; ============================================================

CUSTOM3_ID          equ 0x144           ; 0xC0 + 4 x 33, variant 0
CUSTOM3_GROUP       equ 33
CUSTOM3_COLOUR      equ 3               ; Yellow
CUSTOM3_GIVEN_FLAG  equ 0x0E74
CUSTOM3_HAND_MAX    equ 10
CUSTOM_HAND_BL      equ 0x0801DCAE      ; CustomScreen_Init: bl BN4_NAVI_BYTE_SIDE (r0 side, r1 0x12); RS == BM
CUSTOM_DARK_CLAMP   equ 0x0801DF08      ; CustomScreen_CheckDarkChips: ldrb r0,[r5,#0xF]; cmp r0,#8; bne; RS == BM
CUSTOM_DARK_EMO5_BEQ equ 0x0801DEEC     ; CustomScreen_CheckDarkChips: cmp r0,#5 (emotion); beq _0801DF26; RS == BM
CUSTOM_DARK_EMO1_BEQ equ 0x0801DEF8     ; CustomScreen_CheckDarkChips: cmp r0,#1 (emotion); beq _0801DF26; RS == BM
NAVI_BYTE_SIDE      equ 0x0800D772      ; BN4_NAVI_BYTE_SIDE; RS == BM
LIB_STANDARD_FULL   equ 150
LIB_MEGA_FULL       equ 60

; ---- 1. the program record ----
.org NCP_PROGRAMS + (CUSTOM3_ID - 0xC0) * 16
    .byte   0                           ; +0 exclusivity group: none (the Custom1/2 conflict is rule 4 below)
    .byte   0                           ; +1 solid program (must touch the Command Line)
    .byte   1                           ; +2 real program
    .byte   CUSTOM3_COLOUR              ; +3 colour
    .byte   3                           ; +4 bug class, as Custom1/Custom2
    .byte   0xFF, 0xFF, 0xFF            ; +5..+7
    .word   NCP_SHAPE_2X2               ; +8 shape (2x2)
    .word   NCP_SHAPE_2X2_ALT           ; +C

; ---- 2. its apply-step handler ----
.org NCP_HANDLERS + CUSTOM3_GROUP * 4
    .word   custom3_handler | 1

; ---- 3. caps 8 -> 10 (cmp r1,#8 at +0xA, movs r1,#8 at +0xE in all four) ----
.org NCP_CUSTOM1_FN + 0xA
    cmp     r1, CUSTOM3_HAND_MAX
.org NCP_CUSTOM1_FN + 0xE
    mov     r1, CUSTOM3_HAND_MAX
.org NCP_CUSTOM2_FN + 0xA
    cmp     r1, CUSTOM3_HAND_MAX
.org NCP_CUSTOM2_FN + 0xE
    mov     r1, CUSTOM3_HAND_MAX
.org NCP_MODCARD_C2_FN + 0xA
    cmp     r1, CUSTOM3_HAND_MAX
.org NCP_MODCARD_C2_FN + 0xE
    mov     r1, CUSTOM3_HAND_MAX
.org NCP_MODCARD_C3_FN + 0xA
    cmp     r1, CUSTOM3_HAND_MAX
.org NCP_MODCARD_C3_FN + 0xE
    mov     r1, CUSTOM3_HAND_MAX

; ---- 5b. DarkChips: cut any hand over 8, not only NumberSoul's ----
.org CUSTOM_DARK_CLAMP
    ldrb    r0, [r5, 0x11]              ; was ldrb r0,[r5,#0xF] (the Soul state)
.org CUSTOM_DARK_CLAMP + 4
    .byte   0x0B, 0xDD                  ; ble +0x16 (was bne, the same target): a hand of 8 or less is kept

; The worried (emotion 1) and dark (5) paths' beq _0801DF26 (the spawn) now go to the clamp above, which
; ends in b _0801DF26. sub_0801DF38 reads r0 and r4 only, and the clamp keeps r4. RS == BM.
.org CUSTOM_DARK_EMO5_BEQ
    .byte   0x0C, 0xD0                  ; beq CUSTOM_DARK_CLAMP (was 0x1B: beq _0801DF26)
.org CUSTOM_DARK_EMO1_BEQ
    .byte   0x06, 0xD0                  ; beq CUSTOM_DARK_CLAMP (was 0x15: beq _0801DF26)

; ---- the three veneers ----
.org NCP_MENU_LOAD_BL
    bl      VENEER_C3_MENU
.org NCP_RULE5_BL
    bl      VENEER_C3_BUGS
.org CUSTOM_HAND_BL
    bl      VENEER_C3_HAND

.org VENEER_C3_MENU
    ldr     r3, =custom3_menu_hook | 1
    bx      r3
    .pool
.org VENEER_C3_BUGS
    ldr     r3, =custom3_bug_rule | 1
    bx      r3
    .pool
.org VENEER_C3_HAND
    ldr     r3, =custom3_hand_size | 1
    bx      r3
    .pool

.org FS_CUSTOM3
; Apply-step handler for group 33 (called with mov lr, pc; bx r1: returns with pop {pc}).
; var 0x12 lives at [[sl+0x78] + 0x12] (GetNaviStat8/SetNaviStat8 are 4-instruction leaves).
custom3_handler:
    push    r14
    mov     r3, r10
    ldr     r3, [r3, 0x78]
    ldrb    r0, [r3, 0x12]
    add     r0, 5
    cmp     r0, CUSTOM3_HAND_MAX
    ble     @@store
    mov     r0, CUSTOM3_HAND_MAX
@@store:
    strb    r0, [r3, 0x12]
    pop     r15

; NaviCustCompileBugs' last call (bl NCP_RULE5, then the caller pops r4-r7, pc). ip still holds the bug
; counters for NCP_RULE5. After it: scan the 25 placed programs at [sl+0x60] (8 bytes each, byte 0 = record
; index, 0 = end of list); group = index >> 2. Custom3 with Custom1 (2) or Custom2 (3) -> class 3 + 1.
custom3_bug_rule:
    push    r14
    ldr     r3, =NCP_RULE5 | 1
    bl      @@call_r3
    mov     r0, r10
    ldr     r0, [r0, 0x60]
    mov     r1, 0                       ; bit 0: Custom3 placed, bit 1: Custom1 or Custom2 placed
    mov     r2, 25
@@scan:
    ldrb    r3, [r0]
    cmp     r3, 0
    beq     @@scanned
    lsr     r3, r3, 2
    cmp     r3, CUSTOM3_GROUP
    bne     @@not3
    mov     r3, 1
    orr     r1, r3
    b       @@next
@@not3:
    cmp     r3, 2
    beq     @@isC12
    cmp     r3, 3
    bne     @@next
@@isC12:
    mov     r3, 2
    orr     r1, r3
@@next:
    add     r0, 8
    sub     r2, 1
    bne     @@scan
@@scanned:
    cmp     r1, 3
    bne     @@done
    mov     r0, r10
    ldr     r0, [r0, 0x64]              ; 16 bug counters
    ldrb    r1, [r0, 3]
    add     r1, 1
    strb    r1, [r0, 3]
@@done:
    pop     r15
@@call_r3:
    bx      r3

; CustomScreen_Init: r0 = navi stat 0x12 (the hand size); r5 = the Custom state. Cut it to 8 in
; SearchSoul (Soul state [r5+0xF] == 4) and JunkSoul (0x0A), whose items take slots 8 and 9.
custom3_hand_size:
    push    r14
    ldr     r3, =NAVI_BYTE_SIDE | 1
    bl      @@call_r3
    cmp     r0, 8
    ble     @@done
    ldrb    r1, [r5, 0xF]
    cmp     r1, 4
    beq     @@cut
    cmp     r1, 0x0A
    bne     @@done
@@cut:
    mov     r0, 8
@@done:
    pop     r15
@@call_r3:
    bx      r3

; The NaviCust menu init's bl NaviCustLoadToWorkBuf: first the Custom3 grant, then the original load.
custom3_menu_hook:
    push    r4-r7, r14
    ldr     r0, =CUSTOM3_GIVEN_FLAG
    ldr     r3, =TEST_EVENT_FLAG | 1
    bl      @@call_r3
    bne     @@load
    ldr     r3, =LIB_COUNT_STANDARD | 1
    bl      @@call_r3
    cmp     r0, LIB_STANDARD_FULL
    blt     @@load
    ldr     r3, =LIB_COUNT_MEGA | 1
    bl      @@call_r3
    cmp     r0, LIB_MEGA_FULL
    blt     @@load
    ldr     r0, =CUSTOM3_GIVEN_FLAG
    ldr     r3, =SET_EVENT_FLAG | 1
    bl      @@call_r3
    ldr     r0, =CUSTOM3_ID
    mov     r1, CUSTOM3_COLOUR
    mov     r2, 1
    ldr     r3, =INVENTORY_ADD_NAVICUST | 1
    bl      @@call_r3
@@load:
    ldr     r3, =NCP_LOAD_WORKBUF | 1
    bl      @@call_r3
    pop     r4-r7, r15
@@call_r3:
    bx      r3
    .pool
.if . > FS_CUSTOM3 + FS_CUSTOM3_SIZE
    .error "WP-D7 Custom3: overruns its free-space slot"
.endif
