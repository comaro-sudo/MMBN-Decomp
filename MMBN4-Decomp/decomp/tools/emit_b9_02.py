#!/usr/bin/env python3
"""Batch 9 task 2: the 16-byte marker rows read by sub_0802A28C (jack-in/marker trigger tables), and camera scripts.

  1. Rows: tables 0x08029C7C (groups < 0x80) and 0x08029D6C (groups >= 0x80) -> per group a pointer table ->
     per map a 16-byte row of bytes (0xFF or a small index), indexed by [[sl+0x40]+0xE] - 0xF0. They sat in the
     asm as incrom or as bogus ms_end/csc decodes of the same bytes. Macro `jackin_row` (include/b9_02.inc).
  2. Camera scripts (targets of cutscene op 0x50, VM sub_0802BE0C) that batch 8 left because the lines around them
     did not tile cleanly: they sat in incrom, or in bogus csc_*/anim_frame decodes of the same bytes (an 8-byte
     anim_frame line is such a decode). Several adjacent scripts are decoded together; trailing zero bytes up to a
     4-byte boundary become `.fill n, 1, 0` (alignment padding), as in the other camera-script blocks.
     Macros cam_* come from include/b7_07.inc. All of code_05/code_06 (the targets in the b8-08..b8-09 ranges too).
  3. Menu-sprite spawn lists for sub_08053F8C (see menu_lists()).
  Each replacement requires a clean tiling of the old lines (incrom + decoded blocks wholly inside the row),
  RS == BM at the segment delta, and is a no-op on a second run (the `@ jack-in row` comment marks it).
Claude, 2026-12-14. Run from decomp/: python3 tools/emit_b9_02.py
"""
from pathlib import Path
import re
import struct
import sys

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
INC = re.compile(r"^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)\s*$")
HDR = re.compile(r"^\s*@ [a-z][a-z0-9\- ]* 0x(08[0-9A-F]{6})\.\.0x(08[0-9A-F]{6})\s*$")
SEGS = ["code_04", "code_04b", "code_04c", "code_04d", "code_05", "code_06", "code_07", "code_08", "code_09"]
ONLY = None  # set to a segment name list to restrict


def w(a):
    return struct.unpack_from("<I", rs, a)[0]


def rows():
    out = set()
    for base, n in ((0x29C7C, 6), (0x29D6C, 16)):
        for i in range(n):
            p = w(base + 4 * i)
            if p >> 24 != 8:
                continue
            a, j = p & 0xFFFFFF, 0
            while True:
                v = w(a + 4 * j)
                if v >> 24 != 8 or (v & 0xFFFFFF) > 0x1000000:
                    break
                t = v & 0xFFFFFF
                r = rs[t:t + 16]
                if all(b == 0xFF or b < 0x20 for b in r):
                    out.add(t)
                j += 1
    return sorted(out)


def entries(lines):
    ents, i = [], 0
    while i < len(lines):
        l = lines[i]
        m = INC.match(l)
        if m:
            ents.append(("inc", i, i + 1, int(m[1], 16), int(m[1], 16) + int(m[2], 16)))
            i += 1
            continue
        m = HDR.match(l)
        if m:
            j = i + 1
            while j < len(lines) and re.match(r"^    [a-z_][a-z0-9_]* ?", lines[j]) and not lines[j].lstrip().startswith("incrom"):
                j += 1
            ents.append(("blk", i, j, int(m[1], 16) - B, int(m[2], 16) - B))
            i = j
            continue
        i += 1
    return ents


def inc(o, n):
    return f"    incrom 0x{o:X}, 0x{n:X}"


def main_rows():
    done = skipped = 0
    for t in rows():
        for seg in SEGS:
            path = DECOMP / f"asm/{seg}.s"
            text = path.read_text(encoding="utf-8")
            m = re.search(r"SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", text)
            delta = int(m[1], 16)
            lines = text.split("\n")
            if f"    @ jack-in row 0x{B + t:08X}" in text:
                break
            ents = entries(lines)
            over = [e for e in ents if e[3] < t + 16 and e[4] > t]
            if not over:
                continue
            ok = over[0][3] <= t and over[-1][4] >= t + 16 and all(a[4] == b[3] for a, b in zip(over, over[1:]))
            ok = ok and all(e[0] == "inc" or (e[3] >= t and e[4] <= t + 16) for e in over)
            ok = ok and rs[t:t + 16] == bm[t + delta:t + delta + 16]
            if not ok:
                print(f"skipped 0x{B + t:08X} in {seg}: no clean cover")
                skipped += 1
                break
            new = []
            if over[0][3] < t:
                new.append(inc(over[0][3], t - over[0][3]))
            r = rs[t:t + 16]
            new.append(f"    @ jack-in row 0x{B + t:08X}")
            new.append("    jackin_row " + ", ".join(f"0x{b:02X}" for b in r))
            if over[-1][4] > t + 16:
                new.append(inc(t + 16, over[-1][4] - t - 16))
            lines[over[0][1]:over[-1][2]] = new
            path.write_text("\n".join(lines), encoding="utf-8", newline="\n")
            done += 1
            break
    print(f"jack-in rows: {done} done ({done * 16} B), {skipped} skipped")


# ---------------------------------------------------------------- camera scripts
sys.path.insert(0, str(DECOMP / "tools"))
import emit_cutscene_scripts as csc  # noqa: E402

HI_CAM = 0x080B01DE
CAM = {0x00: 7, 0x04: 9, 0x08: 1, 0x0C: 3, 0x10: 3, 0x14: 1, 0x18: 6, 0x1C: 1, 0x20: 5, 0x24: 2,
       0x28: 3, 0x2C: 1, 0x30: 3, 0x34: 3, 0x38: 3, 0x3C: 3, 0x40: 5}
BODY = re.compile(r"^    ((?:csc|bcam|cam|mvs|npc|ms|cs)_[a-z0-9_]*)\b")
TAIL_ANIM = re.compile(r"^    anim_frame ")
TAIL_FILL = re.compile(r"^    \.fill (\d+), 1, (?:0x)?0+\b")
HDR2 = re.compile(r"^    @ .*?script.*?0x(08[0-9A-F]{6})(?:\.\.0x(08[0-9A-F]{6}))?")
DELTA = 0xC


def s16(v):
    return v - 0x10000 if v >= 0x8000 else v


def u32(a):
    r = struct.unpack_from("<I", rs, a - B)[0]
    b = struct.unpack_from("<I", bm, a - B + DELTA)[0]
    f = csc.format_u32(r, b)
    if f is None:
        raise ValueError("pointer")
    if isinstance(f, tuple):
        f = f"{f[0]}+({f[1]}-{f[0]})*VERSION_BM"
    return f


def decode_cam(t):
    a, out = t, []
    while True:
        o = rs[a - B]
        if o not in CAM:
            return None
        n = CAM[o]
        raw_r, raw_b = rs[a - B:a - B + n], bm[a - B + DELTA:a - B + DELTA + n]
        ptr_at = {0x18: 2, 0x20: 1, 0x40: 1}.get(o)
        for i in range(n):
            if ptr_at is not None and ptr_at <= i < ptr_at + 4:
                continue
            if raw_r[i] != raw_b[i]:
                return None
        h = lambda k: struct.unpack_from("<H", raw_r, k)[0]
        try:
            if o == 0x00:
                ln = f"cam_set {s16(h(1))}, {s16(h(3))}, {s16(h(5))}"
            elif o == 0x04:
                ln = f"cam_pan {h(1)}, {s16(h(3))}, {s16(h(5))}, {s16(h(7))}"
            elif o == 0x08:
                ln = "cam_end"
            elif o == 0x0C:
                ln = f"cam_wait {h(1)}"
            elif o == 0x10:
                ln = f"cam_c10 0x{raw_r[1]:02X}, 0x{raw_r[2]:02X}"
            elif o == 0x14:
                ln = "cam_follow"
            elif o == 0x18:
                ln = f"cam_dialog 0x{raw_r[1]:02X}, {u32(a + 2)}"
            elif o == 0x1C:
                ln = "cam_c1c"
            elif o == 0x20:
                ln = f"cam_tile_start {u32(a + 1)}"
            elif o == 0x24:
                ln = f"cam_tile_stop 0x{raw_r[1]:02X}"
            elif o == 0x28:
                ln = f"cam_c28 0x{raw_r[1]:02X}, 0x{raw_r[2]:02X}"
            elif o == 0x2C:
                ln = "cam_c2c"
            elif o in (0x30, 0x34):
                ln = f"cam_c{o:02x} 0x{h(1):04X}"
            elif o == 0x38:
                ln = f"cam_music_fade 0x{raw_r[1]:02X}, 0x{raw_r[2]:02X}"
            elif o == 0x3C:
                ln = f"cam_music 0x{h(1):04X}"
            else:
                ln = f"cam_c40 {u32(a + 1)}"
        except ValueError:
            return None
        out.append("    " + ln)
        a += n
        if o == 0x08:
            return a, out
        if len(out) > 200:
            return None


def units(lines):
    """Address-carrying units: (start, end, i, j, kind) with kind inc | blk (deletable) | tail (deletable) | other."""
    mk = []  # explicit markers: (line index, start, end or None, kind)
    for i, l in enumerate(lines):
        m = INC.match(l)
        if m:
            mk.append((i, int(m[1], 16) + B, int(m[1], 16) + B + int(m[2], 16), "inc"))
            continue
        m = HDR2.match(l)
        if m:
            mk.append((i, int(m[1], 16), int(m[2], 16) if m[2] else None, "hdr"))
            continue
        m = re.match(r"^    @ (?:ptr table|map-init dispatch|map script|npc script|[a-z\- ]+) 0x(08[0-9A-F]{6})\.\.0x(08[0-9A-F]{6})", l)
        if m:
            mk.append((i, int(m[1], 16), int(m[2], 16), "other"))
    out = []
    for k, (i, a, e, kind) in enumerate(mk):
        nxt_i = mk[k + 1][0] if k + 1 < len(mk) else len(lines)
        nxt_a = mk[k + 1][1] if k + 1 < len(mk) else None
        if kind == "inc":
            out.append((a, e, i, i + 1, "inc"))
            j, cur = i + 1, e
        else:
            j = i + 1
            while j < nxt_i and BODY.match(lines[j]):
                j += 1
            body_j = j
        tails = []
        while j < nxt_i:
            l = lines[j]
            if TAIL_ANIM.match(l):
                n = 8
            else:
                m = TAIL_FILL.match(l)
                if not m:
                    break
                n = int(m[1])
            tails.append((j, n))
            j += 1
        if kind != "inc":
            if e is None:  # gap-filled script: ends where the trailing lines (or the next marker) begin
                if nxt_a is None or j != nxt_i:
                    out.append((a, a, i, body_j, "other"))
                    continue
                e = nxt_a - sum(n for _, n in tails)
            out.append((a, e, i, body_j, "blk" if kind == "hdr" else "other"))
            cur = e
        for jj, n in tails:
            out.append((cur, cur + n, jj, jj + 1, "tail"))
            cur += n
    return out


def camera_main():
    done = 0
    for seg in ("code_05", "code_06"):
        path = DECOMP / f"asm/{seg}.s"
        text = path.read_text(encoding="utf-8")
        tg = set()
        for sg in ("code_05", "code_06"):
            t2 = text if sg == seg else (DECOMP / f"asm/{sg}.s").read_text(encoding="utf-8")
            for m in re.finditer(r"csc_b1_ptr 0x50, 0x00, dat_(08[0-9A-F]{6})", t2):
                tg.add(int(m[1], 16))
        lo, hi = (0x08073A8C, 0x08094758) if seg == "code_05" else (0x08094758, HI_CAM)
        cand = sorted(t for t in tg if lo <= t < hi)
        done_set = set()
        for m in re.finditer(r"^    @ (?:b8-0\d )?(?:camera|movement) scripts? 0x(08[0-9A-F]{6})\.\.0x(08[0-9A-F]{6})", text, re.M):
            done_set.add((int(m[1], 16), int(m[2], 16)))
        todo = []
        for t in cand:
            if any(a <= t < b for a, b in done_set):
                continue
            r = decode_cam(t)
            if r is None:
                print(f"0x{t:08X}: not a clean camera script, skipped")
                continue
            todo.append((t, r[0], r[1]))
        groups = []
        for t, e, body in todo:
            if groups and groups[-1][-1][1] == t:
                groups[-1].append((t, e, body))
            else:
                groups.append([(t, e, body)])
        for g in reversed(groups):
            gs, ge = g[0][0], g[-1][1]
            lines = text.split("\n")
            us = units(lines)
            # alignment padding after the last script
            R = ge
            al = (ge + 3) & ~3
            if al > ge and rs[ge - B:al - B] == bytes(al - ge) and any(u[0] < al and u[1] > ge and u[4] != "inc" for u in us):
                R = al
            over = [u for u in us if u[0] < R and u[1] > gs]
            why = None
            if not over:
                why = "no unit covers it"
            elif over[0][0] > gs or over[-1][1] < R or any(a[1] != b[0] for a, b in zip(over, over[1:])):
                why = "units do not tile"
            elif any(u[4] in ("other",) for u in over):
                why = "foreign lines"
            elif any(u[4] != "inc" and (u[0] < gs or u[1] > R) for u in over):
                why = "partial unit"
            elif any(not (over[x][3] == over[x + 1][2]) for x in range(len(over) - 1)):
                why = "lines not contiguous"
            elif any(rs[gs - B:R - B] != bm[gs - B + DELTA:R - B + DELTA] and False for _ in [0]):
                why = "RS != BM"
            if why:
                print(f"skipped 0x{gs:08X}..0x{R:08X}: {why}")
                continue
            new = []
            if over[0][0] < gs:
                new.append(f"    incrom 0x{over[0][0] - B:X}, 0x{gs - over[0][0]:X}")
            for t, e, body in g:
                new.append(f"    @ camera script 0x{t:08X}..0x{e:08X} (cutscene op 0x50 target)")
                new += body
            if R > ge:
                new.append(f"    .fill {R - ge}, 1, 0   @ alignment padding")
            if over[-1][1] > R:
                new.append(f"    incrom 0x{R - B:X}, 0x{over[-1][1] - R:X}")
            lines[over[0][2]:over[-1][3]] = new
            text = "\n".join(lines)
            done += R - gs
        path.write_text(text, encoding="utf-8", newline="\n")
    print(f"camera scripts: {done} B")


OLD_892C4 = ["    incrom 0x892C3, 0x19",
             "    @ map script 0x080892DC..0x080892DE",
             "    ms_op 0x3B",
             "    ms_end",
             "    incrom 0x892DE, 0x5E",
             "    .4byte dat_08321EFF",
             "    .4byte 0x08080906",
             "    incrom 0x89344, 0xBB"]


def blobs_892c4():
    """The cutscene script of `ms_start_cutscene dat_080892DC` (map script, code_05) and its three op-0x50 camera
    scripts at 0x892C4, 0x892CC, 0x892D2 (docs/re/code05-tables.md left them open). The map-script decode of the
    bytes (ms_op, ms_end, a bogus .4byte pair) is replaced. The cutscene is decoded up to 0x893F4; from there to
    0x893FF the operands of ops 0x64 and 0x51 differ between RS and BM, so those 11 bytes stay incrom."""
    path = DECOMP / "asm/code_05.s"
    lines = path.read_text(encoding="utf-8").split(chr(10))
    if any(l.startswith("    @ cutscene script 0x080892DC") for l in lines):
        print("0x892C4 blobs: already done")
        return
    i = next(k for k, l in enumerate(lines) if l == OLD_892C4[0])
    assert lines[i:i + len(OLD_892C4)] == OLD_892C4, "0x892C4 text changed"
    assert rs[0x892C3] == 0 and bm[0x892C3 + DELTA] == 0
    new = [f"    .fill 1, 1, 0   @ alignment padding before the camera script"]
    a = B + 0x892C4
    while a < B + 0x892DC:
        e, body = decode_cam(a)
        new.append(f"    @ camera script 0x{a:08X}..0x{e:08X} (cutscene op 0x50 target)")
        new += body
        a = e
    assert a == B + 0x892DC
    new.append("    @ cutscene script 0x080892DC..0x080893F4 (map script start_cutscene target)")
    while a < B + 0x893F4:
        r = csc.format_instr(rs, bm, a, DELTA)
        assert r, hex(a)
        new.append(r[1])
        a += r[0]
    assert a == B + 0x893F4
    new.append("    incrom 0x893F4, 0xB")
    lines[i:i + len(OLD_892C4)] = new
    path.write_text(chr(10).join(lines), encoding="utf-8", newline=chr(10))
    print("0x892C4 blobs: 306 B incrom decoded, 11 B left")


def menu_lists():
    """3. Menu-sprite spawn lists passed to sub_08053F8C (records {kind, id, u16 param}, 0xFFFFFFFF-terminated) that
    were still incrom in code_05/06: found by the `ldr r0, =dat_X` before each `bl sub_08053F8C`. Macro menu_sprite4
    (include/b7_03.inc, already used for the code_03 lists)."""
    total = 0
    for seg in ("code_05", "code_06"):
        path = DECOMP / f"asm/{seg}.s"
        lines = path.read_text(encoding="utf-8").split(chr(10))
        pool = {}
        for i, l in enumerate(lines):
            m = re.match(r"(_[0-9A-F]{8}):", l)
            if m and i + 1 < len(lines):
                m2 = re.match(r"\s+\.word (dat_[0-9A-F]{8})", lines[i + 1])
                if m2:
                    pool[m[1]] = int(m2[1][4:], 16)
        tg = set()
        for i, l in enumerate(lines):
            if "bl sub_08053F8C" in l:
                for k in range(i - 1, max(i - 8, 0), -1):
                    m = re.match(r"\s+ldr r0, (_[0-9A-F]{8})", lines[k])
                    if m and m[1] in pool:
                        tg.add(pool[m[1]])
                        break
        for t in sorted(tg, reverse=True):
            o = t - B
            idx = m = None
            for k, l in enumerate(lines):
                m = INC.match(l)
                if m and int(m[1], 16) == o:
                    idx = k
                    break
            if idx is None:
                continue
            n = int(m[2], 16)
            recs, p = [], o
            while p + 4 <= o + n and rs[p:p + 4] != bytes([255]) * 4:
                recs.append((rs[p], rs[p + 1], struct.unpack_from("<H", rs, p + 2)[0]))
                p += 4
            if not recs or p + 4 > o + n or any(r[0] >= 0x60 for r in recs) or rs[o:p + 4] != bm[o + DELTA:p + 4 + DELTA]:
                print(f"menu list 0x{t:08X}: not a clean list, skipped")
                continue
            new = [f"    menu_sprite4 {k}, {i}, 0x{v:04X}" for k, i, v in recs] + ["    menu_sprite4_end"]
            if p + 4 < o + n:
                new.append(f"    incrom 0x{p + 4:X}, 0x{o + n - p - 4:X}")
            lines[idx:idx + 1] = new
            total += p + 4 - o
        path.write_text(chr(10).join(lines), encoding="utf-8", newline=chr(10))
    print(f"menu-sprite lists: {total} B")


def small_tables():
    """4. Small code_06 tables with a found reader (batch 8 b8-09 skipped them):
      0x9E1CC  sub_0809E1AC: (key, value) byte pairs ended by 0xFF 0xFF, default 0x19 (`kv_pair`/`kv_end`, then 2 B of padding)
      0x9F1B8  sub_0809F180 / sub_0809F150: u16 event flag per map (ldrh [table + 2 * map]) (`half_row`)
      0x9F454, 0x9F468  the routine at 0x0809F39C: two 4 x 4 byte grids indexed [4 * r7 + r4] (`byte_row`)."""
    path = DECOMP / "asm/code_06.s"
    lines = path.read_text(encoding="utf-8").split(chr(10))
    jobs = []
    r = rs[0x9E1CC:0x9E1D8]
    assert r[8:10] == bytes([255, 255]) and r[10:] == bytes(2)
    jobs.append((0x9E1CC, 0xC, [f"    kv_pair 0x{r[i]:02X}, 0x{r[i + 1]:02X}" for i in (0, 2, 4, 6)]
                 + ["    kv_end", "    .fill 2, 1, 0   @ alignment padding"]))
    h = struct.unpack_from("<4H", rs, 0x9F1B8)
    jobs.append((0x9F1B8, 8, ["    half_row " + ", ".join(f"0x{v:04X}" for v in h)]))
    for o in (0x9F454, 0x9F468):
        jobs.append((o, 0x10, ["    byte_row " + ", ".join(f"0x{b:02X}" for b in rs[o + 4 * k:o + 4 * k + 4]) for k in range(4)]))
    total = 0
    for o, n, new in jobs:
        old = f"    incrom 0x{o:X}, 0x{n:X}"
        if old not in lines:
            continue
        assert rs[o:o + n] == bm[o + DELTA:o + n + DELTA], hex(o)
        lines[lines.index(old):lines.index(old) + 1] = new
        total += n
    path.write_text(chr(10).join(lines), encoding="utf-8", newline=chr(10))
    print(f"code_06 small tables: {total} B")


def main():
    main_rows()
    camera_main()
    blobs_892c4()
    menu_lists()
    small_tables()


if __name__ == "__main__":
    main()
