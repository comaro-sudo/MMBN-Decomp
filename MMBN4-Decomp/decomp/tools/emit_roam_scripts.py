#!/usr/bin/env python3
"""Emit the roaming-sprite movement scripts (code_06 RS 0x080A3DCC, BM +0xC, 400 B) in place of their incrom.

docs/re/code06-tables.md (block 4). The block starts with the end of the pick lists of dat_080A3D68 (the
last entry's weight and the {0, 0} terminator, 12 bytes), then eight scripts of u16 ops interpreted by
sub_080A3FF8: 0x00 set x,y; 0x04 glide x,y,frames; 0x08 chase entity n,frames; 0x0C end; 0x10 idle;
0x14 wait frames; 0x18 face2. The tool parses every script, asserts each ends where the next starts and the
last at 0x080A3F5C, and labels each script. Content RS == BM (no pointers inside).
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_roam_scripts.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
OFF, SIZE, DELTA = 0xA3DCC, 0x190, 0xC
SCRIPTS = [0xA3DD8, 0xA3E10, 0xA3E3C, 0xA3E4A, 0xA3E82, 0xA3EB2, 0xA3EF2, 0xA3F1A]
OPS = {0x00: ("rm_set", 2), 0x04: ("rm_glide", 3), 0x08: ("rm_chase", 2), 0x0C: ("rm_end", 0),
       0x10: ("rm_idle", 0), 0x14: ("rm_wait", 1), 0x18: ("rm_face2", 0)}


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_06.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    # a full regen.sh first carves the first 8 bytes as a tile-anim terminator (anim_end 0x20, 0)
    split = f"    anim_end 0x20, 0\n    incrom 0x{OFF + 8:X}, 0x{SIZE - 8:X}\n"
    if text.count(line) == 0 and text.count(split) == 1:
        assert struct.unpack_from("<2I", rs, OFF) == (0x20, 0)
        line = split
    assert text.count(line) == 1, line
    assert rs[OFF:OFF + SIZE] == bm[OFF + DELTA:OFF + DELTA + SIZE]
    w = struct.unpack_from("<3I", rs, OFF)
    out = [f"    .word 0x{w[0]:X}   @ the last pick entry's weight (dat_080A3DA8 list)", f"    .word 0x{w[1]:X}, 0x{w[2]:X}   @ pick-list terminator"]
    end = OFF + SIZE
    for k, s in enumerate(SCRIPTS):
        stop = SCRIPTS[k + 1] if k + 1 < len(SCRIPTS) else end
        out += [f"    .global dat_{B + s:08X}", f"dat_{B + s:08X}:   @ roam script {k}"]
        p = s
        while p < stop:
            op = struct.unpack_from("<H", rs, p)[0]
            name, n = OPS[op]
            args = struct.unpack_from(f"<{n}h", rs, p + 2)
            out.append(f"    {name}" + (" " + ", ".join(str(a) for a in args) if args else ""))
            p += 2 + 2 * n
        assert p == stop, (hex(s), hex(p), hex(stop))
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print("code_06 0x080A3DCC: 8 roam scripts")


if __name__ == "__main__":
    main()
