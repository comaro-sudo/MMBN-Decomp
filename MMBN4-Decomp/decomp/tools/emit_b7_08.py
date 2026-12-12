#!/usr/bin/env python3
"""Batch 7, task 8: tables and NPC scripts in code_06 RS 0x0809D4CC..0x0809EFB0 (BM +0xC).

1. 0x0809D4CC (80 B): 4 Object_SpawnList records (obj_spawn).
2. 0x0809D6DC (736 B): 23 actor placement records of 32 B (evt_actor), read by sub_0809D9FC.
3. 0x0809E47F..0x0809EB94: NpcRunScript bytecode (op 0x3F = 4-way switch on [[sl+0x44]+0xC],
   0x32/0x35 pointers are scripts, 0x36/0x38 calls return to the next instruction). Decoded from the
   external entry points; replaces bogus anim_frame/ptr-table/incrom decodes.
4. 0x0809EEB8 / 0x0809EFB0 (31 records of 8 B each, pos_dir).
Content RS == BM except pointers (checked). Macros: include/b7_08.inc.
Claude, 2026-12-12. Run from decomp/: python3 tools/emit_b7_08.py
"""
from pathlib import Path
import re
import struct

import emit_npc_scripts as E
import merge_bm

DECOMP = Path(__file__).resolve().parents[1]
B, D = 0x08000000, 0xC
PATH = DECOMP / "asm/code_06.s"
LO, HI = 0x0809E47F, 0x0809EB94
SEEDS = [0x809E48C, 0x809E5B7, 0x809E6AA, 0x809E785, 0x809E870, 0x809E97B, 0x809EAA6]
E.NPC_SPEC[0x32] = (5, [1], [1], False)
E.NPC_SPEC[0x35] = (5, [1], [1], False)
E.NPC_SPEC[0x36] = (5, [1], [1], False)
E.NPC_SPEC[0x38] = (8, [4], [4], False)
E.NPC_SPEC[0x3F] = (17, [1, 5, 9, 13], [1, 5, 9, 13], True)


def fx(v: int) -> str:
    v = struct.unpack("<i", struct.pack("<I", v & 0xFFFFFFFF))[0]
    return f"({v >> 16} << 16)" if v & 0xFFFF == 0 else f"0x{v & 0xFFFFFFFF:08X}"


def ptr(rs, bm, o):
    rv = struct.unpack_from("<I", rs, o)[0]
    bv = struct.unpack_from("<I", bm, o + D)[0]
    if rv == bv and not (B <= rv < B + 0x800000):
        return f"0x{rv:X}"
    s = f"dat_{rv:08X}"
    assert merge_bm.bm_value(s) == bv, hex(o)
    return s


def replace(text, old, new, what):
    if text.count(old) != 1:
        print(f"{what}: old form not found, skipped")
        return text
    print(what)
    return text.replace(old, new, 1)


def npc_block(text, rs, bm):
    start = "    incrom 0x9E47F, 0x151\n"
    end = "    incrom 0x9EB64, 0x30\n"
    i, j = text.find(start), text.find(end)
    if i < 0 or j < 0 or text.count(start) != 1:
        print("npc scripts: old form not found, skipped")
        return text
    old = text[i:j + len(end)]
    for ln in old.splitlines():
        s = ln.strip()
        assert not re.match(r"^\w+:", s) and s.split()[0] in ("incrom", "anim_frame", ".4byte", "csc_b1", "csc_b2", "csc_b3", "csc_op", "csc_end", "csc_thread_end", "csc_end_alt", "npc_hide") or s.startswith("@"), ln
    seen, q = {}, list(SEEDS)
    while q:
        cur = q.pop()
        while cur not in seen:
            op = rs[cur - B]
            sz, ptrs, br, term = E.NPC_SPEC[op]
            seen[cur] = sz
            for o in br:
                t = struct.unpack_from("<I", rs, cur - B + o)[0]
                assert LO <= t < HI, hex(cur)
                q.append(t)
            cur += sz
            if term:
                break
    labels = set(SEEDS)
    for a in seen:
        for o in E.NPC_SPEC[rs[a - B]][2]:
            labels.add(struct.unpack_from("<I", rs, a - B + o)[0])
    assert labels <= set(seen), sorted(hex(x) for x in labels - set(seen))
    out, p = [], LO
    for a in sorted(seen):
        if a > p:
            gap = rs[p - B:a - B]
            if not any(gap):
                out.append(f"    .fill {len(gap)}, 1, 0")
            else:
                assert (p, len(gap)) == (LO, 13), hex(p)
                out.append(f"    incrom 0x{p - B:X}, 0x{len(gap):X}")
        if a in labels:
            out += [f"    .global dat_{a:08X}", f"dat_{a:08X}:"]
        op, sz = rs[a - B], seen[a]
        if op == 0x3F:
            ps = [ptr(rs, bm, a - B + o) for o in (1, 5, 9, 13)]
            assert rs[a - B + 1:a - B + 17] and all(rs[a - B + k] == bm[a - B + k + D] for k in (0,))
            out.append("    npc_switch4 " + ", ".join(ps))
        else:
            f = E.format_instr(rs, bm, a, D)
            assert f and f[0] == sz, hex(a)
            out.append(f[1])
        p = a + sz
    gap = rs[p - B:HI - B]
    if gap:
        assert not any(gap)
        out.append(f"    .fill {len(gap)}, 1, 0")
    return text[:i] + "\n".join(out) + "\n" + text[j + len(end):]


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    text = PATH.read_text(encoding="utf-8")

    # 1. spawn records
    o = 0x9D4CC
    assert rs[o:o + 80] == bm[o + D:o + D + 80]
    out = []
    for k in range(4):
        kd, a, u, x, y, z, prm = struct.unpack_from("<BBHiiiI", rs, o + 20 * k)
        out.append(f"    obj_spawn 0x{kd:02X}, 0x{a:02X}, 0x{u:04X}, {fx(x)}, {fx(y)}, {fx(z)}, 0x{prm:X}")
    text = replace(text, "    incrom 0x9D4CC, 0x50\n", "\n".join(out) + "\n", "0x0809D4CC: 4 spawn records")

    # 2. actor records
    o = 0x9D6DC
    out = ["    .global dat_0809D6DC", "dat_0809D6DC:"] if False else []
    for k in range(23):
        q = o + 32 * k
        sc = struct.unpack_from("<I", rs, q)[0]
        s = "0" if sc == 0 else ptr(rs, bm, q)
        if sc == 0:
            assert rs[q:q + 4] == bm[q + D:q + D + 4]
        kd, fc, un, en = rs[q + 4:q + 8]
        assert rs[q + 4:q + 32] == bm[q + D + 4:q + D + 32]
        v = struct.unpack_from("<6I", rs, q + 8)
        out.append(f"    evt_actor {s}, 0x{kd:02X}, {fc}, 0x{un:02X}, {en}, " + ", ".join(fx(x) for x in v))
    text = replace(text, "    incrom 0x9D6DC, 0x2E0\n", "\n".join(out) + "\n", "0x0809D6DC: 23 actor records")

    # 3. NPC scripts
    text = npc_block(text, rs, bm)

    # 4. position tables
    old = "    incrom 0x9EEB6, 0xFA\n    .global dat_0809EFB0\ndat_0809EFB0:\n    incrom 0x9EFB0, 0xF8\n"
    # disasm.py adds a name comment to the label once names.txt names it (BN4_POS_DIR_TABLE_B)
    named = old.replace("dat_0809EFB0:\n", "dat_0809EFB0:   @ BN4_POS_DIR_TABLE_B\n")
    if named in text and old not in text:
        old = named
    out = []
    assert rs[0x9EEB6:0x9EEB8] == b"\0\0"
    out.append("    .hword 0")
    for lbl, a in (("dat_0809EEB8", 0x9EEB8), ("dat_0809EFB0", 0x9EFB0)):
        assert rs[a:a + 248] == bm[a + D:a + D + 248]
        out += [f"    .global {lbl}", f"{lbl}:"]
        for k in range(31):
            x, y, z, d = struct.unpack_from("<hhHH", rs, a + 8 * k)
            out.append(f"    pos_dir {x}, {y}, 0x{z:X}, {d}")
    text = replace(text, old, "\n".join(out) + "\n", "0x0809EEB8/0x0809EFB0: 2 tables of 31")
    PATH.write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
