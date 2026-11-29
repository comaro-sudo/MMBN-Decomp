#!/usr/bin/env python3
"""Emit BN4_MARKER_PATHS (code_09 RS 0x0810379C, BM +0xC, 340 B) as one byte line per path.

docs/re/misc-tables.md (block C): the walking paths of a map-screen marker (game mode 8; reader
sub_081034A0..sub_081035E4, state 0x0200D908). Each path is the current node, the nodes to walk and 0xFF,
zero-padded to 4 bytes: the shared empty path (FF 00 00 00), 20 variant-0 paths between endpoints 0-4 and
30 variant-1 paths {from, to, FF, 00} between endpoints 0-5. Every path start gets a dat_ label (the pointer
rows reference them). Content RS == BM.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_marker_paths.py
"""
from pathlib import Path

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
OFF, SIZE, DELTA = 0x10379C, 0x154, 0xC


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_09.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    assert text.count(line) == 1, line
    assert rs[OFF:OFF + SIZE] == bm[OFF + DELTA:OFF + DELTA + SIZE]
    out, p, n = [], OFF, 0
    while p < OFF + SIZE:
        q = rs.index(0xFF, p)
        nodes = list(rs[p:q + 1])
        pad = (-(q + 1 - p)) % 4
        assert rs[q + 1:q + 1 + pad] == bytes(pad), hex(p)
        if p != OFF or f"dat_{B + OFF:08X}:" not in text:
            out += [f"    .global dat_{B + p:08X}", f"dat_{B + p:08X}:"]
        out.append("    .byte " + ", ".join(f"{v}" if v != 0xFF else "0xFF" for v in nodes)
                   + ("" if not pad else ", " + ", ".join("0" * 1 for _ in range(pad))) + f"   @ path {n}")
        p = q + 1 + pad
        n += 1
    assert p == OFF + SIZE
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"code_09 0x0810379C: {n} marker paths")


if __name__ == "__main__":
    main()
