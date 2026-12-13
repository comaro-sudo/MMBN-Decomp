# Plan: port the host tools to Rust, keep whichever is faster (owner request, 2026-12-13)

Goal: port the Python host tools to Rust, measure both, and make the faster one the main tool. The game code doesn't change: the C99 core, the matching `agbcc` C, the asm and ROM build, and the emulator layers stay as they are (see the reasons in Gemini's `decomp/notes/rust-tooling-plan.md`).

## Rules for every port

1. **Same output, byte for byte.** Run the Python tool and the Rust tool on the same input, each writing to its own temporary directory. Then `diff -r` the two outputs: no difference allowed. For the decomp, both ROMs must still compare OK (`make -B compare` for RS and BM).
2. **Measure fairly.** Do at least 3 warm runs of each on the same machine, at the same time, and record the median wall time. If `hyperfine` is installed, use it; if not, a small timing loop is enough. Note the machine load, because other WSL builds skew the numbers.
3. **The winner becomes the main tool.** The pipeline (`regen.sh`, `patch/build.py`, the QA scripts) calls the Rust binary when it is faster *and* identical. The Python tool stays in the repo as the reference and fallback (a `--python` switch or an env var such as `MMBN_PY_TOOLS=1`). If the Rust one isn't faster, Python stays main and the Rust port is kept only if it adds something.
4. **Workspace:** new code goes in `decomp/tools/rust/` (the existing 12-crate pure-`std` workspace). Add crates or binaries there; no new external dependencies unless the measured win needs them.
5. **Don't rewrite the committed tree** while measuring: write to temp dirs. ROM bytes are read from `roms/` at run time and never committed.

## Work packages

| ID | Python today | Rust target | How to check it's identical | Expected win |
|---|---|---|---|---|
| **R-1 regen core** | `decomp/tools/disasm.py` (fast and verified passes), `merge_bm.py` | `mmbn-regen` binary, built on `mmbn-disasm` | Generated `asm/*.s` identical to Python's for every segment, RS and BM | High: this is the slow part of `regen.sh` |
| **R-2 emitters and coverage** | `coverage.py` and the generic emitters `regen.sh` loops over (pointer and descriptor tables, cutscene, map and NPC scripts, `emit_script_gaps`) | `mmbn-emit` subcommands | Applied to the same input tree, output identical | Medium. The one-off `emit_b7_*` / `emit_b8_*` emitters stay Python |
| **R-3 patch build** | `patch/build.py` (`--check`), `patch/tools/release.py` | `mmbn-build` binary using `mmbn-patcher` (armips stays the assembler) | Same `.bps` bytes and SHA-1s, same `--check` verdicts, same zip contents | Low to medium: armips dominates |
| **R-4 QA** | `patch/test/smoke/smoke.py`, the save checks | `mmbn-qa` binary (uses `mmbn-save`, `mmbn-diff`) | Same pass/fail per check on the same builds | Low |
| **R-5 PC host extras** | none: save manager, launcher/settings UI, netplay relay | new crates | n/a | These are new features, not ports. They wait for the owner's go-ahead |

## Order and integration

1. R-1 to R-4 run in parallel, one agent each, each in its own worktree (`C:\proyectos\MMBN-wt\rust-N`).
2. Each package reports its equality proof and timing table in `docs/tests/rust-port-<id>.md`.
3. The main session merges a package only if its output is identical, then switches the pipeline to whichever tool is faster.
4. Finally, rerun a full `regen.sh`. It must reproduce the committed tree, and both ROMs must compare OK.

## Status

- 2026-12-13: plan written; R-1 to R-4 started in worktrees `C:\proyectos\MMBN-wt\rust-1`..`rust-4` (branches `claude-agent/rust-N`). Agent ids (for SendMessage): R-1 a9b1ad1caf90e08aa, R-2 af3cd36284d5510d0, R-3 ac47842f2a34ea5cc, R-4 a148a95ccb5a9ebe1. Worktree helper: create with junctions (`tools`, `ext`, `ref/*`) and ROM hardlinks; remove junctions with `cmd /c rmdir` before `git worktree remove`.
- **R-3 done (merged as `88bf3bc`):** the output is identical (`.bps`, SHA-1s, `--check`, release members), but it is **not faster**, because armips, TextPet, flips and the PIL scripts dominate the run time. Python stays the main tool, and `mmbn-build` is an optional drop-in (`docs/tests/rust-port-r3.md`). The worktree is removed.
- Also pending on main: the full `regen.sh` run started 2026-12-13 ~16:10 (log in WSL `/tmp/regen93.log`); when done, `git status` must be clean and both compares OK.
