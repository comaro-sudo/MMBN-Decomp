#!/usr/bin/env python3
"""Audit a .bps for copied ROM data (release checklist section 1).

    python patch/tools/bps_audit.py build/release/bn4_rs_overhaul.bps build/release/bn4_bm_overhaul.bps

A BPS patch rebuilds the target from four actions: SourceRead and SourceCopy refer to the player's own ROM by
offset (no bytes stored), TargetCopy repeats bytes already written, and only TargetRead stores literal bytes in
the patch. This prints the byte count of each action, then looks for any literal run that also occurs in either
US ROM (roms/bn4_rs_us.gba, roms/bn4_bm_us.gba), i.e. ROM data stored verbatim in the patch. Windows of 16
bytes are compared; windows made of at most two distinct byte values (padding, fills) are ignored.
Exit status 1 if such a run is found.
"""
from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
WINDOW = 16


def number(d: bytes, p: int) -> tuple:
    v, s = 0, 1
    while True:
        x = d[p]
        p += 1
        v += (x & 0x7F) * s
        if x & 0x80:
            return v, p
        s <<= 7
        v += s


def parse(path: Path) -> tuple:
    """(bytes per action, [(target offset, literal bytes)]) of a BPS file."""
    d = path.read_bytes()
    if d[:4] != b"BPS1":
        sys.exit(f"{path}: not a BPS file")
    p = 4
    _, p = number(d, p)
    _, p = number(d, p)
    meta, p = number(d, p)
    p += meta
    end, out = len(d) - 12, 0
    counts = [0, 0, 0, 0]
    literals = []
    while p < end:
        x, p = number(d, p)
        action, n = x & 3, (x >> 2) + 1
        if action == 1:
            literals.append((out, d[p:p + n]))
            p += n
        elif action in (2, 3):
            _, p = number(d, p)
        counts[action] += n
        out += n
    return counts, literals


def main() -> None:
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    roms = [(ROOT / "roms" / f).read_bytes() for f in ("bn4_rs_us.gba", "bn4_bm_us.gba")]
    bad = False
    for f in sys.argv[1:]:
        counts, literals = parse(Path(f))
        hits = []
        for out, lit in literals:
            for i in range(len(lit) - WINDOW + 1):
                w = lit[i:i + WINDOW]
                if len(set(w)) > 2 and any(w in r for r in roms):
                    hits.append(f"0x{0x08000000 + out + i:08X}")
                    break
        print(f"{Path(f).name}: SourceRead {counts[0]}, literal {counts[1]}, SourceCopy {counts[2]} (by reference), "
              f"TargetCopy {counts[3]}; literal runs found in a US ROM: {len(hits)}"
              + (f" at {', '.join(hits[:10])}" if hits else ""))
        bad |= bool(hits)
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
