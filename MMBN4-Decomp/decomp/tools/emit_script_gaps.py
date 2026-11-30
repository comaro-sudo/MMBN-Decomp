#!/usr/bin/env python3
"""Decode the small incrom gaps that follow a script terminator as more scripts of the same family.

The cutscene, map-script and NPC emitters only decode what a seed reaches; the bytes right after a
terminator (csc_end/csc_jump/..., ms_end, npc_call/npc_hide/npc_jump) are left as incrom. Many are further
scripts referenced from places the emitters don't follow. For each such incrom (shorter than 256 bytes) this
tool decodes from its start with the family's own format_instr (the same opcode tables and RS/BM pointer
checks as the emitters) and accepts the gap only when:
  - every op is valid and formats (RS == BM outside pointers, pointers relocatable);
  - the decode consumes the gap exactly and ends on a terminator (one or several scripts back to back);
  - there are at least 2 ops in all.
Accepted gaps become `@ gap-filled script (unreferenced)` blocks of the family's macros. Byte-identical
by construction; the "script" reading is inferred (nothing seeds it), hence the comment.
Run after the script emitters (in regen.sh, single-table phase). Safe to run again.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_script_gaps.py
"""
from pathlib import Path
import os
import re
import sys

DECOMP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(DECOMP / "tools"))
import emit_cutscene_scripts as csc  # noqa: E402
import emit_map_scripts as ms  # noqa: E402
import emit_npc_scripts as npc  # noqa: E402

BASE = 0x08000000


def is_term_csc(rs, a):
    i = csc.decode_one(rs, a)
    return bool(i and i[4])


def is_term_ms(rs, a):
    i = ms.decode_one(rs, a)
    return bool(i and i[4])


def is_term_npc(rs, a):
    op = rs[a - BASE]
    return op in npc.NPC_SPEC and npc.NPC_SPEC[op][3]


FAMILIES = [  # (preceding-line regex, module, terminator test, name)
    (re.compile(r"^csc_(end|end_alt|jump|thread_end)\b"), csc, is_term_csc, "cutscene"),
    (re.compile(r"^ms_end\b"), ms, is_term_ms, "map"),
    (re.compile(r"^npc_(call|call_ex|hide|jump)\b"), npc, is_term_npc, "npc"),
]
INC = re.compile(r"^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)\s*$")


def decode_gap(rs, bm, mod, term, start, end, d):
    out, p, ops, body = [], start, 0, 0
    while p < end:
        r = mod.format_instr(rs, bm, p, d)
        if not r:
            return None
        sz, line = r
        if p + sz > end:
            return None
        out.append(line)
        ops += 1
        t = term(rs, p)
        if not t:
            body += 1
        elif body == 0:
            return None  # a script that is only a terminator: padding or data, not a script
        else:
            body = 0
        p += sz
        if t and p < end:
            out.append(f"    @ gap-filled script (unreferenced) 0x{p:08X}")
    if ops < 2 or not term(rs, p - sz):
        return None
    return out


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    total_b = total_n = 0
    for seg in sorted({s[0] for s in npc.TARGET_SEGS} | {s[0] for s in csc.TARGET_SEGS} | {s[0] for s in ms.TARGET_SEGS}):
        path = DECOMP / "asm" / f"{seg}.s"
        lines = path.read_text(encoding="utf-8").split("\n")
        out, depth, got_b, got_n = [], 0, 0, 0
        prev = ""
        for l in lines:
            s = l.strip()
            if s.startswith(".if"):
                depth += 1
            elif s.startswith(".endif"):
                depth -= 1
            m = INC.match(l)
            done = False
            if m and depth == 0:
                off, n = int(m.group(1), 16), int(m.group(2), 16)
                start, end = BASE + off, BASE + off + n
                if 2 <= n < 256:
                    for rx, mod, term, name in FAMILIES:
                        if not rx.match(prev):
                            continue
                        t = mod.in_target(start)
                        if not t:
                            continue
                        dec = decode_gap(rs, bm, mod, term, start, end, t[1])
                        if dec:
                            out.append(f"    @ gap-filled script (unreferenced) 0x{start:08X}, {name}")
                            out += dec
                            got_b += n
                            got_n += 1
                            done = True
                        break
            if not done:
                out.append(l)
            if s and not s.startswith("@"):
                prev = s
        if got_n and not os.environ.get("DRY"):
            path.write_text("\n".join(out), encoding="utf-8", newline="\n")
        print(f"{seg}: {got_n} gaps, {got_b} bytes")
        total_b += got_b
        total_n += got_n
    print(f"total: {total_n} gaps, {total_b} bytes")


if __name__ == "__main__":
    main()
