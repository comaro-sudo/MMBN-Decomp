# Tasks for two side agents while N12-N14 run (main Claude session, 2026-12-27)

Goal: work that can go ahead in parallel while the hook batches N12, N13 and N14 run in their worktrees and the main session hunts the round-2 fuzz crash in `claude/step0`. Each agent has its own worktree and touches no file the others use.

**Agent limit:** at most 4 agents at once. N12, N13 and N14 hold three slots, so **S1 starts now and S2 when the first batch agent reports**, unless the owner allows a fifth.

## Who is where

| Who | Worktree / branch | Files they own |
|---|---|---|
| Main session | `.claude/worktrees/step0`, `claude/step0` | the round-2 fuzz crash (`ports/common/hle/*`, `decomp/src/modern/*` fixes); `docs/tests/hle-c2.md` |
| N12, N13, N14 | `agent-aab15…`, `agent-ad01…`, `agent-aad7…` | their hook areas |
| Gemini (when the owner runs it) | main checkout, `gemini/cprep19` | `decomp/` (cprep19: static audit of the round-2 C) |
| **S1** | new worktree off `main` @ `49a8919`, branch `claude-agent/s1-ingame` | `patch/test/navicust/` (new), `docs/tests/wp-d6-d7.md` (new) |
| **S2** | new worktree off `claude/step0` HEAD, branch `claude-agent/s2-r3prep` | the round-3 merge on its branch; `plan/rust-tools-port.md`; `docs/player-readme-draft.md`, `docs/player-readme-es-draft.md`, `docs/release-notes-draft.md` |

## Rules for both

- Read `AGENTS.md` first. Stage by explicit path, commit on your own branch, and **don't push or merge into main**: the main session integrates.
- Never commit ROMs, saves, RAM dumps or build output. Line endings are LF.
- **`mmbn4.exe` always runs with `--test` or `--diff`**, and its output is piped. Without them it opens the owner's real data folder (`AppData\Roaming\MMBN4Overhaul`).
- **Build only in your own worktree**, and don't start a second build while one is running there. Five builds share the machine.
- **No benchmarks** while other agents run (the RT-1 whole-`make` timing waits for a quiet machine).
- Stop only processes you started, by PID. Other agents' `mmbn4.exe` copies run from their own worktree paths.
- **Final message:** commit ids; what is verified and what is tentative; anything found that belongs to another owner.

## S1: in-game tests for WP-D6 StatMAX and WP-D7 Custom3

The procedures are in [`plan/stat-program.md`](../plan/stat-program.md) §5 and [`plan/custom-ten.md`](../plan/custom-ten.md) §7. Automate them with `mmbn4.exe --test N --input … --dump`, using RAM reads, the same way as [`patch/test/wildcard/pa_battle.py`](../patch/test/wildcard/pa_battle.py). Build the patch with `python patch/build.py` and the PC exe with `python ports/pc/build_pc.py`, both in your worktree.

1. **Saves:** make test saves with the Rust save tool (`decomp/tools/rust`, `mmbn-save`) from the net saves the smoke test uses. Work on copies in a temp folder only.
   - (a) Standard and Mega Libraries complete, flag `0x0E74` clear;
   - (b) one short of complete;
   - (c) Custom3 already owned.
2. **Custom3 grant:** open the Navi Customizer.
   - Save (a): flag `0x0E74` gets set and the NaviCust inventory holds one item `0x144` in Yellow.
   - Reopen: still one.
   - Save (b): nothing is given.
   - Do this for RS and BM.
3. **10 chips:** place Custom3 alone, Run, then start a battle. It is enough to read hand size `0x02036451` (Custom state `0x02036440` + `0x11`) on the first Custom screen; expect 10. Then add Custom1: Run must report a bug, and the class-3 counter at `[sl+0x64]+3` must be 1 or more.
4. **Clamp (if reachable with the saves you have):** in SearchSoul or JunkSoul the hand is 8. If you cannot reach a Soul, say so and skip.
5. **StatMAX:** check the apply step instead of the Duo fight. Place StatMAX, Run, start any battle, and read vars 5-7 (expect 4) and the HP bonus (+400). The Duo-deletion grant stays a manual test unless you find a battle-record route like `forced_battle_rom` in the smoke test.
6. **Write up:** add the script (`patch/test/navicust/ncp_test.py`) and the results in `docs/tests/wp-d6-d7.md`, with a row per step: PASS, FAIL or SKIP, with the RAM values seen. If something fails, describe it exactly and don't fix the patch: the main session owns `patch/src/`.

## S2: round-3 merge prep, and docs

1. **Merge branch:** in your worktree (from `claude/step0` HEAD, which already has round 2's merges), merge in this order:
   - `claude/rt1` (`c9cd774`), which makes `make` use the Rust split tool;
   - `gemini/cprep18` (`9e0af53`, which contains cprep16 and cprep17).

   Resolve only list conflicts (CMake sources, the `HLE_AREAS` rows, docs indexes) by keeping both sides. Stop and report on any other kind of conflict.
2. **Raise `HLE_MAX_DEFS`** from 512 to 1024 in `ports/common/hle/hle_util.h:288`. It is safe: `emu_mgba.c` already has `HLE_MAX 1024`, and immediates are matched by address. Add a CMake entry for any new `decomp/src/modern/*.c` that the PC link needs (check `core_sprite_cache_rom.c`).
3. **Checks:**
   - decomp `make modern-check`, `make modern-test`, and `make -B compare` for RS and BM (from PowerShell, see `AGENTS.md`);
   - `python ports/pc/build_pc.py`;
   - `mmbn4.exe --hle check` on the three corpus runs **without** `--hle-fuzz` (the fuzz crash is round 2's and is being fixed in step0). Expect every row OK.
   - Write the results in `docs/tests/hle-c2.md` under a new heading "Round 3 prep (not merged)", on your branch only.
4. **Docs:**
   - `plan/rust-tools-port.md`: record RT-1's results (identical outputs; split about 4×, `c_to_inc` 1.6-3.6×; the whole-`make` timing not measured yet), from `docs/tests/rust-port-rt1.md` on `claude/rt1`.
   - Player docs: add short StatMAX and Custom3 entries (what, how to get them, the Custom1/2 bug) to `docs/player-readme-draft.md` and the Spanish `docs/player-readme-es-draft.md`, plus two lines in `docs/release-notes-draft.md`. Facts come from `patch/README.md` (WP-D6, WP-D7 rows) on main. Write for players: no addresses.
5. **Don't touch** `claude/step0` itself, `TODO.md`, `decomp/notes/` or `patch/src/`.

## After both report

The main session:
- reviews S1's results;
- merges S1's test script and doc into main;
- merges S2's branch after the round-2 fix lands in step0, rerunning the full gate including fuzz.
