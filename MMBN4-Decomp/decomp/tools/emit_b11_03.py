#!/usr/bin/env python3
"""Batch 11 task 3: emit remaining structured data tables in code_02 and code_03,
including BN4_SHAKE_TABLE (0x08026068) and the three 300-entry Chip Library
number maps (Mega 0x08038B54, Giga 0x08038DAC, Secret 0x08039004; 1,800 B).

Leaves tilemaps, palettes, and debug strings as incrom.
Every span is verified against both RS and BM (at segment delta +0x4 / +0x8),
with .ifdef VERSION_RS/.else/.endif where RS and BM legitimately differ (e.g.
version-exclusive Mega/Giga/Secret chip library slots).
Gemini, 2026-12-26. Run from decomp/: python3 tools/emit_b11_03.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()

SEG_DELTAS = {
    "code_02": 0x4,
    "code_03": 0x8,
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


def fmt_sparse_u16(data):
    """Emit a 300-entry u16 library map compactly using .fill for zero runs."""
    vals = list(struct.unpack(f"<{len(data) // 2}H", data))
    out = []
    i = 0
    n = len(vals)
    while i < n:
        if vals[i] == 0:
            j = i
            while j < n and vals[j] == 0:
                j += 1
            out.append(f"    .fill {j - i}, 2, 0")
            i = j
        else:
            j = i
            while j < n and vals[j] != 0 and (j - i) < 10:
                j += 1
            row = ", ".join(str(v) for v in vals[i:j])
            out.append(f"    .hword {row}")
            i = j
    return out


def fmt_versioned_sparse_u16(rdata, bdata, comment):
    if rdata == bdata:
        return [f"    {comment}"] + fmt_sparse_u16(rdata)
    return (
        [f"    {comment}", "    .if VERSION_RS"]
        + fmt_sparse_u16(rdata)
        + ["    .else"]
        + fmt_sparse_u16(bdata)
        + ["    .endif"]
    )


def build_replacement(seg, addr, size):
    off = addr - B
    d = SEG_DELTAS[seg]
    data = rs[off:off + size]
    bdata = bm[off + d:off + d + size]

    # code_02
    if (seg, addr) == ("code_02", 0x0802196C):
        assert data == bdata
        return ["    @ b11-03 0x0802196C: dma_desc list terminator (2 words)"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_02", 0x08021A84):
        assert data == bdata
        return ["    @ b11-03 0x08021A84: u8 row"] + fmt_u8_rows(data, [8])
    if (seg, addr) == ("code_02", 0x08022AA6):
        assert data == bdata
        return ["    @ b11-03 0x08022AA6: u8 row"] + fmt_u8_rows(data, [6])
    if (seg, addr) == ("code_02", 0x08026068):
        assert data == bdata
        return ["    @ b11-03 0x08026068: BN4_SHAKE_TABLE (9x4 bytes)"] + fmt_u8_rows(data, [4] * 9)
    if (seg, addr) == ("code_02", 0x0802A7AC):
        assert data == bdata
        return ["    @ b11-03 0x0802A7AC: 18x {u8, u8} pairs"] + fmt_u8_rows(data, [6] * 6)
    if (seg, addr) == ("code_02", 0x0802BD44):
        assert data == bdata
        return ["    @ b11-03 0x0802BD44: 4-word cutscene init header"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_02", 0x0802C910):
        assert data == bdata
        return ["    @ b11-03 0x0802C910: 16 signed-byte coordinate offsets"] + fmt_u8_rows(data, [8, 8])

    # code_03
    if (seg, addr) == ("code_03", 0x08035958):
        assert data == bdata
        return ["    @ b11-03 0x08035958: u8 row"] + fmt_u8_rows(data, [8])
    if (seg, addr) == ("code_03", 0x08035AEC):
        assert data == bdata
        return ["    @ b11-03 0x08035AEC: 5 u32 offsets"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_03", 0x08036F5C):
        assert data == bdata
        return ["    @ b11-03 0x08036F5C: 32-byte u8 table"] + fmt_u8_rows(data, [16, 16])
    if (seg, addr) == ("code_03", 0x08038B54):
        return fmt_versioned_sparse_u16(data, bdata, "@ b11-03 0x08038B54: Mega Chip Library number map (300 x u16, 1..60)")
    if (seg, addr) == ("code_03", 0x08038DAC):
        return fmt_versioned_sparse_u16(data, bdata, "@ b11-03 0x08038DAC: Giga Chip Library number map (300 x u16, 1..5)")
    if (seg, addr) == ("code_03", 0x08039004):
        return fmt_versioned_sparse_u16(data, bdata, "@ b11-03 0x08039004: Secret Chip Library number map (300 x u16, 1..56)")
    if (seg, addr) == ("code_03", 0x0803B270):
        assert data == bdata
        return ["    @ b11-03 0x0803B270: 8 u32 bitmasks"] + fmt_u32_rows(data)
    if (seg, addr) == ("code_03", 0x0803B9E0):
        assert data == bdata
        return ["    @ b11-03 0x0803B9E0: 8 u16 offsets"] + fmt_u16_rows(data, [8])
    if (seg, addr) == ("code_03", 0x08041448):
        assert data == bdata
        return ["    @ b11-03 0x08041448: 14 u16 ids"] + fmt_u16_rows(data, [7, 7])
    if (seg, addr) == ("code_03", 0x08043070):
        assert data == bdata
        return ["    @ b11-03 0x08043070: 40-byte map/warp id list"] + fmt_u8_rows(data, [10] * 4)
    if (seg, addr) == ("code_03", 0x08043CB4):
        assert data == bdata
        return ["    @ b11-03 0x08043CB4: 32-byte tournament round tier table"] + fmt_u8_rows(data, [16, 16])
    if (seg, addr) == ("code_03", 0x080445D8):
        assert data == bdata
        return ["    @ b11-03 0x080445D8: 12-byte tournament index table"] + fmt_u8_rows(data, [12])
    if (seg, addr) == ("code_03", 0x08047768):
        assert data == bdata
        return ["    @ b11-03 0x08047768: 32-byte NaviCust permutation table"] + fmt_u8_rows(data, [16, 16])
    if (seg, addr) == ("code_03", 0x080480D8):
        assert data == bdata
        return ["    @ b11-03 0x080480D8: 16 u16 constants"] + fmt_u16_rows(data, [8, 8])

    raise KeyError((seg, hex(addr)))


SPANS = [
    ("code_02", 0x0802196C, 0x8),
    ("code_02", 0x08021A84, 0x8),
    ("code_02", 0x08022AA6, 0x6),
    ("code_02", 0x08026068, 0x24),
    ("code_02", 0x0802A7AC, 0x24),
    ("code_02", 0x0802BD44, 0x10),
    ("code_02", 0x0802C910, 0x10),
    ("code_03", 0x08035958, 0x8),
    ("code_03", 0x08035AEC, 0x14),
    ("code_03", 0x08036F5C, 0x20),
    ("code_03", 0x08038B54, 0x258),
    ("code_03", 0x08038DAC, 0x258),
    ("code_03", 0x08039004, 0x258),
    ("code_03", 0x0803B270, 0x20),
    ("code_03", 0x0803B9E0, 0x10),
    ("code_03", 0x08041448, 0x1C),
    ("code_03", 0x08043070, 0x28),
    ("code_03", 0x08043CB4, 0x20),
    ("code_03", 0x080445D8, 0xC),
    ("code_03", 0x08047768, 0x20),
    ("code_03", 0x080480D8, 0x20),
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
        print(f"b11-03 {seg}: {changed}/{len(items)} spans emitted")
    print(f"b11-03 total: {total} B")


if __name__ == "__main__":
    main()
