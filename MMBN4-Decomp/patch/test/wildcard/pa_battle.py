"""In-game check of WP-D5 Program Advances made of `*` chips, one line per case.

The cases and the method live in the smoke test (`patch/test/smoke/smoke.py`, check `wildcard-pa`; Rust port:
`mmbn-qa smoke -k wildcard-pa`): Cannon * * * -> GigaCan1 in Blue Moon and Red Sun (vanilla keeps three
Cannons), Sword *, WideSwrd *, LongSwrd * -> LifeSrd in Blue Moon. This script runs the Python version and
prints each case; with a folder argument it also keeps a screenshot per run there.
Usage: python patch/test/wildcard/pa_battle.py [shot_dir]   (run from MMBN4-Decomp/, needs both builds)."""
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "patch" / "test" / "smoke"))
import smoke  # noqa: E402


def main():
    shots = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    work = Path(tempfile.mkdtemp(prefix="ve-pa-"))
    ok = True
    try:
        s = smoke.Smoke(smoke.find_exe(), work)
        for name, label, phase, ids, good in smoke.wildcard_cases(s, shots):
            ok &= good
            print(f"{name}, {label}: phase {phase:#x} hand {[hex(i) for i in ids]} {'OK' if good else 'FAIL'}")
    finally:
        shutil.rmtree(work, ignore_errors=True)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
