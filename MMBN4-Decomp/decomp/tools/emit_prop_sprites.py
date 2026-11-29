#!/usr/bin/env python3
"""Emit BN4_PROP_SPRITES (code_06 RS 0x080AE050, BM +0xC, 888 B) in place of its incrom.

74 records of 12 bytes, indexed by the object's +4 byte, read by PropSprite_Update (sub_080AE3C8,
object kind 5 type 0, gObjectKind5Types[0]):
  +0 sprite list, +1 sprite id (BN4_SPRITE_LOAD), +2 animation, +3 priority (0xFF: computed from the
  position), +4 u32 sub-OAM mask, +8 palette, +9 palette used while flag 0x117C is set,
  +10 s16 flag: the prop shows only while it is set (negative: always shown).
Content RS == BM. Macro: include/data_macros.inc (prop_sprite).
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_prop_sprites.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
SEG, OFF, SIZE, DELTA = "code_06", 0xAE050, 0x378, 0xC


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / f"asm/{SEG}.s"
    text = path.read_text(encoding="utf-8")
    line = f"    incrom 0x{OFF:X}, 0x{SIZE:X}\n"
    assert text.count(line) == 1, line
    assert SIZE % 12 == 0 and rs[OFF:OFF + SIZE] == bm[OFF + DELTA:OFF + DELTA + SIZE], "RS and BM differ"
    out = []
    for i in range(SIZE // 12):
        lst, spr, anim, prio, mask, pal, pal2, flag = struct.unpack_from("<BBBBIBBh", rs, OFF + 12 * i)
        fl = str(flag) if flag < 0 else f"0x{flag:04X}"
        out.append(f"    prop_sprite {lst}, 0x{spr:02X}, {anim}, 0x{prio:02X}, 0x{mask:X}, {pal}, {pal2}, {fl}   @ {i}")
    text = text.replace(line, "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"{SEG} 0x{0x08000000 + OFF:08X}: {len(out)} prop sprites")


if __name__ == "__main__":
    main()
