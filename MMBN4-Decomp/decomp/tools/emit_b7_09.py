#!/usr/bin/env python3
"""Batch 7 task 9: decode the table blocks of code_06 0x0809F7BC..0x080A5A86 (RS; BM +0xC).

Blocks (layouts from their readers in code_06; names tentative):
  0x0809F7BC  8 pick sets of 4 x {kind,val,0x3C,0xFF}  (dat_0809F79C -> sets; sub_0809F938)
  0x0809FB9C  4 net scene records of 0x30 B           (sub_0809FC6A: index*0x30)
  0x080A000C  key-list end + 6 sets of 16 (x,y,z) s16  (keys dat_0809FFDC -> 080A0010..080A0250)
  0x080A0B04  9 (x,y) 16.16 pairs, a 3x3 grid
  0x080A0E3C  4 records of 2 u16 ranges (the remaining 0x28 B are NPC bytecode and stay incrom)
  0x080A20F4  4 rectangles in 16.16 (sub_080A20A0)
  0x080A2178  3 object spawn lists (obj_spawn records of 20 B) behind dat_080A215C
  0x080A2430  4 item spot lists {x,y,flag,flag2} (dat_080A2420)
  0x080A2E54  4 net records of 0x2C B (sub_080A2F12)
  0x080A34A0  2 net records of 0x24 B (sub_080A34FA)
  0x080A3A40  3 net records of 0x16 B + 2 B pad (sub_080A3A96)
  0x080A58A4  4 tables of 12 B direction records (8, 24, 8, 24; ptr table dat_080A5FE8)
Each replaced text is asserted; a second run is a no-op. RS and BM bytes are checked (pointers via
merge_bm.bm_value). Macros: include/b7_09.inc.
Claude, 2026-12-12. Run from decomp/: python3 tools/emit_b7_09.py
"""
from pathlib import Path
import struct

import merge_bm

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
DELTA = 0xC
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()


def same(off: int, n: int) -> None:
    assert rs[off:off + n] == bm[off + DELTA:off + DELTA + n], f"RS/BM differ at {off:X}"


def f16(v: int) -> str:
    """s32 as 16.16: (n << 16) when the low half is 0, else hex."""
    if v & 0xFFFF == 0:
        return f"({v >> 16} << 16)"
    return f"0x{v & 0xFFFFFFFF:08X}"


def lab(a: int, note: str = "") -> list[str]:
    return [f"    .global dat_{a:08X}", f"dat_{a:08X}:" + (f"   @ {note}" if note else "")]


def swap(text: str, old: str, new: list[str]) -> str:
    assert text.count(old) == 1, old
    return text.replace(old, "\n".join(new) + "\n", 1)


def main() -> None:
    path = DECOMP / "asm/code_06.s"
    text = path.read_text(encoding="utf-8")
    if "pick_opt " in text:
        print("code_06: b7-09 already emitted")
        return
    done = []

    # 1. pick sets
    off = 0x9F7BC
    same(off, 0x80)
    out = []
    for s in range(8):
        o = off + 0x10 * s
        out += lab(B + o)
        for i in range(4):
            k, v, t, m = rs[o + 4 * i:o + 4 * i + 4]
            assert (t, m) == (0x3C, 0xFF)
            out.append(f"    pick_opt {k}, 0x{v:02X}, 0x{t:02X}, 0x{m:02X}")
    text = swap(text, "    incrom 0x9F7BC, 0x80\n", out)

    # 2. net scene records
    off = 0x9FB9C
    out = []
    for i in range(4):
        o = off + 0x30 * i
        d = struct.unpack_from("<12BhhiiiiiiII", rs, o)
        b = struct.unpack_from("<12BhhiiiiiiII", bm, o + DELTA)
        assert d[:20] == b[:20] and d[21] == b[21] == 0x02036800
        sym = f"dat_{d[20]:08X}"
        assert merge_bm.bm_value(sym) == b[20], sym
        a = [f"0x{x:02X}" for x in d[:12]] + [str(d[12]), str(d[13])] + [f16(x) for x in d[14:20]]
        out.append(f"    net_scene {', '.join(a)}, {sym}, 0x{d[21]:08X}   @ {i}")
    text = swap(text, "    incrom 0x9FB9C, 0xC0\n", out)

    # 3. spot sets
    off = 0xA000C
    same(off, 0x244)
    assert rs[off:off + 4] == bytes(4)
    out = ["    .4byte 0   @ key list end"]
    for s in range(6):
        o = 0xA0010 + 0x60 * s
        out += lab(B + o, f"spots, group 0x9{s // 3} map {s % 3}")
        v = struct.unpack_from("<48h", rs, o)
        for i in range(0, 48, 3):
            out.append(f"    spot3 {v[i]}, {v[i + 1]}, {v[i + 2]}")
    old = ("    incrom 0xA000C, 0x64\n    @ cutscene script 0x080A0070..0x080A007B\n"
           "    csc_b1_ptr 0x50, 0x00, 0x0000013A\n    csc_b3 0x3C, 0x00, 0xCC, 0x00\n    csc_end\n"
           "    incrom 0xA007B, 0x175\n    @ cutscene script 0x080A01F0..0x080A01F8\n"
           "    csc_b2_ptr 0x48, 0x00, 0x04, 0x0E000001\n    csc_end\n    incrom 0xA01F8, 0x58\n")
    text = swap(text, old, out)

    # 4. 3x3 grid
    off = 0xA0B04
    same(off, 0x48)
    v = struct.unpack_from("<18i", rs, off)
    out = [f"    pos_pair {f16(v[i])}, {f16(v[i + 1])}" for i in range(0, 18, 2)]
    text = swap(text, "    incrom 0xA0B04, 0x48\n", out)

    # 5. ranges
    off = 0xA0E3C
    same(off, 0x20)
    out = []
    for i in range(4):
        r = struct.unpack_from("<4H", rs, off + 8 * i)
        out.append("    range2 " + ", ".join(f"0x{x:X}" for x in r))
    out.append("    incrom 0xA0E5C, 0x28")
    text = swap(text, "    incrom 0xA0E3C, 0x48\n", out)

    # 6. rectangles
    off = 0xA20F4
    same(off, 0x40)
    out = [f"    rect16 " + ", ".join(f16(x) for x in struct.unpack_from("<4i", rs, off + 16 * i)) for i in range(4)]
    text = swap(text, "    incrom 0xA20F4, 0x40\n", out)

    # 7. object spawn lists
    same(0xA2178, 0x264)
    old = ("    @ cutscene script 0x080A2178..0x080A217B\n    csc_b1 0x05, 0x17\n    csc_end\n"
           "    incrom 0xA217B, 0xB1\n    @ npc script 0x080A222C..0x080A2230\n    .4byte 0x000000FF   @ npc list end\n"
           "    @ cutscene script 0x080A2230..0x080A2233\n    csc_b1 0x05, 0x17\n    csc_end\n"
           "    incrom 0xA2233, 0xD9\n    @ npc script 0x080A230C..0x080A2310\n    .4byte 0x000000FF   @ npc list end\n"
           "    @ cutscene script 0x080A2310..0x080A2313\n    csc_b1 0x05, 0x17\n    csc_end\n"
           "    incrom 0xA2313, 0xC9\n")
    out = []
    for start, end in ((0xA2178, 0xA222C), (0xA2230, 0xA230C), (0xA2310, 0xA23D8)):
        out += lab(B + start)
        for o in range(start, end, 20):
            k, a, u, x, y, z, p = struct.unpack_from("<BBHiiiI", rs, o)
            out.append(f"    obj_spawn 0x{k:02X}, 0x{a:02X}, 0x{u:04X}, {f16(x)}, {f16(y)}, {f16(z)}, 0x{p:X}")
        assert struct.unpack_from("<I", rs, end)[0] == 0xFF
        out.append("    obj_spawn_end")
    text = swap(text, old, out)

    # 8. item spot lists
    off = 0xA2430
    same(off, 0xA0)
    out = []
    for start, end in ((0xA2430, 0xA2450), (0xA2450, 0xA2478), (0xA2478, 0xA24A0), (0xA24A0, 0xA24D0)):
        out += lab(B + start)
        o = start
        while True:
            x, y, f1, f2 = struct.unpack_from("<hhHH", rs, o)
            o += 8
            if f1 == 0:
                assert (x, y, f2) == (0, 0, 0)
                out.append("    item_spot_end")
                break
            out.append(f"    item_spot {x}, {y}, 0x{f1:04X}, 0x{f2:04X}")
        assert o == end
    text = swap(text, "    incrom 0xA2430, 0xA0\n", out)

    # 9. net records 0x2C
    off = 0xA2E54
    same(off, 0xB0)
    old = ("    @ cutscene script 0x080A2E54..0x080A2E59\n    csc_b3 0x24, 0x2A, 0x7E, 0x01\n    csc_end\n"
           "    incrom 0xA2E59, 0xAB\n")
    out = []
    for i in range(4):
        d = struct.unpack_from("<BBHiiiiii3h5H", rs, off + 0x2C * i)
        a = [f"0x{d[0]:02X}", f"0x{d[1]:02X}", f"0x{d[2]:04X}"] + [f16(x) for x in d[3:9]] + [str(x) for x in d[9:12]] + [f"0x{x:04X}" for x in d[12:]]
        out.append(f"    net_rec2c {', '.join(a)}   @ {i}")
    text = swap(text, old, out)

    # 10. net records 0x24
    off = 0xA34A0
    same(off, 0x48)
    out = []
    for i in range(2):
        d = struct.unpack_from("<12h6B3h", rs, off + 0x24 * i)
        out.append(f"    net_rec24 {', '.join(str(x) for x in d[:12])}, {', '.join(str(x) for x in d[12:18])}, "
                   f"{', '.join(str(x) for x in d[18:])}   @ {i}")
    text = swap(text, "    incrom 0xA34A0, 0x48\n", out)

    # 11. net records 0x16
    off = 0xA3A40
    same(off, 0x44)
    assert rs[off + 0x42:off + 0x44] == bytes(2)
    out = []
    for i in range(3):
        d = struct.unpack_from("<9h4B", rs, off + 0x16 * i)
        out.append(f"    net_rec16 {', '.join(str(x) for x in d[:9])}, {', '.join(f'0x{x:02X}' for x in d[9:])}   @ {i}")
    out.append("    .hword 0   @ pad")
    text = swap(text, "    incrom 0xA3A40, 0x44\n", out)

    # 12. direction record tables
    same(0xA58A4, 0x300)
    old = ("    @ cutscene script 0x080A58A4..0x080A58A6\n    csc_op 0x08\n    csc_end\n    incrom 0xA58A6, 0x5E\n"
           "    @ cutscene script 0x080A5904..0x080A5906\n    csc_op 0x08\n    csc_end\n    incrom 0xA5906, 0x11E\n"
           "    @ cutscene script 0x080A5A24..0x080A5A26\n    csc_op 0x0C\n    csc_end\n    incrom 0xA5A26, 0x5E\n"
           "    @ cutscene script 0x080A5A84..0x080A5A86\n    csc_op 0x0C\n    csc_end\n    incrom 0xA5A86, 0x11E\n")
    out = []
    for start, n in ((0xA58A4, 8), (0xA5904, 24), (0xA5A24, 8), (0xA5A84, 24)):
        if start != 0xA58A4:
            out += lab(B + start)
        for i in range(n):
            a, x, y = struct.unpack_from("<Iii", rs, start + 12 * i)
            out.append(f"    dir_rec 0x{a:X}, {f16(x)}, {f16(y)}")
    if old in text:  # emit_b7_10 decodes this span (as mv_step) when it runs first, as regen.sh does
        text = swap(text, old, out)

    path.write_text(text, encoding="utf-8", newline="\n")
    print("code_06: b7-09 emitted 12 table groups")


if __name__ == "__main__":
    main()
