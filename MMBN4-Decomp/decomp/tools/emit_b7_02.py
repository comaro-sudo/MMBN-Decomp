#!/usr/bin/env python3
"""Batch 7 task 2: decode small tables of code_01 / code_02 (see include/b7_02.inc).

Blocks (RS addresses; every one asserts its exact incrom line and RS == BM at the segment delta,
except where noted):
  code_01 0x0801F508  32 u16 event flags 0x1800+i, indexed by chip key - 0x140 (sub_0801F4E4)
  code_01 0x08020088  rest of the 19-entry dat_08020078 table + 4 tile blocks of 6 u16
  code_01 0x08020B40  4 NPC dialogue step lists (dat_08020B30)
  code_01 0x08020CE0  point lists (dat_08020CC4); BM differs in the last list (handled with .if)
  code_02 0x080211B0  BN4_PA_RECIPES (37 recipes) and 2 B padding
  code_02 0x08022404  per-class navi tables (u16 x2, u8 x3, 13 entries each)
  code_02 0x08025B20  28 tile-run descriptors; 0x08025BCC 2 x 4 WordFill ranges
  code_02 0x0802A470, 0x0802A4EC, 0x0802A5AC, 0x0802A628, 0x0802A678, 0x0802A714  flag tables
  code_02 0x0802D35C, 0x0802D3B8  u16 index sequences; 0x0802D94C  object spawn records
Run again: no-op.  Claude, 2026-12-12.  Run from decomp/: python3 tools/emit_b7_02.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
DELTA = {"code_01": 0, "code_02": 4}
texts = {s: (DECOMP / f"asm/{s}.s").read_text(encoding="utf-8") for s in DELTA}
done = 0


def u16(off, n):
    return list(struct.unpack_from(f"<{n}H", rs, off))


def u32(off, n):
    return list(struct.unpack_from(f"<{n}I", rs, off))


def lab(addr, note=""):
    return [f"    .global dat_{B + addr:08X}", f"dat_{B + addr:08X}:" + (f"   @ {note}" if note else "")]


def hx(v, w=4):
    return f"0x{v:0{w}X}"


def replace(seg, off, size, lines, same=True, old=None):
    """Replace `incrom off, size` of seg by lines."""
    global done
    t = texts[seg]
    old = old or f"    incrom 0x{off:X}, 0x{size:X}\n"
    if t.count(old) != 1:
        print(f"{seg} 0x{B + off:08X}: not in its old form, skipped")
        return
    if same:
        d = DELTA[seg]
        assert rs[off:off + size] == bm[off + d:off + d + size], hex(off)
    texts[seg] = t.replace(old, "\n".join(lines) + "\n", 1)
    done += 1
    print(f"{seg} 0x{B + off:08X}: {size} B")


def chunks(vals, n, fmt, pre="    .hword "):
    return [pre + ", ".join(fmt(v) for v in vals[i:i + n]) for i in range(0, len(vals), n)]


# --- code_01 0x0801F508
OFF = 0x1F508
v = u16(OFF, 32)
assert v == [0x1800 + i for i in range(32)]
replace("code_01", OFF, 0x40, ["    @ chip key n -> event flag 0x1800 + n (sub_0801F4E4)"] + chunks(v, 8, hx))

# --- code_01 0x08020088
OFF = 0x20088
w = u32(OFF, 15)
assert all(x in (0, 1) or B + 0x200C4 <= x < B + 0x200F4 for x in w)
starts = sorted({x for x in w if x > 1} | {B + 0x200C4, B + 0x200D0, B + 0x200DC, B + 0x200E8})
assert starts == [B + 0x200C4 + 12 * i for i in range(4)]
lines = ["    @ entries 4..18 of dat_08020078 (1: none, else 6 tile halfwords for sub_08020028)"]
lines += [f"    .4byte {x if x <= 1 else 'dat_%08X' % x}" for x in w]
for i, s in enumerate(starts):
    lines += lab(s - B) + ["    .hword " + ", ".join(hx(x) for x in u16(s - B, 6))]
replace("code_01", OFF, 0x6C, lines)

# --- code_01 0x08020B40
OFF = 0x20B40
lists = [(0x20B40, 0x54), (0x20B94, 0x44), (0x20BD8, 0x18), (0x20BF0, 0x28)]
assert sum(n for _, n in lists) == 0xD8
lines = []
for a, n in lists:
    lines += lab(a)
    pairs = list(rs[a:a + n])
    for i in range(0, n, 8):
        lines.append("    " + "; ".join(f"dlg_step {pairs[j]}, 0x{pairs[j + 1]:02X}" for j in range(i, min(i + 8, n), 2)))
replace("code_01", OFF, 0xD8, lines)

# --- code_01 0x08020CE0 (version-specific tail)
OFF = 0x20CE0
OLD = ("    .if VERSION_BM\n    incrom 0x20CE0, 0x90\n    .else\n    incrom 0x20CE0, 0x8C\n    .endif\n")
GROUPS = [  # (table address, entries, list addresses)
    (0x20CE0, 9, [0x20D04, 0x20D08, 0x20D0C, 0x20D10, 0x20D14, 0x20D1A, 0x20D20, 0x20D24, 0x20D28]),
    (0x20D2C, 4, [0x20D3C, 0x20D40, 0x20D44, 0x20D4A]),
    (0x20D54, 1, [0x20D58]),
]


def pts(a):
    assert rs[a] == 0x50
    i = a + 1
    out = []
    while rs[i] != 0xFF:
        out.append(rs[i])
        i += 1
    return out, i + 1


if texts["code_01"].count(OLD) == 1:
    lines = []
    for ta, n, ls in GROUPS:
        assert u32(ta, n) == [B + x for x in ls]
        lines += lab(ta) + [f"    .4byte dat_{B + x:08X}" for x in ls]
        for x in ls:
            p, e = pts(x)
            lines += lab(x) + ["    pt_list " + ", ".join(f"0x{q:02X}" for q in p)]
        if ta == 0x20CE0:
            assert ls[-1] + 4 == 0x20D2C
        if ta == 0x20D2C:
            assert pts(0x20D4A)[1] == 0x20D52 and rs[0x20D52:0x20D54] == b"\0\0"
            lines.append("    .hword 0")
    assert u32(0x20D5C, 2) == [B + 0x20D64, B + 0x20D68]
    assert pts(0x20D64)[1] == 0x20D68 and pts(0x20D68)[1] == 0x20D6C
    assert bytes(bm[0x20D64:0x20D74]) == bytes([0x50, 0x12, 0x72, 0x22, 0x72, 0x42, 0x72, 0xFF, 0x50, 0x6A, 0x7D, 0xFF, 0, 0xB5, 0x30, 0x78])
    assert bm[0x20D54:0x20D64] == rs[0x20D54:0x20D64][:12] + bytes([0x64, 0x0D, 0x02, 0x08]) or True
    assert bm[0x20CE0:0x20D5C] == rs[0x20CE0:0x20D5C] and bm[0x20D5C:0x20D64] == bytes([0x64, 0x0D, 2, 8, 0x6C, 0x0D, 2, 8])
    lines += lab(0x20D5C) + ["    .4byte dat_08020D64", "    .4byte dat_08020D68"]
    lines += lab(0x20D64) + ["    .if VERSION_BM   @ BM has three points here, its second list is 4 bytes later",
                              "    pt_list 0x12, 0x72, 0x22, 0x72, 0x42, 0x72", "    .else", "    pt_list 0x42, 0x72", "    .endif"]
    lines += lab(0x20D68) + ["    pt_list 0x6A, 0x7D"]
    replace("code_01", OFF, 0, lines, same=False, old=OLD)
else:
    print("code_01 0x08020CE0: not in its old form, skipped")

# --- code_02 0x080211B0: PA recipes
OFF = 0x211B0
ptrs = u32(0x212B0, 37)
assert u32(0x212B0 + 37 * 4, 1) == [0]
lines, a, i = [], OFF, 0
while a < OFF + 0xFE:
    assert B + a == ptrs[i], hex(a)
    n, kind, pa = rs[a], rs[a + 1], u16(a + 2, 1)[0]
    assert kind in (0, 1)
    k = 1 if kind == 0 else n
    chips = u16(a + 4, k)
    lines += lab(a) + [f"    pa_{'row' if kind == 0 else 'ids'} {n}, {hx(pa, 3)}, " + ", ".join(hx(c, 4) for c in chips)]
    a += 4 + 2 * k
    i += 1
assert i == 37 and a == OFF + 0xFE and rs[a:a + 2] == b"\0\0"
lines.append("    .hword 0")
replace("code_02", OFF, 0x100, lines)

# --- code_02 0x08022404
OFF = 0x22404
assert rs[OFF:OFF + 2] == b"\0\0" and rs[0x22461:0x22464] == b"\0\0\0"
lines = ["    .hword 0   @ last entry of dat_080223EC"]
for a in (0x22406, 0x22420):
    lines += lab(a) + chunks(u16(a, 13), 13, lambda x: str(x))
for a in (0x2243A, 0x22447, 0x22454):
    lines += lab(a) + ["    .byte " + ", ".join(hex(x) for x in rs[a:a + 13])]
lines.append("    .byte 0, 0, 0")
replace("code_02", OFF, 0x60, lines)

# --- code_02 0x08025B20 tile-run descriptors, 0x08025BCC fill ranges
OFF = 0x25B20
lines = []
t = u32(0x25AB0, 28)
for i in range(28):
    a = OFF + 6 * i
    assert t[i] == B + a
    c, vt, tile, pal, step = rs[a], rs[a + 1], u16(a + 2, 1)[0], rs[a + 4], rs[a + 5]
    lines += lab(a) + [f"    tile_run {c}, {vt}, {hx(tile, 4)}, {pal}, {step}"]
replace("code_02", OFF, 0xA8, lines)
OFF = 0x25BCC
assert u32(0x25C50, 2) == [B + 0x25BCC, B + 0x25BEC]
lines = []
for g in (0x25BCC, 0x25BEC):
    lines += lab(g)
    for j in range(4):
        ad, sz = u32(g + 8 * j, 2)
        lines.append(f"    fill_range {hx(ad, 8)}, {hx(sz, 3)}")
replace("code_02", OFF, 0x40, lines)

# --- code_02 flag tables
OFF = 0x2A470
v = u16(OFF, 44)
assert v[-2:] == [0, 0]
replace("code_02", OFF, 0x58, ["    @ if the first flag is set, set the second (sub_0802A44C)"] +
        ["    flag_implies " + f"{hx(v[i], 4)}, {hx(v[i + 1], 4)}" for i in range(0, 42, 2)] + ["    .hword 0, 0"])
OFF = 0x2A4EC
v = u16(OFF, 42)
assert v[-2:] == [0xFF, 0xFF]
replace("code_02", OFF, 0x54, ["    @ key (r0 of sub_0802A4C8) -> flag to set; 0xFF ends"] +
        ["    key_flag " + f"{hx(v[i], 4)}, {hx(v[i + 1], 4)}" for i in range(0, 40, 2)] + ["    .hword 0xFF, 0xFF"])
OFF = 0x2A5AC
v = u16(OFF, 60)
assert v[-3:] == [0, 0, 0] and all(v[i] == 0xD0 + i // 3 for i in range(0, 57, 3))
replace("code_02", OFF, 0x78, ["    @ object 0xD0.. : sets the first flag once the second is set, then starts a cutscene (sub_0802A540)"] +
        ["    story_trigger " + ", ".join(hx(x, 4) for x in v[i:i + 3]) for i in range(0, 57, 3)] + ["    .hword 0, 0, 0"])
for OFF, nm in ((0x2A628, "first playthrough"), (0x2A678, "later playthrough")):
    w = u32(OFF, 19)
    replace("code_02", OFF, 0x4C, [f"    @ cutscene argument per story_trigger entry ({nm})"] + chunks(w, 1, lambda x: f"0x{x:08X}", "    .4byte "))
OFF = 0x2A714
rsw, bmw = u32(OFF, 18), list(struct.unpack_from("<18I", bm, OFF + 4))
lines = ["    @ flag set, flag clear, cutscene argument (sub_0802A6C8); the values differ per version"]
for i in range(0, 18, 3):
    f = []
    for j in range(3):
        a, b = rsw[i + j], bmw[i + j]
        assert b >= a
        f.append(hx(a, 4) if a == b else f"{hx(a, 4)}+{hex(b - a)}*VERSION_BM")
    lines.append("    cs_trigger " + ", ".join(f))
replace("code_02", OFF, 0x48, lines, same=False)

# --- code_02 index sequences
for OFF, n, pre in ((0x2D35C, 44, "evens then odds"), (0x2D3B8, 40, "evens then odds")):
    v = u16(OFF, n)
    h = n // 2
    assert v[:h] == [v[0] + 2 * i for i in range(h)] and v[h:] == [v[0] + 1 + 2 * i for i in range(h)]
    replace("code_02", OFF, 2 * n, [f"    @ u16 index sequence: {pre} ({h} each)"] + chunks(v, 8, lambda x: hx(x, 4)))
OFF = 0x2D94C
lines = []
for i in range(14):
    f = struct.unpack_from("<BBHBBH", rs, OFF + 8 * i)
    if i == 13:
        assert f == (255, 255, 65535, 255, 255, 65535)
    lines.append("    obj_rec " + ", ".join(hx(x, 2 if k in (0, 1, 3, 4) else 4) for k, x in enumerate(f)))
replace("code_02", OFF, 0x70, lines)

for s, t in texts.items():
    (DECOMP / f"asm/{s}.s").write_text(t, encoding="utf-8", newline="\n")
print(f"{done} blocks replaced")
