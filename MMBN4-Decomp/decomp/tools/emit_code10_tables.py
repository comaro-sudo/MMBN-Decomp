#!/usr/bin/env python3
"""Emit two code_10 data blocks (docs/re/m4a-tables.md; neither is an m4a table):

- BN4_DRIFT_SPEED_LIMITS (RS 0x0810FA08, 5 words) and the five drift-speed arrays (RS 0x0810FA34, the
  incrom of 0x1F8 bytes; array 4 continues in the .4byte 0x02020202 lines after it): a background's diagonal
  drift step per frame, read by sub_0810F99C. The arrays are written as run-length `.fill count, 1, value`
  lines, with a label at each array start.
- BN4_SLIDE_SCRIPT (RS 0x081105C4, 504 B): an op stream run by sub_0811034C (ops are byte offsets into
  dat_08110364): 0x00 show image id/col/tiles, 0x04 wait n*64 frames, 0x08 wait n frames, 0x0C end,
  0x10 closing frame, 0x14/0x18/0x1C/0x20 show an image after storing a runtime value. Probably the staff
  credits (tentative). Parsed op by op; ends with 2 bytes of padding.

code_10 is hand-maintained (regen.sh skips it), so this runs once; it does nothing if the incroms are gone.
Content RS == BM (BM = RS + 0x14 here).
Claude, 2026-11-29. Run from decomp/: python3 tools/emit_code10_tables.py
"""
from pathlib import Path
import itertools
import struct

DECOMP = Path(__file__).resolve().parents[1]
B, D = 0x08000000, 0x14
ARRAYS = [0x10FA34, 0x10FAB8, 0x10FB1C, 0x10FB64, 0x10FBB4]


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_10.s"
    text = path.read_text(encoding="utf-8")
    jobs = 0
    lim = "    incrom 0x10FA08, 0x14\n"
    if text.count(lim) == 1:
        assert rs[0x10FA08:0x10FA1C] == bm[0x10FA08 + D:0x10FA1C + D]
        w = struct.unpack_from("<5I", rs, 0x10FA08)
        text = text.replace(lim, "    .word " + ", ".join(str(v) for v in w) + "   @ last valid index of drift arrays 0-4\n", 1)
        jobs += 1
    arr = "    incrom 0x10FA34, 0x1F8\n"
    if text.count(arr) == 1:
        end = 0x10FA34 + 0x1F8
        assert rs[0x10FA34:end] == bm[0x10FA34 + D:end + D]
        out = []
        bounds = ARRAYS + [end]
        for k, (a, b) in enumerate(zip(bounds, bounds[1:])):
            if a != 0x10FA34:
                out += [f"    .global dat_{B + a:08X}", f"dat_{B + a:08X}:   @ drift array {k}"]
            else:
                out.append("    @ drift array 0 (dat_0810FA34)")
            for v, run in itertools.groupby(rs[a:b]):
                out.append(f"    .fill {len(list(run))}, 1, {v}")
        if "dat_0810FA34:" not in text:
            out = ["    .global dat_0810FA34", "dat_0810FA34:"] + out
        text = text.replace(arr, "\n".join(out) + "\n", 1)
        jobs += 1
    sl = "    incrom 0x1105C4, 0x1F8\n"
    if text.count(sl) == 1:
        o, end = 0x1105C4, 0x1105C4 + 0x1F8
        assert rs[o:end] == bm[o + D:end + D]
        out, p = [], o
        while True:
            op = rs[p]
            if op == 0x00:
                out.append(f"    slide_img 0x{rs[p + 1]:02X}, {rs[p + 2]}, 0x{rs[p + 3]:02X}"); p += 4
            elif op in (0x14, 0x18, 0x1C, 0x20):
                out.append(f"    slide_img_p 0x{op:02X}, 0x{rs[p + 1]:02X}, {rs[p + 2]}, 0x{rs[p + 3]:02X}"); p += 4
            elif op == 0x04:
                out.append(f"    slide_wait64 {rs[p + 1]}"); p += 2
            elif op == 0x08:
                out.append(f"    slide_wait {rs[p + 1]}"); p += 2
            elif op == 0x10:
                out.append("    slide_close"); p += 1
            elif op == 0x0C:
                out.append("    slide_end"); p += 1
                break
            else:
                raise AssertionError(f"unknown slide op 0x{op:02X} at 0x{p:X}")
        assert rs[p:end] == bytes(end - p), "unexpected bytes after slide_end"
        out.append("    .byte " + ", ".join("0" for _ in range(end - p)) + "   @ padding")
        text = text.replace(sl, "\n".join(out) + "\n", 1)
        jobs += 1
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"code_10: {jobs} blocks emitted")


if __name__ == "__main__":
    main()
