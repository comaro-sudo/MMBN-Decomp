#!/usr/bin/env python3
"""Emit the follower-sprite path lists 0-22 of dat_080AFDC8 (code_06 RS 0x080AFE34, BM +0xC, 826 B).

docs/re/code06-tables.md (block 1): dat_080AFDC8 is 27 pointers to lists of 14-byte steps (7 s16:
dx0, dy0, dx4, dy6, turn, ox, oy), read by sub_080B0350 and the follower code in code_07 (called from
sub_0809F2FC). Lists 0-22 fill this incrom exactly (59 steps); lists 23-26 follow and are still decoded as
cutscene lines by the generic decoder (byte-correct, left alone). Labels at every list start.
Content RS == BM. Macro: include/data_macros.inc (follower_step).
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_follower_paths.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
OFF, SIZE, DELTA, PTRS = 0xAFE34, 0x33A, 0xC, 0xAFDC8


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_06.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    assert text.count(line) == 1, line
    assert rs[OFF:OFF + SIZE] == bm[OFF + DELTA:OFF + DELTA + SIZE] and SIZE % 14 == 0
    starts = {struct.unpack_from("<I", rs, PTRS + 4 * i)[0] - B: i for i in range(27)}
    assert all((s - OFF) % 14 == 0 for s in starts if OFF <= s < OFF + SIZE)
    out = []
    for o in range(OFF, OFF + SIZE, 14):
        if o in starts:
            out += [f"    .global dat_{B + o:08X}", f"dat_{B + o:08X}:   @ path {starts[o]}"]
        v = struct.unpack_from("<7h", rs, o)
        out.append("    follower_step " + ", ".join(str(x) for x in v))
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"code_06 0x080AFE34: {SIZE // 14} follower steps")


if __name__ == "__main__":
    main()
