#!/usr/bin/env python3
"""Batch 8 task 7: camera scripts and warp records hidden in the incrom gaps of code_05
(RS 0x080882A4..0x08090237), found through cutscene ops 0x50 and 0x48.

Cutscene op 0x50 (handler sub_0802CDB8), with mode byte 0 and a u32 pointer, stores the pointer in
[r5+0x3C] and calls sub_0802BDE8, which starts a *camera script*: pointer in 0x0200A4E0, stepped by
sub_0802BE0C through the handler table dat_0802BE2C. The opcode byte is the table index * 4. The generic
cutscene decoder read these scripts as cutscene ops (or left them incrom after a csc_jump/csc_end).
Ops (size in bytes; names tentative, sizes and operand widths verified from the handlers):
  0x00 bcam_set x,y,z (7: s16 each, stored <<12 at [sl+0xC]+0x2C..0x34)   0x04 bcam_scroll frames,dx,dy,dz (9)
  0x08 bcam_end (1, stops the script)   0x0C bcam_wait frames (3)   0x10 bcam_b2 (3)   0x14 bcam_chase (1: ease
  to the player until it arrives)   0x18 bcam_text id,ptr (6: OpenCustomDialogue)   0x1C bcam_wait_text (1)
  0x20 bcam_tile_anim ptr (5: TileAnim_Start)   0x24 bcam_tile_stop id (2)   0x28 bcam_b2 (3)   0x2C bcam_op (1)
  0x30/0x34 bcam_h16 (3)   0x38 bcam_b2 (3: music fade-out)   0x3C bcam_music id (3)   0x40 bcam_var ptr (5: RAM).
Cutscene op 0x48 (handler sub_0802CC9C) takes a pointer at +3 (flags without 0x40/0x80) to a 16-byte
warp record ({group, map, flags, facing, x, y, z}, the `warp` macro, tentative: it is stored at
[[sl+0x14]+0x14] like the table warps).
A camera script is decoded only when an op 0x50 (mode 0) in code_05/code_06 points at it, it decodes
cleanly to bcam_end, RS == BM (apart from pointers), and the spans it covers are plain incrom or the
cutscene block the old decode made of it. Macros: include/b8_07.inc.
Claude, 2026-12-13. Run from decomp/: python3 tools/emit_b8_07.py
"""
from pathlib import Path
import re
import struct
import sys

DECOMP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(DECOMP / "tools"))
import emit_cutscene_scripts as csc  # noqa: E402

B = 0x08000000
D = 0xC
LO, HI = 0x080882A4, 0x08090237
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()

# op -> (size, kind)
CAM = {0x00: 7, 0x04: 9, 0x08: 1, 0x0C: 3, 0x10: 3, 0x14: 1, 0x18: 6, 0x1C: 1, 0x20: 5, 0x24: 2,
       0x28: 3, 0x2C: 1, 0x30: 3, 0x34: 3, 0x38: 3, 0x3C: 3, 0x40: 5}

HDR = re.compile(r"^    @ (cutscene|camera) script 0x([0-9A-F]{8})\.\.0x([0-9A-F]{8})")
INC = re.compile(r"^    incrom 0x([0-9A-Fa-f]+), 0x([0-9A-Fa-f]+)$")


def s16(v):
    return v - 0x10000 if v >= 0x8000 else v


def u32(a):
    r = struct.unpack_from("<I", rs, a - B)[0]
    b = struct.unpack_from("<I", bm, a - B + D)[0]
    s = csc.format_u32(r, b)
    if s is None:
        raise ValueError("pointer")
    if isinstance(s, tuple):
        s = f"{s[0]}+({s[1]}-{s[0]})*VERSION_BM"
    return s


def decode_cam(t):
    """Return (end, lines) or None."""
    a, out = t, []
    while True:
        o = rs[a - B]
        if o not in CAM:
            return None
        n = CAM[o]
        if a + n - B > len(rs) or a - B + D + n > len(bm):
            return None
        raw_r, raw_b = rs[a - B:a - B + n], bm[a - B + D:a - B + D + n]
        ptr_at = {0x18: 2, 0x20: 1, 0x40: 1}.get(o)
        for i in range(n):
            if ptr_at is not None and ptr_at <= i < ptr_at + 4:
                continue
            if raw_r[i] != raw_b[i]:
                return None
        h = lambda k: struct.unpack_from("<H", raw_r, k)[0]
        try:
            if o == 0x00:
                ln = f"    bcam_set {s16(h(1))}, {s16(h(3))}, {s16(h(5))}"
            elif o == 0x04:
                ln = f"    bcam_scroll {h(1)}, {s16(h(3))}, {s16(h(5))}, {s16(h(7))}"
            elif o == 0x08:
                ln = "    bcam_end"
            elif o == 0x0C:
                ln = f"    bcam_wait {h(1)}"
            elif o == 0x14:
                ln = "    bcam_chase"
            elif o == 0x18:
                ln = f"    bcam_text 0x{raw_r[1]:02X}, {u32(a + 2)}"
            elif o == 0x1C:
                ln = "    bcam_wait_text"
            elif o == 0x20:
                ln = f"    bcam_tile_anim {u32(a + 1)}"
            elif o == 0x24:
                ln = f"    bcam_tile_stop 0x{raw_r[1]:02X}"
            elif o == 0x3C:
                ln = f"    bcam_music 0x{h(1):04X}"
            elif o == 0x40:
                ln = f"    bcam_var {u32(a + 1)}"
            elif o in (0x30, 0x34):
                ln = f"    bcam_h16 0x{o:02X}, 0x{h(1):04X}"
            elif n == 1:
                ln = f"    bcam_op 0x{o:02X}"
            else:
                ln = f"    bcam_b2 0x{o:02X}, 0x{raw_r[1]:02X}, 0x{raw_r[2]:02X}"
        except ValueError:
            return None
        out.append(ln)
        a += n
        if o == 0x08:
            return a, out
        if len(out) > 200:
            return None


def spans(lines):
    sp, i = [], 0
    while i < len(lines):
        m = HDR.match(lines[i])
        if m:
            j = i + 1
            while j < len(lines) and re.match(r"^    (csc_|bcam_|\.byte )", lines[j]):
                j += 1
            sp.append((int(m[2], 16), int(m[3], 16), i, j, m[1]))
            i = j
            continue
        m = INC.match(lines[i])
        if m:
            a = B + int(m[1], 16)
            sp.append((a, a + int(m[2], 16), i, i + 1, "inc"))
        i += 1
    return sp


def rewrite(lines, t, e, new):
    """Replace [t, e) with `new` lines; return new line list or None when the layout does not fit."""
    sp = [s for s in spans(lines) if s[0] < e and s[1] > t]
    if not sp:
        return None
    for a, b in zip(sp, sp[1:]):
        if a[1] != b[0] or a[3] != b[2]:
            return None
    if sp[0][0] > t or sp[-1][1] < e:
        return None
    pre = post = []
    if sp[0][0] < t:
        if sp[0][4] != "inc":
            return None
        pre = [f"    incrom 0x{sp[0][0] - B:X}, 0x{t - sp[0][0]:X}"]
    if sp[-1][1] > e:
        if sp[-1][4] != "inc":
            return None
        post = [f"    incrom 0x{e - B:X}, 0x{sp[-1][1] - e:X}"]
    for s in sp[1:-1]:
        pass
    for s in (sp[0], sp[-1]):
        if s[4] != "inc" and (s[0] < t or s[1] > e):
            return None
    return lines[:sp[0][2]] + pre + new + post + lines[sp[-1][3]:]


def main() -> None:
    path = DECOMP / "asm/code_05.s"
    text = path.read_text(encoding="utf-8")
    cams, warps = set(), set()
    for seg in ("code_05", "code_06"):
        txt = text if seg == "code_05" else (DECOMP / "asm/code_06.s").read_text(encoding="utf-8")
        for m in re.finditer(r"csc_b1_ptr 0x50, 0x00, dat_([0-9A-F]{8})", txt):
            cams.add(int(m[1], 16))
        for m in re.finditer(r"csc_b2_ptr 0x48, 0x([0-9A-F]{2}), 0x[0-9A-F]{2}, dat_([0-9A-F]{8})", txt):
            if not int(m[1], 16) & 0xC0:
                warps.add(int(m[2], 16))
    for t in sorted(cams | warps):
        if t in warps:
            if not LO <= t < HI:
                continue
            e = t + 16
            if re.search(rf"^    @ warp record 0x{t:08X}", text, re.M):
                continue
            if rs[t - B:e - B] != bm[t - B + D:e - B + D]:
                print(f"0x{t:08X}: warp record differs RS/BM, skipped")
                continue
            g, mp, fl, fc, x, y, z = struct.unpack_from("<4B3i", rs, t - B)
            new = [f"    @ warp record 0x{t:08X}..0x{e:08X} (target of cutscene op 0x48)",
                   f"    warp 0x{g:02X}, 0x{mp:02X}, 0x{fl:02X}, 0x{fc:02X}, {x}, {y}, {z}"]
            kind = "warp"
        else:
            if not LO <= t < HI:
                continue
            if re.search(rf"^    @ camera script 0x{t:08X}", text, re.M):
                continue
            r = decode_cam(t)
            if r is None:
                print(f"0x{t:08X}: not a clean camera script, skipped")
                continue
            e, body = r
            new = [f"    @ camera script 0x{t:08X}..0x{e:08X}"] + body
            kind = "camera"
        lines = text.split("\n")
        res = rewrite(lines, t, e, new)
        if res is None:
            print(f"0x{t:08X}: {kind} does not fit the incrom/cutscene spans, skipped")
            continue
        text = "\n".join(res)
        print(f"0x{t:08X}: {kind} {e - t} B")
    path.write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
