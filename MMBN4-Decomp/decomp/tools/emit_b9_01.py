#!/usr/bin/env python3
"""Batch-9 task 1: decode the lists read by TileAnim_StartList and SpriteCache_LoadList.

Both readers are reached through the same stub shape (`lsls r1, r1, #2 / ldr r0, pool / ldr r0, [r0, r1] / bl`):
a pointer table indexed by a map number gives the list to run.
  * TileAnim_StartList (sub_08002500): a list of descriptor pointers (words) ended by a negative word
    (always 0xFFFFFFFF here). Emitted as `.4byte dat_X` / `tile_anim_end`.
  * SpriteCache_LoadList (sub_08002A4A): a list of (bank, index) byte pairs ended by a bank byte 0xFF
    (always FF FF). Emitted with the batch-8 `sprite_load` / `sprite_load_end` macros.
The tool walks every stub in asm/*.s, reads the pointer table and each list from the Red Sun ROM, and replaces
exactly the parts of them that are still `incrom` (the rest is already decoded); an `incrom` that goes beyond
a list keeps its remainder. Each replaced incrom is asserted; RS == BM at the segment delta, pointers via
merge_bm.bm_value. No-op when run again. Macros: include/b9_01.inc.
Two more families are decoded by the same replace step:
  * 8-byte id rows (`id_row8`, batch-7 macro) of the tables stored at [r5, #0x7c] by the map-init functions
    `ldr r0, pool / ldrb r1, [r5, #5] / lsls r1, r1, #2 / ldr r0, [r0, r1] / str r0, [r5, #0x7c]`
    (code_04 0x544F8, 0x56F80, 0x59444, code_04b 0x5D834, code_04d 0x67D00). The per-map byte arrays that
    follow each row set stay incrom (their reader is not confirmed).
  * TileAnim descriptors (reader TileAnim_Start sub_08002048 / TileAnim_UpdateAll sub_080020C0): a 12-byte
    header (two parameters, kind byte, slot byte, two bytes), frames of {value, duration}, ended by 0 (stop),
    1 (restart) or 2 + pointer (jump). Reuses the b8-09 `tanim_*` macros. Accepted only when the start is
    referenced (a dat_ label used somewhere) or the descriptor is a whole incrom fragment, the kind/slot are
    valid, no label points into it, and it ends inside the fragment.
Claude, 2026-12-14. Run from decomp/: python3 tools/emit_b9_01.py
"""
from pathlib import Path
import re
import struct
import sys

DECOMP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(DECOMP / "tools"))
import merge_bm  # noqa: E402

B = 0x08000000
RS = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
BM = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
TEXT = {p.stem: p.read_text(encoding="utf-8") for p in (DECOMP / "asm").glob("*.s")}
DELTA = {s: int(re.search(r"\.set SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", t).group(1), 16)
         for s, t in TEXT.items() if "SEG_BM_DELTA" in t}
INC = re.compile(r"^    incrom 0x([0-9A-F]+), 0x([0-9A-F]+)$", re.M)
STUB = re.compile(r"ldr r0, (_\w+)\n    ldr r0, \[r0, r1\]\n    bl (sub_08002500|sub_08002A4A)")


def lists():
    """(kind, start, end) of every list reached by a stub, deduplicated."""
    out = set()
    for t in TEXT.values():
        for m in STUB.finditer(t):
            pm = re.search(rf"^{m.group(1)}:\n    \.word dat_([0-9A-F]{{8}})\n", t, re.M)
            if not pm:
                continue
            kind = "tile" if m.group(2) == "sub_08002500" else "kv"
            tab = int(pm.group(1), 16) - B
            first = struct.unpack_from("<I", RS, tab)[0] - B
            ents, o = [], tab
            while o < first:
                ents.append(struct.unpack_from("<I", RS, o)[0] - B)
                o += 4
            assert all(first <= e < first + 0x400 for e in ents), (hex(tab), ents)
            for e in set(ents):
                p = e
                if kind == "tile":
                    while not struct.unpack_from("<i", RS, p)[0] < 0:
                        p += 4
                    p += 4
                else:
                    while RS[p] != 0xFF:
                        p += 2
                    assert RS[p + 1] == 0xFF
                    p += 2
                out.add((kind, e, p))
    return sorted(out, key=lambda x: x[1])


ROWPAT = re.compile(r"ldr r0, (_\w+)\n    ldrb r1, \[r5, #5\]\n    lsls r1, r1, #2\n"
                    r"    ldr r0, \[r0, r1\]\n    str r0, \[r5, #0x7c\]")
# code_04 0x544F8: the second row's first byte (00) was decoded as a map-script ms_end; undo it
ROWS_FIX = ("    incrom 0x544F8, 0x8\n    @ map script 0x08054500..0x08054501\n    ms_end\n    incrom 0x54501, 0x3F\n",
            "    incrom 0x544F8, 0x48\n")



def row_lists():
    out = set()
    for t in TEXT.values():
        for m in ROWPAT.finditer(t):
            pm = re.search(rf"^{m.group(1)}:\n    \.word dat_([0-9A-F]{{8}})\n", t, re.M)
            tab = int(pm.group(1), 16) - B
            first = struct.unpack_from("<I", RS, tab)[0] - B
            ents = {struct.unpack_from("<I", RS, o)[0] - B for o in range(tab, first, 4)}
            assert all(first <= e < first + 0x100 for e in ents)
            out |= {("row8", e, e + 8) for e in ents}
    return sorted(out, key=lambda x: x[1])


def parse_desc(p: int, end: int):
    """TileAnim descriptor at RS offset p, ending at or before end: (size, [(value, dur)], tail) or None."""
    if p % 4 or p + 20 > end:
        return None
    w0, w1, w2 = struct.unpack_from("<3I", RS, p)
    kind, slot = w2 & 0xFF, (w2 >> 8) & 0xFF
    ram = (0x02000000 <= w0 < 0x02040000 or 0x03000000 <= w0 < 0x03008000
           or 0x05000000 <= w0 < 0x05000400 or 0x06000000 <= w0 < 0x06018000)
    if kind % 4 or kind > 0x14 or slot >= 18 or not ram or RS[p:p + 12] != BM[p + DD:p + DD + 12]:
        return None
    q, frames = p + 12, []
    while q + 4 <= end:
        v, = struct.unpack_from("<I", RS, q)
        if v in (0, 1) or (v == 2 and q + 8 <= end):
            if not frames:
                return None
            return q + (8 if v == 2 else 4) - p, frames, (v, q)
        if q + 8 > end:
            return None
        dur, = struct.unpack_from("<I", RS, q + 4)
        if not 0 < dur < 0x10000:
            return None
        frames.append((q, v, dur))
        q += 8
    return None


DD = 0   # segment delta of the fragment being scanned (set by descs())


def descs(refs: set):
    """{start offset: size} of every TileAnim descriptor found in the incrom fragments."""
    global DD
    out = {}
    for seg, text in TEXT.items():
        if seg not in DELTA:
            continue
        DD = DELTA[seg]
        for m in INC.finditer(text):
            off, n = int(m.group(1), 16), int(m.group(2), 16)
            p = off
            while p + 20 <= off + n:
                r = parse_desc(p, off + n)
                if r and ((B + p) in refs or (p == off and r[0] == n))                         and not any((B + x) in refs for x in range(p + 4, p + r[0], 4)):
                    out[p] = r[0]
                    p += r[0]
                else:
                    p += 4
    return out


def desc_lines(p: int, d: int):
    size, frames, (tv, tq) = parse_desc_cached(p, d)
    w0, w1, w2 = struct.unpack_from("<3I", RS, p)
    out = [f"    @ tile-anim descriptor 0x{B + p:08X}",
           f"    tanim_hdr 0x{w0:08X}, 0x{w1:08X}, 0x{w2 & 0xFF:02X}, {(w2 >> 8) & 0xFF}, 0x{(w2 >> 16) & 0xFF:02X}, 0x{w2 >> 24:02X}"]
    for q, v, dur in frames:
        bv, = struct.unpack_from("<I", BM, q + d)
        assert RS[q + 4:q + 8] == BM[q + d + 4:q + d + 8], hex(q)
        if B <= v < B + 0x1000000 and (v >> 24) == (bv >> 24):
            lab = f"dat_{v:08X}"
            if merge_bm.bm_value(lab) == bv:
                out.append(f"    tanim_frame {lab}, {dur}")
            else:
                out.append(f"    tanim_frame_v 0x{v:08X}, 0x{bv:08X}, {dur}")
        else:
            assert v == bv, hex(q)
            out.append(f"    tanim_frame 0x{v:08X}, {dur}")
    if tv == 2:
        rv, = struct.unpack_from("<I", RS, tq + 4)
        bv, = struct.unpack_from("<I", BM, tq + d + 4)
        lab = f"dat_{rv:08X}"
        assert merge_bm.bm_value(lab) == bv, hex(tq)
        out.append(f"    tanim_jump {lab}")
    else:
        assert RS[tq:tq + 4] == BM[tq + d:tq + d + 4]
        out.append("    tanim_end" if tv == 0 else "    tanim_restart")
    return out


def parse_desc_cached(p: int, d: int):
    global DD
    DD = d
    return parse_desc(p, p + 0x100)


def decode(kind: str, a: int, b: int, d: int, starts: set) -> list:
    assert RS[a:b] == BM[a + d:b + d] or kind in ("tile", "tdesc"), hex(a)
    out = []
    if kind == "tdesc":
        o = a
        while o < b:
            out += desc_lines(o, d)
            o += DESCS[o]
        assert o == b
        return out
    if kind == "row8":
        for o in range(a, b, 8):
            ids = []
            for v in RS[o:o + 8]:
                if v == 0xFF:
                    break
                ids.append(f"0x{v:02X}")
            assert all(v == 0xFF for v in RS[o + len(ids):o + 8])
            out.append("    id_row8 " + ", ".join(ids))
        return out
    if kind == "tile":
        for o in range(a, b, 4):
            if o in starts:
                out.append(f"    @ tile-anim list 0x{B + o:08X}")
            rv, = struct.unpack_from("<I", RS, o)
            bv, = struct.unpack_from("<I", BM, o + d)
            if rv == 0xFFFFFFFF:
                assert bv == rv
                out.append("    tile_anim_end")
            else:
                lab = f"dat_{rv:08X}"
                assert B <= rv < B + 0x800000 and merge_bm.bm_value(lab) == bv, (hex(o), hex(rv))
                out.append(f"    .4byte {lab}")
    else:
        o = a
        while o < b:
            if o in starts:
                out.append(f"    @ sprite-cache list 0x{B + o:08X}")
            if RS[o] == 0xFF:
                out.append("    sprite_load_end")
            else:
                out.append(f"    sprite_load 0x{RS[o]:02X}, 0x{RS[o + 1]:02X}")
            o += 2
    return out


UNIT = {"tile": 4, "kv": 2, "row8": 8, "tdesc": 4}


def one_pass() -> int:
    global DESCS
    TEXT["code_04"] = TEXT["code_04"].replace(*ROWS_FIX) if TEXT["code_04"].count(ROWS_FIX[0]) == 1 else TEXT["code_04"]
    ls = lists() + row_lists()
    refs = {int(x, 16) for x in re.findall(r"\bdat_([0-9A-F]{8})\b", "\n".join(TEXT.values()))}
    DESCS = descs(refs)
    ls += [("tdesc", p, p + n) for p, n in DESCS.items()]
    cover = {}
    for kind, s, e in ls:
        for o in range(s, e):
            cover[o] = kind
    starts = {s for k, s, _ in ls if k in ("tile", "kv")}
    total = 0
    for seg, text in TEXT.items():
        if seg not in DELTA:
            continue
        d = DELTA[seg]
        for m in list(INC.finditer(text)):
            off, n = int(m.group(1), 16), int(m.group(2), 16)
            if not any(o in cover for o in range(off, off + n)):
                continue
            pieces, o = [], off
            while o < off + n:
                c = cover.get(o)
                q = o
                while q < off + n and cover.get(q) == c:
                    q += 1
                pieces.append((c, o, q))
                o = q
            new, gained = [], 0
            for c, a, b in pieces:
                if c is None:
                    new.append(f"    incrom 0x{a:X}, 0x{b - a:X}")
                    continue
                # a list may be cut by the incrom boundary; the cut must be at an item boundary
                ls_in = [x for x in ls if x[0] == c and x[1] < b and x[2] > a]
                assert all(x[1] >= a or (a - x[1]) % (4 if c == "tile" else 2) == 0 for x in ls_in), hex(a)
                assert (b - a) % UNIT[c] == 0, (seg, hex(a), hex(b))
                new += decode(c, a, b, d, starts)
                gained += b - a
            assert text.count(m.group(0)) == 1, (seg, m.group(0))
            text = text.replace(m.group(0), "\n".join(new))
            total += gained
        TEXT[seg] = text
    return total


def main() -> None:
    total = 0
    while True:   # leftover fragments between decoded descriptors become whole fragments: repeat to a fixpoint
        n = one_pass()
        total += n
        if not n:
            break
    for seg, text in TEXT.items():
        p = DECOMP / "asm" / f"{seg}.s"
        if p.read_text(encoding="utf-8") != text:
            p.write_text(text, encoding="utf-8", newline="\n")
    print(f"b9_01: {total} bytes decoded")


if __name__ == "__main__":
    main()
