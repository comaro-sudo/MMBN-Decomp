#!/usr/bin/env python3
"""Batch-7 task b7-01: decode 15 opaque incrom tables of code_00 / code_01 (macros: include/b7_01.inc).

code_00: gBgPresets 0x1C04 (22 x 4 BGCNT), gObjectPoolInitDescs 0x3444 (6 x 16), gOverlayTaskTable 0x377C
  (8 x 16, function pointers become labels), BN4_SAVE_SLOT_OFFSETS 0x61AC (23 words).
code_01: BN4_PANEL_PATTERNS lists 0x124E0 and the list set 0x1DB1C (7F-ended (dx,dy) pairs, labelled),
  BN4_PANEL_MASKS 0x12618 (9 x 2 words), timed status table 0x18560 (4 groups x 4), mode->folder pointer
  table 0x18610 (64 NULLs), mode flag bytes 0x1873C, BN4_BATTLE_MODE_FLAGS 0x18787, BN4_BUSTING_TABLE 0x1881D
  (run-length), random-pick rows 0x188E0, 12 preset folders 0x17CC8..0x17F98 (chip_code), BG rect list 0x1DD90.
Every block is checked against RS and BM (equal at the segment delta; the pointer table is rebased by labels).
Idempotent. Run from decomp/: python3 tools/emit_b7_01.py
Claude, 2026-12-12.
"""
from pathlib import Path
import re
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
texts = {}
delta = {}


def seg(name):
    if name not in texts:
        t = (DECOMP / f"asm/{name}.s").read_text(encoding="utf-8")
        texts[name] = t
        delta[name] = int(re.search(r"\.set SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", t).group(1), 16)
    return texts[name]


def same(name, off, n):
    seg(name)
    return rs[off:off + n] == bm[off + delta[name]:off + delta[name] + n]


def lab(off):
    return [f"    .global dat_{B + off:08X}", f"dat_{B + off:08X}:"]


def replace(name, old, new, marker):
    t = seg(name)
    if marker in t and old not in t:
        print(f"{name}: {marker.strip()} already done")
        return
    assert t.count(old) == 1, (name, old[:60])
    texts[name] = t.replace(old, "\n".join(new) + "\n", 1)
    print(f"{name}: {marker.strip()}")


def incrom(off, n):
    return f"    incrom 0x{off:X}, 0x{n:X}\n"


def u(fmt, off):
    return struct.unpack_from("<" + fmt, rs, off)


def has_label(name):
    return any(f"\n{name}:" in seg(Path(p).stem) for p in map(str, (DECOMP / "asm").glob("*.s")))


def pat_lists(name, off, size, tbl_off, count):
    assert same(name, off, size)
    starts = list(u(f"{count}I", tbl_off))
    out, p, got = [], off, []
    while p - off < size and (p - off < size - 1 or True):
        if B + p not in starts:
            break
        got.append(B + p)
        out += lab(p)
        cells = []
        while rs[p] != 0x7F:
            cells.append(f"pat_cell {struct.unpack_from('<bb', rs, p)[0]}, {struct.unpack_from('<bb', rs, p)[1]}")
            p += 2
        p += 1
        out.append("    " + "; ".join(cells + ["pat_end"]))
    assert got == starts, "list starts differ from the pointer table"
    pad = rs[p:off + size]
    assert not any(pad)
    if pad:
        out.append(f"    .fill {len(pad)}, 1, 0   @ padding")
    return out


def main():
    # ---- code_00
    assert same("code_00", 0x1C04, 0xB0)
    out = ["    @ b7-01: 22 presets of BG0..BG3 control values"]
    for i in range(22):
        out.append("    bg_preset " + ", ".join(f"0x{v:04X}" for v in u("4H", 0x1C04 + 8 * i)) + f"   @ {i}")
    replace("code_00", incrom(0x1C04, 0xB0), out, "b7-01: 22 presets")

    assert same("code_00", 0x3444, 0x60)
    out = ["    @ b7-01: 6 object pool descriptors"]
    for i in range(6):
        o = 0x3444 + 16 * i
        a, b, size, kind, stride, cnt = u("IIHBBB", o)
        assert not any(rs[o + 13:o + 16])
        out.append(f"    pool_desc 0x{a:08X}, 0x{b:08X}, 0x{size:X}, 0x{kind:02X}, 0x{stride:02X}, {cnt}   @ {i}")
    replace("code_00", incrom(0x3444, 0x60), out, "b7-01: 6 object pool")

    out = ["    @ b7-01: 8 overlay tasks"]
    for i in range(8):
        o = 0x377C + 16 * i
        fn, w4, w8, bc = u("4I", o)
        assert fn & 1 and 0x08000000 <= fn < 0x09000000
        nm = f"sub_{fn - 1:08X}"
        assert has_label(nm), nm
        bfn = u("I", o)[0]
        assert struct.unpack_from("<I", bm, o + delta["code_00"])[0] != 0
        out.append(f"    overlay_task {nm}, 0x{w4:X}, 0x{w8:X}, 0x{bc:X}   @ {i}")
        assert rs[o + 4:o + 16] == bm[o + 4:o + 16]
    replace("code_00", incrom(0x377C, 0x80), out, "b7-01: 8 overlay")

    assert same("code_00", 0x61AC, 0x5C)
    out = ["    @ b7-01: 23 save pointer offsets"]
    out += [f"    save_off 0x{v:08X}   @ {i}" for i, v in enumerate(u("23I", 0x61AC))]
    replace("code_00", incrom(0x61AC, 0x5C), out, "b7-01: 23 save")

    # ---- code_01
    out = ["    @ b7-01: panel pattern lists (dx, dy) ended by 0x7F"] + pat_lists("code_01", 0x124E0, 0xD0, 0x125B0, 26)
    replace("code_01", incrom(0x124E0, 0xD0), out, "b7-01: panel pattern")
    out = ["    @ b7-01: pattern lists"] + pat_lists("code_01", 0x1DB1C, 0xA4, 0x1DAD0, 19)
    replace("code_01", incrom(0x1DB1C, 0xA4), out, "b7-01: pattern lists")

    assert same("code_01", 0x12618, 0x48)
    w = u("18I", 0x12618)
    out = ["    @ b7-01: 9 panel masks"] + [f"    panel_mask 0x{w[2*i]:X}, 0x{w[2*i+1]:X}   @ {i}" for i in range(9)]
    replace("code_01", incrom(0x12618, 0x48), out, "b7-01: 9 panel")

    assert same("code_01", 0x18560, 0x80)
    out = ["    @ b7-01: timed status durations, 4 groups x 4"]
    for g in range(4):
        for r in range(4):
            o = 0x18560 + 32 * g + 8 * r
            m, f, fld, z = u("IHBB", o)
            assert z == 0
            out.append(f"    status_dur 0x{m:X}, {f}, 0x{fld:02X}")
    replace("code_01", incrom(0x18560, 0x80), out, "b7-01: timed status")

    assert same("code_01", 0x18610, 0x100) and not any(rs[0x18610:0x18710])
    replace("code_01", incrom(0x18610, 0x100),
            ["    .fill 64, 4, 0   @ b7-01: battle modes 0..63: no fixed folder (modes 64..67 follow, 68..74 after)"],
            "b7-01: battle modes 0..63")

    assert same("code_01", 0x1873C, 0x4B)
    assert list(rs[0x1873C:0x1877C]) == [1] * 64 and list(rs[0x1877C:0x18780]) == [0] * 4 and list(rs[0x18780:0x18787]) == [1] * 7
    replace("code_01", incrom(0x1873C, 0x4B),
            ["    .fill 64, 1, 1   @ b7-01: per battle mode 0..74 flag",
             "    .fill 4, 1, 0   @ modes 64..67 (fixed folders)",
             "    .fill 7, 1, 1"], "b7-01: per battle mode 0..74")

    assert same("code_01", 0x18787, 0x96)
    v = u("75H", 0x18787)
    out = ["    @ b7-01: BN4_BATTLE_MODE_FLAGS, 75 u16 (odd address, .2byte does not align)"]
    for i in range(0, 75, 5):
        out.append("    .2byte " + ", ".join(f"0x{x:04X}" for x in v[i:i + 5]) + f"   @ modes {i}..{i + 4}")
    replace("code_01", incrom(0x18787, 0x96), out, "b7-01: BN4_BATTLE_MODE_FLAGS")

    assert same("code_01", 0x1881D, 0xC3)
    d, out, i = rs[0x1881D:0x188E0], ["    @ b7-01: BN4_BUSTING_TABLE bytes, run-length"], 0
    while i < len(d):
        j = i
        while j < len(d) and d[j] == d[i]:
            j += 1
        out.append(f"    .fill {j - i}, 1, 0x{d[i]:02X}")
        i = j
    # a full regen.sh splits this block: an earlier emitter decodes 0x18874..0x18894 as eight .4byte
    split = (incrom(0x1881D, 0x57) + "    .4byte 0x08080804\n" + "    .4byte 0x08080808\n" * 7
             + incrom(0x18894, 0x4C))
    assert rs[0x18874:0x18894] == struct.pack("<8I", 0x08080804, *[0x08080808] * 7)
    old = split if split in seg("code_01") else incrom(0x1881D, 0xC3)
    replace("code_01", old, out, "b7-01: BN4_BUSTING_TABLE")

    # row 6 differs in BM (0x0536 -> 0x052F, a version-specific id): written with VERSION_BM
    bv = struct.unpack_from("<64H", bm, 0x188E0 + delta["code_01"])
    rv = u("64H", 0x188E0)
    assert [i for i in range(64) if rv[i] != bv[i]] == list(range(48, 56)) and set(rv[48:56]) == {0x536} and set(bv[48:56]) == {0x52F}
    out = ["    @ b7-01: 8 rows of 8 u16, one picked at random per row (sub_080CFA56); row 6 differs in BM"]
    for r in range(8):
        cells = [("0x0536 - 0x7 * VERSION_BM" if x == 0x536 else f"0x{x:04X}") for x in rv[8 * r:8 * r + 8]]
        out.append("    .hword " + ", ".join(cells) + f"   @ row {r}")
    replace("code_01", incrom(0x188E0, 0x80), out, "b7-01: 8 rows of 8 u16")

    assert same("code_01", 0x1DD90, 0x98)
    out = ["    @ b7-01: BG rectangle fills x, y, w, h, pal, mode; ended by 0xFF"]
    for i in range(25):
        out.append("    bg_rect " + ", ".join(str(x) for x in rs[0x1DD90 + 6 * i:0x1DD90 + 6 * i + 6]))
    assert rs[0x1DD90 + 150] == 0xFF and rs[0x1DD90 + 151] == 0
    out.append("    .byte 0xFF, 0")
    replace("code_01", incrom(0x1DD90, 0x98), out, "b7-01: BG rectangle")

    # 12 preset folders of 30 chips, 0x17CC8..0x17F98
    old = (incrom(0x17CC8, 0x58) + "    .4byte dat_08300830\n    .4byte dat_08300830\n    .4byte dat_08310831\n"
           + incrom(0x17D2C, 4) + "    .4byte 0x086D1639\n    .4byte 0x086D086D\n    .4byte 0x0875086D\n"
           + incrom(0x17D3C, 0x90) + "    .4byte 0x081E341D\n    .4byte dat_0830081E\n    .4byte dat_08310830\n"
           + "    .4byte dat_08320831\n" + incrom(0x17DDC, 0x1BC))
    assert same("code_01", 0x17CC8, 0x2D0 - 60)   # folder 11 differs in BM
    hw = u("360H", 0x17CC8)
    out = ["    @ b7-01: 12 preset folders of 30 chips (id | code << 9)"]
    for f in range(12):
        if f in (8, 9, 10, 11):
            out += lab(0x17CC8 + 60 * f)
        row = lambda h: "    " + "; ".join(f"chip_code {x & 0x1FF}, {x >> 9}" for x in h[30 * f:30 * f + 30])
        if f == 11:
            bh = struct.unpack_from("<360H", bm, 0x17CC8 + delta["code_01"])
            out += ["    .if VERSION_BM", row(bh), "    .else", row(hw), "    .endif"]
        else:
            out.append(row(hw))
    replace("code_01", old, out, "b7-01: 12 preset folders")

    for n, t in texts.items():
        (DECOMP / f"asm/{n}.s").write_text(t, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
