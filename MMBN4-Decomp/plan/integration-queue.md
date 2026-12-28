# Integration queue: what gets merged into main, in what order (2026-12-27)

Written by Claude, the integrator. Every branch that is waiting to be merged, the order, the gate each one needs, and the cleanup after. Agent rules: [decomp/06-agent-batches.md](decomp/06-agent-batches.md) (3 Claude agents + Gemini). The cprep rounds feeding this queue are in [decomp/09-cprep-queue.md](decomp/09-cprep-queue.md).

**The gate** (for anything touching `ports/common/hle/` or `decomp/src/modern/`; the scratchpad script `gate-r2.ps1`):
- fuzz RS and BM (`--hle-fuzz`), and the three corpus runs;
- `--diff` ×3, GCC `-Wall -Wextra`;
- `modern-check`, `modern-test`, compare RS and BM;
- smoke `-k hle` in Python and Rust (the same line);
- the PET check and diff.

**It fails** on any bad row, on an empty output file (added 2026-12-27), or on a smoke failure. Patch-only changes need `python patch/build.py --check`.

## The queue

| # | What | Branch / commit | Depends on | Gate | Then |
|---|---|---|---|---|---|
| 1 | ~~**Round 2:**~~ **Done 2026-12-27** (`f177702`, gate PASS on the rerun; duplicate handoffs removed). N11, N8, N9 and gemini cprep12-15, plus the `hand_boost` sentinel fix (the fuzz crash), the opt-in fuzz trace (`MMBN_HLE_FUZZ_TRACE`), and the gate docs (`docs/tests/hle-c2.md`, `06-agent-batches.md`) | `claude/step0` (`09aff2c` plus the uncommitted fix) | the gate rerun (running) | full | 1. Commit the fix and docs on step0, merge `origin/main` in (WP-D7 and the plans), and push to main. 2. In the main checkout, delete the untracked Claude handoffs `cprep10-15` and `b12` once `cmp` shows they match the committed copies |
| 2 | ~~**S1:**~~ **Done 2026-12-27** (`7ce7432`, 42 PASS). in-game tests for StatMAX and Custom3 | `claude-agent/s1-ingame` | none (main-based) | `--check` (it adds a test script only) | Merge the script and `docs/tests/wp-d6-d7.md`. If a step fails, the fix goes in `patch/src/` (Claude), then rerun S1's script |
| 3 | **Round 3** (merged onto round 2 as `d1662da` on step0, gate running 2026-12-27 06:00): RT-1 (Rust `mmbn-split` in `make`), gemini cprep16-20, `HLE_MAX_DEFS` 512 → 1024, the player docs, RT-1 results in the Rust plan | `claude-agent/s2-r3prep` | #1 pushed (rebase or merge main into it) | full, **including fuzz** | Push. Afterwards, on a quiet machine with no agents running: RT-1's whole-`make -B compare` benchmark (Python vs Rust split, medians, hyperfine), recorded in `docs/tests/rust-port-rt1.md` |
| 4 | **N14 + N12 together, one gate** (owner, 2026-12-27): N14 (Soul passives, Karma/PA, chip attack and power; done, `claude/n14` `74e3abd`, 30 hooks) and N12 (AI helpers, Mettaur; resumed 12:28 after the usage limit) | `claude/n14`, then N12's branch (agent worktree `agent-aab15…`) | #3 (the 1024 limit) and N12's commit | full | They touch different hook files (`soul_battle.c`, `enemy_ai.c`). N14 reproduces N8's `C456`/`C47A`/`C4C4`/`F5A6` and N12's `0x0800BFFE` inside its wrappers, so no nesting to fix. Drop duplicate CMake entries. If the gate fails, bisect by gating N14 alone. Their "C missing" lists go to cprep25 (N14's C fixes are in cprep23) |
| 5 | **N13** (status and Custom screen; **done**, `claude/n13` `c12fbee` = part 1 `4528ae9` + part 2, 49 hooks, gate passed; take both parts) | `claude/n13` | #4 | full | Conflicts expected only in `docs/README.md` and `CMakeLists.txt` (check `core_busting_rom.c` isn't listed twice). It also changes `hle_core.c` (8 KB write log for the two tilemap routines) and `hle_util.h`. Copy `ref/saves` into the worktree before the smoke test, or it prints `SKIP hle` and still says ok |
| 5b | **Done 2026-12-27: Gemini's stack cprep21-44** (31b, 32, 32b, 33, 34-37, 37b, 38, 39-42, 44; tips `gemini/cprep32b`, `38`, `41`, `42`, `44`, `31b`, `33`); gate PASS on the rerun after two wrapper fixes (`668fe5f`), [hle-c2.md](../docs/tests/hle-c2.md) | the seven tips | #5 | full | After it: a relax batch drops the declines the fixes made unnecessary (N14's A1-A5 via cprep23; N12's A1-A5 and N13's A6-A8 via cprep25; N13's pick gates, which should start accepting) and checks the accept rates rise |
| 7 | **Gemini cprep21** (emotions and Full Synchro) | `gemini/cprep21` (when done) | #3 (contains cprep20) | Gemini's four checks; Claude reviews | Feeds hook batch N16 (emotion) |
| 8 | **Partly done 2026-12-28: relax batch** (`claude/relax`): declines from cprep4/7/13/14 dropped in 8 hook files; gate PASS, fuzz declines 7,274 → 3,358, [hle-relax.md](../docs/tests/hle-relax.md) | `claude/relax` | #3 | full | **Relax 2 (2026-12-28):** cutscene 02/03/0A/11/12 and map_script 04/06/07/1E/1F/20/21/24-26 done. Left: Custom D4-D6, `sprite_loader`, the canonical-copy move, the frame stepper `0x0802CFF2` |
| 9 | **C3 exit gate:** a new battle corpus (Standard / Mega / Giga / PA chips, Soul unisons) | new saves and scripted battles | #4-#8 | full plus the new corpus | Its gaps go into cprep25 |

When two of #4-#6 finish together, merge one, gate it, then the next. One gate at a time; never two gates on the same exe.

## Branch and worktree cleanup (after #1-#6)

- **Worktrees of finished agents:** N7, N8, N9, N11, `rt1`, `custom3`, `s1-ingame`, `s2-r3prep` and the batch-10 ones.
  1. Delete the `tools`/`ext` junctions and the `decomp/build/*/baserom.gba` links first. Remove links only.
  2. Then `git worktree remove --force`.
  3. Keep the branches.
- **Old branches:** `git branch --no-merged origin/main` lists about 40. Most were merged by cherry-pick (b9/b10 agents, `claude/n1`-`n11`, `gemini/cprep12-14`, …), so git does not see them as merged. **Deleting them is the owner's call.** Until then, list in `docs/` which branch landed in which main commit, if the owner wants the record.

## Open questions for the owner

- Should finished branches be deleted after their work is on main? Recommended: yes, local branches only, after the cleanup list is checked.
