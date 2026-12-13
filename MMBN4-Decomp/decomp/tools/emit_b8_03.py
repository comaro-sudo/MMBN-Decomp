#!/usr/bin/env python3
"""Batch 8 task 3: menu-sprite spawn lists in code_03 (RS 0x08039004..0x08054326), replacing incrom lines.

Two list formats, both already used by emit_b7_03 (macros in include/b7_03.inc):
  menu_sprite8 (8 B records {kind, id, 0xFFFF, param word}, end 8 x 0xFF): read by sub_08031710
      0x0803925C..0x0803934C (6 lists of 48 B, loaded by sub_0803AE68..sub_0803B078).
  menu_sprite4 (4 B records {kind, id, u16 param}, end 0xFFFFFFFF): read by sub_08053F8C, which calls
      BN4_MENU_SPRITE_SPAWN (sub_08054056) per record.  Each address below is loaded by a function that
      passes it to sub_08053F8C (verified in asm).  A block may hold several back-to-back lists.
      0803EE7C and 0803FC00 (40 B) have no label reference: they repeat 0803BAC4/BACC/BAD4 exactly
      (two one-record lists and a five-record list) and are emitted as the same three lists (tentative).
      08044888 holds a 12 B list plus 8 B that are not part of it; the 8 B stay incrom.
Both versions must be equal at the segment delta.  A second run is a no-op.
Claude, 2026-12-13. Run from decomp/: python3 tools/emit_b8_03.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
SEG, DELTA = "code_03", 8

LISTS8 = [0x3925C, 0x3928C, 0x392BC, 0x392EC, 0x3931C, 0x3934C]
LISTS4 = [0x3BAC4, 0x3BACC, 0x3BAD4, 0x3C594, 0x3C5A4, 0x3C5C0, 0x3C5C8, 0x3C5D0, 0x3C5D8,
          0x3D828, 0x3D848, 0x3D87C, 0x405BC, 0x44844, 0x44868, 0x44888, 0x48CA4, 0x49C8C,
          0x49C9C, 0x4BEB8, 0x4BEC0, 0x4BEC8, 0x3EE7C, 0x3FC00]
PARTIAL = {0x44888: 12}   # only the first 12 B are a list


def menu8(d):
    out, p = [], 0
    while True:
        if d[p] == 0xFF:
            assert d[p:p + 8] == b"\xff" * 8
            out.append("    menu_sprite8_end")
            p += 8
            break
        k, ident, unk, param = struct.unpack_from("<BBHI", d, p)
        assert unk == 0xFFFF
        out.append(f"    menu_sprite8 {k}, {ident}, 0x{unk:04X}, 0x{param:X}")
        p += 8
    assert p == len(d)
    return out


def menu4(d):
    out, p = [], 0
    while p < len(d):
        if d[p] == 0xFF:
            assert d[p:p + 4] == b"\xff" * 4
            out.append("    menu_sprite4_end")
        else:
            k, ident, param = struct.unpack_from("<BBH", d, p)
            out.append(f"    menu_sprite4 {k}, {ident}, 0x{param:04X}")
        p += 4
    assert d[-4:] == b"\xff" * 4 and p == len(d)
    return out


path = DECOMP / f"asm/{SEG}.s"
text = path.read_text(encoding="utf-8")
total = 0
for off, fn in [(o, menu8) for o in LISTS8] + [(o, menu4) for o in LISTS4]:
    size = {0x3925C: 48}.get(off)
    # find the exact incrom line
    import re
    m = re.search(rf"    incrom 0x{off:X}, 0x([0-9A-F]+)\n", text, re.I)
    if not m:
        print(f"0x{0x08000000 + off:08X}: already done")
        continue
    size = int(m.group(1), 16)
    n = PARTIAL.get(off, size)
    assert rs[off:off + size] == bm[off + DELTA:off + DELTA + size], hex(off)
    lines = fn(rs[off:off + n])
    if n < size:
        lines.append(f"    incrom 0x{off + n:X}, 0x{size - n:X}")
    text = text.replace(m.group(0), "\n".join(lines) + "\n", 1)
    total += n
    print(f"0x{0x08000000 + off:08X}: {n} B")
path.write_text(text, encoding="utf-8", newline="\n")
print("total", total)
