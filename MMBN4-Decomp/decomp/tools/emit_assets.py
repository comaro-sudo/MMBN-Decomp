#!/usr/bin/env python3
"""Python fallback for `mmbn-emit emit_assets` (MMBN_PY_TOOLS=1)."""
from __future__ import annotations

import re
import tomllib
from pathlib import Path

DECOMP = Path(__file__).resolve().parents[1]
INC_RE = re.compile(r"^(\s*)incrom\s+0x([0-9A-Fa-f]+)\s*,\s*0x([0-9A-Fa-f]+)\b")
ROUNDTRIP_KINDS = {"bg_tilemap", "tiles_4bpp", "palette", "text"}


def main() -> None:
    man_path = DECOMP / "assets" / "manifest.toml"
    if not man_path.exists():
        return
    data = tomllib.loads(man_path.read_text())
    by_seg: dict[str, dict[tuple[int, int], tuple[str, str]]] = {}
    for entry in data.get("asset", []):
        if entry.get("version") is not None:
            continue
        kind = entry.get("kind", "")
        if kind not in ROUNDTRIP_KINDS:
            continue
        seg = entry.get("segment", "")
        if not seg:
            continue
        by_seg.setdefault(seg, {})[(int(entry["offset"]), int(entry["size"]))] = (
            entry["name"],
            kind,
        )

    total = 0
    for seg in sorted(by_seg):
        path = DECOMP / "asm" / f"{seg}.s"
        if not path.exists():
            continue
        lines = path.read_text().splitlines()
        changed = False
        out = []
        for line in lines:
            m = INC_RE.match(line)
            if m:
                key = (int(m.group(2), 16), int(m.group(3), 16))
                hit = by_seg[seg].get(key)
                if hit:
                    out.append(f'{m.group(1)}.incbin "{hit[0]}.bin"   @ asset {hit[1]} 0x{key[1]:x}')
                    changed = True
                    total += 1
                    continue
            out.append(line)
        if changed:
            path.write_text("\n".join(out) + "\n", encoding="utf-8", newline="\n")
    print(f"emit_assets: replaced {total} incrom line(s) with extracted .incbin")


if __name__ == "__main__":
    main()
