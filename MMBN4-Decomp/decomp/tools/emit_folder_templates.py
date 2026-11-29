#!/usr/bin/env python3
"""Emit the two battle-folder templates (code_01 RS = BM 0x08018F10, 2 x 0xE0 B) in place of their incrom.

docs/re/ds-tail.md: the layout of the per-side 0xE0 structure at RAM 0x020358B0 (read by code_00
0x0800E910-0x0800EB84): +0x00 33 u16 chip ids, +0x42 u16, +0x44 7 u16, +0x52 u16, +0x54 u32 count,
+0x58 8 records of 16 bytes, +0xD8 the words 0x01234567 0x89ABCDEF. Nothing in the ROM points at these two
copies (an unused template, tentative). Plain .hword/.word lines with field comments; RS == BM checked.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_folder_templates.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
OFF, SIZE = 0x18F10, 0x1C0


def block(d: bytes) -> list:
    h = lambda o, n: ", ".join(f"0x{v:04X}" for v in struct.unpack_from(f"<{n}H", d, o))
    out = []
    for i in range(0, 33, 11):
        out.append(f"    .hword {h(2 * i, 11)}" + ("   @ +0x00: 33 chip ids" if i == 0 else ""))
    out.append(f"    .hword {h(0x42, 1)}   @ +0x42")
    out.append(f"    .hword {h(0x44, 7)}   @ +0x44")
    out.append(f"    .hword {h(0x52, 1)}   @ +0x52")
    out.append(f"    .word 0x{struct.unpack_from('<I', d, 0x54)[0]:X}   @ +0x54: count")
    for r in range(8):
        out.append(f"    .hword {h(0x58 + 16 * r, 6)}")
        out.append(f"    .word 0x{struct.unpack_from('<I', d, 0x58 + 16 * r + 12)[0]:X}" + ("   @ +0x58: 8 records of 16 B" if r == 0 else ""))
    a, b = struct.unpack_from("<II", d, 0xD8)
    out.append(f"    .word 0x{a:08X}, 0x{b:08X}   @ +0xD8")
    return out


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_01.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    assert text.count(line) == 1, line
    assert rs[OFF:OFF + SIZE] == bm[OFF:OFF + SIZE]
    out = block(rs[OFF:OFF + 0xE0]) + ["    .global dat_08018FF0", "dat_08018FF0:   @ BN4_BATTLE_FOLDER_TEMPLATE_B"] \
        + block(rs[OFF + 0xE0:OFF + 0x1C0])
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print("code_01 0x08018F10: 2 battle-folder templates")


if __name__ == "__main__":
    main()
