#!/usr/bin/env python3
"""Emit the block at code_01 RS = BM 0x0801EB58 (472 B) in place of its incrom.

docs/re/misc-tables.md (block A):
- 0x0801EB58: three 4-colour BGR555 sets (white, green, red; colour 2 grey) that sub_0801E670 DMAs to
  0x03002B90, chosen by sub_0801E656 from a +0x40 word (0, 1, 2);
- 0x0801EB70: a pointer to the tile strip that follows; 0x0801EB74: 30 halfword tile entries (no reader
  found for the pointer or the strip; tentative);
- 0x0801EBB0..0x0801ED30: six 64-byte weighted pick tables (BN4_DROP_PICK_TABLES), picked by sub_0801DF38
  through dat_0801DF9C[2 * category + low HP] with RNG & 0x3F; each byte is a chip id (code '*').
Labels for every address the code uses; content checked equal in both ROMs.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_drop_picks.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
OFF, SIZE = 0x1EB58, 0x1D8
B = 0x08000000


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_01.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    assert text.count(line) == 1, line
    assert rs[OFF:OFF + SIZE] == bm[OFF:OFF + SIZE]
    assert struct.unpack_from("<I", rs, 0x1EB70)[0] == B + 0x1EB74
    out = []
    for k, name in enumerate(("white", "green", "red")):
        out.append("    .hword " + ", ".join(f"0x{v:04X}" for v in struct.unpack_from("<4H", rs, OFF + 8 * k)) + f"   @ colour set {k} ({name})")
    out.append("    .word dat_0801EB74")
    out += ["    .global dat_0801EB74", "dat_0801EB74:"]
    hw = struct.unpack_from("<30H", rs, 0x1EB74)
    for i in range(0, 30, 10):
        out.append("    .hword " + ", ".join(f"0x{v:04X}" for v in hw[i:i + 10]))
    for t in range(6):
        o = 0x1EBB0 + 64 * t
        out += [f"    .global dat_{B + o:08X}", f"dat_{B + o:08X}:   @ BN4_DROP_PICK_TABLES[{t}]"]
        for r in range(4):
            out.append("    .byte " + ", ".join(f"0x{v:02X}" for v in rs[o + 16 * r:o + 16 * (r + 1)]))
    assert 0x1EBB0 + 64 * 6 == OFF + SIZE
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print("code_01 0x0801EB58: colour sets, tile strip, 6 drop pick tables")


if __name__ == "__main__":
    main()
