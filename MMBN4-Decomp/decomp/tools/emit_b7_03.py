#!/usr/bin/env python3
"""Batch-7 task 3: decode small opaque tables in code_02 / code_03 (Claude, 2026-11-29).

Each block is replaced in place (the `incrom` line must match exactly; a second run is a no-op).
Macros: include/b7_03.inc. RS and BM content must be equal at the segment delta.

  code_02 0x0802FAC0 (128 B)  menu_sprite8 list (15 records + terminator), read by sub_08031710
  code_02 0x08032CDC (152 B)  150 item-id bytes + 2 B padding, item menu order (sub_08032CA8)
  code_02 0x080349E0 (80 B)   20 event-flag words 0x85..0x98 (shuffled), sub_080349A0
  code_03 0x0803BF50 (80 B)   the same 20 flags, sub_0803BEB0
  code_03 0x0803C2F4 (88 B)   44 u16 ids interleaved with 0 (sub_0803C2D8), step 3
  code_03 0x08036F1C (64 B)   menu_sprite4 list (15 records + terminator), read by sub_08053F8C
  code_03 0x08043834 (80 B)   DMA/anim descriptor stream (anim_dst + anim_frame); the ROM pointers are data-region labels (BM differs through externs)

Run from decomp/: python3 tools/emit_b7_03.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
BASE = 0x08000000
DELTAS = {"code_02": 0x4, "code_03": 0x8}


def u32(d, o):
    return struct.unpack_from("<I", d, o)[0]


def label(addr):
    return f"dat_{addr:08X}"


def menu8(d):
    out = []
    n = len(d) // 8
    for i in range(n - 1):
        k, ident, unk, param = struct.unpack_from("<BBHI", d, 8 * i)
        assert unk == 0xFFFF
        out.append(f"    menu_sprite8 {k}, {ident}, 0x{unk:04X}, 0x{param:X}")
    assert d[-8:] == b"\xff" * 8
    out.append("    menu_sprite8_end")
    return out


def menu4(d):
    out = []
    n = len(d) // 4
    for i in range(n - 1):
        k, ident, param = struct.unpack_from("<BBH", d, 4 * i)
        out.append(f"    menu_sprite4 {k}, {ident}, 0x{param:04X}")
    assert d[-4:] == b"\xff" * 4
    out.append("    menu_sprite4_end")
    return out


def item_ids(d):
    assert d[150:] == b"\0\0"
    ids = list(d[:150])
    out = []
    for i in range(0, 150, 10):
        out.append("    id_bytes " + ", ".join(f"0x{b:02X}" for b in ids[i:i + 10]))
    out.append("    .hword 0   @ padding")
    return out


def flags(d):
    out = []
    for i in range(0, len(d), 4):
        v = u32(d, i)
        assert v < 0x10000
        out.append(f"    event_flag_word 0x{v:04X}")
    return out


def id_pairs(d):
    out = []
    for i in range(0, len(d), 4):
        v, z = struct.unpack_from("<HH", d, i)
        assert z == 0
        out.append(f"    id_hword_pair 0x{v:04X}")
    return out


def dma_stream(d, bm_d):
    """Groups: anim_dst dst, len; anim_frame 0xFFFF0000, src ...; then (0xA, 1) / (1, 0) end frames.
    Only words 0x03002A90 / 0x40 pairs and ROM pointers (0x086Cxxxx) are special."""
    out = []
    i = 0
    n = len(d) // 4
    while i < n:
        w = u32(d, 4 * i)
        if w in (0x03002A90,) and u32(d, 4 * i + 4) == 0x40:
            out.append(f"    anim_dst 0x{w:08X}, 0x{u32(d, 4 * i + 4):X}")
            i += 2
            continue
        a, b = w, u32(d, 4 * i + 4)
        if b >> 24 == 0x08:
            # the label carries the RS address; externs.inc maps it to the BM address
            out.append(f"    anim_frame 0x{a:08X}, {label(b)}")
        else:
            assert b in (0, 1) and a in (1, 0xA), (a, b)
            out.append(f"    anim_frame 0x{a:08X}, 0x{b:X}")
        i += 2
    return out


BLOCKS = [
    ("code_02", 0x2FAC0, 0x80, menu8),
    ("code_02", 0x32CDC, 0x98, item_ids),
    ("code_02", 0x349E0, 0x50, flags),
    ("code_03", 0x3BF50, 0x50, flags),
    ("code_03", 0x3C2F4, 0x58, id_pairs),
    ("code_03", 0x36F1C, 0x40, menu4),
    ("code_03", 0x43834, 0x50, "dma"),
]


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    texts = {}
    done = 0
    for seg, off, size, fn in BLOCKS:
        path = DECOMP / f"asm/{seg}.s"
        text = texts.setdefault(seg, path.read_text(encoding="utf-8"))
        line = f"    incrom 0x{off:X}, 0x{size:X}\n"
        if text.count(line) == 0:
            continue  # already emitted
        assert text.count(line) == 1, line
        delta = DELTAS[seg]
        d = rs[off:off + size]
        bd = bm[off + delta:off + delta + size]
        if fn == "dma":
            # RS and BM differ only in the 086Cxxxx source pointers (the labels shift in BM)
            diff = [i for i in range(0, size, 4) if d[i:i + 4] != bd[i:i + 4]]
            assert diff and all(u32(d, i) >> 24 == 8 and u32(bd, i) >> 24 == 8 for i in diff)
            out = dma_stream(d, bd)
        else:
            assert d == bd, f"RS and BM differ at 0x{off:X}"
            out = fn(d)
        texts[seg] = text.replace(line, "\n".join(out) + "\n", 1)
        done += size
        print(f"{seg} 0x{BASE + off:08X}: {size} B -> {len(out)} lines")
    for seg, text in texts.items():
        (DECOMP / f"asm/{seg}.s").write_text(text, encoding="utf-8", newline="\n")
    print(f"{done} bytes decoded")


if __name__ == "__main__":
    main()
