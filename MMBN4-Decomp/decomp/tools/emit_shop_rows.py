#!/usr/bin/env python3
"""Emit BN4_SHOP_ROW_MAPS (code_03 RS 0x08049B08, BM +8, 5 x 72 B) as shop_row_map lines.

docs/re/misc-tables.md (block D): five 18 x 2 BG tile maps, copied to 0x0202DE00 by sub_0804AD04; row i
uses palette 7 (even) or 9 (odd) and tiles from 0x20 * (i + 1); columns 8 and 10 are blank. The tool builds
each map from the formula and asserts it equals both ROMs before replacing the incrom.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_shop_rows.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
OFF, SIZE, DELTA = 0x49B08, 0x168, 8


def row(pal: int, base: int) -> bytes:
    out = []
    for lo in (0, 1):
        cells = [base + 2 * k + lo for k in range(8)] + [None, base + 16 + lo, None] + [base + 2 * k + lo for k in range(9, 16)]
        out += [0 if c is None else (pal << 12) | c for c in cells]
    return struct.pack("<36H", *out)


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_03.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    assert text.count(line) == 1, line
    rows = [(7 if i % 2 == 0 else 9, 0x20 * (i + 1)) for i in range(5)]
    built = b"".join(row(p, b) for p, b in rows)
    assert built == rs[OFF:OFF + SIZE] == bm[OFF + DELTA:OFF + DELTA + SIZE], "formula doesn't match the ROMs"
    out = [f"    shop_row_map {p}, 0x{b:02X}   @ row {i}" for i, (p, b) in enumerate(rows)]
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print("code_03 0x08049B08: 5 shop row maps")


if __name__ == "__main__":
    main()
