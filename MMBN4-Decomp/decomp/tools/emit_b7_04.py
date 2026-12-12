#!/usr/bin/env python3
"""Batch-7 task 4: decode opaque blocks of code_03..code_04c in place of their incrom lines.

  * code_03 0x08043884: 4 warp records (the Free Tournament return warps of sub_08043BEE), `warp` macro.
  * code_04 0x08053AA0: the text-engine control-code handler table (codes 0xE5.., read by the glyph loop
    at sub_08053AFC): 23 words, ROM thumb functions as `.word sub_X`, IWRAM stubs raw, 0 = unused.
  * NpcRunScript bytecode that the seeded decoder missed (targets of `npc_ptr 0x32`, the fade-in/out
    scripts, and NPC definition lists): code_04 0x56999, 0x56A8D, 0x58A1F, 0x5A77C, 0x5AFC6 (x2),
    code_04b 0x60489 (x2), 0x60551 (x2), 0x5FFB1, code_04c 0x647B8. Each is decoded to the exact size.
  * code_04b 0x0805CF94: 12 warp records of the root 0x0805CF5C lists (the BM span differs after them).
  * code_04b 0x0805D530: six FF FF-ended lists of (kind, value) byte pairs, from ptr table 0x0805D518.
  * code_04c 0x08062C50: ten 8-byte id rows (ptr table 0x08062C28); the 44 bytes after them stay incrom.
Every replaced incrom line is asserted; RS == BM at the segment delta (pointers via merge_bm.bm_value).
No-op when run again. Macros: include/b7_04.inc (+ warp in data_macros.inc, npc_macros.inc).
Claude, 2026-12-12. Run from decomp/: python3 tools/emit_b7_04.py
"""
from pathlib import Path
import re
import struct

import emit_npc_scripts as E
import merge_bm

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
RS = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
BM = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
TEXT = {p.stem: p.read_text(encoding="utf-8") for p in (DECOMP / "asm").glob("*.s")}
DELTA = {s: int(re.search(r"\.set SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", t).group(1), 16)
         for s, t in TEXT.items() if "SEG_BM_DELTA" in t}
total = 0


def same(off: int, n: int, d: int) -> None:
    assert RS[off:off + n] == BM[off + d:off + d + n], f"RS/BM differ at 0x{off:X}"


def defined(label: str) -> bool:
    return any(re.search(rf"^{label}:", t, re.M) for t in TEXT.values())


def replace(seg: str, old: str, new: str, count: int = 1) -> bool:
    global total
    n = TEXT[seg].count(old)
    if n == 0:
        return False
    assert n == count, (seg, old, n)
    TEXT[seg] = TEXT[seg].replace(old, new)
    return True


def fx(v: int) -> str:
    return f"({v >> 16} << 16)" if v & 0xFFFF == 0 else f"0x{v & 0xFFFFFFFF:08X}"


def warp_lines(off: int, n: int, labels: set) -> list:
    out = []
    for o in range(off, off + 16 * n, 16):
        if o in labels:
            out += [f"    .global dat_{B + o:08X}", f"dat_{B + o:08X}:"]
        g, m, fl, fc, x, y, z = struct.unpack_from("<BBBBiii", RS, o)
        out.append(f"    warp 0x{g:02X}, 0x{m:02X}, 0x{fl:02X}, {fc}, {fx(x)}, {fx(y)}, {fx(z)}")
    return out


def npc_decode(off: int, size: int, d: int):
    cur, out = B + off, []
    while cur < B + off + size:
        op = RS[cur - B]
        assert op in E.NPC_SPEC, f"op {op:02X} at {cur:X}"
        f = E.format_instr(RS, BM, cur, d)
        if f is None:
            assert op == 0x17, f"unformattable op {op:02X} at {cur:X}"
            rv, bv = RS[cur - B + 1], BM[cur - B + 1 + d]
            f = (2, f"    npc_set_sprite 0x{rv:02X} + (0x{bv:02X} - 0x{rv:02X}) * VERSION_BM")
        out.append(f[1])
        cur += f[0]
    return out, cur - (B + off + size)


def main() -> None:
    global total
    # --- code_03 0x08043884: warp records
    d = DELTA["code_03"]
    same(0x43884, 0x40, d)
    if replace("code_03", "    incrom 0x43884, 0x40\n", "\n".join(warp_lines(0x43884, 4, set())) + "\n"):
        total += 0x40

    # --- code_04 0x08053AA0: text control-code handlers
    d = DELTA["code_04"]
    out = []
    for i in range(23):
        rv = struct.unpack_from("<I", RS, 0x53AA0 + 4 * i)[0]
        bv = struct.unpack_from("<I", BM, 0x53AA0 + d + 4 * i)[0]
        if B <= rv < B + 0x800000:
            lab = f"sub_{rv - 1:08X}"
            assert rv & 1 and defined(lab) and merge_bm.bm_value(lab) + 1 == bv, lab
            out.append(f"    .word {lab}   @ text code 0x{0xE5 + i:02X}")
        else:
            assert rv == bv and (rv == 0 or rv >> 24 == 3), hex(rv)
            out.append(f"    .word 0x{rv:08X}   @ text code 0x{0xE5 + i:02X}" + (" (IWRAM stub)" if rv else " (unused)"))
    if replace("code_04", "    incrom 0x53AA0, 0x5C\n",
               "    @ text-engine control-code handlers (codes 0xE5.., glyph loop sub_08053AFC; tentative names)\n"
               + "\n".join(out) + "\n"):
        total += 0x5C

    # --- NpcRunScript blocks
    jobs = [("code_04", 0x56999, 0x4B, 1), ("code_04", 0x56A8D, 0x4B, 1), ("code_04", 0x58A1F, 0x46, 1),
            ("code_04", 0x5AFC6, 0x5E, 2), ("code_04b", 0x5FFB1, 0x47, 1), ("code_04b", 0x60489, 0x4B, 2),
            ("code_04b", 0x60551, 0x47, 2), ("code_04c", 0x647B8, 0x4C, 1)]
    for seg, off, size, cnt in jobs:
        d = DELTA[seg]
        same(off, size, d) if seg != "code_04" or off not in (0x58A1F, 0x5AFC6) else None
        lines, over = npc_decode(off, size, d)
        assert over == 0
        if replace(seg, f"    incrom 0x{off:X}, 0x{size:X}\n",
                   f"    @ NpcRunScript bytecode 0x{B + off:08X}\n" + "\n".join(lines) + "\n", cnt):
            total += size * cnt
    # 0x5A77C: the last npc_call's operand is the first word of the following (mis-named) table
    d = DELTA["code_04"]
    same(0x5A77C, 0x5C, d)
    lines, over = npc_decode(0x5A77C, 0x5C, d)
    assert over == 4 and lines[-1] == "    npc_call dat_080A8EE8"
    old = ("    incrom 0x5A77C, 0x5C\n    @ ptr table 0x0805A7D8..0x0805A7FC (9 entries)\n"
           "    .4byte dat_080A8EE8\n")
    if replace("code_04", old, "    @ NpcRunScript bytecode 0x0805A77C\n" + "\n".join(lines)
               + "\n    @ npc list 0x0805A7DC..0x0805A7FC (8 entries)\n"):
        total += 0x5C

    # --- code_04b 0x0805CF94: warp lists
    d = DELTA["code_04b"]
    same(0x5CF94, 0xC0, d)
    labels = {0x5CF94, 0x5CFD4, 0x5CFF4, 0x5D004, 0x5D034}
    old = "    @ map script 0x0805CF94..0x0805CF95\n    ms_end\n    incrom 0x5CF95, 0xBF\n"
    assert old not in TEXT["code_04b"] or not any(defined(f"dat_{B + o:08X}") for o in labels)
    if replace("code_04b", old,
               "\n".join(warp_lines(0x5CF94, 12, labels)) + "\n"):
        total += 0xBF

    # --- code_04b 0x0805D530: (kind, value) pair lists
    same(0x5D530, 0x42, d)
    starts = {struct.unpack_from("<I", RS, 0x5D518 + 4 * i)[0] - B: i for i in range(6)}
    out, o = [], 0x5D530
    while o < 0x5D572:
        if o in starts:
            out += [f"    .global dat_{B + o:08X}", f"dat_{B + o:08X}:   @ list {starts[o]}"]
            assert "    incrom 0x5D530, 0x42\n" not in TEXT["code_04b"] or not defined(f"dat_{B + o:08X}")
        if RS[o] == 0xFF:
            assert RS[o + 1] == 0xFF
            out.append("    kv_end")
        else:
            out.append(f"    kv_pair 0x{RS[o]:02X}, 0x{RS[o + 1]:02X}")
        o += 2
    assert o == 0x5D572 and len(starts) == 6
    if replace("code_04b", "    incrom 0x5D530, 0x42\n", "\n".join(out) + "\n"):
        total += 0x42

    # --- code_04c 0x08062C50: id rows
    d = DELTA["code_04c"]
    same(0x62C50, 0x50, d)
    ptrs = [struct.unpack_from("<I", RS, 0x62C28 + 4 * i)[0] - B for i in range(10)]
    assert ptrs == [0x62C50 + 8 * i for i in range(10)]
    out = []
    for i in range(10):
        o = 0x62C50 + 8 * i
        assert "    incrom 0x62C50, 0x7C\n" not in TEXT["code_04c"] or not defined(f"dat_{B + o:08X}")
        ids = []
        for v in RS[o:o + 8]:
            if v == 0xFF:
                break
            ids.append(f"0x{v:02X}")
        assert all(v == 0xFF for v in RS[o + len(ids):o + 8])
        out += [f"    .global dat_{B + o:08X}", f"dat_{B + o:08X}:   @ row {i}",
                "    id_row8 " + ", ".join(ids)]
    if replace("code_04c", "    incrom 0x62C50, 0x7C\n",
               "\n".join(out) + "\n    .global dat_08062CA0\ndat_08062CA0:\n    incrom 0x62CA0, 0x2C\n"):
        total += 0x50

    for s, t in TEXT.items():
        p = DECOMP / f"asm/{s}.s"
        if p.read_text(encoding="utf-8") != t:
            p.write_text(t, encoding="utf-8", newline="\n")
    print(f"b7-04: {total} bytes decoded")


if __name__ == "__main__":
    main()
