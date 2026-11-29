#!/usr/bin/env python3
"""Emit the per-map warp-record lists of the map groups in place of their incrom lines.

Each map group's setup routine (the BN4_MAP_ENTERS entries) stores table[map id] at [[sl+0x14]+0x14]; the
tables (ROOTS) are one pointer per map to a list of 16-byte warp records {u8 group, u8 map, u8 flags,
u8 facing, s32 x, y, z (16.16)} (docs/re/code05-tables.md). ScriptCmd_startWarp copies record n and warps.
List lengths come from the pointers; the last list runs while the records stay plausible.

The lists are referenced from the pointer tables, so the map-script emitter decodes the 0x00 that opens
many of them as a one-byte `ms_end`. This tool takes over the lines covering each span only when they are
`@ map script` comments, `ms_end`, labels and incroms of exactly the span's bytes; an incrom that runs
past the span keeps its tail as incrom. Records are checked against both ROMs (BM = RS + segment delta).
Root 0x0805CF5C (code_04b) differs between versions and is left alone. BN4_HP_LINKS (0x0806E770) has its
own tool (emit_hp_links.py). Safe to run again: a root whose span is no longer incrom is skipped.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_warps.py
"""
from pathlib import Path
import re
import struct

DECOMP = Path(__file__).resolve().parents[1]
BASE = 0x08000000
ROOTS = [0x08054180, 0x08056D6C, 0x08059124, 0x080623A4, 0x0806765C, 0x080691B4, 0x0806A09C, 0x0806D5A4,
         0x08070DD8, 0x08073884, 0x08075518, 0x08076E80, 0x08079424, 0x0807C7E0, 0x0807F38C, 0x080820B0]


def fx(v: int) -> str:
    return f"({v >> 16} << 16)" if v & 0xFFFF == 0 else f"0x{v & 0xFFFFFFFF:08X}"


def plausible(rs: bytes, o: int) -> bool:
    g, m, fl, fc = rs[o:o + 4]
    return (g <= 5 or 0x80 <= g <= 0x95) and m < 0x20 and fc < 8


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    segs = {p: p.read_text(encoding="utf-8") for p in sorted((DECOMP / "asm").glob("code_0*.s"))}
    done = 0
    for root in ROOTS:
        ptrs = []
        while len(ptrs) < 16:
            v = struct.unpack_from("<I", rs, root - BASE + 4 * len(ptrs))[0]
            if not (BASE <= v < BASE + 0x800000) or v - BASE <= root - BASE:
                break
            ptrs.append(v - BASE)
        starts = sorted(set(ptrs))
        end = starts[-1]
        while end - starts[-1] < 16 * 40 and plausible(rs, end):
            end += 16
        span = (starts[0], end)
        # the segment holding the span, and its BM delta
        path = next((p for p, t in segs.items() if re.search(rf"\.(?:4byte|word) dat_{BASE + starts[0]:08X}(?![0-9A-F])", t)), None)
        if path is None:
            print(f"0x{root:08X}: pointer table not found, skipped"); continue
        text = segs[path]
        delta = int(re.search(r"\.set SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", text).group(1), 16)
        if rs[span[0]:span[1]] != bm[span[0] + delta:span[1] + delta]:
            print(f"0x{root:08X}: RS and BM differ, skipped"); continue
        lines = text.split("\n")
        # first line of the span: a comment/label/ms_end/incrom at span[0]
        first = None
        for i, l in enumerate(lines):
            s = l.strip()
            if s.startswith(f"@ map script 0x{BASE + span[0]:08X}..") or s == f"dat_{BASE + span[0]:08X}:" \
                    or s.startswith(f"incrom 0x{span[0]:X},"):
                first = i
                break
        if first is None:
            print(f"0x{root:08X}: span start not found (already emitted?), skipped"); continue
        while first > 0 and lines[first - 1].strip() == f".global dat_{BASE + span[0]:08X}":
            first -= 1
        addr, i, tail = span[0], first, None
        ok = True
        while addr < span[1]:
            s = lines[i].strip()
            if s.startswith("@ map script") or s.startswith(".global dat_") or re.fullmatch(r"dat_[0-9A-F]{8}:(\s*@.*)?", s):
                pass
            elif s == "ms_end":
                ok = ok and rs[addr] == 0
                addr += 1
            else:
                m = re.fullmatch(r"incrom 0x([0-9A-F]+), 0x([0-9A-F]+)", s)
                if not m or int(m.group(1), 16) != addr:
                    ok = False
                    break
                n = int(m.group(2), 16)
                if addr + n > span[1]:
                    tail = (span[1], addr + n - span[1])
                addr += n
            i += 1
        if not ok or addr < span[1]:
            print(f"0x{root:08X}: span lines are not plain incrom/ms_end, skipped"); continue
        out = []
        for o in range(span[0], span[1], 16):
            if o in starts:
                out += [f"    .global dat_{BASE + o:08X}", f"dat_{BASE + o:08X}:"]
            g, m, fl, fc, x, y, z = struct.unpack_from("<BBBBiii", rs, o)
            out.append(f"    warp 0x{g:02X}, 0x{m:02X}, 0x{fl:02X}, {fc}, {fx(x)}, {fx(y)}, {fx(z)}")
        if tail:
            out.append(f"    incrom 0x{tail[0]:X}, 0x{tail[1]:X}")
        lines[first:i] = out
        segs[path] = "\n".join(lines)
        done += 1
        print(f"{path.stem} 0x{root:08X}: {len(starts)} lists, {(span[1] - span[0]) // 16} warp records")
    for p, t in segs.items():
        p.write_text(t, encoding="utf-8", newline="\n")
    print(f"{done} warp tables emitted")


if __name__ == "__main__":
    main()
