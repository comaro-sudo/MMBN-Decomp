#!/usr/bin/env python3
"""Emit BN4_FIRE_EVENT_PARAMS (code_06 RS 0x080A45AC, BM +0xC, 17 x 32 B) as fire_param records.

docs/re/code06-tables.md (block 2) and docs/tests/fire-event.md: one record per fire cluster (group 0-16)
of the FireBstr event. The decoder read the first 10 bytes as a cutscene line (`csc_ptr2 ...; csc_end`);
this tool replaces that pair and the incrom after it, checking the bytes. Content RS == BM.
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_fire_params.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
OFF, DELTA, N = 0xA45AC, 0xC, 17
OLD = """    @ cutscene script 0x080A45AC..0x080A45B6
    csc_ptr2 0x2E, 0x01071D74, 0x00FFFF00
    csc_end
    incrom 0xA45B6, 0x216
"""


def fx(v: int) -> str:
    return f"({v >> 16} << 16)" if v & 0xFFFF == 0 else f"0x{v & 0xFFFFFFFF:08X}"


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_06.s"
    text = path.read_text(encoding="utf-8")
    if text.count(OLD) != 1:
        print("code_06: BN4_FIRE_EVENT_PARAMS not in its old form, skipped")
        return
    assert rs[OFF:OFF + 32 * N] == bm[OFF + DELTA:OFF + DELTA + 32 * N]
    out = []
    for i in range(N):
        b = struct.unpack_from("<6BH6i", rs, OFF + 32 * i)
        out.append("    fire_param " + ", ".join(f"0x{v:02X}" for v in b[:6]) + f", 0x{b[6]:04X}, "
                   + ", ".join(fx(v) for v in b[7:]) + f"   @ group {i}")
    text = text.replace(OLD, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"code_06 0x080A45AC: {N} fire-event parameter records")


if __name__ == "__main__":
    main()
