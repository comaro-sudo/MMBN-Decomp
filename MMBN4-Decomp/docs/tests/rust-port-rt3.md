# RT-3: the merge gate as `mmbn-qa gate` (2026-12-27)

Row RT-3 of [plan/rust-tools-port.md](../../plan/rust-tools-port.md). The merge gate was PowerShell in a
session scratchpad (`gate-r2.ps1`, `s0-ref.ps1`, `s0-corpus.ps1`, `s0-gcc.sh`, `pet-diff.ps1`).
It is now a checked-in subcommand: `decomp/tools/rust/mmbn-qa/src/gate.rs`.

**Status: verified 2026-12-27.** The A/B run found 0 differences in 6 of 6 runs, and the timings tie, so
`mmbn-qa gate` is the gate of record from now on (see "A/B result" below).

## Run

```
cargo build --release -p mmbn-qa          (in decomp/tools/rust)
mmbn-qa gate <worktree> [--out DIR] [--steps build,ref,diff,gcc,decomp,smoke,pet,wiiu] [--base REF] [--ref FILE]
```

`<worktree>` is the repo root of a worktree (or its `MMBN4-Decomp/`). It needs `roms/`, `ref/saves/`, `ext/`,
`tools/`, MSVC, cargo, Python and WSL `Ubuntu-24.04`. Without `--out` the outputs go to a new
`%TEMP%\mmbn-gate-<time>`. Exit status: 0 all checks pass, 1 a check failed, 2 usage or setup error.
With `--steps`, the output says that it is not the full gate.

| Step | What runs | Passes when |
|---|---|---|
| `build` | `cargo build --release` (workspace), delete `mmbn4.exe`, `ports/pc/build_pc.py` | both exit 0 and the exe is back. On failure the other steps don't run |
| `ref` | `--test N --hle check`: fuzz RS and BM (1,300 frames, 300 calls), RS walk, BM battle, RS forced battle | exit 0, at least one `check` row, no bad row, fuzz not skipped |
| `diff` | `--diff N --hle all` on the walk and the two battles | `IDENTICAL`, or `CONVERGED` with exactly the reference range |
| `gcc` | `gcc -std=c11 -fsyntax-only -Wall -Wextra` on `ports/common/hle/*.c` | at least one file, no error or warning |
| `decomp` | `modern-check`, `modern-test`, `-B compare` RS and BM | exit 0 and the OK line of each |
| `smoke` | `smoke.py -k hle` with `MMBN_PY_TOOLS=1`, `mmbn-qa smoke -k hle` | both `PASS hle`, and their `hle` lines are equal |
| `pet` | PET input of [hle-c2-gate.md](hle-c2-gate.md), 6,000 frames, RS and BM: check and diff | as `ref` and `diff` |
| `wiiu` | `git diff --stat origin/main -- ports/common/emu_mgba.c` | a note (`unchanged` or `CHANGED`), a failure only if git fails |

The corpus saves and the forced-battle ROM are made under `<out>/inputs` from `ref/saves/` and `roms/`
(they are byte-identical to the PowerShell gate's files). `mmbn4.exe` always gets `--test` or `--diff`
and a copy of the save.

**Reference ranges:** [`mmbn-qa/gate-diff-ref.txt`](../../decomp/tools/rust/mmbn-qa/gate-diff-ref.txt), read
from the gated tree (built-in copy if the tree has none). A merge that moves a range edits the file in the
same commit.

## Differences from the PowerShell gate

- A file with no check rows fails (the PowerShell gate printed it, and skipped that test for smoke files).
- The diff ranges are compared, and any failure sets the exit status. The PowerShell gate only printed.
- Every process has a deadline counted in awake time (each 100 ms poll adds at most 1 s): 30 min for an
  `mmbn4.exe` run, 2 h for builds, smoke and make. A step that fails after the machine slept runs once more,
  because `smoke.py` has its own timeouts that a sleep breaks ("timed out after -21262 s").
- Outputs are truncated per step under `--out`, so old files are never counted.
- The mutation checks of new hooks stay manual (they were only a comment in `gate-r2.ps1`).
- ROM paths are passed with `/`, and the decomp `make` keeps stderr in its output.
- If `mmbn-qa` runs from the `target/` it is about to rebuild, it runs a copy of itself from `--out`.

## Verified (2026-12-27)

| What | How | Result |
|---|---|---|
| Parsers, pass rules, reference file, WSL paths, process exit and deadline | `cargo test --release -p mmbn-qa` | 6 passed |
| `gcc`, `decomp`, `wiiu` on a real worktree (main `d31fc5c` + this) | `gate <worktree> --steps gcc,decomp,wiiu` | 22 files clean; `modern-check` 140 files, `modern-test` passed, both ROMs OK; `emu_mgba.c` unchanged; exit 0; 1m41s |
| `gcc` failure | a fake tree with one unused parameter | `FAIL`, exit 1 |
| Same `mmbn4.exe` command lines as the PowerShell scripts | a stand-in exe that logs its arguments, both gates through the A/B script | 12 calls each, equal (arguments, order, inputs, save and forced-ROM contents) after `\` = `/` |
| Self-copy when run from the tree's `target/` | `--steps build` on the fake tree | the copy ran |

## Not verified

- The `build`, `ref`, `diff`, `smoke` and `pet` steps with the real `mmbn4.exe` (a merge gate and another
  agent were running).
- The rerun after a sleep (no sleep happened).

## A/B test (for a quiet machine)

[rust-port-rt3-ab.ps1](rust-port-rt3-ab.ps1) builds the tree once with `mmbn-qa gate --steps build`, runs both
gates on that build (a copy of the PowerShell scripts with their paths rewritten and the cargo and build lines
removed), and compares: every `check` row of the five reference runs, the five `diff` lines, the PET `game=`
lines and bad rows, the GCC findings, the four decomp lines, the smoke `hle` lines of both languages, the
`emu_mgba.c` answer and the input files. Exit 0 = no difference. Result: `<Work>\ab-result.txt`.

```
powershell -ExecutionPolicy Bypass -File <this tree>\MMBN4-Decomp\docs\tests\rust-port-rt3-ab.ps1 -Tree <worktree to gate>
```

The PowerShell originals are not committed; `-Ref` points at them (default: the `s4-gate-ref` folder of the
2026-12-27 session, with the saves in `..\hle`).

**Then timing** (owner's rule, only after the outputs match). The script prints one wall time per side; run it
again with `-RustFirst` to swap the order, at least 3 runs each way, and record the medians here. Both sides run
the same processes one after another, so the expected result is a tie within noise, which keeps Rust.

**Durable copy of the PowerShell originals (2026-12-27):** the session scratchpad can be cleared, so the scripts and inputs are also in `.claude/worktrees/custom3/MMBN4-Decomp/build/gate-ps-ref/` (gitignored, local only: `s4-gate-ref/` and `hle/`). Pass `-Ref <that>\s4-gate-ref` to `rust-port-rt3-ab.ps1` if the scratchpad is gone. The scripts inside still name the scratchpad for their own work files.

## A/B result (2026-12-27)

ThinkPad (ARM64), quiet machine (no agents, Gemini idle, no side work). Tree: `claude/step0` at `f0ab6b4`
(521 hooks), built once by run 1; runs 2-6 used `-SkipBuild`. Driver: runs 1-6 one after another,
18:23-23:41, the order swapped each run.

**Outputs: 0 differences in all 6 runs.** Every compared item was the same: the `check` rows of the five
reference runs (521/521 each), the five `diff` lines (walk RS 6..2185, battle BM 6..1727, forced RS 6..802),
the PET lines, the GCC findings (24 files, 0 fails), the four decomp lines, the smoke `hle` lines and the
input hashes. The Rust gate exited 0 every time.

**Wall time, without the build (s):**

| Run | First | PowerShell | Rust |
|---|---|---:|---:|
| 1 | PowerShell | 1,575.3 | 1,576.6 |
| 2 | Rust | 1,596.5 | 1,581.6 |
| 3 | PowerShell | 1,573.2 | 1,588.4 |
| 4 | Rust | 1,593.6 | 1,579.4 |
| 5 | PowerShell | 1,583.0 | 1,625.3 |
| 6 | Rust | 1,577.0 | 1,585.0 |
| **Median (6)** | | **1,580.0** | **1,583.3** |
| Range | | 1,573.2-1,596.5 | 1,576.6-1,625.3 |

- The medians are 3.3 s (0.2%) apart and the ranges overlap almost entirely: a tie within noise.
- Order effect: the gate that ran **first** was faster in 5 of 6 runs (by 1-42 s). The swap cancels it: with
  each gate in the first slot, PowerShell's median is 1,575.3 s and Rust's 1,581.6 s; in the second slot,
  1,593.6 s and 1,588.4 s.
- Run 5's Rust time (1,625.3 s) is the one outlier; the medians are not moved by it.
- Expected: both gates run the same processes (emulator runs, gcc, make) one after another; only the
  control code differs.

**Decision (owner's rule: identical outputs, speeds within noise -> keep Rust):** `mmbn-qa gate` is the merge
gate. The PowerShell scripts were never committed; their durable copy in `build/gate-ps-ref/` stays (local,
gitignored) as the reference for any later A/B, and is not deleted. Raw results: `result1.txt`-`result6.txt`
of the session scratchpad `rt3-runs/` (not kept).
