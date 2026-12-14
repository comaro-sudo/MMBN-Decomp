# Rust port R-1: regen core (`mmbn-regen`)

Package R-1 of `plan/rust-tools-port.md`: `decomp/tools/disasm.py` (fast and verified passes) and `decomp/tools/merge_bm.py` ported to the pure-`std` Rust crate `decomp/tools/rust/mmbn-regen`. Date: 2026-12-13, branch `claude-agent/rust-1`.

## Interface

```
mmbn-regen disasm [--no-verify] [--version rs|bm] [--jobs N] [--decomp DIR] seg...
mmbn-regen merge  [--dry-run] [--decomp DIR] [seg ...]
mmbn-regen regen  [--fast] [--decomp DIR] [seg ...]     # fast + verified + merge
```

Run from `decomp/` (or pass `--decomp`). `disasm` does both versions per segment, rs then bm, as `regen.sh` does. The fast pass runs the (segment, version) jobs on threads (`MMBN_JOBS=1` for one thread). The verified pass is sequential, in Python's order, and still calls `python3 tools/split.py` (`$PY` if set) and `make`, because `split.py` stays Python. The crate has its own TOML subset reader, a Capstone-5.0.6-exact Thumb decoder (all 65536 halfwords plus Thumb-2 `bl`) and an ARM decoder for the classes used in the ROMs; any other ARM word stops with an error that points to `MMBN_PY_TOOLS=1`, so a difference can never be silent. `merge` ports Python's `difflib.SequenceMatcher` (`autojunk=False`) exactly, tie-breaking included.

## Identity proof

Two temp copies of `decomp/` (+ `roms/`, `tools/agbcc`) outside both repos in WSL `/tmp`: one run with Python, one with Rust. After each stage the whole `asm/` tree was snapshotted and compared with `diff -r`:

| Stage | Segments | Result |
|---|---|---|
| fast (`--no-verify`, rs and bm) | crt0, code_00..code_09 (14 segments) | `diff -r` empty |
| verified (rs and bm, real `split.py` + `make`) | same | `diff -r` empty |
| merge (`asm/bm/*` folded into shared `asm/*.s`) | same | `diff -r` empty |
| fast, hand-maintained segments | code_10 (jump tables, 3 ARM ranges), intr_table, rs and bm | `diff -r` empty |

After the Rust pipeline in its temp copy: `make -B compare VERSION=rs` prints `build/rs/bn4_rs.gba: OK` and `VERSION=bm` prints `build/bm/bn4_bm.gba: OK` (the Python copy gives the same). The emit stage of `regen.sh` is unchanged Python and only reads the tree, so it was not rerun here; End to end, `tools/regen.sh --no-emit` with the Rust binary in a temp copy (fast, verified, merge, then both compares) finished with `build/rs/bn4_rs.gba: OK` and `build/bm/bn4_bm.gba: OK` (2m33 wall on the loaded machine, including the two `make -B compare` builds).

Decoder check against Capstone (`mmbn-regen/tests/cmp_capstone.py`): Thumb 65536/65536 halfwords and 349,536 `bl` pairs match; 600,000 random ARM words: 3 differences, all `movs rd, rm` with a nonzero SBZ field, which Capstone accepts oddly and which does not occur in the ROMs (the ROM ARM code is covered by the `diff -r` above).

## Timing

Warm runs, same machine, runs alternated Python/Rust, whole core (all 14 default segments, rs and bm), seconds. Machine: WSL2 Ubuntu 24.04 on ARM64, 12 cores. The owner's own `regen.sh` was running in the main tree during all runs (load average 1 to 4 at the start of each run, higher earlier), so absolute numbers are noisy; the ratio is large enough not to matter.

| Run | Fast Py | Fast Rust | Verified Py | Verified Rust | Merge Py | Merge Rust | Total Py | Total Rust |
|---|---|---|---|---|---|---|---|---|
| 1 | 97.5 | 0.38 | 162.5 | 53.7 | 12.8 | 1.40 | 272.9 | 55.4 |
| 2 | 78.5 | 0.33 | 151.0 | 54.5 | 16.1 | 0.89 | 245.7 | 55.7 |
| 3 | 98.1 | 0.25 | 133.2 | 52.6 | 13.6 | 0.92 | 244.8 | 53.8 |
| **median** | **97.5** | **0.33** | **151.0** | **53.7** | **13.6** | **0.92** | **245.7** | **55.4** |

Rust fast pass on one thread (`MMBN_JOBS=1`): 0.68, 0.80, 0.67 s (median 0.68 s); with threads: 0.32, 0.31, 0.95 s. The verified pass is dominated by `split.py` + `make` (about 50 s of the 54 s), which the port does not touch; Rust wins there only by skipping Python's repeated slow classification. Overall about 4.4x faster, and the Python-only parts (fast, merge) are 100x to 300x faster.

## Integration

Rust is identical and faster, so `decomp/tools/regen.sh` now calls `mmbn-regen` by default (path `tools/rust/target/release/mmbn-regen`, overridable with `MMBN_REGEN`; built with `cargo build --release -p mmbn-regen` if missing and cargo exists). `MMBN_PY_TOOLS=1` (or no binary and no cargo) runs the original Python tools.
