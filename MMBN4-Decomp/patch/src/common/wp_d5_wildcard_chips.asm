; ============================================================
; WP-D5: a * (wildcard) code for every chip, Program Advances with * chips,
; and no * from the Free Tournament. Plan: plan/wildcard-chips.md; RE: docs/re/wildcard-chips.md.
; This file is parts 1-3; the Wildcard Order shop (shop 17) comes in a later file.
;
; 1. Chip records: a chip can only own the codes in its record's 4 code bytes (+0..+3;
;    pack slot lookup sub_080192BC falls back to slot 0 for any other code). 191 real
;    chips (Library number 1-299, at least one code) have no * but a free 0xFF slot: write
;    0x1A there. (Record 0x184 is a dummy, no codes and Library number 148 twice: left alone.)
;    The codes stay contiguous, * after the letters. The 87 other chips already have *.
;    The list below is positions only (chip id, slot), checked against the ROM.
; 2. BN4_PA_CHECK_ROW (0x0801F46A, RS == BM): one chip, codes in a row. The original
;    lets one * stand in once. Rewritten in place: any number of *, the other codes
;    one run (code - i equal and >= 0). Accepts every hand the original accepts
;    (model over all 27^3 hands, plan section 3.5), plus the 2- and 3-* hands.
; 3. Free Tournament prize codes (owner D7, 2026-12-25): the two picks retry a random
;    slot while it is 0xFF. Retry while it is above Z (0x19) instead, so a prize never
;    comes as *: the new * slots would otherwise give * in 25% of prizes.
;    Also applies to the 10 secret chips that had * before.
; ============================================================

CHIP_CODE_WILD  equ 0x1A

.macro wild_code, id, slot
    .if readbyte(ROM_IN, CHIP_TABLE - 0x08000000 + 0x2C * id + slot) != 0xFF
        .error "WP-D5: chip " + tohex(id) + " slot " + tohex(slot) + " is not free"
    .endif
    .if slot > 0
        .if readbyte(ROM_IN, CHIP_TABLE - 0x08000000 + 0x2C * id + slot - 1) == 0xFF
            .error "WP-D5: chip " + tohex(id) + " has a gap before slot " + tohex(slot)
        .endif
    .endif
    .org CHIP_TABLE + 0x2C * id + slot
    .byte CHIP_CODE_WILD
.endmacro

; ---- 1. * in 191 chip records ----
wild_code 0x002, 3
wild_code 0x003, 3
wild_code 0x008, 3
wild_code 0x00A, 3
wild_code 0x00B, 3
wild_code 0x00D, 3
wild_code 0x00E, 3
wild_code 0x010, 3
wild_code 0x011, 3
wild_code 0x014, 3
wild_code 0x015, 3
wild_code 0x017, 3
wild_code 0x018, 3
wild_code 0x019, 3
wild_code 0x01A, 3
wild_code 0x01C, 3
wild_code 0x01F, 3
wild_code 0x021, 3
wild_code 0x022, 3
wild_code 0x024, 3
wild_code 0x025, 3
wild_code 0x027, 3
wild_code 0x028, 3
wild_code 0x02D, 3
wild_code 0x02E, 3
wild_code 0x030, 3
wild_code 0x031, 3
wild_code 0x032, 3
wild_code 0x033, 3
wild_code 0x034, 3
wild_code 0x036, 3
wild_code 0x037, 3
wild_code 0x038, 3
wild_code 0x03A, 3
wild_code 0x03B, 3
wild_code 0x03E, 3
wild_code 0x040, 3
wild_code 0x041, 3
wild_code 0x042, 3
wild_code 0x043, 3
wild_code 0x044, 3
wild_code 0x046, 3
wild_code 0x047, 3
wild_code 0x04C, 3
wild_code 0x04D, 3
wild_code 0x04F, 3
wild_code 0x050, 3
wild_code 0x055, 3
wild_code 0x056, 3
wild_code 0x057, 3
wild_code 0x05E, 3
wild_code 0x05F, 3
wild_code 0x060, 3
wild_code 0x061, 3
wild_code 0x062, 3
wild_code 0x067, 3
wild_code 0x068, 3
wild_code 0x069, 3
wild_code 0x06A, 3
wild_code 0x070, 3
wild_code 0x071, 3
wild_code 0x072, 3
wild_code 0x076, 3
wild_code 0x077, 3
wild_code 0x07B, 3
wild_code 0x07C, 3
wild_code 0x07D, 3
wild_code 0x07E, 3
wild_code 0x082, 3
wild_code 0x083, 3
wild_code 0x084, 3
wild_code 0x088, 3
wild_code 0x089, 3
wild_code 0x08C, 1
wild_code 0x08D, 1
wild_code 0x08E, 1
wild_code 0x08F, 1
wild_code 0x090, 3
wild_code 0x091, 3
wild_code 0x097, 3
wild_code 0x098, 3
wild_code 0x099, 3
wild_code 0x09A, 3
wild_code 0x09B, 3
wild_code 0x09C, 3
wild_code 0x09E, 3
wild_code 0x09F, 3
wild_code 0x0A1, 3
wild_code 0x0A2, 3
wild_code 0x0A4, 3
wild_code 0x0A5, 3
wild_code 0x0A7, 3
wild_code 0x0A8, 3
wild_code 0x0A9, 3
wild_code 0x0AA, 3
wild_code 0x0AB, 3
wild_code 0x0AC, 3
wild_code 0x0AD, 3
wild_code 0x0AE, 3
wild_code 0x0B5, 3
wild_code 0x0B6, 3
wild_code 0x0B7, 3
wild_code 0x0B8, 3
wild_code 0x0B9, 3
wild_code 0x0BA, 3
wild_code 0x0C9, 1
wild_code 0x0CA, 1
wild_code 0x0CB, 1
wild_code 0x0CC, 1
wild_code 0x0D0, 1
wild_code 0x0D2, 1
wild_code 0x0D4, 1
wild_code 0x0D5, 1
wild_code 0x0D6, 1
wild_code 0x0D7, 1
wild_code 0x0D9, 1
wild_code 0x0DA, 1
wild_code 0x0DB, 1
wild_code 0x0DC, 1
wild_code 0x0DD, 1
wild_code 0x0DE, 1
wild_code 0x0DF, 1
wild_code 0x0E0, 1
wild_code 0x0E1, 1
wild_code 0x0E2, 1
wild_code 0x0E3, 1
wild_code 0x0E4, 1
wild_code 0x0E5, 1
wild_code 0x0E6, 1
wild_code 0x0E7, 1
wild_code 0x0E8, 1
wild_code 0x0E9, 1
wild_code 0x0EA, 1
wild_code 0x0EB, 1
wild_code 0x0EC, 1
wild_code 0x0ED, 1
wild_code 0x0EE, 1
wild_code 0x0EF, 1
wild_code 0x0F0, 1
wild_code 0x0F1, 1
wild_code 0x0F2, 1
wild_code 0x0F3, 1
wild_code 0x0F4, 1
wild_code 0x0F5, 1
wild_code 0x0F6, 1
wild_code 0x0F7, 1
wild_code 0x0F8, 1
wild_code 0x0F9, 1
wild_code 0x0FA, 1
wild_code 0x0FB, 1
wild_code 0x0FC, 1
wild_code 0x0FD, 1
wild_code 0x0FE, 1
wild_code 0x0FF, 1
wild_code 0x100, 1
wild_code 0x101, 1
wild_code 0x102, 1
wild_code 0x103, 1
wild_code 0x104, 1
wild_code 0x105, 1
wild_code 0x106, 1
wild_code 0x107, 1
wild_code 0x108, 1
wild_code 0x109, 1
wild_code 0x10A, 1
wild_code 0x10B, 1
wild_code 0x10C, 1
wild_code 0x10D, 1
wild_code 0x10E, 1
wild_code 0x10F, 1
wild_code 0x110, 1
wild_code 0x111, 1
wild_code 0x112, 1
wild_code 0x113, 1
wild_code 0x114, 1
wild_code 0x115, 1
wild_code 0x116, 1
wild_code 0x117, 1
wild_code 0x118, 1
wild_code 0x12D, 1
wild_code 0x12E, 1
wild_code 0x12F, 1
wild_code 0x130, 1
wild_code 0x131, 1
wild_code 0x132, 1
wild_code 0x133, 1
wild_code 0x134, 1
wild_code 0x135, 1
wild_code 0x136, 1
wild_code 0x137, 1
wild_code 0x138, 1

; ---- 2. PA row check with any number of * (0x0801F46A-0x0801F4B1, 72 bytes) ----
PA_CHECK_ROW      equ 0x0801F46A
PA_CHECK_LISTED   equ 0x0801F4B2
.if readu32(ROM_IN, PA_CHECK_ROW - 0x08000000) != 0x2200B5C0
    .error "WP-D5: BN4_PA_CHECK_ROW does not start as expected"
.endif
; in:  r3 = recipe {u8 n, u8 kind, u16 pa, u16 chip}, r4 = hand ids (u16), r4+0x30 = hand codes
; out: r0 = 1 if the n chips from r4 form the recipe, else 0. r3-r7 kept (the caller reads r3, r5).
.org PA_CHECK_ROW
pa_row_wild:
    push    {r5-r7, lr}
    ldrb    r5, [r3]            ; n
    lsl     r5, r5, 1           ; 2n
    mov     r2, 0               ; 2i
    mov     r7, 0
    mvn     r7, r7              ; base = -1: not set
@@loop:
    ldrh    r1, [r4, r2]        ; hand chip i
    ldrh    r0, [r3, 4]         ; the recipe's chip
    cmp     r0, r1
    bne     @@fail
    mov     r0, r2
    add     r0, 0x30
    ldrh    r1, [r4, r0]        ; hand code i
    cmp     r1, CHIP_CODE_WILD
    beq     @@next              ; * fits anywhere
    lsr     r0, r2, 1           ; i
    sub     r1, r1, r0          ; b = code - i
    bmi     @@fail
    cmp     r7, 0
    blt     @@set               ; first lettered chip sets the base
    cmp     r1, r7
    bne     @@fail
@@set:
    mov     r7, r1
@@next:
    add     r2, 2
    cmp     r2, r5
    bne     @@loop
    mov     r0, 1
    pop     {r5-r7, pc}
@@fail:
    mov     r0, 0
    pop     {r5-r7, pc}
.if . > PA_CHECK_LISTED
    .error "WP-D5: PA row check overruns BN4_PA_CHECK_LISTED"
.endif
.area PA_CHECK_LISTED - .
    .fill PA_CHECK_LISTED - ., 0x00     ; dead bytes of the old routine
.endarea

; ---- 3. Free Tournament prizes never come as * ----
.macro ft_no_wild, addr
    .if readu32(ROM_IN, addr - 0x08000000) != 0xD0F528FF
        .error "WP-D5: Free Tournament code pick at " + tohex(addr) + " not as expected"
    .endif
    .org addr
    .hword 0x2819                   ; cmp r0, #0x19 (Z)
    .hword 0xD8F5                   ; bhi retry (same target as the old beq)
.endmacro
ft_no_wild FREE_TOURN_CODE_PICK_1
ft_no_wild FREE_TOURN_CODE_PICK_2
