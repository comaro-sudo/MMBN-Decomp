#!/usr/bin/env python3
"""Batch 10 task 4: cutscene and camera-script tails, and the code_06 bogus anim_frame/cutscene decodes.

The leftover bytes, and many "cutscene scripts" before them, are other things (all reached by a pointer):
warp records (cutscene op 0x48), camera scripts (op 0x50), tile/palette animations (op 0x33 and the
dat_0807FB3C tables), sprite step tables (op 0x40), Thumb callbacks (op 0x47), NPC scripts, one map script, and small tables read by code. Each region below is replaced as a whole: the old
lines are located by address and checked by hash, the new ones are generated from the ROM.
Claude, 2026-12-25. Run from decomp/ after the other batch-10 tools (emit_b10_01.py included) (needs npc_switch_facing from include/b10_05.inc):
python3 tools/emit_b10_04.py   (a second run changes nothing)
"""
from pathlib import Path
import hashlib
import re
import struct
import sys

DECOMP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(DECOMP / "tools"))
import merge_bm  # noqa: E402
import emit_cutscene_scripts as csc  # noqa: E402
import emit_map_scripts as ms  # noqa: E402
import emit_npc_scripts as npc  # noqa: E402
import emit_b9_02 as b9  # noqa: E402

B = 0x08000000
D = 0xC  # BM - RS in code_05 and code_06
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()


# ---------------------------------------------------------------- reading
def u8(a, rom=rs):
    return rom[a - B]


def u16(a, rom=rs):
    return struct.unpack_from("<H", rom, a - B)[0]


def u32(a, rom=rs):
    return struct.unpack_from("<I", rom, a - B)[0]


def s16(v):
    return v - 0x10000 if v & 0x8000 else v


def same(a, b):
    """RS == BM for [a, b)."""
    assert rs[a - B:b - B] == bm[a - B + D:b - B + D], f"RS != BM at 0x{a:08X}..0x{b:08X}"


def versioned(r, b):
    return r if r == b else f"{r}+({b}-{r})*VERSION_BM"


def ptr(a):
    """The 32-bit word at a, as a symbol or number valid for both versions."""
    r, b = u32(a), u32(a + D, bm)
    f = csc.format_u32(r, b)
    assert f is not None, f"pointer at 0x{a:08X}"
    return versioned(*f) if isinstance(f, tuple) else f


def num(a, size=4):
    rd = {1: u8, 2: u16, 4: u32}[size]
    fmt = "0x%0" + str(2 * size) + "X"
    return versioned(fmt % rd(a), fmt % rd(a + D, bm))


def header(kind, a, b):
    return f"    @ {kind} 0x{a:08X}..0x{b:08X}"


def pad(a, b):
    assert rs[a - B:b - B] == bytes(b - a)
    same(a, b)
    return [f"    .fill {b - a}, 1, 0   @ alignment padding"] if b > a else []


# ---------------------------------------------------------------- parts: each returns [(address, lines)]
def p_pad(a, b):
    return [(a, pad(a, b))]


def p_inc(a, b):
    return [(a, [f"    incrom 0x{a - B:X}, 0x{b - a:X}"])]


def p_warp(a, b):
    out = []
    assert (b - a) == 16
    same(a, b)
    x, y, z = (u32(a + 4 + 4 * k) for k in range(3))
    out.append(header("warp record", a, b) + " (cutscene op 0x48)")
    out.append(f"    warp 0x{u8(a):02X}, 0x{u8(a + 1):02X}, 0x{u8(a + 2):02X}, 0x{u8(a + 3):02X}, "
               f"0x{x:08X}, 0x{y:08X}, 0x{z:08X}")
    return [(a, out)]


def p_pos3(a, b):
    assert (b - a) % 12 == 0
    same(a, b)
    return [(p, [f"    pos3 0x{u32(p):08X}, 0x{u32(p + 4):08X}, 0x{u32(p + 8):08X}"]) for p in range(a, b, 12)]


def p_cam(a, b):
    out = []
    while a < b:
        r = b9.decode_cam(a)
        if r is None:
            al = (a + 3) & ~3
            assert al > a and al <= b, f"camera script 0x{a:08X}"
            out.append((a, pad(a, al)))
            a = al
            continue
        assert r[0] <= b, f"camera script 0x{a:08X} passes the region end"
        out.append((a, [header("camera script", a, r[0])] + r[1]))
        a = r[0]
    return out


def csc_line(a):
    """(size, line, terminator) for the cutscene command at a; version-specific operands become expressions."""
    info = csc.decode_one(rs, a)
    assert info, f"cutscene command 0x{a:08X}"
    op, sz, ptrs, _, term = info
    r = csc.format_instr(rs, bm, a, D)
    if r is None:
        assert not ptrs and sz in (2, 3, 4, 5, 6, 10) and u8(a + D, bm) == op, f"cutscene command 0x{a:08X}"
        args = ", ".join(num(a + i, 1) for i in range(1, sz))
        r = (sz, f"    csc_b{sz - 1} 0x{op:02X}, {args}")
    return sz, r[1], term


def p_csc(a, b):
    out, start, lines = [], a, []
    while a < b:
        sz, line, term = csc_line(a)
        lines.append(line)
        a += sz
        if term or a >= b:
            assert a <= b, f"cutscene script 0x{start:08X} passes the region end"
            out.append((start, [header("cutscene script", start, a)] + lines))
            start, lines = a, []
    return out


def p_ms(a, b):
    out, start, lines = [], a, []
    while a < b:
        info = ms.decode_one(rs, a)
        assert info, f"map command 0x{a:08X}"
        sz, term = info[1], info[4]
        r = ms.format_instr(rs, bm, a, D)
        if r is None:
            assert info[0] == 0x23 and u8(a + D, bm) == 0x23, f"map command 0x{a:08X}"
            r = (sz, f"    ms_start_cutscene {ptr(a + 1)}, {num(a + 5)}")
        lines.append(r[1])
        a += sz
        if term:
            out.append((start, [header("map script", start, a)] + lines))
            start, lines = a, []
    assert a == b and not lines
    return out


def npc_one(a):
    """(size, line, terminator, branch targets) or None."""
    if u8(a) == 0x3F:
        n, lo, tg = 0, None, []
        while lo is None or a + 1 + 4 * n < lo:
            v = u32(a + 1 + 4 * n)
            if not a < v < a + 0x1000:
                break
            tg.append(v)
            lo = v if lo is None else min(lo, v)
            n += 1
        if n != 4:
            return None
        return 1 + 4 * n, "    npc_switch_facing " + ", ".join(ptr(a + 1 + 4 * k) for k in range(n)), True, tg
    r = npc.format_instr(rs, bm, a, D)
    if not r:
        return None
    spec = npc.NPC_SPEC[u8(a)]
    return r[0], r[1], spec[3], [u32(a + o) for o in spec[2]]


def p_npc(a, b, seeds):
    """Recursive decode from the spawn-list entries; unreached bytes between scripts must decode to a terminator."""
    ins, todo = {}, list(seeds)
    while todo:
        p = todo.pop()
        while a <= p < b and p not in ins:
            r = npc_one(p)
            assert r, f"npc command 0x{p:08X}"
            ins[p] = r
            todo += r[3]
            if r[2]:
                break
            p += r[0]
    p = a
    while p < b:
        if p in ins:
            p += ins[p][0]
            continue
        nxt = min([k for k in ins if k > p], default=b)
        while p < nxt:
            r = npc_one(p)
            assert r and p + r[0] <= nxt, f"npc tail 0x{p:08X} (next script 0x{nxt:08X})"
            ins[p] = r
            p += r[0]
        assert r[2], f"npc tail ending 0x{p:08X} has no terminator"
    out, start, lines, p = [], a, [], a
    while p < b:
        r = ins[p]
        lines.append(r[1])
        p += r[0]
        if r[2]:
            out.append((start, [header("npc script", start, p)] + lines))
            start, lines = p, []
    assert p == b and not lines
    return out


def p_tanim(a, b):
    """Tile/palette animation descriptors (TileAnim_Start): 12-byte header, then {value, frames} entries."""
    out = []
    start, lines = a, []
    while a < b:
        is_header = not lines and (u32(a + 4) >> 24) in (2, 3, 6) and u32(a + 4) > 0x02000000 and u8(a + 8) in (0, 4, 8, 12, 16, 20)
        if is_header:
            same(a + 8, a + 12)
            lines.append(f"    pal_anim {ptr(a)}, {ptr(a + 4)}, 0x{u8(a + 8):02X}, {u8(a + 9)}, "
                         f"0x{u8(a + 10):02X}, 0x{u8(a + 11):02X}")
            a += 12
            continue
        v = u32(a)
        if v == 0:
            lines.append("    pal_stop")
            a += 4
        elif v == 1:
            lines.append("    pal_loop")
            a += 4
        elif v == 2:
            lines.append(f"    pal_goto {ptr(a + 4)}")
            a += 8
        else:
            if v >> 24 == 0x80:
                same(a, a + 8)
                lines.append(f"    pal_color 0x{v & 0xFFFF:04X}, {u32(a + 4)}")
            else:
                assert v >> 24 == 8, f"tile anim entry 0x{a:08X}"
                lines.append(f"    pal_frame {ptr(a)}, {num(a + 4)}")
            a += 8
            continue
        out.append((start, [header("tile anim", start, a)] + lines))
        start, lines = a, []
    assert a == b
    if lines:  # the part ends right before a jump target: frames that run into the next block
        out.append((start, [header("tile anim", start, a)] + lines))
    return out


def p_animend(a, b):
    assert b - a == 4 and u32(a) == 0xFFFFFFFF == u32(a + D, bm)
    return [(a, ["    tile_anim_end"])]


def table(macro, size, fields, comment, per=1):
    """Fixed-size rows; fields = [(offset, width, signed)]."""
    def part(a, b):
        assert (b - a) % size == 0
        same(a, b)
        out = []
        for p in range(a, b, size):
            vals = []
            for off, width, signed in fields:
                v = {1: u8, 2: u16, 4: u32}[width](p + off)
                if signed:
                    bits = 8 * width
                    vals.append(str(v - (1 << bits) if v >> (bits - 1) else v))
                else:
                    vals.append(f"0x{v:0{2 * width}X}")
            line = f"    {macro} " + ", ".join(vals)
            out.append((p, ([header(comment, a, b)] if p == a else []) + [line]))
        return out
    return part


def rows(macro, width, per):
    def part(a, b):
        assert (b - a) % width == 0
        same(a, b)
        out = []
        step = width * per
        for p in range(a, b, step):
            vals = [f"0x{({1: u8, 2: u16, 4: u32}[width])(q):0{2 * width}X}" for q in range(p, min(p + step, b), width)]
            out.append((p, [f"    {macro} " + ", ".join(vals)]))
        return out
    return part


p_u8 = rows("u8_row", 1, 8)
p_u16 = rows("u16_row", 2, 4)
p_u32 = rows("u32_row", 4, 2)
p_step = table("sprite_step", 12, [(0, 1, False), (1, 1, False), (4, 4, False), (8, 4, False)], "sprite step table")
p_level = table("level_row", 8, [(0, 2, False), (2, 2, False), (4, 2, False), (6, 2, False)], "level rows")
p_fx = table("fx_step", 8, [(0, 2, True), (2, 2, True), (4, 2, True), (6, 2, False)], "effect steps")


def p_bar(a, b):
    same(a, b)
    out, start, lines = [], a, []
    while a < b:
        v, n = u8(a), u8(a + 1)
        lines.append(f"    bar_step {v - 256 if v & 0x80 else v}, {n}")
        a += 2
        if n == 0:
            out.append((start, [header("bar movement steps", start, a)] + lines))
            start, lines = a, []
    assert a == b and not lines
    return out


# Thumb callbacks of cutscene op 0x47 (handler sub_0802CC84: `bx` to the operand). L = literal pool word.
def L(a):
    return ("L", a)


def W(a):
    return ("W", a)


LEAF0 = ["movs r0, #0", "mov pc, lr"]
THUMB = {
    0x08089CB0: ["mov r1, sl", "ldr r1, [r1, #0x40]", "ldrb r1, [r1, #5]", "ldr r0, =0x08089CC8",
                 "ldrb r0, [r0, r1]", "ldrb r1, [r5, #4]", "lsls r1, r1, #1", "adds r0, r0, r1",
                 "strb r0, [r5, #7]", "movs r0, #0", "mov pc, lr", ".hword 0x0000", L(0x08089CC8),
                 W(0x08089CCC)],
    0x08089CD0: ["ldr r0, =0x08089CE4", "ldr r3, [r0, #0x50]", "ldr r1, [r0, #0x54]", "movs r2, #1",
                 "cmp r3, r1", "bne 1f", "movs r2, #0", "1:", "strb r2, [r5, #8]", "movs r0, #0",
                 "mov pc, lr", L(0x08089CE4)],
    0x08089CE8: ["movs r2, #4", "mov r1, sl", "ldr r1, [r1, #0x40]", "ldrb r1, [r1, #5]", "tst r1, r1",
                 "bne 1f", "ldrb r0, [r5, #4]", "cmp r0, #3", "bge 1f", "ldr r1, =0x08089D04",
                 "ldrb r2, [r1, r0]", "1:", "strb r2, [r5, #7]", "movs r0, #0", "mov pc, lr",
                 L(0x08089D04), W(0x08089D08)],
    0x080905EC: LEAF0,
    0x080907AC: LEAF0,
    0x080908B4: LEAF0,
    0x08090A70: LEAF0,
    0x08090B78: LEAF0,
    0x0809D2A8: ["ldrb r1, [r5, #4]", "ldr r0, =0x0809D2BC", "movs r2, #0x14", "muls r2, r1, r2",
                 "adds r0, r0, r2", "str r0, [r5, #0x34]", "ldrb r1, [r0, #0x10]", "strb r1, [r5, #5]",
                 "movs r0, #0", "mov pc, lr", L(0x0809D2BC)],
    0x0809D31C: ["mov r3, sl", "ldr r3, [r3, #0x40]", "ldrb r0, [r3, #8]", "strb r0, [r5, #4]",
                 "movs r0, #0", "mov pc, lr"],
    0x0809D548: ["ldrb r1, [r5, #4]", "ldr r0, =0x0809D574", "movs r2, #0x14", "muls r2, r1, r2",
                 "adds r0, r0, r2", "str r0, [r5, #0x34]", "ldrb r1, [r0, #0x13]", "strb r1, [r5, #5]",
                 "ldrb r1, [r0, #0x10]", "strb r1, [r5, #6]", "ldrb r1, [r0, #0x11]", "strb r1, [r5, #7]",
                 "mov r2, sl", "ldr r2, [r2, #0x40]", "ldrb r1, [r0, #0x12]", "cmp r1, #0xff", "beq 1f",
                 "strb r1, [r2, #0x12]", "movs r1, #0xff", "strb r1, [r2, #0x13]", "1:", "movs r0, #0",
                 "mov pc, lr", L(0x0809D574)],
}


def p_thumb(a, b):
    """Consecutive callbacks from a to b; the build compares the assembled bytes."""
    out = []
    while a < b:
        body = THUMB[a]
        lines = [f"    .global sub_{a:08X}", "    .thumb_func", f"sub_{a:08X}:"]
        p = a
        for ins in body:
            if isinstance(ins, tuple):
                kind, at = ins
                assert at == p, f"literal at 0x{p:08X}, expected 0x{at:08X}"
                if kind == "L":
                    lines.append(f"_{p:08X}:")
                    lines.append(f"    .word {ptr(p)}")
                else:  # byte table the literal points at
                    same(p, p + 4)
                    lines.append("    u8_row " + ", ".join(f"0x{u8(p + k):02X}" for k in range(4)))
                p += 4
                continue
            if ins.endswith(":"):
                lines.append(ins)
                continue
            lines.append("    " + re.sub(r"=0x([0-9A-F]{8})", r"_\1", ins))
            same(p, p + 2)
            p += 2
        out.append((a, lines))
        a = p
    assert a == b
    return out


def npc_from(*seeds):
    return lambda a, b: p_npc(a, b, seeds)


# ---------------------------------------------------------------- regions
def pw(a, b):
    """padding up to the word boundary, then one warp record."""
    w = (a + 3) & ~3
    return ([(p_pad, a, w)] if w > a else []) + [(p_warp, w, w + 16)] + ([(p_pad, w + 16, b)] if b > w + 16 else [])


WARPS = [  # (region start, region end): optional padding + warp record
    (0x08085DE5, 0x08085DF8), (0x08086683, 0x08086694), (0x08086A5D, 0x08086A70), (0x080871B4, 0x080871C4),
    (0x0808738C, 0x0808739C), (0x080878E8, 0x080878F8), (0x080879E5, 0x080879F8), (0x08087C76, 0x08087C88),
    (0x08087D30, 0x08087D40), (0x08087FCE, 0x08087FE0), (0x080881F4, 0x08088204), (0x080884EB, 0x080884FC),
    (0x0808CF87, 0x0808CF98), (0x08091A7F, 0x08091A90), (0x0809225C, 0x0809226C), (0x08092938, 0x08092948),
    (0x08092A54, 0x08092A64), (0x08092CF8, 0x08092D08), (0x08092D70, 0x08092D80), (0x08093142, 0x08093154),
    (0x08093590, 0x080935A0), (0x08093798, 0x080937A8), (0x08093B74, 0x08093B84), (0x08093CA0, 0x08093CB0),
    (0x08093F68, 0x08093F78), (0x080940DD, 0x080940F0), (0x080941C0, 0x080941D0), (0x080950B4, 0x080950C4),
    (0x0809513B, 0x0809514C), (0x080957C5, 0x080957D8), (0x08095868, 0x08095878), (0x08095A1A, 0x08095A2C),
    (0x08095ACC, 0x08095ADC), (0x08095F3D, 0x08095F50), (0x08095FDD, 0x08095FF0), (0x08096C2F, 0x08096C40),
    (0x08096E88, 0x08096E98), (0x08096F47, 0x08096F58), (0x080971E5, 0x080971F8), (0x080972A4, 0x080972B4),
    (0x0809765F, 0x08097670), (0x08097836, 0x08097848), (0x08097D88, 0x08097D98), (0x08097E43, 0x08097E54),
    (0x08097EFB, 0x08097F0C), (0x080984ED, 0x08098500), (0x08098678, 0x08098688), (0x08098BDE, 0x08098BF0),
    (0x08098D54, 0x08098D64),
]
CAMERAS = [
    (0x0808B928, 0x0808B94C), (0x0808BFCC, 0x0808BFE0), (0x0808C4C4, 0x0808C4E0), (0x0808D9CC, 0x0808D9E0),
    (0x0808FB18, 0x0808FB2C), (0x080926DC, 0x08092700), (0x08092D80, 0x08092D9C), (0x080952B8, 0x080952CC),
    (0x08095C54, 0x08095C68), (0x080998E2, 0x080998F8), (0x08099B58, 0x08099BA4), (0x08099E10, 0x08099E36),
    (0x0809A0F5, 0x0809A10C), (0x0809A454, 0x0809A47A), (0x0809AA44, 0x0809AA74),
    (0x0809AC80, 0x0809ACA6), (0x0809AF10, 0x0809AF24), (0x0809B54C, 0x0809B560),
    (0x0809B7E0, 0x0809B806), (0x0809CA01, 0x0809CA47),
]
REGIONS = [
    (a, b, [(p_pad, a, a + 1), (p_cam, a + 1, b)]) for a, b in ((0x0809A723, 0x0809A74C), (0x0809AFEB, 0x0809B024))
] + [(a, b, pw(a, b)) for a, b in WARPS] + [(a, b, [(p_cam, a, b)]) for a, b in CAMERAS] + [
    (a, b, [(k, a, b)]) for k, a, b in (
        (p_tanim, 0x0807F670, 0x0807F700), (p_tanim, 0x0807F810, 0x0807F8A0), (p_tanim, 0x0807FA00, 0x0807FA90),
        (p_ms, 0x08083399, 0x08083465), (p_step, 0x08086548, 0x080865A8), (p_csc, 0x08086543, 0x08086548),
        (p_csc, 0x080893F4, 0x080893FF), (p_u16, 0x08089690, 0x08089698), (p_u16, 0x0808A00C, 0x0808A014),
        (p_tanim, 0x0808AFC8, 0x0808B0B4), (p_animend, 0x08088134, 0x08088138),
        (p_animend, 0x0808B698, 0x0808B69C), (p_csc, 0x0808BBEA, 0x0808BC0E), (p_tanim, 0x0808BCE0, 0x0808BD30),
        (p_tanim, 0x0808BD30, 0x0808BD80), (p_csc, 0x0808D308, 0x0808D3AF), (p_csc, 0x0808D468, 0x0808D521),
        (p_tanim, 0x0808DE28, 0x0808DF08), (p_u16, 0x08091FC4, 0x08091FD0), (p_tanim, 0x0809671C, 0x08096754),
        (p_csc, 0x0809CCC3, 0x0809CCC6), (p_csc, 0x0809D242, 0x0809D245), (p_csc, 0x0809D29C, 0x0809D2A0),
        (p_u32, 0x0809DE28, 0x0809DE48), (p_tanim, 0x0809EBB0, 0x0809EBDC), (p_u32, 0x0809EE44, 0x0809EE4C),
        (p_u16, 0x0809F2A8, 0x0809F2B0), (p_u16, 0x0809F2E4, 0x0809F2EC), (p_u16, 0x0809F448, 0x0809F450),
        (p_u16, 0x0809F47C, 0x0809F48C), (p_u32, 0x0809FB90, 0x0809FB9C), (p_u32, 0x080A07F4, 0x080A07FC),
        (p_bar, 0x080A24F0, 0x080A2538), (p_level, 0x080A47EC, 0x080A481C), (p_fx, 0x080A5334, 0x080A5354),
        (p_u16, 0x080A581C, 0x080A5844), (p_u32, 0x080AF000, 0x080AF018),
    )
] + [
    (0x080823DC, 0x08082420, [(p_inc, 0x080823DC, 0x080823E0), (p_tanim, 0x080823E0, 0x08082420)]),
    (0x0808627A, 0x08086294, [(p_csc, 0x0808627A, 0x08086284), (p_warp, 0x08086284, 0x08086294)]),
    (0x08086427, 0x0808643C, [(p_csc, 0x08086427, 0x0808642C), (p_warp, 0x0808642C, 0x0808643C)]),
    (0x08086D05, 0x08086D24, pw(0x08086D05, 0x08086D18) + [(p_pos3, 0x08086D18, 0x08086D24)]),
    (0x08086F27, 0x08086F50, pw(0x08086F27, 0x08086F38) + [(p_pos3, 0x08086F38, 0x08086F50)]),
    (0x08088138, 0x08088178, [(p_tanim, 0x08088138, 0x08088168), (p_warp, 0x08088168, 0x08088178)]),
    (0x0808940A, 0x08089414, [(p_csc, 0x0808940A, 0x08089412), (p_pad, 0x08089412, 0x08089414)]),
    (0x08089CAF, 0x08089D0C, [(p_pad, 0x08089CAF, 0x08089CB0), (p_thumb, 0x08089CB0, 0x08089D0C)]),
    (0x080905EA, 0x080905F0, [(p_pad, 0x080905EA, 0x080905EC), (p_thumb, 0x080905EC, 0x080905F0)]),
    (0x080907AB, 0x080907B0, [(p_pad, 0x080907AB, 0x080907AC), (p_thumb, 0x080907AC, 0x080907B0)]),
    (0x080908B3, 0x080908B8, [(p_pad, 0x080908B3, 0x080908B4), (p_thumb, 0x080908B4, 0x080908B8)]),
    (0x08090A6F, 0x08090A74, [(p_pad, 0x08090A6F, 0x08090A70), (p_thumb, 0x08090A70, 0x08090A74)]),
    (0x08090B77, 0x08090B7C, [(p_pad, 0x08090B77, 0x08090B78), (p_thumb, 0x08090B78, 0x08090B7C)]),
    (0x08096A66, 0x08096A72, [(p_pad, 0x08096A66, 0x08096A68), (p_cam, 0x08096A68, 0x08096A72)]),
    (0x0809908E, 0x080990A8, [(p_csc, 0x0809908E, 0x08099096), (p_pad, 0x08099096, 0x08099098),
                              (p_warp, 0x08099098, 0x080990A8)]),
    (0x0809D2A7, 0x0809D2C0, [(p_pad, 0x0809D2A7, 0x0809D2A8), (p_thumb, 0x0809D2A8, 0x0809D2C0)]),
    (0x0809D31A, 0x0809D328, [(p_pad, 0x0809D31A, 0x0809D31C), (p_thumb, 0x0809D31C, 0x0809D328)]),
    (0x0809D546, 0x0809D578, [(p_pad, 0x0809D546, 0x0809D548), (p_thumb, 0x0809D548, 0x0809D578)]),
    # A 4-byte table of sub_08089EF8 and the cutscene of the code_04d map scripts (was split by a .if block).
    (0x08089F10, 0x08089F9C, [(p_u8, 0x08089F10, 0x08089F14), (p_csc, 0x08089F14, 0x08089F98),
                              (p_inc, 0x08089F98, 0x08089F9C)]),
    # A lone cam_end (op 0x50 target) and the cutscene started by sub code at dat_0808D1C9 (was a .word).
    (0x0808D1C8, 0x0808D234, [(p_cam, 0x0808D1C8, 0x0808D1C9), (p_csc, 0x0808D1C9, 0x0808D234)]),
    # Two warp records and NPC scripts of the spawn lists in code_04d (dat_08069888 and after). The blocks
    # between and after these two regions are tools/emit_b10_05.py's, which runs first.
    (0x0809E46C, 0x0809E5E0, [(p_warp, 0x0809E46C, 0x0809E47C), (p_warp, 0x0809E47C, 0x0809E48C),
                              (npc_from(0x0809E48C, 0x0809E5B7), 0x0809E48C, 0x0809E5E0)]),
    (0x0809E7E3, 0x0809E9A4, [(npc_from(0x0809E7E3, 0x0809E808, 0x0809E835, 0x0809E862, 0x0809E870,
                                        0x0809E97B), 0x0809E7E3, 0x0809E9A4)]),
]


# ---------------------------------------------------------------- locating lines by address
def load_macros():
    macros = {}
    for f in sorted((DECOMP / "include").glob("*.inc")):
        name, body = None, []
        for l in f.read_text(encoding="utf-8").split("\n"):
            s = l.split("@")[0].strip()
            if s.startswith(".macro"):
                name, body = s.split()[1].rstrip(","), []
            elif s == ".endm" and name:
                macros[name], name = body, None
            elif name:
                body.append(s)
    return macros


MACROS = load_macros()


def size_of(s):
    """Bytes a data line assembles to, or None (an instruction, or unknown)."""
    op = s.split()[0]
    rest = s[len(op):].strip()
    n = len(rest.split(",")) if rest else 0
    unit = {".byte": 1, ".hword": 2, ".2byte": 2, ".word": 4, ".4byte": 4}
    if op in unit:
        return unit[op] * n
    if op == ".fill":
        p = [x.strip() for x in rest.split(",")]
        return int(p[0], 0) * (int(p[1], 0) if len(p) > 1 else 1)
    if op == "cam_tail":
        return n
    if op in ("u16_row", "u32_row", "u8_row"):
        return {"u16_row": 2, "u32_row": 4, "u8_row": 1}[op] * n
    body = MACROS.get(op)
    if body is None:
        return None
    total, stack, i = 0, [], 0
    while i < len(body):
        b = body[i]
        if b.startswith(".if"):
            stack.append("VERSION_BM" not in b)
        elif b == ".else":
            stack[-1] = not stack[-1]
        elif b == ".endif":
            stack.pop()
        elif b.startswith(".irp"):
            j = body.index(".endr", i)
            inner = [size_of(x) for x in body[i + 1:j]]
            if None in inner:
                return None
            total += sum(inner) * (len(b.split(",")) - 1)
            i = j
        elif all(stack) and b:
            z = size_of(b)
            if z is None:
                return None
            total += z
        i += 1
    return total


INC = re.compile(r"^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)")
HDR = re.compile(r"^\s*@ (?:[a-z0-9\- ]+?) 0x(08[0-9A-F]{6})\.\.0x|^\s*@ (?:gap-filled|script tail)[^0]*0x(08[0-9A-F]{6})")
LBL = re.compile(r"^(?:dat|sub)_(08[0-9A-F]{6}):")


def address_map(lines):
    """RS address of each line (None where unknown), from incrom/header/label anchors and data sizes."""
    out, cur, stack = [None] * (len(lines) + 1), None, []
    for i, l in enumerate(lines):
        s = l.split("@")[0].strip()
        if s.startswith(".if"):
            stack.append("VERSION_BM" in s and "== 0" not in s)
        elif s == ".else" and stack:
            stack[-1] = not stack[-1]
        elif s == ".endif" and stack:
            stack.pop()
        if s.startswith((".if", ".else", ".endif")) or any(stack):
            out[i] = cur
            continue
        m, h, lb = INC.match(l), HDR.match(l), LBL.match(s)
        if m:
            cur = B + int(m[1], 16)
        elif h:
            cur = int(h[1] or h[2], 16)
        elif lb:
            cur = int(lb[1], 16)
        out[i] = cur
        if m:
            cur += int(m[2], 16)
        elif s and not lb and not s.startswith((".global", ".thumb", ".set", ".include")):
            z = size_of(s)
            cur = None if z is None or cur is None else cur + z
    out[len(lines)] = cur
    for i in range(len(lines) - 1, -1, -1):  # a data word after code, before an anchor: count back
        if out[i] is None and out[i + 1] is not None and lines[i].strip().startswith((".word ", ".4byte ")):
            out[i] = out[i + 1] - 4
    return out


# ---------------------------------------------------------------- old text hashes (main @ 8fff0a0)
HASHES = {
    0x0807F670: "77a21d048babda95",
    0x0807F810: "bb42e17e376266fa",
    0x0807FA00: "34510b6557765b62",
    0x080823DC: "82d19e428b435862",
    0x08083399: "a2c8d28c5044433a",
    0x08085DE5: "85c5beb8b19c6878",
    0x0808627A: "1919f89d23274a4f",
    0x08086427: "2575835e2909ced5",
    0x08086543: "5e96fcaae6f416a7",
    0x08086548: "ca8cbe4c4f700a49",
    0x08086683: "bd00047bce69d0da",
    0x08086A5D: "e95783842622802e",
    0x08086D05: "5f2086fdbc16ee38",
    0x08086F27: "abce5236d8d79d85",
    0x080871B4: "84e65b84641468b0",
    0x0808738C: "622d274d2356d9d8",
    0x080878E8: "3939b6b817e587ea",
    0x080879E5: "8c67ccf80e177df3",
    0x08087C76: "a14a118d3b5f9be3",
    0x08087D30: "5a07a82cbaf7a1eb",
    0x08087FCE: "b6f79356f4fccd5b",
    0x08088134: "3b0d76dc73bec249",
    0x08088138: "1da96e86f1b3768f",
    0x080881F4: "52a82727460f4e9e",
    0x080884EB: "8cd3882c5dbf0c6f",
    0x080893F4: "eb6c57d5be6d72ae",
    0x0808940A: "49ae51930bd2cce6",
    0x08089690: "c1bb2abbd5f8ec76",
    0x08089CAF: "eb268dbb8ae9bd32",
    0x08089F10: "9942471eaf242c4f",
    0x0808A00C: "4a1fb80435f82468",
    0x0808AFC8: "0078c743936317bb",
    0x0808B698: "630133f2abb5d902",
    0x0808B928: "9928399b2118ba51",
    0x0808BBEA: "1bd352b7d27f4ea4",
    0x0808BCE0: "d6a914446a44a796",
    0x0808BD30: "2e6d5bf662e0ad44",
    0x0808BFCC: "f0fd9d8af27a6743",
    0x0808C4C4: "902d59cd64da4e0a",
    0x0808CF87: "60fcf304ed58bf56",
    0x0808D1C8: "5af1eada434f6f5e",
    0x0808D308: "1535e2ff8ee243d9",
    0x0808D468: "1a5aaf0447b41433",
    0x0808D9CC: "196020d6b455f86c",
    0x0808DE28: "aaa8d2c459b412db",
    0x0808FB18: "0f61f9d59414b7bb",
    0x080905EA: "2c73149be1f6561c",
    0x080907AB: "f8766f0a03177180",
    0x080908B3: "2ccd4b587c968356",
    0x08090A6F: "bd1bbc0ab0de6257",
    0x08090B77: "f7f722c8a76aecee",
    0x08091A7F: "0a2576e1fcb3b435",
    0x08091FC4: "0ed336bc3f1ac17e",
    0x0809225C: "e98adfb5ed33203b",
    0x080926DC: "f2f6c64deddea562",
    0x08092938: "6e7b752affd04d0f",
    0x08092A54: "2767556382e372fa",
    0x08092CF8: "3f49b3ecfda7e0d7",
    0x08092D70: "4ad70a407f2950bd",
    0x08092D80: "097b49b5d6516321",
    0x08093142: "8f0e33906915bb8b",
    0x08093590: "428328889de8a5f6",
    0x08093798: "29c5f14a8bb2becf",
    0x08093B74: "51175a71ae44795f",
    0x08093CA0: "e9812efc1186def7",
    0x08093F68: "c6db7d0b29c27bb1",
    0x080940DD: "048a3c28a4f659ea",
    0x080941C0: "785348feac9b7857",
    0x080950B4: "5433a30552cb7f21",
    0x0809513B: "bc79ff74136a20ed",
    0x080952B8: "4ef522cb4e5f9d7d",
    0x080957C5: "603e0a2375c0e1d5",
    0x08095868: "d2e7ac4774aa6643",
    0x08095A1A: "01485ab4dad2a727",
    0x08095ACC: "5648a3e228cc6a83",
    0x08095C54: "be7dbd57a196bcda",
    0x08095F3D: "057a90898a0e9005",
    0x08095FDD: "d3eb08d6c52b186a",
    0x0809671C: "49034903411086f0",
    0x08096A66: "8e5b39b265ee9148",
    0x08096C2F: "dc525321b4bf3ff7",
    0x08096E88: "36bc72c17d098fee",
    0x08096F47: "06a240cba60944a4",
    0x080971E5: "4a23d7a52ae6a8a7",
    0x080972A4: "22efcdf1524fd9d6",
    0x0809765F: "19e59f7e0fb2e5a4",
    0x08097836: "5b7b6ce13693c70e",
    0x08097D88: "2edb52b7147442da",
    0x08097E43: "3497a4d7fec24f84",
    0x08097EFB: "12aee7781841e2e7",
    0x080984ED: "e1afe317fa8df0d9",
    0x08098678: "fa634ac365c363ad",
    0x08098BDE: "05e3f6b0ad9eb786",
    0x08098D54: "8497cf7bc96715cb",
    0x0809908E: "d24dca9fd03fb645",
    0x080998E2: "6daa18e14f291d91",
    0x08099B58: "c725e1231b5560b0",
    0x08099E10: "62e81169f6c8cbbf",
    0x0809A0F5: "11edb8ba428c1cdc",
    0x0809A454: "0b5a70b367a96be6",
    0x0809A723: "f14eaf205f565754",
    0x0809AA44: "1c8bb0181099259e",
    0x0809AC80: "ba3697bb40f51614",
    0x0809AF10: "f72e0b8e4fd7b9c1",
    0x0809AFEB: "96b89854ec6c8de3",
    0x0809B54C: "446a6968a9680df5",
    0x0809B7E0: "6734cfc9f52061d6",
    0x0809CA01: "fc16f04e34fdc427",
    0x0809CCC3: "03a86c581f4d8311",
    0x0809D242: "2974a4f6b8139c1d",
    0x0809D29C: "4f496d4803554312",
    0x0809D2A7: "d68bf3b9223b4584",
    0x0809D31A: "7dc24948c2e5341c",
    0x0809D546: "501c08e9fcad6d9e",
    0x0809DE28: "21c22b3f92d44ccb",
    0x0809E46C: "a87b56a28c31efc6",
    0x0809E7E3: "b228e4888044cc63",
    0x0809EBB0: "a3d4a2e06168e7de",
    0x0809EE44: "11e1a88c85d6713c",
    0x0809F2A8: "64c32c3311be043c",
    0x0809F2E4: "1244cabdad0651a5",
    0x0809F448: "f70cccb403ff5d2b",
    0x0809F47C: "520dab6bc80f16eb",
    0x0809FB90: "b4d569df53aec4c6",
    0x080A07F4: "36d4a8d3c14323ea",
    0x080A24F0: "304fc7c9cdc9ccd0",
    0x080A47EC: "17cc0c7954188ea9",
    0x080A5334: "e1977e8f8601a6af",
    0x080A581C: "bc433a3bd4a6cdde",
    0x080AF000: "fb65b0aaf5242d24",
}


def build(a, b, parts):
    out = []
    for fn, x, y in parts:
        out += fn(x, y)
    return out


def marker(a, b):
    return f"    @ b10-04 0x{a:08X}..0x{b:08X}"


def main():
    record = "--record" in sys.argv
    done = skipped = 0
    for seg in ("code_05", "code_06"):
        path = DECOMP / f"asm/{seg}.s"
        lines = path.read_text(encoding="utf-8").split("\n")
        lo, hi = (0x08073A8C, 0x08094758) if seg == "code_05" else (0x08094758, 0x080B01DE)
        for a, b, parts in sorted((r for r in REGIONS if lo <= r[0] < hi), key=lambda r: r[0], reverse=True):
            if marker(a, b) in lines:
                continue
            amap = address_map(lines)
            i = next((k for k, v in enumerate(amap) if v == a), None)
            if i is None:
                raise SystemExit(f"0x{a:08X}: start is not a line boundary")
            j = next((k for k in range(i + 1, len(lines) + 1) if amap[k] == b), None)
            if j is None:
                raise SystemExit(f"0x{a:08X}..0x{b:08X}: end is not a line boundary")
            while (j < len(lines) and lines[j].strip() == ".endif"
                   and sum(x.strip().startswith(".if") for x in lines[i:j])
                   > sum(x.strip() == ".endif" for x in lines[i:j])):
                j += 1
            old = lines[i:j]
            labels = {}
            for k in range(i, j):
                m = LBL.match(lines[k])
                if m and int(m[1], 16) == amap[k]:  # not one of a .if VERSION_BM branch
                    labels[lines[k].split(":")[0]] = (amap[k], lines[k])
            items = build(a, b, parts)
            new, placed = [marker(a, b)], set()
            for addr, body in items:
                for name, (at, text) in labels.items():
                    if at == addr and not any(x.startswith(name + ":") for x in body):
                        glob = f"    .global {name}"
                        new += [text] if len(new) == 1 and lines[i - 1] == glob else [glob, text]
                        placed.add(name)
                    elif at == addr:
                        placed.add(name)
                new += body
            digest = hashlib.sha1("\n".join(old).encode()).hexdigest()[:16]
            if record:
                HASHES[a] = digest
                lost = set(labels) - placed
                if lost:
                    print(f"0x{a:08X}: labels not on a boundary: {sorted(lost)}")
            elif HASHES.get(a) != digest:
                print(f"skipped 0x{a:08X}..0x{b:08X}: the old lines changed")
                skipped += 1
                continue
            lines[i:j] = new
            done += 1
        if not record:
            path.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    if record:
        print("HASHES = {")
        for a in sorted(HASHES):
            print(f'    0x{a:08X}: "{HASHES[a]}",')
        print("}")
    print(f"b10-04: {done} regions rewritten, {skipped} skipped")


if __name__ == "__main__":
    main()
