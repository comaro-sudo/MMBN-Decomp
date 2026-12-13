#!/usr/bin/env python3
"""Batch 8, task 10: typed small tables of code_06 / code_07 / code_08 (RS 0x080A583C .. 0x080D31EC).

Each fragment is a data table read by the code around it (the pool word `.word dat_XXXXXXXX` is loaded
into a register and indexed by `ldrb/ldrsb/ldrh/ldrsh/ldr`). The element width and signedness come from
those accesses (all accesses of one table agree), the row length from the immediate offsets of the record
reads (`[rN, #k]`). Tables read through sub_080B3878 (enemy movement helper: `ldr r2,[r3]; ldr r3,[r3,#4]`
at `r3 + facing*8`) are lists of 8-byte {u32, u32} records.
Verified: width/sign per reader (build identical in RS and BM). Tentative: the meaning of the values.
Content RS == BM at the segment delta (asserted). u32 tables hold no ROM pointers (asserted).
Macros: include/b8_10.inc (tbl_u8, tbl_s8, tbl_u16, tbl_s16, tbl_u32). Idempotent.
Claude, 2026-12-13. Run from decomp/: python3 tools/emit_b8_10.py
"""
from pathlib import Path

DECOMP = Path(__file__).resolve().parents[1]
DELTA = {"code_06": 0xC, "code_07": 0xC, "code_08": 0xC}
# (segment, RS address, size, kind, row bytes (0 = default row))
SPEC = [
    ("code_06", 0x080A6C64, 8, "u8", 0),
    ("code_06", 0x080A6FDE, 18, "u8", 0),
    ("code_06", 0x080A70CC, 18, "u16", 0),
    ("code_06", 0x080A82BE, 32, "s16", 0),
    ("code_06", 0x080A82DE, 34, "s8", 0),
    ("code_06", 0x080AE574, 48, "s16", 0),
    ("code_06", 0x080AF2E0, 48, "s16", 0),
    ("code_06", 0x080AFB48, 16, "u32", 0),
    ("code_07", 0x080B1394, 24, "u8", 0),
    ("code_07", 0x080B13B0, 24, "u8", 0),
    ("code_07", 0x080B1400, 36, "s16", 0),
    ("code_07", 0x080B1748, 16, "s16", 0),
    ("code_07", 0x080B21F0, 18, "u16", 0),
    ("code_07", 0x080B28C0, 56, "u16", 8),
    ("code_07", 0x080B2B24, 12, "u8", 4),
    ("code_07", 0x080B3860, 16, "u32", 8),
    ("code_07", 0x080B3AF0, 8, "u8", 0),
    ("code_07", 0x080B3E14, 32, "u8", 0),
    ("code_07", 0x080B3EDC, 8, "u8", 0),
    ("code_07", 0x080B4714, 12, "u32", 0),
    ("code_07", 0x080B4724, 12, "u32", 0),
    ("code_07", 0x080B4A70, 8, "u8", 0),
    ("code_07", 0x080B4BD0, 8, "u8", 0),
    ("code_07", 0x080B4BDC, 16, "u16", 0),
    ("code_07", 0x080B4CDC, 20, "u8", 0),
    ("code_07", 0x080B4CF4, 20, "u8", 0),
    ("code_07", 0x080B52D4, 16, "u32", 8),
    ("code_07", 0x080B5584, 16, "u32", 8),
    ("code_07", 0x080B55F0, 16, "u32", 8),
    ("code_07", 0x080B5690, 16, "u32", 8),
    ("code_07", 0x080B56D4, 16, "u32", 8),
    ("code_07", 0x080B5760, 16, "u32", 8),
    ("code_07", 0x080B5AC4, 16, "u32", 0),
    ("code_07", 0x080B5AE0, 8, "u16", 0),
    ("code_07", 0x080B5EF4, 24, "u32", 0),
    ("code_07", 0x080B64EC, 16, "u32", 8),
    ("code_07", 0x080B6554, 16, "u32", 8),
    ("code_07", 0x080B6898, 8, "u8", 0),
    ("code_07", 0x080B68A4, 12, "u8", 0),
    ("code_07", 0x080B6C10, 16, "u32", 0),
    ("code_07", 0x080B6C24, 8, "u8", 0),
    ("code_07", 0x080B72C4, 8, "u16", 0),
    ("code_07", 0x080B73B4, 8, "u16", 0),
    ("code_07", 0x080B73BC, 8, "u8", 0),
    ("code_07", 0x080B8640, 8, "s8", 0),
    ("code_07", 0x080B8930, 16, "u8", 0),
    ("code_07", 0x080B8B80, 8, "u32", 0),
    ("code_07", 0x080B8EAC, 8, "u8", 0),
    ("code_07", 0x080B915C, 8, "u8", 0),
    ("code_07", 0x080B91BC, 8, "u32", 0),
    ("code_07", 0x080B91C8, 8, "u32", 0),
    ("code_07", 0x080B9264, 16, "u32", 8),
    ("code_07", 0x080B96C8, 16, "u32", 8),
    ("code_07", 0x080B9954, 8, "u8", 0),
    ("code_07", 0x080B9960, 8, "u8", 0),
    ("code_07", 0x080B996C, 24, "u32", 0),
    ("code_07", 0x080B9F38, 24, "u32", 0),
    ("code_07", 0x080B9F54, 24, "u32", 0),
    ("code_07", 0x080BA084, 8, "u8", 0),
    ("code_07", 0x080BA328, 24, "u32", 0),
    ("code_07", 0x080BA7EC, 8, "u8", 0),
    ("code_07", 0x080BAA68, 16, "u32", 8),
    ("code_07", 0x080BAB98, 48, "u32", 0),
    ("code_07", 0x080BABCC, 12, "u8", 0),
    ("code_07", 0x080BACD0, 8, "u8", 0),
    ("code_07", 0x080BACDC, 12, "u8", 0),
    ("code_07", 0x080BAD68, 8, "u8", 0),
    ("code_07", 0x080BB588, 8, "u8", 0),
    ("code_07", 0x080BB594, 8, "u8", 0),
    ("code_07", 0x080BB610, 8, "u8", 0),
    ("code_07", 0x080BB61C, 16, "u32", 8),
    ("code_07", 0x080BB8EC, 16, "u32", 8),
    ("code_07", 0x080BB944, 16, "u32", 8),
    ("code_07", 0x080BB958, 16, "u32", 8),
    ("code_07", 0x080BBA10, 16, "u32", 8),
    ("code_07", 0x080BBD80, 8, "u16", 0),
    ("code_07", 0x080BC064, 12, "u8", 0),
    ("code_07", 0x080BC288, 16, "u8", 0),
    ("code_07", 0x080BC678, 24, "u32", 0),
    ("code_07", 0x080BC694, 24, "u32", 0),
    ("code_07", 0x080BC740, 24, "u32", 0),
    ("code_07", 0x080BC75C, 24, "u32", 0),
    ("code_07", 0x080BD034, 8, "u8", 0),
    ("code_07", 0x080BD214, 16, "s8", 0),
    ("code_07", 0x080BD2B4, 24, "u32", 0),
    ("code_07", 0x080BD2D0, 24, "u32", 0),
    ("code_07", 0x080BDA90, 8, "u8", 0),
    ("code_07", 0x080BE048, 8, "u16", 0),
    ("code_07", 0x080BE570, 8, "s8", 0),
    ("code_07", 0x080BE75C, 24, "u32", 0),
    ("code_07", 0x080BE860, 8, "u8", 0),
    ("code_07", 0x080BF0B0, 32, "s8", 0),
    ("code_07", 0x080BF4B0, 24, "u32", 0),
    ("code_07", 0x080BF4E0, 8, "s8", 0),
    ("code_07", 0x080BF650, 8, "u8", 0),
    ("code_07", 0x080BFA34, 24, "u32", 0),
    ("code_07", 0x080BFA50, 8, "u8", 0),
    ("code_07", 0x080BFD10, 8, "u8", 0),
    ("code_07", 0x080C00D0, 8, "u8", 0),
    ("code_07", 0x080C03D8, 8, "u16", 0),
    ("code_07", 0x080C06FC, 32, "u32", 0),
    ("code_07", 0x080C07D8, 8, "u16", 0),
    ("code_07", 0x080C0848, 14, "u8", 0),
    ("code_07", 0x080C0924, 8, "u16", 0),
    ("code_07", 0x080C0B9C, 8, "u16", 0),
    ("code_07", 0x080C0D24, 8, "u16", 0),
    ("code_07", 0x080C0D30, 30, "u16", 0),
    ("code_07", 0x080C0EDC, 8, "u16", 0),
    ("code_07", 0x080C1068, 12, "u8", 0),
    ("code_07", 0x080C10EC, 8, "u16", 0),
    ("code_07", 0x080C1184, 8, "u32", 0),
    ("code_07", 0x080C141C, 12, "u8", 0),
    ("code_07", 0x080C147C, 16, "u32", 8),
    ("code_07", 0x080C1500, 24, "u32", 12),
    ("code_07", 0x080C19DC, 8, "u8", 0),
    ("code_07", 0x080C1AE8, 8, "u32", 0),
    ("code_07", 0x080C2948, 10, "u16", 0),
    ("code_07", 0x080C2A94, 8, "u8", 0),
    ("code_07", 0x080C348C, 8, "u16", 0),
    ("code_07", 0x080C3A18, 24, "u8", 0),
    ("code_07", 0x080C3A34, 12, "u8", 0),
    ("code_07", 0x080C3ACC, 8, "u8", 0),
    ("code_07", 0x080C3AE0, 16, "u32", 8),
    ("code_07", 0x080C3D58, 24, "u8", 0),
    ("code_07", 0x080C3D74, 16, "u32", 0),
    ("code_07", 0x080C44A4, 8, "u16", 0),
    ("code_07", 0x080C4B10, 16, "u8", 0),
    ("code_07", 0x080C4B38, 8, "u16", 0),
    ("code_07", 0x080C4CEC, 8, "u16", 0),
    ("code_07", 0x080C4D60, 8, "u32", 0),
    ("code_07", 0x080C4D6C, 8, "u16", 0),
    ("code_07", 0x080C53D0, 8, "u16", 0),
    ("code_07", 0x080C5E5C, 12, "u8", 0),
    ("code_07", 0x080C5FDC, 20, "u8", 0),
    ("code_07", 0x080C5FF4, 8, "u8", 0),
    ("code_07", 0x080C6048, 16, "u32", 8),
    ("code_07", 0x080C6268, 16, "u32", 8),
    ("code_07", 0x080C7CCC, 8, "u32", 0),
    ("code_07", 0x080C7D08, 16, "u8", 0),
    ("code_07", 0x080C9168, 16, "u32", 8),
    ("code_07", 0x080C9578, 16, "u8", 0),
    ("code_07", 0x080C95B8, 12, "u8", 0),
    ("code_07", 0x080C95D8, 16, "u32", 8),
    ("code_07", 0x080CA738, 16, "u32", 0),
    ("code_07", 0x080CB0C0, 16, "u32", 8),
    ("code_07", 0x080CB640, 16, "u32", 8),
    ("code_07", 0x080CB9FC, 16, "u32", 8),
    ("code_07", 0x080CBAD0, 18, "s8", 0),
    ("code_07", 0x080CC8BC, 16, "u8", 0),
    ("code_07", 0x080CDB24, 8, "u32", 0),
    ("code_07", 0x080CE904, 30, "u8", 0),
    ("code_07", 0x080CEC48, 16, "u32", 0),
    ("code_07", 0x080CF0D4, 16, "u32", 8),
    ("code_07", 0x080CFA10, 36, "u32", 0),
    ("code_08", 0x080D07B4, 16, "u32", 8),
    ("code_08", 0x080D088C, 8, "u32", 0),
    ("code_08", 0x080D0A20, 32, "u32", 8),
    ("code_08", 0x080D0F10, 10, "s8", 0),
    ("code_08", 0x080D10A0, 16, "s8", 0),
    ("code_08", 0x080D11AC, 8, "u8", 0),
    ("code_08", 0x080D1648, 16, "u32", 0),
    ("code_08", 0x080D1908, 16, "u32", 0),
    ("code_08", 0x080D2504, 8, "u32", 0),
    ("code_08", 0x080D2BFC, 24, "u32", 0),
    ("code_08", 0x080D2D3C, 24, "u32", 0),
]
WIDTH = {"u8": 1, "s8": 1, "u16": 2, "s16": 2, "u32": 4}


def fmt(kind, v):
    if kind == "u8":
        return f"0x{v:02X}"
    if kind == "u16":
        return f"0x{v:04X}"
    if kind == "u32":
        return f"0x{v:08X}"
    return str(v)


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    texts = {}
    done = total = 0
    for seg, addr, size, kind, row in SPEC:
        off = addr - 0x08000000
        d = DELTA[seg]
        w = WIDTH[kind]
        assert rs[off:off + size] == bm[off + d:off + d + size], hex(addr)
        assert size % w == 0
        if seg not in texts:
            texts[seg] = (DECOMP / f"asm/{seg}.s").read_text(encoding="utf-8")
        line = f"    incrom 0x{off:X}, 0x{size:X}\n"
        if texts[seg].count(line) != 1:
            continue  # already decoded (or taken over by another tool)
        signed = kind in ("s8", "s16")
        vals = [int.from_bytes(rs[off + j:off + j + w], "little", signed=signed) for j in range(0, size, w)]
        if kind == "u32":
            assert not any(0x08000000 <= v < 0x0A000000 for v in vals), hex(addr)
        per = (row // w) if row and size % row == 0 else (16 // w if w > 1 else 8)
        out = []
        for i in range(0, len(vals), per):
            out.append(f"    tbl_{kind} " + ", ".join(fmt(kind, v) for v in vals[i:i + per]))
        texts[seg] = texts[seg].replace(line, "\n".join(out) + "\n", 1)
        done += 1
        total += size
    for seg, t in texts.items():
        (DECOMP / f"asm/{seg}.s").write_text(t, encoding="utf-8", newline="\n")
    print(f"b8-10: {done} tables, {total} bytes")


if __name__ == "__main__":
    main()
