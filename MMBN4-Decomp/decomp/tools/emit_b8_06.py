#!/usr/bin/env python3
"""Batch-8 task 6: fragments of code_05 RS 0x08073A8C..0x080882A4 (BM +0xC).

  1. Screen-setup records: the 8-byte tail of 16-byte records (`scr_setup_tail`), 3D 59 00 03 + DISPCNT bits.
  2. The 8-byte tail of the map-backdrop descriptors (`dma_desc_tail`).
  3. Camera scripts: targets of cutscene op 0x50 (`csc_b1_ptr 0x50, 0x00, dat_X`), bytecode of the camera VM at
     sub_0802BE0C (ops 0x00 pos, 0x04 move, 0x08 end, 0x0C wait, 0x40 follow). They replace incrom lines and the
     bogus cutscene decodes over them. Macros: include/b8_06.inc.
Each replacement asserts the exact old text, so a second run is a no-op.
Claude, 2026-12-13. Run from decomp/: python3 tools/emit_b8_06.py
"""
from pathlib import Path
import re
import struct

DECOMP = Path(__file__).resolve().parents[1]
B, D = 0x08000000, 0xC
LO, HI = 0x73A8C, 0x882A4
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
path = DECOMP / "asm/code_05.s"
INC = re.compile(r"^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)\s*$")
SCR = re.compile(r"^\s*@ cutscene script 0x0([0-9A-F]{7})\.\.0x0([0-9A-F]{7})")
ANYSCR = re.compile(r"^\s*@ (?:cutscene|npc|map|map-init dispatch|ptr table)")
LEN = {0x00: 7, 0x04: 9, 0x08: 1, 0x0C: 3, 0x40: 5}


def same(a, n):
    assert rs[a:a + n] == bm[a + D:a + D + n], hex(a)


def inc(o, n):
    return f"    incrom 0x{o:X}, 0x{n:X}"


def parse_cam(o):
    p, ops = o, []
    while True:
        op = rs[p]
        if op not in LEN:
            return None
        ops.append((p, op))
        p += LEN[op]
        if op == 0x08:
            return ops, p


def targets(lines):
    t = set()
    for l in lines:
        m = re.match(r"\s*csc_b1_ptr 0x50, 0x00, dat_([0-9A-F]{8})", l)
        if m and LO <= int(m[1], 16) - B < HI:
            t.add(int(m[1], 16) - B)
    return sorted(t)


def cam_lines(start, end, marks):
    out, o = [], start
    for p, op in parse_cam_all(start, end):
        if p in marks:
            out += [f"    .global dat_{B + p:08X}", f"dat_{B + p:08X}:"]
        if op == 0x00:
            out.append("    cam_set " + ", ".join(str(x) for x in struct.unpack_from("<3h", rs, p + 1)))
        elif op == 0x04:
            f, dx, dy, dz = struct.unpack_from("<Hhhh", rs, p + 1)
            out.append(f"    cam_pan {f}, {dx}, {dy}, {dz}")
        elif op == 0x08:
            out.append("    cam_end")
        elif op == 0x0C:
            out.append(f"    cam_wait {struct.unpack_from('<H', rs, p + 1)[0]}")
        else:
            out.append(f"    cam_c40 0x{struct.unpack_from('<I', rs, p + 1)[0]:08X}")
    return out


def parse_cam_all(start, end):
    p, res = start, []
    while p < end:
        op = rs[p]
        res.append((p, op))
        p += LEN[op]
    assert p == end
    return res


def main():
    text = path.read_text(encoding="utf-8")
    lines = text.split("\n")
    n1 = n2 = 0
    # 1 + 2: tails
    for i, l in enumerate(lines):
        m = INC.match(l)
        if not m:
            continue
        o, n = int(m[1], 16), int(m[2], 16)
        if not (LO <= o < HI) or n != 8:
            continue
        prev = lines[i - 1].strip()
        b = rs[o:o + 8]
        if prev.startswith(".4byte sub_080") and b in (bytes.fromhex("3d59000300080000"), bytes.fromhex("3d59000300000000")):
            same(o, 8)
            lines[i] = f"    scr_setup_tail 0x0300593D, 0x{struct.unpack_from('<I', b, 4)[0]:04X}"
            n1 += 8
        elif prev.startswith("dma_desc ") and b == bytes.fromhex("502a000320000000"):
            same(o, 8)
            lines[i] = "    dma_desc_tail 0x03002A50, 0x20"
            n2 += 8
    # 3: camera scripts
    tg = targets(lines)
    blobs = []
    for t in tg:
        r = parse_cam(t)
        assert r, hex(t)
        blobs.append((t, r[1]))
    groups = []
    for t, e in blobs:
        if groups and t <= groups[-1][1]:
            assert t == groups[-1][1] or t in groups[-1][2], f"overlap at {t:X}"  # adjacent, or blob start at an op boundary
            groups[-1][1] = max(groups[-1][1], e)
            groups[-1][2].add(t)
        else:
            groups.append([t, e, {t}])
    ncam = 0
    skipped = []
    for gs, ge, marks in reversed(groups):
        # entries of the current text
        ents, i = [], 0
        while i < len(lines):
            l = lines[i]
            m = INC.match(l)
            if m:
                ents.append(("inc", i, i + 1, int(m[1], 16), int(m[1], 16) + int(m[2], 16)))
                i += 1
                continue
            m = SCR.match(l)
            if m:
                j = i + 1
                while j < len(lines) and lines[j].strip().startswith(("csc_", "npc_", "ms_")):
                    j += 1
                ents.append(("csc", i, j, int(m[1], 16) - B, int(m[2], 16) - B))
                i = j
                continue
            i += 1
        over = [e for e in ents if e[3] < ge and e[4] > gs]
        if not over or over[0][3] > gs or over[-1][4] < ge or any(a[4] != b_[3] for a, b_ in zip(over, over[1:])):
            skipped.append((gs, ge, "no clean cover"))
            continue
        ok = True
        for e in over:
            if e[0] == "csc" and (e[3] < gs or e[4] > ge):
                ok = False
        if not ok or any(e[0] == "inc" and False for e in over):
            skipped.append((gs, ge, "partial script block"))
            continue
        if any(rs[gs:ge] != bm[gs + D:ge + D] for _ in [0]):
            skipped.append((gs, ge, "RS != BM"))
            continue
        # references into the interior other than blob starts
        refs = set(int(x, 16) - B for x in re.findall(r"dat_([0-9A-F]{8})", text))
        inner = [r for r in refs if gs < r < ge and r not in marks]
        if inner:
            skipped.append((gs, ge, "interior refs " + ",".join(hex(r) for r in inner)))
            continue
        # bogus ops other than known kinds: parse_cam_all raises
        pre = []
        if over[0][3] < gs:
            assert over[0][0] == "inc"
            pre = [inc(over[0][3], gs - over[0][3])]
        post = []
        if over[-1][4] > ge:
            assert over[-1][0] == "inc"
            post = [inc(ge, over[-1][4] - ge)]
        new = pre + [f"    @ b8-06 camera scripts 0x{B + gs:08X}..0x{B + ge:08X}"] + cam_lines(gs, ge, marks) + post
        lines[over[0][1]:over[-1][2]] = new
        ncam += ge - gs
    path.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    print(f"tails {n1} B, backdrop tails {n2} B, camera scripts {ncam} B")
    for s in skipped:
        print(f"skipped 0x{B + s[0]:08X}..0x{B + s[1]:08X}: {s[2]}")


if __name__ == "__main__":
    main()
