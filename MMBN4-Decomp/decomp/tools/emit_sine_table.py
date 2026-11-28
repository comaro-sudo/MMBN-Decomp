#!/usr/bin/env python3
"""Emit the sine table (code_00 RS = BM 0x08005D98-0x08006098) as .hword rows, computed and checked.

384 s16 entries, entry i = int(256 * sin(2*pi*i / 256)) (truncated toward zero), i.e. a 256-step sine at
8.8 fixed point plus a quarter turn more, so three labels read it as three tables:
  dat_08005D98 BN4_SIN_TABLE      sin(i)
  dat_08005E18 BN4_COS_TABLE      sin(i + 64)  = cos(i)
  dat_08005E98 BN4_NEG_SIN_TABLE  sin(i + 128) = -sin(i)   (PolarToCartesian 0x080017A8 uses the last two)
The tool computes the values and asserts they equal both ROMs' bytes, then replaces the three incroms.
Claude, 2026-11-28. Run from decomp/: python3 tools/emit_sine_table.py
"""
from pathlib import Path
import math
import struct

DECOMP = Path(__file__).resolve().parents[1]
BASE = 0x08000000
START, COUNT = 0x5D98, 384
PARTS = [(0x5D98, 0x80), (0x5E18, 0x80), (0x5E98, 0x200)]


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    vals = [int(256 * math.sin(2 * math.pi * i / 256)) for i in range(COUNT)]
    blob = struct.pack(f"<{COUNT}h", *vals)
    assert blob == rs[START:START + 2 * COUNT] == bm[START:START + 2 * COUNT], "not the sine table"
    path = DECOMP / "asm/code_00.s"
    text = path.read_text(encoding="utf-8")
    for off, size in PARTS:
        line = f"    incrom 0x{off:X}, 0x{size:X}\n"
        assert text.count(line) == 1, line
        part = vals[(off - START) // 2:(off - START + size) // 2]
        rows = ["    .hword " + ", ".join(f"{v:>4}" for v in part[i:i + 16]) for i in range(0, len(part), 16)]
        text = text.replace(line, "\n".join(rows) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"code_00 0x{BASE + START:08X}: sine table, {COUNT} entries")


if __name__ == "__main__":
    main()
