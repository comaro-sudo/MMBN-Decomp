#!/usr/bin/env python3
"""Batch 10 task 3: tails behind bogus `ms_end` decodes, map-init dispatch, jack-in rows and warp records.

  * Map-init routine heads: map-script ops (the decoder already has them) in front of a decoded `map-init
    dispatch`, reached from the group pointer tables; decoded with emit_map_scripts.format_instr to the exact end.
  * Jack-in rows of groups 0x90..0x94: sub_0802A28C's table 0x08029D6C has more entries than batch 9 read.
  * Map music bytes (reader 0x0802BCCC), one per map of the group.
  * Tables read by text-script commands (sub_0804FA.. .. sub_0804FE24) and other code, see TABLES below.
  * Tile-animation descriptors and lists (TileAnim_Start 0x08002048, TileAnim_StartList 0x08002500).
  * One cutscene tail behind the warp record 0x0808959C.
Every replacement asserts the old lines, RS == BM at the segment delta (pointers through merge_bm), and is a
no-op on a second run. Macros: include/b10_03.inc.
The u16 lists of TileAnimHandler_ComposeTiles (tile index | flip) are tile maps and stay incrom.
Claude, 2026-12-25. Run from decomp/: python3 tools/emit_b10_03.py
"""
from pathlib import Path
import re
import struct
import sys

DECOMP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(DECOMP / "tools"))
import emit_cutscene_scripts as csc  # noqa: E402
import emit_map_scripts as ms  # noqa: E402
import merge_bm  # noqa: E402

B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
INC = re.compile(r"^    incrom 0x([0-9A-F]+), 0x([0-9A-F]+)$")
HDR = re.compile(r"^    @ map script 0x(08[0-9A-F]{6})\.\.0x(08[0-9A-F]{6})$")

TEXT: dict[str, str] = {}
done_bytes = 0


def seg_of(a):
    for name, s0, s1, d in ms.TARGET_SEGS:
        if s0 <= a < s1:
            return name, d
    raise ValueError(hex(a))


def load(seg):
    if seg not in TEXT:
        TEXT[seg] = (DECOMP / f"asm/{seg}.s").read_text(encoding="utf-8")
    return TEXT[seg]


def u32(a):
    return struct.unpack_from("<I", rs, a - B)[0]


def s32(a):
    v = u32(a)
    return v - (1 << 32) if v >> 31 else v


def same(a, b):
    """RS == BM for [a, b) at the segment delta."""
    d = seg_of(a)[1]
    assert rs[a - B:b - B] == bm[a - B + d:b - B + d], f"RS != BM at 0x{a:08X}"


def ptr(a):
    """The pointer stored at `a` as a symbol that is right in both versions."""
    d = seg_of(a)[1]
    r, v = u32(a), struct.unpack_from("<I", bm, a - B + d)[0]
    lab = f"dat_{r:08X}"
    assert B <= r < B + 0x800000 and merge_bm.bm_value(lab) == v, f"pointer at 0x{a:08X}"
    return lab


def replace(a, b, new):
    """Replace the lines that cover [a, b) (incrom and bogus one-byte `ms_end` blocks) by `new`.
    `new[0]` is a comment naming `a`; when it is already there, nothing is done."""
    global done_bytes
    seg = seg_of(a)[0]
    lines = load(seg).split("\n")
    if new[0] in lines:
        return
    units = []  # (start, end, first line, end line)
    i = 0
    while i < len(lines):
        m = INC.match(lines[i])
        if m:
            s = B + int(m[1], 16)
            units.append((s, s + int(m[2], 16), i, i + 1))
        m = HDR.match(lines[i])
        if m and int(m[2], 16) == int(m[1], 16) + 1 and lines[i + 1] == "    ms_end":
            units.append((int(m[1], 16), int(m[2], 16), i, i + 2))
        i += 1
    over = sorted(u for u in units if u[0] < b and u[1] > a)
    assert over and over[0][0] <= a and over[-1][1] >= b, f"0x{a:08X}: not covered"
    for x, y in zip(over, over[1:]):
        assert x[1] == y[0] and x[3] == y[2], f"0x{a:08X}: lines do not tile"
    s, e = over[0][0], over[-1][1]
    assert over[0][0] == a or INC.match(lines[over[0][2]]), f"0x{a:08X}: starts inside a block"
    pre = [f"    incrom 0x{s - B:X}, 0x{a - s:X}"] if s < a else []
    post = [f"    incrom 0x{b - B:X}, 0x{e - b:X}"] if e > b else []
    lines[over[0][2]:over[-1][3]] = pre + new + post
    TEXT[seg] = "\n".join(lines)
    done_bytes += b - a


def exact(seg, old, new, gain):
    """Replace an exact block of text once."""
    global done_bytes
    text = load(seg)
    old, new = "\n".join(old) + "\n", "\n".join(new) + "\n"
    if new in text:
        return
    assert text.count(old) == 1, f"{seg}: old text not found: {old[:80]!r}"
    TEXT[seg] = text.replace(old, new)
    done_bytes += gain


def fill(a, b):
    assert rs[a - B:b - B] == bytes(b - a)
    return [f"    .fill {b - a}, 1, 0   @ alignment padding"]


# ---------------------------------------------------------------- map-init routine heads
# (start of the span, start of the script, end = the decoded dispatch that follows)
SCRIPTS = [
    (0x0805463E, 0x0805463E, 0x0805464E), (0x08054D07, 0x08054D08, 0x08054D20),
    (0x08054E3A, 0x08054E3C, 0x08054E59), (0x08059827, 0x08059828, 0x08059859),
    (0x08059A81, 0x08059A84, 0x08059AA1), (0x08059E95, 0x08059E95, 0x08059ED0),
    (0x0805D98D, 0x0805D990, 0x0805D9CE), (0x0805DF84, 0x0805DF84, 0x0805DFA1),
    (0x0805E500, 0x0805E500, 0x0805E520), (0x08062E41, 0x08062E44, 0x08062E5F),
    (0x08062F3A, 0x08062F3C, 0x08062F49), (0x08063307, 0x08063308, 0x08063332),
    (0x0806373E, 0x08063740, 0x0806379B), (0x080696F7, 0x080696F7, 0x08069709),
    (0x0806AD49, 0x0806AD4C, 0x0806AD62), (0x0806AF77, 0x0806AF78, 0x0806AF8E),
    (0x0806B1F5, 0x0806B1F8, 0x0806B20A), (0x0806DAA6, 0x0806DAA6, 0x0806DAAF),
    (0x0806DB0C, 0x0806DB0C, 0x0806DB15), (0x0806DB57, 0x0806DB57, 0x0806DB60),
    (0x0806DBCF, 0x0806DBD0, 0x0806DBD9), (0x080701F2, 0x080701F2, 0x08070242),
    (0x08070316, 0x08070316, 0x08070326), (0x0807036D, 0x0807036D, 0x0807037D),
    (0x080703C1, 0x080703C1, 0x080703D1), (0x0807045E, 0x0807045E, 0x0807046E),
    (0x080704E5, 0x080704E5, 0x080704F5), (0x08071921, 0x08071924, 0x08071934),
    (0x08071A0F, 0x08071A10, 0x08071A20), (0x08071A9D, 0x08071AA0, 0x08071AC2),
    (0x08071C50, 0x08071C50, 0x08071C60), (0x08071CF5, 0x08071CF8, 0x08071D08),
    (0x08071D71, 0x08071D74, 0x08071D84), (0x08071E96, 0x08071E98, 0x08071EA8),
    (0x08074172, 0x08074174, 0x0807417C), (0x08074657, 0x08074658, 0x08074696),
    (0x080747F6, 0x080747F8, 0x0807480E), (0x08074AAE, 0x08074AB0, 0x08074AC0),
    (0x080763E3, 0x080763E4, 0x080763F4), (0x080776AE, 0x080776B0, 0x080776C9),
    (0x08077923, 0x08077924, 0x08077928), (0x0807D076, 0x0807D078, 0x0807D081),
    (0x0807D339, 0x0807D33C, 0x0807D362),
]


def script_lines(a, b):
    """Map-script lines for [a, b); b must be an instruction boundary."""
    d = seg_of(a)[1]
    out = [f"    @ map script 0x{a:08X}..0x{b:08X} (map-init head)"]
    p = a
    while p < b:
        r = ms.format_instr(rs, bm, p, d)
        if not r and rs[p - B] == 0x3F and bm[p - B + d] == 0x3F:
            # op 0x3F (sub_0802CFDE, WriteChipKey, 3 bytes): the key differs between the versions
            rk = struct.unpack_from("<H", rs, p - B + 1)[0]
            bk = struct.unpack_from("<H", bm, p - B + d + 1)[0]
            assert bk > rk
            r = (3, f"    ms_u16 0x3F, 0x{rk:04X}+0x{bk - rk:X}*VERSION_BM")
        assert r, f"map script: cannot format 0x{p:08X}"
        out.append(r[1])
        p += r[0]
    assert p == b, f"map script 0x{a:08X}: ends at 0x{p:08X}, not 0x{b:08X}"
    return out


def scripts():
    for s, a, b in SCRIPTS:
        new = [f"    @ b10-3 0x{s:08X}"]
        if a > s:
            new += fill(s, a)
        same(s, a)
        replace(s, b, new + script_lines(a, b))


# ---------------------------------------------------------------- jack-in rows, music bytes, map-init heads
def row(a):
    """16-byte jack-in row (bogus ms_end + incrom before)."""
    same(a, a + 16)
    r = rs[a - B:a - B + 16]
    assert all(v == 0xFF or v < 0x20 for v in r), hex(a)
    replace(a, a + 16, [f"    @ jack-in row 0x{a:08X}", "    jackin_row " + ", ".join(f"0x{v:02X}" for v in r)])


def songs(a, n, pad=0, script_end=None):
    """n per-map song bytes, then padding, then (optionally) a map script up to script_end."""
    same(a, a + n + pad)
    assert all(v < 0x40 for v in rs[a - B:a - B + n])
    new = [f"    @ map music 0x{a:08X} ({n} maps; BN4_MAP_MUSIC list)",
           "    map_songs " + ", ".join(f"0x{v:02X}" for v in rs[a - B:a - B + n])]
    end = a + n + pad
    if pad:
        new += fill(a + n, end)
    if script_end:
        new += script_lines(end, script_end)
        end = script_end
    replace(a, end, new)


def jackin_and_music():
    # rows of groups 0x90..0x94 (indices 16..20 of the table at 0x08029D6C)
    for i in range(16, 21):
        tab, j = u32(B + 0x29D6C + 4 * i), 0
        while u32(tab + 4 * j) >> 24 == 8:
            row(u32(tab + 4 * j))
            j += 1
    # music: the records at 0x0802B1BC.. give the lists
    listed = {u32(B + 0x2B1BC + 8 * k + 4) for k in range(13)}
    for a, n, pad, end in (
            (0x0806961C, 2, 2, None), (0x080701E0, 8, 0, None), (0x0807187C, 16, 0, 0x0807189C),
            (0x0807412C, 12, 0, None), (0x08075F98, 16, 0, None), (0x080774D0, 3, 1, 0x080774DD),
            (0x08079C28, 4, 0, None), (0x0807CD50, 3, 1, 0x0807CD5D), (0x0807FFB8, 4, 0, None),
            (0x08082AC0, 8, 0, None)):
        assert a in listed, hex(a)
        songs(a, n, pad, end)
    songs(0x0806AB3C, 4, 0, 0x0806AB56)
    songs(0x0806DA94, 5, 3)


# ---------------------------------------------------------------- tables read by code
def byte_rows(a, lens):
    out, p = [], a
    for n in lens:
        same(p, p + n)
        out.append("    byte_row " + ", ".join(f"0x{v:02X}" for v in rs[p - B:p - B + n]))
        p += n
    return out, p


def word_rows(a, n, per=4):
    same(a, a + 4 * n)
    v = [f"0x{u32(a + 4 * k):08X}" for k in range(n)]
    return ["    word_row " + ", ".join(v[k:k + per]) for k in range(0, n, per)], a + 4 * n


def table(a, what, res):
    lines, end = res
    replace(a, end, [f"    @ {what} 0x{a:08X}"] + lines)


def tables():
    # text-script commands (printStoryData family)
    table(0x0804FB98, "u32 per text command 0..8 (bias subtracted from the value; code before sub_0804FBBC)",
          word_rows(0x0804FB98, 9))
    table(0x0804FC78, "u32 pair", word_rows(0x0804FC78, 2, 2))
    table(0x0804FCD8, "story-data index rows (sub_0804FC80)", byte_rows(0x0804FCD8, [4] * 4))
    table(0x0804FEA8, "story-data row starts (sub_0804FCE8..sub_0804FE24)", word_rows(0x0804FEA8, 4))
    table(0x0804FEC0, "story-data option rows (sub_0804FCE8..sub_0804FE24)", byte_rows(0x0804FEC0, [4] * 4))
    # map object tables
    a = 0x08073468
    same(a, a + 64)
    table(a, "(x, y) points, 8 bytes a row",
          ([f"    fx_xy {s32(a + 8 * k)}, {s32(a + 8 * k + 4)}" for k in range(8)], a + 64))
    a = 0x080898E4
    same(a, a + 72)
    assert all(u32(a + 4 * k) & 0xFFFF == 0 for k in range(18))   # fx_xyz (include/b7_12.inc) shifts by 16
    table(a, "(x, y, z) positions (the first is read by sub_08089A00)",
          ([f"    fx_xyz {s32(a + 12 * k) >> 16}, {s32(a + 12 * k + 4) >> 16}, {s32(a + 12 * k + 8) >> 16}" for k in range(6)],
           a + 72))
    table(0x080899F8, "byte per variant [r5+4] (sub_080899E4)", byte_rows(0x080899F8, [8]))
    for a, n in ((0x08089E98, 4), (0x08089E9C, 4), (0x08089EA0, 8), (0x08089EA8, 12)):
        table(a, "byte list of dat_08089E88 (sub_08089E18 / sub_08089E40)", byte_rows(a, [n]))
    table(0x080920F0, "u32 values picked with weights (sub_080920AC)", word_rows(0x080920F0, 11))


# ---------------------------------------------------------------- tile animation
def tdesc(a, comment=True):
    """A tile-anim descriptor: header, {value, duration} frames, end (0) or restart (1)."""
    w0, w1, w2 = u32(a), u32(a + 4), u32(a + 8)
    same(a + 4, a + 12)
    if w0 >> 24 == 8:
        p0 = ptr(a)
    else:
        same(a, a + 4)
        p0 = f"0x{w0:08X}"
    out = [f"    @ tile-anim descriptor 0x{a:08X}",
           f"    tanim_hdr {p0}, 0x{w1:08X}, 0x{w2 & 0xFF:02X}, {(w2 >> 8) & 0xFF}, "
           f"0x{(w2 >> 16) & 0xFF:02X}, 0x{w2 >> 24:02X}"]
    q = a + 12
    while u32(q) not in (0, 1):
        v, dur = u32(q), u32(q + 4)
        same(q + 4, q + 8)
        assert 0 < dur < 0x10000
        if v >> 24 == 8:
            out.append(f"    tanim_frame {ptr(q)}, {dur}")
        else:
            same(q, q + 4)
            out.append(f"    tanim_frame 0x{v:08X}, {dur}")
        q += 8
    same(q, q + 4)
    out.append("    tanim_end" if u32(q) == 0 else "    tanim_restart")
    return out, q + 4


def tile_anims():
    # palette descriptors and the two DMA descriptors used by cutscene/map scripts
    for a in (0x0808B69C, 0x0808B6B4):
        lines, end = tdesc(a)
        replace(a, end, lines)
    for a in (0x08062594, 0x080625AC):
        lines, end = tdesc(a)
        replace(a, end, lines)
    # a one-entry list (its pointer and terminator still incrom), a zero byte before, map-script head after
    a, e = 0x0805E2B3, 0x0805E2E8
    same(a, a + 1)
    same(a + 5, a + 9)
    assert u32(a + 5) == 0xFFFFFFFF
    replace(a, e, [f"    @ b10-3 0x{a:08X}"] + fill(a, a + 1)
            + [f"    @ tile-anim list 0x{a + 1:08X}", f"    .4byte {ptr(a + 1)}", "    tile_anim_end"]
            + script_lines(a + 9, e))
    # tile-anim lists (map op 0x2A -> TileAnim_StartList): only the terminator is left
    for seg, a, prev in (("code_04", 0x08059EF4, "    .4byte dat_0805921C"),
                         ("code_04b", 0x0805E570, "    .4byte dat_0805D2CC")):
        assert u32(a) == 0xFFFFFFFF
        same(a, a + 4)
        exact(seg, [prev, f"    incrom 0x{a - B:X}, 0x4"], [prev, "    tile_anim_end"], 4)
    # descriptor whose header was cut in two: 8 bytes incrom, the rest decoded as anim_frame/anim_end
    a = 0x0806A6F8
    lines, end = tdesc(a)
    text = load("code_04d")
    if "\n".join(lines) not in text:
        old = text.split("\n")
        i = old.index("    incrom 0x6A6F8, 0x8")
        j = i + 1
        while re.match(r"    anim_(frame|end) ", old[j]):
            j += 1
        assert (j - i - 1) * 8 == end - a - 8, "anim lines do not match the descriptor"
        exact("code_04d", old[i:j], lines, 8)


# ---------------------------------------------------------------- the rest
def misc():
    # EWRAM pointer list behind a bogus ms_write_u8 decode (dat_080515C4)
    same(0x080515C4, 0x080515CC)
    exact("code_04", ["    @ map script 0x080515C4..0x080515CB", "    ms_write_u8 0x250200AA, 0xAA", "    ms_end",
                      "    incrom 0x515CB, 0x1"],
          [f"    .4byte 0x{u32(0x080515C4):08X}", f"    .4byte 0x{u32(0x080515C8):08X}"], 1)
    # first list of the warp table at 0x0805CF5C (two records)
    a, new = 0x0805CF74, ["    @ warp records 0x0805CF74..0x0805CF94"]
    same(a, a + 32)
    for p in (a, a + 16):
        o = p - B
        new.append(f"    warp 0x{rs[o]:02X}, 0x{rs[o + 1]:02X}, 0x{rs[o + 2]:02X}, {rs[o + 3]}, "
                   + ", ".join(f"({s32(p + 4 + 4 * k) >> 16} << 16)" for k in range(3)))
        assert all(u32(p + 4 + 4 * k) & 0xFFFF == 0 for k in range(3))
    replace(a, a + 32, new)


def cutscene_tail():
    """Cutscene script behind warp record 0x0808959C, up to sub_08089624 (it was split by bogus anim_frame lines)."""
    a, stop = 0x080895AC, 0x08089624
    d = seg_of(a)[1]
    out = [f"    @ cutscene script 0x{a:08X}..", ]
    p, last = a, None
    while p < stop:
        if rs[p - B:stop - B] == bytes(stop - p) and last and stop - p < 4:
            break
        r = csc.format_instr(rs, bm, p, d)
        if not r or p + r[0] > stop:
            print(f"cutscene tail: stops at 0x{p:08X}, left as is")
            return
        out.append(r[1])
        last = bool(csc.decode_one(rs, p)[4])
        p += r[0]
    if not last:
        print("cutscene tail: no terminator, left as is")
        return
    if p < stop and rs[p - B] == 0:
        # the script's own target (op 0x1B / csc_jump) is this final csc_end
        same(p, p + 1)
        out.append("    csc_end")
        p += 1
    out[0] += f"0x{p:08X} (behind warp record 0x0808959C)"
    if p < stop:
        out += fill(p, stop)
    old = ["    incrom 0x895AC, 0xC", "    anim_frame 0x470140FF, sub_08089698",
           "    anim_frame 0x4701FF02, sub_0809F2FC", "    anim_frame 0x4701FF02, sub_08089624",
           "    incrom 0x895D0, 0x54"]
    exact("code_05", old, out, 12 + 0x54)


def main():
    scripts()
    jackin_and_music()
    tables()
    tile_anims()
    misc()
    cutscene_tail()
    for seg, text in TEXT.items():
        p = DECOMP / f"asm/{seg}.s"
        if p.read_text(encoding="utf-8") != text:
            p.write_text(text, encoding="utf-8", newline="\n")
    print(f"b10_03: {done_bytes} bytes decoded")


if __name__ == "__main__":
    main()
