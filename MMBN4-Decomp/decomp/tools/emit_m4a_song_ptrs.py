#!/usr/bin/env python3
"""Label the m4a sound data at the end of code_10 and turn its pointers into labels.

RS 0x08113CB8-0x08120000 (BM 0x08113CCC-0x08120014, the segment's SEG_BM_DELTA 0x14) is the first part
of the sound data that continues into the incbin'd data region: the build-date string, waveform samples,
then song track sequences and song headers. Only pointers and labels are emitted; every other byte stays
incrom (the samples and sequences are game audio data, never committed).

- Song headers: the m4a song table (RS 0x08155FF8, 8 bytes per song: header pointer, ms, me) names the 18
  headers that sit here, song_NNN (NNN = song number, hex). A header is {u8 tracks, u8 blocks, u8 priority,
  u8 reverb, voicegroup pointer, track pointers}; its tracks become song_NNN_K (K from 1).
- Every word in the region whose RS value points into the region and whose BM copy (+0x14) points 0x14
  further is a pointer (GOTO/PATT targets in sequences, header track lists): emitted as .4byte <label>.
  The other targets get dat_XXXXXXXX labels (RS address).
- Header voicegroup pointers (into the data region, which BM also shifts by 0x14) become
  .4byte 0x0815XXXX + SEG_BM_DELTA * VERSION_BM (SEG_BM_DELTA is set in both builds).
- Data-region words that point into the block (the waveform headers, read by voicegroups) label their
  targets wave_XXXXXXXX.

code_10 is hand-maintained (regen.sh skips it); this tool does nothing if it has already run.
Claude, 2026-11-28. Run from decomp/: python3 tools/emit_m4a_song_ptrs.py
"""
from pathlib import Path
import struct

DECOMP = Path(__file__).resolve().parents[1]
BASE = 0x08000000
START, END, DELTA = 0x113CB8, 0x120000, 0x14   # RS file offsets; BM = RS + DELTA
SONG_TABLE = 0x155FF8                           # RS file offset of the m4a song table
MARKER = "@ m4a sound data (tools/emit_m4a_song_ptrs.py)"
OLD = """    .if VERSION_BM
    .word 0x00004770
    incrom 0x113CB8, 0xC348
    .else

    .global sub_08113CB4
    .thumb_func
sub_08113CB4:
    bx lr
    incrom 0x113CB6, 0xC34A
    .endif
"""
NEW_HEAD = """    .if VERSION_BM
    .word 0x00004770
    .else

    .global sub_08113CB4
    .thumb_func
sub_08113CB4:
    bx lr
    .hword 0x0000
    .endif

    """ + MARKER + """
    @ RS 0x08113CB8-0x08120000, BM +SEG_BM_DELTA. Build date, waveform samples, song tracks and headers;
    @ the bytes stay incrom, pointers are labels. Song headers song_NNN are named by the song number.
"""


def u32(d: bytes, o: int) -> int:
    return struct.unpack_from("<I", d, o)[0]


def main() -> None:
    rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
    bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
    path = DECOMP / "asm/code_10.s"
    text = path.read_text(encoding="utf-8")
    if MARKER in text:
        print("code_10: m4a sound data already emitted")
        return
    assert text.count(OLD) == 1, "code_10's sound-data incrom lines changed"
    inside = lambda v: BASE + START <= v < BASE + END

    # 1. internal pointers, checked against BM
    ptrs = {}
    for k in range(START, END - 3):
        v, w = u32(rs, k), u32(bm, k + DELTA)
        if inside(v) and w == v + DELTA:
            assert not any(k - i in ptrs for i in (1, 2, 3)), f"overlapping pointers at {k:#x}"
            ptrs[k] = v

    # 2. song headers from the song table
    labels = {}
    vg = {}
    n = 0
    while BASE <= u32(rs, SONG_TABLE + 8 * n) < BASE + 0x800000:
        h = u32(rs, SONG_TABLE + 8 * n)
        if inside(h):
            o = h - BASE
            tracks = rs[o]
            labels[o] = f"song_{n:03X}"
            v = u32(rs, o + 4)
            assert not inside(v) and u32(bm, o + 4 + DELTA) == v + DELTA, f"song {n:#x} voicegroup"
            vg[o + 4] = v
            for t in range(tracks):
                p = o + 8 + 4 * t
                assert p in ptrs, f"song {n:#x} track {t + 1} pointer not found"
                labels.setdefault(ptrs[p] - BASE, f"song_{n:03X}_{t + 1}")
        n += 1

    # 3. waveform headers: aligned data-region words pointing into the block
    for k in range(END, 0x800000 - 3, 4):
        v = u32(rs, k)
        if inside(v) and u32(bm, k + DELTA) == v + DELTA:
            labels.setdefault(v - BASE, f"wave_{v:08X}")

    for v in ptrs.values():
        labels.setdefault(v - BASE, f"dat_{v:08X}")
    assert all(START <= o < END for o in labels)

    # 4. emit
    out, run = [], START
    def flush(p: int) -> None:
        if p > run:
            out.append(f"    incrom 0x{run:X}, 0x{p - run:X}")
    p = START
    while p < END:
        if p in labels:
            flush(p)
            out += [f"    .global {labels[p]}", f"{labels[p]}:"]
            run = p
        if p in ptrs or p in vg:
            assert not any(q in labels for q in range(p + 1, p + 4)), f"label inside a pointer at {p:#x}"
            flush(p)
            out.append(f"    .4byte {labels[ptrs[p] - BASE]}" if p in ptrs else f"    .4byte 0x{vg[p]:08X} + SEG_BM_DELTA * VERSION_BM")
            p += 4
            run = p
            continue
        p += 1
    flush(END)
    text = text.replace(OLD, NEW_HEAD + "\n".join(out) + "\n", 1)
    path.write_text(text, encoding="utf-8", newline="\n")
    songs = sum(1 for s in labels.values() if s.startswith("song_") and s.count("_") == 1)
    print(f"code_10 sound data: {len(ptrs)} pointers, {len(vg)} voicegroup pointers, {songs} song headers, "
          f"{len(labels)} labels")


if __name__ == "__main__":
    main()
