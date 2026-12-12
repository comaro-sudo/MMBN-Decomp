#!/usr/bin/env python3
"""Batch-7 task 11: decode 18 opaque tables of code_07 / code_08 / code_09 (see include/b7_11.inc).

Each block replaces its `incrom` line (asserted present exactly once; a no-op when already replaced).
RS and BM bytes are asserted equal at the segment delta (0xC for all three segments).
Run from decomp/: python3 tools/emit_b7_11.py
Claude, 2026-12-12.
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
DELTA = 0xC
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()


def h(v):
    return f"0x{v:X}"


def s16(b, o):
    return struct.unpack_from("<h", b, o)[0]


def lab(off):
    return [f"    .global dat_{B + off:08X}", f"dat_{B + off:08X}:"]


def table(seg, off, size, rowsize, fn, labels=(), tail=None, pre=None):
    """Replace `incrom off,size` of seg. fn(row_bytes, index) -> source line(s)."""
    path = DECOMP / f"asm/{seg}.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{off:X}, 0x{size:X}\n"
    if text.count(line) != 1:
        print(f"{seg} 0x{B + off:08X}: not in incrom form, skipped")
        return 0
    assert rs[off:off + size] == bm[off + DELTA:off + DELTA + size], hex(off)
    out = []
    n = size // rowsize
    assert tail is not None or size % rowsize == 0
    labels = set(labels)
    for i in range(n):
        o = off + i * rowsize
        if i and o in labels:
            out += lab(o)
        r = fn(rs[o:o + rowsize], i)
        out += r if isinstance(r, list) else [r]
    if tail:
        o = off + n * rowsize
        out += tail(rs[o:off + size])
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"{seg} 0x{B + off:08X}: {size} B decoded")
    return size


def ptr_targets(tab, n):
    return [struct.unpack_from("<I", rs, tab + 4 * i)[0] - B for i in range(n)]


def main() -> None:
    tot = 0
    # code_07 0x080B0380: 28 x (x, y, z) s16.
    tot += table("code_07", 0xB0380, 0xA8, 6,
                 lambda r, i: f"    spawn_pos3 {s16(r,0)}, {s16(r,2)}, {s16(r,4)}   @ {i}")
    # code_07 0x080B0494: 68 path steps, targets from the 27-entry table at 0x080B0428.
    tgt = ptr_targets(0xB0428, 27)
    assert all(0xB0494 <= t < 0xB05A4 for t in tgt)
    tot += table("code_07", 0xB0494, 0x110, 4,
                 lambda r, i: f"    path_step {s16(r,0)}, {s16(r,2)}", labels=tgt)

    def pick(r, i):
        z = r.count(0)
        assert r == bytes([0]) * z + bytes([1]) * (16 - z), r
        return f"    pick16 {z}, {16 - z}"
    tot += table("code_07", 0xB84A0, 0x40, 16, pick)

    # code_07 0x080CD2A8: 15 rows of 9 + 1 pad byte.
    def k01(r, i):
        return "    t3_01_kind " + ", ".join(f"0x{x:02X}" for x in r) + f"   @ {i}"

    def pad1(b):
        assert b == b"\0"
        return ["    .byte 0   @ padding"]
    tot += table("code_07", 0xCD2A8, 0x88, 9, k01, tail=pad1)
    tot += table("code_07", 0xCD524, 0xD4, 4,
                 lambda r, i: "    t3_02_kind " + ", ".join(f"0x{x:02X}" for x in r) + f"   @ {i}")

    def k0b(r, i):
        assert r[11] == 0
        sp = struct.unpack_from("<I", r, 12)[0]
        a = ", ".join(f"0x{x:02X}" for x in r[:11])
        return f"    t3_0b_kind {a}, 0x{sp:08X}   @ {i}"
    tot += table("code_07", 0xCE5B0, 0x130, 16, k0b)
    tot += table("code_07", 0xCF3DC, 0x44, 4,
                 lambda r, i: "    spread_kind " + ", ".join(f"0x{x:02X}" for x in r) + f"   @ {i}")

    # code_08
    def boom(r, i):
        assert r[0] == 0 and r[3] == 0
        a, c = struct.unpack_from("<II", r, 4)
        return f"    boomerang_flight 0x{r[1]:02X}, 0x{r[2]:02X}, 0x{a:08X}, 0x{c:08X}   @ {i}"
    tot += table("code_08", 0xD31EC - 0xC + 0xC, 0x48, 12, boom)

    t2 = ptr_targets(0xE0F4C, 6)
    assert all(0xE0F64 <= t < 0xE0FC8 for t in t2)
    tot += table("code_08", 0xE0F64, 0x64, 20,
                 lambda r, i: "    hw10 " + ", ".join(f"0x{x:02X}" for x in struct.unpack("<10H", r)),
                 labels=t2)

    def eff(r, i):
        assert r[0] % 4 == 0
        return f"    effect {r[0] >> 2}, 0x{r[1]:02X}, {r[2]}, {r[3]}   @ {i:#04x}"
    tot += table("code_08", 0xE1698, 0x1BC, 4, eff)

    def sk8(r, i):
        m = struct.unpack_from("<I", r, 4)[0]
        return f"    spr_kind8 0x{r[0]:02X}, 0x{r[1]:02X}, {r[2]}, {r[3]}, 0x{m:X}   @ {i}"
    tot += table("code_08", 0xE23D8, 0x40, 8, sk8)

    def w6(r, i):
        w = struct.unpack("<6I", r)
        a = ", ".join(f"0x{x:X}" for x in w[:5])
        f = w[5]
        if f > B:
            assert f & 1 and f - 1 - B < 0x10000, hex(f)  # a code_00 thumb routine (RS == BM there)
            return f"    word6 {a}, sub_{f - 1:08X}   @ {i}"
        return f"    word6 {a}, 0x{f:X}   @ {i}"
    tot += table("code_08", 0xE409C, 0x48, 24, w6)

    def pck(r, i):
        w = struct.unpack_from("<4I", r, 4)
        return (f"    panel_changer_kind 0x{r[0]:02X}, 0x{r[1]:02X}, 0x{r[2]:02X}, 0x{r[3]:02X}, "
                + ", ".join(f"0x{x:X}" for x in w) + f"   @ {i}")
    tot += table("code_08", 0xE423C, 0x118, 20, pck)

    # code_09
    tot += table("code_09", 0xF3550, 0x48, 6,
                 lambda r, i: "    byte6 " + ", ".join(str(x) for x in r) + f"   @ {i}")
    tot += table("code_09", 0xF3598, 0x18, 8,
                 lambda r, i: "    byte8 " + ", ".join(str(x) for x in r) + f"   @ {i}")
    tot += table("code_09", 0xF5D20, 0x40, 16, pick)

    def slot(r, i):
        w = struct.unpack_from("<3i", r, 4)
        assert all(x & 0xFFFF == 0 for x in w)
        return f"    ui_slot {r[0]}, {r[1]}, {r[2]}, {r[3]}, {w[0] >> 16}, {w[1] >> 16}, {w[2] >> 16}   @ dat_{B + 0x103150 + 16 * i:08X}"
    tot += table("code_09", 0x103150, 0xB0, 16, slot, labels=[0x103150 + 16 * i for i in range(11)])
    tot += table("code_09", 0x1032DE, 0x60, 4,
                 lambda r, i: f"    xy_pair {s16(r,0)}, {s16(r,2)}   @ {i}")

    # 0x0810337A: 15 item bytes, 36 neighbour records from 0x08103389, two short lists.
    def nav(seg_off):
        def f(r, i):
            return "    nav4 " + ", ".join(f"0x{x:02X}" for x in r) + f"   @ {i}"
        return f
    path = DECOMP / "asm/code_09.s"
    text = path.read_text(encoding="utf-8")
    off, size = 0x10337A, 0xAA
    line = f"    incrom 0x{off:X}, 0x{size:X}\n"
    if text.count(line) == 1:
        assert rs[off:off + size] == bm[off + DELTA:off + DELTA + size]
        out = ["    .byte " + ", ".join(f"0x{x:02X}" for x in rs[off:off + 15]) + "   @ 15 item bytes"]
        base = off + 15
        assert base == 0x103389
        for i in range(36):
            out += lab(base + 4 * i)
            out.append("    nav4 " + ", ".join(f"0x{x:02X}" for x in rs[base + 4 * i:base + 4 * i + 4]) + f"   @ {i}")
        l1, l2 = base + 144, base + 144 + 5
        assert l1 == 0x103419 and l2 + 6 == off + size
        out += lab(l1) + ["    .byte " + ", ".join(f"0x{x:02X}" for x in rs[l1:l2])]
        out += lab(l2) + ["    .byte " + ", ".join(f"0x{x:02X}" for x in rs[l2:l2 + 6])]
        text = text.replace(line, "\n".join(out) + "\n", 1)
        path.write_text(text, encoding="utf-8", newline="\n")
        tot += size
        print("code_09 0x0810337A: 170 B decoded")
    print(f"total {tot} B")


if __name__ == "__main__":
    main()
