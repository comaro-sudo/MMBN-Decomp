/*
 * NaviCust run-screen / tutorial state handlers (table 0x080478C8; RS 0x0804795C..0x08048033,
 * BM 0x08047964..0x0804803B). 37 table entries -> 24 C functions (identical / parameterized
 * rows share one body). EWRAM-only, ROM-traced C with callback forms for all composites.
 */
#include "core_ewram_rom.h"

/* RS 0x0804795C / BM 0x08047964: leaf. Counter [r5+0xE] += 1; at 0x14, [r5] += 4. */
void RomGbaNcRunStateDelay20(u8 *ewram, u32 r5) {
    u32 cnt;
    if (!ewram || !ew_ok(r5, 0x10u, 2u)) {
        return;
    }
    cnt = ew_r16(ewram, r5 + 0xEu) + 1u;
    ew_w16(ewram, r5 + 0xEu, cnt);
    if ((s32)cnt < 0x14) {
        return;
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/* RS 0x08047970 / BM 0x08047978: 080480B4(), 08048034(0), [r5] += 4. */
void RomGbaNcRunStateResetCb(u8 *ewram, u32 r5,
                             const struct RomGbaNcRunStateResetCalls *calls, void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u)) {
        return;
    }
    if (calls->resetCursor) {
        calls->resetCursor(ctx);
    }
    if (calls->showMsg) {
        calls->showMsg(ctx, 0u);
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

static void nc_run_text_wait_bit8_reset(u8 *ewram, u32 r5,
                                        u32 curX, u32 curY, u32 curDir, u32 msgId,
                                        const struct RomGbaNcRunStateTextCalls *calls,
                                        void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u)) {
        return;
    }
    if (!calls->testEventFlagHL || calls->testEventFlagHL(ctx, 0u, 0x26u) == 0u) {
        return;
    }
    if (calls->drawCursor) {
        calls->drawCursor(ctx, curX, curY, curDir);
    }
    if (calls->stepReveal) {
        (void)calls->stepReveal(ctx);
    }
    if (!calls->testTextFlag || calls->testTextFlag(ctx, 8u) == 0u) {
        return;
    }
    if (calls->resetCursor) {
        calls->resetCursor(ctx);
    }
    if (calls->showMsg) {
        calls->showMsg(ctx, msgId);
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/* RS 0x08047984 / BM 0x0804798C */
void RomGbaNcRunStateText0Cb(u8 *ewram, u32 r5,
                             const struct RomGbaNcRunStateTextCalls *calls, void *ctx) {
    nc_run_text_wait_bit8_reset(ewram, r5, 0x48u, 0x40u, 0u, 1u, calls, ctx);
}

/* RS 0x080479B8 / BM 0x080479C0 */
void RomGbaNcRunStateText1Cb(u8 *ewram, u32 r5,
                             const struct RomGbaNcRunStateTextCalls *calls, void *ctx) {
    nc_run_text_wait_bit8_reset(ewram, r5, 0x7Au, 0x30u, 1u, 2u, calls, ctx);
}

static void nc_run_text_wait_bit80(u8 *ewram, u32 r5,
                                   u32 curX, u32 curY, u32 curDir, u32 msgId, u8 doReset,
                                   const struct RomGbaNcRunStateTextCalls *calls, void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u)) {
        return;
    }
    if (!calls->testEventFlagHL || calls->testEventFlagHL(ctx, 0u, 0x26u) == 0u) {
        return;
    }
    if (calls->drawCursor) {
        calls->drawCursor(ctx, curX, curY, curDir);
    }
    if (!calls->stepReveal || calls->stepReveal(ctx) == 0u) {
        return;
    }
    if (!calls->testTextFlag || calls->testTextFlag(ctx, 0x80u) != 0u) {
        return;
    }
    if (doReset && calls->resetCursor) {
        calls->resetCursor(ctx);
    }
    if (calls->showMsg) {
        calls->showMsg(ctx, msgId);
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/* RS 0x080479EC / BM 0x080479F4 */
void RomGbaNcRunStateText2Cb(u8 *ewram, u32 r5,
                             const struct RomGbaNcRunStateTextCalls *calls, void *ctx) {
    nc_run_text_wait_bit80(ewram, r5, 0x48u, 0x61u, 0u, 3u, 0u, calls, ctx);
}

/* RS 0x08047A20 / BM 0x08047A28 */
void RomGbaNcRunStateWaitTextClearCb(u8 *ewram, u32 r5,
                                     const struct RomGbaNcRunStateTextBitCalls *calls,
                                     void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 5u, 1u)) {
        return;
    }
    if (!calls->testTextFlag || calls->testTextFlag(ctx, 0x80u) != 0u) {
        return;
    }
    ew_w8(ewram, r5 + 4u, 0u);
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/* RS 0x08047A38 / BM 0x08047A40 */
void RomGbaNcRunStateMenuACb(u8 *ewram, u32 r5, u32 r7,
                             const struct RomGbaNcRunStateMenuACalls *calls, void *ctx) {
    u32 sel;
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u) || !ew_ok(r7, 0x32u, 2u)) {
        return;
    }
    if (calls->setInputMask) {
        calls->setInputMask(ctx, 0x3F8u);
    }
    if (!calls->checkInput || calls->checkInput(ctx, 0u, 0xAu) == 0u) {
        return;
    }
    if (ew_r8(ewram, r7 + 1u) != 4u) {
        return;
    }
    sel = ew_r16(ewram, r7 + 0x30u);
    if (sel == 1u || sel == 2u) {
        if (calls->showMsg) {
            calls->showMsg(ctx, 0xAu);
        }
        ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
    } else if (sel == 3u) {
        if (calls->showMsg) {
            calls->showMsg(ctx, 0xBu);
        }
        ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
    } else {
        if (calls->setInputMask) {
            calls->setInputMask(ctx, 1u);
        }
        ew_w8(ewram, r5, (ew_r8(ewram, r5) + 8u) & 0xFFu);
    }
}

/*
 * Shared body for 7 identical ROM functions:
 * RS 0x08047A90 / BM 0x08047A98, RS 0x08047AF8 / BM 0x08047B00,
 * RS 0x08047BC0 / BM 0x08047BC8, RS 0x08047C84 / BM 0x08047C8C,
 * RS 0x08047D38 / BM 0x08047D40, RS 0x08047ED4 / BM 0x08047EDC,
 * RS 0x08047F6C / BM 0x08047F74.
 */
void RomGbaNcRunStateBackIfTextDoneCb(u8 *ewram, u32 r5,
                                      const struct RomGbaNcRunStateTextBitCalls *calls,
                                      void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u)) {
        return;
    }
    if (!calls->testTextFlag || calls->testTextFlag(ctx, 0x80u) != 0u) {
        return;
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) - 4u) & 0xFFu);
}

/* RS 0x08047AA4 / BM 0x08047AAC */
void RomGbaNcRunStateCheckCommandLineCb(u8 *ewram, u32 r5, u32 r7,
                                        const struct RomGbaNcRunStateCheckCmdLineCalls *calls,
                                        void *ctx) {
    u32 col, row;
    if (!ewram || !calls || !ew_ok(r5, 0x10u, 2u) || !ew_ok(r7, 0x34u, 2u)) {
        return;
    }
    if (calls->setInputMask) {
        calls->setInputMask(ctx, 0x3F8u);
    }
    if (!calls->checkInput || calls->checkInput(ctx, 0u, 0xAu) == 0u) {
        return;
    }
    col = ew_r16(ewram, r7 + 0x32u);
    row = ew_r16(ewram, r7 + 0x24u);
    if (!calls->checkCommandLine || calls->checkCommandLine(ctx, 0x34u, col, row) == 0u) {
        if (calls->showMsg) {
            calls->showMsg(ctx, 0xCu);
        }
        ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
    } else {
        ew_w8(ewram, r5 + 5u, ew_r16(ewram, r7 + 0x32u) & 0xFFu);
        ew_w8(ewram, r5 + 6u, ew_r16(ewram, r7 + 0x24u) & 0xFFu);
        if (calls->setInputMask) {
            calls->setInputMask(ctx, 1u);
        }
        ew_w16(ewram, r5 + 0xEu, 0u);
        ew_w8(ewram, r5, (ew_r8(ewram, r5) + 8u) & 0xFFu);
    }
}

/*
 * Shared body for 3 parameterized ROM functions:
 * RS 0x08047B0C / BM 0x08047B14 (msgId = 0x0F),
 * RS 0x08047C98 / BM 0x08047CA0 (msgId = 0x19),
 * RS 0x08047EE8 / BM 0x08047EF0 (msgId = 0x23).
 */
void RomGbaNcRunStateDelay20MsgCb(u8 *ewram, u32 r5, u32 msgId,
                                  const struct RomGbaNcRunStateMsgCalls *calls, void *ctx) {
    u32 cnt;
    if (!ewram || !calls || !ew_ok(r5, 0x10u, 2u)) {
        return;
    }
    cnt = ew_r16(ewram, r5 + 0xEu) + 1u;
    ew_w16(ewram, r5 + 0xEu, cnt);
    if ((s32)cnt < 0x14) {
        return;
    }
    if (calls->showMsg) {
        calls->showMsg(ctx, msgId);
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/*
 * Shared body for 6 identical ROM functions:
 * RS 0x08047B28 / BM 0x08047B30, RS 0x08047C08 / BM 0x08047C10,
 * RS 0x08047CB4 / BM 0x08047CBC, RS 0x08047DC8 / BM 0x08047DD0,
 * RS 0x08047F04 / BM 0x08047F0C, RS 0x08047FF4 / BM 0x08047FFC.
 */
void RomGbaNcRunStateNextIfTextDoneCb(u8 *ewram, u32 r5,
                                      const struct RomGbaNcRunStateTextBitCalls *calls,
                                      void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u)) {
        return;
    }
    if (!calls->testTextFlag || calls->testTextFlag(ctx, 0x80u) != 0u) {
        return;
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/* RS 0x08047B3C / BM 0x08047B44 */
void RomGbaNcRunStateMenuBCb(u8 *ewram, u32 r5, u32 r7,
                             const struct RomGbaNcRunStateMenuBCalls *calls, void *ctx) {
    u32 mode;
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u) || !ew_ok(r7, 0x34u, 2u)) {
        return;
    }
    if (calls->setInputMask) {
        calls->setInputMask(ctx, 0x3F8u);
    }
    if (!calls->checkInput || calls->checkInput(ctx, 0u, 0xAu) == 0u) {
        return;
    }
    mode = ew_r8(ewram, r7 + 1u);
    if (mode == 4u) {
        u32 sel = ew_r16(ewram, r7 + 0x30u);
        if (sel == 1u) {
            if (calls->showMsg) {
                calls->showMsg(ctx, 0x10u);
            }
            ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
        } else if (sel == 2u) {
            if (calls->showMsg) {
                calls->showMsg(ctx, 0x11u);
            }
            ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
        } else {
            if (calls->setInputMask) {
                calls->setInputMask(ctx, 1u);
            }
            if (calls->showMsg) {
                calls->showMsg(ctx, 0x14u);
            }
            if (calls->resetCursor) {
                calls->resetCursor(ctx);
            }
            ew_w8(ewram, r5, (ew_r8(ewram, r5) + 8u) & 0xFFu);
        }
    } else if (mode == 0xCu) {
        u32 col = ew_r16(ewram, r7 + 0x32u);
        u32 row = ew_r16(ewram, r7 + 0x24u);
        if (calls->checkGridCell && calls->checkGridCell(ctx, col, row) != 0u) {
            if (calls->showMsg) {
                calls->showMsg(ctx, 0x12u);
            }
            ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
            if (calls->setInputMask) {
                calls->setInputMask(ctx, 0u);
            }
        }
    }
}

/* RS 0x08047BD4 / BM 0x08047BDC */
void RomGbaNcRunStateText15Cb(u8 *ewram, u32 r5,
                              const struct RomGbaNcRunStateTextCalls *calls, void *ctx) {
    nc_run_text_wait_bit80(ewram, r5, 0x58u, 0x4Eu, 0u, 0x15u, 0u, calls, ctx);
}

/* RS 0x08047C1C / BM 0x08047C24 */
void RomGbaNcRunStatePlaceCheckACb(u8 *ewram, u32 r5, u32 r7,
                                   const struct RomGbaNcRunStatePlaceCheckACalls *calls,
                                   void *ctx) {
    u32 rot, col, row;
    if (!ewram || !calls || !ew_ok(r5, 0x10u, 2u) || !ew_ok(r7, 0x40u, 4u)) {
        return;
    }
    if (calls->setInputMask) {
        calls->setInputMask(ctx, 0x3F8u);
    }
    if (!calls->checkInput || calls->checkInput(ctx, 0u, 0xAu) == 0u) {
        return;
    }
    rot = ew_r32(ewram, r7 + 0x3Cu);
    col = ew_r16(ewram, r7 + 0x32u);
    row = ew_r16(ewram, r7 + 0x24u);
    if (calls->checkCollision && calls->checkCollision(ctx, 0x88u, rot, col, row) != 0u) {
        if (calls->showMsg) {
            calls->showMsg(ctx, 0x17u);
        }
        ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
        return;
    }
    col = ew_r16(ewram, r7 + 0x32u);
    row = ew_r16(ewram, r7 + 0x24u);
    if (calls->checkCommandLine && calls->checkCommandLine(ctx, 0x88u, col, row) != 0u) {
        if (calls->showMsg) {
            calls->showMsg(ctx, 0x16u);
        }
        ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
        return;
    }
    if (calls->setInputMask) {
        calls->setInputMask(ctx, 1u);
    }
    ew_w16(ewram, r5 + 0xEu, 0u);
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 8u) & 0xFFu);
}

/* RS 0x08047CC8 / BM 0x08047CD0 */
void RomGbaNcRunStateMenuCCb(u8 *ewram, u32 r5, u32 r7,
                             const struct RomGbaNcRunStateMenuBCalls *calls, void *ctx) {
    u32 mode;
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u) || !ew_ok(r7, 0x34u, 2u)) {
        return;
    }
    if (calls->setInputMask) {
        calls->setInputMask(ctx, 0x3F8u);
    }
    if (!calls->checkInput || calls->checkInput(ctx, 0u, 0xAu) == 0u) {
        return;
    }
    mode = ew_r8(ewram, r7 + 1u);
    if (mode == 4u) {
        if (ew_r16(ewram, r7 + 0x30u) == 1u) {
            if (calls->showMsg) {
                calls->showMsg(ctx, 0x1Au);
            }
            ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
        } else {
            if (calls->setInputMask) {
                calls->setInputMask(ctx, 1u);
            }
            if (calls->showMsg) {
                calls->showMsg(ctx, 0x1Cu);
            }
            if (calls->resetCursor) {
                calls->resetCursor(ctx);
            }
            ew_w8(ewram, r5, (ew_r8(ewram, r5) + 8u) & 0xFFu);
        }
    } else if (mode == 0xCu) {
        u32 col = ew_r16(ewram, r7 + 0x32u);
        u32 row = ew_r16(ewram, r7 + 0x24u);
        if (calls->checkGridCell && calls->checkGridCell(ctx, col, row) != 0u) {
            if (calls->showMsg) {
                calls->showMsg(ctx, 0x1Bu);
            }
            ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
            if (calls->setInputMask) {
                calls->setInputMask(ctx, 0u);
            }
        }
    }
}

/* RS 0x08047D4C / BM 0x08047D54 */
void RomGbaNcRunStateTextAtCellCb(u8 *ewram, u32 r5,
                                  const struct RomGbaNcRunStateTextCalls *calls, void *ctx) {
    u32 x, y;
    if (!ewram || !calls || !ew_ok(r5, 7u, 1u)) {
        return;
    }
    if (!calls->testEventFlagHL || calls->testEventFlagHL(ctx, 0u, 0x26u) == 0u) {
        return;
    }
    x = ew_r8(ewram, r5 + 5u) * 0x14u + 0xCu;
    y = ew_r8(ewram, r5 + 6u) * 0x14u + 0x2Au;
    if (calls->drawCursor) {
        calls->drawCursor(ctx, x, y, 1u);
    }
    if (!calls->stepReveal || calls->stepReveal(ctx) == 0u) {
        return;
    }
    if (!calls->testTextFlag || calls->testTextFlag(ctx, 0x80u) != 0u) {
        return;
    }
    if (calls->resetCursor) {
        calls->resetCursor(ctx);
    }
    if (calls->showMsg) {
        calls->showMsg(ctx, 0x1Du);
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/* RS 0x08047D90 / BM 0x08047D98 */
void RomGbaNcRunStateText1ECb(u8 *ewram, u32 r5,
                              const struct RomGbaNcRunStateTextCalls *calls, void *ctx) {
    nc_run_text_wait_bit80(ewram, r5, 0x58u, 0x62u, 0u, 0x1Eu, 1u, calls, ctx);
}

/* RS 0x08047DDC / BM 0x08047DE4 */
void RomGbaNcRunStateAdjacencyCheckCb(u8 *ewram, u32 r5, u32 r7,
                                      const struct RomGbaNcRunStateAdjacencyCheckCalls *calls,
                                      void *ctx) {
    static const s32 kDx[4] = { -1, 1, 0, 0 };
    static const s32 kDy[4] = { 0, 0, -1, 1 };
    u32 rot, col, row, i;
    if (!ewram || !calls || !ew_ok(r5, 0x10u, 2u) || !ew_ok(r7, 0x40u, 4u)) {
        return;
    }
    if (calls->setInputMask) {
        calls->setInputMask(ctx, 0x3F8u);
    }
    if (!calls->checkInput || calls->checkInput(ctx, 0u, 0xAu) == 0u) {
        return;
    }
    rot = ew_r32(ewram, r7 + 0x3Cu);
    col = ew_r16(ewram, r7 + 0x32u);
    row = ew_r16(ewram, r7 + 0x24u);
    if (calls->checkCollision && calls->checkCollision(ctx, 0x8Cu, rot, col, row) != 0u) {
        if (calls->showMsg) {
            calls->showMsg(ctx, 0x20u);
        }
        ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
        return;
    }
    col = ew_r16(ewram, r7 + 0x32u);
    row = ew_r16(ewram, r7 + 0x24u);
    if (calls->checkCommandLine && calls->checkCommandLine(ctx, 0x8Cu, col, row) != 0u) {
        if (calls->showMsg) {
            calls->showMsg(ctx, 0x1Fu);
        }
        ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
        return;
    }
    for (i = 0u; i < 4u; i++) {
        u32 placedIdx = 0u;
        s32 nCol, nRow;
        rot = ew_r32(ewram, r7 + 0x3Cu);
        nCol = (s32)ew_r16(ewram, r7 + 0x32u) + kDx[i];
        nRow = (s32)ew_r16(ewram, r7 + 0x24u) + kDy[i];
        if (calls->checkOverlap &&
            calls->checkOverlap(ctx, 0x8Cu, rot, nCol, nRow, &placedIdx) != 0u) {
            u32 placedAddr = calls->getPlacedProgram
                             ? calls->getPlacedProgram(ctx, placedIdx - 1u)
                             : 0u;
            if (ew_ok(placedAddr, 1u, 1u) && ew_r8(ewram, placedAddr) == 0x34u) {
                if (calls->showMsg) {
                    calls->showMsg(ctx, 0x21u);
                }
                ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
                return;
            }
        }
    }
    if (calls->setInputMask) {
        calls->setInputMask(ctx, 1u);
    }
    ew_w16(ewram, r5 + 0xEu, 0u);
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 8u) & 0xFFu);
}

/* RS 0x08047F18 / BM 0x08047F20 */
void RomGbaNcRunStateMenuDCb(u8 *ewram, u32 r5, u32 r7,
                             const struct RomGbaNcRunStateMenuDCalls *calls, void *ctx) {
    u32 mode;
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u) || !ew_ok(r7, 0x34u, 2u)) {
        return;
    }
    if (calls->setInputMask) {
        calls->setInputMask(ctx, 0x3F8u);
    }
    if (!calls->checkInput || calls->checkInput(ctx, 0u, 0xAu) == 0u) {
        return;
    }
    mode = ew_r8(ewram, r7 + 1u);
    if (mode == 4u) {
        if (calls->setInputMask) {
            calls->setInputMask(ctx, 1u);
        }
        ew_w8(ewram, r5, (ew_r8(ewram, r5) + 8u) & 0xFFu);
    } else if (mode == 0xCu) {
        u32 col = ew_r16(ewram, r7 + 0x32u);
        u32 row = ew_r16(ewram, r7 + 0x24u);
        if (calls->checkGridCell && calls->checkGridCell(ctx, col, row) != 0u) {
            if (calls->showMsg) {
                calls->showMsg(ctx, 0x24u);
            }
            ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
            if (calls->setInputMask) {
                calls->setInputMask(ctx, 0u);
            }
        }
    }
}

/* RS 0x08047F80 / BM 0x08047F88: leaf. */
void RomGbaNcRunStateWaitField(u8 *ewram, u32 r5, u32 r7) {
    if (!ewram || !ew_ok(r5, 0x10u, 2u) || !ew_ok(r7, 3u, 1u)) {
        return;
    }
    if (ew_r8(ewram, r7 + 1u) != 0x1Cu || ew_r8(ewram, r7 + 2u) != 0x28u) {
        return;
    }
    ew_w16(ewram, r5 + 0xEu, 0u);
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/* RS 0x08047F9C / BM 0x08047FA4 */
void RomGbaNcRunStateDelay60Cb(u8 *ewram, u32 r5,
                               const struct RomGbaNcRunStateDelay60Calls *calls, void *ctx) {
    u32 cnt;
    if (!ewram || !calls || !ew_ok(r5, 0x10u, 2u)) {
        return;
    }
    cnt = ew_r16(ewram, r5 + 0xEu) + 1u;
    ew_w16(ewram, r5 + 0xEu, cnt);
    if ((s32)cnt < 0x3C) {
        return;
    }
    if (calls->resetCursor) {
        calls->resetCursor(ctx);
    }
    if (calls->showMsg) {
        calls->showMsg(ctx, 0x25u);
    }
    if (calls->finishTutorial) {
        calls->finishTutorial(ctx);
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/* RS 0x08047FC0 / BM 0x08047FC8 */
void RomGbaNcRunStateText26Cb(u8 *ewram, u32 r5,
                              const struct RomGbaNcRunStateTextCalls *calls, void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u)) {
        return;
    }
    if (!calls->testEventFlagHL || calls->testEventFlagHL(ctx, 0u, 0x26u) == 0u) {
        return;
    }
    if (calls->drawCursor) {
        calls->drawCursor(ctx, 0x4Cu, 0x28u, 0u);
    }
    if (!calls->stepReveal || calls->stepReveal(ctx) == 0u) {
        return;
    }
    if (!calls->testTextFlag || calls->testTextFlag(ctx, 8u) == 0u) {
        return;
    }
    if (calls->showMsg) {
        calls->showMsg(ctx, 0x26u);
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/* RS 0x08048008 / BM 0x08048010 */
void RomGbaNcRunStateWaitFieldDoneCb(u8 *ewram, u32 r5, u32 r7,
                                     const struct RomGbaNcRunStateWaitFieldDoneCalls *calls,
                                     void *ctx) {
    if (!ewram || !calls || !ew_ok(r5, 1u, 1u) || !ew_ok(r7, 3u, 1u)) {
        return;
    }
    if (ew_r8(ewram, r7 + 1u) != 0x1Cu || ew_r8(ewram, r7 + 2u) != 0x28u) {
        return;
    }
    if (calls->completeRun) {
        calls->completeRun(ctx, 1u);
    }
    ew_w8(ewram, r5, (ew_r8(ewram, r5) + 4u) & 0xFFu);
}

/* RS 0x08048028 / BM 0x08048030: leaf. Rewrites [r5] unchanged. */
void RomGbaNcRunStateIdle(u8 *ewram, u32 r5) {
    if (!ewram || !ew_ok(r5, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, r5, ew_r8(ewram, r5));
}
