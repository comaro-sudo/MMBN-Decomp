#!/usr/bin/env python3
"""Batch 11 task 1: finish remaining structured data tables, literal pools,
OAM attribute lists, and null terminators in code_00, code_07, code_08, and code_09.

Leaves the 32-byte flash palette at 0x080E1C30 (code_08) as incrom.
Every span is verified RS == BM (at segment delta, pointer words excepted),
emits required internal labels, and is a no-op on a second run.
Gemini, 2026-12-26. Run from decomp/: python3 tools/emit_b11_01.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()

SEG_DELTAS = {
    "code_00": 0x0,
    "code_07": 0xC,
    "code_08": 0xC,
    "code_09": 0xC,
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
    out = []
    for (v,) in struct.iter_unpack("<I", data):
        out.append(f"    .4byte 0x{v:08X}")
    return out


def fmt_oam_list(data):
    assert len(data) % 8 == 0
    out = []
    for a0, a1, a2, a3 in struct.iter_unpack("<4H", data):
        out.append(f"    .hword 0x{a0:04X}, 0x{a1:04X}, 0x{a2:04X}, 0x{a3:04X}")
    return out


def build_replacement(seg, addr, size):
    off = addr - B
    d = SEG_DELTAS[seg]
    data = rs[off:off + size]
    bdata = bm[off + d:off + d + size]

    if (seg, addr) == ("code_00", 0x08000548):
        assert data == bdata
        w0, w1, w2, w3 = struct.unpack("<4I", data)
        assert w1 == 0x08000550
        return [
            "    @ b11-01 0x08000548: unused literal pool & 8-byte data",
            f"    .4byte 0x{w0:08X}",
            "    .4byte dat_08000550",
            "    .global dat_08000550",
            "dat_08000550:",
            f"    .4byte 0x{w2:08X}",
            f"    .4byte 0x{w3:08X}",
        ]
    if (seg, addr) == ("code_00", 0x0800945C):
        assert data == bdata and data == bytes(30)
        return [
            "    @ b11-01 0x0800945C: empty panel 0 tile entries (5x3)",
            "    .fill 15, 2, 0",
        ]
    if (seg, addr) == ("code_00", 0x0800953C):
        assert data == bdata and data == bytes(10)
        return [
            "    @ b11-01 0x0800953C: trailing zero row of panel tile table",
            "    .fill 5, 2, 0",
        ]

    # code_07
    if (seg, addr) == ("code_07", 0x080B0268):
        assert data == bdata
        return ["    @ b11-01 0x080B0268: unused literal-pool EWRAM pointer"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_07", 0x080BD860):
        assert data == bdata
        return ["    @ b11-01 0x080BD860: u16 chip/anim ids (tail of dat_080BD858)"] + fmt_u16_rows(data, [5])
    if (seg, addr) == ("code_07", 0x080C0720):
        assert data == bdata
        return ["    @ b11-01 0x080C0720: 8x4 animation/offset byte rows"] + fmt_u8_rows(data, [4] * 8)
    if (seg, addr) == ("code_07", 0x080C4E1C):
        assert data == bdata
        return ["    @ b11-01 0x080C4E1C: panel occupancy mask words"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_07", 0x080CE278):
        assert data == bdata
        return ["    @ b11-01 0x080CE278: tail words of dat_080CE270"] + fmt_u32_rows(data)

    # code_08
    if (seg, addr) == ("code_08", 0x080D2768):
        assert data == bdata
        return ["    @ b11-01 0x080D2768: puck_kinds_table (4x8 bytes)"] + fmt_u8_rows(data, [8, 8, 8, 8])
    if (seg, addr) == ("code_08", 0x080D6C98):
        assert data == bdata
        h0, h1, h2, h3 = struct.unpack("<4H", data)
        return [
            "    @ b11-01 0x080D6C98: u16 pairs (dat_080D6C98 / dat_080D6C9A)",
            f"    .hword 0x{h0:04X}",
            "    .global dat_080D6C9A",
            "dat_080D6C9A:",
            f"    .hword 0x{h1:04X}, 0x{h2:04X}, 0x{h3:04X}",
        ]
    if (seg, addr) == ("code_08", 0x080D818C):
        assert data == bdata
        return ["    @ b11-01 0x080D818C: panel mask word"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_08", 0x080E10AC):
        p_rs = struct.unpack_from("<I", data, 0)[0]
        p_bm = struct.unpack_from("<I", bdata, 0)[0]
        assert p_rs == 0x080E10B0 and p_bm == 0x080E10B0 + d
        assert data[4:] == bdata[4:]
        return [
            "    @ b11-01 0x080E10AC: pointer to dat_080E10B0 + 15 {u8, u8} pairs",
            "    .4byte dat_080E10B0",
            "    .global dat_080E10B0",
            "dat_080E10B0:",
        ] + fmt_u8_rows(data[4:], [2] * 15)
    if (seg, addr) == ("code_08", 0x080E1C24):
        assert data == bdata
        w0, w1, w2 = struct.unpack_from("<3I", data, 0)
        return [
            "    @ b11-01 0x080E1C24: dma_desc tail (3 words); flash palette at 0x080E1C30 stays incrom",
            f"    .4byte 0x{w0:08X}",
            f"    .4byte 0x{w1:08X}",
            f"    .4byte 0x{w2:08X}",
            "    .global dat_080E1C30",
            "dat_080E1C30:",
            "    incrom 0xE1C30, 0x20",
        ]
    if (seg, addr) in (("code_08", 0x080E1C88), ("code_08", 0x080E1D80)):
        assert data == bdata and data == bytes(4)
        return [f"    @ b11-01 0x{addr:08X}: null pointer-table terminator", "    .4byte 0x00000000"]
    if (seg, addr) == ("code_08", 0x080E1DB0):
        assert data == bdata
        return ["    @ b11-01 0x080E1DB0: 4x4 byte rows (tail of dat_080E1D98)"] + fmt_u8_rows(data, [4, 4, 4, 4])
    if (seg, addr) == ("code_08", 0x080E2584):
        assert data == bdata
        return ["    @ b11-01 0x080E2584: 2x4 byte rows"] + fmt_u8_rows(data, [4, 4])
    if (seg, addr) == ("code_08", 0x080EB9BC):
        assert data == bdata
        return ["    @ b11-01 0x080EB9BC: u8 row (tail of dat_080EB9B4)"] + fmt_u8_rows(data, [8])

    # code_09
    if (seg, addr) == ("code_09", 0x081032BC):
        assert data == bdata
        return [
            "    @ b11-01 0x081032BC: 0xFFFF-terminated {u8, u8} UI slot lists",
        ] + fmt_u8_rows(data, [10, 12, 12])
    if (seg, addr) == ("code_09", 0x08104AA4):
        assert data == bdata
        return ["    @ b11-01 0x08104AA4: {u16, u16} pair"] + fmt_u16_rows(data, [2])
    if (seg, addr) == ("code_09", 0x08106DD4):
        assert data == bdata and data == bytes(28)
        return ["    @ b11-01 0x08106DD4: 7 zero words", "    .fill 7, 4, 0"]
    if (seg, addr) == ("code_09", 0x08106EC4):
        assert data == bdata
        return ["    @ b11-01 0x08106EC4: u32 constant"] + fmt_u32_rows(data)
    if seg == "code_09" and addr in (0x0810798C, 0x081079E4, 0x08107A4C, 0x08107A94, 0x08107B04):
        assert data == bdata
        return [f"    @ b11-01 0x{addr:08X}: OAM attribute list ({size // 8} entries x 4 u16)"] + fmt_oam_list(data)

    raise KeyError((seg, hex(addr)))


SPANS = [
    ("code_00", 0x08000548, 0x10),
    ("code_00", 0x0800945C, 0x1E),
    ("code_00", 0x0800953C, 0xA),
    ("code_07", 0x080B0268, 0x4),
    ("code_07", 0x080BD860, 0xA),
    ("code_07", 0x080C0720, 0x20),
    ("code_07", 0x080C4E1C, 0x8),
    ("code_07", 0x080CE278, 0x8),
    ("code_08", 0x080D2768, 0x20),
    ("code_08", 0x080D6C98, 0x8),
    ("code_08", 0x080D818C, 0x4),
    ("code_08", 0x080E10AC, 0x22),
    ("code_08", 0x080E1C24, 0x2C),
    ("code_08", 0x080E1C88, 0x4),
    ("code_08", 0x080E1D80, 0x4),
    ("code_08", 0x080E1DB0, 0x10),
    ("code_08", 0x080E2584, 0x8),
    ("code_08", 0x080EB9BC, 0x8),
    ("code_09", 0x081032BC, 0x22),
    ("code_09", 0x08104AA4, 0x4),
    ("code_09", 0x08106DD4, 0x1C),
    ("code_09", 0x08106EC4, 0x4),
    ("code_09", 0x0810798C, 0x38),
    ("code_09", 0x081079E4, 0x48),
    ("code_09", 0x08107A4C, 0x28),
    ("code_09", 0x08107A94, 0x40),
    ("code_09", 0x08107B04, 0x68),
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
        print(f"b11-01 {seg}: {changed}/{len(items)} spans emitted")
    print(f"b11-01 total: {total} B")


if __name__ == "__main__":
    main()
