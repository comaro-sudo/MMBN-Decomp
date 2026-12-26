#!/usr/bin/env python3
"""Batch 11 task 2: emit remaining structured data tables, OAM cursor structs,
DMA descriptor terminators, tile-anim headers, and zero tables in code_01,
code_05, and code_06 (leaving tilemaps, palettes, and debug strings as incrom).

Every span is verified RS == BM (at segment delta, versioned pointers excepted)
and is a no-op on a second run.
Gemini, 2026-12-26. Run from decomp/: python3 tools/emit_b11_02.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()

SEG_DELTAS = {
    "code_01": 0x0,
    "code_05": 0xC,
    "code_06": 0xC,
}


def fmt_u8_rows(data, widths):
    out, p = [], 0
    for w in widths:
        vals = ", ".join(f"0x{b:02X}" for b in data[p:p + w])
        out.append(f"    byte_row {vals}")
        p += w
    assert p == len(data)
    return out


def fmt_u16_rows(data, widths):
    out, p = [], 0
    for w in widths:
        vals = ", ".join(f"0x{v:04X}" for v in struct.unpack_from(f"<{w}H", data, p))
        out.append(f"    .hword {vals}")
        p += 2 * w
    assert p == len(data)
    return out


def fmt_u32_rows(data):
    return [f"    .4byte 0x{v:08X}" for (v,) in struct.iter_unpack("<I", data)]


def build_replacement(seg, addr, size):
    off = addr - B
    d = SEG_DELTAS[seg]
    data = rs[off:off + size]
    bdata = bm[off + d:off + d + size]

    # code_01
    if (seg, addr) == ("code_01", 0x080102F2):
        assert data == bdata
        return ["    @ b11-02 0x080102F2: unused literal/padding halfwords"] + fmt_u16_rows(data, [5])
    if (seg, addr) == ("code_01", 0x08012848):
        assert data == bdata
        return ["    @ b11-02 0x08012848: 3x8 byte index rows"] + fmt_u8_rows(data, [8, 8, 8])
    if (seg, addr) == ("code_01", 0x08014FC8):
        assert data == bdata and data == bytes(32)
        return ["    @ b11-02 0x08014FC8: 32-byte zero table", "    .fill 8, 4, 0"]
    if (seg, addr) in (("code_01", 0x08015AAC), ("code_01", 0x080166A8)):
        assert data == bdata
        return [f"    @ b11-02 0x{addr:08X}: dma_desc list terminator (3 words)"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_01", 0x08017A84):
        assert data == bdata and data == bytes(64)
        return ["    @ b11-02 0x08017A84: 64-byte zero table", "    .fill 16, 4, 0"]
    if (seg, addr) == ("code_01", 0x080197BC):
        assert data == bdata
        return ["    @ b11-02 0x080197BC: tail of dat_080197B8"] + fmt_u8_rows(data, [8])
    if (seg, addr) == ("code_01", 0x0801E10C):
        assert data == bdata
        return ["    @ b11-02 0x0801E10C: u32 constant"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_01", 0x0801E398):
        assert data == bdata and data == bytes(60)
        return ["    @ b11-02 0x0801E398: 60-byte zero table", "    .fill 15, 4, 0"]
    if seg == "code_01" and addr in (0x0801ED84, 0x0801EDB4, 0x0801EDE8, 0x0801EE18):
        assert data == bdata
        return [f"    @ b11-02 0x{addr:08X}: Custom Screen cursor OAM offsets (2 frames x 4 words)"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_01", 0x0801FBDC):
        assert data == bdata
        return ["    @ b11-02 0x0801FBDC: Custom Screen 4x {u16 mapOff, u16 tileBase} pairs"] + fmt_u16_rows(data, [2, 2, 2, 2])

    # code_05
    if (seg, addr) == ("code_05", 0x080823B0):
        p_rs = struct.unpack_from("<I", data, 0)[0]
        p_bm = struct.unpack_from("<I", bdata, 0)[0]
        assert p_rs == 0x0861AFA8 and p_bm == 0x0861AD90
        assert struct.unpack_from("<I", data, 12)[0] == 0x080823D0
        assert struct.unpack_from("<I", data, 20)[0] == 0x080823D8
        assert struct.unpack_from("<I", bdata, 12)[0] == 0x080823D0 + d
        assert struct.unpack_from("<I", bdata, 20)[0] == 0x080823D8 + d
        assert data[4:12] == bdata[4:12] and data[16:20] == bdata[16:20] and data[24:] == bdata[24:]
        return [
            "    @ b11-02 0x080823B0: tile-anim header + 4-halfword index list (dat_080823D0)",
            "    ptr_v 0x0861AFA8, 0x0861AD90",
            "    .4byte 0x0600CF20",
            "    anim_frame 0x0C040204, dat_080823D0",
            "    anim_frame 0x00000004, dat_080823D8",
            "    anim_end 0x4, 1",
            "    .global dat_080823D0",
            "dat_080823D0:",
            "    .hword 0x0001, 0x0002, 0x0003, 0x0004",
        ]
    if (seg, addr) == ("code_05", 0x08089F98):
        assert data == bdata and data == bytes(4)
        return ["    @ b11-02 0x08089F98: null cutscene terminator", "    .4byte 0x00000000"]

    # code_06
    if (seg, addr) == ("code_06", 0x08094AB0):
        assert data == bdata
        w = struct.unpack("<12I", data)
        return [
            "    @ b11-02 0x08094AB0: 3x16-byte coordinate/event structs",
            f"    .4byte 0x{w[0]:08X}, 0x{w[1]:08X}, 0x{w[2]:08X}, 0x{w[3]:08X}",
            "    .global dat_08094AC0",
            "dat_08094AC0:",
            f"    .4byte 0x{w[4]:08X}, 0x{w[5]:08X}, 0x{w[6]:08X}, 0x{w[7]:08X}",
            "    .global dat_08094AD0",
            "dat_08094AD0:",
            f"    .4byte 0x{w[8]:08X}, 0x{w[9]:08X}, 0x{w[10]:08X}, 0x{w[11]:08X}",
        ]
    if (seg, addr) == ("code_06", 0x08096382):
        assert data == bdata
        return ["    @ b11-02 0x08096382: 15-byte pre-camera-script padding/header"] + fmt_u8_rows(data, [15])
    if (seg, addr) == ("code_06", 0x08097304):
        assert data == bdata
        return ["    @ b11-02 0x08097304: 3x16-byte spawn/prop structs"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_06", 0x0809808C):
        assert data == bdata
        return ["    @ b11-02 0x0809808C: camera/path script records (36 B)"] + fmt_u8_rows(data, [12, 12, 12])
    if (seg, addr) == ("code_06", 0x0809DAD6):
        assert data == bdata
        return ["    @ b11-02 0x0809DAD6: 7x {u16 id, s16 x, s16 y, u16 flags} + 0x0000 end"] + fmt_u16_rows(data, [4, 4, 4, 4, 4, 4, 4, 1])
    if (seg, addr) in (("code_06", 0x080A2174), ("code_06", 0x080A2558)):
        assert data == bdata and data == bytes(4)
        return [f"    @ b11-02 0x{addr:08X}: null anim_frame list terminator", "    .4byte 0x00000000"]
    if (seg, addr) == ("code_06", 0x080A3600):
        assert data == bdata
        return ["    @ b11-02 0x080A3600: u8 threshold row (tail of dat_080A35FC)"] + fmt_u8_rows(data, [8])
    if (seg, addr) == ("code_06", 0x080A47E4):
        assert data == bdata
        return ["    @ b11-02 0x080A47E4: 4x u16 table"] + fmt_u16_rows(data, [4])
    if (seg, addr) == ("code_06", 0x080A5848):
        assert data == bdata and data == bytes(32)
        return ["    @ b11-02 0x080A5848: 32-byte zero table before BN4_MOVE_STEPS_8DIR", "    .fill 8, 4, 0"]
    if (seg, addr) == ("code_06", 0x080A681E):
        assert data == bdata
        return ["    @ b11-02 0x080A681E: 5x u16 after d-pad direction table"] + fmt_u16_rows(data, [5])
    if (seg, addr) == ("code_06", 0x080A6940):
        assert data == bdata
        return ["    @ b11-02 0x080A6940: 6-word descriptor"] + fmt_u32_rows(data)

    raise KeyError((seg, hex(addr)))


SPANS = [
    ("code_01", 0x080102F2, 0xA),
    ("code_01", 0x08012848, 0x18),
    ("code_01", 0x08014FC8, 0x20),
    ("code_01", 0x08015AAC, 0xC),
    ("code_01", 0x080166A8, 0xC),
    ("code_01", 0x08017A84, 0x40),
    ("code_01", 0x080197BC, 0x8),
    ("code_01", 0x0801E10C, 0x4),
    ("code_01", 0x0801E398, 0x3C),
    ("code_01", 0x0801ED84, 0x20),
    ("code_01", 0x0801EDB4, 0x20),
    ("code_01", 0x0801EDE8, 0x20),
    ("code_01", 0x0801EE18, 0x20),
    ("code_01", 0x0801FBDC, 0x10),
    ("code_05", 0x080823B0, 0x28),
    ("code_05", 0x08089F98, 0x4),
    ("code_06", 0x08094AB0, 0x30),
    ("code_06", 0x08096382, 0xF),
    ("code_06", 0x08097304, 0x30),
    ("code_06", 0x0809808C, 0x24),
    ("code_06", 0x0809DAD6, 0x3A),
    ("code_06", 0x080A2174, 0x4),
    ("code_06", 0x080A2558, 0x4),
    ("code_06", 0x080A3600, 0x8),
    ("code_06", 0x080A47E4, 0x8),
    ("code_06", 0x080A5848, 0x20),
    ("code_06", 0x080A681E, 0xA),
    ("code_06", 0x080A6940, 0x18),
]


def main() -> None:
    by_seg = {}
    for seg, addr, size in SPANS:
        by_seg.setdefault(seg, []).append((addr, size))
    total = 0
    for seg, items in by_seg.items():
        path = DECOMP / f"asm/{seg}.s"
        text = path.read_text(encoding="utf-8")
        changed = 0
        for addr, size in items:
            needle = f"    incrom 0x{addr - B:X}, 0x{size:X}\n"
            if text.count(needle) != 1:
                continue
            rep = "\n".join(build_replacement(seg, addr, size)) + "\n"
            text = text.replace(needle, rep, 1)
            changed += 1
            total += size
        if changed:
            path.write_text(text, encoding="utf-8", newline="\n")
        print(f"b11-02 {seg}: {changed}/{len(items)} spans emitted")
    print(f"b11-02 total: {total} B")


if __name__ == "__main__":
    main()
