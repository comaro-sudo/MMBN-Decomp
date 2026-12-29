#!/usr/bin/env python3
"""Report code-region ownership in the generated disassembly.

    python3 tools/coverage.py [rs|bm]

Each code segment is classified into three byte counts:
  - source:    GNU-as source or matching C emitted into asm/
  - extracted: build-time decoded & round-trip-verified typed assets (.incbin)
  - opaque:    remaining raw incrom ranges
"""
from __future__ import annotations

import re
import sys
import tomllib
from pathlib import Path

import merge_bm

DECOMP = Path(__file__).resolve().parents[1]
INCROM_RE = re.compile(r"^\s*incrom\s+0x[0-9A-Fa-f]+\s*,\s*0x([0-9A-Fa-f]+)\b")
ASSET_RE = re.compile(
    r'^\s*\.incbin\s+"[^"]+"\s*@\s*asset\s+(bg_tilemap|tiles_4bpp|palette|text)\s+0x([0-9A-Fa-f]+)\b'
)


def asm_path(version: str, name: str) -> Path:
    """Shared source asm/<seg>.s, or a not-yet-merged BM view asm/bm/<seg>.s."""
    view = DECOMP / "asm" / version / f"{name}.s"
    return view if version != "rs" and view.exists() else DECOMP / "asm" / f"{name}.s"


def scan_bytes(path: Path, version: str) -> tuple[int, int]:
    opaque = 0
    extracted = 0
    for line in merge_bm.active_lines(path.read_text(), version):
        match = INCROM_RE.match(line)
        if match:
            opaque += int(match.group(1), 16)
            continue
        am = ASSET_RE.match(line)
        if am:
            extracted += int(am.group(2), 16)
    return extracted, opaque


def main() -> None:
    version = sys.argv[1] if len(sys.argv) > 1 else "rs"
    if version not in {"rs", "bm"}:
        sys.exit("usage: coverage.py [rs|bm]")
    config = tomllib.loads((DECOMP / "config" / f"segments_{version}.toml").read_text())
    rows = []
    for segment in config["segment"]:
        if segment["kind"] != "code":
            continue
        path = asm_path(version, segment["name"])
        if not path.exists():
            sys.exit(f"missing generated source: {path.relative_to(DECOMP)}")
        total = segment["end"] - segment["start"]
        extracted, opaque = scan_bytes(path, version)
        if extracted + opaque > total:
            sys.exit(
                f"incrom+asset ranges exceed {segment['name']} by {extracted + opaque - total:#x} bytes"
            )
        source = total - extracted - opaque
        rows.append((segment["name"], total, source, extracted, opaque))

    print(f"{version.upper()} code ownership (source / extracted / opaque)")
    print(f"{'segment':<12} {'total':>10} {'source':>10} {'extracted':>10} {'opaque':>10} {'cov %':>8}")
    for name, total, source, extracted, opaque in rows:
        cov = (source + extracted) / total * 100.0
        print(f"{name:<12} {total:10d} {source:10d} {extracted:10d} {opaque:10d} {cov:7.1f}%")
    total = sum(row[1] for row in rows)
    source = sum(row[2] for row in rows)
    extracted = sum(row[3] for row in rows)
    opaque = sum(row[4] for row in rows)
    cov = (source + extracted) / total * 100.0
    print(f"{'TOTAL':<12} {total:10d} {source:10d} {extracted:10d} {opaque:10d} {cov:7.1f}%")


if __name__ == "__main__":
    main()
