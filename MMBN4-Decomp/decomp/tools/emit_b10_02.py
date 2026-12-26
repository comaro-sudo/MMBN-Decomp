#!/usr/bin/env python3
"""Batch 10, task 2: NPC scripts that continue past `npc_call`.

`npc_call` (0x36, handler 0x080A8B30) and `npc_call_ex` (0x38, 0x080A8B82)
store the return address at [r5+0x8C]; `npc_ret` (0x3A, 0x080A8BD4) reloads it.
So neither ends a script, although the shared decoder treats both as
terminators. This tool decodes the listed `incrom` remnants with the sizes in
emit_npc_scripts.NPC_SPEC, and takes back the call targets that the pointer
table emitter read as the first entry of the following table.

Spans inside whole-segment `.if VERSION_BM` / `.else` copies (code_04,
code_04b, code_04c) are decoded per version; their Blue Moon twins too.
A second run is a no-op.
"""
from __future__ import annotations

import re
import struct
from pathlib import Path

import emit_npc_scripts as npc
import merge_bm

DECOMP = Path(__file__).resolve().parents[1]
BASE = 0x08000000
MARK = "(b10-02)"
TERMINATORS = {0x00, 0x02, 0x03, 0x34, 0x3A}

# RS start, size (docs/re/batch10-spans/b10-2.txt).
SPANS = {
    "code_04": """557DD:13 558E5:7 559F7:1 56032:6 5686F:1 588C5:1F 58976:E 58A1F:15
        58A5C:9 58F5A:A 59109:5 5911F:5 5A460:1 5AA09:7 5ADAB:5 5ADC2:6 5AF31:5
        5C636:5 5C673:5 5CEC7:26""",
    "code_04b": "5EB11:5 5EB27:1 5F367:1 5F901:7 5FA92:8 5FAAB:5 5FAC1:7 60D5D:24 61123:26 6125F:24 612BB:D",
    "code_04c": """614E5:1 619DC:14 61A4F:D 61B1F:5 61B35:5 61B4B:1 61D46:1E 61FB7:1
        63E4C:C 643F1:18 64470:14 6508C:14 651CC:14 6586D:26 65A0F:26 65C2B:29
        65E91:26 660A1:26 662B1:26 67654:8""",
    "code_04d": """68240:5 68740:24 687D8:C 68CB0:1C 69A18:4 6B9D7:1 6BA41:3 6BE17:1
        6BF29:3 6C377:1 6C3E1:1 6C994:4 6CDAD:1""",
    "code_05": """7233B:1 733EA:6 736BE:6 74C93:D 766C4:14 76D05:13 780C4:2C 78666:2E
        78A27:1 78B0D:7 7C3E8:4 7E0A0:D 7E0CC:5 7E0E8:D 7E110:5 7E12C:8 7E2DC:7
        7E353:1 7EC2F:D 7ECBF:5 80BD9:2B 81390:8 8195A:2 81ACB:11 83554:1C
        8404E:12 841BC:1C""",
    "code_06": "A0940:5 A10E8:D A12F0:5 A17B0:5 A17E4:5 A1AA0:4 A1AB0:5 A900D:2B",
}
# `ff 00 00 00`: end of the NPC pointer list above.
LIST_ENDS = {0x69A18, 0x6C994, 0x7C3E8}
# The last instruction of this one runs into a bogus cutscene decode.
PARTIAL = {0x80BD9}


class Rom:
    def __init__(self) -> None:
        self.rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
        self.bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()


def block_of(lines: list[str]) -> list[str]:
    """For each line: 'shared', 'bm' or 'rs' (which .if VERSION_* copy it is in)."""
    out, stack = [], []
    for line in lines:
        st = line.strip()
        if st.startswith(".if "):
            stack.append("bm" if "VERSION_BM" in st else "rs" if "VERSION_RS" in st else None)
        elif st.startswith(".else") and stack and stack[-1]:
            stack[-1] = "rs" if stack[-1] == "bm" else "bm"
        elif st.startswith(".endif") and stack:
            stack.pop()
        out.append(next((s for s in reversed(stack) if s), "shared"))
    return out


def single_ptr(version: str):
    def fmt(value: int, _other: int) -> str | None:
        # Shared targets (the call library in code_06) by name, local ones by value.
        for delta in ([0] if version == "rs" else [0, 0x0C, 0x14, 0x18]):
            a = value - delta
            if 0x080A8000 <= a < 0x080AA000:
                if version == "rs" or merge_bm.bm_value(f"dat_{a:08X}") == value:
                    return f"dat_{a:08X}"
        return f"0x{value:08X}"

    return fmt


def instruction(rom: Rom, addr: int, delta: int, mode: str) -> tuple[int, str]:
    """(size, text) of the op at RS(-equivalent) address `addr`."""
    op_off = addr - BASE
    original = npc.format_u32
    try:
        if mode != "shared":
            buf = rom.rs if mode == "rs" else rom.bm
            at = addr if mode == "rs" else addr + delta
            npc.format_u32 = single_ptr(mode)
            got = npc.format_instr(buf, buf, at, 0)
            assert got, f"bad op at {addr:08X} ({mode})"
            return got
        got = npc.format_instr(rom.rs, rom.bm, addr, delta)
        if got:
            return got
        # The one known version difference: the sprite of npc_set_sprite.
        assert rom.rs[op_off] == rom.bm[op_off + delta] == 0x17, f"RS/BM differ at {addr:08X}"
        r, b = rom.rs[op_off + 1], rom.bm[op_off + 1 + delta]
        diff = b - r
        return 2, f"    npc_set_sprite 0x{r:02X}{'+' if diff > 0 else '-'}0x{abs(diff):X}*VERSION_BM"
    finally:
        npc.format_u32 = original


def decode(rom: Rom, start: int, size: int, delta: int, mode: str, partial: bool,
           after_term: bool = False):
    """Lines for [start, start+size); returns (lines, end address of the last op)."""
    buf = rom.bm if mode == "bm" else rom.rs
    shift = delta if mode == "bm" else 0
    cur, end, out = start, start + size, []
    while cur < end:
        # Alignment padding after a terminator: zeros up to a 4-byte boundary.
        pad = -cur % 4
        if after_term and pad and cur + pad <= end and not any(buf[cur - BASE + shift:cur - BASE + shift + pad]):
            if mode == "shared":
                assert not any(rom.bm[cur - BASE + delta:cur - BASE + delta + pad])
            out.append(f"    .fill {pad}, 1, 0   @ align 4")
            cur, after_term = cur + pad, False
            continue
        op = buf[cur - BASE + shift]
        assert op in npc.NPC_SPEC, f"unknown op {op:02X} at {cur:08X}"
        sz = npc.NPC_SPEC[op][0]
        if cur + sz > end and partial:
            break
        got = instruction(rom, cur, delta, mode)
        assert got[0] == sz
        out.append(got[1])
        cur += sz
        after_term = op in TERMINATORS
    return out, cur


def local_masked(body: list[str]) -> list[str]:
    """`npc_jump` to a local (per-version) address differs between the copies."""
    return [re.sub(r"(npc_jump) 0x[0-9A-F]{8}", r"\1", line) for line in body]


def take_entry(lines: list[str], i: int, target: str) -> tuple[int, list[str]]:
    """The call target sits in lines[i..] as the first pointer of a table (or a
    lone .4byte). Returns (lines consumed, lines to put back)."""
    head = re.match(r"(\s*)@ ptr table 0x([0-9A-F]{8})\.\.0x([0-9A-F]{8}) \((\d+) entries\)", lines[i])
    if head:
        indent, a, b, n = head.groups()
        assert lines[i + 1].split()[:2] == [".4byte", target], lines[i + 1]
        return 2, [f"{indent}@ ptr table 0x{int(a, 16) + 4:08X}..0x{b} ({int(n) - 1} entries)"]
    assert lines[i].split()[:2] == [".4byte", target], lines[i]
    return 1, []


def apply_span(rom: Rom, lines: list[str], i: int, start: int, size: int,
               delta: int, mode: str) -> int:
    """Replace lines[i] (the incrom); returns the bytes decoded."""
    off = start - BASE
    if off in LIST_ENDS:
        for buf, at in ((rom.rs, off), (rom.bm, off + delta)):
            assert struct.unpack_from("<I", buf, at)[0] == 0xFF
        assert lines[i - 1].strip().startswith(".word dat_"), lines[i - 1]
        lines[i:i + 1] = [f"    .4byte 0x000000FF   @ npc list end {MARK}"]
        return size
    after_ret = lines[i - 1].split()[:1] in (["npc_ret"], ["npc_hide"], ["npc_stop"])
    body, end = decode(rom, start, size, delta, mode, off in PARTIAL, after_ret)
    new = [f"    @ npc script 0x{start:08X}..0x{end:08X} {MARK}", *body]
    used = 1
    if end > start + size:  # npc_call / npc_call_ex swallowed by the next table
        assert end == start + size + 4, f"overrun at {start:08X}"
        extra, keep = take_entry(lines, i + 1, body[-1].split()[-1])
        new += keep
        used += extra
    elif end < start + size:
        new.append(f"    incrom 0x{end - BASE:X}, 0x{start + size - end:X}")
    lines[i:i + used] = new
    return min(end, start + size) - start


def main() -> None:
    rom = Rom()
    totals = {"rs": 0, "bm": 0}
    for seg, text in SPANS.items():
        path = DECOMP / f"asm/{seg}.s"
        source = path.read_text()
        lines = source.splitlines()
        delta = int(re.search(r"\.set SEG_BM_DELTA, (0x[0-9A-Fa-f]+)", source).group(1), 16)
        twins: list[list[str]] = []  # RS text of the spans that have a BM copy
        done = 0
        for item in text.split():
            off, size = (int(x, 16) for x in item.split(":"))
            want = f"incrom 0x{off:X}, 0x{size:X}"
            blocks = block_of(lines)
            hits = [i for i, l in enumerate(lines) if l.strip() == want and blocks[i] != "bm"]
            if not hits:
                head = f"0x{BASE + off:08X}"
                assert any(MARK in l and (head in l or off in LIST_ENDS) for l in lines), \
                    f"{seg}: `{want}` not found"
                continue
            assert len(hits) == 1, f"{seg}: `{want}` is not unique"
            mode = blocks[hits[0]]
            if mode == "rs":
                twins.append(decode(rom, BASE + off, size, delta, "rs", False)[0])
            totals["rs"] += apply_span(rom, lines, hits[0], BASE + off, size, delta, mode)
            done += 1

        # Blue Moon copies: same text, decoded from the BM bytes, in the same order.
        pos = 0
        blocks = block_of(lines)
        while twins and pos < len(lines):
            m = re.match(r"\s*incrom 0x([0-9A-F]+), 0x([0-9A-F]+)$", lines[pos])
            if m and blocks[pos] == "bm":
                off, size = int(m.group(1), 16), int(m.group(2), 16)
                try:
                    body = decode(rom, BASE + off, size, delta, "bm", False)[0]
                except (AssertionError, struct.error, IndexError):
                    body = None
                if body is not None and local_masked(body) in map(local_masked, twins):
                    del twins[[local_masked(t) for t in twins].index(local_masked(body))]
                    totals["bm"] += apply_span(rom, lines, pos, BASE + off, size, delta, "bm")
                    blocks = block_of(lines)
            pos += 1
        for body in twins:
            print(f"{seg}: no BM incrom twin for {body[:3]}")
        if done:
            path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
        print(f"{seg:8s}: {done:3d} spans")
    print(f"TOTAL: {totals['rs']} B (RS view), {totals['bm']} B (BM copies)")


if __name__ == "__main__":
    main()
