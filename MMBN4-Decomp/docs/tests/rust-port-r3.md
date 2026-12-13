# Rust port R-3: patch build (`mmbn-build`)

Date: 2026-12-13. Branch `claude-agent/rust-3`. Plan: `plan/rust-tools-port.md`.

## What was ported

`decomp/tools/rust/mmbn-build` (pure `std`, workspace member) replaces `patch/build.py` (every mode: `all|bm|rs`, `--hello`, `--public`, `--check`) and `patch/tools/release.py`:

```powershell
cd MMBN4-Decomp
decomp\tools\rust\target\release\mmbn-build.exe [all|bm|rs] [--hello] [--public] [--check] [--build-dir DIR]
decomp\tools\rust\target\release\mmbn-build.exe release [--no-zip] [--name NAME] [--build-dir DIR]
```

- armips, flips and TextPet stay external, called with the same arguments, working directories and output filtering as `build.py`. The chip-art step still runs `patch/tools/chipart.py` / `chipart_emblem.py` through Python (`MMBN_PYTHON`, default `python`); they need PIL and are not part of this package.
- `mmbn-patcher` was split into a library (`src/lib.rs`: BPS create/apply/inspect, CRC-32) plus the unchanged CLI (`src/main.rs`). The CRC-32 is now table driven (was bitwise).
- The BPS round trip (apply the patch to the original, compare with the build) uses `mmbn_patcher::apply_bps`, not flips.
- SHA-1, the TextPet `@archive` substitution (including the greedy `\s*$` quirk of the Python regex), the header checksum and a stored-method zip writer are in the binary.
- `build.py` gained `MMBN_BUILD_DIR` (output directory override, default `build/`; the Rust tool takes it as env or `--build-dir`) and `release.py` no longer crashes when that directory is outside the repo. This is what allowed running both tools into separate directories.

### BPS creation: flips, not `mmbn-patcher create`

`mmbn-patcher`'s encoder is a simple linear one (SourceRead + TargetRead only). It is valid but not what flips emits: for the BM build it makes a 25,031-byte patch against flips' 8,728 bytes. Byte-identical `.bps` files therefore require flips for creation, so `mmbn-build` calls flips by default. `--rust-bps` switches to the native encoder (round trip verified, bytes differ, about 3x larger). The native encoder was not changed to imitate flips (not feasible to match its match-finding byte for byte).

## Identity results (Python vs Rust, separate output dirs)

| Check | Result |
|---|---|
| `bn4_bm_overhaul.bps`, `bn4_rs_overhaul.bps` (private build, with `ref/chip-art`) | byte-identical (`cmp`) |
| same, `--public` build | byte-identical |
| built `.gba` files, both builds | byte-identical (SHA-1 bm dde1e8e2..., rs bd024653...; public bm bccea25c..., rs 52184af8...) |
| `--hello` build (bm) | `.bps` byte-identical |
| `--check`, current tree | both PASS for BM and RS |
| `--check`, broken temp copy (one chip-table byte changed in `bn4r_chip_table.asm`) | both: BM PASS, RS `FAIL`, exit 1 |
| `--check`, temp copy with a corrupted BM ROM | both: `SHA-1 ... does not match expected ...`, exit 1 |
| `release`: `build/release/` folder | `diff -r` clean (2 `.bps`, `RELEASE-SHA1.txt`, `README.md`, `LICENSE`) |
| `release`: zip | same member list and order, every member's bytes identical; zip container differs (Rust writes stored, no deflate: 58 KB vs 29 KB; timestamps) |

Temporary outputs (in `%TEMP%`) were deleted afterwards. Nothing under `build/` or `roms/` was committed.

## Timing

Windows 11 ARM, release build. **The machine was loaded by other agents' parallel builds** (WSL, cargo), so run-to-run spread is 2x or more; numbers are wall-clock ms, 5 runs each, warm.

| Mode | Python runs | Python median | Rust runs | Rust median |
|---|---|---|---|---|
| `--check` (both) | 655 671 1047 572 622 | 655 | 796 783 539 718 596 | 718 |
| build, both versions | 16128 17500 15138 30445 39494 | 17500 | 31398 24505 15467 16357 21883 | 21883 |
| `release` (build --public + check + zip) | 31465 17474 18451 19880 22289 | 19880 | 19563 34440 27129 14935 21929 | 21929 |
| build `rs` only, interleaved Py/Rust | 15130 10129 12844 15627 22463 | 15130 | 8188 7120 24836 20065 15114 | 15114 |

Wall time is dominated by armips, TextPet, flips and the Python chip-art scripts (all unchanged and external); the part Rust replaces (hashing, byte counting, round trip, zip) is well under a second in Python too. There is no measurable win, and the spread is larger than any difference.

## Decision

Identical output, but **not faster** (equal within noise). Per the plan, Python stays the main tool: `patch/build.py` and `patch/tools/release.py` are unchanged in behaviour. `mmbn-build` is kept as a verified drop-in (same output) and documented in `patch/README.md`. Re-measure on a quiet machine if the owner wants a final call; the speed is bounded by the external tools either way.
