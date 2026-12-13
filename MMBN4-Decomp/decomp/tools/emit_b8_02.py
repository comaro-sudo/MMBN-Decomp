#!/usr/bin/env python3
"""Batch 8 task 2: small families in code_02 / code_03 (RS 0x08024424..0x08039004), replacing incrom lines.

Families (readers in brackets):
  * menu_sprite4 lists read by sub_08053F8C (4-byte {kind, id, u16 param} records, 0xFFFFFFFF ends)  [verified]
  * palette/tile animation descriptors started with TileAnim_Start 0x08002048 (pal_anim/pal_color...)  [verified]
  * runs of null entries inside pointer tables (handler tables indexed by id)                         [verified]
  * u32 slots holding a u16 (strh'd by the status/menu code), per-variant u32 masks, s8 step list,
    {key, value} list, per-variant byte/halfword rows                                                 [tentative meaning]
Macros: include/b8_02.inc. Blocks are skipped (no-op) when their incrom line is not present, so a re-run changes nothing.
Claude, 2026-12-13. Run from decomp/: python3 tools/emit_b8_02.py
"""
from pathlib import Path
import re
import struct

import merge_bm

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
SEG_DELTA = {"code_02": 0x4, "code_03": 0x8}

LABELS = set()
for f in (DECOMP / "asm").glob("*.s"):
    for l in f.read_text(encoding="utf-8").splitlines():
        m = re.match(r"((?:dat|sub)_[0-9A-F]{8}):", l)
        if m:
            LABELS.add(m.group(1))


def h(v):
    return f"0x{v:X}"


def ptr_sym(v):
    """Symbol for a ROM pointer word (thumb pointers go to the sub_ label)."""
    if f"dat_{v:08X}" in LABELS:
        return f"dat_{v:08X}", v
    if v & 1 and f"sub_{v - 1:08X}" in LABELS:
        return f"sub_{v - 1:08X}", v
    raise KeyError(f"no label for 0x{v:08X}")


def sub(seg, off, size, gen):
    path = DECOMP / f"asm/{seg}.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{off:X}, 0x{size:X}\n"
    if text.count(line) != 1:
        print(f"{seg} 0x{B + off:08X}: already done / not present")
        return 0
    d = SEG_DELTA[seg]
    data = rs[off:off + size]
    try:
        lines = gen(data, off)
    except (KeyError, AssertionError) as e:
        print(f"{seg} 0x{B + off:08X}: SKIPPED ({e})")
        return 0
    # RS and BM must agree, except at pointer words (checked inside gen via check_ptr)
    text = text.replace(line, "\n".join(lines) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"{seg} 0x{B + off:08X}: {size} B")
    return size


def check_plain(seg, off, size, ptr_words=()):
    d = SEG_DELTA[seg]
    for i in range(0, size, 4):
        if i in ptr_words:
            continue
        assert rs[off + i:off + i + 4] == bm[off + d + i:off + d + i + 4], hex(off + i)


def word(data, i):
    return struct.unpack_from("<I", data, i)[0]


def menu_list(seg):
    def gen(data, off):
        check_plain(seg, off, len(data))
        out, n = [], len(data) // 4
        for i in range(n - 1):
            k, ident, p = struct.unpack_from("<BBH", data, 4 * i)
            assert k != 0xFF
            out.append(f"    menu_sprite4 {k}, {ident}, {h(p)}")
        assert word(data, 4 * (n - 1)) == 0xFFFFFFFF
        out.append("    menu_sprite4_end")
        return out
    return gen


# interior frame starts that another descriptor jumps to (pal_goto)
EXTRA_LABELS = {0x08025280}
LABELS.add('dat_08025280')


def pal_anim(seg):
    def gen(data, off):
        gp = [i for i in range(12, len(data) - 4, 4) if word(data, i) == 2 and i + 8 == len(data)]
        check_plain(seg, off, len(data), {gp[0] + 4} if gp else ())
        if gp:
            t = word(data, gp[0] + 4)
            assert merge_bm.bm_value(f"dat_{t:08X}") == struct.unpack_from("<I", bm, off + SEG_DELTA[seg] + gp[0] + 4)[0]
        w0, dest, t, slot, b10, b11 = struct.unpack_from("<2I4B", data, 0)
        assert slot < 0x12
        # goto targets inside this block need a label
        inner = {}
        q = 12
        frames = []
        while True:
            v = word(data, q)
            if v == 0:
                frames.append((q, "    pal_stop")); q += 4; break
            if v == 1:
                frames.append((q, "    pal_loop")); q += 4; break
            if v == 2:
                tgt = word(data, q + 4)
                frames.append((q, ("goto", tgt))); q += 8; break
            d = word(data, q + 4)
            if v >> 16 == 0x8000:
                frames.append((q, f"    pal_color 0x{v & 0xFFFF:04X}, {d}"))
            else:
                frames.append((q, f"    pal_frame 0x{v:08X}, {d}"))
            q += 8
        assert q == len(data), (q, len(data))
        out = [f"    pal_anim {w0}, 0x{dest:08X}, 0x{t:02X}, {slot}, 0x{b10:02X}, 0x{b11:02X}"]
        base = B + off
        for pos, f in frames:
            if base + pos in EXTRA_LABELS:
                out += [f"    .global dat_{base + pos:08X}", f"dat_{base + pos:08X}:"]
            if isinstance(f, tuple):
                out.append(f"    pal_goto {ptr_sym(f[1])[0]}")
            else:
                out.append(f)
        return out
    return gen


def pal_anim_fix(seg):
    # goto labels must exist when the descriptor is generated; pre-register interior targets
    def gen(data, off):
        base = B + off
        q = 12
        while True:
            v = word(data, q)
            if v in (0, 1):
                break
            if v == 2:
                t = word(data, q + 4)
                if base < t < base + len(data):
                    LABELS.add(f"dat_{t:08X}")
                break
            q += 8
        return pal_anim(seg)(data, off)
    return gen


def null_ptrs_gen(seg):
    def gen(data, off):
        n = len(data) // 4
        words = struct.unpack(f"<{n}I", data)
        ptr_idx = {4 * i for i, w in enumerate(words) if w}
        check_plain(seg, off, len(data), ptr_idx)
        out, i = [], 0
        while i < n:
            if words[i] == 0:
                j = i
                while j < n and words[j] == 0:
                    j += 1
                out.append(f"    null_ptrs {j - i}")
                i = j
            else:
                sym, v = ptr_sym(words[i])
                d = SEG_DELTA[seg]
                bv = struct.unpack_from("<I", bm, off + d + 4 * i)[0]
                base_sym = sym
                assert merge_bm.bm_value(base_sym) + (v & 1 if base_sym.startswith("sub_") else 0) == bv, sym
                out.append(f"    .4byte {sym}")
                i += 1
        return out
    return gen


def rows(macro, fmt, per_row, note=None):
    sz = struct.calcsize(fmt)

    def gen(data, off, seg=None):
        assert len(data) % (sz * per_row) == 0
        out = []
        for r in range(len(data) // (sz * per_row)):
            v = struct.unpack_from("<" + fmt[1:].__class__(fmt[-1]) * per_row if False else "<" + fmt[-1] * per_row, data, r * sz * per_row)
            out.append(f"    {macro} " + ", ".join(h(x) for x in v) + f"   @ {r}")
        return out
    return gen


def with_check(seg, g):
    def gen(data, off):
        check_plain(seg, off, len(data))
        return g(data, off)
    return gen


def steps(data, off):
    out = []
    i = 0
    while data[i] != 0x7F:
        dx, dy = struct.unpack_from("<bb", data, i)
        out.append(f"    step_off {dx}, {dy}")
        i += 2
    assert data[i:] == bytes([0x7F, 0, 0, 0]) and len(data) == i + 4
    out.append("    step_off_end")
    return out


def keyval(data, off):
    out = []
    n = len(data) // 8
    for i in range(n - 1):
        k, v = struct.unpack_from("<2I", data, 8 * i)
        out.append(f"    key_val {h(k)}, {h(v)}")
    assert struct.unpack_from("<2I", data, 8 * (n - 1)) == (0xFF, 0xFF)
    out.append("    key_val 0xFF, 0xFF")
    return out


def main() -> None:
    total = 0
    c2, c3 = "code_02", "code_03"
    # menu_sprite4 lists
    for seg, off, size in [
        (c2, 0x2D914, 0x38), (c2, 0x3324C, 0x10), (c2, 0x3325C, 0x1C), (c2, 0x33278, 8), (c2, 0x33280, 8),
        (c2, 0x33288, 8), (c2, 0x31798, 0xC), (c2, 0x317A4, 0x2C), (c3, 0x35208, 0x30),
        (c3, 0x35238, 8), (c3, 0x35240, 8), (c3, 0x35248, 8), (c3, 0x35250, 8), (c3, 0x35258, 8),
        (c3, 0x35260, 8), (c3, 0x35268, 8), (c3, 0x35270, 8), (c3, 0x35278, 8), (c3, 0x35280, 8),
        (c3, 0x36EF8, 0x10), (c3, 0x36F08, 0x14)]:
        total += sub(seg, off, size, menu_list(seg))
    # palette / tile animation descriptors
    for off, size in [(0x2526C, 0x50), (0x252BC, 0x1C), (0x2D9BC, 0x18), (0x2D9D4, 0x30)]:
        total += sub(c2, off, size, pal_anim_fix(c2))
    # null runs in pointer tables
    for seg, off, size in [
        (c2, 0x2696C, 0x24), (c2, 0x27378, 0x44), (c2, 0x273D0, 0x10), (c2, 0x275A4, 0x10), (c2, 0x275C4, 0x34),
        (c2, 0x2779C, 0x10), (c2, 0x277BC, 0x10), (c2, 0x29CDC, 0x28), (c2, 0x29D0C, 0x18), (c2, 0x29D3C, 8),
        (c2, 0x29DCC, 0x24), (c2, 0x29E74, 0x24)]:
        total += sub(seg, off, size, null_ptrs_gen(seg))
    # u32 slots holding u16 values (strh'd), indexed by variant*4 [tentative: colours]
    for off in (0x2DD6C, 0x2DD84, 0x2F974, 0x2F98C):
        total += sub(c2, off, 0x14, with_check(c2, rows("u32_row", "<I", 5)))
    # per-variant u32 masks / pairs indexed by [r5+0x16]
    for off in (0x24424, 0x249B4, 0x24C74, 0x24FEC):
        total += sub(c2, off, 8, with_check(c2, rows("u32_row", "<I", 2)))
    for off in (0x24498, 0x24510, 0x24648):
        total += sub(c2, off, 0x10, with_check(c2, rows("u32_row", "<I", 2)))
    total += sub(c2, 0x24A98, 0x14, with_check(c2, steps))
    total += sub(c2, 0x2A0E8, 0x10, with_check(c2, keyval))
    # per-variant byte pair rows ([variant*2]) and 3x4 halfword / 3x8 byte rows
    for seg, off in [(c3, 0x35E34), (c3, 0x360FC), (c3, 0x362EC), (c3, 0x36460)]:
        total += sub(seg, off, 8, with_check(seg, rows("u8_row", "<B", 2)))
    total += sub(c3, 0x36488, 0x18, with_check(c3, rows("u16_row", "<H", 4)))
    total += sub(c3, 0x364C8, 0x18, with_check(c3, rows("u8_row", "<B", 8)))
    print("TOTAL", total, "B")


if __name__ == "__main__":
    main()
