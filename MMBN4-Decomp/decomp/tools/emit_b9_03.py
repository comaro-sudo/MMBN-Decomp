#!/usr/bin/env python3
"""Batch 9 task 3: leftovers of batch 8 (code_02, code_06..code_10), replacing incrom lines.

Families (the reader that proves each layout is in brackets):
  * id-indexed handler pointer tables (code_02 0x29170 / 0x29254 / 0x29D78 / 0x29E20): nine words, null except one
    pointer. The pointer targets have no label in asm, but split.py defines every referenced dat_ name as
    `Start + addr`, so the name alone is enough (BM value checked with merge_bm.bm_value).
  * u32 colour slots (code_02 0x2DD6C, 0x2DD84, 0x2F974, 0x2F98C): five words indexed by `[0x0200A448] * 4`
    (`ldr r2,[pool,r6]; strh`). The last word differs RS/BM and is split under `.if VERSION_BM`.
  * code_06..code_08 fragments whose reader keeps the table in a register copy / helper call:
      u8 / s8 / u16 / u32 tables (ldrb / ldrsb / ldrh / ldr with the pool word copied or indexed),
      u32 pairs read as `ldr r2,[rN]; ldr r3,[rN,#4]` (sub_08009FC4 / sub_080B3878 helpers),
      menu_sprite4 lists passed to sub_08053F8C, one TileAnim_Start descriptor (sub_08002048),
      u16 sublists of two pointer tables walked by sub_0800D486 (ldrh / step 2).
  * code_09 0x08104A9C: u8[4] read by `ldrb r6,[r6,r1]`, then a pointer word.
Skipped: code_10 0x0810E0C0 (pointer + 16 bytes, no reader or label found), 0x080ED... see the report.
Macros: existing tbl_* (b8_10.inc), u32_row (b8_02.inc), menu_sprite4 (b7_03.inc), pal_* (b7_07.inc); no new ones.
All content is RS == BM at the segment delta except the pointer words (checked). A second run changes nothing.
Claude, 2026-12-14. Run from decomp/: python3 tools/emit_b9_03.py
"""
from pathlib import Path
import struct

import merge_bm

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
DELTA = {"code_02": 0x4, "code_06": 0xC, "code_07": 0xC, "code_08": 0xC, "code_09": 0xC}
TEXT = {}


def text(seg):
    if seg not in TEXT:
        TEXT[seg] = (DECOMP / f"asm/{seg}.s").read_text(encoding="utf-8")
    return TEXT[seg]


def same(seg, off, size, ptr_words=()):
    d = DELTA[seg]
    for i in range(0, size, 4):
        if i in ptr_words:
            continue
        n = min(4, size - i)
        assert rs[off + i:off + i + n] == bm[off + d + i:off + d + i + n], hex(off + i)


def w32(off, i=0):
    return struct.unpack_from("<I", rs, off + 4 * i)[0]


def ptr(seg, off, i):
    """dat_ name for the pointer word i of the table at off (BM word must be its shifted twin)."""
    v = w32(off, i)
    assert B <= v < B + 0x800000
    name = f"dat_{v:08X}"
    assert merge_bm.bm_value(name) == struct.unpack_from("<I", bm, off + DELTA[seg] + 4 * i)[0], name
    return name


def apply(seg, off, size, lines, keep_tail=0):
    """Replace `incrom off, size` by lines (once); a tail of keep_tail bytes stays incrom."""
    old = f"    incrom 0x{off:X}, 0x{size:X}\n"
    t = text(seg)
    if t.count(old) != 1:
        return 0
    new = "\n".join(lines) + "\n"
    if keep_tail:
        new += f"    incrom 0x{off + size - keep_tail:X}, 0x{keep_tail:X}\n"
    TEXT[seg] = t.replace(old, new, 1)
    return size - keep_tail


def h(v, w):
    return f"0x{v:0{2 * w}X}"


def vals(off, size, w, signed=False):
    return [int.from_bytes(rs[off + j:off + j + w], "little", signed=signed) for j in range(0, size, w)]


def rows(kind, vs, per, w):
    f = (lambda v: str(v)) if kind in ("s8", "s16") else (lambda v: h(v, w))
    return [f"    tbl_{kind} " + ", ".join(f(v) for v in vs[i:i + per]) for i in range(0, len(vs), per)]


# (segment, RS address, size, kind, values per row) -- every reader loads exactly this width.
TABLES = [
    # code_06
    ("code_06", 0x080A0568, 0x20, "u32", 4),   # ldr r0,[r3,r4], r4 = 0/4/8/12 per ldrb[r5,#4]*16 row
    ("code_06", 0x0809E1CC, 0x0C, "u8", 2),    # ldrb r2,[r1]; ldrb r3,[r1,#1]; r1 += 2 (ends at 0xFF)
    ("code_06", 0x0809EDE4, 0x10, "u32", 4),   # ldr r0,[r5,r4], r4 = 0xC down to 0
    ("code_06", 0x0809EDF8, 0x10, "u32", 4),   # ldr r1,[r6,r4]
    ("code_06", 0x0809EE0C, 0x08, "u32", 2),   # ldr r0,[r5,r4]
    ("code_06", 0x0809EE18, 0x28, "u32", 4),   # ldr r1,[r6,r3] (r3 << 2)
    ("code_06", 0x080A0794, 0x10, "u32", 4),
    ("code_06", 0x080A07A8, 0x10, "u32", 4),
    ("code_06", 0x080A07BC, 0x08, "u32", 2),
    ("code_06", 0x080A07C8, 0x28, "u32", 4),
    ("code_06", 0x0809F0A8, 0x0C, "u32", 3),   # ldr r0,[r2]; ldr r1,[r2,#4]; ldr r2,[r2,#8]
    ("code_06", 0x0809F1B8, 0x08, "u16", 4),   # ldrh r0,[r0,r7], r7 = idx << 1
    ("code_06", 0x0809F454, 0x10, "u8", 8),    # ldrb r1,[r5,r4] (r5 = pool + r0)
    ("code_06", 0x0809F468, 0x10, "u8", 8),
    ("code_06", 0x0809FA18, 0x08, "u8", 8),    # ldrb r2,[r1,r2]
    ("code_06", 0x0809FE64, 0x08, "u16", 4),   # ldrh r0,[r0,r1], r1 = idx << 1
    ("code_06", 0x080A0450, 0x0E, "u16", 8),   # ldrh r0,[r4,r6]; r6 += 2 until 0
    ("code_06", 0x080A0E28, 0x0C, "u8", 4),    # ldrb r5,[r5,r6]
    ("code_06", 0x080A0E88, 0x0C, "u8", 4),    # ldrb r4,[r5,r4]
    ("code_06", 0x080A2CE4, 0x08, "u8", 8),    # ldrb r4,[r2]; r2 += 1
    ("code_06", 0x080A2D88, 0x0C, "u16", 6),   # ldrh r0,[r4,r6]; r6 += 2 until 0
    ("code_06", 0x080A42B4, 0x0A, "u16", 5),
    ("code_06", 0x080A47CC, 0x10, "u16", 8),   # ldrh r0,[r0,r1]
    # code_07
    ("code_07", 0x080B7A18, 0x04, "u8", 4),    # ldrb r1,[r2,r1]
    ("code_07", 0x080BA1E8, 0x36, "u8", 9),    # ldrb r1,[r1,r2]
    ("code_07", 0x080BBA24, 0x08, "u32", 2),   # ldr r3,[r3,r4] (masks, tst r2,r3)
    ("code_07", 0x080BC3A4, 0x10, "u32", 2),   # ldr r2,[r1]; ldr r3,[r1,#4]
    ("code_07", 0x080C1ADC, 0x08, "u32", 2),   # ldr r2,[r2,r0]
    ("code_07", 0x080C70CC, 0x08, "u32", 2),   # ldr r2,[r3,r2]
    ("code_07", 0x080C7668, 0x08, "u32", 2),
    ("code_07", 0x080C7F3C, 0x08, "u32", 2),   # ldr r3,[r3,r2]
    ("code_07", 0x080C8A20, 0x08, "u32", 2),   # ldr r1,[r1,r2], r2 = [r5,#0x16] << 2
    ("code_07", 0x080C765C, 0x08, "s8", 2),    # ldrsb r1,[r3,r2], r3 = idx << 1
    ("code_07", 0x080C7D24, 0x10, "u32", 2),   # ldr r2,[r0]; ldr r3,[r0,#4]
    ("code_07", 0x080C9A60, 0x10, "u32", 2),
    ("code_07", 0x080CAFE8, 0x10, "u32", 2),   # read by sub_080B3878: {u32, u32} at r3 + facing*8
    ("code_07", 0x080CBABC, 0x10, "u32", 2),
    ("code_07", 0x080CCC94, 0x08, "u8", 2),    # ldrb r1,[r0]; ldrb r2,[r0,#1] (sprite load)
    ("code_07", 0x080CE24C, 0x18, "u32", 3),   # ldm r7!,{r1,r2,r3}
    ("code_07", 0x080CE8F0, 0x14, "u32", 4),   # ldr r1,[r1,r2]
    # code_08
    ("code_08", 0x080D0644, 0x10, "u32", 2),   # ldr r2,[r1]; ldr r3,[r1,#4]
    ("code_08", 0x080D2740, 0x08, "u32", 2),   # ldr r1,[r1,r2], r2 = [r5,#0x16] << 2
    ("code_08", 0x080E2558, 0x1A, "u8", 2),    # ldrb r1,[r4]; ldrb r1,[r4,#1]; r4 = pool + navi byte * 2
    ("code_08", 0x080E2572, 0x0A, "u8", 2),
]
# lists passed to sub_08053F8C (see b8_02 menu_list): {kind, id, u16} records, 0xFFFFFFFF ends
MENUS = [("code_06", 0x0809DB4C, 0x10), ("code_06", 0x080A04D4, 0x14)]
# u16 sublists reached through a pointer table; sub_0800D486 walks them with ldrh / step 2.
# (segment, address, size, sublist sizes)
U16_LISTS = [("code_08", 0x080ED710, 0x32, (8, 12, 8, 12, 10)), ("code_08", 0x080EE1EC, 0x20, (8, 10, 14))]


def main() -> None:
    total = 0
    for seg, a, size, kind, per in TABLES:
        off = a - B
        w = {"u8": 1, "s8": 1, "u16": 2, "u32": 4}[kind]
        same(seg, off, size)
        vs = vals(off, size, w, kind == "s8")
        total += apply(seg, off, size, rows(kind, vs, per, w))
    for seg, a, size in MENUS:
        off = a - B
        same(seg, off, size)
        lines = []
        for i in range(size // 4 - 1):
            k, ident, p = struct.unpack_from("<BBH", rs, off + 4 * i)
            assert k != 0xFF
            lines.append(f"    menu_sprite4 {k}, {ident}, 0x{p:X}")
        assert w32(off, size // 4 - 1) == 0xFFFFFFFF
        lines.append("    menu_sprite4_end")
        total += apply(seg, off, size, lines)
    for seg, a, size, parts in U16_LISTS:
        off = a - B
        same(seg, off, size)
        assert sum(parts) == size
        lines, p = [], 0
        for n in parts:
            lines.append(f"    @ list at +0x{p:X}")
            lines += rows("u16", vals(off + p, n, 2), 8, 2)
            p += n
        total += apply(seg, off, size, lines)
    # TileAnim_Start descriptor 0x080A457C (sub_08002048): header + frames up to pal_loop
    off = 0x080A457C - B
    same("code_06", off, 0x30)
    w0, dest, t, slot, b10, b11 = struct.unpack_from("<2I4B", rs, off)
    assert slot < 0x12
    lines = [f"    pal_anim {w0}, 0x{dest:08X}, 0x{t:02X}, {slot}, 0x{b10:02X}, 0x{b11:02X}"]
    q = 12
    while True:
        v, d = struct.unpack_from("<2I", rs, off + q)
        if v == 1:
            lines.append("    pal_loop")
            q += 4
            break
        assert v >> 16 == 0x8000
        lines.append(f"    pal_color 0x{v & 0xFFFF:04X}, {d}")
        q += 8
    assert q == 0x30
    total += apply("code_06", off, 0x30, lines)
    # null runs + one pointer in id-indexed handler tables
    for off in (0x29170, 0x29254, 0x29D78, 0x29E20):
        words = [w32(off, i) for i in range(9)]
        assert [i for i, v in enumerate(words) if v] == [5]
        same("code_02", off, 0x24, {20})
        total += apply("code_02", off, 0x24,
                       ["    null_ptrs 5", f"    .4byte {ptr('code_02', off, 5)}", "    null_ptrs 3"])
    # u32 colour slots indexed by variant * 4; the last word differs in BM
    for off in (0x2DD6C, 0x2DD84, 0x2F974, 0x2F98C):
        r = struct.unpack_from("<5I", rs, off)
        b = struct.unpack_from("<5I", bm, off + 4)
        assert r[:4] == b[:4] and r[4] != b[4] and max(r + b) < 0x10000
        total += apply("code_02", off, 0x14,
                       ["    u32_row " + ", ".join(f"0x{v:04X}" for v in r[:4]),
                        "    .if VERSION_BM", f"    u32_row 0x{b[4]:04X}", "    .else", f"    u32_row 0x{r[4]:04X}",
                        "    .endif"])
    # code_09 0x08104A9C: u8[4] (ldrb r6,[r6,r1]) then a pointer word; the last 4 bytes stay incrom
    off = 0x104A9C
    same("code_09", off, 4)
    assert w32(off, 1) == 0x08104AA4
    total += apply("code_09", off, 0xC, rows("u8", vals(off, 4, 1), 4, 1) + [f"    .4byte {ptr('code_09', off, 1)}"],
                   keep_tail=4)
    for seg, t in TEXT.items():
        (DECOMP / f"asm/{seg}.s").write_text(t, encoding="utf-8", newline="\n")
    print(f"b9-3: {total} bytes")


if __name__ == "__main__":
    main()
