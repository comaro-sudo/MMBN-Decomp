#!/usr/bin/env python3
"""Batch-7 task 5: decode NpcRunScript bytecode left as `incrom` in code_04d and code_05.

Blocks (RS offsets in the segment files; BM = +0xC in both segments):
  code_04d 0x6C465 (299 B) and 0x6CE2C (405 B): NPC scripts reached only through 0x35/0x3D operands.
  code_05  0x72E00..0x72FD4: the 7 scripts of the list at dat_08072DE4 (list end 0xFF, then scripts at
           E04, E7C, EDD, F15, F40, F62, F84). The generic decoder had read E38..E50 as anim_frame lines.
Each block is swept linearly with NPC_SPEC from emit_npc_scripts (every opcode must be valid, the sweep
must end exactly at the block end, every pointer into the block must hit an instruction start). Operand
bytes that differ between Blue Moon and Red Sun are written `0xRS+delta*VERSION_BM`; pointers must
resolve through merge_bm. A second run is a no-op (the old lines are gone).
Claude, 2026-12-12. Run from decomp/: python3 tools/emit_b7_05.py
"""
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import emit_npc_scripts as E  # noqa: E402

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
D = 0xC
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
_all_asm = "".join((DECOMP / f"asm/{s}.s").read_text(encoding="utf-8") for s in ("code_05",))
_orig_fmt = E.format_u32


def fmt_u32(rv, bv):
    if rv & 1 and f"\nsub_{rv - 1:08X}:" in _all_asm and bv == E.merge_bm.bm_value(f"sub_{rv - 1:08X}") + 1:
        return f"sub_{rv - 1:08X}"
    return _orig_fmt(rv, bv)


E.format_u32 = fmt_u32


def versioned(addr, op, sz):
    """Instruction without pointers whose operand bytes differ between versions."""
    ro = addr - B
    args = []
    for i in range(1, sz):
        r, b = rs[ro + i], bm[ro + D + i]
        args.append(f"0x{r:02X}" if r == b else f"0x{r:02X}{b - r:+d}*VERSION_BM")
    if op == 0x17:
        return f"    npc_set_sprite {args[0]}"
    if op == 0x16:
        return f"    npc_set_facing {args[0]}"
    if sz == 1:
        return f"    npc_op 0x{op:02X}"
    return f"    npc_b{sz - 1} 0x{op:02X}, " + ", ".join(args)


def sweep(a, end):
    cur, out = a, []
    while cur < end:
        op = rs[cur - B]
        sz, ptrs, _, _ = E.NPC_SPEC[op]
        r = E.format_instr(rs, bm, cur, D)
        if r is None:
            assert not ptrs, hex(cur)
            r = (sz, versioned(cur, op, sz))
        out.append((cur, r[0], r[1]))
        cur += r[0]
    assert cur == end, hex(cur)
    return out


def targets(ins, a, end):
    starts = {c for c, _, _ in ins}
    tg = set()
    for c, sz, _ in ins:
        for po in E.NPC_SPEC[rs[c - B]][1]:
            t = struct.unpack_from("<I", rs, c - B + po)[0]
            if a <= t < end:
                assert t in starts, (hex(c), hex(t))
                tg.add(t)
    return tg


def render(ins, a, end, pre=()):
    tg = targets(ins, a, end)
    lines = list(pre)
    for c, _, l in ins:
        if c in tg:
            lines += [f"    .global dat_{c:08X}", f"dat_{c:08X}:"]
        lines.append(l)
    return lines


def rewrite(seg, old, new):
    p = DECOMP / f"asm/{seg}.s"
    t = p.read_text(encoding="utf-8")
    if t.count(old) != 1:
        print(f"{seg}: already done or changed, skipped")
        return 0
    p.write_text(t.replace(old, new, 1), encoding="utf-8", newline="\n")
    return 1


def main():
    n = 0
    for off, size in ((0x6C465, 0x12B), (0x6CE2C, 0x195)):
        a = B + off
        ins = sweep(a, a + size)
        lines = [f"    @ npc scripts 0x{a:08X}..0x{a + size:08X}"] + render(ins, a, a + size)
        n += rewrite("code_04d", f"    incrom 0x{off:X}, 0x{size:X}\n", "\n".join(lines) + "\n")
        print(f"code_04d 0x{a:08X}: {len(ins)} npc ops")
    # code_05 list end + scripts
    old = ("    incrom 0x72E00, 0x38\n"
           "    anim_frame 0x3C1A161E, dat_083E0208\n"
           "    anim_frame 0x3C031607, dat_083E0808\n"
           "    anim_frame 0x3C1A1609, dat_083E0A08\n"
           "    incrom 0x72E50, 0x184\n")
    a, end = B + 0x72E04, B + 0x72FD4
    assert rs[0x72E00:0x72E04] == b"\xff\0\0\0" == bm[0x72E00 + D:0x72E04 + D]
    ins = sweep(a, end)
    lines = render(ins, a, end, ["    .4byte 0x000000FF   @ npc list end", f"    @ npc scripts 0x{a:08X}..0x{end:08X}"])
    n += rewrite("code_05", old, "\n".join(lines) + "\n")
    print(f"code_05 0x{a:08X}: {len(ins)} npc ops")


if __name__ == "__main__":
    main()
