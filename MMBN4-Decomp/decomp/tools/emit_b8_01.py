#!/usr/bin/env python3
"""Batch 8 task 1: small typed tables, strings and pool words in code_00..code_02 (RS 0x08000548..0x0802430C).

Each fragment is a former `incrom`. The element width and row length come from the reading routine
(ldrb/ldrsb/ldrh/ldr with the scaled index), noted per table; meanings marked "tentative" are not traced.
Pointer words become `dat_XXXXXXXX` labels; every fragment is checked equal in Red Sun and Blue Moon
at the segment delta (so no pointer into a shifted segment can occur). Interior labels that the rest of
the source already references (`.4byte dat_...` into the middle of a fragment) are defined at their place.
Skipped (listed in the report): tilemaps, tile data, palettes, zero fill without a reader, unread blobs.
Macros: include/b8_01.inc. Idempotent. Run from decomp/: python3 tools/emit_b8_01.py
Claude, 2026-12-13.
"""
from pathlib import Path
import re
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
texts = {}
delta = {}
for _n in ("code_00", "code_01", "code_02"):
    _t = (DECOMP / f"asm/{_n}.s").read_text(encoding="utf-8")
    texts[_n] = _t
    delta[_n] = int(re.search(r"\.set SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", _t).group(1), 16)
ALL = lambda: "\n".join(texts.values())


def segof(off):
    return "code_00" if off < 0x1002A else "code_01" if off < 0x20D6C else "code_02"


def h(v, w=None):
    return f"0x{v:X}" if w is None else f"0x{v:0{w}X}"


def lab(v):
    return f"dat_{v:08X}" if B <= v < B + 0x2000000 else f"0x{v:08X}"


def sgn(v):
    return v - 256 if v >= 128 else v


def typed(fmt, row):
    """Generator of lines for an array: fmt in B b H I W (W = words, ROM pointers as labels)."""
    def gen(data, base):
        if fmt in "Bb":
            vals = list(data)
        elif fmt == "H":
            vals = list(struct.unpack(f"<{len(data) // 2}H", data))
        else:
            vals = list(struct.unpack(f"<{len(data) // 4}I", data))
        name = {"B": "byte_row", "b": "byte_row", "H": "half_row", "I": "word_row", "W": "word_row"}[fmt]
        out = []
        for i in range(0, len(vals), row):
            chunk = vals[i:i + row]
            if fmt == "b":
                s = ", ".join(str(sgn(v)) for v in chunk)
            elif fmt == "W":
                s = ", ".join(lab(v) for v in chunk)
            elif fmt == "B":
                s = ", ".join(h(v) for v in chunk)
            else:
                s = ", ".join(h(v) for v in chunk)
            out.append(f"    {name} {s}")
        return out
    return gen


def steps(data, base):
    assert len(data) % 3 == 0
    return [f"    step_rec {sgn(data[i])}, {sgn(data[i + 1])}, {data[i + 2]}" for i in range(0, len(data), 3)]


BMD = b""


def wv(data, bmd, i):
    """Word i of a fragment as one source line: a label/constant, or ptr_v when Blue Moon differs."""
    r = struct.unpack_from("<I", data, 4 * i)[0]
    b = struct.unpack_from("<I", bmd, 4 * i)[0]
    if r == b:
        return f"    .4byte {lab(r)}"
    return f"    ptr_v 0x{r:08X}, 0x{b:08X}"


def dmaq(extra=0):
    def gen(data, base):
        out = []
        n = (len(data) - extra) // 12
        for i in range(n):
            s, d, l = struct.unpack_from("<3I", data, 12 * i)
            out.append(wv(data, BMD, 3 * i) + "   @ source")
            out.append(f"    .4byte {lab(d)}, {h(l)}   @ destination, length")
        if extra:
            out.append("    .4byte " + ", ".join(h(v) for v in struct.unpack_from(f"<{extra // 4}I", data, 12 * n)))
        return out
    return gen


def dmaq_list(data, base):
    out = []
    i = 0
    while True:
        s = struct.unpack_from("<I", data, i)[0]
        if s == 0:
            out.append("    .4byte 0   @ list end")
            i += 4
            break
        s, d, l = struct.unpack_from("<3I", data, i)
        out.append(wv(data, BMD, i // 4) + "   @ source")
        out.append(f"    .4byte {lab(d)}, {h(l)}   @ destination, length")
        i += 12
    assert i == len(data)
    return out


def dma_tail(data, base):
    d, c, s = struct.unpack("<3I", data)
    return [f"    dma_desc {lab(d)}, {h(c, 8)}, {s}   @ zero source word (tentative: list tail)"]


def ascii_str(b):
    out = ""
    for c in b:
        if c == 10:
            out += "\\n"
        elif c == 0x22 or c == 0x5C:
            out += "\\" + chr(c)
        else:
            assert 0x20 <= c < 0x7F, c
            out += chr(c)
    return out


def fmt_strings(data, base):
    # 0x08031E8: 5 records {u16 0x001B, "X%02x", NUL}
    assert len(data) == 40
    out = []
    for i in range(5):
        r = data[8 * i:8 * i + 8]
        assert r[:2] == b"\x1b\x00" and r[-1] == 0
        out.append(f"    .hword 0x001B")
        out.append(f'    .asciz "{ascii_str(r[2:-1])}"')
    return out


def hexchars(data, base):
    assert data[:16] == b"0123456789ABCDEF" and data[16:] == bytes(4)
    return ['    .ascii "0123456789ABCDEF"', "    .fill 4, 1, 0"]


def fmtchars(data, base):
    assert data.endswith(b"\0") and len(data) == 20
    return [f'    .ascii "{ascii_str(data[:-1])}"', "    .byte 0"]


def uncomp(data, base):
    # ptr to the u16 after it, u16 0x16, "UNCOMP\n%8x", pad
    assert struct.unpack_from("<I", data)[0] == base + 4
    assert data[4:6] == b"\x16\x00" and data[6:17] == b"UNCOMP\n%8x\0" and data[17:] == bytes(3)
    return [f"    .4byte dat_{base + 4:08X}", f"    .global dat_{base + 4:08X}", f"dat_{base + 4:08X}:",
            "    .hword 0x0016", '    .asciz "UNCOMP\\n%8x"', "    .fill 3, 1, 0"]


def dbg_strings(data, base):
    out = []
    i = 0
    first = True
    while i < len(data):
        if data[i:] == bytes(len(data) - i):
            out.append(f"    .fill {len(data) - i}, 1, 0")
            break
        end = data.index(0, i + 2)
        if not first:
            out += [f"    .global dat_{base + i:08X}", f"dat_{base + i:08X}:"]
        out.append(f"    .byte {h(data[i])}, {h(data[i + 1])}")
        out.append(f'    .asciz "{ascii_str(data[i + 2:end])}"')
        first = False
        i = end + 1
    return out


def fmt_selfptr_words(data, base):
    # ptr to the words after it, then two words
    assert struct.unpack_from("<I", data)[0] == base + 4
    a, b = struct.unpack_from("<2I", data, 4)
    return [f"    .4byte dat_{base + 4:08X}", f"    .global dat_{base + 4:08X}", f"dat_{base + 4:08X}:",
            f"    word_row {h(a)}, {h(b)}"]


def star_flags(data, base):
    r = struct.unpack("<7H", data)
    b = struct.unpack("<7H", BMD)
    assert r[-1] == 0 and b[-1] == 0
    return ["    .if VERSION_BM", "    half_row " + ", ".join(h(v) for v in b), "    .else",
            "    half_row " + ", ".join(h(v) for v in r), "    .endif"]


def zeros(data, base):
    assert not any(data)
    return [f"    .fill {len(data)}, 1, 0"]


# (address, size, generator, comment). Reader notes are in the comments.
SPECS = [
    (0x08001AE0, 24, typed("B", 2), "12 (w, h) byte pairs: ldrb [r,0] and [r,1] scale the two sizes (tentative meaning)"),
    (0x08002C7C, 20, uncomp, "debug string record for the LZ77 decompress error print (tentative)"),
    (0x080031B8, 12, typed("W", 3), "BN4_OBJECT_KINDS: [kind-group][kind] -> handler table, three words; middle one is BN4_T1_TYPES"),
    (0x080031E8, 40, fmt_strings, "5 format strings ('P', 'E', 'M', 'S', 'F' + %02x), 8 B each, interior pointer dat_08003208"),
    (0x08003268, 16, zeros, "struct template read by ldr [r7], [r7,8], [r7,4], [r7,0xc]: all zero"),
    (0x080046F4, 20, fmtchars, "debug-print conversion characters, searched with ldrb until NUL; index picks the handler"),
    (0x08004914, 20, hexchars, "hex digit characters, indexed by nibble (ldrb [r6, r3])"),
    (0x08004B7C, 12, typed("I", 3), "3 words read by ldr [r1], [r1,4], [r1,8] (tentative: initial fixed-point values)"),
    (0x08005D74, 36, typed("H", 9), "18 u16 (ldrh [r1, r2*2], r2 = [r5+0xD]); y positions (tentative)"),
    (0x08006A84, 12, dma_tail, ""),
    (0x08007510, 8, typed("B", 8), "BN4_MODE_SONGS: song id per mode (ldrb [r1, r0])"),
    (0x08008144, 24, typed("B", 12), "two 12-entry byte rows (ldrb [r2 + row, r0])"),
    (0x0800833C, 36, typed("I", 3), "3 rows of 3 ascending u32 thresholds (ldr loop, up to 3 per row, row offset in r1)"),
    (0x08008360, 12, typed("B", 4), "3 rows of 4 bytes (ldrb [r7 + row, r2])"),
    (0x0800840C, 24, typed("B", 12), "22 u8 keys searched with ldrb until a match (cmp r0, #0x16), 2 pad bytes"),
    (0x08008524, 16, typed("B", 16), "ldrb [r1, r0] (OAM/tile offsets, step 4)"),
    (0x08008548, 16, typed("B", 16), "ldrb [r1, r0] (OAM/tile offsets, step 4)"),
    (0x0800947A, 16, typed("B", 16), "ldrb [r6, r0]: 16 x offset ramp (signed -5..30..-5)"),
    (0x08009546, 16, typed("B", 16), "ldrb [r6, r0]: 16 x offset ramp (same as 0x0800947A)"),
    (0x08009A30, 8, typed("B", 8), "ldrb [r6, r0]: per-index flag"),
    (0x0800ACDC, 24, steps, "8 step records {dx, dy (ldrsb), extra (ldrb)}"),
    (0x0800B218, 24, steps, "8 step records {dx, dy (ldrsb), extra (ldrb)}"),
    (0x0800B444, 8, typed("B", 8), "ldrb [r0, r1]"),
    (0x0800B540, 16, typed("b", 2), "8 signed (dx, dy) pairs (ldrsb [r2], [r2,1])"),
    (0x0800B9E4, 26, typed("b", 2), "13 signed (dx, dy) pairs (ldrsb [r2], [r2,1])"),
    (0x0800BB40, 16, typed("B", 16), "ldrb [r1, r0]: triangle wave 4..31..4, shifted << 10 and passed to sub_08002F22"),
    (0x0800D094, 16, typed("H", 8), "8 u16 ids 0x8C..0x93 (ldrh [r0, r1*2]) passed to sub_0800D406"),
    (0x0800DBD8, 12, typed("B", 12), "ldrb [r3, r2]"),
    (0x0800DC0C, 12, typed("B", 12), "ldrb [r1, r0]"),
    (0x0800DC48, 12, typed("B", 12), "ldrb [r1, r0]"),
    (0x0800DC7C, 12, typed("B", 12), "ldrb [r1, r0]"),
    (0x0800DE48, 16, typed("B", 16), "13 u8 + 3 pad (ldrb [r1, r0])"),
    (0x0800DE70, 26, typed("H", 13), "13 u16 (ldrh [r1, r0*2], stored to [r5+0x2C])"),
    (0x0800DF08, 26, typed("H", 13), "13 u16 (ldrh [r1, r0], stored to [r5+0x24] and [r5+0x26])"),
    (0x0800DF64, 26, typed("H", 13), "13 u16 (ldrh [r1, r0*2], multiplied by 100)"),
    (0x0800DFB0, 28, typed("H", 14), "14 u16 (ldrh [r1, r0*2], multiplied by 100)"),
    (0x0800E168, 8, typed("I", 2), "2 words (ldr [r4, r6])"),
    (0x0800F1F8, 16, typed("B", 16), "16 run lengths (ldrb [r1, r3], loop of strh)"),
    (0x08000DB4, 14, star_flags, "BN4_STAR_SOUL_FLAGS: event flags 0x17..0x1C, 0-terminated (ldrh, TestEventFlag)"),
    # u32 pairs read as ldr r2,[r1]; ldr r3,[r1,4]
    (0x0800ADF0, 32, typed("I", 2), "4 pairs of u32 (ldr r2,[r1]; ldr r3,[r1,4]) -> sub_08009EAC: panel-column bit masks (tentative)"),
    (0x0800B35C, 16, typed("I", 2), "2 pairs of u32 (ldr r2,[r6]; ldr r3,[r6,4]) -> sub_0800A000"),
    (0x0800B36C, 16, typed("I", 2), "2 pairs of u32 (ldr r2,[r6]; ldr r3,[r6,4]) -> sub_08009FC4"),
    (0x0800C41C, 32, typed("I", 2), "4 pairs of u32 (ldr r2,[r1]; ...) picked by [r5+0x16]*8, +0x10 for a flag"),
    (0x0800D474, 16, typed("I", 2), "2 pairs of u32 (ldr r2,[r7]; ldr r3,[r7,4])"),
    (0x0800F770, 16, typed("I", 2), "BN4_RANDOM_PANEL_MASKS: 2 pairs of u32 -> sub_08009FC4"),
    (0x0800F834, 8, typed("I", 1), "2 words (ldr [r1, r0*4])"),
    (0x0800FA04, 8, typed("I", 1), "2 words (ldr [r1, r2])"),
    (0x0800FA7C, 8, typed("I", 1), "2 words (ldr [r1, r0])"),
    (0x0800FA84, 16, typed("I", 2), "2 pairs of u32 -> sub_0800A10E"),
    (0x0800FAB8, 16, typed("I", 2), "2 pairs of u32 -> sub_0800F83C"),
    (0x0800FB2C, 16, typed("I", 2), "2 pairs of u32 -> sub_0800A000"),
    (0x0800FC38, 16, typed("I", 2), "2 pairs of u32 -> sub_08009FC4"),
    (0x0800FC84, 16, typed("I", 2), "2 pairs of u32 -> sub_0800A1AE"),
    (0x0800FC94, 16, typed("I", 2), "2 pairs of u32 -> sub_0800A1AE"),
    (0x080103E8, 32, typed("B", 16), "ldrb [r1, r0] << 5: triangle wave 0..30..0 (flash colour), SpriteObj_SetFlashColor"),
    (0x08010F90, 22, typed("B", 11), "ldrb [r1, r0]: event flag offsets, 0xFF = none, then SetEventFlag"),
    (0x08012CA4, 28, typed("B", 14), "ldrb [r1, r0]: per-index flag"),
    (0x080133B4, 12, typed("B", 6), "2 rows of 6 bytes (ldrb [r0 + [r7+0xA]]), or-ed into [r7+0xD]"),
    (0x08013408, 8, typed("B", 8), "ldrb [r2, r1], 0xFF = none"),
    (0x08014E00, 12, dmaq(), "DmaQueue_PushMode2 record"),
    (0x0801541C, 32, typed("I", 2), "4 pairs of u32 masks (ldr r2,[r3,r6]; r6 += 4; ldr r3,[r3,r6])"),
    (0x080166D0, 28, dmaq_list, "DmaQueue_PushListMode2 list: 2 records + 0 end"),
    (0x08016710, 28, dmaq_list, "DmaQueue_PushListMode2 list: 2 records + 0 end"),
    (0x08016B08, 28, dmaq_list, "DmaQueue_PushListMode2 list: 2 records + 0 end"),
    (0x080169BC, 30, typed("H", 15), "15 u16 (ldrh [r0, r1*2]) added to a VRAM base"),
    (0x0801664C, 8, typed("W", 2), "2 VRAM destinations (ldr [r1, r2*4])"),
    (0x08016658, 8, typed("W", 2), "2 VRAM destinations (ldr [r1, r2*4])"),
    (0x08018530, 32, typed("B", 6), "5 rows of 6 bytes + 2 pad (ldrb [r0, r1]), rising offsets"),
    (0x080194F0, 40, typed("I", 10), "10 ascending u32 thresholds (ldr loop, cmp r1, #0xA)"),
    (0x080196E0, 40, typed("I", 10), "10 ascending u32 thresholds (ldr loop, cmp r1, #0xA)"),
    (0x0801E0A4, 16, typed("B", 8), "two 8-entry byte rows (ldrb [row, r0]), the second at dat_0801E0AC"),
    (0x0801E584, 24, typed("H", 12), "12 u16 volumes (ldrh [r1, r0]) -> SoundQueue_MPlayVolumeControl"),
    (0x0801EAF4, 16, typed("B", 16), "ldrb [r2, r0], 0x40 = none"),
    (0x08020294, 12, typed("B", 12), "ldrb [r1, r0]"),
    (0x080204E8, 44, typed("B", 16), "0x0F-terminated byte lists, pointers in the table before (dat_0802050D inside)"),
    (0x08020540, 36, typed("B", 16), "0x0F-terminated byte lists, pointer table before"),
    (0x08020590, 40, typed("B", 16), "0x0F-terminated byte lists, pointer table before"),
    (0x08020714, 12, typed("B", 16), "0x0F-terminated byte lists, pointer table before"),
    (0x080207FC, 20, typed("B", 16), "0x0F-terminated byte lists, pointer table before"),
    (0x08021978, 12, dmaq(), "DmaQueue_PushMode2 record"),
    (0x0802199C, 16, dmaq(4), "DmaQueue_PushMode2 record + one extra word (tentative)"),
    (0x08022AEC, 16, typed("H", 2), "4 records of 2 u16 (ldrh [r1]; r1 += 4; loop up to 3), second u16 tentative"),
    (0x08022DD8, 16, typed("B", 16), "ldrb [r1, r0]: 13 values + 3 pad"),
    (0x08022ED8, 52, dbg_strings, "debug-print strings {pos x, pos y, text}, pointers at dat_08022EDF/EFA"),
    (0x080234D4, 8, typed("I", 1), "2 words (ldr [r5, r3])"),
    (0x0802376C, 8, typed("I", 1), "2 words (ldr [r1, r0])"),
    (0x08023A68, 12, typed("B", 6), "2 rows of 6 bytes (ldrb [r4, r0]; +6 for id 0xD9)"),
    (0x08023AE4, 16, typed("I", 2), "2 pairs of u32 -> sub_0800A000"),
    (0x08023C1C, 16, typed("I", 2), "2 pairs of u32 -> BN4_FREE_PANELS"),
    (0x08023C94, 16, typed("I", 2), "2 pairs of u32 -> sub_0800A000"),
    (0x08023D50, 8, typed("I", 2), "2 words (ldr [r7, r3])"),
    (0x08023D58, 8, typed("I", 2), "2 words (ldr [r7, r3])"),
    (0x08023D60, 8, typed("I", 2), "2 words (ldr [r6, r5])"),
    (0x08023D68, 8, typed("I", 2), "2 words (ldr [r6, r5])"),
    (0x08023EEC, 16, typed("I", 2), "2 pairs of u32 -> sub_0800A000"),
    (0x080242FC, 16, typed("I", 2), "2 pairs of u32 -> sub_0800A1AE"),
]
# pool words that the disassembler left as incrom after a pop
POOLS = [
    (0x0800919C, 8, "pool words: field layouts, work RAM"),
    (0x08007DEC, 8, "pool words: two work RAM pointers"),
    (0x08009A28, 8, "pool words: two work RAM pointers"),
    (0x080148D0, 8, "pool words: ROM pointer, IWRAM"),
    (0x08015B44, 8, "pool words: 0xFFFF, VRAM address"),
    (0x08020E50, 12, "pool words: 0x1FF, VRAM address, 0x103"),
    (0x08021FC8, 16, "pool words: ROM pointer, IWRAM, VRAM, ROM pointer"),
    (0x0801EB44, 20, "pool words: IWRAM, ROM pointer, 0x258, IWRAM, 0x18000"),
    (0x08023850, 12, None),
]


def interior_labels(addr, size):
    refs = set()
    for m in re.finditer(r"\bdat_([0-9A-F]{8})\b", ALL()):
        v = int(m.group(1), 16)
        if addr < v < addr + size:
            refs.add(v)
    return sorted(refs)


def pool_gen(addr, size):
    off = addr - B
    data = rs[off:off + size]
    d0 = delta[segof(off)]
    global BMD
    BMD = bm[off + d0:off + d0 + size]
    words = struct.unpack(f"<{size // 4}I", data)
    out = []
    for i in range(len(words)):
        out.append(wv(data, BMD, i))
    return out


def apply(addr, size, lines, comment, allow_diff=False):
    off = addr - B
    seg = segof(off)
    line = f"    incrom 0x{off:X}, 0x{size:X}\n"
    t = texts[seg]
    if t.count(line) != 1:
        print(f"{seg} 0x{addr:08X}: already done / not found")
        return 0
    if rs[off:off + size] != bm[off + delta[seg]:off + delta[seg] + size] and not allow_diff:
        print(f"{seg} 0x{addr:08X}: SKIPPED, differs between RS and BM")
        return 0
    body = ([f"    @ b8-01: {comment}"] if comment else []) + lines
    texts[seg] = t.replace(line, "\n".join(body) + "\n", 1)
    print(f"{seg} 0x{addr:08X}: {size} B")
    return size


def main():
    total = 0
    for addr, size, gen, comment in SPECS:
        off = addr - B
        data = rs[off:off + size]
        global BMD
        BMD = bm[off + delta[segof(off)]:off + delta[segof(off)] + size]
        labs = interior_labels(addr, size)
        # fragments with interior labels are emitted piecewise at the label boundaries (same generator)
        if labs and gen.__name__ == "gen":
            cuts = [0] + [v - addr for v in labs] + [size]
            lines = []
            for a, b in zip(cuts, cuts[1:]):
                if a:
                    lines += [f"    .global dat_{addr + a:08X}", f"dat_{addr + a:08X}:"]
                lines += gen(data[a:b], addr + a)
        else:
            lines = gen(data, addr)
            if labs and gen.__name__ not in ("fmt_strings", "dbg_strings", "uncomp"):
                raise SystemExit(f"interior labels {[hex(x) for x in labs]} in 0x{addr:08X} need handling")
        total += apply(addr, size, lines, comment, allow_diff=comment.startswith("DmaQueue") or gen is star_flags)
    for addr, size, comment in POOLS:
        off = addr - B
        labs = interior_labels(addr, size)
        lines = []
        if addr == 0x08023850:
            assert struct.unpack_from("<I", rs, off)[0] == addr + 4
            lines = [f"    .4byte dat_{addr + 4:08X}", f"    .global dat_{addr + 4:08X}", f"dat_{addr + 4:08X}:",
                     "    word_row " + ", ".join(h(v) for v in struct.unpack_from("<2I", rs, off + 4))]
            comment = "pool word (self pointer) + two panel-flag masks (0x04000000, 0x08000000), as at 0x0802376C"
        else:
            lines = pool_gen(addr, size)
        total += apply(addr, size, lines, comment, allow_diff=True)
    for seg, t in texts.items():
        (DECOMP / f"asm/{seg}.s").write_text(t, encoding="utf-8", newline="\n")
    print("total", total)


if __name__ == "__main__":
    main()
