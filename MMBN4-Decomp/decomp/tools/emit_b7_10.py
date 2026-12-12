#!/usr/bin/env python3
"""Batch-7 task 10: decode 22 opaque blocks of code_06 (RS 0x080A5A86..0x080B0172, BM +0xC) into tables.

Each section replaces a span of incrom / bogus script decodes (checked line by line to cover exactly the
address range) with structured source and labels. Content is RS == BM except where noted. Macros:
include/b7_10.inc. A section whose old text is gone but whose marker is present is skipped (no-op rerun).
Sections: see SECTIONS. Claude, 2026-12-12. Run from decomp/: python3 tools/emit_b7_10.py
"""
from pathlib import Path
import re
import struct
import sys

DECOMP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(DECOMP / "tools"))
import emit_npc_scripts as npc  # noqa: E402
import emit_script_gaps as gaps  # noqa: E402

B, D = 0x08000000, 0xC
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
INC = re.compile(r"^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)\s*$")
SCR = re.compile(r"^\s*@ (?:cutscene|npc|map) script 0x0([0-9A-F]{7})\.\.0x0([0-9A-F]{7})")


def same(a, b):
    assert rs[a:b] == bm[a + D:b + D], f"RS/BM differ at 0x{a:X}..0x{b:X}"


def label(o, note=""):
    return [f"    .global dat_{B + o:08X}", f"dat_{B + o:08X}:" + (f"   @ {note}" if note else "")]


def find_span(lines, start, end):
    """Return (i, j) so that lines[i:j] exactly cover ROM offsets start..end, or None."""
    cands = []
    for i, l in enumerate(lines):
        m = INC.match(l)
        if m and int(m.group(1), 16) == start:
            cands.append(i)
            continue
        m = SCR.match(l)
        if m and int(m.group(1), 16) - B == start:
            cands.append(i)
    if len(cands) != 1:
        return None
    i = cands[0]
    cur, j = start, i
    while cur < end:
        l = lines[j]
        m = INC.match(l)
        s = l.strip()
        if m:
            assert int(m.group(1), 16) == cur, (hex(cur), l)
            cur += int(m.group(2), 16)
        elif SCR.match(l):
            m = SCR.match(l)
            assert int(m.group(1), 16) - B == cur, (hex(cur), l)
            cur = int(m.group(2), 16) - B
        elif s.startswith(("csc_", "npc_", "ms_")):
            pass
        else:
            raise AssertionError(f"unexpected line in span 0x{start:X}: {l}")
        j += 1
    assert cur == end, (hex(cur), hex(end))
    while j < len(lines) and lines[j].strip().startswith(("csc_", "npc_", "ms_")):
        j += 1  # instruction lines after the last comment belong to its script
    return i, j


def sec_moves():
    out = ["    @ b7-10 moves: 80 x {anim, vx, vy} (8-direction step tables, 4 groups + a 16-entry group)"]
    start, end = 0xA58A4, 0xA5C64
    same(start, end)
    groups = {0xA5904, 0xA5A24, 0xA5A84, 0xA5BA4}
    for o in range(start, end, 12):
        if o in groups:
            out += label(o, "move steps")
        a, vx, vy = struct.unpack_from("<Iii", rs, o)
        out.append(f"    mv_step 0x{a:X}, 0x{vx & 0xFFFFFFFF:08X}, 0x{vy & 0xFFFFFFFF:08X}")
    return start, end, out


def sec_cyl(start, end, name):
    same(start, end)
    out = [f"    @ b7-10 {name}: 8 cylinder collision shapes (CylinderCol_Push args, sub_080A6910)"]
    for o in range(start, end, 24):
        out += label(o)
        v = struct.unpack_from("<6i", rs, o)
        out.append("    cyl_col " + ", ".join(str(x) for x in v))
    return start, end, out


def sec_dirs():
    start, end = 0xA6BC2, 0xA6C04
    same(start, end)
    assert rs[start:start + 2] == b"\0\0"
    out = ["    @ b7-10 dirs: 8 unit direction vectors 16.16 (only reader, sub_080A6BAC, looks dead)", "    .hword 0"]
    out += label(start + 2, "BN4_DIR8_VECTORS")
    for o in range(start + 2, end, 8):
        out.append("    dir_vec %d, %d" % struct.unpack_from("<2i", rs, o))
    return start, end, out


def sec_arc():
    start, end = 0xA7F7C, 0xA805C
    same(start, end)
    out = ["    @ b7-10 arc: 28 x {x, y, z, w} s16 targets (sub_080A7242 reads x, y); pointed to by dat_080A7EEC[8..35]"]
    for o in range(start, end, 8):
        out += label(o)
        out.append("    arc_target " + ", ".join(str(x) for x in struct.unpack_from("<4h", rs, o)))
    return start, end, out


def sec_charsprites():
    start, end = 0xA805C, 0xA80C4
    same(start, end)
    out = ["    @ b7-10 charsprites: NpcCmd_SetCharSprite table (sub_080A8880), 34 entries + 0xFF end"]
    o = start
    n = 0
    while rs[o] != 0xFF:
        out.append("    npc_char_sprite 0x%02X, 0x%02X, 0x%02X" % tuple(rs[o:o + 3]))
        o += 3
        n += 1
    assert (o, n) == (end - 2, 34) and rs[o:o + 2] == b"\xFF\0"
    out.append("    npc_char_sprite_end")
    return start, end, out


def sec_kind5(start, end, name, rec, fmt):
    same(start, end)
    n = (end - start) // rec
    out = [f"    @ b7-10 {name}: {n} records of {rec} bytes"]
    for i in range(n):
        out.append(fmt(start + rec * i) + f"   @ {i}")
    if start + n * rec < end:
        assert rs[start + n * rec:end] == b"\0" * (end - start - n * rec)
        out.append("    .hword 0")
    return start, end, out


def f_flags(o):
    t, a, b, u = struct.unpack_from("<4H", rs, o)
    return f"    kind5_flags 0x{t:04X}, 0x{a:04X}, 0x{b:04X}, 0x{u:04X}"


def f_flags_spr(o):
    t, a, b, m, p = struct.unpack_from("<3H2B", rs, o)
    return f"    kind5_flags_spr 0x{t:04X}, 0x{a:04X}, 0x{b:04X}, 0x{m:02X}, {p}"


def f_prop6(o):
    s, a, pr, pal, fl = struct.unpack_from("<4Bh", rs, o)
    return f"    prop6 0x{s:02X}, {a}, 0x{pr:02X}, {pal}, " + (str(fl) if fl < 0 else f"0x{fl:04X}")


def f_pos(o):
    return "    spawn_pos " + ", ".join(str(x) for x in struct.unpack_from("<3h", rs, o))


def sec_kb():
    start, end, ptrs = 0xAF5BC, 0xAFADE, 0xAF550
    same(start, end)
    starts = [struct.unpack_from("<I", rs, ptrs + 4 * i)[0] - B for i in range(27)] + [end]
    assert starts[0] == start and starts == sorted(starts)
    out = ["    @ b7-10 kb: 27 kind-0xB paths (dat_080AF550): N x 18-byte records + 4-byte tail"]
    for i in range(27):
        a, b = starts[i], starts[i + 1]
        assert (b - a) % 18 == 4, (i, b - a)
        out += label(a, f"BN4_KINDB_PATH_{i:02d}")
        for o in range(a, b - 4, 18):
            out.append("    kb_step " + ", ".join(str(x) for x in struct.unpack_from("<9h", rs, o)))
        out.append("    kb_end " + ", ".join(f"0x{x:04X}" for x in struct.unpack_from("<2H", rs, b - 4)))
    return start, end, out


def sec_follow():
    start, end = 0xB016E, 0xB01DE
    same(start, end)
    ptrs = struct.unpack_from("<27I", rs, 0xAFDC8)
    st = {p - B: i for i, p in enumerate(ptrs)}
    assert [hex(o) for o in sorted(st) if o >= start] == ["0xb016e", "0xb017c", "0xb018a", "0xb01c2"]
    out = ["    @ b7-10 follow: follower paths 23-26 (14-byte steps, as paths 0-22)"]
    for o in range(start, end, 14):
        if o in st:
            out += label(o, f"path {st[o]}")
        out.append("    follower_step " + ", ".join(str(x) for x in struct.unpack_from("<7h", rs, o)))
    return start, end, out


def sec_npc(name, start, end):
    d = npc.in_target(B + start)[1]
    out = [f"    @ b7-10 {name}: unreferenced NPC scripts 0x{B + start:08X}..0x{B + end:08X} (4-aligned, zero padded)"]
    p, fresh = B + start, True
    while p < B + end:
        if fresh and p % 4:
            assert rs[p - B] == 0
            out.append("    .byte 0")
            p += 1
            continue
        if fresh:
            out += label(p - B)
            fresh = False
        r = npc.format_instr(rs, bm, p, d)
        assert r, hex(p)
        out.append(r[1])
        t = gaps.is_term_npc(rs, p)
        p += r[0]
        if t:
            fresh = True
    assert p == B + end and fresh
    return start, end, out


SECTIONS = [
    ("moves", sec_moves),
    ("cyl1", lambda: sec_cyl(0xA6978, 0xA6A38, "cyl1")),
    ("cyl2", lambda: sec_cyl(0xA6A58, 0xA6B18, "cyl2")),
    ("dirs", sec_dirs),
    ("arc", sec_arc),
    ("charsprites", sec_charsprites),
    ("npc1", lambda: sec_npc("npc1", 0xA8F4D, 0xA8FB0)),
    ("npc2", lambda: sec_npc("npc2", 0xA8FBD, 0xA9008)),
    ("flags", lambda: sec_kind5(0xAE634, 0xAE684, "flags", 8, f_flags)),
    ("flags_spr", lambda: sec_kind5(0xAE760, 0xAE838, "flags_spr", 8, f_flags_spr)),
    ("prop6", lambda: sec_kind5(0xAF318, 0xAF368, "prop6", 6, f_prop6)),
    ("spawn_pos", lambda: sec_kind5(0xAF368, 0xAF3B6, "spawn_pos", 6, f_pos)),
    ("kb", sec_kb),
    ("follow", sec_follow),
]


def main():
    path = DECOMP / "asm/code_06.s"
    lines = path.read_text(encoding="utf-8").split("\n")
    for name, fn in SECTIONS:
        start, end, out = fn()
        span = find_span(lines, start, end)
        if span is None:
            assert any(l.startswith(f"    @ b7-10 {name}:") for l in lines), f"{name}: old text not found"
            print(f"{name}: already done")
            continue
        i, j = span
        lines[i:j] = out
        print(f"{name}: 0x{B + start:08X}..0x{B + end:08X} ({end - start} B)")
    path.write_text("\n".join(lines), encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
