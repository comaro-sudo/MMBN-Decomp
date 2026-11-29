#!/usr/bin/env python3
"""Rewrite BN4_NAVICUST_PROGRAMS (code_03 RS 0x0804563C, BM +8) as ncp_program records.

189 records of 16 bytes (fields: docs/re/navicust-programs.md): excl_group, is_plus, flag2, colour,
effect class + 3 bytes 0xFF, then two pointers into BN4_NAVICUST_SHAPES. Records come in groups of 4
(one program, up to 4 colours); the group number indexes the program names.

Exception to the "emitters replace only incrom" rule: disasm.py already emits this table as 756 plain
.word lines (the pointers made it a word table). This tool finds the block by its label, checks that the
words equal both ROMs' bytes (BM pointers shifted by the segment delta), and rewrites it. It is safe to
run again: it does nothing once the table is in ncp_program form.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_ncp_programs.py
"""
from pathlib import Path
import re
import struct

DECOMP = Path(__file__).resolve().parents[1]
BASE = 0x08000000
SEG, OFF, COUNT, DELTA = "code_03", 0x4563C, 189, 8
LABEL = "dat_0804563C:"


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / f"asm/{SEG}.s"
    lines = path.read_text(encoding="utf-8").split("\n")
    start = next(i for i, l in enumerate(lines) if l.startswith(LABEL)) + 1
    if lines[start].strip().startswith("ncp_program"):
        print(f"{SEG}: BN4_NAVICUST_PROGRAMS already in ncp_program form")
        return
    words = []
    for l in lines[start:start + 4 * COUNT]:
        m = re.match(r"^    \.word (\S+)", l)
        assert m, f"unexpected line in the table: {l!r}"
        words.append(m.group(1))
    out = []
    for i in range(COUNT):
        o = OFF + 16 * i
        b = rs[o:o + 16]
        b0, b1, b2, b3, eff, f5, f6, f7 = b[:8]
        shape, alt = struct.unpack_from("<II", b, 8)
        bshape, balt = struct.unpack_from("<II", bm, o + DELTA + 8)
        assert bm[o + DELTA:o + DELTA + 8] == b[:8] and (bshape, balt) == (shape + DELTA, alt + DELTA), hex(o)
        assert (f5, f6, f7) == (0xFF, 0xFF, 0xFF), hex(o)
        w = words[4 * i:4 * i + 4]
        assert int(w[0], 16) == struct.unpack_from("<I", b, 0)[0] and int(w[1], 16) == struct.unpack_from("<I", b, 4)[0], hex(o)
        assert w[2] == f"dat_{shape:08X}" and w[3] == f"dat_{alt:08X}", (w, hex(shape), hex(alt))
        out.append(f"    ncp_program {b0}, {b1}, {b2}, {b3}, {eff}, {w[2]}, {w[3]}   @ {i}: group {i // 4}")
    lines[start:start + 4 * COUNT] = out
    path.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    print(f"{SEG} 0x{BASE + OFF:08X}: {COUNT} NaviCust program records")


if __name__ == "__main__":
    main()
