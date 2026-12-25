; ============================================================
; WP-D5: the Wildcard Order, shop 17 at Higsby's (startShop 17 = FB 05 11).
; Plan: plan/wildcard-chips.md section 3.2; RE: docs/re/wildcard-chips.md.
;
; - A kind-2 shop like the chip order (shop 16): the list shows a chip once its Library flag
;   is set (same rules as shop 16), Zenny prices. Stock: one * entry per real chip, built
;   from the player's ROM by build.py (WILD_SHOP_STOCK), in ROM with quantity 0xFF, so
;   ShopTakeStock never writes it.
; - Limits (owner D6): each chip can be bought 3 times (standard and secret), 2 (Mega,
;   Library 200-279) or 1 (Giga, 280-299). Bought counts: 2 bits per chip id in the free
;   gap of the shop-stock save slot (+0x58, bytes +0xD3C-+0xD8A; zero in both ROMs and in all
;   15 community saves; nothing writes there: docs/re/wildcard-chips.md section 4). Old saves
;   read 0. When the shop opens, the list keeps only chips with their Library flag (D4; the
;   builder also lists "seen" chips) and each quantity is set to limit - bought; the
;   kind-2 buy state then decrements that copy itself, and a bought-out entry stays at 0.
;
; Hooks (all RS == BM - 8 in code_03):
;   1. BN4_SHOP_RECORDS moved to free space with an 18th record (both literals repointed).
;   2. ShopBuildChipOrderList: shop 17's stock pointer is the ROM table.
;   3. ShopTakeStock kind-2 path: the same pointer, and +1 on that chip's bought count.
;   4. ShopStateOpen: after the lists are built, shop 17's quantities become limit - bought.
;   Veneers for 2-4 sit in the dead ShopAddStockList (132 bytes, no reference in the ROM).
; ============================================================

WILD_SHOP         equ 17
WILD_COUNTERS     equ 0xD3C          ; offset in save slot +0x58: 2 bits per chip id
WILD_MAX_ID       equ 0x140          ; counters cover ids 0..0x13F (real chips end at 0x138)
WILD_LIST_SHOWN   equ 0x0201B400     ; ShopBuildChipOrderList's second list: the one drawn
WILD_LIST_SLOTS   equ 320            ; the record's slot count, as shop 16 (the lists are zeroed to it)
WILD_LIBRARY_FLAG equ 0x16C0         ; Library: chip obtained (docs/re/save-and-flags.md)

WILD_RECORDS      equ FS_WILD_SHOP
WILD_REC17        equ FS_WILD_SHOP + 0x10 * WILD_SHOP
WILD_STOCK        equ FS_WILD_SHOP + 0x120
WILD_CODE         equ FS_WILD_SHOP + 0x9E0

.macro wild_guard32, addr, value, what
    .if readu32(ROM_IN, addr - 0x08000000) != value
        .error "WP-D5 shop: " + what + " at " + tohex(addr) + " not as expected"
    .endif
.endmacro

wild_guard32 SHOP_REC_LIT_INIT,  SHOP_RECORDS, "ShopInit literal"
wild_guard32 SHOP_REC_LIT_STOCK, SHOP_RECORDS, "stock literal"
wild_guard32 SHOP_OPEN_CALL,     0xFF66F001,   "bl ShopBuildChipOrderList"
wild_guard32 SHOP_BUILD_SITE,    0x465368BF,   "build stock pointer"
wild_guard32 SHOP_BUILD_SITE + 4, 0x18FF6D9B,  "build stock pointer (2)"
wild_guard32 SHOP_TAKE2_SITE,    0x465668BF,   "take stock pointer"
wild_guard32 SHOP_TAKE2_SITE + 4, 0x19BF6DB6,  "take stock pointer (2)"
wild_guard32 SHOP_DEAD,          0x1C0EB5F0,   "ShopAddStockList"
wild_guard32 SHOP_BUILD_FUNC,    0x4644B5F0,   "ShopBuildChipOrderList"
.if readu32(ROM_IN, SHOP_RECORDS - 0x08000000 + 0x10 * 16) != 2
    .error "WP-D5 shop: shop 16 is not a kind-2 shop"
.endif

; ---- 1. Shop records: the 17 originals, then shop 17 ----
.org WILD_RECORDS
    .incbin ROM_IN, SHOP_RECORDS - 0x08000000, 0x10 * 17
    .word 2                                                   ; kind 2: chip list, Zenny
    .word readu32(ROM_IN, SHOP_RECORDS - 0x08000000 + 0x10 * 16 + 4)  ; shop 16's dialogue archive
    .word 0                                                   ; stock offset: unused (hooks 2-3)
    .word WILD_LIST_SLOTS
.org SHOP_REC_LIT_INIT
    .word WILD_RECORDS
.org SHOP_REC_LIT_STOCK
    .word WILD_RECORDS

; ---- Stock (build.py: 278 entries + an empty one) ----
.org WILD_STOCK
    .incbin WILD_SHOP_STOCK
.if . > WILD_CODE
    .error "WP-D5 shop: stock overruns the code"
.endif

; ---- 2-4. Hook sites and veneers ----
.org SHOP_BUILD_SITE
    bl      wild_veneer_build
    nop
    nop
.org SHOP_TAKE2_SITE
    bl      wild_veneer_take
    nop
    nop
.org SHOP_OPEN_CALL
    bl      wild_veneer_open

.org SHOP_DEAD
.if (. & 3) != 0
    .error "WP-D5 shop: veneers must start word-aligned"
.endif
wild_veneer_build:                  ; r3 is free here (the original loads [sl+0x58] into it)
    ldr     r3, [r15, 0]
    bx      r3
    .word   wild_build_ptr | 1
wild_veneer_take:                   ; r6 is free here (the original sets it to 0 next)
    ldr     r6, [r15, 0]
    bx      r6
    .word   wild_take_ptr | 1
wild_veneer_open:                   ; r3 is not an argument of ShopBuildChipOrderList
    ldr     r3, [r15, 0]
    bx      r3
    .word   wild_open | 1
.if . > SHOP_DEAD + 0x84
    .error "WP-D5 shop: veneers overrun ShopAddStockList"
.endif

.org WILD_CODE
; Hook 2. in r7 = shop record; out r7 = stock pointer. r3 scratch (as the original).
wild_build_ptr:
    ldr     r3, =WILD_REC17
    cmp     r7, r3
    beq     @@wild
    ldr     r7, [r7, 8]
    mov     r3, r10
    ldr     r3, [r3, 0x58]
    add     r7, r7, r3
    bx      lr
@@wild:
    ldr     r7, =WILD_STOCK
    bx      lr

; Hook 3. in r7 = shop record, r2 = chip id; out r7 = stock pointer. r6 scratch.
wild_take_ptr:
    ldr     r6, =WILD_REC17
    cmp     r7, r6
    beq     @@wild
    ldr     r7, [r7, 8]
    mov     r6, r10
    ldr     r6, [r6, 0x58]
    add     r7, r7, r6
    bx      lr
@@wild:
    push    {r0-r3, lr}
    mov     r0, r2
    bl      wild_counter            ; r1 = byte, r2 = shift, r3 = bought
    cmp     r3, 3
    bge     @@done                  ; saturated
    ldrb    r0, [r1]
    mov     r3, 1
    lsl     r3, r2
    add     r0, r0, r3
    strb    r0, [r1]
@@done:
    pop     {r0-r3}
    ldr     r7, =WILD_STOCK
    pop     {r6}
    bx      r6

; Hook 4. Replaces ShopStateOpen's bl ShopBuildChipOrderList (r0 = shop, r1/r2 = lists, r5 = shop state).
wild_open:
    push    {r4-r7, lr}
    ldr     r3, =SHOP_BUILD_FUNC | 1
    bl      @@call_r3
    ldrb    r0, [r5, 4]
    cmp     r0, WILD_SHOP
    bne     @@done
    ldr     r4, =WILD_LIST_SHOWN    ; r4 reads, r7 writes: the list is compacted in place
    mov     r7, r4
    ldr     r6, =WILD_LIST_SLOTS
@@entry:
    ldrb    r0, [r4]
    cmp     r0, 0
    beq     @@next                  ; empty slot
    ldrh    r5, [r4, 2]             ; chip id (r5, the shop state, is restored on return)
    ldr     r0, =WILD_LIBRARY_FLAG  ; owner D4: only chips with Library flag 0x16C0 + id.
    add     r0, r0, r5              ; The kind-2 builder also lists "seen" chips (0x18C0/0x1AC0)
    mov     r1, r10                 ; that the order flow can then sell: drop them here.
    ldr     r1, [r1, 0x48]          ; event flags
    lsr     r2, r0, 3
    ldrb    r1, [r1, r2]
    mov     r2, 7
    and     r0, r2
    mov     r2, 0x80
    lsr     r2, r0
    tst     r1, r2
    beq     @@next
    mov     r0, r5
    bl      wild_counter            ; r3 = bought
    ldr     r1, =CHIP_TABLE + 0x1C
    mov     r0, 0x2C
    mul     r0, r5
    ldrh    r0, [r1, r0]            ; Library number
    mov     r2, 3                   ; standard and secret: 3
    cmp     r0, 200
    blt     @@limit
    mov     r2, 2                   ; Mega: 2
    mov     r1, 140
    lsl     r1, r1, 1               ; 280
    cmp     r0, r1
    blt     @@limit
    mov     r2, 1                   ; Giga: 1
@@limit:
    sub     r2, r2, r3              ; limit - bought
    bge     @@store
    mov     r2, 0
@@store:
    ldr     r0, [r4]                ; copy the entry to the write position, with its quantity
    ldr     r1, [r4, 4]
    str     r0, [r7]
    str     r1, [r7, 4]
    strb    r2, [r7, 1]
    add     r7, 8
@@next:
    add     r4, 8
    sub     r6, 1
    bne     @@entry
    mov     r1, 0                   ; clear the rest of the list
@@clear:
    cmp     r7, r4                  ; r4 = the list's end now
    bge     @@done
    str     r1, [r7]
    str     r1, [r7, 4]
    add     r7, 8
    b       @@clear
@@done:
    pop     {r4-r7}
    pop     {r0}
    bx      r0
@@call_r3:
    bx      r3

; in r0 = chip id; out r1 = counter byte, r2 = bit shift, r3 = bought (0-3). Clobbers r0.
; Ids from WILD_MAX_ID up read as bought out (3) and point at a harmless byte.
wild_counter:
    mov     r1, r10
    ldr     r1, [r1, 0x58]
    ldr     r2, =WILD_COUNTERS
    add     r1, r1, r2
    ldr     r2, =WILD_MAX_ID
    cmp     r0, r2
    blt     @@ok
    mov     r2, 0
    mov     r3, 3
    bx      lr
@@ok:
    lsr     r2, r0, 2
    add     r1, r1, r2
    mov     r2, 3
    and     r2, r0
    lsl     r2, r2, 1
    ldrb    r3, [r1]
    lsr     r3, r2
    mov     r0, 3
    and     r3, r0
    bx      lr

.pool
.if . > FS_WILD_SHOP + FS_WILD_SHOP_SIZE
    .error "WP-D5 shop: code overruns FS_WILD_SHOP"
.endif
