# Rust port R-4 (QA): `mmbn-qa`

Date: 2026-12-13. Package R-4 of `plan/rust-tools-port.md`.

## What was ported

- `patch/test/smoke/smoke.py` (the headless PC-port smoke test, 8 checks) -> `decomp/tools/rust/mmbn-qa` (`mmbn-qa smoke [--list] [-k NAME] [--exe PATH] [--root DIR]`). It drives the same `mmbn4.exe --test N --input SCRIPT --dump FILE [--shot BMP]` process (the PC port; smoke.py never used mGBA), on temporary save copies in a temp folder that is deleted at the end. Save decoding/editing (checksum, XOR scramble, event flags, game-state bytes) is repeated inside `mmbn-qa` (a single-file crate, pure `std`).
- Save checks: the only Python save script is `patch/tools/savetool.py`, already ported as `mmbn-save`. Re-verified here: `savetool.py ref/saves/*.sps` and `mmbn-save ref/saves/*.sps` print identical text for all 15 saves. There are no other QA scripts in Python (`patch/tools/bps_audit.py` belongs to R-3, `mmbn-bps-audit` already exists).

## Identity

Inputs: patched ROMs from `python patch/build.py` (this worktree's `build/`), the player's ROMs, `ref/saves` copies, the `build/pc-arm64` `mmbn4.exe`.

| Case | Python | Rust | Result |
|---|---|---|---|
| Full run, 8 checks | 8 PASS, `smoke test: ok` | 8 PASS, `smoke test: ok` | stdout identical (diff, CR stripped), same exit code 0 |
| Tampered patched RS ROM (an HP Memory price changed) | `FAIL shop-table: rs: entry 0 price 25 -> 13 is not 40%`, exit 1 | same | identical |
| Tampered patched BM ROM (Duo icon blanked) | `FAIL chip-art: bm: Duo icon is blank`, exit 1 | same | identical |
| Missing save `4891.sps` | `SKIP pet-place: missing ref/saves/...4891.sps`, exit 0 | same | identical |
| `savetool.py` vs `mmbn-save` on 15 saves | - | - | identical |

(The failure cases ran in a temp copy of the layout with the tampered ROMs; nothing in `build/` was touched.)

## Timing

Wall time, `time.perf_counter` around the whole process, release build. Machine: Windows 11 ARM64, **heavily loaded by the other R-1/R-3 agents** (WSL regen, benchmarks, CPU about 66% at the end), so the full-run numbers swing a lot; pairs are run back to back. The full run is dominated by about 40 `mmbn4.exe` boots, so there is little for Rust to win.

| Case | Python runs (s) | Rust runs (s) | Median Python | Median Rust |
|---|---|---|---|---|
| Full smoke, 3 pairs | 214.2, 248.7, 122.0 | 212.4, 142.2, 116.2 | 214.2 s | 142.2 s |
| `-k shop-table` (no emulator), 5 runs | 0.131 0.137 0.131 0.116 0.145 | 0.060 0.047 0.053 0.063 0.045 | 0.131 s | 0.053 s |
| `-k chip-art` (no emulator), 5 runs | 0.145 0.129 0.117 0.124 0.099 | 0.050 0.048 0.050 0.046 0.044 | 0.124 s | 0.048 s |

Rust was faster or equal in every pair. The full-run gain is within load noise (the quietest pair: 122.0 vs 116.2 s, about 5%); the ROM-only checks are about 2.5x faster (Python startup and parsing). Expected win was "low" and it is.

## Integration

Identical and not slower, so Rust is the default: `python patch/test/smoke/smoke.py ...` hands over to `decomp/tools/rust/target/release/mmbn-qa` when that binary exists, unless `MMBN_PY_TOOLS=1` is set (then the Python code runs, as the reference). With no binary built it falls back to Python. Build it with `cargo build --release -p mmbn-qa` in `decomp/tools/rust`. The direct command is `mmbn-qa smoke` (from `MMBN4-Decomp/`, or `--root`).

Notes: the inputs are frame-timed, so both versions share the same flakiness risk on a loaded machine; none seen in 6 full runs.

## Update 2026-12-25: the `wildcard-pa` check (WP-D5)

A ninth check, `wildcard-pa`, was added to both versions at once: `check_wildcard_pa` in `smoke.py` (with `wildcard_cases`, which `patch/test/wildcard/pa_battle.py` now wraps for its per-case lines) and `check_wildcard_pa` in `mmbn-qa`. It fills the folders with `*` copies, starts a battle (Blue Moon: the scripted random battle after a walk; Red Sun: a temporary ROM copy whose `BN4_ENCOUNTER_CHECK` returns a fixed record), picks three chips and reads the hand: Cannon `*` `*` `*` → GigaCan1 in both versions (vanilla keeps three Cannons), Sword/WideSwrd/LongSwrd `*` → LifeSrd in Blue Moon.

**Identity:** `smoke --list` and the full 9-check run print the same text in Python (`MMBN_PY_TOOLS=1`) and Rust (diff with CR stripped), all PASS, exit 0.

**Timing** (2026-12-25, Windows 11 ARM64, release build, `-k wildcard`, one warm-up each, then 6 pairs alternating the order, wall time around the whole process):

| | Runs (s) | Median |
|---|---|---|
| Python | 14.67, 14.78, 14.78, 13.78, 13.77, 14.01 | 14.34 s |
| Rust | 14.98, 14.73, 14.71, 14.25, 13.61, 13.72 | 14.48 s |

The ranges overlap: within noise. Almost all the time is the five `mmbn4.exe` runs (timed inside both: 3.3 s and 1.9 s each, the same in both). An earlier hyperfine pass (`cmd /c` wrappers, not alternated) showed Rust 6-11% slower, but its spread came from the order of the runs; in-process timing found no Rust-side cost (save edit and ROM copy under 10 ms). **Decision: Rust stays the default** (same output, same speed), Python stays the reference.

## Update 2026-12-25: the `hle` check (plan C-1)

A tenth check, `hle`, was added to both versions at once (`check_hle` / `hle_run` in `smoke.py` and `mmbn-qa`). It runs `mmbn4 --hle check` on the Blue Moon battle and the Red Sun forced battle, then once with `GetRNG` mutated. Details and results: [hle-c1.md](hle-c1.md).

**Identity:** `smoke --list` and `-k hle` print the same text in Python and Rust (CR stripped), PASS, 62,543 calls.

**Timing** (3 alternating pairs, wall time): Python 63.78, 72.06, 70.29 s (median 70.29 s); Rust 72.18, 63.55, 68.55 s (median 68.55 s). Within noise; the time is the three `mmbn4.exe` runs. **Decision: Rust stays the default**, Python the reference.

**Update (plan C-2 batch 1, 2026-12-25):** `hle` now covers 23 functions, fuzzes 200 calls per function per run and requires 14 game-reached functions, again in both versions at once ([hle-c2.md](hle-c2.md)). Identity: `--list` and `-k hle` identical (108,427 calls). Timing, 3 alternating pairs: Python median 92.95 s (92.81-93.48), Rust 93.37 s (92.76-93.45). Within noise: **Rust stays the default.**

**Update (plan C-2 batch 2, 2026-12-26):** 31 functions; the summary now names the 14 required ones. Identity: `--list` and `-k hle` identical (113,893 calls). Timing, 3 alternating pairs: Python median 115.15 s (112.44-122.17), Rust 111.72 s (110.71-115.98). Within noise: **Rust stays the default.**

**Update (plan C-2 batch 3, 2026-12-26):** 44 functions, 20 required. Identity: `--list` and `-k hle` identical (196,030 calls). Timing, 3 alternating pairs: Python median 140.62 s (139.65-141.09), Rust 142.27 s (139.25-142.48). Within noise: **Rust stays the default.**

**Update (plan C-2 batch 4, 2026-12-26):** 69 functions, 28 required. Identity: `--list` and `-k hle` identical (211,662 calls). Timing not yet measured: two agents were building and running the emulator in parallel, which would skew it. Rust stays the default until then.

**Update (step 0 and the agent merge, 2026-12-26):** 141 functions, 64 required. The required list is now data: both versions read it from `mmbn4 --hle-required`, so a batch no longer edits two languages. Identity: `-k hle` identical (212,238 calls with the 69 of batch 4, 670,908 with 141); in the full run the only difference is the path separator in the SKIP lines of the 9 patched-ROM checks (the worktree had no patched ROMs). Timing not measured yet: due once no agents are running. Rust stays the default.

## Note 2026-12-26: smoke `hle` comparisons after step 0

`smoke.py` hands its work to `mmbn-qa` when the binary is built, unless `MMBN_PY_TOOLS=1` is set. The integrator's gate scripts for the step 0 merges and batches N1-N4 (2026-12-26) ran `smoke.py` without the variable, so their "Python and Rust identical" lines compared `mmbn-qa` with itself. The agents' reports from the same day most likely did the same. The `mmbn-qa` results themselves stand (0 mismatches in every run). A real Python run of `-k hle` is part of the N1 merge, with the results below this note. The gate scripts and the brief template (`plan/decomp/06-agent-batches.md`) now set the variable.

The same day, the per-run limit went from 300 s to 900 s in both (`RUN_TIMEOUT` in `smoke.py`, `RUN_TIMEOUT_S` in `mmbn-qa`), after the `hle` check with 230 hooks timed out under load. Output lines are unchanged; only the timeout message names the new value.

**Measured (N1 merge, 230 hooks, 2026-12-26):** `-k hle`, one run of each, with other agents building and running the emulator (so the times are not a benchmark).

```
Python (MMBN_PY_TOOLS=1), 919.7 s:
PASS hle: 1941740 calls of 230 functions match the asm (RS, BM; the 86 required reached by the game, 200 random calls each per run); a broken GetRNG is caught
Rust (mmbn-qa), 705.5 s:
PASS hle: 1941740 calls of 230 functions match the asm (RS, BM; the 86 required reached by the game, 200 random calls each per run); a broken GetRNG is caught
```

Identical output. The times are dominated by the three `mmbn4.exe` runs; **Rust stays the default** until a quiet-machine timing says otherwise.
