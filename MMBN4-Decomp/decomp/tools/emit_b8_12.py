#!/usr/bin/env python3
"""Batch 8 task 12: small typed tables in code_09 / code_10 (RS 0x08103E98..0x081121C2), replacing their incrom lines.

Element type and stride of each table come from its reader (ldrb/ldrh/ldrsh/ldr with scaled index):
u8 / u16 / s16 / u32 rows, (x, y) pairs (xy16 / xy8), SubOamMask words, OAM argument triples, a palette-animation
program. Blocks that differ between RS and BM are either split under `.if VERSION_BM` (plain data) or have their
ROM pointers turned into labels. Skipped (no reader found or literal-pool fragments): see SKIP below.
Macros: include/b8_12.inc. Claude, 2026-12-13. Run from decomp/: python3 tools/emit_b8_12.py
"""
from pathlib import Path
import re
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
DELTA = {"code_09": 0xC, "code_10": 0x14}
LABELS = set()
for p in (DECOMP / "asm").glob("*.s"):
    LABELS |= set(re.findall(r"^((?:sub|dat)_[0-9A-F]{8}):", p.read_text(encoding="utf-8"), re.M))


def h(v):
    return f"0x{v:X}"


def runs(vals, minrun):
    """Split vals into ('fill', n, v) and ('lit', [..]) pieces."""
    out, i, lit = [], 0, []
    while i < len(vals):
        j = i
        while j < len(vals) and vals[j] == vals[i]:
            j += 1
        if j - i >= minrun:
            if lit:
                out.append(("lit", lit))
                lit = []
            out.append(("fill", j - i, vals[i]))
        else:
            lit += vals[i:j]
        i = j
    if lit:
        out.append(("lit", lit))
    return out


def rows(vals, macro, size, fmt, per, minrun, comment=None):
    out, idx = [], 0
    for r in runs(vals, minrun):
        if r[0] == "fill":
            out.append(f"    .fill {r[1]}, {size}, {fmt(r[2])}   @ {r[1]} x {fmt(r[2])}")
            idx += r[1]
        else:
            lit = r[1]
            for k in range(0, len(lit), per):
                out.append(f"    {macro} " + ", ".join(fmt(v) for v in lit[k:k + per]) + f"   @ {idx + k}")
            idx += len(lit)
    return out


def u8(per):
    return lambda b: rows(list(b), "u8_row", 1, h, per, 8)


def u16(per=8):
    return lambda b: rows(list(struct.unpack(f"<{len(b) // 2}H", b)), "u16_row", 2, h, per, 6)


def s16(per=8):
    return lambda b: rows(list(struct.unpack(f"<{len(b) // 2}h", b)), "s16_row", 2, str, per, 6)


def u32(per=4):
    return lambda b: rows(list(struct.unpack(f"<{len(b) // 4}I", b)), "u32_row", 4, h, per, 4)


def xy16(signed):
    def g(b):
        v = struct.unpack(f"<{len(b) // 2}{'h' if signed else 'H'}", b)
        return [f"    xy16 {v[i]}, {v[i + 1]}   @ {i // 2}" for i in range(0, len(v), 2)]
    return g


def xy8(b):
    return [f"    xy8 {h(b[i])}, {h(b[i + 1])}   @ {i // 2}" for i in range(0, len(b), 2)]


def oam(b):
    out = []
    for i in range(0, len(b), 8):
        a0, a1, a2, z = struct.unpack_from("<4H", b, i)
        assert z == 0
        out.append(f"    oam_arg {h(a0)}, {h(a1)}, {h(a2)}   @ {i // 8}")
    return out


def word(w):
    if w == 0:
        return "0"
    if B <= w < B + 0x2000000:
        if w & 1 and f"sub_{w - 1:08X}" in LABELS:
            return f"sub_{w - 1:08X}"
        if w >= B + 0x600000:
            return f"dat_{w:08X}"
        if f"dat_{w:08X}" in LABELS:
            return f"dat_{w:08X}"
        raise KeyError(hex(w))
    return h(w)


def ptrs(b):
    w = struct.unpack(f"<{len(b) // 4}I", b)
    return ["    u32_row " + ", ".join(word(x) for x in w[i:i + 4]) + f"   @ {i}" for i in range(0, len(w), 4)]


def ptr_pairs(b):
    w = struct.unpack(f"<{len(b) // 4}I", b)
    return [f"    u32_row {word(w[i])}, {h(w[i + 1])}   @ {i // 2}" for i in range(0, len(w), 2)]


def fx(v):
    v = struct.unpack("<i", struct.pack("<I", v))[0]
    assert v % 0x10000 == 0
    return str(v // 0x10000)


def fx_xyz(b):
    x, y, z = struct.unpack("<3I", b)
    return [f"    fx_xyz {fx(x)}, {fx(y)}, {fx(z)}"]


def fx_obj(b):
    x, y, z, p, lo, hi = struct.unpack("<4I2H", b[:20])
    out = [f"    fx_obj20 {fx(x)}, {fx(y)}, {fx(z)}, {word(p)}, {h(lo)}, {h(hi)}"]
    if len(b) > 20:
        out += fx_xyz(b[20:])
    return out


def pal_prog(b):
    dst = struct.unpack_from("<I", b, 4)[0]
    assert struct.unpack_from("<I", b, 0)[0] == 0 and struct.unpack_from("<I", b, 44)[0] == 1
    out = [f"    pal_head {h(dst)}, " + ", ".join(h(x) for x in b[8:12])]
    for i in range(12, 44, 8):
        c, f = struct.unpack_from("<2I", b, i)
        out.append(f"    pal_step {h(c)}, {h(f)}")
    out.append("    .4byte 1   @ end")
    return out


def cat(*gs):
    """Concatenate generators over consecutive slices: cat((size, gen), ...)."""
    def g(b):
        out, o = [], 0
        for n, gen in gs:
            out += gen(b[o:o + n])
            o += n
        assert o == len(b)
        return out
    return g


# (segment, RS address, size, mode, generator, label comment)
# mode: "same" bytes equal in BM; "split" differ, emitted under .if VERSION_BM; "ptr" differ only in pointer words.
S = [
    ("code_09", 0x08103E98, 44, "same", u32(), "eleven 0xF0 words"),
    ("code_09", 0x08103F70, 32, "same", u16(), "u16 sprite-attr offsets, 2 x 8"),
    ("code_09", 0x08103FA0, 32, "same", xy16(True), "(x, y) pairs read by sub_08103F90 via ldrsh (verified)"),
    ("code_09", 0x08103FC0, 32, "split", xy16(False), "(x, y) pairs for sub_08103F90; x differs per version"),
    ("code_09", 0x08103FE0, 28, "same", xy16(True), "(x, y) pairs for sub_08103F90"),
    ("code_09", 0x08104108, 31, "same", u8(16), "plate palette bytes (BN4_PLATE_PALETTES)"),
    ("code_09", 0x08104127, 31, "same", u8(16), "plate sheet bytes (BN4_PLATE_SHEETS)"),
    ("code_09", 0x08104150, 28, "same", u8(14), "tail of BN4_PLATE_SPECIAL"),
    ("code_09", 0x0810426C, 32, "same", u8(4), "flip flags, 4 per row (SpriteObj_SetFlip index [r5+0xC]*4+[r5+0xD])"),
    ("code_09", 0x0810430C, 34, "same", u16(), "u16 sprite-attr offsets (ldrh [r1, r6*2])"),
    ("code_09", 0x0810432E, 17, "same", u8(17), "u8 per plate index"),
    ("code_09", 0x0810433F, 35, "same", u8(16), "BN4_PLATE_SPRITES"),
    ("code_09", 0x08104362, 34, "same", u8(17), "u8 per plate index"),
    ("code_09", 0x08104384, 36, "same", u8(18), "u8 per plate index"),
    ("code_09", 0x08104788, 16, "same", u8(4), "4-byte records indexed by [r5+5]"),
    ("code_09", 0x081049B0, 60, "same", s16(6), "s16 sprite offsets, 5 groups of 6 (tentative grouping)"),
    ("code_09", 0x08104D6C, 24, "same", s16(6), "s16 sprite offsets"),
    ("code_09", 0x08104F68, 16, "same", xy16(True), "(x, y) pairs, ldrsh by [r5+4]*4"),
    ("code_09", 0x0810540C, 20, "same", s16(10), "s16 values (ldrh [r1, r0])"),
    ("code_09", 0x081054CC, 32, "same", u8(16), "u8 table"),
    ("code_09", 0x081057F0, 8, "same", u8(8), "u8 table (ldrb [r1, r0])"),
    ("code_09", 0x08105AE0, 8, "same", xy16(True), "(x, y) pairs, ldrsh by [r5+4]*4"),
    ("code_09", 0x081064DC, 34, "same", u8(17), "u8 table"),
    ("code_09", 0x081064FE, 34, "same", u8(17), "u8 table (zeros)"),
    ("code_09", 0x081066E4, 20, "same", u32(), "SubOamMask words + one more"),
    ("code_09", 0x08106A24, 16, "same", u32(), "SubOamMask words (SpriteObj_SetSubOamMask)"),
    ("code_09", 0x08106C30, 8, "same", u32(2), "two EWRAM addresses (ldr [r0, r1])"),
    ("code_09", 0x08106D9C, 20, "same", u32(), "SubOamMask words + one more"),
    ("code_09", 0x08106DB4, 12, "same", u16(), "u16 (ldrh [r0, r1*2] -> [r7+8])"),
    ("code_09", 0x08106DC4, 12, "same", u16(), "u16 (ldrh [r0, r1*2] -> [r7+0xE])"),
    ("code_09", 0x08106EF8, 40, "same", u32(), "SubOamMask words (SpriteObj_SetSubOamMask)"),
    ("code_09", 0x081070D0, 8, "same", u32(2), "SubOamMask words"),
    ("code_09", 0x081072B0, 24, "same", s16(6), "s16 sprite offsets"),
    ("code_09", 0x08107468, 8, "same", u8(8), "u8 table"),
    ("code_09", 0x08107484, 16, "same", u8(16), "count 0x0D + 12 ids"),
    ("code_09", 0x081075E8, 16, "same", u16(), "u16 (ldrh [r1, r2])"),
    ("code_09", 0x081075F8, 16, "same", u16(), "u16 (ldrb/ldrh by [r5+4]*2)"),
    ("code_09", 0x08107658, 16, "same", u16(), "u16 limits (ldrh [r0, r2])"),
    ("code_09", 0x0810773C, 24, "same", u8(8), "u8 table (ldrb [r0, r1])"),
    ("code_09", 0x08107844, 12, "same", u16(), "u16 (ldrh [r1, r2])"),
    ("code_09", 0x08107850, 20, "same", xy16(False), "(x, y) pairs stored as one word to [r7+0xC]"),
    ("code_09", 0x0810798C, 56, "same", oam, "OAM argument triples for sub_08025C84 (7 records)"),
    ("code_09", 0x081079E4, 72, "same", oam, "OAM argument triples (9 records)"),
    ("code_09", 0x08107A4C, 40, "same", oam, "OAM argument triples (5 records)"),
    ("code_09", 0x08107A94, 64, "same", oam, "OAM argument triples (8 records)"),
    ("code_09", 0x08107B04, 104, "same", oam, "OAM argument triples (13 records)"),
    ("code_09", 0x08107BF8, 16, "same", u16(), "u16 (ldrh [r0, r1*2])"),
    ("code_09", 0x08107C44, 8, "same", u8(8), "u8 (ldrb [r1, r0])"),
    ("code_09", 0x08107D30, 12, "same", u32(3), "words (ldr [r4, r3])"),
    ("code_09", 0x08107F30, 40, "same", u32(), "SubOamMask words (SpriteObj_SetSubOamMask)"),
    ("code_09", 0x08107F88, 16, "same", u16(), "u16 colours for SpriteObj_SetFlashColor"),
    ("code_09", 0x08107FE0, 8, "ptr", ptrs, "state-function table head"),
    ("code_09", 0x08108058, 8, "same", xy8, "(x, y) byte pairs by [r6+0xD]*2"),
    ("code_09", 0x081082F0, 8, "same", xy8, "(x, y) byte pairs by [r6+0xD]*2"),
    ("code_09", 0x081083B4, 8, "same", xy8, "(x, y) byte pairs by [r6+0xD]*2"),
    ("code_09", 0x081086CC, 8, "same", xy8, "(x, y) byte pairs by [r6+0xD]*2"),
    ("code_09", 0x08108824, 12, "same", u32(3), "words (ldr [r7, r1])"),
    ("code_09", 0x08108A18, 8, "same", xy8, "(x, y) byte pairs by [r6+0xD]*2"),
    ("code_09", 0x08108A40, 32, "same", u16(), "u16 colours for SpriteObj_SetFlashColor"),
    ("code_09", 0x08108AF4, 8, "same", u32(2), "SubOamMask words"),
    ("code_09", 0x08108D8C, 8, "same", xy8, "(x, y) byte pairs by [r6+0xD]*2"),
    ("code_09", 0x08109140, 30, "same", u16(), "u16 (ldrh [r1, r0])"),
    ("code_09", 0x0810915E, 18, "same", u8(3), "u8 table"),
    ("code_09", 0x08109590, 12, "same", u32(), "SubOamMask words"),
    ("code_09", 0x081095B0, 32, "same", u8(16), "u8 table (ldrb -> [r7+0x15])"),
    ("code_09", 0x08109AA0, 24, "same", u8(8), "u8 table (ldrb [r0, r1])"),
    ("code_09", 0x08109C24, 8, "same", u16(), "u16 (ldrh [r1, r0])"),
    ("code_10", 0x0810A29C, 12, "same", u32(), "SubOamMask words"),
    ("code_10", 0x0810A2A8, 32, "same", u8(16), "u8 table"),
    ("code_10", 0x0810A950, 12, "same", u8(4), "4-byte rows (ldrb [r2 + idx*4, r0])"),
    ("code_10", 0x0810A960, 16, "same", u16(), "sound-effect ids (ldrh -> PlaySoundEffect)"),
    ("code_10", 0x0810AB54, 12, "same", u32(), "SubOamMask words"),
    ("code_10", 0x0810AB60, 32, "same", u8(16), "u8 table"),
    ("code_10", 0x0810ADFC, 16, "same", u32(), "words (ldr [r0, r2] -> [r7+8])"),
    ("code_10", 0x0810AE0C, 8, "same", u16(), "u16 (ldrh [r0, r1*2] -> [r7+0xE])"),
    ("code_10", 0x0810AFC0, 12, "same", u32(3), "words (ldr [r0, r4*4] -> [r7+0xC])"),
    ("code_10", 0x0810B3E8, 20, "same", u32(5), "words (ldr [r0, r6*4] -> [r7+8])"),
    ("code_10", 0x0810B400, 20, "same", xy16(False), "(x, y) pairs by [r6]*4"),
    ("code_10", 0x0810B418, 8, "split", u8(8), "u8 table (ldrb [r1, r6]); byte 2 differs per version"),
    ("code_10", 0x0810B4C8, 8, "same", u32(2), "words (ldr -> [r7+0xC])"),
    ("code_10", 0x0810B538, 8, "same", u32(2), "EWRAM addresses (ldr [r0, r3*4])"),
    ("code_10", 0x0810B5E0, 8, "same", u32(2), "words (ldr -> [r7+0xC])"),
    ("code_10", 0x0810B6C4, 12, "same", u32(), "SubOamMask words"),
    ("code_10", 0x0810B6E4, 32, "same", u8(16), "u8 table"),
    ("code_10", 0x0810B8A4, 12, "same", u32(), "SubOamMask words"),
    ("code_10", 0x0810B8B8, 12, "same", u16(), "u16 (ldrh [r1, r0])"),
    ("code_10", 0x0810B8D4, 30, "same", u8(15), "u8 table (continues the rows before it)"),
    ("code_10", 0x0810B8F2, 32, "same", u8(16), "u8 table"),
    ("code_10", 0x0810BAFC, 8, "same", u32(2), "SubOamMask words"),
    ("code_10", 0x0810BD6C, 16, "same", u32(), "SubOamMask words"),
    ("code_10", 0x0810BDCC, 12, "same", u16(), "u16"),
    ("code_10", 0x0810BED4, 40, "same", u16(10), "u16 offsets (tentative)"),
    ("code_10", 0x0810BF04, 8, "same", u8(8), "u8 (ldrb [r2, r3])"),
    ("code_10", 0x0810C0FC, 16, "same", u16(), "u16 (ldrh [r0, r4*2])"),
    ("code_10", 0x0810C18C, 32, "same", u8(16), "u8 table"),
    ("code_10", 0x0810C1AC, 8, "same", u8(8), "u8 table"),
    ("code_10", 0x0810C1B4, 32, "same", u8(16), "u8 table"),
    ("code_10", 0x0810C1D4, 32, "same", u8(16), "u8 table"),
    ("code_10", 0x0810C2B0, 16, "same", u8(8), "u8 (ldrb [r1, r0])"),
    ("code_10", 0x0810C454, 16, "same", u16(), "u16 (ldrh [r0, r4*2])"),
    ("code_10", 0x0810C4C0, 8, "same", u8(8), "u8 (ldrb [r1, r2])"),
    ("code_10", 0x0810CDD4, 44, "same", cat((28, xy16(True)), (8, u8(8)), (8, u16(4))), "(x, y) pairs, then 8 u8 and 4 u16 (tentative)"),
    ("code_10", 0x0810CFD4, 8, "same", xy16(False), "(x, y) pairs by [r5+4]*4"),
    ("code_10", 0x0810D2D8, 12, "same", u8(6), "6-byte records indexed by [r5+4]"),
    ("code_10", 0x0810D3A8, 8, "ptr", ptrs, "state-function table head"),
    ("code_10", 0x0810D40C, 12, "same", u32(3), "words (ldr -> [r7+8])"),
    ("code_10", 0x0810D4FC, 12, "same", u8(4), "4-byte records (bytes +0, +1, +3 read)"),
    ("code_10", 0x0810D5C0, 12, "same", u16(), "u16 (ldrh [r0, r1*2])"),
    ("code_10", 0x0810D604, 8, "same", u8(8), "u8 (ldrb [r1, r0])"),
    ("code_10", 0x0810D6E0, 12, "same", u32(3), "words (ldr [r4, r3])"),
    ("code_10", 0x0810D8B4, 40, "same", u32(), "SubOamMask words"),
    ("code_10", 0x0810D9B8, 8, "same", u32(2), "SubOamMask words"),
    ("code_10", 0x0810DA94, 12, "same", u16(), "u16 (ldrh [r0, r1*2])"),
    ("code_10", 0x0810DAA0, 24, "same", xy16(False), "(x, y) pairs by [r6]*4"),
    ("code_10", 0x0810DAF8, 24, "same", u16(2), "u16 (ldrh [r2, r1])"),
    ("code_10", 0x0810DD4C, 28, "same", u16(), "u16 (ldrh [r2, r0])"),
    ("code_10", 0x0810DE5C, 52, "same", xy16(False), "(x, y) pairs by index*4"),
    ("code_10", 0x0810DE90, 16, "same", u8(16), "count 0x0D + 12 ids"),
    ("code_10", 0x0810DFC0, 32, "same", u8(16), "u8 table"),
    ("code_10", 0x0810E1F4, 44, "same", xy16(False), "(x, y) pairs by index*4"),
    ("code_10", 0x0810E220, 11, "same", u8(11), "u8 ids 0x16..0x20"),
    ("code_10", 0x0810E22B, 13, "same", u8(13), "u8 table (ldrb [r0, r2])"),
    ("code_10", 0x0810E238, 10, "same", u8(5), "5-byte records indexed by [r5+4]"),
    ("code_10", 0x0810E344, 28, "same", u16(), "u16 (tentative)"),
    ("code_10", 0x0810E41C, 52, "same", xy16(False), "(x, y) pairs by index*4"),
    ("code_10", 0x0810E450, 13, "same", u8(13), "u8 table"),
    ("code_10", 0x0810E45D, 15, "same", u8(15), "u8 table"),
    ("code_10", 0x0810E5A0, 12, "same", u32(), "SubOamMask words"),
    ("code_10", 0x0810E5AC, 32, "same", u8(16), "u8 table"),
    ("code_10", 0x0810E848, 44, "same", xy16(False), "(x, y) pairs by index*4"),
    ("code_10", 0x0810E874, 11, "same", u8(11), "u8 ids 0x16..0x20"),
    ("code_10", 0x0810E87F, 13, "same", u8(13), "u8 table"),
    ("code_10", 0x0810EA24, 44, "same", u32(), "SubOamMask words (ldr [r0, r2*4])"),
    ("code_10", 0x0810EA50, 44, "same", xy16(False), "(x, y) pairs by index*4"),
    ("code_10", 0x0810EA7C, 11, "same", u8(11), "u8 ids 0x16..0x20"),
    ("code_10", 0x0810EA87, 13, "same", u8(13), "u8 table"),
    ("code_10", 0x0810EB0C, 12, "same", u32(3), "words (ldr -> [r7+8])"),
    ("code_10", 0x0810EC98, 24, "ptr", ptr_pairs, "(data pointer, value) pairs"),
    ("code_10", 0x0810ECB4, 12, "same", u8(12), "u8 table (ldrb [r1, r7])"),
    ("code_10", 0x0810ECC4, 20, "same", xy8, "(x, y) byte pairs by index*2"),
    ("code_10", 0x0810ED6C, 32, "ptr", fx_obj, "fx_obj20 record + start of the next"),
    ("code_10", 0x0810EF7C, 12, "same", fx_xyz, "fixed-point x, y, z"),
    ("code_10", 0x0810F050, 20, "ptr", fx_obj, "fx_obj20 record"),
    ("code_10", 0x0810F6E4, 12, "same", fx_xyz, "fixed-point x, y, z"),
    ("code_10", 0x0810F8A0, 12, "same", fx_xyz, "fixed-point x, y, z"),
    ("code_10", 0x0810FC68, 60, "same", u8(60), "u8 table (ones)"),
    ("code_10", 0x0810FD00, 48, "same", pal_prog, "palette-animation program (tentative)"),
    ("code_10", 0x0810FD30, 48, "same", pal_prog, "palette-animation program (tentative)"),
    ("code_10", 0x0810FE04, 8, "same", u32(2), "words (ldr [r2, r3])"),
    ("code_10", 0x0810FE24, 8, "same", u8(4), "4-byte records by [r5+0xC]"),
    ("code_10", 0x0810FEC4, 12, "same", fx_xyz, "fixed-point x, y, z"),
    ("code_10", 0x081100B8, 26, "same", u8(13), "two rows of 13 (ldrb [r3], [r3+0xD])"),
]
SKIP = [0x081052FA, 0x08105348, 0x0810539E, 0x0810572C, 0x08106B9E, 0x08106DD4, 0x08106F46, 0x081099AC,
        0x08109B12, 0x0810B4B8, 0x0810B5D2, 0x0810C574, 0x0810C914, 0x0810C9BA, 0x0810DACC, 0x0810E1DC,
        0x0810E312, 0x0810E0C0, 0x08104A9C, 0x08111B9C, 0x081121B8]


def main():
    total = 0
    for seg, addr, size, mode, gen, note in S:
        off = addr - B
        d = DELTA[seg]
        path = DECOMP / f"asm/{seg}.s"
        text = path.read_text(encoding="utf-8")
        line = f"    incrom 0x{off:X}, 0x{size:X}\n"
        if text.count(line) != 1:
            print(f"{seg} 0x{addr:08X}: already done")
            continue
        r, m = rs[off:off + size], bm[off + d:off + d + size]
        try:
            if mode == "same":
                assert r == m, hex(addr)
                lines = gen(r)
            elif mode == "split":
                assert r != m
                lines = ["    .if VERSION_BM"] + gen(m) + ["    .else"] + gen(r) + ["    .endif"]
            else:
                # differing words must be pointers into the ROM (the shift is applied by the linker via labels)
                assert all(r[i:i + 4] == m[i:i + 4] or B <= struct.unpack_from("<I", r, i)[0] < B + 0x2000000
                           for i in range(0, size - size % 4, 4)), hex(addr)
                lines = gen(r)
        except KeyError as e:
            print(f"{seg} 0x{addr:08X}: skipped, no label for {e}")
            continue
        lines.insert(0, f"    @ {note}")
        text = text.replace(line, "\n".join(lines) + "\n", 1)
        path.write_text(text, encoding="utf-8", newline="\n")
        total += size
        print(f"{seg} 0x{addr:08X}: {size} B")
    print("total", total)


if __name__ == "__main__":
    main()
