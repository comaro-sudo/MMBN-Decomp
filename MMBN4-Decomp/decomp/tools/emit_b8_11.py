#!/usr/bin/env python3
"""Batch 8 task 11: small typed tables in code_08 / code_09 (RS 0x080D340C..0x08103E64), replacing their incrom lines.

Families (all found from the literal-pool reader of each block):
  wpair  8-byte word pairs loaded as ldr r2,[p]; ldr r3,[p,#4] (offset / flag pairs for the spawn helpers)
  u32_tab / u16_tab / u8_tab / s8_tab  arrays indexed by a register (ldr / ldrh / ldrb / ldrsb)
  byte3 / byte4 / byte6 / byte8 / sprec8 / rec_bbh  byte records reached through [r5,#0x60] or [r7,#n]
  dma3   {src, dst, ctrl} triples read with ldm
Kinds are tentative where the reader only shows the access width. Skipped: code stubs, blocks without a reader.
Words that differ between RS and BM must be ROM pointers and become dat_ labels.
Macros: include/b8_11.inc. Claude, 2026-12-13. Run from decomp/: python3 tools/emit_b8_11.py
"""
from pathlib import Path
import re
import struct

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
DELTA = 0xC
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()

SPEC = {
    0x080d340c: ("u32", 12),
    0x080d341c: ("u32", 12),
    0x080d3be4: ("u32", 16),
    0x080d3c00: ("u16", 8),
    0x080d4254: ("u32", 8),
    0x080d47a0: ("u32", 8),
    0x080d49e8: ("u8", 36),
    0x080d4bcc: ("u32", 16),
    0x080d4cc0: ("u32", 24),
    0x080d4e6c: ("u32", 8),
    0x080d4f10: ("pair", 16),
    0x080d51a0: ("u32", 8),
    0x080d53ac: ("pair", 8),
    0x080d5880: ("u16", 20),
    0x080d5c20: ("s8", 16),
    0x080d5f60: ("pair", 16),
    0x080d5f70: ("pair", 16),
    0x080d6400: ("u32", 8),
    0x080d6480: ("rec_bbh", 8),
    0x080d66e8: ("pair", 16),
    0x080d689c: ("u32", 16),
    0x080d6bbc: ("pair", 16),
    0x080d6e64: ("u32", 8),
    0x080d70cc: ("pair", 16),
    0x080d7250: ("pair", 16),
    0x080d77e0: ("pair", 16),
    0x080d78c4: ("pair", 16),
    0x080d7ed8: ("pair", 16),
    0x080d7f60: ("pair", 16),
    0x080d8050: ("pair", 16),
    0x080d82e8: ("sprec8", 16),
    0x080d84fc: ("u32", 8),
    0x080d8544: ("pair", 16),
    0x080d8580: ("byte6", 42),
    0x080d8928: ("u8", 8),
    0x080d89c0: ("byte6", 24),
    0x080d9474: ("u8", 8),
    0x080d9f3c: ("u32", 8),
    0x080da2d0: ("u32", 8),
    0x080da2dc: ("u32", 8),
    0x080da394: ("u32", 8),
    0x080da934: ("u32", 16),
    0x080daa54: ("u32", 24),
    0x080dac0c: ("u8", 16),
    0x080dafb0: ("byte3", 12),
    0x080dbb40: ("u32", 12),
    0x080dbb50: ("pair", 16),
    0x080dbb64: ("u32", 12),
    0x080dc2ec: ("u32", 8),
    0x080dc32c: ("byte4", 16),
    0x080dc54c: ("u16", 8),
    0x080dc5fc: ("u32", 8),
    0x080dc780: ("u16", 10),
    0x080dcfdc: ("u32", 8),
    0x080dd214: ("pair", 16),
    0x080dd4fc: ("s8", 26),
    0x080dd940: ("u8", 16),
    0x080ddd84: ("s8", 18),
    0x080de284: ("u32", 36),
    0x080de81c: ("pair", 16),
    0x080defe0: ("u32", 8),
    0x080df0f8: ("s8", 16),
    0x080df2f4: ("u32", 16),
    0x080df4a4: ("u8", 16),
    0x080df674: ("byte4", 24),
    0x080df8f8: ("pair", 16),
    0x080df954: ("pair", 16),
    0x080dfb38: ("u32", 16),
    0x080dff34: ("u32", 12),
    0x080dff58: ("u32", 8),
    0x080e0920: ("u32", 16),
    0x080e0aa4: ("s8", 8),
    0x080e0ab0: ("u8", 16),
    0x080e0e9c: ("u32", 24),
    0x080e1258: ("u8", 12),
    0x080e166c: ("u32", 8),
    0x080e1d98: ("byte4", 16),
    0x080e205c: ("pair", 16),
    0x080e2090: ("byte4", 52),
    0x080e2274: ("s8", 26),
    0x080e22b8: ("byte8", 16),
    0x080e2664: ("u8", 8),
    0x080e35fc: ("u8", 8),
    0x080e36ac: ("u8", 16),
    0x080e3fcc: ("dma3", 12),
    0x080e3fd8: ("dma3", 12),
    0x080e4708: ("pair", 16),
    0x080e4888: ("pair", 16),
    0x080e48dc: ("pair", 16),
    0x080e49d0: ("u32", 8),
    0x080e4a00: ("u8", 10),
    0x080e4d74: ("u32", 8),
    0x080e4d7c: ("u32", 8),
    0x080e4d84: ("u32", 8),
    0x080e4d8c: ("u32", 8),
    0x080e52d8: ("pair", 16),
    0x080e52e8: ("byte8", 40),
    0x080e5310: ("u16", 10),
    0x080e537c: ("pair", 16),
    0x080e5688: ("u8", 24),
    0x080e57d0: ("u8", 8),
    0x080e589c: ("byte4", 24),
    0x080e5e10: ("pair", 16),
    0x080e5e28: ("byte4", 16),
    0x080e6098: ("pair", 16),
    0x080e670c: ("u8", 12),
    0x080e67f0: ("s8", 26),
    0x080e69ac: ("pair", 16),
    0x080e72dc: ("pair", 16),
    0x080e73a8: ("pair", 16),
    0x080e77b4: ("pair", 16),
    0x080e78b8: ("dma3", 12),
    0x080e78c4: ("dma3", 12),
    0x080e7974: ("pair", 16),
    0x080e7b9c: ("s8", 12),
    0x080e7be0: ("pair", 16),
    0x080e7ccc: ("pair", 16),
    0x080e896c: ("dma3", 12),
    0x080e8978: ("dma3", 12),
    0x080e89f8: ("u32", 8),
    0x080e8a40: ("u32", 8),
    0x080e93a4: ("pair", 16),
    0x080e95c0: ("pair", 16),
    0x080e95d0: ("pair", 16),
    0x080e9d38: ("u32", 8),
    0x080ea8f0: ("pair", 16),
    0x080eb4ec: ("u16", 20),
    0x080eb7b0: ("u32", 52),
    0x080eb7e4: ("u8", 40),
    0x080ebc00: ("u8", 32),
    0x080ec200: ("u8", 16),
    0x080ec394: ("pair", 16),
    0x080ec500: ("u8", 28),
    0x080ec56c: ("u8", 8),
    0x080ec6ec: ("u32", 12),
    0x080ec74c: ("u16", 20),
    0x080ecdf0: ("u8", 32),
    0x080ed7dc: ("u16", 10),
    0x080edeec: ("u16", 16),
    0x080ee148: ("u32", 8),
    0x080ee3d0: ("u8", 26),
    0x080ee3f4: ("u8", 8),
    0x080ee500: ("u8", 16),
    0x080ee5bc: ("u8", 16),
    0x080ee908: ("u32", 12),
    0x080eef64: ("s8", 8),
    0x080ef088: ("u8", 8),
    0x080ef090: ("s8", 8),
    0x080ef0b4: ("u8", 40),
    0x080ef2a8: ("s8", 8),
    0x080ef374: ("u8", 8),
    0x080ef37c: ("s8", 8),
    0x080ef3a0: ("u8", 40),
    0x080ef4c8: ("s8", 8),
    0x080ef6e0: ("u8", 16),
    0x080ef724: ("u8", 11),
    0x080ef72f: ("u8", 11),
    0x080ef770: ("u8", 11),
    0x080ef804: ("pair", 16),
    0x080f0068: ("pair", 16),
    0x080f00e4: ("pair", 16),
    0x080f01a8: ("pair", 16),
    0x080f01c4: ("u8", 11),
    0x080f01cf: ("u8", 11),
    0x080f01da: ("u8", 14),
    0x080f02f4: ("u8", 12),
    0x080f07c0: ("pair", 16),
    0x080f07fc: ("pair", 16),
    0x080f086c: ("selfptr", 20),
    0x080f0970: ("u8", 12),
    0x080f09f8: ("u16", 22),
    0x080f0a0e: ("u8", 14),
    0x080f0a70: ("u8", 11),
    0x080f0a7b: ("u8", 13),
    0x080f0ad8: ("u8", 12),
    0x080f0ef0: ("composite16_pair+u8", 44),
    0x080f0f48: ("composite16_pair+u8", 28),
    0x080f123c: ("s8", 8),
    0x080f1654: ("pair", 16),
    0x080f17d8: ("u8", 12),
    0x080f1c24: ("pair", 16),
    0x080f1c34: ("pair", 16),
    0x080f1d3c: ("pair", 16),
    0x080f1d88: ("pair", 16),
    0x080f1db4: ("pair", 16),
    0x080f1dc4: ("u8", 11),
    0x080f1dcf: ("u8", 11),
    0x080f1dda: ("u8", 14),
    0x080f20c4: ("u8", 12),
    0x080f2668: ("pair", 8),
    0x080f2a04: ("u32", 16),
    0x080f2a30: ("pair", 16),
    0x080f2d38: ("s8", 10),
    0x080f30d8: ("u8", 8),
    0x080f30e4: ("u8", 8),
    0x080f3350: ("u8", 16),
    0x080f33e8: ("pair", 16),
    0x080f3454: ("pair", 16),
    0x080f34c0: ("pair", 16),
    0x080f360c: ("pair", 16),
    0x080f37c4: ("u8", 12),
    0x080f37fc: ("u8", 12),
    0x080f38ac: ("u8", 12),
    0x080f3954: ("u8", 12),
    0x080f39e4: ("u8", 12),
    0x080f4834: ("pair", 16),
    0x080f4844: ("s8", 8),
    0x080f48b8: ("pair", 16),
    0x080f4950: ("pair", 16),
    0x080f4a98: ("u8", 12),
    0x080f4bd8: ("u8", 12),
    0x080f5014: ("pair", 16),
    0x080f531c: ("pair", 16),
    0x08103080: ("u8", 15),
    0x0810308f: ("u8", 17),
    0x0810333e: ("u16", 30),
    0x0810335c: ("u8", 15),
    0x0810336b: ("u8", 15),
    0x08103638: ("u8", 8),
    0x08103dd4: ("u32", 44),
    0x08103e38: ("u32", 44),
}


def isptr(v):
    return B <= v < B + 0x2000000


def hx(v):
    return f"0x{v:X}"


def words(b):
    return struct.unpack(f"<{len(b) // 4}I", b)


def check(a, size):
    """RS/BM check: bytes equal except pointer words."""
    o = a - B
    r, m = rs[o:o + size], bm[o + DELTA:o + DELTA + size]
    PTRS.clear()
    if r == m:
        return
    assert size % 4 == 0, hex(a)
    for i, (x, y) in enumerate(zip(words(r), words(m))):
        if x != y:
            assert isptr(x) and isptr(y), (hex(a), i)
            PTRS.add(x)


PTRS = set()


def w(v):
    return f"dat_{v:08X}" if v in PTRS else hx(v)


def rows(vals, per, fmt):
    return [f"    {fmt} " + ", ".join(vals[i:i + per]) for i in range(0, len(vals), per)]


def gen(kind, b, a):
    if kind == "pair":
        v = words(b)
        return [f"    wpair {w(v[i])}, {w(v[i + 1])}   @ {i // 2}" for i in range(0, len(v), 2)]
    if kind == "u32":
        return rows([w(x) for x in words(b)], 4, "u32_tab")
    if kind == "u16":
        return rows([hx(x) for x in struct.unpack(f"<{len(b) // 2}H", b)], 8, "u16_tab")
    if kind == "u8":
        return rows([hx(x) for x in b], 8, "u8_tab")
    if kind == "s8":
        return rows([str(x) for x in struct.unpack(f"<{len(b)}b", b)], 8, "s8_tab")
    if kind in ("byte3", "byte4", "byte6", "byte8"):
        n = int(kind[-1])
        assert len(b) % n == 0
        return [f"    {kind} " + ", ".join(hx(x) for x in b[i:i + n]) + f"   @ {i // n}" for i in range(0, len(b), n)]
    if kind == "sprec8":
        assert len(b) % 8 == 0
        return ["    sprec8 " + ", ".join(hx(x) for x in struct.unpack_from("<4B2H", b, i)) + f"   @ {i // 8}"
                for i in range(0, len(b), 8)]
    if kind == "rec_bbh":
        return ["    rec_bbh " + ", ".join(hx(x) for x in struct.unpack_from("<2BH", b, i)) + f"   @ {i // 4}"
                for i in range(0, len(b), 4)]
    if kind == "dma3":
        v = words(b)
        assert len(v) == 3
        return ["    dma3 " + ", ".join(w(x) for x in v)]
    if kind == "composite16_pair+u8":
        return gen("pair", b[:16], a) + rows([hx(x) for x in b[16:]], 8, "u8_tab")
    if kind == "selfptr":
        v = words(b[:4])[0]
        assert v == a + 4
        return [f"    .4byte dat_{v:08X}", f"    .global dat_{v:08X}", f"dat_{v:08X}:"] + gen("pair", b[4:], a + 4)
    raise ValueError(kind)


def main():
    done = gained = 0
    segs = {s: (DECOMP / f"asm/{s}.s").read_text(encoding="utf-8") for s in ("code_08", "code_09")}
    for a, (kind, size) in sorted(SPEC.items()):
        o = a - B
        line = f"    incrom 0x{o:X}, 0x{size:X}\n"
        seg = "code_08" if a < 0x080F0000 else "code_09"
        if segs[seg].count(line) != 1:
            if f"@ b8-11 {a:08X}" not in segs[seg]:
                print(f"{a:08X}: incrom line not found uniquely")
            continue
        check(a, size)
        lines = [f"    @ b8-11 {a:08X} {kind} {size} B"] + gen(kind, rs[o:o + size], a)
        segs[seg] = segs[seg].replace(line, "\n".join(lines) + "\n", 1)
        done += 1
        gained += size
    for seg, text in segs.items():
        (DECOMP / f"asm/{seg}.s").write_text(text, encoding="utf-8", newline="\n")
    print(f"{done} blocks, {gained} B")


main()
