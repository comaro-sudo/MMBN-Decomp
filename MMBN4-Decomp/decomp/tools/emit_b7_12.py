#!/usr/bin/env python3
"""Batch 7 task 12: tables in code_09 / code_10 (RS 0x081038FC..0x0810F2C0), replacing their incrom lines.

code_09 (BM delta 0xC): 0x1038FC 25 (x, y) points; 0x104590 pos4 table; 0x106718 u16 tail + three 32 B arrays.
code_10 (BM delta 0x14): 0x10A838 (ptr, id) lists; 0x10C10C pos4 table; 0x10D084 13 menu-sprite records;
0x10EB48 5 x 16 B records; 0x10ED94 3 x 20 B + 12 B; 0x10F130 2 x 48 B; 0x10F2C0 7 x 40 B.
Skipped: code_09 0x1079E4/0x107A94/0x107B04 (OAM entries). Macros: include/b7_12.inc.
Blocks with ROM pointers differ between RS and BM only in those pointers, which become dat_ labels.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_b7_12.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()


def sub(seg, off, size, delta, same, gen):
    path = DECOMP / f"asm/{seg}.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{off:X}, 0x{size:X}\n"
    if text.count(line) != 1:
        print(f"{seg} 0x{B + off:08X}: already done")
        return
    if same:
        assert rs[off:off + size] == bm[off + delta:off + delta + size], hex(off)
    lines = gen(rs[off:off + size])
    text = text.replace(line, "\n".join(lines) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"{seg} 0x{B + off:08X}: {size} B")


def h(v):
    return f"0x{v:X}"


def isptr(v):
    return B <= v < B + 0x2000000


def ptr(v):
    assert isptr(v)
    return f"dat_{v:08X}"


def fx(v):
    v = struct.unpack("<i", struct.pack("<I", v))[0]
    assert v % 0x10000 == 0
    return str(v // 0x10000)


def xy_points(b):
    v = struct.unpack("<50H", b)
    return [f"    xy_point {v[i]}, {v[i + 1]}   @ {i // 2}" for i in range(0, 50, 2)]


def pos4(b):
    return ["    pos4 " + ", ".join(map(str, struct.unpack_from("<8H", b, 16 * r))) + f"   @ {r}"
            for r in range(8)]


def code09_106718(b):
    assert b[:8] == bytes([0x80, 1, 0x80, 1, 0x80, 1, 0xB0, 0]) and len(b) == 104
    out = ["    .hword 0x0180, 0x0180, 0x0180, 0x00B0   @ tail of the u16 table dat_08106716 (5 entries, 0x0020 first)"]
    for i, (n, v) in enumerate([(1, 6), (7, 4), (3, 3)]):
        assert b[8 + 32 * i:40 + 32 * i] == bytes([v]) * n + bytes(32 - n), i
        a = 0x08106720 + 32 * i
        out += [f"    .global dat_{a:08X}", f"dat_{a:08X}:   @ 32 flag bytes"]
        out += [f"    .fill {n}, 1, {v}", f"    .fill {32 - n}, 1, 0"]
    return out


def pairs_lists(b):
    w = struct.unpack("<23I", b)
    out = ["    .4byte 0   @ end of the list before"]
    i, addr = 1, 0x0810A838 + 4
    while i < 23:
        out += [f"    .global dat_{addr:08X}", f"dat_{addr:08X}:"]
        while w[i] != 0:
            out.append(f"    ew_pair 0x{w[i]:08X}, 0x{w[i + 1]:X}")
            i += 2
            addr += 8
        out.append("    .4byte 0")
        i += 1
        addr += 4
    assert i == 23 and addr == 0x0810A838 + 0x5C
    return out


def menu_recs(b):
    out = []
    for i in range(13):
        r = b[22 * i:22 * i + 22]
        args = [h(x) for x in r[:16]] + [h(x) for x in struct.unpack_from("<3H", r, 16)]
        out.append("    menu_sprite_rec " + ", ".join(args) + f"   @ {i}")
    assert b[286:] == b"\0\0"
    out.append("    .hword 0")
    return out


def obj16(b):
    out = []
    for i in range(5):
        p, a, c, d = struct.unpack_from("<4I", b, 16 * i)
        out.append(f"    obj_rec16 {ptr(p)}, {h(a)}, {h(c)}, {h(d)}   @ {i}")
    return out


def fx_obj20(b):
    out = []
    for i in range(3):
        x, y, z, p, lo, hi = struct.unpack_from("<4I2H", b, 20 * i)
        out.append(f"    fx_obj20 {fx(x)}, {fx(y)}, {fx(z)}, {ptr(p)}, {h(lo)}, {h(hi)}   @ {i}")
    x, y, z = struct.unpack_from("<3I", b, 60)
    out.append(f"    fx_xyz {fx(x)}, {fx(y)}, {fx(z)}   @ first 12 B of the next record")
    return out


def fxload(b):
    out = []
    for i in range(2):
        w = struct.unpack_from("<12I", b, 48 * i)
        args = [fx(w[0]), fx(w[1]), fx(w[2])] + [ptr(v) if isptr(v) else h(v) for v in w[3:]]
        out.append("    fx_load48 " + ", ".join(args) + f"   @ {i}")
    return out


def fxconst(b):
    out = []
    for i in range(7):
        w = struct.unpack_from("<10I", b, 40 * i)
        assert w[:6] == (0x10000, 0x4000, 0x8000, 0x800, 0x60000, 0x8000), i
        out.append(f"    fx_const40 {fx(w[6])}, {fx(w[7])}, {fx(w[8])}, {h(w[9])}   @ {i}")
    return out


def main() -> None:
    sub("code_09", 0x1038FC, 0x64, 0xC, True, xy_points)
    sub("code_09", 0x104590, 0x80, 0xC, True, pos4)
    sub("code_09", 0x106718, 0x68, 0xC, True, code09_106718)
    sub("code_10", 0x10A838, 0x5C, 0x14, True, pairs_lists)
    sub("code_10", 0x10C10C, 0x80, 0x14, True, pos4)
    sub("code_10", 0x10D084, 0x120, 0x14, True, menu_recs)
    sub("code_10", 0x10EB48, 0x50, 0x14, False, obj16)
    sub("code_10", 0x10ED94, 0x48, 0x14, False, fx_obj20)
    sub("code_10", 0x10F130, 0x60, 0x14, False, fxload)
    sub("code_10", 0x10F2C0, 0x118, 0x14, True, fxconst)


if __name__ == "__main__":
    main()
