"""In-game check of WP-D5 Program Advances made of `*` chips, on the PC port (headless, patch/test/smoke).

The Blue Moon cases use the souls net save with the folders filled with `*` copies of the given chips, walks
until the scripted random battle (LarkEX/Shrimpy, about frame 2600), presses the given keys in the Custom
screen (START moves the cursor to OK), and reads the hand at 0x02033000 once the battle runs (phase 0x0C
at 0x02035811). The deal is the same on every run, so the cursor moves are fixed.

- row PA (kind 0): Cannon * * * -> GigaCan1 (0x143) on the patched ROM; the vanilla ROM keeps three Cannons.
- listed PA (kind 1): Sword *, WideSwrd *, LongSwrd * -> LifeSrd (0x158) on the patched ROM. No vanilla
  control: those chips have no `*` code in the original ROM.
- Red Sun, Cannon * * * -> GigaCan1. Its net save sits in a story loop with no random battles, so the test
  runs a temporary copy of each ROM whose BN4_ENCOUNTER_CHECK (0x080F5370) returns the first battle record
  of net area 0x80 map 0 (Billy x2, Mettaur): the battle starts as soon as the save loads.
Usage: python patch/test/wildcard/pa_battle.py [shot_dir]   (run from MMBN4-Decomp/, needs both builds)."""
import shutil
import struct
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "patch" / "test" / "smoke"))
import smoke  # noqa: E402

STAR = 0x1A
NONE = 0xFFFF
WALK = [f"{1300 + 200 * i}={'RIGHT' if i % 2 == 0 else 'LEFT'}" for i in range(6)] + ["2500="]
# version, walk, first key frame, frames to run
BM = ("bm", WALK, 3000, 3600)
RS_FORCED = ("rs", [], 1500, 2000)
ENCOUNTER_CHECK = 0x080F5370
ENCOUNTER_TABLES = 0x080F54B4    # literal in BN4_ROLL: [+4] = net groups -> maps -> 12-byte records

# name, setup, folder chip ids (repeated over the 90 slots), keys, expected hand (patched), (vanilla)
CASES = [
    ("GigaCan1 from Cannon * * *", BM, [0x01], ["A", "RIGHT", "A", "RIGHT", "A", "START", "A"],
     (0x143, NONE, NONE), (0x01, 0x01, 0x01)),
    ("LifeSrd from Sword * WideSwrd * LongSwrd *", BM, [0x30, 0x31, 0x32],
     ["A", "RIGHT", "RIGHT", "RIGHT", "A", "LEFT", "LEFT", "A", "START", "A"],
     (0x158, NONE, NONE), None),
    ("Red Sun: GigaCan1 from Cannon * * *", RS_FORCED, [0x01], ["A", "RIGHT", "A", "RIGHT", "A", "START", "A"],
     (0x143, NONE, NONE), (0x01, 0x01, 0x01)),
]


def forced_battle_rom(src, dst):
    """Copy of a Red Sun ROM whose encounter check always returns one battle record (test only)."""
    rom = bytearray(src.read_bytes())
    u32 = lambda a: struct.unpack_from("<I", rom, a - 0x08000000)[0]  # noqa: E731
    record = u32(u32(u32(u32(ENCOUNTER_TABLES) + 4)))                  # net group 0x80, map 0, record 0
    o = ENCOUNTER_CHECK - 0x08000000
    rom[o:o + 8] = struct.pack("<HHI", 0x4800, 0x4770, record)        # ldr r0, [pc]; bx lr; .word record
    dst.write_bytes(rom)
    return dst


def run(s, rom, sav, setup, keys, shot):
    _, walk, start, frames = setup
    inp = ",".join(walk + [f"{start + 30 * i}={k},{start + 6 + 30 * i}=" for i, k in enumerate(keys)])
    ram, bmp = s.run(rom, sav, frames, smoke.BOOT + "," + inp, shot=shot is not None)
    if shot is not None:
        from PIL import Image
        Image.open(bmp).save(shot)
    ids = struct.unpack_from("<3H", ram, 0x33000)
    codes = struct.unpack_from("<3H", ram, 0x33030)
    return ram[0x35811], ids, codes


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    work = Path(tempfile.mkdtemp())
    s = smoke.Smoke(smoke.find_exe(), work)
    ok = True
    for n, (name, setup, chips, keys, want_patched, want_vanilla) in enumerate(CASES):
        ver = setup[0]
        folder = [chips[k % len(chips)] | STAR << 9 for k in range(90)]
        state = tuple((0x4FC + 2 * k + b, (folder[k] >> (8 * b)) & 0xFF) for k in range(90) for b in (0, 1))
        sav = s.save(ver, smoke.NET_SAVE[ver], state=state)
        for patched, want in ((True, want_patched), (False, want_vanilla)):
            if want is None:
                continue
            label = "patched" if patched else "vanilla"
            rom = s.rom(ver, patched)
            if setup is RS_FORCED:
                rom = forced_battle_rom(rom, work / f"forced_{ver}_{label}.gba")
            phase, ids, codes = run(s, rom, sav, setup, keys, out / f"pa{n}_{label}.png" if out else None)
            good = phase == 0x0C and ids == want and all(c == STAR for c, i in zip(codes, ids) if i != NONE)
            ok &= good
            print(f"{name}, {label}: phase {phase:#x} hand {[hex(i) for i in ids]} {'OK' if good else 'FAIL'}")
    shutil.rmtree(work, ignore_errors=True)     # holds the forced-battle ROM copies
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
