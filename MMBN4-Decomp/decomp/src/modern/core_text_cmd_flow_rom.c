/*
 * ROM-traced EWRAM/callback C for text-window command handlers, part 1 (flow + skip forms)
 * (cprep109, 49 rows in asm/code_03.s and asm/code_04.s).
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static u32 tc1_mem_r8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (ewram != NULL && ew_ok(addr, 1u, 1u)) {
        return ew_r8(ewram, addr);
    }
    if (rom != NULL && addr >= ROM_BASE) {
        u32 off = addr - ROM_BASE;
        if (off < romSize) {
            return rom[off];
        }
    }
    return 0u;
}

static u32 tc1_mem_r16(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    return tc1_mem_r8(ewram, rom, romSize, addr)
         | (tc1_mem_r8(ewram, rom, romSize, addr + 1u) << 8);
}

static u32 tc1_mem_r32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    return tc1_mem_r16(ewram, rom, romSize, addr)
         | (tc1_mem_r16(ewram, rom, romSize, addr + 2u) << 16);
}

/*
 * RS 0x0804E9D8 / BM 0x0804E9E0 (asm/code_03.s:47922) - ScriptCmd_end
 * Returns r0 (1 if returning from sub-script, else 0); writes updated r4 to *outR4.
 */
u32 RomGbaTextCmdEndCb(u8 *ewram, u32 r4, u32 r5,
                       const struct RomGbaTextCmdEndCalls *calls, void *ctx, u32 *outR4) {
    u32 depth;

    if (ewram == NULL || !ew_ok(r5, 0x48u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    depth = ew_r8(ewram, r5 + 5u);
    if (depth != 0u) {
        ew_w8(ewram, r5 + 5u, depth - 1u);
        r4 = ew_r32(ewram, r5 + 0x44u);
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    if (calls != NULL && calls->setFlag != NULL) {
        calls->setFlag(ctx, 1u);
    }
    if (calls == NULL || calls->testFlag == NULL || calls->testFlag(ctx, 0x100u) == 0u) {
        u32 closed = (calls != NULL && calls->msgClose != NULL)
                   ? calls->msgClose(ctx, r4, r5, &r4)
                   : 0u;
        if (closed == 0u) {
            if (outR4 != NULL) *outR4 = r4;
            return 0u;
        }
    } else {
        if (calls->testFlag(ctx, 2u) != 0u) {
            if (calls->setFlag != NULL) {
                calls->setFlag(ctx, 8u);
            }
            if (calls->testFlag(ctx, 2u) != 0u) {
                if (outR4 != NULL) *outR4 = r4;
                return 0u;
            }
        }
    }
    if (calls != NULL && calls->clearWindowFlag != NULL) {
        calls->clearWindowFlag(ctx, 0x80u);
    }
    ew_w8(ewram, r5, 0u);
    ew_w8(ewram, r5 + 4u, 0u);
    if (outR4 != NULL) *outR4 = r4;
    return 0u;
}

/*
 * RS 0x0804EA30 / BM 0x0804EA38 (asm/code_03.s:47966) - Skip form of end
 * Pops r5+6 return stack (r4 = [r5+0x48]) or advances r4 += 1. Returns new r4.
 */
u32 RomGbaTextSkipEnd(u8 *ewram, u32 r4, u32 r5) {
    u32 depth;

    if (ewram == NULL || !ew_ok(r5, 0x4Cu, 4u)) {
        return r4 + 1u;
    }
    depth = ew_r8(ewram, r5 + 6u);
    if (depth != 0u) {
        ew_w8(ewram, r5 + 6u, depth - 1u);
        return ew_r32(ewram, r5 + 0x48u);
    }
    return r4 + 1u;
}

/*
 * RS 0x0804EA44 / BM 0x0804EA4C (asm/code_03.s:47981) - ScriptCmd_keyWait
 * Three-state wait in [r5+4]. Always returns 0 in r0; writes updated r4 to *outR4.
 */
u32 RomGbaTextCmdKeyWaitCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                           const struct RomGbaTextCmdKeyWaitCalls *calls, void *ctx, u32 *outR4) {
    u32 st, mask, pressed = 0u;

    if (ewram == NULL || !ew_ok(r5, 0x78u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    if (calls != NULL && calls->setFlag != NULL) {
        calls->setFlag(ctx, 0x400u);
        calls->setFlag(ctx, 0x21u);
    }
    ew_w8(ewram, r5 + 3u, 0u);
    st = ew_r8(ewram, r5 + 4u);
    if (st != 1u && st != 2u) {
        ew_w16(ewram, r5 + 0x0Cu, 5u);
        ew_w8(ewram, r5 + 4u, 1u);
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    if (st == 1u) {
        u32 t = ew_r16(ewram, r5 + 0x0Cu);
        if (t != 0u) {
            ew_w16(ewram, r5 + 0x0Cu, t - 1u);
            if (outR4 != NULL) *outR4 = r4;
            return 0u;
        }
        ew_w8(ewram, r5 + 4u, 2u);
        ew_w16(ewram, r5 + 0x0Cu, 0u);
    }
    mask = (tc1_mem_r8(ewram, rom, romSize, r4 + 1u) != 0u) ? 0x3FFu : 3u;
    if ((ew_r16(ewram, r5 + 0x26u) & mask) != 0u) {
        pressed = 1u;
    } else if ((ew_r16(ewram, r5 + 0x22u) & 2u) != 0u) {
        u32 hold = ew_r16(ewram, r5 + 0x0Cu);
        if (hold >= 10u) {
            pressed = 1u;
        } else {
            ew_w16(ewram, r5 + 0x0Cu, hold + 1u);
        }
    }
    if (pressed != 0u) {
        if (calls != NULL && calls->clearFlag != NULL) {
            calls->clearFlag(ctx, 0x20u);
        }
        ew_w8(ewram, r5 + 4u, 0u);
        ew_w16(ewram, r5 + 0x0Cu, 0u);
        ew_w32(ewram, r5 + 0x74u, 1u);
        r4 += 2u;
    }
    if (outR4 != NULL) *outR4 = r4;
    return 0u;
}

/*
 * Constant-skip leaf handlers:
 * - RomGbaTextSkip1: RS 0x0804F664/0x0804F698 (BM 0x0804F670/0x0804F6A4)
 * - RomGbaTextSkip2: RS 0x0804EAC4/0x0804EBE4 (BM 0x0804EACC/0x0804EBEC)
 * - RomGbaTextSkip3: RS 0x0804F60C/0x0804F888 (BM 0x0804F618/0x0804F894)
 * - RomGbaTextSkip4: RS 0x0804F008 (BM 0x0804F010)
 */
u32 RomGbaTextSkip1(u32 r4) { return r4 + 1u; }
u32 RomGbaTextSkip2(u32 r4) { return r4 + 2u; }
u32 RomGbaTextSkip3(u32 r4) { return r4 + 3u; }
u32 RomGbaTextSkip4(u32 r4) { return r4 + 4u; }

/*
 * Shared indirect-dispatch body for all 16 text command groups / skip sub-dispatches:
 * - 0x0804EAC8 (BM 0x0804EAD0) ScriptGroup_E7: table RS 0x0804EADC / BM 0x0804EAE4
 * - 0x0804F00C (BM 0x0804F014) ScriptGroup_EE: table RS 0x0804F020 / BM 0x0804F028
 * - 0x0804F934 (BM 0x0804F940) ScriptGroup_F7: table RS 0x0804F948 / BM 0x0804F954
 * - 0x0804FA8C (BM 0x0804FA98) ScriptGroup_F9: table RS 0x0804FAA0 / BM 0x0804FAAC
 * - 0x0804FF50 (BM 0x0804FF5C) SkipGroup_F9:   table RS 0x0804FF64 / BM 0x0804FF70
 * - 0x0805002C (BM 0x08050038) ScriptGroup_FD: table RS 0x08050040 / BM 0x0805004C
 * - 0x08050164 (BM 0x08050170) ScriptGroup_FB: table RS 0x08050178 / BM 0x08050184
 * - 0x08050390 (BM 0x0805039C) SkipGroup_FB:   table RS 0x080503A4 / BM 0x080503B0
 * - 0x08050420 (BM 0x0805042C) ScriptGroup_FC: table RS 0x08050434 / BM 0x08050440
 * - 0x08050570 (BM 0x0805057C) ScriptGroup_F6: table RS 0x08050584 / BM 0x08050590
 * - 0x08050B50 (BM 0x08050B5C) ScriptGroup_FE: table RS 0x08050B64 / BM 0x08050B70
 * - 0x08051070 (BM 0x0805107C) SkipGroup_FE:   table RS 0x08051084 / BM 0x08051090
 * - 0x08051418 (BM 0x08051424) ScriptGroup_F8: table RS 0x0805142C / BM 0x08051438
 * - 0x08051474 (BM 0x08051480) ScriptGroup_FA: table RS 0x08051488 / BM 0x08051494
 * - 0x080514E0 (BM 0x080514EC) ScriptGroup_FF: table RS 0x080514F4 / BM 0x08051500
 * - 0x08051570 (BM 0x0805157C) SkipGroup_FF:   table RS 0x08051584 / BM 0x08051590
 */
u32 RomGbaTextGroupDispatchCb(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 tableAddr, u32 r4, u32 r5,
                              const struct RomGbaTextGroupDispatchCalls *calls, void *ctx,
                              u32 *outR4) {
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    u32 target = tc1_mem_r32(ewram, rom, romSize, tableAddr + (sub << 2));
    u32 ret = 0u;

    if (calls != NULL && calls->indirectFn != NULL) {
        ret = calls->indirectFn(ctx, target, r4, r5, &r4);
    }
    if (outR4 != NULL) *outR4 = r4;
    return ret;
}

/*
 * RS 0x0804EBE8 / BM 0x0804EBF0 (asm/code_03.s:48216) - ScriptCmd_E8 (newline)
 * Increments [r5+0xF]; at 3 stores 1 at [r5+0x8C], else loads table[line-1] into [r5+0x7C].
 * Advances r4 += 1, returns 0 in r0.
 */
u32 RomGbaTextCmdE8Cb(u8 *ewram, const u8 *rom, u32 romSize,
                      u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                      const struct RomGbaTextCmdE8Calls *calls, void *ctx, u32 *outR4) {
    u32 line;

    if (ewram == NULL || !ew_ok(r5, 0x90u, 4u)) {
        if (outR4 != NULL) *outR4 = r4 + 1u;
        return 0u;
    }
    if (calls != NULL && calls->setFlag != NULL) {
        calls->setFlag(ctx, 1u);
    }
    line = (ew_r8(ewram, r5 + 0x0Fu) + 1u) & 0xFFu;
    ew_w8(ewram, r5 + 0x0Fu, line);
    if (line == 3u) {
        ew_w32(ewram, r5 + 0x8Cu, 1u);
    } else {
        u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x0804E04Cu : 0x0804E044u);
        u32 ptr = tc1_mem_r32(ewram, rom, romSize, tbl + ((line - 1u) << 2));
        ew_w32(ewram, r5 + 0x7Cu, ptr);
    }
    if (outR4 != NULL) *outR4 = r4 + 1u;
    return 0u;
}

/*
 * RS 0x0804EC18 / BM 0x0804EC20 (asm/code_03.s:48245) - Skip newline
 * [r5+0x70] = 0, [r5+0xF] += 1, returns r4 + 1.
 */
u32 RomGbaTextSkipNewline(u8 *ewram, u32 r4, u32 r5) {
    if (ewram != NULL && ew_ok(r5, 0x74u, 4u)) {
        ew_w32(ewram, r5 + 0x70u, 0u);
        ew_w8(ewram, r5 + 0x0Fu, (ew_r8(ewram, r5 + 0x0Fu) + 1u) & 0xFFu);
    }
    return r4 + 1u;
}

/*
 * RS 0x0804EC28 / BM 0x0804EC30 (asm/code_03.s:48257) - ScriptCmd_flagAddBBSMessage
 * Indirect dispatch through dat_0804EC4C (BM 0x0804EC54) with u16(bytes 2..3) in r0.
 * Always returns 1 in r0; updated r4 written to *outR4.
 */
u32 RomGbaTextCmdFlagOpCb(const u8 *ewram, const u8 *rom, u32 romSize,
                          u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                          const struct RomGbaTextCmdFlagOpCalls *calls, void *ctx, u32 *outR4) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x0804EC54u : 0x0804EC4Cu);
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    u32 target = tc1_mem_r32(ewram, rom, romSize, tbl + (sub << 2));
    u32 flagId = tc1_mem_r8(ewram, rom, romSize, r4 + 2u)
               | (tc1_mem_r8(ewram, rom, romSize, r4 + 3u) << 8);

    if (calls != NULL && calls->indirectFn != NULL) {
        calls->indirectFn(ctx, target, flagId, r4, r5, &r4);
    }
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * Byte length-table skip helpers:
 * - RomGbaTextSkipByLengthTableA: RS 0x0804ECFC / BM 0x0804ED04 (tbl RS 0x0804ED0C / BM 0x0804ED14)
 * - RomGbaTextSkipByLengthTableB: RS 0x0804F4EC / BM 0x0804F4F8 (tbl RS 0x0804F4FC / BM 0x0804F508)
 * - RomGbaTextSkipByLengthTableC: RS 0x0804F5D0 / BM 0x0804F5DC (tbl RS 0x0804F5E4 / BM 0x0804F5F0, idx & 0x3F)
 * - RomGbaTextSkipByLengthTableD: RS 0x0804F838 / BM 0x0804F844 (tbl RS 0x0804F848 / BM 0x0804F854)
 */
u32 RomGbaTextSkipByLengthTableA(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u8 isBlueMoon, u32 r4) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x0804ED14u : 0x0804ED0Cu);
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    return r4 + tc1_mem_r8(ewram, rom, romSize, tbl + sub);
}

u32 RomGbaTextSkipByLengthTableB(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u8 isBlueMoon, u32 r4) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x0804F508u : 0x0804F4FCu);
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    return r4 + tc1_mem_r8(ewram, rom, romSize, tbl + sub);
}

u32 RomGbaTextSkipByLengthTableC(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u8 isBlueMoon, u32 r4) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x0804F5F0u : 0x0804F5E4u);
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u) & 0x3Fu;
    return r4 + tc1_mem_r8(ewram, rom, romSize, tbl + sub);
}

u32 RomGbaTextSkipByLengthTableD(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u8 isBlueMoon, u32 r4) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x0804F854u : 0x0804F848u);
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    return r4 + tc1_mem_r8(ewram, rom, romSize, tbl + sub);
}

/*
 * RS 0x0804FA60 / BM 0x0804FA6C (asm/code_04.s:1204) - Skip by u32 length table
 * Table RS 0x0804FA70 / BM 0x0804FA7C.
 */
u32 RomGbaTextSkipByWordTable(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 tableAddr, u8 isBlueMoon, u32 r4) {
    u32 tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x0804FA7Cu : 0x0804FA70u);
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    return r4 + tc1_mem_r32(ewram, rom, romSize, tbl + (sub << 2));
}

/*
 * RS 0x0804ED18 / BM 0x0804ED20 (asm/code_03.s:48404) - ScriptCmd_option
 * Sets [r5+0x13]=0xFF, 0x0804E660(0x10), [r5+0xC]=10; if byte1 != 0 increments [r5+0x80].
 * Advances r4 += 4, returns 1 in r0.
 */
u32 RomGbaTextCmdOptionCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                          const struct RomGbaTextCmdOptionCalls *calls, void *ctx, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x84u, 4u)) {
        ew_w8(ewram, r5 + 0x13u, 0xFFu);
        if (calls != NULL && calls->setFlag != NULL) {
            calls->setFlag(ctx, 0x10u);
        }
        ew_w16(ewram, r5 + 0x0Cu, 10u);
        if (tc1_mem_r8(ewram, rom, romSize, r4 + 1u) != 0u) {
            ew_w32(ewram, r5 + 0x80u, ew_r32(ewram, r5 + 0x80u) + 1u);
        }
    }
    if (outR4 != NULL) *outR4 = r4 + 4u;
    return 1u;
}

/*
 * RS 0x0804ED44 / BM 0x0804ED4C (asm/code_03.s:48430) - Skip/measure option
 * Key mask table RS 0x0804EDCC / BM 0x0804EDD4; handler table RS 0x0804EDD8 / BM 0x0804EDE0.
 * Returns r4 + 4.
 */
u32 RomGbaTextSkipOptionCb(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 keyTableAddr, u32 fnTableAddr, u8 isBlueMoon,
                           u32 r3, u32 r4, u32 r5,
                           const struct RomGbaTextSkipOptionCalls *calls, void *ctx) {
    if (ewram == NULL || !ew_ok(r5, 0x70u, 2u)) {
        return r4 + 4u;
    }
    if (ew_r8(ewram, r5 + 0x12u) == ew_r8(ewram, r5 + 0x13u)) {
        if (calls != NULL && calls->testFlag != NULL && calls->testFlag(ctx, 0x10u) != 0u) {
            u32 packed = tc1_mem_r8(ewram, rom, romSize, r4 + 2u)
                       | (tc1_mem_r8(ewram, rom, romSize, r4 + 3u) << 8);
            u32 keys = ew_r16(ewram, r5 + 0x24u);
            u32 ktbl = keyTableAddr ? keyTableAddr : (isBlueMoon ? 0x0804EDD4u : 0x0804EDCCu);
            u32 i;
            for (i = 0u; i < 4u; i++) {
                u32 kmask = tc1_mem_r16(ewram, rom, romSize, ktbl + (i << 1));
                if ((kmask & keys) != 0u) {
                    u32 shift = 12u - (i << 2);
                    u32 nextSel = (packed >> shift) & 0x0Fu;
                    u32 prevSel = ew_r8(ewram, r5 + 0x13u);
                    ew_w16(ewram, r5 + 0x24u, keys & ~0xF0u);
                    ew_w8(ewram, r5 + 0x13u, nextSel);
                    if (nextSel != prevSel && calls->playSfx != NULL) {
                        calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Cu));
                    }
                    break;
                }
            }
        }
        if (ew_r8(ewram, r5 + 0x12u) == ew_r8(ewram, r5 + 0x13u)) {
            if (calls != NULL && calls->testWindowFlag != NULL && calls->testWindowFlag(ctx, 0x80u) != 0u) {
                if ((calls->testFlag != NULL && calls->testFlag(ctx, 0x100u) != 0u)
                    || ew_r8(ewram, r5 + 0x10u) == 3u) {
                    u32 ftbl = fnTableAddr ? fnTableAddr : (isBlueMoon ? 0x0804EDE0u : 0x0804EDD8u);
                    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
                    u32 target = tc1_mem_r32(ewram, rom, romSize, ftbl + (sub << 2));
                    if (calls->indirectFn != NULL) {
                        calls->indirectFn(ctx, target, r3, r4, r5);
                    }
                }
            }
        }
    }
    ew_w8(ewram, r5 + 0x12u, (ew_r8(ewram, r5 + 0x12u) + 1u) & 0xFFu);
    return r4 + 4u;
}

/*
 * RS 0x0804EDE4 / BM 0x0804EDEC (asm/code_03.s:48515) - ScriptCmd_space
 * Length table RS 0x0804EE20 / BM 0x0804EE28. Returns 1 in r0; updated r4 in *outR4.
 */
u32 RomGbaTextCmdSpace(u8 *ewram, const u8 *rom, u32 romSize,
                       u32 lenTableAddr, u8 isBlueMoon, u32 r4, u32 r5, u32 *outR4) {
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    u32 amt = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);
    u32 tbl = lenTableAddr ? lenTableAddr : (isBlueMoon ? 0x0804EE28u : 0x0804EE20u);

    if (ewram != NULL && ew_ok(r5, 0x80u, 4u)) {
        u32 delta = (sub == 1u) ? (amt << 2) : ((amt * 7u) << 2);
        ew_w32(ewram, r5 + 0x7Cu, ew_r32(ewram, r5 + 0x7Cu) + delta);
    }
    if (outR4 != NULL) *outR4 = r4 + tc1_mem_r8(ewram, rom, romSize, tbl + sub);
    return 1u;
}

/*
 * RS 0x0804EE24 / BM 0x0804EE2C (asm/code_03.s:48553) - Skip space
 * Adds byte2 (x7 if byte1 == 0) to [r5+0x70]; returns r4 + 3.
 */
u32 RomGbaTextSkipSpace(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5) {
    if (ewram != NULL && ew_ok(r5, 0x74u, 4u)) {
        u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
        u32 amt = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);
        u32 w = (sub == 0u) ? (amt * 7u) : amt;
        ew_w32(ewram, r5 + 0x70u, ew_r32(ewram, r5 + 0x70u) + w);
    }
    return r4 + 3u;
}

/*
 * RS 0x0804EE48 / BM 0x0804EE50 (asm/code_03.s:48577) - ScriptCmd_select
 * Menu choice state machine in [r5+4]. Returns 0 in r0; updated r4 in *outR4.
 */
u32 RomGbaTextCmdSelectCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                          const struct RomGbaTextCmdSelectCalls *calls, void *ctx, u32 *outR4) {
    u32 b2, st, sel, label;
    int doConfirm = 0;

    if (ewram == NULL || !ew_ok(r5, 0x80u, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    if (calls != NULL && calls->setFlag != NULL) {
        calls->setFlag(ctx, 1u);
    }
    b2 = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);
    if ((b2 & 0x10u) == 0u) {
        u32 t = ew_r16(ewram, r5 + 0x0Cu);
        if ((s32)t > 0) {
            ew_w16(ewram, r5 + 0x0Cu, t - 1u);
            if (outR4 != NULL) *outR4 = r4;
            return 0u;
        }
    }
    st = ew_r8(ewram, r5 + 4u);
    if (st == 2u) {
        doConfirm = 1;
    } else if (st == 1u) {
        u32 keys = ew_r16(ewram, r5 + 0x26u);
        if ((keys & 1u) != 0u) {
            if (calls != NULL && (calls->testFlag == NULL || calls->testFlag(ctx, 0x80u) == 0u)) {
                if (calls->playSfx != NULL) {
                    calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Eu));
                }
            }
            doConfirm = 1;
        } else if ((b2 & 0x40u) == 0u) {
            u32 cancelIdx = ew_r8(ewram, r5 + 0x12u);
            if ((b2 & 0x20u) != 0u) {
                cancelIdx += 1u;
            }
            if ((keys & 2u) != 0u) {
                u32 lastOpt;
                if (calls != NULL && calls->clearWindowFlag != NULL) {
                    calls->clearWindowFlag(ctx, 7u);
                }
                lastOpt = (ew_r8(ewram, r5 + 0x12u) - 1u) & 0xFFu;
                ew_w8(ewram, r5 + 0x13u, lastOpt);
                if (calls != NULL && calls->setWindowFlag != NULL) {
                    calls->setWindowFlag(ctx, lastOpt);
                    calls->setWindowFlag(ctx, 0x130u);
                }
                if (calls != NULL && (calls->testFlag == NULL || calls->testFlag(ctx, 0x80u) == 0u)) {
                    if (calls->playSfx != NULL) {
                        calls->playSfx(ctx, ew_r16(ewram, r5 + 0x6Au));
                    }
                }
                ew_w8(ewram, r5 + 0x13u, (cancelIdx - 1u) & 0xFFu);
                ew_w8(ewram, r5 + 4u, 2u);
                ew_w16(ewram, r5 + 0x0Cu, 3u);
                if (calls != NULL && calls->clearFlag != NULL) {
                    calls->clearFlag(ctx, 0x10u);
                }
            }
        }
    } else {
        ew_w8(ewram, r5 + 0x13u, b2 & 0x0Fu);
        ew_w8(ewram, r5 + 4u, 1u);
        if (calls != NULL && calls->setFlag != NULL) {
            calls->setFlag(ctx, 0x10u);
        }
    }

    if (doConfirm) {
        if (calls != NULL && calls->clearFlag != NULL) {
            calls->clearFlag(ctx, 0x10u);
        }
        if (calls != NULL && calls->clearWindowFlag != NULL) {
            calls->clearWindowFlag(ctx, 7u);
        }
        sel = ew_r8(ewram, r5 + 0x13u);
        if (calls != NULL && calls->setWindowFlag != NULL) {
            calls->setWindowFlag(ctx, sel);
        }
        if (ew_r8(ewram, r5 + 0x13u) == ((ew_r8(ewram, r5 + 0x12u) - 1u) & 0xFFu)) {
            if (calls != NULL && calls->setWindowFlag != NULL) {
                calls->setWindowFlag(ctx, 0x10u);
            }
            sel = ew_r8(ewram, r5 + 0x13u);
        }
        label = tc1_mem_r8(ewram, rom, romSize, r4 + sel + 3u);
        if (label == 0xFFu) {
            u32 len = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
            u32 flags = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);
            r4 += len;
            if ((flags & 0x80u) != 0u) {
                if (calls != NULL && calls->clearTextTiles != NULL) {
                    calls->clearTextTiles(ctx);
                }
                ew_w32(ewram, r5 + 0x64u, 0u);
                ew_w32(ewram, r5 + 0x74u, 1u);
                ew_w32(ewram, r5 + 0x2Cu, r4);
                ew_w32(ewram, r5 + 0x34u, r4);
            }
        } else {
            if (calls != NULL && calls->jumpToLabel != NULL) {
                r4 = calls->jumpToLabel(ctx, label, r4, r5);
            }
        }
        ew_w8(ewram, r5 + 4u, 0u);
        ew_w32(ewram, r5 + 0x78u, 4u);
        if (calls != NULL && calls->setWindowFlag != NULL) {
            calls->setWindowFlag(ctx, 0x20u);
        }
    }
    if (outR4 != NULL) *outR4 = r4;
    return 0u;
}

/*
 * RS 0x0804EF64 / BM 0x0804EF6C (asm/code_03.s:48718) - Skip by byte1
 */
u32 RomGbaTextSkipByByte1(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4) {
    return r4 + tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
}

/*
 * RS 0x0804EF6C / BM 0x0804EF74 (asm/code_03.s:48726) - ScriptCmd_wait
 * Returns 1 when wait completes (r4 += 4), else 0 (r4 unchanged).
 */
u32 RomGbaTextCmdWaitCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 r4, u32 r5,
                        const struct RomGbaTextCmdWaitCalls *calls, void *ctx, u32 *outR4) {
    u32 b1;
    int finished = 0;

    if (ewram == NULL || !ew_ok(r5, 0x14u, 2u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    b1 = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    if (b1 == 0xFFu) {
        if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 1u);
        if (calls != NULL && calls->setWindowFlag != NULL) calls->setWindowFlag(ctx, 8u);
        if (outR4 != NULL) *outR4 = r4;
        return 0u;
    }
    if (b1 == 2u) {
        u32 flagId = tc1_mem_r8(ewram, rom, romSize, r4 + 2u)
                   | (tc1_mem_r8(ewram, rom, romSize, r4 + 3u) << 8);
        if (calls != NULL && calls->testEventFlag != NULL && calls->testEventFlag(ctx, flagId) != 0u) {
            finished = 1;
        } else {
            if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 1u);
            if (outR4 != NULL) *outR4 = r4;
            return 0u;
        }
    } else if (b1 == 3u) {
        u32 base = ew_ok(slAddr, 0x14u, 4u) ? ew_r32(ewram, slAddr + 0x10u) : 0u;
        u32 off = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);
        u32 want = tc1_mem_r8(ewram, rom, romSize, r4 + 3u);
        if (ew_ok(base + 8u + off, 1u, 1u) && ew_r8(ewram, base + 8u + off) == want) {
            finished = 1;
        } else {
            if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 1u);
            if (outR4 != NULL) *outR4 = r4;
            return 0u;
        }
    } else {
        if (ew_r8(ewram, r5 + 0x11u) == 0u && b1 != 0u) {
            finished = 1;
        } else {
            u32 cnt;
            if (calls != NULL && calls->setFlag != NULL) calls->setFlag(ctx, 1u);
            if (ew_r8(ewram, r5 + 4u) == 0u) {
                u32 frames = tc1_mem_r8(ewram, rom, romSize, r4 + 2u)
                           | (tc1_mem_r8(ewram, rom, romSize, r4 + 3u) << 8);
                ew_w16(ewram, r5 + 0x0Cu, frames);
                ew_w8(ewram, r5 + 4u, 1u);
            }
            cnt = ew_r16(ewram, r5 + 0x0Cu);
            if (cnt != 0u) {
                ew_w16(ewram, r5 + 0x0Cu, cnt - 1u);
                if (outR4 != NULL) *outR4 = r4;
                return 0u;
            }
            finished = 1;
        }
    }

    if (finished) {
        if (calls != NULL && calls->clearFlag != NULL) calls->clearFlag(ctx, 1u);
        ew_w8(ewram, r5 + 4u, 0u);
        if (outR4 != NULL) *outR4 = r4 + 4u;
        return 1u;
    }
    if (outR4 != NULL) *outR4 = r4;
    return 0u;
}

/*
 * RS 0x0804F52C / BM 0x0804F538 (asm/code_04.s:441) - ScriptCmd_jumpRandom
 * Returns 1 in r0; updated r4 written to *outR4.
 */
u32 RomGbaTextCmdJumpRandomCb(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 slAddr, u32 r4, u32 r5,
                              const struct RomGbaTextCmdJumpRandomCalls *calls, void *ctx,
                              u32 *outR4) {
    u32 b1 = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    u32 label;

    if (b1 == 0u) {
        label = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);
    } else {
        u32 framePtr = (ewram != NULL && ew_ok(slAddr, 0x28u, 4u)) ? ew_r32(ewram, slAddr + 0x24u) : 0u;
        u32 frameCnt = (ewram != NULL && ew_ok(framePtr, 2u, 2u)) ? ew_r16(ewram, framePtr) : 0u;
        u32 draws = (frameCnt & 3u) + 2u;
        u32 i, rng = 0u, startOff, count, total = 0u, rem, acc = 0u, pick, endIdx, n1;
        s32 k;

        for (i = 0u; i < draws; i++) {
            rng = (calls != NULL && calls->getRng != NULL) ? calls->getRng(ctx) : 0u;
        }
        rng &= 0x3FFu;
        startOff = (b1 >> 7) & 1u;
        if (calls == NULL || calls->testEventFlagHL == NULL || calls->testEventFlagHL(ctx, 0x11u, 0x6Bu) == 0u) {
            startOff = 0u;
        }
        count = b1 & 0x3Fu;
        for (k = (s32)(count + 2u); k >= (s32)(startOff + 2u); k--) {
            total += tc1_mem_r8(ewram, rom, romSize, r4 + (u32)k);
        }
        if (calls != NULL && calls->divRem != NULL) {
            rem = calls->divRem(ctx, rng, total);
        } else {
            rem = (total != 0u) ? (rng % total) : 0u;
        }
        pick = 2u + startOff;
        endIdx = count + 2u;
        for (;;) {
            acc += tc1_mem_r8(ewram, rom, romSize, r4 + pick);
            if ((s32)acc > (s32)rem) {
                break;
            }
            pick++;
            if ((s32)pick > (s32)endIdx) {
                pick = 2u;
                break;
            }
        }
        n1 = count + 1u;
        r4 += n1;
        label = tc1_mem_r8(ewram, rom, romSize, r4 + pick);
        r4 = r4 + n1 - 1u;
    }

    if (label == 0xFFu) {
        if (outR4 != NULL) *outR4 = r4 + 3u;
        return 1u;
    }
    if (calls != NULL && calls->jumpToLabel != NULL) {
        r4 = calls->jumpToLabel(ctx, label, r4, r5);
    }
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804F5EC / BM 0x0804F5F8 (asm/code_04.s:552) - ScriptCmd_textSpeed
 * Stores byte2 in [r5+8]/[r5+0x11]/[r5+9], calls 0x0804E660(0x800), r4 += 3, returns 1.
 */
u32 RomGbaTextCmdTextSpeedCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                             const struct RomGbaTextCmdTextSpeedCalls *calls, void *ctx, u32 *outR4) {
    u32 spd = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);

    if (ewram != NULL && ew_ok(r5, 0x12u, 1u)) {
        ew_w8(ewram, r5 + 8u, spd);
        ew_w8(ewram, r5 + 0x11u, spd);
        ew_w8(ewram, r5 + 9u, spd);
    }
    if (calls != NULL && calls->setFlag != NULL) {
        calls->setFlag(ctx, 0x800u);
    }
    if (outR4 != NULL) *outR4 = r4 + 3u;
    return 1u;
}

/*
 * RS 0x0804F610 / BM 0x0804F61C (asm/code_04.s:578) - ScriptCmd_clearMsg
 * Resets message fields of r5, clears flags 0xC00, calls 0x0805393C, r4 += 1, returns 1.
 */
u32 RomGbaTextCmdClearMsgCb(u8 *ewram, u32 r4, u32 r5,
                            const struct RomGbaTextCmdClearMsgCalls *calls, void *ctx, u32 *outR4) {
    if (ewram != NULL && ew_ok(r5, 0x98u, 4u)) {
        if (ew_r8(ewram, r5 + 8u) != 0u && calls != NULL && calls->setFlag != NULL) {
            calls->setFlag(ctx, 1u);
        }
        if (calls != NULL && calls->clearFlag != NULL) {
            calls->clearFlag(ctx, 0x0C00u);
        }
        r4 += 1u;
        ew_w32(ewram, r5 + 0x34u, r4);
        ew_w8(ewram, r5 + 4u, 0u);
        ew_w32(ewram, r5 + 0x64u, 0u);
        ew_w8(ewram, r5 + 0x12u, 0u);
        ew_w8(ewram, r5 + 2u, 0u);
        ew_w8(ewram, r5 + 0x17u, 0u);
        ew_w8(ewram, r5 + 0x3Du, 0u);
        ew_w32(ewram, r5 + 0x80u, 0u);
        ew_w32(ewram, r5 + 0x78u, 4u);
        ew_w32(ewram, r5 + 0x74u, 1u);
        ew_w8(ewram, r5 + 0x11u, ew_r8(ewram, r5 + 8u));
        ew_w8(ewram, r5 + 0x94u, ew_r8(ewram, r5 + 0x18u));
        if (calls != NULL && calls->clearTextTiles != NULL) {
            calls->clearTextTiles(ctx);
        }
    } else {
        r4 += 1u;
    }
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804F668 / BM 0x0804F674 (asm/code_04.s:628) - ScriptCmd_controlLock
 * byte1 0 -> setWindowFlag(0x40), r4+=2; 1 -> clearWindowFlag(0x40), r4+=2;
 * else -> setWindowFlag(byte2), r4+=3. Returns 1.
 */
u32 RomGbaTextCmdControlLockCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4,
                               const struct RomGbaTextCmdControlLockCalls *calls, void *ctx,
                               u32 *outR4) {
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);

    if (sub == 0u) {
        if (calls != NULL && calls->setWindowFlag != NULL) calls->setWindowFlag(ctx, 0x40u);
        r4 += 2u;
    } else if (sub == 1u) {
        if (calls != NULL && calls->clearWindowFlag != NULL) calls->clearWindowFlag(ctx, 0x40u);
        r4 += 2u;
    } else {
        if (calls != NULL && calls->setWindowFlag != NULL) {
            calls->setWindowFlag(ctx, tc1_mem_r8(ewram, rom, romSize, r4 + 2u));
        }
        r4 += 3u;
    }
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804F69C / BM 0x0804F6A8 (asm/code_04.s:663) - ScriptCmd_itemGive
 * High nibble 0x10 tail-returns via 0x0804F88C; else sub-kind 0/1/2. Returns 1.
 */
u32 RomGbaTextCmdItemGiveCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                            const struct RomGbaTextCmdItemGiveCalls *calls, void *ctx, u32 *outR4) {
    u32 b1 = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);

    if ((b1 & 0xF0u) == 0x10u) {
        u32 ret = (calls != NULL && calls->itemGiveChipExt != NULL)
                ? calls->itemGiveChipExt(ctx, b1, r4, r5, &r4)
                : 1u;
        if (outR4 != NULL) *outR4 = r4;
        return ret;
    }
    if (b1 == 1u) {
        if (calls != NULL && calls->inventoryTakeItem != NULL) {
            calls->inventoryTakeItem(ctx,
                                     tc1_mem_r8(ewram, rom, romSize, r4 + 2u),
                                     tc1_mem_r8(ewram, rom, romSize, r4 + 3u));
        }
    } else if (b1 == 2u) {
        if (calls != NULL && calls->playSfx != NULL) {
            calls->playSfx(ctx, 0x73u);
        }
        if (calls != NULL && calls->inventorySetItem != NULL) {
            calls->inventorySetItem(ctx,
                                    tc1_mem_r8(ewram, rom, romSize, r4 + 2u),
                                    tc1_mem_r8(ewram, rom, romSize, r4 + 3u));
        }
    } else {
        u32 itemId = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);
        if (calls != NULL && calls->playSfx != NULL) {
            calls->playSfx(ctx, 0x73u);
        }
        if (itemId == 0xFFu && ewram != NULL && ew_ok(r5, 0x58u, 4u)) {
            itemId = ew_r32(ewram, r5 + 0x54u);
            ew_w32(ewram, r5 + 0x4Cu, (itemId - 0xA2u) + 1u);
        }
        if (calls != NULL && calls->inventoryAddItem != NULL) {
            calls->inventoryAddItem(ctx, itemId, tc1_mem_r8(ewram, rom, romSize, r4 + 3u));
        }
    }
    if (outR4 != NULL) *outR4 = r4 + 4u;
    return 1u;
}

/*
 * RS 0x0804F70C / BM 0x0804F718 (asm/code_04.s:722) - Skip itemGive
 * High nibbles 0x10..0x50 tail-return through their respective skip helpers;
 * otherwise r4 += dat_0804F74C[byte1] (BM 0x0804F758).
 */
u32 RomGbaTextSkipItemGiveCb(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                             const struct RomGbaTextSkipItemGiveCalls *calls, void *ctx) {
    u32 b1 = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    u32 hi = b1 & 0xF0u;
    u32 tbl;

    if (hi == 0x10u) {
        return (calls != NULL && calls->skipHi10 != NULL) ? calls->skipHi10(ctx, b1, r4, r5) : r4;
    }
    if (hi == 0x20u) {
        return (calls != NULL && calls->skipHi20 != NULL) ? calls->skipHi20(ctx, b1, r4, r5) : r4;
    }
    if (hi == 0x30u) {
        return (calls != NULL && calls->skipHi30 != NULL) ? calls->skipHi30(ctx, b1, r4, r5) : r4;
    }
    if (hi == 0x40u) {
        return (calls != NULL && calls->skipHi40 != NULL) ? calls->skipHi40(ctx, b1, r4, r5) : r4;
    }
    if (hi == 0x50u) {
        return (calls != NULL && calls->skipHi50 != NULL) ? calls->skipHi50(ctx, b1, r4, r5) : r4;
    }
    tbl = tableAddr ? tableAddr : (isBlueMoon ? 0x0804F758u : 0x0804F74Cu);
    return r4 + tc1_mem_r8(ewram, rom, romSize, tbl + b1);
}

/*
 * RS 0x0804F750 / BM 0x0804F75C (asm/code_04.s:761) - ScriptCmd_mugshotAnimation
 * Pair tables: t1 RS 0x080523A8 / BM 0x080523B4; t2 RS 0x080523C0 / BM 0x080523CC.
 * Returns 1 in r0; updated r4 in *outR4.
 */
u32 RomGbaTextCmdMugshotAnimCb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 table1Addr, u32 table2Addr, u8 isBlueMoon,
                               u32 r4, u32 r5,
                               const struct RomGbaTextCmdMugshotAnimCalls *calls, void *ctx,
                               u32 *outR4) {
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);

    if (ewram == NULL || !ew_ok(r5, 0x9Cu, 4u)) {
        if (outR4 != NULL) *outR4 = r4;
        return 1u;
    }
    if (sub == 1u) {
        if (calls != NULL && calls->clearFlag != NULL) calls->clearFlag(ctx, 2u);
        r4 += 2u;
    } else if (sub == 2u) {
        ew_w8(ewram, r5 + 7u, tc1_mem_r8(ewram, rom, romSize, r4 + 2u));
        r4 += 3u;
    } else if (sub == 3u) {
        u32 v = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);
        if (v == 2u) {
            ew_w8(ewram, r5 + 0x14u, 1u);
            ew_w8(ewram, r5 + 0x98u, 0u);
        } else {
            ew_w8(ewram, r5 + 0x14u, v);
            ew_w8(ewram, r5 + 0x98u, v);
        }
        ew_w8(ewram, r5 + 0x0Au, 0u);
        ew_w8(ewram, r5 + 0x0Bu, 0xFFu);
        r4 += 3u;
    } else if (sub == 4u) {
        ew_w32(ewram, r5 + 0x90u, tc1_mem_r8(ewram, rom, romSize, r4 + 2u));
        r4 += 3u;
    } else {
        u32 id, val1 = 0u, val2 = 0u, lockFlag = 1u;
        u32 t1 = table1Addr ? table1Addr : (isBlueMoon ? 0x080523B4u : 0x080523A8u);
        u32 t2 = table2Addr ? table2Addr : (isBlueMoon ? 0x080523CCu : 0x080523C0u);
        u32 p;

        if (calls == NULL || calls->testFlag == NULL || calls->testFlag(ctx, 2u) == 0u) {
            if (calls != NULL && calls->setFlag != NULL) {
                calls->setFlag(ctx, 2u);
                calls->setFlag(ctx, 4u);
            }
            if ((calls == NULL || calls->check2DA1C == NULL || calls->check2DA1C(ctx, 1u) == 0u)
                && ew_r8(ewram, 0x0200A7E0u) != 0x2Cu
                && (calls == NULL || calls->testFlag == NULL || calls->testFlag(ctx, 0x1000u) == 0u)) {
                ew_w32(ewram, r5 + 0x40u, 0x18C6u);
            }
        }
        id = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);
        for (p = t1; ; p += 2u) {
            u32 k = tc1_mem_r8(ewram, rom, romSize, p);
            if (k == 0xFFu) break;
            if (k == id) {
                val1 = tc1_mem_r8(ewram, rom, romSize, p + 1u);
                break;
            }
        }
        ew_w8(ewram, r5 + 7u, val1);
        for (p = t2; ; p += 2u) {
            u32 k = tc1_mem_r8(ewram, rom, romSize, p);
            if (k == 0xFFu) break;
            if (k == id) {
                val2 = tc1_mem_r8(ewram, rom, romSize, p + 1u);
                lockFlag = 0u;
                break;
            }
        }
        ew_w8(ewram, r5 + 0x14u, lockFlag);
        ew_w8(ewram, r5 + 0x0Au, val2);
        ew_w8(ewram, r5 + 0x98u, val2);
        ew_w8(ewram, r5 + 0x0Bu, 0xFFu);
        if (calls != NULL && calls->mugshotSetup != NULL) {
            calls->mugshotSetup(ctx, r4, r5);
        }
        r4 += 3u;
    }
    if (outR4 != NULL) *outR4 = r4;
    return 1u;
}

/*
 * RS 0x0804F850 / BM 0x0804F85C (asm/code_04.s:904) - ScriptCmd_color
 * Copies 0x20-byte palette to 0x03002800 via 0x080009A8.
 * ROM palette base: RS 0x0869F4BC / BM 0x0869F2A4. Returns 1; r4 += 3.
 */
u32 RomGbaTextCmdColorCb(const u8 *ewram, const u8 *rom, u32 romSize,
                         u8 isBlueMoon, u32 r4, u32 r5,
                         const struct RomGbaTextCmdColorCalls *calls, void *ctx, u32 *outR4) {
    u32 sub = tc1_mem_r8(ewram, rom, romSize, r4 + 1u);
    u32 arg = tc1_mem_r8(ewram, rom, romSize, r4 + 2u);
    u32 src;

    if (sub == 0u) {
        u32 base = isBlueMoon ? 0x0869F2A4u : 0x0869F4BCu;
        src = base + (arg << 5);
    } else {
        src = (ewram != NULL && ew_ok(r5 + 0x4Cu + (arg << 2), 4u, 4u))
            ? ew_r32(ewram, r5 + 0x4Cu + (arg << 2))
            : 0u;
    }
    if (calls != NULL && calls->copyByEightWords != NULL) {
        calls->copyByEightWords(ctx, src, 0x03002800u, 0x20u);
    }
    if (outR4 != NULL) *outR4 = r4 + 3u;
    return 1u;
}
