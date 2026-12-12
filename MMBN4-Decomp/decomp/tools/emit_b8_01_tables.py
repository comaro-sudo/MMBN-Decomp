#!/usr/bin/env python3
"""Decode 14 verified engine & battle tables in code_00, code_01, and code_02 (1,034 B).

code_00:
  0x080007B0  gDmaChannelRegs         (4 x u32 GBA DMA0..3 I/O register bases, 16 B)
  0x080008B0  gDmaQueueModeControl    (3 x u32 DMA queue mode control words, 12 B)
  0x08000A6C  gBcdPowersOfTen         (8 x u32 powers of 10, 32 B)
  0x08000C00  gBcdTimeDivisors        (8 x u32 HH:MM:SS:CC divisors, 32 B)
  0x08002134  gTileAnimFrameStrides   (6 x u32 frame entry strides, 24 B)
  0x08002778  White/Black flash pals  (2 x 16-color RGB555 palettes, 64 B)
  0x08003114  gObjectStrideTable      (6 x u32 object pool struct strides, 24 B)
  0x08004780  gDebugPrintDecDivisors  (10 x u32 decimal divisors, 40 B)
  0x080047BC  gDebugPrintHexDivisors  (8 x u32 hex divisors, 32 B)
  0x08009218  BN4_PANEL_SIDES         (5 x 8 initial battle grid ownership, 40 B)
  0x0800A3A8  BN4_PANEL_FLAGS_OF      (12 x u32 panel type flags 0..11, 48 B)
code_01:
  0x08017F98  BN4_STATS_SPRITES       (16 x u16 DoubleSoul/form sprite IDs, 32 B)
  0x080185E0  BN4_BARRIER_KINDS       (8 x 6B barrier/aura specs, 48 B)
code_02:
  0x08022660  Chip library order      (295 x u16 chip ID order table, 590 B)

Every table is verified identical between US Red Sun and Blue Moon at SEG_BM_DELTA.
Idempotent. Run from decomp/: python3 tools/emit_b8_01_tables.py
"""
from pathlib import Path
import re
import struct

DECOMP = Path(__file__).resolve().parents[1]
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
texts = {}
delta = {}


def seg(name: str) -> str:
    if name not in texts:
        t = (DECOMP / f"asm/{name}.s").read_text(encoding="utf-8")
        texts[name] = t
        delta[name] = int(re.search(r"\.set SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", t).group(1), 16)
    return texts[name]


def same(name: str, off: int, n: int) -> bool:
    seg(name)
    return rs[off:off + n] == bm[off + delta[name]:off + delta[name] + n]


def incrom(off: int, n: int) -> str:
    return f"    incrom 0x{off:X}, 0x{n:X}\n"


def u(fmt: str, off: int):
    return struct.unpack_from("<" + fmt, rs, off)


def replace(name: str, old: str, new: list[str], marker: str) -> None:
    t = seg(name)
    if marker in t and old not in t:
        print(f"{name}: {marker} already done")
        return
    assert t.count(old) == 1, (name, old.strip())
    texts[name] = t.replace(old, "\n".join(new) + "\n", 1)
    print(f"{name}: {marker}")


def main() -> None:
    # ---- code_00
    assert same("code_00", 0x7B0, 0x10)
    out = ["    @ b8-01: GBA DMA0..DMA3 register base addresses"]
    out += [f"    dma_reg_base 0x{v:08X}   @ DMA{i}" for i, v in enumerate(u("4I", 0x7B0))]
    replace("code_00", incrom(0x7B0, 0x10), out, "b8-01: GBA DMA0..DMA3")

    assert same("code_00", 0x8B0, 0xC)
    out = ["    @ b8-01: DMA queue mode control words (modes 0..2)"]
    out += [f"    dma_ctrl_word 0x{v:08X}   @ mode {i}" for i, v in enumerate(u("3I", 0x8B0))]
    replace("code_00", incrom(0x8B0, 0xC), out, "b8-01: DMA queue mode control")

    assert same("code_00", 0xA6C, 0x20)
    out = ["    @ b8-01: BCD powers of ten (10^7..10^0)"]
    out += [f"    bcd_divisor {v}   @ 0x{v:X}" for v in u("8I", 0xA6C)]
    replace("code_00", incrom(0xA6C, 0x20), out, "b8-01: BCD powers of ten")

    assert same("code_00", 0xC00, 0x20)
    out = ["    @ b8-01: BCD time divisors (10h, 1h, 10m, 1m, 10s, 1s, 10, 1)"]
    out += [f"    bcd_divisor {v}   @ 0x{v:X}" for v in u("8I", 0xC00)]
    replace("code_00", incrom(0xC00, 0x20), out, "b8-01: BCD time divisors")

    assert same("code_00", 0x2134, 0x18)
    out = ["    @ b8-01: TileAnim frame entry strides (handler types 0..5)"]
    out += [f"    stride_word 0x{v:X}   @ type {i}" for i, v in enumerate(u("6I", 0x2134))]
    replace("code_00", incrom(0x2134, 0x18), out, "b8-01: TileAnim frame entry strides")

    assert same("code_00", 0x2778, 0x40)
    wpal = u("16H", 0x2778)
    bpal = u("16H", 0x2798)
    assert wpal == (0,) + (0x7FFF,) * 15 and bpal == (0,) * 16
    out = [
        "    @ b8-01: RGB555 white-flash and black-flash 16-color palettes",
        "    .2byte 0x0000",
        "    .fill 15, 2, 0x7FFF   @ white flash colors 1..15",
        "    .fill 16, 2, 0x0000   @ black flash colors 0..15",
    ]
    replace("code_00", incrom(0x2778, 0x40), out, "b8-01: RGB555 white-flash")

    assert same("code_00", 0x3114, 0x18)
    out = ["    @ b8-01: object pool struct strides (kinds 0..5)"]
    out += [f"    stride_word 0x{v:X}   @ kind {i}" for i, v in enumerate(u("6I", 0x3114))]
    replace("code_00", incrom(0x3114, 0x18), out, "b8-01: object pool struct strides")

    assert same("code_00", 0x4780, 0x28)
    out = ["    @ b8-01: debug print decimal divisors (10^9..10^0)"]
    out += [f"    bcd_divisor {v}   @ 0x{v:X}" for v in u("10I", 0x4780)]
    replace("code_00", incrom(0x4780, 0x28), out, "b8-01: debug print decimal divisors")

    assert same("code_00", 0x47BC, 0x20)
    out = ["    @ b8-01: debug print hex divisors (16^7..16^0)"]
    out += [f"    bcd_divisor 0x{v:08X}" for v in u("8I", 0x47BC)]
    replace("code_00", incrom(0x47BC, 0x20), out, "b8-01: debug print hex divisors")

    assert same("code_00", 0x9218, 0x28)
    out = ["    @ b8-01: BN4_PANEL_SIDES (5x8 initial battle grid ownership)"]
    for r in range(5):
        row = ", ".join(str(b) for b in rs[0x9218 + 8 * r:0x9218 + 8 * (r + 1)])
        out.append(f"    panel_side_row {row}   @ row {r}")
    replace("code_00", incrom(0x9218, 0x28), out, "b8-01: BN4_PANEL_SIDES")

    assert same("code_00", 0xA3A8, 0x30)
    pnames = [
        "None", "Broken", "Normal", "Cracked", "Poison", "Metal",
        "Grass", "Ice", "Lava", "Holy", "Sand", "DarkHole",
    ]
    out = ["    @ b8-01: BN4_PANEL_FLAGS_OF (12 panel type bitmasks)"]
    for i, v in enumerate(u("12I", 0xA3A8)):
        out.append(f"    panel_flags_entry 0x{v:08X}   @ {i}: {pnames[i]}")
    replace("code_00", incrom(0xA3A8, 0x30), out, "b8-01: BN4_PANEL_FLAGS_OF")

    # ---- code_01
    assert same("code_01", 0x17F98, 0x20)
    out = ["    @ b8-01: BN4_STATS_SPRITES (16 form/DoubleSoul sprite sub-IDs)"]
    out += [f"    form_sprite_entry 0x{v:04X}   @ form {i}" for i, v in enumerate(u("16H", 0x17F98))]
    replace("code_01", incrom(0x17F98, 0x20), out, "b8-01: BN4_STATS_SPRITES")

    assert same("code_01", 0x185E0, 0x30)
    bnames = [
        "None", "Barrier", "Barrier100", "Barrier200",
        "Barrier150", "BubbleWrap", "LifeAura", "BassAura300",
    ]
    out = ["    @ b8-01: BN4_BARRIER_KINDS (8 x {hp, aura_thresh, duration_frames})"]
    for i in range(8):
        hp, thresh, dur = u("3H", 0x185E0 + 6 * i)
        out.append(f"    barrier_kind {hp}, {thresh}, 0x{dur:04X}   @ {i}: {bnames[i]}")
    replace("code_01", incrom(0x185E0, 0x30), out, "b8-01: BN4_BARRIER_KINDS")

    # ---- code_02
    assert same("code_02", 0x22660, 0x24E)
    vals = u("295H", 0x22660)
    out = ["    @ b8-01: chip library ID order table (295 x u16)"]
    for i in range(0, len(vals) - (len(vals) % 8), 8):
        chunk = ", ".join(str(x) for x in vals[i:i + 8])
        out.append(f"    chip_order_row {chunk}")
    rem = vals[len(vals) - (len(vals) % 8):]
    if rem:
        out.append("    .2byte " + ", ".join(str(x) for x in rem))
    replace("code_02", incrom(0x22660, 0x24E), out, "b8-01: chip library ID order")

    for name, text in texts.items():
        (DECOMP / f"asm/{name}.s").write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
