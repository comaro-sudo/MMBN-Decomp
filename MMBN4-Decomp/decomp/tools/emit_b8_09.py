#!/usr/bin/env python3
"""Batch 8 task 9: cutscene movement scripts in the code_06 fragments RS 0x080997EA..0x080A583A.

Family: cutscene op 0x50 (csc_b1_ptr 0x50, 0, <ptr>) installs a movement script; the interpreter is at
0x0802BE0C (table 0x0802BE2C, ops 0x00..0x40 step 4). Layout of the ops used (include/b8_09.inc / b7_07.inc):
  0x00 x y z (7 B), 0x04 t dx dy dz (9 B), 0x08 end (1 B), 0x0C t (3 B).
The cutscene emitter left these scripts as incrom fragments between cutscenes (and sometimes ate their
first byte(s) as a csc_end / csc_op, which is why a fragment may start in the middle of an op).
Each fragment is accepted only if it parses exactly (scripts end in op 0x08, zero padding of at most 3 B
after the end), every op-0x50 / op-0x48 target inside it falls on an item boundary, and RS == BM at the
segment delta. Also decoded: the 13-byte object-position records (kind + three 16.16 s32) that sit
before a script, and a terminated csc tail at the start of a fragment (via emit_cutscene_scripts).
Skipped fragments are listed by the dry run (python3 tools/emit_b8_09.py --list).
Claude, 2026-12-13. Run from decomp/: python3 tools/emit_b8_09.py
"""
from pathlib import Path
import re
import struct
import sys

DECOMP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(DECOMP / "tools"))
import emit_cutscene_scripts as csc  # noqa: E402
import emit_npc_scripts as npc  # noqa: E402

B = 0x08000000
LO, HI = 0x080997EA, 0x080A583A
SEG, DELTA = "code_06", 0x0C
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
SIZE = {0x00: 7, 0x04: 9, 0x08: 1, 0x0C: 3}
t33 = set()
INC = re.compile(r"^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)\s*$")


def collect_targets(lines):
    t50, t48 = set(), set()
    t33.clear()
    for l in lines:
        for m in re.finditer(r"csc_ptr 0x33, dat_(08[0-9A-F]{6})", l):
            t33.add(int(m.group(1), 16))
        for m in re.finditer(r"csc_b1_ptr 0x50, 0x00, dat_(08[0-9A-F]{6})", l):
            t50.add(int(m.group(1), 16))
        for m in re.finditer(r"csc_b2_ptr 0x48, 0x[0-9A-F]{2}, 0x[0-9A-F]{2}, dat_(08[0-9A-F]{6})", l):
            t48.add(int(m.group(1), 16))
    return t50, t48


def s16(v):
    return struct.unpack("<h", struct.pack("<H", v))[0]


def s32fmt(v):
    return f"0x{v:08X}"


def mv_line(buf, i):
    op = buf[i]
    h = lambda k: s16(struct.unpack_from("<H", buf, i + k)[0])
    if op == 0x00:
        return f"    cam_set {h(1)}, {h(3)}, {h(5)}"
    if op == 0x04:
        return f"    cam_pan {struct.unpack_from('<H', buf, i + 1)[0]}, {h(3)}, {h(5)}, {h(7)}"
    if op == 0x08:
        return "    cam_end"
    return f"    cam_wait {struct.unpack_from('<H', buf, i + 1)[0]}"


def parse_script(buf, i, n):
    """Ops from i (in buf of length n) up to and including an op 0x08; returns end index or None."""
    while i < n:
        op = buf[i]
        if op not in SIZE or i + SIZE[op] > n:
            return None
        i += SIZE[op]
        if op == 8:
            return i
    return None


def csc_item(a, p, size):
    """Terminated csc tail at RS address a+p inside the fragment: (end, lines) or None."""
    q, lines = a + p, []
    while q < a + size:
        r = csc.format_instr(rs, bm, q, DELTA)
        if not r:
            return None
        sz, line = r
        if q + sz > a + size:
            return None
        lines.append(line)
        term = csc.decode_one(rs, q)[4]
        q += sz
        if term:
            return (q - a, lines) if len(lines) >= 2 or rs[a - B + p] != 0 else None
    return None


def npc_item(a, p, size):
    """NPC script tail: ops up to and including a terminator that is not a bare npc_end."""
    q, lines, body = a + p, [], 0
    while q < a + size:
        r = npc.format_instr(rs, bm, q, DELTA)
        if not r:
            return None
        sz, line = r
        if q + sz > a + size:
            return None
        op = rs[q - B]
        lines.append(line)
        q += sz
        if npc.NPC_SPEC[op][3]:
            return (q - a, lines) if (op != 0 or body) else None
        body += 1
    return None


def tan_item(a, p, size, full):
    """Tile/palette animation list (task text): header (12 B, or its last 9 B), frames {u32 value, u32 frames},
    ended by 0 (stop), 1 (restart) or 2 + pointer (loop target). Returns (end, lines) or None."""
    hl = 12 if full else 9
    q = a - B + p
    if p + hl > size:
        return None
    o = 0 if full else -3
    w1 = struct.unpack_from("<I", rs, q + o + 4)[0]
    kind, slot = rs[q + o + 8], rs[q + o + 9]
    if (w1 >> 24) not in (3, 5, 6, 7) or kind % 4 or kind > 0x14 or slot >= 18:
        return None
    if rs[q:q + hl] != bm[q + DELTA:q + DELTA + hl]:
        return None
    if full:
        w0 = struct.unpack_from("<I", rs, q)[0]
        lines = [f"    tanim_hdr 0x{w0:X}, 0x{w1:08X}, 0x{kind:02X}, {slot}, 0x{rs[q + 10]:02X}, 0x{rs[q + 11]:02X}"]
    else:
        lines = [f"    tanim_hdr_tail 0x{rs[q]:02X}, 0x{w1:08X}, 0x{kind:02X}, {slot}, 0x{rs[q + 7]:02X}, 0x{rs[q + 8]:02X}"]
    q += hl
    p += hl
    while p + 4 <= size:
        w = struct.unpack_from("<I", rs, q)[0]
        if w == 0 or w == 1:
            if rs[q:q + 4] != bm[q + DELTA:q + DELTA + 4]:
                return None
            return (p + 4, lines + ["    tanim_end" if w == 0 else "    tanim_restart"])
        if p + 8 > size:
            return None
        if w == 2:
            rv = struct.unpack_from("<I", rs, q + 4)[0]
            bv = struct.unpack_from("<I", bm, q + DELTA + 4)[0]
            f = csc.format_u32(rv, bv)
            if not isinstance(f, str) or not f.startswith("dat_"):
                return None
            return (p + 8, lines + [f"    tanim_jump {f}"])
        if rs[q:q + 8] != bm[q + DELTA:q + DELTA + 8]:
            return None
        v, d = struct.unpack_from("<II", rs, q)
        lines.append(f"    tanim_frame 0x{v:08X}, {d}")
        q += 8
        p += 8
    return None


def decode_fragment(a, size, prev_line, t50, t48):
    """Return the replacement lines for the fragment at RS address a, or None."""
    blk = rs[a - B:a - B + size]
    tg = {x - a for x in t50 if a <= x < a + size}
    rec = {x - a for x in t48 if a <= x < a + size}
    must = tg | rec
    fam = "npc" if prev_line.startswith("npc_") else "csc" if prev_line.startswith("csc_") else ""
    after_npc = prev_line.startswith(("npc_call", "npc_hide", "npc_jump"))
    after_csc = prev_line.startswith(("csc_end", "csc_jump", "csc_thread_end"))
    # lead-in: the first op may start up to 2 bytes before the fragment (eaten by the previous csc decode)
    starts = [0]
    for k in (1, 2):
        if prev_line.startswith("csc_") and rs[a - B - k] in SIZE and SIZE[rs[a - B - k]] > k:
            starts.append(k)

    def solve(k0, buf):
        memo = {}

        def go(p):
            if p in memo:
                return memo[p]
            res = None
            lead = bool(k0) and p == 0
            if p == size:
                res = []
            else:
                cands = []
                e = parse_script(buf, 0 if lead else p + k0, len(buf))
                if e is not None and not any(p < t < e - k0 for t in must) and e - k0 <= size:
                    cands.append(("mv", p, e - k0, None))
                if not lead:
                    if p + 13 <= size and p + 13 in tg:
                        cands.append(("pos", p, p + 13, None))
                    if p in rec and p + 16 <= size and (p + 16 in must or p + 16 == size):
                        cands.append(("rec", p, p + 16, None))
                    if p not in must:
                        for n in (1, 2, 3):
                            if p + n <= size and all(x == 0 for x in blk[p:p + n]) and not any(p < t < p + n for t in must):
                                cands.append(("pad", p, p + n, None))
                    t = None
                    if p == 0 and after_csc:
                        t = tan_item(a, p, size, False)
                    elif a + p in t33:
                        t = tan_item(a, p, size, True)
                    if t and not any(p < x < t[0] for x in must):
                        cands.append(("tan", p, t[0], t[1]))
                    if fam == "npc" and (p > 0 or after_npc):
                        c = npc_item(a, p, size)
                        if c and not any(p < x < c[0] for x in must):
                            cands.append(("csc", p, c[0], c[1]))
                    if fam == "csc" and (p > 0 or after_csc):
                        c = csc_item(a, p, size)
                        if c and not any(p < t < c[0] for t in must):
                            cands.append(("csc", p, c[0], c[1]))
                cands = [c for c in cands if c[0] in ("csc", "tan") or rs[a - B + c[1]:a - B + c[2]] == bm[a - B + c[1] + DELTA:a - B + c[2] + DELTA]]
                for it in cands:
                    r = go(it[2])
                    if r is not None:
                        res = [it] + r
                        break
            memo[p] = res
            return res

        return go(0)

    for k in starts:
        buf = rs[a - B - k:a - B + size]
        items = solve(k, buf)
        if items is not None:
            return render(a, buf, k, items, tg, rec)
    return None


def render(a, buf, k, items, tg, rec):
    out = []
    for kind, p, e, extra in items:
        if p in tg or p in rec:
            out += [f"    .global dat_{a + p:08X}", f"dat_{a + p:08X}:"]
        q = p + k
        if kind == "pos":
            x, y, z = struct.unpack_from("<III", buf, q + 1)
            out.append(f"    csc_obj_pos 0x{buf[q]:02X}, {s32fmt(x)}, {s32fmt(y)}, {s32fmt(z)}")
        elif kind == "rec":
            hd, h8, kd = struct.unpack_from("<HBB", buf, q)
            x, y, z = struct.unpack_from("<III", buf, q + 4)
            out.append(f"    csc_obj_rec 0x{hd:04X}, 0x{h8:02X}, 0x{kd:02X}, {s32fmt(x)}, {s32fmt(y)}, {s32fmt(z)}")
        elif kind == "pad":
            out.append(f"    .fill {e - p}, 1, 0   @ padding")
        elif kind in ("csc", "tan"):
            if kind == "csc":
                out.append(f"    @ script tail 0x{a + p:08X}")
            out += extra
        else:
            first = p == 0 and k
            i = 0 if first else q
            lim = e + k
            while i < lim:
                sz = SIZE[buf[i]]
                if first and i == 0:
                    tail = buf[k:sz]
                    out.append("    cam_tail " + ", ".join(f"0x{x:02X}" for x in tail)
                               + f"   @ rest of {mv_line(buf, 0).split()[0]} (opcode in the preceding csc decode)")
                else:
                    out.append(mv_line(buf, i))
                i += sz
    return out


def main() -> None:
    listing = "--list" in sys.argv
    path = DECOMP / f"asm/{SEG}.s"
    text = path.read_text(encoding="utf-8")
    lines = text.split("\n")
    t50, t48 = collect_targets(lines)
    out, prev = [], ""
    done = skipped = got = 0
    skip_list = []
    for l in lines:
        m = INC.match(l)
        new = None
        if m:
            off, size = int(m.group(1), 16), int(m.group(2), 16)
            a = B + off
            if LO <= a <= HI and size >= 8:
                new = decode_fragment(a, size, prev, t50, t48)
                if new:
                    out += new
                    done += 1
                    got += size
                else:
                    skipped += 1
                    skip_list.append((a, size))
        if new is None:
            out.append(l)
        s = l.strip()
        if s and not s.startswith("@") and not s.startswith(".global") and not re.match(r"^(dat|sub)_[0-9A-F]{8}:", s):
            prev = s
    if done and not listing:
        path.write_text("\n".join(out), encoding="utf-8", newline="\n")
    print(f"{SEG}: {done} fragments decoded ({got} B), {skipped} left")
    if listing:
        for a, n in skip_list:
            print(f"  skip 0x{a:08X} {n}")


if __name__ == "__main__":
    main()
