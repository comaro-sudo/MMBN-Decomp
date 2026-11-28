#!/usr/bin/env python3
"""Emit the battle-field panel layouts (BN4_FIELD_LAYOUTS) in place of their incrom block.

code_00 RS 0x0800A424 (same in BM), 1,776 B: 148 layouts of 3 words. Each word is one row of 6 panels,
4 bits each, column 0 in the lowest nibble (top byte 0). BattleLoadFieldLayout (sub_080091BC, r0 layout)
copies them into the panel array at 0x0203AD90 (0x20 bytes per column step, 0x40 more per row).
Panel values seen: 0, 2-10 (2 is by far the most common: the normal panel).

Each layout is `field_layout row0, row1, row2`, a row as 6 hex digits in reading order (column 0 first),
so the source shows the field. Macros: include/data_macros.inc.
Claude, 2026-11-28. Run from decomp/: python3 tools/emit_field_layouts.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
SEG, OFF, SIZE, DELTA = "code_00", 0xA424, 0x6F0, 0


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / f"asm/{SEG}.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    assert text.count(line) == 1, line
    assert rs[OFF:OFF + SIZE] == bm[OFF + DELTA:OFF + DELTA + SIZE], "RS and BM layouts differ"
    words = struct.unpack_from(f"<{SIZE // 4}I", rs, OFF)
    assert SIZE % 12 == 0 and all(w >> 24 == 0 for w in words)
    out = []
    for k in range(SIZE // 12):
        rows = ["0x" + "".join(f"{(w >> (4 * c)) & 15:X}" for c in range(6)) for w in words[3 * k:3 * k + 3]]
        out.append("    field_layout " + ", ".join(rows) + f"   @ layout {k}")
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"{SEG} 0x{0x08000000 + OFF:08X}: {len(out)} field layouts")


if __name__ == "__main__":
    main()
