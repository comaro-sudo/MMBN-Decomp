# Tasks for Claude agents, round 3 of 2026-12-27 (main Claude session)

Written 2026-12-27, while the main session finishes the N13 merge gate (`claude/step0`) and fixes the Custom3 DarkChip clamp. Round 2's sheet is [`tasks-claude-agent-2026-12-27b.md`](tasks-claude-agent-2026-12-27b.md):
- S3 and S4 are done;
- N15 and N17 still wait for Gemini's stack to reach `main` ([`plan/integration-queue.md`](../plan/integration-queue.md) #5b).

**Agent limit** ([`plan/decomp/06-agent-batches.md`](../plan/decomp/06-agent-batches.md) rule 5):
- at most 3 Claude agents plus Gemini;
- **while a merge gate runs, at most 1-2 others.**

So **S5 and S6 can start now**, S7 when the N13 gate is done. S5 and S7 only read the emulator; S6 doesn't run it.

## Who is where

| Who | Worktree / branch | Files they own |
|---|---|---|
| Main session | `.claude/worktrees/step0`, `claude/step0`; `.claude/worktrees/s3-custom3-manual` | the N13 and #5b merges and gates; `patch/src/common/wp_d7_custom3.asm`, `patch/build.py`; the plan files |
| Gemini | main checkout, `gemini/cprep*` (rounds 32, 37, 39 next) | `decomp/` |
| **S5** | new worktree off `claude-agent/s3-custom3-manual` (it has the DarkChip fix and S3's `ncp_test.py`), branch `claude-agent/s5-custom3-more` | `patch/test/navicust/ncp_test.py`, `docs/tests/wp-d6-d7.md` |
| **S6** | new worktree off `main`, branch `claude-agent/s6-smoke-sleep` | `patch/test/smoke/smoke.py`, and its Rust twin in `decomp/tools/rust/` if it has the same bug (with a `decomp/notes/` handoff) |
| **S7** | new worktree off `main`, branch `claude-agent/s7-widescreen-field` | `plan/widescreen-field.md` (new), `plan/v1.1.0-backlog.md` row R6 |

## Rules for all

- Read `AGENTS.md` first.
- **Git:** stage by explicit path, commit on your own branch, and **don't push or merge into main**: the main session integrates.
- **What never gets committed:** ROMs, saves, RAM dumps, build output. Line endings are LF.
- **`mmbn4.exe` always runs with `--test` or `--diff`**, output piped. Without them it opens the owner's real data folder.
- **Builds:** only in your own worktree, one build at a time.
- **No benchmarks** while a gate or another agent runs. Leave them for the main session.
- **Copy `ref/saves/`** from the main checkout into your worktree before any emulator run.
- **Processes:** stop only the ones you started, by PID.
- **Final message:** commit ids; what is verified and what is tentative; anything found that belongs to another owner.

## S5: the Custom3 rows S3 left uncovered (start now)

S3 (`5dbb86c`, `docs/tests/wp-d6-d7.md`) found that DarkChips were overwritten by the 10-chip deal. The main session's fix:
- the worried (emotion 1) and dark (5) paths of `CustomScreen_CheckDarkChips` (`sub_0801DE90`) used to `beq` straight to the DarkChip spawn at `_0801DF26`;
- they now `beq` to the clamp at `0x0801DF08`, which cuts `[r5+0x11]` to 8 when it is over 8;
- bytes: `0x0801DEEC` `1BD0` → `0CD0`, `0x0801DEF8` `15D0` → `06D0`, RS == BM.

S3's `-k dark` rows re-check that. Add the rows S3 listed as not covered:
1. **Dark MegaMan (emotion 5)** with Custom3: the same check as worried. Expect hand 8 and DarkChips in slots 8-9. Reach the dark state by play if you can (S3's report says how worried was reached); if you must force a byte, say which.
2. **The boss path (`r4 == 3`):** enemies `0xB4`-`0xB6`, flag `0x0416` set, turn 3 or later. This path always had the clamp; check it still does with Custom3.
3. **JunkSoul with two recycled chips at once:** both slots 8 and 9 filled, hand 8.
4. **The Souls S3 didn't try** (ProtoSoul, GutsSoul, FireSoul, WindSoul, ThunderSoul, WoodSoul, MetalSoul, as available per version): next turn after UNITE with Custom3, hand 10 unless the Soul uses slots 8-9.
5. **No Custom3, any Soul (control):** the vanilla hand sizes are unchanged.

If a row fails, stop and report the RAM values (the format of S3's report). The fix goes in `wp_d7_custom3.asm` (main session). Update `docs/tests/wp-d6-d7.md`.

## S6: smoke runs that survive the machine sleeping (start now)

After the machine slept (about 06:00-12:00 on 2026-12-27), a gate's smoke step failed with "timed out after -21262 s". `patch/test/smoke/smoke.py` measures its subprocess deadlines with wall-clock time.
- Use `time.monotonic()` for every deadline and elapsed time.
- On Windows, `monotonic` keeps counting through sleep. So also detect a jump: compare wall time and monotonic time each poll. If wall time jumped by more than a minute, restart the deadline instead of failing.
- Never print a negative duration.
- **A test without sleeping the machine:** factor the deadline logic into a small function, and unit-test it with a fake clock that jumps.
- If the Rust smoke (`mmbn-qa smoke`, `decomp/tools/rust/`) has the same pattern, fix it the same way and leave a `decomp/notes/handoff-claude-to-gemini-<date>-smoke-sleep.md` (that area is Gemini's).
- **A/B:** the Python and Rust smoke must still print the same `-k hle` line. Run `-k hle` once with each **after** the N13 gate is done, not during it.

## S7: the widescreen field design (after the N13 gate)

`plan/v1.1.0-backlog.md` R6 lists the constants Gemini found:

| What | Value | Found in |
|---|---|---|
| Camera clamp | `width-30` / `height-20` tiles (`FieldCamInitBoundsAndPos` `0x08025DA8`) | cprep34 |
| Tile streaming | ±15/±10 tiles around the camera | cprep35 |
| Object cull | IWRAM `0x03005DC0` (copied from ROM `0x08212CC0`), X `[-0x40, 0x131)`, Y `[-0x20, 0xC1)` | cprep36 |
| Menu sprites | `0x080540BC` | cprep36 |

Write `plan/widescreen-field.md`: how the PC port shows a 16:9 field (for example 424×240 or 400×240, which is the 3DS width) without changing the ROM's game logic.
- **Per constant:** say whether the port patches it in the ROM (a `patch/` change, for widescreen builds only) or overrides it in an HLE hook, and why.
- **The streaming:** how many columns the wider view needs, and whether the 32×32 BG tilemap is enough or the port needs a larger host-side tilemap.
- **The screen edges:** what shows at the map edges (the clamp), in cutscenes, and in battle. Battle stays 240 wide with borders unless there is a clear way; say which.
- **Gemini's cprep37** (scripted cameras, running now) will list every direct camera setter with its 240×160 constants. Leave a section for it.
- **Read** the port's renderer code in `ports/` to see where a wider frame buffer would go. Don't change it; this is a design only.
- **The order of work:** a list of steps the main session can follow, with the test for each.

## Later: hook batches (after #5b, unchanged from round 2)

N15 (cprep21-23) and N17 (cprep24/26) as in round 2's sheet. After them:
- **N22:** the virus families in cprep31 (`core_virus_ai_rom.c`: `BN4_VIRUS_PRESENT`, Billy, Shrimpy). The RS forced battle has Billy ×2, so this batch gets in-game calls, not only fuzz.
