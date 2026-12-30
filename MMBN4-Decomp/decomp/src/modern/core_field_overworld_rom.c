/*
 * cprep102: field and overworld helpers (code_06.s).
 * EWRAM-only, ROM-traced C; every bl / indirect call goes through a callback.
 */
#include "core_ewram_rom.h"

static inline u32 rom_r8_f(const u8 *rom, u32 romSize, u32 gbaAddr) {
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) return 0u;
    off = gbaAddr - 0x08000000u;
    if (off >= romSize) return 0u;
    return rom[off];
}

static inline u32 rom_r16_f(const u8 *rom, u32 romSize, u32 gbaAddr) {
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) return 0u;
    off = gbaAddr - 0x08000000u;
    if (off + 2u > romSize) return 0u;
    return (u32)rom[off] | ((u32)rom[off + 1u] << 8);
}

static inline u32 rom_r32_f(const u8 *rom, u32 romSize, u32 gbaAddr) {
    u32 off;
    if (!rom || gbaAddr < 0x08000000u) return 0u;
    off = gbaAddr - 0x08000000u;
    if (off + 4u > romSize) return 0u;
    return (u32)rom[off] | ((u32)rom[off + 1u] << 8)
         | ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
}

static inline u32 f_read8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u) return rom_r8_f(rom, romSize, addr);
    if (ewram && ew_ok(addr, 1u, 1u)) return ew_r8(ewram, addr);
    return 0u;
}

static inline u32 f_read16(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u) return rom_r16_f(rom, romSize, addr);
    if (ewram && ew_ok(addr, 2u, 2u)) return ew_r16(ewram, addr);
    return 0u;
}

static inline u32 f_read32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u) return rom_r32_f(rom, romSize, addr);
    if (ewram && ew_ok(addr, 4u, 4u)) return ew_r32(ewram, addr);
    return 0u;
}

/*
 * RS 0x0809EE90 / BM 0x0809EE9C (code_06.s)
 * Returns [[sl+0x44]+0x4C] (Z flag set iff 0).
 */
u32 RomGbaToolkitFieldTest4C(const u8 *ewram, u32 slAddr) {
    u32 p44;
    if (!ewram || !ew_ok(slAddr + 0x44u, 4u, 4u)) return 0u;
    p44 = ew_r32(ewram, slAddr + 0x44u);
    if (!ew_ok(p44 + 0x4Cu, 4u, 4u)) return 0u;
    return ew_r32(ewram, p44 + 0x4Cu);
}

/*
 * RS 0x080A0418 / BM 0x080A0424 (code_06.s)
 * Returns 0 if 0x0802D4A8(0x1C) != 0, else 1.
 */
u32 RomGbaHasKeyItem1CCb(const struct RomGbaHasKeyItem1CCalls *calls, void *ctx) {
    if (!calls || !calls->checkKeyItem) return 1u;
    return (calls->checkKeyItem(ctx, 0x1Cu) != 0u) ? 0u : 1u;
}

/*
 * RS 0x080A30EA / BM 0x080A30F6 (code_06.s)
 * Calls OpenCustomDialogue(RS 0x087EDB3C / BM 0x087ED5E0, r0).
 */
void RomGbaShowDialogue7EDB3CCb(u32 r0, u8 isBlueMoon,
                                const struct RomGbaShowDialogueCalls *calls,
                                void *ctx) {
    u32 scriptAddr = isBlueMoon ? 0x087ED5E0u : 0x087EDB3Cu;
    if (!calls || !calls->openCustomDialogue) return;
    calls->openCustomDialogue(ctx, scriptAddr, r0);
}

/*
 * RS 0x080A33CE / BM 0x080A33DA (also RS 0x080A3974/BM 0x080A3980,
 * RS 0x080A4554/BM 0x080A4560, RS 0x080A5172/BM 0x080A517E — identical code).
 * Calls OpenCustomDialogue(0x02036800, r0).
 */
void RomGbaShowDialogueBufferCb(u32 r0,
                                const struct RomGbaShowDialogueCalls *calls,
                                void *ctx) {
    if (!calls || !calls->openCustomDialogue) return;
    calls->openCustomDialogue(ctx, 0x02036800u, r0);
}

/*
 * RS 0x080A348C / BM 0x080A3498 (code_06.s)
 * Returns (GetPositiveSignedRNG() & mask) + base.
 */
u32 RomGbaRandomInRangeCb(u32 mask, u32 base,
                          const struct RomGbaRandomInRangeCalls *calls,
                          void *ctx) {
    u32 r = (calls && calls->getPositiveRng) ? calls->getPositiveRng(ctx) : 0u;
    return (r & mask) + base;
}

/*
 * RS 0x080A3CF4 / BM 0x080A3D00 (code_06.s)
 * Loads word r2 from table (RS 0x080A3D08 / BM 0x080A3D14) and calls
 * 0x08025A20(r0, r1, word, 0).
 */
void RomGbaLoadSpriteByTableA3D08Cb(const u8 *rom, u32 romSize,
                                    u32 r0, u32 r1, u32 r2, u8 isBlueMoon,
                                    const struct RomGbaLoadSpriteByTableA3D08Calls *calls,
                                    void *ctx) {
    u32 tblAddr = isBlueMoon ? 0x080A3D14u : 0x080A3D08u;
    u32 entry;
    if (!rom || !calls || !calls->loadSprite) return;
    entry = rom_r32_f(rom, romSize, tblAddr + (r2 << 2));
    calls->loadSprite(ctx, r0, r1, entry, 0u);
}

/*
 * RS 0x080A3FE8 / BM 0x080A3FF4 (code_06.s)
 * Stores r0 in byte +8 and 0 in byte +9 of roam record 0x02000870.
 * Register outputs: r0 = 0.
 */
u32 RomGbaRoamScriptSelect(u8 *ewram, u32 r0) {
    if (!ewram || !ew_ok(0x02000870u, 0x0Au, 1u)) return 0u;
    ew_w8(ewram, 0x02000870u + 8u, r0);
    ew_w8(ewram, 0x02000870u + 9u, 0u);
    return 0u;
}

/*
 * RS 0x080A3FF8 / BM 0x080A4004 (code_06.s)
 * Fetches script from BN4_ROAM_SETS (RS 0x080A3D68 / BM 0x080A3D74) using
 * [0x02000870+8/+9], resumes at offset +6, loops calling opcode handlers from
 * (RS 0x080A402C / BM 0x080A4038) while they return 0 (beq), saves new offset.
 * Register outputs: r0 = last handler return value (non-zero).
 */
u32 RomGbaRoamScriptRunCb(u8 *ewram, const u8 *rom, u32 romSize,
                          u8 isBlueMoon,
                          const struct RomGbaRoamScriptRunCalls *calls,
                          void *ctx) {
    u32 r5 = 0x02000870u;
    u32 setsTbl = isBlueMoon ? 0x080A3D74u : 0x080A3D68u;
    u32 opsTbl  = isBlueMoon ? 0x080A4038u : 0x080A402Cu;
    u32 setIdx, scrIdx, setPtr, scrBase, r4, res = 0u;
    if (!ewram || !rom || !calls || !calls->indirectFn || !ew_ok(r5, 0x0Au, 2u)) return 0u;
    setIdx = ew_r8(ewram, r5 + 8u);
    scrIdx = ew_r8(ewram, r5 + 9u);
    setPtr = rom_r32_f(rom, romSize, setsTbl + (setIdx << 2));
    scrBase = rom_r32_f(rom, romSize, setPtr + (scrIdx << 3));
    r4 = scrBase + ew_r16(ewram, r5 + 6u);
    do {
        u32 opOff = rom_r16_f(rom, romSize, r4);
        u32 target = rom_r32_f(rom, romSize, opsTbl + opOff);
        res = calls->indirectFn(ctx, target, &r4, r5);
    } while (res == 0u);
    ew_w16(ewram, r5 + 6u, (r4 - scrBase) & 0xFFFFu);
    return res;
}

/*
 * RS 0x080A41B0 / BM 0x080A41BC (code_06.s)
 * Returns bytes +2 and +0xB of roam record 0x02000870 in outR0/outR1.
 */
void RomGbaRoamScriptIds(const u8 *ewram, u32 *outR0, u32 *outR1) {
    if (!ewram || !ew_ok(0x02000870u, 0x0Cu, 1u)) {
        if (outR0) *outR0 = 0u;
        if (outR1) *outR1 = 0u;
        return;
    }
    if (outR0) *outR0 = ew_r8(ewram, 0x02000870u + 2u);
    if (outR1) *outR1 = ew_r8(ewram, 0x02000870u + 0x0Bu);
}

/*
 * RS 0x080A50E4 / BM 0x080A50F0 (code_06.s)
 * Clears [r5+8] (u16), picks random u16 from 4-entry row [r7+5] of table
 * (RS 0x080A47CC / BM 0x080A47D8) via GetRNG() & 3, stores at [r5+0xA].
 */
void RomGbaNpcPickRandomTimerCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 r5, u32 r7, u8 isBlueMoon,
                                const struct RomGbaNpcPickRandomTimerCalls *calls,
                                void *ctx) {
    u32 tblAddr = isBlueMoon ? 0x080A47D8u : 0x080A47CCu;
    u32 rng = 0u, row, off, val;
    if (!ewram || !rom || !ew_ok(r5 + 8u, 4u, 2u)) return;
    ew_w16(ewram, r5 + 8u, 0u);
    if (calls && calls->getRng) rng = calls->getRng(ctx);
    row = f_read8(ewram, rom, romSize, r7 + 5u);
    off = ((rng & 3u) << 1) + (row << 3);
    val = rom_r16_f(rom, romSize, tblAddr + off);
    ew_w16(ewram, r5 + 0x0Au, val);
}

/*
 * RS 0x080A5250 / BM 0x080A525C (code_06.s)
 * Stores 0x080B1DC2() in u32 [r5+0xC].
 */
void RomGbaNpcStoreLookupCb(u8 *ewram, u32 r5,
                            const struct RomGbaNpcStoreLookupCalls *calls,
                            void *ctx) {
    u32 val = 0u;
    if (!ewram || !ew_ok(r5 + 0x0Cu, 4u, 4u)) return;
    if (calls && calls->lookup080B1DC2) val = calls->lookup080B1DC2(ctx);
    ew_w32(ewram, r5 + 0x0Cu, val);
}

/*
 * RS 0x080A56CA / BM 0x080A56D6 (code_06.s)
 * Calls ObjectKind5_Spawn(0x2B, u16[r7]<<16, u16[r7+2]<<16, u16[r7+4]<<16, u8[r7+6])
 * and stores (spawnedObj + 0x60) at [r5+4].
 */
void RomGbaSpawnEffectFromRecordCb(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 r5, u32 r7,
                                   const struct RomGbaSpawnEffectFromRecordCalls *calls,
                                   void *ctx) {
    u32 x, y, z, param, obj = 0u;
    if (!ewram || !ew_ok(r5 + 4u, 4u, 4u)) return;
    x = f_read16(ewram, rom, romSize, r7) << 16;
    y = f_read16(ewram, rom, romSize, r7 + 2u) << 16;
    z = f_read16(ewram, rom, romSize, r7 + 4u) << 16;
    param = f_read8(ewram, rom, romSize, r7 + 6u);
    if (calls && calls->spawnObjectKind5) {
        obj = calls->spawnObjectKind5(ctx, 0x2Bu, x, y, z, param);
    }
    ew_w32(ewram, r5 + 4u, obj + 0x60u);
}

/*
 * RS 0x080A56EE / BM 0x080A56FA (code_06.s)
 * Builds grey RGB555 word (c | c<<5 | c<<10 | 0x8000) from [r5+8] and calls 0x080A6F1A.
 */
void RomGbaNpcSetColourWordCb(const u8 *ewram, u32 r5,
                              const struct RomGbaNpcSetColourWordCalls *calls,
                              void *ctx) {
    u32 c, word;
    if (!ewram || !ew_ok(r5 + 8u, 1u, 1u)) return;
    c = ew_r8(ewram, r5 + 8u);
    word = c | (c << 5) | (c << 10) | 0x8000u;
    if (calls && calls->setColourWord) {
        calls->setColourWord(ctx, word);
    }
}

/* Helper for d-pad direction + B/walk bits shared by normal & override paths of 0x080A66CC */
static u32 field_input_map_dpad(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 slAddr, u32 keys, u8 isBlueMoon) {
    u32 dpad = keys & 0xF0u;
    u32 out = 0u;
    if (dpad != 0u) {
        u32 idx = dpad >> 4;
        u32 tblNorm = isBlueMoon ? 0x080A680Au : 0x080A67FEu;
        u32 tblRev  = isBlueMoon ? 0x080A681Au : 0x080A680Eu;
        u32 tbl = tblNorm;
        if (ew_ok(slAddr + 0x40u, 4u, 4u)) {
            u32 gs = ew_r32(ewram, slAddr + 0x40u);
            if (ew_ok(gs + 4u, 1u, 1u) && ew_r8(ewram, gs + 4u) >= 0x80u) {
                if (ew_ok(0x02000890u + 4u, 1u, 1u) && ew_r8(ewram, 0x02000890u + 4u) != 0u) {
                    tbl = tblRev;
                }
            }
        }
        out |= rom_r8_f(rom, romSize, tbl + idx);
        out |= ((keys & 2u) != 0u) ? 0x20u : 0x10u;
    }
    return out;
}

/*
 * RS 0x080A66CC / BM 0x080A66D8 (code_06.s)
 * Player field input handler: override mode ([0x0200B1F0+0x15]!=0) or normal
 * mode gated by 0x08005B7C, flags 0x1174/0x1176/0x1178, and 0x0802BDA2;
 * A-button panel probe via 0x080276F2; d-pad direction + run/walk bit -> [r5+0x54]
 * and facing [r5+0x10].
 */
void RomGbaPlayerFieldInputCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 slAddr, u32 r5, u8 isBlueMoon,
                              const struct RomGbaPlayerFieldInputCalls *calls,
                              void *ctx) {
    u32 out = 0u;
    if (!ewram || !rom || !ew_ok(r5, 0x56u, 4u) || !ew_ok(0x0200B1F0u, 0x1Cu, 2u)) return;

    if (ew_r8(ewram, 0x0200B1F0u + 0x15u) != 0u) {
        u32 keys;
        ew_w8(ewram, r5 + 0x11u, ew_r8(ewram, r5 + 0x10u));
        keys = ew_r16(ewram, 0x0200B1F0u + 0x1Au);
        out = field_input_map_dpad(ewram, rom, romSize, slAddr, keys, isBlueMoon);
    } else {
        u32 fadeOk = (calls && calls->sub08005B7C) ? calls->sub08005B7C(ctx) : 0u;
        if (fadeOk != 0u) {
            u32 f74 = (calls && calls->testEventFlagHL) ? calls->testEventFlagHL(ctx, 0x11u, 0x74u) : 0u;
            if (f74 != 0u) {
                u32 f76 = calls->testEventFlagHL(ctx, 0x11u, 0x76u);
                if (f76 == 0u) {
                    u32 f78 = calls->testEventFlagHL(ctx, 0x11u, 0x78u);
                    if (f78 == 0u) {
                        u32 busy = (calls->sub0802BDA2) ? calls->sub0802BDA2(ctx) : 0u;
                        if (busy == 0u) {
                            u32 inpPtr, edgeKeys, heldKeys;
                            ew_w8(ewram, r5 + 0x11u, ew_r8(ewram, r5 + 0x10u));
                            if (ew_ok(slAddr + 4u, 4u, 4u)) {
                                inpPtr = ew_r32(ewram, slAddr + 4u);
                                if (ew_ok(inpPtr, 4u, 2u)) {
                                    edgeKeys = ew_r16(ewram, inpPtr + 2u);
                                    if ((edgeKeys & 8u) == 0u) {
                                        if ((edgeKeys & 1u) != 0u) {
                                            u32 dir = ew_r8(ewram, r5 + 0x10u);
                                            u32 probeTbl = isBlueMoon ? 0x080A6964u : 0x080A6958u;
                                            u32 rec = rom_r32_f(rom, romSize, probeTbl + (dir << 2));
                                            u32 px = ew_r32(ewram, r5 + 0x24u) + rom_r32_f(rom, romSize, rec);
                                            u32 py = ew_r32(ewram, r5 + 0x28u) + rom_r32_f(rom, romSize, rec + 4u);
                                            u32 pz = ew_r32(ewram, r5 + 0x2Cu) + rom_r32_f(rom, romSize, rec + 8u);
                                            u32 probeRes = (calls->probePanel) ? calls->probePanel(ctx, px, py, pz) : 0u;
                                            ew_w8(ewram, r5 + 0x0Du, probeRes);
                                            if (ew_ok(slAddr + 0x40u, 4u, 4u)) {
                                                u32 gs = ew_r32(ewram, slAddr + 0x40u);
                                                if (ew_ok(gs + 0x1Bu, 1u, 1u)) ew_w8(ewram, gs + 0x1Bu, 1u);
                                            }
                                        }
                                        heldKeys = ew_r16(ewram, inpPtr);
                                        out = field_input_map_dpad(ewram, rom, romSize, slAddr, heldKeys, isBlueMoon);
                                    }
                                }
                            }
                        }
                    }
                }
            } else {
                out = fadeOk; /* asm keeps r0 from sub_08005B7C when f74==0 */
            }
        }
    }

    ew_w16(ewram, r5 + 0x54u, out);
    if ((out & 0x0Fu) != 0u) {
        ew_w8(ewram, r5 + 0x10u, ((out & 0x0Fu) - 1u) & 0xFFu);
    }
}

/*
 * RS 0x080A6838 / BM 0x080A6844 (code_06.s)
 * Returns u16 [r5+0x54] & 0x10.
 */
u32 RomGbaPlayerKeyBit10(const u8 *ewram, u32 r5) {
    if (!ewram || !ew_ok(r5 + 0x54u, 2u, 2u)) return 0u;
    return ew_r16(ewram, r5 + 0x54u) & 0x10u;
}

/*
 * RS 0x080A6842 / BM 0x080A684E (code_06.s)
 * Returns u16 [r5+0x54] & 0x20.
 */
u32 RomGbaPlayerKeyBit20(const u8 *ewram, u32 r5) {
    if (!ewram || !ew_ok(r5 + 0x54u, 2u, 2u)) return 0u;
    return ew_r16(ewram, r5 + 0x54u) & 0x20u;
}

/*
 * RS 0x080A684C / BM 0x080A6858 (code_06.s)
 * Returns 1 when [r5+0x54] bit 8 is set, [[sl+0x40]+0x1A]+[+0x1B] == 0,
 * 0x0802DA1C(1) == 0, 0x08005B7C() != 0, and 0x0802BDA2() == 0; else 0.
 */
u32 RomGbaPlayerJackInAllowedCb(const u8 *ewram, u32 slAddr, u32 r5,
                                const struct RomGbaPlayerJackInAllowedCalls *calls,
                                void *ctx) {
    u32 gs;
    if (!ewram || !calls || !ew_ok(r5 + 0x54u, 2u, 2u) || !ew_ok(slAddr + 0x40u, 4u, 4u)) return 0u;
    if ((ew_r16(ewram, r5 + 0x54u) & 0x100u) == 0u) return 0u;
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 0x1Au, 2u, 1u)) return 0u;
    if (ew_r8(ewram, gs + 0x1Au) + ew_r8(ewram, gs + 0x1Bu) != 0u) return 0u;
    if (calls->sub0802DA1C && calls->sub0802DA1C(ctx, 1u) != 0u) return 0u;
    if (!calls->sub08005B7C || calls->sub08005B7C(ctx) == 0u) return 0u;
    if (calls->sub0802BDA2 && calls->sub0802BDA2(ctx) != 0u) return 0u;
    return 1u;
}

/*
 * RS 0x080A6882 / BM 0x080A688E (code_06.s)
 * Returns u16 [r5+0x54] & 0x200.
 */
u32 RomGbaPlayerKeyBit200(const u8 *ewram, u32 r5) {
    if (!ewram || !ew_ok(r5 + 0x54u, 2u, 2u)) return 0u;
    return ew_r16(ewram, r5 + 0x54u) & 0x200u;
}

/*
 * RS 0x080A688E / BM 0x080A689A (code_06.s)
 * Returns 0 if flag 0x1177 is set (non-zero), else testEventFlagHL(0x11, 0x76).
 */
u32 RomGbaFieldMenuFlagsBlockedCb(const struct RomGbaFieldMenuFlagsBlockedCalls *calls,
                                  void *ctx) {
    if (!calls || !calls->testEventFlagHL) return 0u;
    if (calls->testEventFlagHL(ctx, 0x11u, 0x77u) != 0u) return 0u;
    return calls->testEventFlagHL(ctx, 0x11u, 0x76u);
}

/*
 * RS 0x080A68A8 / BM 0x080A68B4 (code_06.s)
 * Returns testEventFlagHL(0x11, 0x78) (0 when clear).
 */
u32 RomGbaFieldFlag1178Cb(const struct RomGbaFieldFlag1178Calls *calls, void *ctx) {
    if (!calls || !calls->testEventFlagHL) return 0u;
    return calls->testEventFlagHL(ctx, 0x11u, 0x78u);
}

/*
 * RS 0x080A6910 / BM 0x080A691C (code_06.s)
 * Clears u32 [outAddr] = 0, adds 3 words at offsetsAddr to [r5+0x24/+0x28/+0x2C],
 * and calls CylinderCol_Push (0x0800366C) with those + next 3 words + outAddr.
 */
void RomGbaSpriteDrawAtOffsetCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 offsetsAddr, u32 outAddr, u32 r5,
                                const struct RomGbaSpriteDrawAtOffsetCalls *calls,
                                void *ctx) {
    u32 x, y, z, w3, w4, w5;
    if (!ewram || !ew_ok(r5 + 0x24u, 12u, 4u) || !ew_ok(outAddr, 4u, 4u)) return;
    ew_w32(ewram, outAddr, 0u);
    x  = ew_r32(ewram, r5 + 0x24u) + f_read32(ewram, rom, romSize, offsetsAddr);
    y  = ew_r32(ewram, r5 + 0x28u) + f_read32(ewram, rom, romSize, offsetsAddr + 4u);
    z  = ew_r32(ewram, r5 + 0x2Cu) + f_read32(ewram, rom, romSize, offsetsAddr + 8u);
    w3 = f_read32(ewram, rom, romSize, offsetsAddr + 0x0Cu);
    w4 = f_read32(ewram, rom, romSize, offsetsAddr + 0x10u);
    w5 = f_read32(ewram, rom, romSize, offsetsAddr + 0x14u);
    if (calls && calls->cylinderColPush) {
        calls->cylinderColPush(ctx, x, y, z, w3, w4, w5, outAddr);
    }
}

/*
 * RS 0x080A6B3C / BM 0x080A6B48 (code_06.s)
 * If 0x0802DA1C(1) != 0 or 0x0802BDA2() != 0, clears [r5+7] = 0; else calls
 * handler [tbl + [r5+7]*4] indirectly (tbl = RS 0x080A6B60 / BM 0x080A6B6C).
 */
void RomGbaFieldEventStateStepCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 r5, u8 isBlueMoon,
                                 const struct RomGbaFieldEventStateStepCalls *calls,
                                 void *ctx) {
    u32 tblAddr = isBlueMoon ? 0x080A6B6Cu : 0x080A6B60u;
    if (!ewram || !calls || !ew_ok(r5 + 7u, 1u, 1u)) return;
    if ((calls->sub0802DA1C && calls->sub0802DA1C(ctx, 1u) != 0u)
        || (calls->sub0802BDA2 && calls->sub0802BDA2(ctx) != 0u)) {
        ew_w8(ewram, r5 + 7u, 0u);
        return;
    }
    if (rom && calls->indirectFn) {
        u32 idx = ew_r8(ewram, r5 + 7u);
        u32 target = rom_r32_f(rom, romSize, tblAddr + (idx << 2));
        calls->indirectFn(ctx, target, r5);
    }
}

/*
 * RS 0x080A6B90 / BM 0x080A6B9C (code_06.s)
 * Returns 0 when [r5+9] == 0x14; else falls through to 0x080A6BA2 and returns u8 [0x0200B1F0].
 */
u32 RomGbaFieldStateIs14(const u8 *ewram, u32 r5) {
    if (!ewram || !ew_ok(r5 + 9u, 1u, 1u) || !ew_ok(0x0200B1F0u, 1u, 1u)) return 0u;
    if (ew_r8(ewram, r5 + 9u) == 0x14u) return 0u;
    return ew_r8(ewram, 0x0200B1F0u);
}

/*
 * RS 0x080A6D8C / BM 0x080A6D98 (code_06.s)
 * Stores r0 at [0x0200B1F0+2], ~r0 at [[[sl+0x40]+0x28]+0x15], sets flag (0x11, 0x7A).
 */
void RomGbaFieldSetLockByteCb(u8 *ewram, u32 slAddr, u32 r0,
                              const struct RomGbaFieldSetLockByteCalls *calls,
                              void *ctx) {
    u32 gs, obj;
    if (!ewram || !ew_ok(0x0200B1F0u + 2u, 1u, 1u) || !ew_ok(slAddr + 0x40u, 4u, 4u)) return;
    ew_w8(ewram, 0x0200B1F0u + 2u, r0);
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (ew_ok(gs + 0x28u, 4u, 4u)) {
        obj = ew_r32(ewram, gs + 0x28u);
        if (ew_ok(obj + 0x15u, 1u, 1u)) {
            ew_w8(ewram, obj + 0x15u, (~r0) & 0xFFu);
        }
    }
    if (calls && calls->setEventFlagPair) {
        calls->setEventFlagPair(ctx, 0x11u, 0x7Au);
    }
}

/*
 * RS 0x080A6E4C / BM 0x080A6E58 (code_06.s)
 * Sets [[[sl+0x40]+0x28]+0x17] = 0.
 */
void RomGbaFieldClearByte17(u8 *ewram, u32 slAddr) {
    u32 gs, obj;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) return;
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 0x28u, 4u, 4u)) return;
    obj = ew_r32(ewram, gs + 0x28u);
    if (!ew_ok(obj + 0x17u, 1u, 1u)) return;
    ew_w8(ewram, obj + 0x17u, 0u);
}

/*
 * RS 0x080A6E58 / BM 0x080A6E64 (code_06.s)
 * Sets [[[sl+0x40]+0x28]+0xC] = 1.
 */
void RomGbaFieldSetByte0C(u8 *ewram, u32 slAddr) {
    u32 gs, obj;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) return;
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 0x28u, 4u, 4u)) return;
    obj = ew_r32(ewram, gs + 0x28u);
    if (!ew_ok(obj + 0x0Cu, 1u, 1u)) return;
    ew_w8(ewram, obj + 0x0Cu, 1u);
}

/*
 * RS 0x080A6F5A / BM 0x080A6F66 (code_06.s)
 * ORs 2 into byte 0 of [[sl+0x40]+0x28].
 */
void RomGbaFieldSetBit1(u8 *ewram, u32 slAddr) {
    u32 gs, obj;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) return;
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 0x28u, 4u, 4u)) return;
    obj = ew_r32(ewram, gs + 0x28u);
    if (!ew_ok(obj, 1u, 1u)) return;
    ew_w8(ewram, obj, ew_r8(ewram, obj) | 2u);
}

/*
 * RS 0x080A9040 / BM 0x080A904C (code_06.s)
 * Unless event flag 0x116A is set, clears u8 [0x020093F0] and u32 [0x020093F4].
 */
void RomGbaFieldResetUnlessFlag116ACb(u8 *ewram,
                                      const struct RomGbaFieldResetUnlessFlag116ACalls *calls,
                                      void *ctx) {
    if (!ewram || !calls || !calls->testEventFlagHL || !ew_ok(0x020093F0u, 8u, 4u)) return;
    if (calls->testEventFlagHL(ctx, 0x11u, 0x6Au) == 0u) {
        ew_w8(ewram, 0x020093F0u, 0u);
        ew_w32(ewram, 0x020093F0u + 4u, 0u);
    }
}

/*
 * RS 0x080A90F4 / BM 0x080A9100 (code_06.s)
 * Returns u32 [0x020093F4] (asm leaves result in r7).
 */
u32 RomGbaFieldScriptPointer(const u8 *ewram) {
    if (!ewram || !ew_ok(0x020093F4u, 4u, 4u)) return 0u;
    return ew_r32(ewram, 0x020093F4u);
}
