#!/usr/bin/env python3
"""Batch 10 task 5: pointer tables and their tails (spans of docs/re/batch10-spans/b10-5.txt).

  1. 0x000000FF list ends after NPC script pointer lists (NpcSpawnList sub_08026748, `cmp r2, #0xff`).
  2. 0xFFFFFFFF list ends of tile-animation lists (TileAnim_StartList sub_08002500 stops at a negative word):
     cutscene op 0x34 lists and BN4_BATTLE_BG_ANIMS. The latter sat as bogus one-word-off `anim_frame` lines.
  3. Rows the pointer tables lead to (bytes / halfwords), one line per table entry.
  4. NPC scripts behind pointer tables, some hidden by bogus `anim_frame` / `ptr table` / cutscene lines.
     Adds NPC op 0x3F (sub_080A8C48, 17 bytes, include/b10_05.inc).
  5. Tile-anim headers and loop ends (TileAnim_Start sub_08002048, TileAnim_UpdateAll sub_080020C0),
     roam pick lists (sub_080A3FA8), and literal-pool / pointer words.
Left as incrom: debug text (0x08026CEC, 0x0804869C), palettes (0x0802DDC4, 0x08017A84), and two unread
spans (0x08000548, 0x080B0268).

Every replacement asserts the old text (an exact `incrom` line, or the sha1 of a multi-line slice), checks
RS == BM at the segment delta (pointers as dat_XXXXXXXX), and is a no-op on a second run.
Claude, 2026-12-25. Run from decomp/: python3 tools/emit_b10_05.py
"""
from __future__ import annotations

import hashlib
import re
import struct
import sys
from pathlib import Path

DECOMP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(DECOMP / "tools"))
import emit_npc_scripts as npc  # noqa: E402
import merge_bm  # noqa: E402

B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()


def u32(a):
    return struct.unpack_from("<I", rs, a - B)[0]


def rb(a, n):
    return rs[a - B:a - B + n]


# ------------------------------------------------------------------ asm files
FILES: dict[str, list[str]] = {}
DELTA: dict[str, int] = {}
DIRTY: set[str] = set()
STATS = {"done": 0, "bytes": 0, "already": 0}


def load(seg):
    if seg not in FILES:
        text = (DECOMP / f"asm/{seg}.s").read_text(encoding="utf-8")
        FILES[seg] = text.split("\n")
        m = re.search(r"SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", text)
        DELTA[seg] = int(m[1], 16) if m else 0
    return FILES[seg]


INC = re.compile(r"^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)\s*$")
BLOCK_HDR = re.compile(r"^\s*@ .*script.*?0x(08[0-9A-F]{6})\.\.0x(08[0-9A-F]{6})")


def line_size(line):
    """Size of a data line, or None when it is not one of the simple kinds."""
    s = line.split("@")[0].strip()
    if not s:
        return 0
    m = INC.match(line)
    if m:
        return int(m[2], 16)
    op, _, rest = s.partition(" ")
    if op in (".4byte", ".word"):
        return 4 * len(rest.split(","))
    if op in ("anim_frame", "anim_frame_v"):
        return 8
    return None


def script_blocks(lines):
    """{first line index: (end index, size)} of every `@ ... script 0xA..0xB` block."""
    out = {}
    for i, line in enumerate(lines):
        m = BLOCK_HDR.match(line)
        if not m:
            continue
        j = i + 1
        while j < len(lines):
            s = lines[j].strip()
            if not s or s.startswith(("@", ".global", "incrom", ".4byte", ".word", "anim_frame")) or s.endswith(":"):
                break
            j += 1
        out[i] = (j, int(m[2], 16) - int(m[1], 16))
    return out


def find_slice(seg, start, end):
    """Line range [i, j) that assembles exactly to [start, end), anchored on an incrom line."""
    lines = load(seg)
    anchor = None
    for i, line in enumerate(lines):
        m = INC.match(line)
        if m:
            a = B + int(m[1], 16)
            if a < end and a + int(m[2], 16) > start:
                anchor = (i, a)
                break
    if anchor is None:
        return None
    blocks = script_blocks(lines)
    ends = {v[0]: (k, v[1]) for k, v in blocks.items()}
    i, a = anchor
    while a > start:
        if i in ends:
            k, n = ends[i]
            i, a = k, a - n
            continue
        n = line_size(lines[i - 1])
        if n is None:
            return None
        i, a = i - 1, a - n
    if a != start:
        return None
    while i > 0 and lines[i - 1].lstrip().startswith("@ ptr table"):
        i -= 1
    j = i
    while a < end:
        if j in blocks:
            k, n = blocks[j]
            j, a = k, a + n
            continue
        n = line_size(lines[j])
        if n is None:
            return None
        j, a = j + 1, a + n
    return (i, j) if a == end else None


def marker(start):
    return f"@ b10-05 0x{start:08X}"


def put(seg, start, end, new, sha=None):
    """Replace [start, end) with `new`. Without `sha`, the old text must be exactly one incrom line."""
    lines = load(seg)
    if any(line.strip().startswith(marker(start)) for line in lines):
        STATS["already"] += 1
        return
    if sha is None:
        old = f"    incrom 0x{start - B:X}, 0x{end - start:X}"
        assert lines.count(old) == 1, f"{seg}: expected `{old.strip()}`"
        i = lines.index(old)
        j = i + 1
    else:
        sl = find_slice(seg, start, end)
        assert sl, f"{seg}: no clean cover of 0x{start:08X}..0x{end:08X}"
        i, j = sl
        got = hashlib.sha1("\n".join(lines[i:j]).encode()).hexdigest()[:12]
        assert got == sha, f"{seg}: old text of 0x{start:08X} is {got}, expected {sha}"
    assert not any(x.strip().startswith(".global") or x.rstrip().endswith(":") and not x.lstrip().startswith("@")
                   for x in lines[i:j]), f"label inside 0x{start:08X}"
    incbytes = sum(int(m[2], 16) for m in map(INC.match, lines[i:j]) if m)
    lines[i:j] = [f"    {marker(start)}"] + new
    DIRTY.add(seg)
    STATS["done"] += 1
    STATS["bytes"] += incbytes


def same(seg, start, end):
    load(seg)
    d = DELTA[seg]
    assert rb(start, end - start) == bm[start - B + d:end - B + d], f"RS != BM at 0x{start:08X}"


# ------------------------------------------------------------------ formatting
def word(seg, a):
    load(seg)
    r = u32(a)
    b = struct.unpack_from("<I", bm, a - B + DELTA[seg])[0]
    if B <= r < B + 0x800000:
        sym = f"dat_{r:08X}"
        if merge_bm.bm_value(sym) == b:
            return sym
    assert r == b, f"RS/BM differ at 0x{a:08X}: {r:08X} {b:08X}"
    return f"0x{r:08X}"


def words(seg, start, end, note):
    load(seg)
    new = [f"    @ {note}"]
    for a in range(start, end, 4):
        r = u32(a)
        b = struct.unpack_from("<I", bm, a - B + DELTA[seg])[0]
        if B <= r < B + 0x800000 and merge_bm.bm_value(f"dat_{r:08X}") != b and r != b:
            new.append(f"    ptr_v 0x{r:08X}, 0x{b:08X}")
        else:
            new.append(f"    .4byte {word(seg, a)}")
    return new


def rows(seg, start, bounds, note, unit=1):
    """One .byte/.hword line per row; `bounds` are the row starts after `start`, ending with the end.
    A row that differs between the versions gets a `.if VERSION_BM` block."""
    load(seg)

    def line(rom, off, n):
        if unit == 1:
            return "    .byte " + ", ".join(f"0x{v:02X}" for v in rom[off:off + n])
        return "    .hword " + ", ".join(f"0x{v:04X}" for v in struct.unpack_from(f"<{n // 2}H", rom, off))

    new = [f"    @ {note}"]
    a = start
    for e in bounds:
        if e == a:
            continue
        r, b = line(rs, a - B, e - a), line(bm, a - B + DELTA[seg], e - a)
        if r == b:
            new.append(r)
        else:
            print(f"versioned row 0x{a:08X}")
            new += ["    .if VERSION_BM", b, "    .else", r, "    .endif"]
        a = e
    return new


def emit_rows(seg, start, bounds, note, unit=1):
    put(seg, start, bounds[-1], rows(seg, start, bounds, note, unit))


# ------------------------------------------------------------------ 1/2: list ends
FF_LISTS = """
code_03:4E3A0
code_04:54F8C 55758 5580C 55904 55A08 56560 56884 56AF8 57584 579A4 57E2C 57E94 57F74 57FB4 57FF4 58090
code_04:58584 58830 58904 589A8 58B78 58C00 58CC8 58F80 59054 59F2C 5A540 5A704 5A8B8 5AA38 5AB30 5ABC8 5ADEC
code_04b:5E5E0 5E9C4 5EB64 5F39C 5F6F0 5F868 5F928 5FB74 5FC10 5FD0C 5FE20
"""


def span_list():
    """(seg, start, size) of every span of the task that is a 4-byte 0x000000FF word."""
    out = []
    for seg in ["code_03", "code_04", "code_04b", "code_04c", "code_04d", "code_05", "code_06"]:
        lines = load(seg)
        for i, line in enumerate(lines):
            m = INC.match(line)
            if not m or int(m[2], 16) != 4:
                continue
            a = B + int(m[1], 16)
            if a % 4 or u32(a) != 0xFF:
                continue
            prev = lines[i - 1].strip()
            if prev.startswith((".4byte dat_", ".word dat_")):
                out.append((seg, a))
    return out


def npc_list_ends():
    n = 0
    for seg, a in span_list():
        same(seg, a, a + 4)
        note = "unused 4th entry of the row" if a == 0x0804E3A0 else "end of the NPC list (sub_08026748)"
        put(seg, a, a + 4, [f"    .4byte 0x000000FF   @ {note}"])
        n += 1
    return n


def tanim_list_ends():
    end = "    .4byte 0xFFFFFFFF   @ end of the tile-anim list (sub_08002500)"
    for a in (0x0808C0BC, 0x0808CC90, 0x0808CCAC, 0x0808CFB0, 0x0808CFCC, 0x08093BC4):
        same("code_05", a, a + 4)
        put("code_05", a, a + 4, [end])
    for a, e in ((0x0808A558, 0x0808A56C), (0x0808BCD4, 0x0808BCE0)):
        put("code_05", a, e, words("code_05", a, e, "tile-anim lists, each ends 0xFFFFFFFF (sub_08002500)"))
    # BN4_BATTLE_BG_ANIMS lists 0x08085AC0..0x08085BAC (the old anim_frame lines were one word off)
    a, e = 0x08085AC0, 0x08085BAC
    new = words("code_05", a, e, "BN4_BATTLE_BG_ANIMS lists, each ends 0xFFFFFFFF (sub_08002500)")
    put("code_05", a, e, new, sha="d4a5d85f72e5")


# ------------------------------------------------------------------ 3: rows behind the tables
def ptr_bounds(tables, lo, hi):
    out = {hi}
    for t, n in tables:
        for k in range(n):
            p = u32(t + 4 * k)
            if lo < p < hi:
                out.add(p)
    return sorted(out)


def table_rows():
    # sub_08001CB4 (SetMapBgPreset): tables 0x08029230 / 0x08029248, one bg preset number per map
    bounds = ptr_bounds([(0x08029230, 6), (0x08029248, 21)], 0x0802929C, 0x08029314)
    emit_rows("code_02", 0x0802929C, bounds, "bg preset per map, one row per group (sub_08001CB4)")
    # literals at 0x08025E34/E38: tables 0x0802914C / 0x08029164, one byte per map (stored to [r5, #2])
    bounds = ptr_bounds([(0x0802914C, 6), (0x08029164, 21)], 0x080291B8, 0x08029230)
    put("code_02", 0x080291B8, 0x08029230,
        rows("code_02", 0x080291B8, bounds, "one byte per map, one row per group (tables 0x0802914C/0x08029164)"),
        sha="53139041298b")

    r = lambda a, b, n: list(range(a + n, b + 1, n))
    emit_rows("code_03", 0x0803AD70, r(0x0803AD70, 0x0803AD94, 4), "4-byte rows of the lists in dat_0803ACC8")
    emit_rows("code_03", 0x0803ADBC, ptr_bounds([(0x0803AD98, 9)], 0x0803ADBC, 0x0803ADE0),
              "rows of dat_0803AD98, indexed by [r5+0x14]")
    emit_rows("code_03", 0x0803AE08, [0x0803AE0E], "first row of dat_0803ADE4, indexed by [r5+0x14]")
    emit_rows("code_03", 0x0804CFB4, r(0x0804CFB4, 0x0804CFCD, 5) + [0x0804CFD0],
              "rows of dat_0804CFA0 (5 bytes each, then padding)")
    emit_rows("code_03", 0x0804CFE4, r(0x0804CFE4, 0x0804CFEE, 2) + [0x0804CFF0],
              "pairs of dat_0804CFD0, then padding")
    emit_rows("code_06", 0x080A3D18, r(0x080A3D18, 0x080A3D30, 6), "rows of dat_080A3D08 (sub_080A3CF4)")
    emit_rows("code_07", 0x080B543C, r(0x080B543C, 0x080B544E, 6), "u16 rows of dat_080B542C", unit=2)
    for seg, lo, hi, tab, note in (
            ("code_07", 0x080BC3E8, 0x080BC3F8, (0x080BC3D8, 4), "{count, ids...} rows of dat_080BC3D8 (sub_080BC3B4)"),
            ("code_07", 0x080BD058, 0x080BD072, (0x080BD040, 6), "0xFF-terminated rows of dat_080BD040"),
            ("code_07", 0x080BE598, 0x080BE5AC, (0x080BE588, 4), "0x7F-terminated rows of dat_080BE588"),
            ("code_07", 0x080C4A88, 0x080C4AB4, (0x080C4A78, 4), "rows of dat_080C4A78, indexed by [r5+0x20]-1"),
            ("code_07", 0x080C9E50, 0x080C9E68, (0x080C9E40, 4), "{b0, b1} pairs of dat_080C9E40 (sub_080C9E08)")):
        emit_rows(seg, lo, ptr_bounds([tab], lo, hi), note)
    emit_rows("code_08", 0x080EF868, [0x080EF86A, 0x080EF86D, 0x080EF871, 0x080EF878], "{count, ids...} rows")

    emit_rows("code_03", 0x08041790, [0x0804179C], "byte values (ldrb r2, [r1, r0], literal at 0x0804178C)")
    emit_rows("code_03", 0x08048C0C, [0x08048C20], "20 amounts, one per step (ldrb r1, [r1, r7])")
    emit_rows("code_03", 0x08045094, [0x080450A0], "12 values, index min(x, 11)")
    emit_rows("code_03", 0x080450A0, [0x080450AC], "12 values, index min(x, 11)")
    emit_rows("code_03", 0x0804E6F4, [0x0804E708], "byte table starting at dat_0804E6F2, 0xFF near the end")
    emit_rows("code_07", 0x080B195C, r(0x080B195C, 0x080B198C, 8), "8-byte sprite records (dat_080B195C)")

    for a, e in ((0x08054530, 0x08054540), (0x08059464, 0x0805946C), (0x08067D20, 0x08067D28)):
        seg = {0x08054530: "code_04", 0x08059464: "code_04", 0x08067D20: "code_04d"}[a]
        same(seg, a, e)
        put(seg, a, e, ["    id_row8 " + ", ".join(f"0x{v:02X}" for v in rb(k, 8)) for k in range(a, e, 8)])
    emit_rows("code_04b", 0x0805D864, [0x0805D86C, 0x0805D870], "last id rows of the set")

    # BN4_NAVI_PALETTE (sub_0800B950): versions dat_0800B9AC, numbers dat_0800B9B1 (old lines were .word)
    a, e = 0x0800B9AC, 0x0800B9C0
    put("code_00", a, e, rows("code_00", a, [0x0800B9B1, e], "palette versions (5), then palette numbers per navi"),
        sha="8abffd2256a4")


def mixed_rows():
    """A pointer word followed by the small array it points to."""
    for seg, a, e, unit in (("code_03", 0x0803F974, 0x0803F980, 1), ("code_06", 0x0809F498, 0x0809F4A4, 2),
                            ("code_06", 0x0809F570, 0x0809F57C, 2), ("code_06", 0x0809F580, 0x0809F588, 2),
                            ("code_07", 0x080B1D9C, 0x080B1DA4, 1)):
        assert u32(a) == a + 4
        new = [f"    .4byte {word(seg, a)}"] + rows(seg, a + 4, [e], "the array the word above points to", unit)[1:]
        put(seg, a, e, new)


# ------------------------------------------------------------------ 4: NPC scripts
npc.NPC_SPEC[0x3F] = (17, [1, 5, 9, 13], [1, 5, 9, 13], True)


def npc_instr(seg, a):
    d = DELTA[seg]
    if rs[a - B] != 0x3F:
        r = npc.format_instr(rs, bm, a, d)
        assert r, f"npc decode failed at 0x{a:08X}"
        return r
    assert bm[a - B + d] == 0x3F
    return 17, "    npc_switch_facing " + ", ".join(word(seg, a + 1 + 4 * k) for k in range(4))


def npc_region(seg, start, end):
    """Linear decode of [start, end); returns lines split into scripts. Ends exactly at `end`."""
    load(seg)
    a, new, ins = start, [], []
    if u32(a) == 0xFF:
        same(seg, a, a + 4)
        new.append("    .4byte 0x000000FF   @ end of the NPC list (sub_08026748)")
        a += 4
    targets = set()
    while a < end:
        n, text = npc_instr(seg, a)
        ins.append((a, n, text))
        targets.update(int(x, 16) for x in re.findall(r"dat_(08[0-9A-F]{6})", text))
        a += n
    assert a == end, f"npc region 0x{start:08X} overruns to 0x{a:08X}"
    starts = {x[0] for x in ins}
    assert not [t for t in targets if start <= t < end and t not in starts], f"target inside an op, 0x{start:08X}"
    cur = []

    def flush(e):
        if cur:
            new.append(f"    @ npc script 0x{cur[0][0]:08X}..0x{e:08X}")
            new.extend(x[2] for x in cur)
            cur.clear()

    for k, (a, n, text) in enumerate(ins):
        if a in targets:
            flush(a)
        cur.append((a, n, text))
        if rs[a - B] in (0x02, 0x34):
            flush(a + n)
    flush(end)
    return new


def npc_scripts():
    for a, e in ((0x0806DD2C, 0x0806DD8C), (0x0806DFE0, 0x0806E0D0)):
        put("code_04d", a, e, npc_region("code_04d", a, e))
    # the last npc_call operand was read as the first entry of the next pointer table
    for a, e, tab_end, sha in ((0x080769B4, 0x080769D0, 0x080769E8, "e664e6277157"),
                               (0x0807EA14, 0x0807EA30, 0x0807EA64, "f1e8272f7171")):
        n = (tab_end - e) // 4
        new = npc_region("code_05", a, e) + [f"    @ ptr table 0x{e:08X}..0x{tab_end:08X} ({n} entries)"]
        new += [f"    .4byte {word('code_05', p)}" for p in range(e, tab_end, 4)]
        put("code_05", a, tab_end, new, sha=sha)
    # a bogus cutscene block sat in the middle of this script
    put("code_05", 0x08080A74, 0x08080A9B, npc_region("code_05", 0x08080A74, 0x08080A9B), sha="3a2886ea2cf0")
    # op 0x3F branches behind the tables 0x0809E5D0 / 0x0809E994, under bogus anim_frame lines
    for a, e, sha in ((0x0809E5E0, 0x0809E7E3, "16fa96f53a02"), (0x0809E9A4, 0x0809EB63, "09a9b12fd0f1")):
        put("code_06", a, e, npc_region("code_06", a, e), sha=sha)


# ------------------------------------------------------------------ 5: tile anims, roam lists, words
def tile_anims():
    for seg, addrs in (("code_04d", (0x0806937C, 0x0806A314, 0x0806A364, 0x0806A39C, 0x0806ED90, 0x0806EFC0,
                                     0x0806F1E4, 0x0806F584, 0x0806F79C, 0x08070F30)),
                       ("code_05", (0x08076FCC, 0x08079634, 0x0807C8EC, 0x0807F4DC))):
        for a in addrs:
            assert u32(a + 4) >> 24 == 6
            put(seg, a, a + 8, [f"    anim_hdr {word(seg, a)}, {word(seg, a + 4)}   @ tile-anim header"])
    for a in (0x0805D21C, 0x0805D42C):
        assert u32(a + 4) == 2
        put("code_04b", a, a + 12, [f"    anim_end 0x{u32(a):X}, 2   @ jump to the next word",
                                    f"    .4byte {word('code_04b', a + 8)}"])
    for a in (0x080694F8, 0x08069508):
        same("code_04d", a, a + 8)
        put("code_04d", a, a + 8, [f"    scr_setup_tail 0x{u32(a):08X}, 0x{u32(a + 4):04X}"])
    same("code_04d", 0x08069538, 0x08069540)
    put("code_04d", 0x08069538, 0x08069540, [f"    dma_desc_tail 0x{u32(0x08069538):08X}, 0x{u32(0x0806953C):X}"])
    same("code_01", 0x0801DE84, 0x0801DE90)
    put("code_01", 0x0801DE84, 0x0801DE90,
        [f"    dma_desc 0x{u32(0x0801DE84):08X}, 0x{u32(0x0801DE88):08X}, {word('code_01', 0x0801DE8C)}"])
    for a in (0x0802EE90, 0x0802EE9C):
        same("code_02", a, a + 8)
        assert u32(a + 4) == 0xFFFFFFFF
        k, i, p = struct.unpack_from("<BBH", rs, a - B)
        put("code_02", a, a + 8, [f"    menu_sprite4 {k}, {i}, 0x{p:04X}", "    menu_sprite4_end"])
    same("code_01", 0x08018720, 0x0801873C)
    assert not any(rb(0x08018720, 28))
    put("code_01", 0x08018720, 0x0801873C, ["    null_ptrs 7   @ battle modes 68..74: no fixed folder"])
    assert u32(0x08029E50) == 0
    same("code_02", 0x08029E50, 0x08029E54)
    put("code_02", 0x08029E50, 0x08029E54, ["    null_ptrs 1"])


def roam_lists():
    """BN4_ROAM_SETS: 4 lists (not 5) of {script, weight} pairs, each ended by {0, 0}."""
    seg, a, e = "code_06", 0x080A3D68, 0x080A3DD8
    new = ["    @ ptr table 0x080A3D68..0x080A3D78 (4 entries)"]
    new += [f"    .4byte {word(seg, p)}" for p in range(a, a + 16, 4)]
    heads = {u32(a + 4 * k) for k in range(4)}
    p = a + 16
    while p < e:
        if p in heads:
            new.append(f"    @ roam set 0x{p:08X}: {{script, weight}}, ends {{0, 0}} (sub_080A3FA8)")
        new.append(f"    .4byte {word(seg, p)}, {word(seg, p + 4)}")
        p += 8
    put(seg, a, e, new, sha="4ebfa3059305")


WORDS = {
    "crt0": [(0x08000224, 8)],
    "code_02": [(0x0802597C, 8), (0x08029A5C, 8), (0x0802DC38, 8), (0x0802F1C4, 8), (0x0802F5B8, 8),
                (0x0802FF8C, 8), (0x0803099C, 8), (0x080323E4, 8), (0x08032A30, 16)],
    "code_03": [(0x0803588C, 8), (0x08036C30, 8), (0x080378CC, 8), (0x08037980, 8), (0x0803B2F8, 12),
                (0x0803C75C, 8), (0x0803C778, 12), (0x0803C9BC, 8), (0x0803CF90, 8), (0x0803E8C0, 8),
                (0x0803EFE0, 12), (0x0803FD60, 12), (0x08040898, 8), (0x08043548, 8), (0x08043B18, 12),
                (0x080477D4, 8), (0x08048C94, 8), (0x0804900C, 16), (0x08049030, 16), (0x08049054, 16),
                (0x08049078, 16), (0x0804909C, 16), (0x080490C0, 16), (0x0804C018, 8), (0x0804C034, 12)],
    "code_04": [(0x0805019C, 28), (0x080503C8, 28)],
    "code_06": [(0x080A3C84, 8), (0x080A5898, 8)],
    "code_09": [(0x080F5AE0, 8), (0x08105348, 12), (0x08106F50, 12), (0x081099AC, 8)],
}


def word_spans():
    for seg, spans in WORDS.items():
        for a, n in spans:
            put(seg, a, a + n, words(seg, a, a + n, "pointer / literal words"))


def main() -> None:
    npc_list_ends()
    tanim_list_ends()
    table_rows()
    mixed_rows()
    npc_scripts()
    tile_anims()
    roam_lists()
    word_spans()
    for seg in sorted(DIRTY):
        (DECOMP / f"asm/{seg}.s").write_text("\n".join(FILES[seg]), encoding="utf-8", newline="\n")
    print(f"b10-05: {STATS['done']} replacements ({STATS['bytes']} incrom B), {STATS['already']} already done")


if __name__ == "__main__":
    main()
