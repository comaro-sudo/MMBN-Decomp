/*
 * core_bgscroll_rom.c — ROM-traced BG scroll accumulators & display shadow regs
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s:
 *   0x08001CD8  Render_CommitRegisters (portable shadow-to-MMIO layout)
 *   0x08001D80  ClearBlendRegs
 *   0x08001ED0  NullCallback_BgScroll
 *   0x08001ED2  BgScroll_Bg1DiagLeftUp
 *   0x08001EEE  BgScroll_Bg3DiagLeftUp
 *   0x08001F0A  BgScroll_Bg3Up
 *   0x08001F1C  BgScroll_Bg1Up
 *   0x08001F2E  BgScroll_Bg1Down
 *   0x08001F40  BgScroll_Bg3Down
 *   0x08001F52  BgScroll_Bg1Right
 *   0x08001F64  BgScroll_Bg1Left
 *   0x08001F76  BgScroll_Bg3Left
 *   0x08001F88  BgScroll_Bg1AccelLeft
 */

#include <string.h>
#include "modern_api.h"

/* 0x08001D80: ClearBlendRegs */
void RomBlendRegsClear(struct RomBlendRegs *bld) {
    if (!bld) {
        return;
    }
    bld->bldcnt   = 0u;
    bld->bldalpha = 0u;
    bld->bldy     = 0u;
    bld->pad      = 0u;
}

void RomRenderRegsClear(struct RomRenderRegs *regs) {
    if (!regs) {
        return;
    }
    memset(regs, 0, sizeof(*regs));
}

void RomBgScrollReset(struct RomBgScrollState *st) {
    if (!st) {
        return;
    }
    st->acc0 = 0;
    st->acc1 = 0;
}

/* 0x08001ED0..0x08001F88: all 10 BG scroll callbacks */
void RomBgScrollStep(struct RomBgScrollState *st, struct RomRenderRegs *regs,
                     enum RomBgScrollMode mode) {
    if (!st || !regs) {
        return;
    }
    switch (mode) {
    case ROM_BGSCROLL_NONE: /* 0x08001ED0 */
        break;
    case ROM_BGSCROLL_BG1_DIAG_LEFT_UP: /* 0x08001ED2 */
        st->acc0 -= 8;
        st->acc1 -= 4;
        regs->bgOfs[1][0] = (u16)((u32)st->acc0 >> 4);
        regs->bgOfs[1][1] = (u16)((u32)st->acc1 >> 4);
        break;
    case ROM_BGSCROLL_BG3_DIAG_LEFT_UP: /* 0x08001EEE */
        st->acc0 -= 8;
        st->acc1 -= 4;
        regs->bgOfs[3][0] = (u16)((u32)st->acc0 >> 4);
        regs->bgOfs[3][1] = (u16)((u32)st->acc1 >> 4);
        break;
    case ROM_BGSCROLL_BG3_UP: /* 0x08001F0A */
        st->acc0 -= 4;
        regs->bgOfs[3][1] = (u16)((u32)st->acc0 >> 4);
        break;
    case ROM_BGSCROLL_BG1_UP: /* 0x08001F1C */
        st->acc0 -= 4;
        regs->bgOfs[1][1] = (u16)((u32)st->acc0 >> 4);
        break;
    case ROM_BGSCROLL_BG1_DOWN: /* 0x08001F2E */
        st->acc0 += 4;
        regs->bgOfs[1][1] = (u16)((u32)st->acc0 >> 4);
        break;
    case ROM_BGSCROLL_BG3_DOWN: /* 0x08001F40 */
        st->acc0 += 4;
        regs->bgOfs[3][1] = (u16)((u32)st->acc0 >> 4);
        break;
    case ROM_BGSCROLL_BG1_RIGHT: /* 0x08001F52 */
        st->acc0 += 8;
        regs->bgOfs[1][0] = (u16)((u32)st->acc0 >> 4);
        break;
    case ROM_BGSCROLL_BG1_LEFT: /* 0x08001F64 */
        st->acc0 -= 8;
        regs->bgOfs[1][0] = (u16)((u32)st->acc0 >> 4);
        break;
    case ROM_BGSCROLL_BG3_LEFT: /* 0x08001F76 */
        st->acc0 -= 8;
        regs->bgOfs[3][0] = (u16)((u32)st->acc0 >> 4);
        break;
    case ROM_BGSCROLL_BG1_ACCEL_LEFT: /* 0x08001F88 */
        st->acc0 -= 0x1000;
        if (st->acc0 < -0x40000) {
            st->acc0 = -0x40000;
        }
        regs->bgOfs[1][0] = (u16)(regs->bgOfs[1][0] + (s16)(st->acc0 >> 16));
        break;
    default:
        break;
    }
}
