#!/usr/bin/env python3
"""Emit BN4_ENCOUNTER_CHANCE and BN4_ENCOUNTER_RATES (code_01, RS = BM) in place of their incroms.

docs/re/encounter-rates.md. BN4_ENCOUNTER_CHECK (sub_080F5370) runs every 0x40 units of [state+0x26]:
  class = BN4_ENCOUNTER_RATES[(group - 0x80) * 16 + map]   (7 = no encounters, 0 most frequent ... 6 least)
  row   = min(counter >> 6, 16)
  a battle when (GetRNG() & 0x1F) < BN4_ENCOUNTER_CHANCE[row * 8 + class]   (chance = value / 32)
- BN4_ENCOUNTER_CHANCE (0x08018960): 17 rows x 8 bytes (classes 0-7).
- BN4_ENCOUNTER_RATES (0x080189E8): 22 net groups (0x80-0x95) x 16 maps.
Plain .byte rows with comments; content checked equal in both ROMs.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_encounters.py
"""
from pathlib import Path

DECOMP = Path(__file__).resolve().parents[1]
BLOCKS = [  # (rs offset, size, row width, row label)
    (0x18960, 0x88, 8, lambda r: f"row {r} (counter >> 6)"),
    (0x189E8, 0x160, 16, lambda r: f"group 0x{0x80 + r:02X}, maps 0-15"),
]


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_01.s"
    text = path.read_text(encoding="utf-8")
    for off, size, w, lab in BLOCKS:
        line = f"    incrom 0x{off:X}, 0x{size:X}\n"
        assert text.count(line) == 1, line
        assert rs[off:off + size] == bm[off:off + size], hex(off)
        rows = [f"    .byte " + ", ".join(f"{b:>2}" for b in rs[off + r * w:off + (r + 1) * w]) + f"   @ {lab(r)}"
                for r in range(size // w)]
        text = text.replace(line, "\n".join(rows) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print("code_01: BN4_ENCOUNTER_CHANCE (17 x 8) and BN4_ENCOUNTER_RATES (22 x 16)")


if __name__ == "__main__":
    main()
