#!/usr/bin/env python3
"""Batch-7 task 6: decode opaque code_05 blocks (RS 0x08073298..0x0808BD33) in place.

  - 0x08073298/0x080732F4/0x08073350 (84 B each): a `.4byte 0xFF` NPC-list end, then an NPC script that the
    NPC emitter never reached (the list-end word stopped the gap decoder).
  - 0x08073D4F (181 B): with the bogus `csc_b1 0x05, 0x00; csc_end` at 0x08073D4C, an Object_SpawnList list
    (referenced by `csc_b1_ptr 0x46, 0x00, dat_08073D4C`): 9 obj_spawn records plus the end word.
  - 0x08074385, 0x080744F3, 0x0808329E: map scripts; 0x08080E60: NPC script; 0x0808959F: cutscene script.
    All decode exactly with the family's own format_instr (RS == BM outside relocatable pointers).
  - 0x080758FC (96 B): the 16 step lists of dat_080758BC (TileAnim_StartList), 3 halfwords each.
  - 0x08079908 (222 B, a `.if VERSION_BM` copy): a 4-pointer list table; RS and BM differ only in the table
    words, so the version split goes away and the table is `.word dat_...`.
  - 0x08085C5B (97 B) with its neighbours: BN4_MAP_BACKDROPS, 21 pointers + 10 arrays of 16 bytes.
Each replacement asserts the exact old text, so a second run is a no-op.
Claude, 2026-12-12. Run from decomp/: python3 tools/emit_b7_06.py
"""
from pathlib import Path
import struct
import sys

DECOMP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(DECOMP / "tools"))
import emit_cutscene_scripts as csc  # noqa: E402
import emit_map_scripts as ms  # noqa: E402
import emit_npc_scripts as npc  # noqa: E402
import emit_spawn_lists as sl  # noqa: E402

B = 0x08000000
D = 0xC  # code_05 BM delta
SEG = "code_05"
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
path = DECOMP / f"asm/{SEG}.s"
text = path.read_text(encoding="utf-8")


def same(off, n):
    assert rs[off:off + n] == bm[off + D:off + D + n], f"RS != BM at 0x{off:X}"


def replace(old, new, what):
    global text
    if text.count(old) != 1:
        print(f"skip {what}: old text not found once")
        return
    text = text.replace(old, new, 1)
    print(f"done {what}")


def decode(mod, start, end, tag):
    out, p = [], start
    while p < end:
        r = mod.format_instr(rs, bm, p, D)
        assert r and p + r[0] <= end, f"{tag}: cannot decode at 0x{p:08X}"
        out.append(r[1])
        p += r[0]
    assert p == end
    return out


def gap(off, n, mod, name, skip_list_end=False):
    line = f"    incrom 0x{off:X}, 0x{n:X}\n"
    start = B + off
    pre = []
    if skip_list_end:
        assert rs[off:off + 4] == b"\xff\0\0\0" and bm[off + D:off + D + 4] == b"\xff\0\0\0"
        pre = ["    .4byte 0x000000FF   @ npc list end"]
        start += 4
    body = decode(mod, start, B + off + n, name)
    replace(line, "\n".join(pre + [f"    @ {name} script 0x{start:08X} (decoded gap)"] + body) + "\n", f"{name} 0x{B + off:08X}")


def main():
    global text
    # NPC scripts behind a list end
    for off in (0x73298, 0x732F4, 0x73350):
        gap(off, 0x54, npc, "npc", True)
    gap(0x80E60, 0x44, npc, "npc")
    # map scripts
    gap(0x74385, 0x51, ms, "map")
    gap(0x744F3, 0x47, ms, "map")
    gap(0x8329E, 0x5E, ms, "map")
    # cutscene script
    gap(0x8959F, 0x85, csc, "cutscene")

    # spawn list at 0x08073D4C
    old = ("    @ cutscene script 0x08073D4C..0x08073D4F\n    csc_b1 0x05, 0x00\n    csc_end\n"
           "    incrom 0x73D4F, 0xB5\n")
    same(0x73D4C, 0xB8)
    parsed = sl.parse_list(rs, bm, 0x73D4C, D)
    assert parsed and parsed[1] == 0xB8
    replace(old, "    .global dat_08073D4C\ndat_08073D4C:\n" + "\n".join(parsed[0]) + "\n", "spawn list 0x08073D4C")

    # TileAnim step lists
    same(0x758FC, 0x60)
    rows = [f"    .global dat_{B + 0x758FC + 6 * i:08X}\ndat_{B + 0x758FC + 6 * i:08X}:\n"
            "    tile_anim_row 0x%04X, 0x%04X, 0x%04X" % struct.unpack_from("<3H", rs, 0x758FC + 6 * i) for i in range(16)]
    replace("    incrom 0x758FC, 0x60\n", "\n".join(rows) + "\n", "tile anim lists 0x080758FC")

    # BN4_MAP_BACKDROPS
    a, b = text.find("dat_08085BD0:   @ BN4_MAP_BACKDROPS\n"), text.find("    incrom 0x85CC4, 0x8\n")
    if a >= 0 and b > a and "dat_08085C24:" not in text[a:b]:
        old = text[a:b]
        assert ".if" not in old and "dat_08085C24:" not in old
        same(0x85C24, 0xA0)
        ptrs = struct.unpack_from("<21I", rs, 0x85BD0)
        bptrs = struct.unpack_from("<21I", bm, 0x85BD0 + D)
        assert all(b_ == (r_ + D if r_ else 0) for r_, b_ in zip(ptrs, bptrs))
        assert ptrs[0] == B + 0x85C24
        out = ["dat_08085BD0:   @ BN4_MAP_BACKDROPS"]
        for i, v in enumerate(ptrs):
            out.append(f"    .4byte dat_{v:08X}   @ group 0x{0x80 + i:02X}" if v else f"    .4byte 0   @ group 0x{0x80 + i:02X}: none")
        assert sorted({v for v in ptrs if v}) == [B + 0x85C24 + 16 * k for k in range(10)]
        for k in range(10):
            o = 0x85C24 + 16 * k
            out += [f"    .global dat_{B + o:08X}", f"dat_{B + o:08X}:   @ backdrop per map, 16 maps",
                    "    .byte " + ", ".join(f"0x{x:02X}" for x in rs[o:o + 16])]
        assert rs[0x85CBC:0x85CC4] == b"\x08" * 8
        replace(old, "\n".join(out) + "\n", "BN4_MAP_BACKDROPS")
    else:
        print("skip BN4_MAP_BACKDROPS")

    # 0x08079908 list table: the VERSION_BM copy goes away
    s0 = "    .if VERSION_BM\n    incrom 0x79908, 0xDE\n"
    s1 = "    .else\n    incrom 0x79908, 0x10\n"
    i0 = text.find(s0)
    if i0 >= 0:
        i1 = text.find(s1, i0)
        i2 = text.find("    .endif\n", i1)
        tail = text[i1 + len(s1):i2]
        assert "dat_08079918:" in tail and ".if" not in tail and i1 - i0 < 6000
        w = struct.unpack_from("<4I", rs, 0x79908)
        assert w == (B + 0x79918, B + 0x79A0C, B + 0x79A4C, B + 0x79BA4)
        bw = struct.unpack_from("<4I", bm, 0x79908 + D)
        assert bw == tuple(x + D for x in w)
        assert rs[0x79918:0x79BA8] == bm[0x79918 + D:0x79BA8 + D]
        table = "".join(f"    .word dat_{x:08X}\n" for x in w)
        text = text[:i0] + table + tail + text[i2 + len("    .endif\n"):]
        print("done list table 0x08079908")
    else:
        print("skip list table 0x08079908")
    path.write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
