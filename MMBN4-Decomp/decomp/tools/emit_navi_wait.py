#!/usr/bin/env python3
"""Emit BN4_NAVI_WAIT (code_00 RS = BM 0x0800C240) and BN4_NAVI_WAIT_FLAT (0x0800C3ED) as byte rows.

docs/re/misc-tables.md (block B): sub_0800C208 returns
  BN4_NAVI_WAIT[obj+4 (0-2)][NaviStats+0x23 (Navi 0-12)][NaviStats+0x25 (0-10)]
or, while event flag (0x11, 0x87) is set, BN4_NAVI_WAIT_FLAT[Navi] (13 bytes, all 4). sub_0800C9BA keeps
the value at AI data +0x88 (probably a delay in frames; tentative). 3 x 13 rows of 11 bytes; the flat
table's 2 trailing bytes stay as written.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_navi_wait.py
"""
from pathlib import Path

DECOMP = Path(__file__).resolve().parents[1]


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_00.s"
    text = path.read_text(encoding="utf-8")
    for off, size in ((0xC240, 0x1AD), (0xC3ED, 0xF)):
        line = f"    incrom 0x{off:X}, 0x{size:X}\n"
        assert text.count(line) == 1, line
        assert rs[off:off + size] == bm[off:off + size]
        d = rs[off:off + size]
        if size == 0x1AD:
            rows = [f"    .byte " + ", ".join(f"{v:>2}" for v in d[r * 11:(r + 1) * 11]) + f"   @ table {r // 13}, Navi {r % 13}"
                    for r in range(39)]
        else:
            rows = ["    .byte " + ", ".join(str(v) for v in d[:13]) + "   @ one value per Navi 0-12",
                    "    .byte " + ", ".join(str(v) for v in d[13:])]
        text = text.replace(line, "\n".join(rows) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print("code_00: BN4_NAVI_WAIT (3 x 13 x 11) and BN4_NAVI_WAIT_FLAT (13)")


if __name__ == "__main__":
    main()
