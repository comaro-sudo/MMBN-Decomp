#!/usr/bin/env python3
"""Batch-8 task 5: decode small fragments of code_04d 0x0806A57A .. code_05 0x08073A84 (RS; BM = +0xC).

Families (each is checked against Red Sun and Blue Moon bytes):
  1. hv_cb_rec: 16-byte screen-callback records {hblank, vblank, 0x0300593D, DISPCNT bits}; the last two
     words were left as an 8-byte incrom after the two decoded callback pointers (read by the scene init
     routines through SetHBlankAndVBlankCallbacks).
  2. bg_scene_pal: the {palette dst, length} tail of 9-word background-scene descriptors that follow
     `dma_desc` lines.
  3. sprite lists (sprite_load / sprite_load_end): lists of {list, index} byte pairs ended by 0xFF, read by
     SpriteCache_LoadList (sub_08002A4A) through pointer tables.
  4. NPC script tails: scripts reached through NPC lists whose last `npc_call` operand was mistaken for the
     first entry of a following pointer table (the table comment is shortened).
Macros: include/b8_05.inc. A second run is a no-op. Run from decomp/: python3 tools/emit_b8_05.py
Claude, 2026-12-13.
"""
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import emit_b7_05 as M  # noqa: E402  (NPC sweep helpers; its main() is guarded)

DECOMP = M.DECOMP
B, D, rs, bm = M.B, M.D, M.rs, M.bm
LO, HI = 0x0806A57A, 0x08073A84
SEGS = {"code_04d": (0x0806765C, 0x080711E4), "code_05": (0x080711E4, 0x08094758)}
ALL = {s: (DECOMP / f"asm/{s}.s").read_text(encoding="utf-8") for s in SEGS}
ALLTXT = "".join(ALL.values())
for extra in DECOMP.glob("asm/*.s"):
    if extra.stem not in SEGS:
        ALLTXT += extra.read_text(encoding="utf-8")


def same(a, n):
    assert rs[a - B:a - B + n] == bm[a - B + D:a - B + D + n], hex(a)


def referenced(a):
    return re.search(rf"\bdat_{a:08X}\b", ALLTXT) is not None


def label(a):
    return [f"    .global dat_{a:08X}", f"dat_{a:08X}:"]


def w32(a):
    return int.from_bytes(rs[a - B:a - B + 4], "little")


def hv_records(seg, text):
    pat = re.compile(r"    \.4byte (sub_[0-9A-F]{8})\n    \.4byte (sub_[0-9A-F]{8})\n    incrom 0x([0-9A-F]+), 0x8\n")
    n = 0

    def rep(m):
        nonlocal n
        a = B + int(m[3], 16)
        if not LO <= a <= HI:
            return m[0]
        s0, s1 = int(m[1][4:], 16) + 1, int(m[2][4:], 16) + 1
        assert w32(a - 8) == s0 and w32(a - 4) == s1, hex(a)
        assert w32(a) == 0x0300593D, hex(a)
        same(a - 8, 16)
        n += 1
        return f"    hv_cb_rec {m[1]}, {m[2]}, 0x0300593D, 0x{w32(a + 4):X}\n"

    return pat.sub(rep, text), n


def bg_tails(seg, text):
    pat = re.compile(r"(    dma_desc [^\n]*\n)    incrom 0x([0-9A-F]+), 0x8\n")
    n = 0

    def rep(m):
        nonlocal n
        a = B + int(m[2], 16)
        if not LO <= a <= HI:
            return m[0]
        assert 0x03000000 <= w32(a) < 0x04000000 and w32(a + 4) == 0x20, hex(a)
        same(a, 8)
        n += 1
        return f"{m[1]}    bg_scene_pal 0x{w32(a):08X}, 0x{w32(a + 4):08X}\n"

    return pat.sub(rep, text), n


SPRITE_BLOCKS = [("code_04d", 0x6A8A4, 0x2E), ("code_04d", 0x6D760, 0x3C), ("code_04d", 0x6FAD0, 0x20),
                 ("code_05", 0x71288, 0x2E), ("code_05", 0x73958, 0x3A)]


def sprite_block(text, off, size):
    old = f"    incrom 0x{off:X}, 0x{size:X}\n"
    if text.count(old) != 1:
        return text, 0
    a = B + off
    same(a, size)
    out, p = [], a
    while p < a + size:
        if referenced(p):
            out += label(p)
        while rs[p - B] != 0xFF:
            out.append(f"    sprite_load 0x{rs[p - B]:02X}, 0x{rs[p - B + 1]:02X}")
            p += 2
        assert rs[p - B + 1] == 0xFF
        out.append("    sprite_load_end")
        p += 2
    assert p == a + size, hex(p)
    return text.replace(old, "\n".join(out) + "\n", 1), size


# (segment, incrom offset, size, list-end word first, last npc_call overlaps the next pointer table)
NPC_TAILS = [("code_04d", 0x6BA60, 0x18, True, True), ("code_04d", 0x6BF3C, 0x18, True, True),
             ("code_04d", 0x6DDF8, 0x2C, False, True), ("code_04d", 0x707AF, 0x0D, False, True),
             ("code_05", 0x730A5, 0x27, False, False)]


def npc_tail(text, off, size, listend, overshoot):
    old = f"    incrom 0x{off:X}, 0x{size:X}\n"
    if text.count(old) != 1:
        return text, 0
    a, end = B + off, B + off + size
    pre = []
    if listend:
        assert rs[a - B:a - B + 4] == b"\xff\0\0\0" == bm[a - B + D:a - B + D + 4]
        pre = ["    .4byte 0x000000FF   @ npc list end"]
        a += 4
    if overshoot:
        m = re.search(re.escape(old) + rf"    @ ptr table 0x{end:08X}\.\.0x([0-9A-F]{{8}}) \((\d+) entries\)\n"
                      r"    \.4byte dat_080A8EE8\n", text)
        assert m, hex(off)
        ins = M.sweep(a, end + 4)
    else:
        ins = M.sweep(a, end)
    lines = pre + [f"    @ npc script 0x{a:08X}..0x{(end + 4 if overshoot else end):08X}"]
    tg = M.targets(ins, a, end + 4 if overshoot else end)
    if a not in tg and referenced(a):
        lines += label(a)
    lines += M.render(ins, a, end + 4 if overshoot else end)
    if overshoot:
        k = int(m[2]) - 1
        lines.append(f"    @ ptr table 0x{end + 4:08X}..0x{int(m[1], 16):08X} ({k} entries)")
        return text.replace(m[0], "\n".join(lines) + "\n", 1), size
    return text.replace(old, "\n".join(lines) + "\n", 1), size


def main():
    total = 0
    for seg in SEGS:
        path = DECOMP / f"asm/{seg}.s"
        text = path.read_text(encoding="utf-8")
        t, n = hv_records(seg, text)
        print(f"{seg}: {n} hv_cb_rec ({8 * n} B)")
        total += 8 * n
        text = t
        text, n = bg_tails(seg, text)
        print(f"{seg}: {n} bg_scene_pal ({8 * n} B)")
        total += 8 * n
        for s, off, size in SPRITE_BLOCKS:
            if s == seg:
                text, n = sprite_block(text, off, size)
                if n:
                    print(f"{seg}: sprite lists 0x{B + off:08X} ({n} B)")
                total += n
        for s, off, size, le, ov in NPC_TAILS:
            if s == seg:
                text, n = npc_tail(text, off, size, le, ov)
                if n:
                    print(f"{seg}: npc tail 0x{B + off:08X} ({n} B)")
                total += n
        path.write_text(text, encoding="utf-8", newline="\n")
    print("bytes decoded:", total)


if __name__ == "__main__":
    main()
