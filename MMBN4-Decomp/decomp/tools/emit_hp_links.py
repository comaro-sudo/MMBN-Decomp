#!/usr/bin/env python3
"""Emit BN4_HP_LINKS (code_04d RS 0x0806E790, BM +0xC) in place of its incrom.

The homepage maps (group 0x88) set up their link destinations from BN4_HP_LINK_LISTS (dat_0806E770, one
pointer per homepage map): sub_0806FA4C stores list[map id] at [[sl+0x14]+0x14]. The lists hold 16-byte
records {u8 group, u8 map, u8 kind, u8 facing, s32 x, y, z (16.16)}: kind 0x08 is a destination with a
position, kind 0x10 a transition with none. Lan's HP has 9 records, the other seven homepages 3 each
(30 in all); list lengths come from the pointer table. The block's last 8 bytes (dat_0806E970, read
elsewhere) stay incrom.
Content RS == BM. Macro: include/data_macros.inc (hp_link).
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_hp_links.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
BASE = 0x08000000
SEG, OFF, SIZE, DELTA = "code_04d", 0x6E790, 0x1E8, 0xC
PTRS, COUNT = 0x6E770, 8
REST = 8


def fx(v: int) -> str:
    return f"({v >> 16} << 16)" if v & 0xFFFF == 0 else f"0x{v & 0xFFFFFFFF:08X}"


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / f"asm/{SEG}.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    # a full regen.sh decodes the block's last 8 bytes as an animation, shrinking the incrom
    short = f"    incrom 0x{OFF:X}, 0x{SIZE - REST:X}\n    anim_hdr 0x03002B90, 0x20\n"
    anim = text.count(line) == 0 and text.count(short) == 1
    if anim:
        line = short
    assert text.count(line) == 1, line
    assert rs[OFF:OFF + SIZE] == bm[OFF + DELTA:OFF + DELTA + SIZE], "RS and BM differ"
    starts = [struct.unpack_from("<I", rs, PTRS + 4 * i)[0] - BASE for i in range(COUNT)]
    assert starts[0] == OFF and starts == sorted(starts)
    end = OFF + SIZE - REST
    out = []
    for p in range(OFF, end, 16):
        if p in starts:
            k = starts.index(p)
            out += [f"    .global dat_{BASE + p:08X}", f"dat_{BASE + p:08X}:   @ homepage (88,{k:02X})"]
        g, m, kind, face, x, y, z = struct.unpack_from("<BBBBiii", rs, p)
        assert kind in (0x08, 0x10), hex(p)
        out.append(f"    hp_link 0x{g:02X}, 0x{m:02X}, 0x{kind:02X}, {face}, {fx(x)}, {fx(y)}, {fx(z)}")
    out += [f"    .global dat_{BASE + end:08X}", f"dat_{BASE + end:08X}:"]
    out.append("    anim_hdr 0x03002B90, 0x20" if anim else f"    incrom 0x{end:X}, 0x{REST:X}")
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"{SEG} 0x{BASE + OFF:08X}: {(end - OFF) // 16} homepage links in {COUNT} lists")


if __name__ == "__main__":
    main()
