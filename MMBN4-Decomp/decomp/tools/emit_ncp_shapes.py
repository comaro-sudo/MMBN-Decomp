#!/usr/bin/env python3
"""Emit the NaviCust program-part shapes (BN4_NAVICUST_SHAPES) in place of their incrom block.

code_03 RS 0x0804620C (BM +8), 2,952 B: 118 shapes of 5 x 5 cells (25 bytes, one per cell, 0 or 1), then
2 bytes of padding. The 16-byte records of BN4_NAVICUST_PROGRAMS (RS 0x0804563C, 189 records, returned by
NaviCustGetProgram 0x08046D9C as r7) point at a shape with their words +8 and +0xC; the 90 shapes they
use get dat_ labels (RS address, the names the table's .word lines already use).

Each shape is `ncp_shape row0, ..., row4`, a row as a 5-bit binary number (leftmost cell = highest bit),
so the source shows the part's outline. Macros: include/data_macros.inc.
Claude, 2026-11-28. Run from decomp/: python3 tools/emit_ncp_shapes.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
BASE = 0x08000000
SEG, OFF, SIZE, DELTA = "code_03", 0x4620C, 0xB88, 8
TABLE = 0x4563C          # BN4_NAVICUST_PROGRAMS (RS), 16-byte records up to the shapes
SHAPES = SIZE // 25


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / f"asm/{SEG}.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    assert text.count(line) == 1, line
    data = rs[OFF:OFF + SIZE]
    assert data == bm[OFF + DELTA:OFF + DELTA + SIZE], "RS and BM shapes differ"
    assert set(data) <= {0, 1} and data[SHAPES * 25:] == b"\0\0"

    targets = set()
    for i in range((OFF - TABLE) // 16):
        for v in struct.unpack_from("<II", rs, TABLE + 16 * i + 8):
            if BASE + OFF <= v < BASE + OFF + SIZE:
                assert (v - BASE - OFF) % 25 == 0, f"record {i} points inside a shape"
                targets.add(v - BASE)

    out = []
    for k in range(SHAPES):
        o = OFF + 25 * k
        if o in targets:
            out += [f"    .global dat_{BASE + o:08X}", f"dat_{BASE + o:08X}:"]
        g = data[25 * k:25 * k + 25]
        rows = [int("".join(str(b) for b in g[5 * r:5 * r + 5]), 2) for r in range(5)]
        out.append("    ncp_shape " + ", ".join(f"0b{r:05b}" for r in rows) + f"   @ shape {k}")
    out.append("    .hword 0x0000")
    assert f"dat_{BASE + OFF:08X}:" not in text
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"{SEG} 0x{BASE + OFF:08X}: {SHAPES} NaviCust shapes, {len(targets)} referenced")


if __name__ == "__main__":
    main()
