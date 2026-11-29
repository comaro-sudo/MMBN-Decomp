#!/usr/bin/env python3
"""Emit BN4_COLL_MASKS (code_01 RS = BM 0x08012660) in place of its incrom.

docs/re/coll-masks.md: 61 regions x 2 sides x one u32 (sub_08012EF6 returns [table + region*8 + side*4]),
0x1E8 bytes; sub_080129AC stores a region's "what I am" word at obj+0x58 and "what I strike" at +0x5C, and
the hit test is a.+0x5C & b.+0x58. The top byte holds team classes (side 0 odd bits, side 1 even bits).
The 24 bytes after the table (values 0-9, unreferenced) stay incrom as dat_08012848.
Macro: include/data_macros.inc (coll_region).
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_coll_masks.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
OFF, SIZE, ROWS = 0x12660, 0x200, 61


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_01.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    assert text.count(line) == 1, line
    assert rs[OFF:OFF + SIZE] == bm[OFF:OFF + SIZE]
    out = []
    for r in range(ROWS):
        a, b = struct.unpack_from("<II", rs, OFF + 8 * r)
        out.append(f"    coll_region 0x{a:08X}, 0x{b:08X}   @ region {r}")
    rest = OFF + 8 * ROWS
    out += ["    .global dat_08012848", "dat_08012848:", f"    incrom 0x{rest:X}, 0x{OFF + SIZE - rest:X}"]
    assert rest == 0x12848
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"code_01 0x{0x08000000 + OFF:08X}: {ROWS} collision regions")


if __name__ == "__main__":
    main()
