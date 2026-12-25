"""In-game check of WP-D5 Program Advances made of `*` chips, on the PC port (headless, patch/test/smoke).

Each case uses the Blue Moon souls net save with the folders filled with `*` copies of the given chips, walks
until the scripted random battle (LarkEX/Shrimpy, about frame 2600), presses the given keys in the Custom
screen (START moves the cursor to OK), and reads the hand at 0x02033000 once the battle runs (phase 0x0C
at 0x02035811). The deal is the same on every run, so the cursor moves are fixed.

- row PA (kind 0): Cannon * * * -> GigaCan1 (0x143) on the patched ROM; the vanilla ROM keeps three Cannons.
- listed PA (kind 1): Sword *, WideSwrd *, LongSwrd * -> LifeSrd (0x158) on the patched ROM. No vanilla
  control: those chips have no `*` code in the original ROM.
Usage: python patch/test/wildcard/pa_battle.py [shot_dir]   (run from MMBN4-Decomp/, needs both BM builds)."""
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
FRAMES = 3600

# name, folder chip ids (repeated over the 90 slots), keys, expected hand (patched), expected hand (vanilla)
CASES = [
    ("GigaCan1 from Cannon * * *", [0x01], ["A", "RIGHT", "A", "RIGHT", "A", "START", "A"],
     (0x143, NONE, NONE), (0x01, 0x01, 0x01)),
    ("LifeSrd from Sword * WideSwrd * LongSwrd *", [0x30, 0x31, 0x32],
     ["A", "RIGHT", "RIGHT", "RIGHT", "A", "LEFT", "LEFT", "A", "START", "A"],
     (0x158, NONE, NONE), None),
]


def run(s, sav, patched, keys, shot):
    inp = ",".join(WALK + [f"{3000 + 30 * i}={k},{3006 + 30 * i}=" for i, k in enumerate(keys)])
    ram, bmp = s.run(s.rom("bm", patched), sav, FRAMES, smoke.BOOT + "," + inp, shot=shot is not None)
    if shot is not None:
        from PIL import Image
        Image.open(bmp).save(shot)
    ids = struct.unpack_from("<3H", ram, 0x33000)
    codes = struct.unpack_from("<3H", ram, 0x33030)
    return ram[0x35811], ids, codes


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    s = smoke.Smoke(smoke.find_exe(), Path(tempfile.mkdtemp()))
    ok = True
    for n, (name, chips, keys, want_patched, want_vanilla) in enumerate(CASES):
        folder = [chips[k % len(chips)] | STAR << 9 for k in range(90)]
        state = tuple((0x4FC + 2 * k + b, (folder[k] >> (8 * b)) & 0xFF) for k in range(90) for b in (0, 1))
        sav = s.save("bm", smoke.NET_SAVE["bm"], state=state)
        for patched, want in ((True, want_patched), (False, want_vanilla)):
            if want is None:
                continue
            label = "patched" if patched else "vanilla"
            phase, ids, codes = run(s, sav, patched, keys, out / f"pa{n}_{label}.png" if out else None)
            good = phase == 0x0C and ids == want and all(c == STAR for c, i in zip(codes, ids) if i != NONE)
            ok &= good
            print(f"{name}, {label}: phase {phase:#x} hand {[hex(i) for i in ids]} {'OK' if good else 'FAIL'}")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
