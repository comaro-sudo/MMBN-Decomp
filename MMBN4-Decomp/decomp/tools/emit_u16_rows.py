#!/usr/bin/env python3
"""Emit fixed-width u16 row tables in place of their incrom blocks (one .hword line per row).

Blocks (RS offsets; content RS == BM, checked):
- code_01 BN4_CHARGE_TIMES (0x080180B8, 1,080 B): 108 rows of 5 u16, a power attack's charge time in frames
  by Charge level 1-5 (CE: BN6_CHARGE_TIMES' shape).
- code_01 BN4_DS_POWERS (0x08018B48): the first 968 B, 44 rows of 11 u16, a Navi chip's power by row
  (BN4_DS_POWER: 10 less the field's Holes is the column; BN4_SP_POWER: a deletion-time column). The 448 B
  after them are another structure (record-like, ending in the words 0x01234567 0x89ABCDEF); they stay
  incrom under their own dat_ label.

Claude, 2026-11-28. Run from decomp/: python3 tools/emit_u16_rows.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
BASE = 0x08000000
BLOCKS = [  # (segment, rs offset, incrom size, bm delta, row width, rows)
    ("code_01", 0x180B8, 0x438, 0, 5, 108),
    ("code_01", 0x18B48, 0x588, 0, 11, 44),
]


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    for seg, off, size, delta, width, rows in BLOCKS:
        path = DECOMP / f"asm/{seg}.s"
        text = path.read_text(encoding="utf-8")
        line = f"    incrom 0x{off:X}, 0x{size:X}\n"
        assert text.count(line) == 1, line
        used = 2 * width * rows
        assert used <= size and rs[off:off + used] == bm[off + delta:off + delta + used], hex(off)
        vals = struct.unpack_from(f"<{width * rows}H", rs, off)
        out = [f"    .hword " + ", ".join(f"{v:>5}" for v in vals[r * width:(r + 1) * width]) + f"   @ row {r}"
               for r in range(rows)]
        if used < size:
            rest = off + used
            out += [f"    .global dat_{BASE + rest:08X}", f"dat_{BASE + rest:08X}:",
                    f"    incrom 0x{rest:X}, 0x{size - used:X}"]
        text = text.replace(line, "\n".join(out) + "\n", 1)
        path.write_text(text, encoding="utf-8", newline="\n")
        print(f"{seg} 0x{BASE + off:08X}: {rows} rows of {width} u16")


if __name__ == "__main__":
    main()
