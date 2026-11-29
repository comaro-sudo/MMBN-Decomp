#!/usr/bin/env python3
"""Emit BN4_SPAWN_SPOTS (code_06 RS 0x080A255C, BM +0xC, 512 B) as spawn_spot rows.

docs/re/code06-tables.md (block 3): sub_080A2B04 looks the current map up in dat_080A2538 ({u32 map key
0x0082..0x0382, set pointer}, written as anim_frame lines by the generic decoder) and picks one of 32 (x, y)
s16 pairs of that map's set, then spawns ObjectKind5 kind 0x30. Four sets of 0x80 bytes, for map group 0x82
maps 0-3 (the Meteor Comp). The decoder had read the first 8 bytes of set 0 as a cutscene line
(`csc_b2_ptr ...; csc_end_alt`); this tool replaces that pair and the incrom after it, checking the bytes.
Content RS == BM.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_spawn_spots.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
OFF, DELTA = 0xA255C, 0xC
OLD = """    @ cutscene script 0x080A255C..0x080A2564
    csc_b2_ptr 0x48, 0x00, 0x7A, 0x68000E01
    csc_end_alt
    incrom 0xA2564, 0x1F8
"""


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_06.s"
    text = path.read_text(encoding="utf-8")
    if text.count(OLD) != 1:
        print("code_06: BN4_SPAWN_SPOTS not in its old form, skipped")
        return
    assert rs[OFF:OFF + 0x200] == bm[OFF + DELTA:OFF + DELTA + 0x200]
    out = []
    for s in range(4):
        o = OFF + 0x80 * s
        out += [f"    .global dat_{B + o:08X}", f"dat_{B + o:08X}:   @ BN4_SPAWN_SPOTS: map (82,{s:02X})"]
        pts = struct.unpack_from("<64h", rs, o)
        for i in range(0, 64, 8):
            out.append("    " + "; ".join(f"spawn_spot {pts[j]}, {pts[j + 1]}" for j in range(i, i + 8, 2)))
    text = text.replace(OLD, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print("code_06 0x080A255C: 4 spawn-spot sets of 32")


if __name__ == "__main__":
    main()
