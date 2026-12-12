@ Batch-8 (Gemini): verified code_00 / code_01 / code_02 engine & battle tables.

    .macro dma_reg_base addr
    .4byte \addr
    .endm

    .macro dma_ctrl_word val
    .4byte \val
    .endm

    .macro bcd_divisor val
    .4byte \val
    .endm

    .macro stride_word val
    .4byte \val
    .endm

    .macro panel_side_row c0, c1, c2, c3, c4, c5, c6, c7
    .byte \c0, \c1, \c2, \c3, \c4, \c5, \c6, \c7
    .endm

    .macro panel_flags_entry mask
    .4byte \mask
    .endm

    .macro form_sprite_entry id
    .2byte \id
    .endm

    .macro barrier_kind hp, aura_thresh, duration
    .2byte \hp, \aura_thresh, \duration
    .endm

    .macro chip_order_row a, b, c, d, e, f, g, h
    .2byte \a, \b, \c, \d, \e, \f, \g, \h
    .endm
