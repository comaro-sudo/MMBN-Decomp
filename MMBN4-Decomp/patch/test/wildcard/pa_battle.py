"""In-game check of the WP-D5 PA rule: three Cannon * form GigaCan1 (patched) or stay three Cannons (vanilla).

Runs the PC port headless (patch/test/smoke): the Blue Moon souls net save with every folder slot set to
Cannon * (id 1, code 0x1A), a walk until the scripted random battle (LarkEX/Shrimpy at about frame 2600),
then A, RIGHT, A, RIGHT, A, START (cursor to OK), A. After the Custom screen the hand at 0x02033000 must hold
one chip 0x143 (GigaCan1, code *) on the patched ROM and three chip-1 entries on the vanilla ROM.
Usage: python patch/test/wildcard/pa_battle.py [shot_dir]   (run from MMBN4-Decomp/, needs both BM builds)."""
import struct
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "patch" / "test" / "smoke"))
import smoke  # noqa: E402

CANNON_STAR = 1 | 0x1A << 9
GIGACAN1 = 0x143
WALK = [f"{1300 + 200 * i}={'RIGHT' if i % 2 == 0 else 'LEFT'}" for i in range(6)] + ["2500="]
PICKS = ["A", "RIGHT", "A", "RIGHT", "A", "START", "A"]
INPUT = ",".join(WALK + [f"{3000 + 30 * i}={k},{3006 + 30 * i}=" for i, k in enumerate(PICKS)])
FRAMES = 3450


def hand(s, sav, patched, shot):
    ram, bmp = s.run(s.rom("bm", patched), sav, FRAMES, smoke.BOOT + "," + INPUT, shot=shot is not None)
    if shot is not None:
        from PIL import Image
        Image.open(bmp).save(shot)
    ids = struct.unpack_from("<6H", ram, 0x33000)
    codes = struct.unpack_from("<6H", ram, 0x33030)
    return ram[0x35811], ids, codes


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    s = smoke.Smoke(smoke.find_exe(), Path(tempfile.mkdtemp()))
    state = tuple((0x4FC + 2 * k + b, (CANNON_STAR >> (8 * b)) & 0xFF) for k in range(90) for b in (0, 1))
    sav = s.save("bm", smoke.NET_SAVE["bm"], state=state)
    ok = True
    for patched, want in ((True, (GIGACAN1, 0xFFFF, 0xFFFF)), (False, (1, 1, 1))):
        phase, ids, codes = hand(s, sav, patched, out / f"pa_{'patched' if patched else 'vanilla'}.png" if out else None)
        good = phase == 0x0C and ids[:3] == want and all(c == 0x1A for c, i in zip(codes, ids) if i != 0xFFFF)
        ok &= good
        print(f"{'patched' if patched else 'vanilla'}: phase {phase:#x} hand {[hex(i) for i in ids[:3]]} "
              f"{'OK' if good else 'FAIL'}")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
