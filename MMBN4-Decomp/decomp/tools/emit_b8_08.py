#!/usr/bin/env python3
"""Batch 8 task 8: camera scripts in code_05 / code_06 (RS 0x0809023A..0x0809954E).

The cutscene command 0x50 with byte 1 == 0 (`csc_b1_ptr 0x50, 0x00, <ptr>`, handler sub_0802CDB8) stores its
pointer in [state+0x3C] and the global at 0x0200A4E0 (sub_0802BDE8). sub_0802BE0C then runs it every frame as a
second, small bytecode: it reads the opcode byte, indexes the table dat_0802BE2C with it directly (so opcodes are
multiples of 4, 17 of them: 0x00..0x40) and calls the handler, which returns the script's new position.
The emitters had decoded those targets as bogus cutscene scripts and left the bytes between them as incrom.
This tool re-decodes every 0x50/0 target inside the range with the real opcode table and replaces the incrom lines
and bogus `csc_*` blocks that those scripts exactly tile. Only scripts that end in a halt (0x08) are taken, and
RS and BM must hold the same bytes (the u32 operands are never pointers in the ones found).
Opcode sizes/operands are read from the handlers (verified); the meanings are tentative:
 00 set camera x,y,z (s16, <<12)   04 move camera by dx,dy,dz over t frames (u16 t, s16 x3, <<8 per frame)
 08 halt                            0C wait u16 frames
 10 call sub_0802608C(u8,u8)        14 ease camera toward the player (until arrived)
 18 open dialogue (u8, u32)         1C wait for flag test sub_08053918(0x80)
 20 TileAnim_Start(u32)             24 TileAnim_Stop(u8)
 28 sub_08005AFC(u8,u8)             2C wait sub_08005B7C
 30 sub_0802504C(u16)               34 sub_08025068(u16)
 38 music fade out (u8,u8)          3C play music (u16)
 40 sub_08025FCA(1, u32)
Macros: include/b7_07.inc (cam_*, same VM). Claude, 2026-12-13. Run from decomp/: python3 tools/emit_b8_08.py
"""
from pathlib import Path
import re
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
LO, HI = 0x0809023A, 0x0809954E
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
DELTA = 0xC

# op -> (size, struct format of the operands after the opcode byte, macro)
OPS = {
    0x00: (7, "<hhh", "cam_set"), 0x04: (9, "<Hhhh", "cam_pan"), 0x08: (1, "", "cam_end"),
    0x0C: (3, "<H", "cam_wait"), 0x10: (3, "<BB", "cam_c10"), 0x14: (1, "", "cam_follow"),
    0x18: (6, "<BI", "cam_dialog"), 0x1C: (1, "", "cam_c1c"), 0x20: (5, "<I", "cam_tile_start"),
    0x24: (2, "<B", "cam_tile_stop"), 0x28: (3, "<BB", "cam_c28"), 0x2C: (1, "", "cam_c2c"),
    0x30: (3, "<H", "cam_c30"), 0x34: (3, "<H", "cam_c34"), 0x38: (3, "<BB", "cam_music_fade"),
    0x3C: (3, "<H", "cam_music"), 0x40: (5, "<I", "cam_c40"),
}
SEGS = ["code_05", "code_06"]
texts = {s: (DECOMP / f"asm/{s}.s").read_text(encoding="utf-8") for s in SEGS}


def decode(a):
    """Camera script at RS address a -> (end, [lines]) or None."""
    p, out = a - B, []
    while True:
        if p + 1 > len(rs) or rs[p] not in OPS:
            return None
        sz, fmt, name = OPS[rs[p]]
        if rs[p:p + sz] != bm[p + DELTA:p + DELTA + sz]:
            return None
        args = struct.unpack_from(fmt, rs, p + 1) if fmt else ()
        if any(isinstance(x, int) and fmt.endswith("I") and x == args[-1] and B <= x < B + 0x2000000 for x in args[-1:] if fmt.endswith("I")):
            return None
        out.append(f"    {name} " + ", ".join(f"0x{x:X}" if fmt[1:][i] in "BHI" else str(x) for i, x in enumerate(args)))
        out[-1] = out[-1].rstrip()
        p += sz
        if name == "cam_end":
            return B + p, out


targets = set()
for t in texts.values():
    for m in re.finditer(r"csc_b1_ptr 0x50, 0x00, dat_([0-9A-F]{8})\b", t):
        v = int(m[1], 16)
        if LO <= v < HI:
            targets.add(v)
scripts = {}
for a in sorted(targets):
    r = decode(a)
    if r:
        scripts[a] = r
S = set(scripts)
E = {r[0] for r in scripts.values()}
# overlap check: scripts must not overlap each other
last = 0
for a in sorted(scripts):
    assert a >= last, hex(a)
    last = scripts[a][0]

ITEM = re.compile(r"^    incrom 0x([0-9A-F]+), 0x([0-9A-F]+)$")
BLK = re.compile(r"^    @ cutscene script 0x([0-9A-F]{8})\.\.0x([0-9A-F]{8})$")
total = 0
for seg, text in texts.items():
    lines = text.split("\n")
    items = []  # (start_idx, end_idx_excl, a0, a1)
    i = 0
    while i < len(lines):
        m, b = ITEM.match(lines[i]), BLK.match(lines[i])
        if m:
            a0 = B + int(m[1], 16)
            items.append((i, i + 1, a0, a0 + int(m[2], 16)))
            i += 1
        elif b:
            j = i + 1
            while j < len(lines) and lines[j].startswith("    csc_"):
                j += 1
            items.append((i, j, int(b[1], 16), int(b[2], 16)))
            i = j
        else:
            i += 1
    repl = []  # (first_line, last_line_excl, new lines)
    k = 0
    while k < len(items):
        if items[k][2] not in S:
            k += 1
            continue
        best, n = None, k
        while n < len(items) and items[n][2] >= B and (n == k or (items[n][2] == items[n - 1][3] and items[n][0] == items[n - 1][1])):
            if items[n][3] in E:
                best = n
            n += 1
        if best is None:
            k += 1
            continue
        s, e = items[k][2], items[best][3]
        new, p = [], s
        while p < e:
            if p not in scripts:
                break
            end, ls = scripts[p]
            new += [f"    @ camera script 0x{p:08X}..0x{end:08X} (cutscene op 0x50 target)"] + ls
            p = end
        if p == e:
            repl.append((items[k][0], items[best][1], new, s, e))
            k = best + 1
        else:
            k += 1
    # stage 2: inside a single remaining incrom, split out camera scripts (+ zero alignment padding in front)
    for idx, (first, last_, a0, a1) in enumerate(items):
        if last_ - first != 1 or lines[first].strip().startswith("@") or any(r[0] <= first < r[1] for r in repl):
            continue
        if not ITEM.match(lines[first]):
            continue
        new, p, cut, any_cam = [], a0, a0, False

        def flush(upto):
            if upto > cut:
                new.append(f"    incrom 0x{cut - B:X}, 0x{upto - cut:X}")

        while p < a1:
            q = next((x for x in range(p, min(p + 4, a1)) if x in S and x % 4 == 0 and scripts[x][0] <= a1
                      and all(rs[y - B] == 0 for y in range(p, x))), None) if p not in S else p
            if q is not None and q in S and scripts[q][0] <= a1 and (q == p or q % 4 == 0):
                flush(p)
                if q > p:
                    new.append(f"    .fill {q - p}, 1, 0   @ alignment padding before the camera script")
                end, ls = scripts[q]
                new += [f"    @ camera script 0x{q:08X}..0x{end:08X} (cutscene op 0x50 target)"] + ls
                p = cut = end
                any_cam = True
            else:
                p += 1
        if any_cam:
            flush(a1)
            repl.append((first, last_, new, a0, a1))
    if not repl:
        print(f"{seg}: nothing to do")
        continue
    repl.sort(key=lambda r: r[0])
    for first, last_, new, s, e in reversed(repl):
        lines[first:last_] = new
    (DECOMP / f"asm/{seg}.s").write_text("\n".join(lines), encoding="utf-8", newline="\n")
    n = sum(e - s for *_, s, e in repl)  # bytes of the replaced lines (incl. earlier-decoded csc blocks)
    total += n
    print(f"{seg}: {len(repl)} runs, {n} B")
print(f"total {total} B; {len(scripts)} camera scripts decoded of {len(targets)} targets in range")
