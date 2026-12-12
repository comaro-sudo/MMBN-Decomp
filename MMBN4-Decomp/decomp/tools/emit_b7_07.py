#!/usr/bin/env python3
"""Batch-7 task 7: palette animations, camera scripts and two small tables in code_05 / code_06.

Replaces opaque `incrom` blocks (and the bogus 3-4 byte cutscene decodes the generic emitters left in front
of them) with structured source. Three structures, all read by engine code:
  * tile/palette animation descriptors (cutscene op 0x33, TileAnim_Start 0x08002048):
      {u32 w0, u32 dest, u8 type, u8 slot, u8 b10, u8 b11} then 8-byte frames {value, duration};
      value 0 = stop, 1 = loop, 2 = goto {ptr}; `0x80000000 | RGB555` = set one colour.
  * camera scripts (cutscene op 0x50, interpreter sub_0802BE0C, handlers dat_0802BE2C): a byte stream whose
      command byte is the handler's table offset; 0x08 ends a script. Starts are the dat_ labels the cutscenes use.
  * code_05 0x0808D780 (4 actor positions) and 0x0809105C (4 trigger zones).
Needs include/b7_07.inc (macros). Each region asserts the exact asm lines it replaces and that RS and BM agree
(pointer words by the target segment's delta), and is skipped (no-op) if those lines are not as expected, so a
second run changes nothing. Content RS == BM except pointers.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_b7_07.py [--dry]
"""
from pathlib import Path
import re
import struct
import sys

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000

# (segment, block start, block size): the opaque incrom blocks of this task that are structures.
BLOCKS = [
    ("code_05", 0x0808C21F, 77), ("code_05", 0x0808C287, 85), ("code_05", 0x0808D25D, 171),
    ("code_05", 0x0808D781, 71), ("code_05", 0x0809105D, 127), ("code_05", 0x080911E4, 336),
    ("code_05", 0x08092EBF, 265), ("code_05", 0x0809337B, 65),
    ("code_06", 0x080960E3, 277), ("code_06", 0x080964DB, 89), ("code_06", 0x08096757, 69),
    ("code_06", 0x0809784B, 77), ("code_06", 0x0809789B, 85), ("code_06", 0x0809BFBB, 77),
    ("code_06", 0x0809C00B, 77),
]

PAL_TYPES = (0, 4, 8, 0xC, 0x10, 0x14)
# camera command byte -> (length, macro, argument layout); layout chars: h = u16, s = s16 (shown as hex), b = u8, p = pointer
CAM = {
    0x00: (7, "cam_set", "sss"), 0x04: (9, "cam_pan", "hsss"), 0x08: (1, "cam_end", ""),
    0x0C: (3, "cam_wait", "h"), 0x10: (3, "cam_c10", "bb"), 0x14: (1, "cam_follow", ""),
    0x18: (6, "cam_dialog", "bp"), 0x1C: (1, "cam_c1c", ""), 0x20: (5, "cam_tile_start", "p"),
    0x24: (2, "cam_tile_stop", "b"), 0x28: (3, "cam_c28", "bb"), 0x2C: (1, "cam_c2c", ""),
    0x30: (3, "cam_c30", "h"), 0x34: (3, "cam_c34", "h"), 0x38: (3, "cam_music_fade", "bb"),
    0x3C: (3, "cam_music", "h"), 0x40: (5, "cam_c40", "p"),
}


def load_segments():
    segs = []
    text = (DECOMP / "config/segments_rs.toml").read_text(encoding="utf-8")
    for m in re.finditer(r"name = \"(\w+)\"\s*bm_delta = (0x[0-9A-Fa-f]+)\s*start = (0x[0-9A-Fa-f]+)\s*end = (0x[0-9A-Fa-f]+)", text):
        segs.append((int(m.group(3), 16), int(m.group(4), 16), int(m.group(2), 16)))
    return segs


SEGS = load_segments()


def delta_of(addr):
    for a, b, d in SEGS:
        if a <= addr < b:
            return d
    return None


class Rom:
    def __init__(self):
        self.rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
        self.bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()

    def u8(self, a): return self.rs[a - B]
    def u16(self, a): return struct.unpack_from("<H", self.rs, a - B)[0]
    def s16(self, a): return struct.unpack_from("<h", self.rs, a - B)[0]
    def u32(self, a): return struct.unpack_from("<I", self.rs, a - B)[0]

    def ptr_ok(self, a):
        """The word at a is a pointer into a decomp segment whose BM copy is shifted by that segment's delta."""
        v = self.u32(a)
        d = delta_of(v)
        if d is None or not (B <= v < B + 0x800000):
            return False
        # the BM word sits at a + (delta of the segment holding a)
        da = delta_of(a)
        return da is not None and struct.unpack_from("<I", self.bm, a + da - B)[0] == v + d


def h(v): return f"0x{v:X}"
def s16s(v): return str(v) if v < 0 else f"0x{v:X}"
def label(a): return f"dat_{a:08X}"


def parse_pal(rom, p, end, refs, out):
    """Descriptor at p. Returns new position or None."""
    if p + 12 > end or rom.u32(p) >= 0x100 or (rom.u32(p + 4) >> 24) not in (2, 3):
        return None
    t, slot = rom.u8(p + 8), rom.u8(p + 9)
    if t not in PAL_TYPES or slot >= 0x12:
        return None
    lines = [f"    pal_anim {rom.u32(p)}, 0x{rom.u32(p + 4):08X}, 0x{t:02X}, {slot}, 0x{rom.u8(p + 10):02X}, 0x{rom.u8(p + 11):02X}"]
    q = p + 12
    ptrs = []
    while True:
        if q + 4 > end:
            return None
        v = rom.u32(q)
        if v == 0:
            lines.append("    pal_stop"); q += 4; break
        if v == 1:
            lines.append("    pal_loop"); q += 4; break
        if v == 2:
            if q + 8 > end or not rom.ptr_ok(q + 4):
                return None
            lines.append(f"    pal_goto {label(rom.u32(q + 4))}"); ptrs.append(q + 4); q += 8; break
        if q + 8 > end:
            return None
        d = rom.u32(q + 4)
        if v >> 16 == 0x8000:
            lines.append(f"    pal_color 0x{v & 0xFFFF:04X}, {d}")
        else:
            lines.append(f"    pal_frame 0x{v:08X}, {d}")
        q += 8
    out.append(("pal", p, q, lines, ptrs))
    return q


def parse_cam(rom, p, end, out):
    """Camera script at p, up to and including its 0x08. Returns new position or None."""
    lines, ptrs, q = [], [], p
    while True:
        if q >= end:
            return None
        c = rom.u8(q)
        if c not in CAM:
            return None
        n, name, lay = CAM[c]
        if q + n > end:
            return None
        args, o = [], q + 1
        for ch in lay:
            if ch == "h":
                args.append(h(rom.u16(o))); o += 2
            elif ch == "s":
                args.append(s16s(rom.u16(o)) if rom.u16(o) < 0x8000 else str(rom.s16(o))); o += 2
            elif ch == "b":
                args.append(h(rom.u8(o))); o += 1
            else:
                if not rom.ptr_ok(o):
                    return None
                args.append(label(rom.u32(o))); ptrs.append(o); o += 4
        lines.append(f"    {name} " + ", ".join(args) if args else f"    {name}")
        q += n
        if c == 0x08:
            break
    out.append(("cam", p, q, lines, ptrs))
    return q


def parse_region(rom, s, e, refs, special):
    """Pieces covering [s, e) or None."""
    out = []
    if special == "actors":
        if e - s < 64 or any(rom.u32(s + 16 * i + 12) != 0xFF for i in range(4)):
            return None
        rest = parse_region(rom, s + 64, e, refs, None) if e > s + 64 else []
        if rest is None:
            return None
        lines = [f"    cs_actor_pos 0x{rom.u32(s + 16 * i):08X}, 0x{rom.u32(s + 16 * i + 4):08X}, 0x{rom.u32(s + 16 * i + 8):08X}, {rom.u32(s + 16 * i + 12)}" for i in range(4)]
        out.append(("actors", s, s + 64, lines, []))
        return out + rest
    if special == "zones":
        if e - s != 128:
            return None
        lines, ptrs = [], []
        for i in range(4):
            o = s + 32 * i
            if not rom.ptr_ok(o + 28):
                return None
            w = [f"0x{rom.u32(o + 4 * k):08X}" for k in range(6)]
            lines.append("    zone " + ", ".join(w) + f", {rom.u16(o + 24)}, {rom.u16(o + 26)}, {label(rom.u32(o + 28))}")
            ptrs.append(o + 28)
        out.append(("zones", s, e, lines, ptrs))
        return out
    p = s
    while p < e:
        nxt = min([r for r in refs if r > p] + [e])
        if p in refs:
            q = parse_pal(rom, p, e, refs, out)
            if q is None:
                q = parse_cam(rom, p, e, out)
            if q is None:
                return None
            p = q
            continue
        if rom.rs[p - B:p - B + 4] == bytes([0x38, 0x00, 0x40, 0x14]) and rom.ptr_ok(p + 4):
            out.append(("csc", p, p + 8, ["    csc_b2 0x38, 0x00, 0x40", f"    csc_jump {label(rom.u32(p + 4))}"], [p + 4]))
            p += 8
            continue
        # not a label: continue with a descriptor, else zero padding up to the next label
        q = parse_pal(rom, p, e, refs, out)
        if q is not None:
            p = q
            continue
        if out and out[-1][0] == "cam":
            q = parse_cam(rom, p, e, out)
            if q is not None and not any(p < r < q for r in refs):
                p = q
                continue
            if q is not None:
                out.pop()
        if all(rom.u8(a) == 0 for a in range(p, nxt)):
            out.append(("pad", p, nxt, [f"    .byte " + ", ".join(["0"] * (nxt - p))], []))
            p = nxt
            continue
        return None
    return out if p == e else None


# ---- asm items -------------------------------------------------------------------------------------
RE_CS = re.compile(r"\s*@ (?:cutscene|map|npc) script 0x([0-9A-F]{8})\.\.0x([0-9A-F]{8})")
RE_INC = re.compile(r"\s*incrom 0x([0-9A-F]+), 0x([0-9A-F]+)$")
RE_LAB = re.compile(r"\s*(\.global dat_[0-9A-F]{8}|dat_[0-9A-F]{8}:(\s*@.*)?)$")


def items(lines):
    """Consecutive (start, end, l0, l1) items: script decodes with their label lines, and incroms."""
    res, i = [], 0
    while i < len(lines):
        m = RE_CS.match(lines[i])
        if m:
            l0 = i
            while l0 > 0 and RE_LAB.match(lines[l0 - 1]):
                l0 -= 1
            j = i + 1
            while j < len(lines) and re.match(r"\s*(csc_\w+|ms_end|npc_\w+|ms_\w+)\b", lines[j]):
                j += 1
            res.append((int(m.group(1), 16), int(m.group(2), 16), l0, j))
            i = j
            continue
        m = RE_INC.match(lines[i])
        if m:
            a = int(m.group(1), 16) + B
            res.append((a, a + int(m.group(2), 16), i, i + 1))
        i += 1
    return res


def main() -> None:
    dry = "--dry" in sys.argv
    rom = Rom()
    texts, total, n_done, covered = {}, 0, 0, []
    refs_all = set()
    for p in (DECOMP / "asm").glob("*.s"):
        for m in re.finditer(r"dat_([0-9A-F]{8})", p.read_text(encoding="utf-8")):
            refs_all.add(int(m.group(1), 16))
    for seg, a, n in BLOCKS:
        path = DECOMP / f"asm/{seg}.s"
        if seg not in texts:
            texts[seg] = path.read_text(encoding="utf-8").split("\n")
        lines = texts[seg]
        delta = int(re.search(r"\.set SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", "\n".join(lines[:8])).group(1), 16)
        its = items(lines)
        idx = [k for k, it in enumerate(its) if it[0] == a and it[1] == a + n and RE_INC.match(lines[it[2]])]
        if len(idx) != 1:
            print(f"{seg} 0x{a:08X}: incrom not found as is, skipped")
            continue
        k = idx[0]
        if any(r0 <= a < r1 for r0, r1 in covered):
            continue
        done = None
        # candidates: extend back over one small decode that ends where the block starts, forward over up to 4 small items
        for back in (0, 1):
            if done:
                break  # the shorter start wins; within it the longest extension
            if back and not (k > 0 and its[k - 1][1] == a and its[k - 1][1] - its[k - 1][0] <= 8):
                continue
            for fwd in range(0, 13):
                lo = k - back
                hi = k + fwd
                if hi >= len(its):
                    break
                ok = all(its[x + 1][0] == its[x][1] for x in range(lo, hi))
                ok = ok and all(its[x][1] - its[x][0] <= 0x60 for x in range(k + 1, hi + 1))
                if not ok:
                    break
                s, e = its[lo][0], its[hi][1]
                special = {0x0808D781: "actors", 0x0809105D: "zones"}.get(a)
                if special and s != a - 1:
                    continue
                refs = {r for r in refs_all if s <= r < e}
                pcs = parse_region(rom, s, e, refs, special)
                if pcs is None:
                    continue
                done = (lo, hi, s, e, pcs)
        if not done:
            print(f"{seg} 0x{a:08X}: no clean parse, skipped")
            continue
        lo, hi, s, e, pcs = done
        covered.append((s, e))
        # verify RS == BM (pointer words by target delta)
        ptrs = {x for pc in pcs for x in pc[4]}
        for x in range(s, e):
            if any(x - 0 in range(pp, pp + 4) for pp in ptrs):
                continue
            assert rom.rs[x - B] == rom.bm[x + delta - B], f"RS/BM differ at 0x{x:08X}"
        for pp in ptrs:
            assert rom.ptr_ok(pp), hex(pp)
        # the lines being replaced must be plain decode lines
        first, last = its[lo][2], its[hi][3]
        for l in lines[first:last]:
            assert RE_CS.match(l) or RE_INC.match(l) or RE_LAB.match(l) or re.match(r"\s*(csc_\w+|ms_end)\b", l), l
        out = []
        for kind, p0, p1, ls, _ in pcs:
            if kind != "pad":
                out += [f"    .global {label(p0)}", f"{label(p0)}:   @ {kind} 0x{p0:08X}"]
            out += ls
        lines[first:last] = out
        n_done += 1
        total += e - s
        kinds = {}
        for pc in pcs:
            kinds[pc[0]] = kinds.get(pc[0], 0) + 1
        print(f"{seg} 0x{s:08X}-0x{e:08X} ({e - s} B): {kinds}")
    if not dry:
        for seg, ls in texts.items():
            (DECOMP / f"asm/{seg}.s").write_text("\n".join(ls), encoding="utf-8", newline="\n")
    print(f"{n_done} regions, {total} B structured")


if __name__ == "__main__":
    main()
