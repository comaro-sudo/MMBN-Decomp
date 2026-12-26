#!/usr/bin/env python3
"""Batch 10 task 1: alignment padding left as incrom.

After variable-length scripts and tables the ROM pads with 1-3 zero bytes up to the next 4-byte boundary,
where the next table, script or literal pool starts. The generic decoders left those bytes as
`incrom OFF, N`. Each one becomes `.fill N, 1, 0x00   @ alignment padding`, the form the camera-script and
cutscene blocks already use.

A line is replaced only when: N is 1..3, OFF + N is a multiple of 4, the bytes are zero in Red Sun and in
Blue Moon (at the segment's SEG_BM_DELTA), and the line is outside `.if VERSION_*` blocks. code_10 is left
alone (it has several BM deltas). Safe to run twice (a second run finds nothing).
Survey: docs/re/batch10-survey.md (672 spans, 1,355 B). Claude, 2026-12-25. Run from decomp/:
python3 tools/emit_b10_01.py
"""
from pathlib import Path
import re

DECOMP = Path(__file__).resolve().parents[1]
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
INC = re.compile(r"^(\s*)incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)\s*$")
DELTA = re.compile(r"^\s*\.set SEG_BM_DELTA, (0x[0-9A-Fa-f]+|\d+)")


def main():
    total_n = total_b = 0
    for f in sorted((DECOMP / "asm").glob("code_*.s")):
        if f.stem == "code_10":
            continue
        lines = f.read_text(encoding="utf-8").split("\n")
        deltas = [int(m[1], 0) for m in (DELTA.match(l) for l in lines) if m]
        if len(deltas) != 1:
            continue
        delta = deltas[0]
        depth = 0
        n = b = 0
        for i, ln in enumerate(lines):
            s = ln.strip()
            if s.startswith(".if"):
                depth += 1
            elif s.startswith(".endif"):
                depth -= 1
            if depth:
                continue
            m = INC.match(ln)
            if not m:
                continue
            off, size = int(m[2], 16), int(m[3], 16)
            if not (1 <= size <= 3 and (off + size) % 4 == 0):
                continue
            if any(rs[off:off + size]) or any(bm[off + delta:off + delta + size]):
                continue
            lines[i] = f"{m[1]}.fill {size}, 1, 0x00   @ alignment padding"
            n += 1
            b += size
        if n:
            f.write_text("\n".join(lines), encoding="utf-8", newline="\n")
            print(f"{f.stem}: {n} paddings, {b} B")
        total_n += n
        total_b += b
    print(f"alignment padding: {total_n} lines, {total_b} B")


if __name__ == "__main__":
    main()
