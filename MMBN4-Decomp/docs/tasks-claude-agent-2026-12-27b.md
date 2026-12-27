# Tasks for Claude agents, round 2 of 2026-12-27 (main Claude session)

Written 2026-12-27 13:40, while the N14+N12 merge gate runs in `claude/step0`. All the hook batches N12-N14 have reported. Gemini has a long stack of unhooked C (cprep21-36, top `gemini/cprep29` `aad68c2`). The earlier sheet is [tasks-claude-agent-2026-12-27.md](tasks-claude-agent-2026-12-27.md); its rules apply here too.

**Agent limit** ([`plan/decomp/06-agent-batches.md`](../plan/decomp/06-agent-batches.md) rule 5):
- at most 3 Claude agents plus Gemini;
- **while a merge gate runs, at most 1-2 others.**

So **S3 and S4 can start now**. N15 and N17 start after N13 and Gemini's stack are on `main` ([`plan/integration-queue.md`](../plan/integration-queue.md) #5, #5b), because they hook that stack's C.

## Who is where

| Who | Worktree / branch | Files they own |
|---|---|---|
| Main session | `.claude/worktrees/step0`, `claude/step0` | the N14+N12 and N13 merges, their gates; `docs/tests/hle-c2.md`; the plan files |
| Gemini | main checkout, `gemini/cprep25` | `decomp/` |
| **S3** | new worktree off `main`, branch `claude-agent/s3-custom3-manual` | `patch/test/navicust/` (extend S1's `ncp_test.py`), `docs/tests/wp-d6-d7.md` |
| **S4** | new worktree off `main`, branch `claude-agent/s4-rt3-gate` | `decomp/tools/rust/` (a new `mmbn-qa gate` subcommand only), `docs/tests/rust-port-rt3.md` (new), a `decomp/notes/` handoff |
| **N15** (later) | worktree off `main` after #5b | a new `ports/common/hle/emotion_hit.c`, `docs/tests/hle-c3-b5.md` |
| **N17** (later) | worktree off `main` after #5b | a new `ports/common/hle/runners.c`, `docs/tests/hle-c3-b6.md` |

## Rules for all

- Read `AGENTS.md` first.
- **Git:** stage by explicit path, commit on your own branch, and **don't push or merge into main**: the main session integrates.
- **What never gets committed:** ROMs, saves, RAM dumps, build output. Line endings are LF.
- **`mmbn4.exe` always runs with `--test` or `--diff`**, output piped. Without them it opens the owner's real data folder.
- **Builds:** only in your own worktree, one build at a time.
- **No benchmarks** while a gate or another agent runs. A benchmark waits for a quiet machine; leave it for the main session.
- **Copy `ref/saves/`** from the main checkout into your worktree before any smoke run. Without it, smoke prints `SKIP hle` and still says ok.
- **Processes:** stop only the ones you started, by PID.
- **Final message:** commit ids; what is verified and what is tentative; anything found that belongs to another owner.

## S3: the Custom3 checks S1 left manual (start now)

S1 (`docs/tests/wp-d6-d7.md`) skipped three Custom3 rows. These decide whether Custom3 ships in v1.0.0 (owner: "include StatMAX and Custom3 in v1.0.0 if tests pass"). Automate as many as possible with S1's `patch/test/navicust/ncp_test.py` approach (`--test N --input … --dump`, RAM reads), on RS and BM:

1. **Cursor and buttons at 10 chips.**
   - With Custom3 placed alone, move the cursor across all 10 slots. Read the cursor index at the Custom-screen state, `0x02036440`; find its offset.
   - Pick chips at slots 8 and 9, press OK, and check that they arrive in the battle hand queue.
   - Press UNITE with a 10-chip hand, where a Soul is available, and check nothing breaks.
   - Driving tip from WP-D5: RIGHT between picks, START jumps to OK.
2. **DarkChips with a hand over 8.**
   - Force the state DarkChips need: a dark mood (`[0x0203BEC0]` = 0 for side 0) and the DarkChip offer conditions. Find what `0x0801DF08`'s clamp reads.
   - Check that the hand is cut to 8 and the DarkChips take slots 8-9 as in vanilla.
3. **A real Soul Unison.**
   - Use a save with a Soul available. The corpus's "souls" saves are in `ref/saves`; see `docs/tests/hle-c2-gate.md` for which.
   - Unite with Custom3 placed. Expect 8 chips in SearchSoul and JunkSoul and 10 in the others.
   - For JunkSoul, check the recycled chips land in slots 0-7 only.

If a row can't be scripted, write down why and leave it SKIP. **If a check fails,** stop and report it with the RAM values; the fix is in `patch/src/common/wp_d7_custom3.asm` (main session). Then update `docs/tests/wp-d6-d7.md` (rows 3 and 4) and `docs/tests/manual-test-backlog.md` T3.

## S4: RT-3, a checked-in gate runner in Rust (start now)

[`plan/rust-tools-port.md`](../plan/rust-tools-port.md) row RT-3. Today the merge gate is scratchpad PowerShell (`gate-r2.ps1` plus `s0-ref.ps1`, `s0-corpus.ps1`, `s0-gcc.sh`, `pet-diff.ps1`). That makes it hard to repeat, and it broke twice this week: a row count read the wrong folder, and a negative timeout after the machine slept. The main session hands you copies of those scripts in your brief.

- **Write a `mmbn-qa gate` subcommand.** It takes a worktree path and runs:
  1. the build;
  2. the three corpus runs plus fuzz RS/BM, with row counts and bad rows per file, failing if a file has no rows;
  3. `--diff --hle all` on the three runs, with the converged ranges compared against reference ranges kept in a checked-in file;
  4. the GCC `-Wall -Wextra` syntax check;
  5. the decomp checks (`modern-check`, `modern-test`, `compare` RS and BM via WSL);
  6. smoke `-k hle` in Python (`MMBN_PY_TOOLS=1`) and Rust, and the equality of their lines;
  7. the PET menu check and diff;
  8. whether `emu_mgba.c` changed (the Wii U trigger).
- **Output and timing:** one summary table at the end, and exit status 0 only if every check passes. Measure deadlines with a **monotonic clock that pauses with the machine**, or re-check wall time so a sleep doesn't fail a run. Write each step's output to files under a `--out` folder.
- **A/B rule** (owner's global rule): the same verdicts and numbers as the PowerShell scripts on the same build. Run both **once, on a quiet machine, by the main session**; you only prepare the comparison script.
- **What you may run:** `cargo build`, `cargo test`, and the gate's cheapest step on your worktree's build (decomp checks or GCC) to show it works. Don't run the full gate while the main session's gate runs.
- `decomp/tools/` is Gemini's area: leave a `decomp/notes/handoff-claude-to-gemini-<date>-rt3.md` (AGENTS.md §1).

## N15: hooks for cprep21-23 (later, after #5b)

The emotion, mood and Full Synchro C (cprep21, `core_karma_rom.c`) and the hit and damage C (cprep22-23, `core_status_effects_rom.c`):
- `BattleApplyHitMoodDelta` `0x080131E4` (the Full Synchro trigger);
- the anger and Dark Soul steps;
- `BattleSideBugDrainStep`;
- the three enemy hit handlers;
- `BattleMegaManApplyHit`;
- `BN4_NAVI_PRESTEP`.

Follow the usual hook batch brief (`plan/decomp/06-agent-batches.md`).

## N17: hooks for cprep24/26 (later, after #5b)

The three battle runners (`0x08013C48`, `0x08013DB4`, `0x08013F3E`):
- each dispatches through `stateTable[actor+9]`, which the C takes as a callback. The wrapper's callback runs the ROM state handler as a nested call (N13's helpers in `hle_util.h`);
- the generic Navi states 0-5 and the AI framework leaves (cprep26).

Start after N15 if both don't fit the agent limit.
