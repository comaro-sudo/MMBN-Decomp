#!/usr/bin/env python3
"""Batch-8 task 4: decode small incrom fragments of code_04..code_04d (RS 0x08054354-0x0806A574).

Families:
  * map-object argument rows: a 16-byte row per map (RS 0x0805446C.., 0x080593F4.., 0x0805D7BC.., 0x08062B88..),
    read by sub_0802A28C through the group tables dat_08029C7C/dat_08029D6C: row[slot] is the argument passed
    to BN4_START_CUTSCENE for map object 0xF0+slot, 0xFF = none. The first row byte was mis-decoded as ms_end.
  * script tails: the bytes after a script terminator (npc_call/npc_hide/npc_end/npc_stop/npc_jump, ms_end,
    csc_end/csc_jump), decoded with the family's own format_instr; accepted only when every op is valid, the
    decode ends on a terminator exactly at the end of the gap, optionally followed by zero bytes that pad the
    next table to a word boundary (emitted with .fill). Same rule as emit_script_gaps, which refuses the pad
    and the .if VERSION_BM copies.
Every replaced incrom is asserted; RS == BM at the segment delta. No-op when run again.
Macros: include/b8_04.inc. Claude, 2026-12-13. Run from decomp/: python3 tools/emit_b8_04.py
"""
from pathlib import Path
import re
import sys

DECOMP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(DECOMP / "tools"))
import emit_cutscene_scripts as csc  # noqa: E402
import emit_map_scripts as ms  # noqa: E402
import emit_npc_scripts as npc  # noqa: E402

B = 0x08000000
LO, HI = 0x54354, 0x6A574
RS = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
BM = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
SEGS = ["code_04", "code_04b", "code_04c", "code_04d"]
TEXT = {s: (DECOMP / f"asm/{s}.s").read_text(encoding="utf-8") for s in SEGS}
ALLTEXT = {p.stem: p.read_text(encoding="utf-8") for p in (DECOMP / "asm").glob("*.s")}
DELTA = {s: int(re.search(r"\.set SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", t).group(1), 16) for s, t in TEXT.items()}
INC = re.compile(r"^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)\s*$")


def is_term(mod, a):
    if mod is npc:
        op = RS[a - B]
        return op in npc.NPC_SPEC and npc.NPC_SPEC[op][3]
    i = mod.decode_one(RS, a)
    return bool(i and i[4])


FAMILIES = [
    (re.compile(r"^csc_(end|end_alt|jump|thread_end)\b"), csc),
    (re.compile(r"^ms_end\b"), ms),
    (re.compile(r"^npc_(call|call_ex|hide|jump|end|stop)\b"), npc),
]


def defined(label):
    return any(re.search(rf"^{label}:", t, re.M) for t in ALLTEXT.values())


def decode_tail(mod, start, end, d):
    out, p, body, last_term = [], start, 0, False
    while p < end:
        if last_term:
            # only zero padding may follow the final terminator
            if all(RS[x - B] == 0 for x in range(p, end)) and (end - p) < 4 and end % 4 == 0 and body:
                out.append(f"    .fill {end - p}, 1, 0   @ pad to word")
                return out
        r = mod.format_instr(RS, BM, p, d)
        if not r:
            return None
        sz, line = r
        if p + sz > end:
            return None
        out.append(line)
        t = is_term(mod, p)
        if not t:
            body += 1
        last_term = t
        p += sz
    if not last_term:
        return None
    return out if sum(1 for l in out if not l.lstrip().startswith(".fill")) >= 2 else None


def row_ok(a, d):
    r = RS[a - B:a - B + 16]
    if r != BM[a - B + d:a - B + d + 16] or r[0] != 0:
        return False
    seen = False
    for v in r[1:]:
        if v == 0xFF:
            seen = True
        elif seen or v > 0x7F:
            return False
    return True


def main():
    total = 0
    done = {"rows": 0, "tails": 0}
    for seg in SEGS:
        d = DELTA[seg]
        L = TEXT[seg].split("\n")
        out = []
        i = 0
        prev = ""
        while i < len(L):
            l = L[i]
            # --- 16-byte rows: "@ map script A..B / ms_end / incrom B,0xF"
            m = re.match(r"^    @ map script 0x([0-9A-F]{8})\.\.0x([0-9A-F]{8})$", l)
            if (m and i + 2 < len(L) and L[i + 1].strip() == "ms_end"):
                mi = INC.match(L[i + 2])
                a = int(m.group(1), 16)
                if mi and int(mi.group(1), 16) == a - B + 1 and int(mi.group(2), 16) == 15 and LO <= a - B <= HI \
                        and row_ok(a, d):
                    lab = f"dat_{a:08X}"
                    if lab not in "\n".join(out[-3:]) and not defined(lab):
                        out += [f"    .global {lab}", f"{lab}:"]
                    vals = ", ".join(f"0x{v:02X}" for v in RS[a - B:a - B + 16] if v != 0xFF)
                    out.append(f"    map_obj_row {vals}")
                    done["rows"] += 15
                    total += 15
                    i += 3
                    continue
            mi = INC.match(l)
            if mi:
                off, n = int(mi.group(1), 16), int(mi.group(2), 16)
                if LO <= off <= HI and n >= 8:
                    for rx, mod in FAMILIES:
                        if rx.match(prev) and mod.in_target(B + off):
                            dec = decode_tail(mod, B + off, B + off + n, d)
                            if dec:
                                out.append(f"    @ script tail 0x{B + off:08X}")
                                out += dec
                                done["tails"] += n
                                total += n
                                i += 1
                                break
                    else:
                        out.append(l)
                        i += 1
                        continue
                    continue
            out.append(l)
            s = l.strip()
            if s and not s.startswith("@"):
                prev = s
            i += 1
        TEXT[seg] = "\n".join(out)
    for s, t in TEXT.items():
        p = DECOMP / f"asm/{s}.s"
        if p.read_text(encoding="utf-8") != t:
            p.write_text(t, encoding="utf-8", newline="\n")
    print(f"b8-04: {total} bytes decoded", done)


if __name__ == "__main__":
    main()
