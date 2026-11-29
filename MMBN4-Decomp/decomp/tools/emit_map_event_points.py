#!/usr/bin/env python3
"""Emit BN4_FIRE_EVENT_POINTS (the FireBstr fire event; was BN4_MAP_EVENT_POINTS) (code_06 RS 0x080A481C, BM +0xC, 956 B) in place of its incrom.

Header: 20-byte records {u32 map (the game state's u16 at +4: group | id << 8), u32 list pointer,
u32 flag_a, u32 flag_b, u32 flag_c}, ended by a 16-byte zero record. Then the lists: 8-byte points
{s16 x, s16 y, s16 z, u8 group, u8 index}, each list ended by a point whose group is 0xFF.
Readers: sub_080A4BD8 (on map load: clears flags 0x9A0-0x9AF; for its map, needs flag_a set and flag_b
clear, then walks the points, testing flag_c and flag 0x98E + group, setting 0x110F + group) and
sub_080A5184 (counts a group's points whose flag 0x9A0 + index is clear). The maps are net areas and homepages; it looks like a collect-the-
items net event (not traced further, named neutrally).

List pointers become dat_ labels (RS address; BM shifts them by the segment delta, checked).
Claude, 2026-11-28. Run from decomp/: python3 tools/emit_map_event_points.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
BASE = 0x08000000
SEG, OFF, SIZE, DELTA = "code_06", 0xA481C, 0x3BC, 0xC


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / f"asm/{SEG}.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    assert text.count(line) == 1, line
    end = OFF + SIZE
    out, p, lists = [], OFF, []
    while True:
        m, lst, a, b, c = struct.unpack_from("<5I", rs, p)
        bvals = struct.unpack_from("<5I", bm, p + DELTA)
        if m == 0:
            assert rs[p:p + 16] == bytes(16) == bm[p + DELTA:p + DELTA + 16]
            out.append("    map_event_map_end")
            p += 16
            break
        assert bvals == (m, lst + DELTA, a, b, c), hex(p)
        assert BASE + OFF <= lst < BASE + end
        lists.append(lst - BASE)
        out.append(f"    map_event_map 0x{m:04X}, dat_{lst:08X}, 0x{a:X}, 0x{b:X}, 0x{c:X}")
        p += 20
    while p < end:
        assert p in lists, f"unreferenced bytes at {p:#x}"
        out += [f"    .global dat_{BASE + p:08X}", f"dat_{BASE + p:08X}:"]
        while True:
            x, y, z, g, i = struct.unpack_from("<hhhBB", rs, p)
            assert rs[p:p + 8] == bm[p + DELTA:p + DELTA + 8], hex(p)
            p += 8
            if g == 0xFF:
                assert (x, y, z, i) == (0, 0, 0, 0)
                out.append("    map_event_point_end")
                break
            out.append(f"    map_event_point {x}, {y}, {z}, 0x{g:02X}, {i}")
    assert p == end
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"{SEG} 0x{BASE + OFF:08X}: {len(set(lists))} point lists")


if __name__ == "__main__":
    main()
