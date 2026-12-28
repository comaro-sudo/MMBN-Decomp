# Running Stage C batches with parallel agents

How the HLE hook batches of Stage C (plans C-2 to C-4, [03-functional-c.md](03-functional-c.md)) are split across agents running at the same time. Written 2026-12-26, after the first two parallel batches (C-2 batch 5 and C-3 batch 1) ran next to the main session's batch 4.

## What collides

Running batches side by side this session showed where two agents get in each other's way:

| Shared thing | What goes wrong |
|---|---|
| `ports/common/hle_hooks.c` | Every batch added wrappers, `DEFS` rows and `fuzz_setup` cases to the same file. Merges conflicted unless each batch kept to its own block. **Solved by step 0:** one area file per batch. |
| Harness changes | One batch changed check mode (shared exit hooks, locate-before-patch) while an agent worked from an older base without them. That agent then had to avoid functions with shared exits. |
| Smoke lists | `HLE_FUNCS` and the summary text lived in both `patch/test/smoke/smoke.py` and `decomp/tools/rust/mmbn-qa/src/main.rs`, and had to stay identical. **Solved by step 0:** both read `mmbn4 --hle-required`. |
| Shared docs | `docs/tests/hle-c2.md`, `ports/pc/README.md`, `docs/README.md`, the status line in `03-functional-c.md`. |
| Gemini's C | Fixes land in `decomp/src/modern/*.c` and `modern_api.h`. Two batches fixing one file means a conflict in Gemini's area. |
| Fuzz scratch RAM | Each batch's fuzz inputs need EWRAM that the others' inputs and the game don't use. |
| Test saves and `run.sav` | Two runs writing one `run.sav` corrupt each other's input. |
| CPU | Parallel builds and emulator runs skew the Python/Rust timing A/B. `--check`, `--diff` and the fuzz are deterministic, so they stay valid. |

## Roles

- **The integrator** is the main Claude session. It alone:
  - changes the harness core (check mode, probe, `emu_mgba.c`, `main.c`);
  - edits the smoke lists, the shared docs and the plan files;
  - merges agent branches into `main`, reruns the full gate, runs the timing A/B, commits and pushes.
- **A batch agent** runs one batch in its own git worktree (`.claude/worktrees/`, gitignored). It owns only:
  - its block in the hook file;
  - its results file;
  - the decomp C files its batch is assigned;
  - its own build folder, scratch folder and save copies.

  It commits on its worktree branch and never pushes.
- **Gemini** owns `decomp/`. Agents fix its C only for a mismatch the check proves, and record each fix in a `decomp/notes/handoff-claude-to-gemini-<date>-<batch>.md`.

## Step 0: one file per batch (after the two running agents are merged)

Make a batch a set of new files instead of edits to shared ones:

1. **Split `hle_hooks.c`.**
   - **Harness:** `ports/common/hle/hle_core.c` (install, report, probe, check, fuzz loop).
   - **Shared code:** `hle_util.h` holds the shared helpers (flags, `push_words`, `ram_ptr`, the RNG step, the BIOS models, the fuzz RNG) and the `HleDef` row format.
   - **One file per area,** in the same folder: `rng_flags.c`, `camera_col.c`, `misc.c`, `physics.c`, `mem_bcd.c`, `sprites.c`, `objects.c`, `camera_bg.c`, `battle_panels.c`, `save_lz77.c`.
   - **What an area file exports:** its rows (`hle_defs_<area>`, `hle_n_<area>`) and its fuzz input setup (`hle_fuzz_<area>`). The core calls only the function's own area to set up its fuzz inputs.
2. **Registry:** `ports/common/hle/registry.c` holds one `HLE_AREAS` list, the only shared line per batch.
   - The core joins the areas' rows in that order at first use.
   - It stops with a message if a name or Red Sun address appears twice, or if there are more than `HLE_MAX_DEFS` (512) rows.
   - **Exits are not checked,** because shared exits are allowed (batch 4).
   - **Fuzz scratch ranges are not checked** either. They stay in each batch's brief; see the "Fuzz scratch RAM" row above.
3. **CMake** globs `ports/common/hle/*.c` (`CONFIGURE_DEPENDS`), so a new area needs no CMake edit. The integrator still adds the decomp C files a batch needs.
4. **Results files:** one per batch, `docs/tests/hle-<phase>-<batch>.md` (e.g. [hle-c2-b5.md](../../docs/tests/hle-c2-b5.md)). The phase pages (`hle-c2.md`, `hle-c3.md`, `hle-c4.md`) carry the headline numbers.
5. **Smoke lists move to data.** Each table row marks whether the game must reach it (`HleDef.required`). Python and Rust both read the list from `mmbn4 --hle-required` instead of hard-coding it, so a batch no longer edits two languages.

**Done 2026-12-26**, on branch `claude/step0`:
- **Stage 1:**
  - the `required` flag and `--hle-required`, which `smoke.py` and `mmbn-qa` now read;
  - the table grouped by area;
  - fuzz seeds per function name, so adding or moving a row changes no other function's inputs. That is what lets stage 2 be proved byte-identical.
- **Merges:** C2-B6, C3-B1, C4-B1 and C2-B5 were merged into the single file, which they were written against, and the full gate was rerun. Result: 141 hooks; see the merge section of [hle-c2.md](../../docs/tests/hle-c2.md).
- **Stage 2:** the split. `--hle check` prints byte-identical output before and after, for the fuzz in RS and BM and for the three corpus runs.

**What a batch touches now:**
- one new area file `ports/common/hle/<area>.c`, with its wrappers, rows and fuzz function;
- one line in `HLE_AREAS`;
- its results page.

Shared helpers it needs go in `hle_util.h`. That is a shared file, so name such additions in the report.

## Assignment rules

1. **One batch, one address range, one set of C files.**
   - Two batches running at once never share a decomp C file, and never have functions that tail-call into or share a return with the other's.
   - Adjacent ranges in the same file (`code_00` setters next to the sprite cache, say) go to the same agent, or run one after the other.
2. **Size:** 15–30 functions per batch, or one subsystem if it is smaller.
3. **Leaves first.** A function that calls unhooked game code can't be checked as one call. Its parents wait until its callees are hooked, or are split into a pure function and a caller.
4. **The integrator surveys first.** Before an agent starts, it lists the functions, RS addresses, Blue Moon deltas, first words, exits, the C files, and which corpus run reaches what. The brief carries that list, so the agent doesn't spend half its time finding the scope.
5. **3 Claude agents at once, plus Gemini: at most 4 in total** (owner, 2026-12-27; was "at most 4 agents", 2026-12-26). The default mix:
   - **2 hook-batch agents**, picked so they don't touch the same areas;
   - **1 side agent** for tests, docs or merge prep, which uses far less CPU;
   - **Gemini** on its cprep round, in its own branch.

   Why: the laptop has 12 cores, each gate runs several `mmbn4.exe` check runs plus CMake and WSL builds, and integration is serial (one review and one gate of about an hour per batch). More agents slow every run and queue up behind the gate. Timing A/Bs and benchmarks wait for a moment with **no** agents running; a merge gate is best with at most 1-2 others running.
6. **Every agent starts from the current `main`**, after the last merge, so it has the newest harness.

## The batch queue

Status 2026-12-26. "Parallel with" names batches that may run at the same time as this one.

| ID | Scope | C files (`decomp/src/modern/`) | Needs | Parallel with | Status |
|---|---|---|---|---|---|
| C2-B5 | New Game+ backup/restore `0x08000EC0..0x080016F0`, save checksum `0x08048960`/`0x0804898E`, LZ77 wrappers | NG+ (to find), `core_sram_save_rom.c`, `core_save.c`, `core_lz77.c` | — | C3-B1 | merged 2026-12-26 (4 hooks; NG+ came later as N1) |
| C3-B1 | Field panels (`0x080091BC`, `0x08009740`, `0x0800A3A8`) and battle leaves | `core_panel_rom.c`, battle `*_rom.c` leaves | — | C2-B5 | merged 2026-12-26 (31 hooks) |
| Step 0 | Split the hook file, registry, smoke lists as data | `ports/` only | B5 and C3-B1 merged | none (integrator) | done 2026-12-26 |
| C2-B6 | Object list leaves `0x0800312C..0x080033D4` and sprite cache Lookup `0x08002ACA` / ClearNextSlot `0x08002C54` (the load functions wait: they call the LZ77 wrapper of C2-B5) | new GBA-address C (owner: an agent may write it) | — (started before step 0, block rules) | C2-B5, C3-B1, C4-B1 | merged 2026-12-26 (17 hooks) |
| C2-gate | Exit gate: `--diff` over all corpus runs plus a new PET menu run, passing 100% | — (corpus inputs and saves) | C2-B6 | any | met 2026-12-26 with all 141 hooks ([hle-c2-gate.md](../../docs/tests/hle-c2-gate.md)) |
| N1 (C2-B7) | New Game+ backup/restore, flag pairs | `core_ngplus_rom.c` | cprep2 | N2-N4 | done (32 hooks, [hle-c2-b7.md](../../docs/tests/hle-c2-b7.md)); merged 2026-12-26 |
| N2 (C3-B3a) | Status bits, ailment timers, barrier, shadow timer | `core_status_effects_rom.c` | cprep2, cprep3 | N1, N3, N4 | merged 2026-12-26 (27 hooks, [hle-c3-b3a.md](../../docs/tests/hle-c3-b3a.md)) |
| N3 (C3-B4a) | Navi stats, emotion, mood, karma, chip record | `core_navi_stats_rom.c`, `core_karma_rom.c`, `core_records_rom.c` | — | N1, N2, N4 | merged 2026-12-26 (21 hooks, [hle-c3-b4a.md](../../docs/tests/hle-c3-b4a.md)) |
| N4 (C4-B2a) | Map script operand readers, 28 opcodes, flag ranges | `core_map_script_vm_rom.c`, `core_number_trader_rom.c` | — | N1-N3 | merged 2026-12-26 (36 hooks, [hle-c4-b2a.md](../../docs/tests/hle-c4-b2a.md)) |
| N5 (C3-B2) | Custom Screen hand, deck, selection | `core_custom_*_rom.c`, `core_battle_queue_rom.c`, `core_pa_rom.c` | cprep2, N3 | N6, N10 | done (28 hooks, [hle-c3-b2.md](../../docs/tests/hle-c3-b2.md)); merged 2026-12-26 with N6, N10, cprep7/8 (345 hooks) |
| N6 (C4-B2b) | NPC VM helpers, opcodes `0x00..0x20` | `core_npc_vm_rom.c` | — | N5, N10 | done (38 hooks, [hle-c4-b2b.md](../../docs/tests/hle-c4-b2b.md)); merged 2026-12-26 |
| N7 (C2-B8) | Sprite loaders, camera scroll writers, GFX queue | `core_sprite_loader_rom.c`, `core_camera_scroll_rom.c`, `core_queues_rom.c` | cprep2 | any | done (19 hooks, [hle-c2-b8.md](../../docs/tests/hle-c2-b8.md)); merged 2026-12-26 with cprep9-11 (364 hooks) |
| N8 (C3-B4b) | Soul rules and bonuses | `core_soul_rules_rom.c`, `core_soul_bonus_rom.c` | N2, N3, cprep5 (B1, B2) | N7, N11 | done (16 hooks, 273 on its base; `claude/n8` `d16ce1d`, gate passed; C differences in Gemini's cprep13 B6-B8); merged 2026-12-27 (round 2, 421 hooks) |
| N9 (C4-B2c) | NPC opcodes `0x24..0x4B` | `core_npc_vm_rom.c` | N6, cprep7 (B) | N8, N11, N13 | done (28 hooks, 373 on its base; `claude/n9` `544c2fe`, gate passed): ops `24..27`, `32..41`, `45`, `4B`, cprep7's `17`, `22`, `23`, both dispatchers and the collision push; ops `03` and `21` deferred (their callees aren't hooked); C difference for Gemini: op `0x23` at an unaligned npc rotates the word once where the asm rotates it twice; merged 2026-12-27 (round 2, 421 hooks) |
| N10 (C4-B2d) | Cutscene lifecycle, wait bits, opcodes | `core_cutscene_vm_rom.c` | N4, cprep3 | N5, N6 | done (22 hooks, [hle-c4-b2d.md](../../docs/tests/hle-c4-b2d.md)); merged 2026-12-26 |
| N11 (C3-B3b) | Actor status leaves, damage lookups | `core_actor_status_rom.c`, `core_damage_rom.c` | N2, N3, cprep5 (B3); exit limit 8 for `BN4_DIRECTION` (done) | N7, N8 | done (13 hooks, 270 on its base; `claude/n11` `d242941`, gate passed; C differences in Gemini's cprep13 B1-B5); merged 2026-12-27 (round 2, 421 hooks) |
| N12 (C4-B3a) | Shared AI helpers, Mettaur decisions | `core_enemy_ai_rom.c`, `core_navi_pal_rom.c` | N2, N3, N8, cprep8 (B1); cprep10 (B) if merged | N9, N13, N14 | done (21 hooks, `claude/n12` `c318861`, [hle-c4-b3a.md](../../docs/tests/hle-c4-b3a.md)); 5 C differences for Gemini (cprep25, fixed); merged 2026-12-27 with N14 (472 hooks) |
| N13 (C3-B2b) | The callers cprep6 unblocked (status `0x08012D62`, `131E4`, `133CE`, `13410`; Custom Screen `1EE6C`, `20350`, `1FC00`), their callees, N5's pick gate `0x08020306` with `0x080085F4`, and seven functions with C but no hook | existing status and Custom Screen area files | N5, cprep6, cprep8 (B5) | N9, N12, N14 | done (49 hooks, `claude/n13` `c12fbee`); merged 2026-12-27 (521 hooks; needed `HLE_MAX` 4096, `0867a21`), gate PASS, 2,680,570 smoke calls |
| N14 (C3-B4c) | Soul passives with `0x08012ED0`, Karma/PA leaves, `0x0800C08E`, `0x08007F6A`, `BN4_CHIP_ATTACK` with its callees and `BN4_CHIP_POWER` | `core_soul_rules_rom.c`, `core_karma_rom.c`, `core_pa_rom.c`, `core_battle_state_rom.c`, `core_enemy_ai_rom.c` | cprep8, cprep9 | N9, N12, N13 | done (30 hooks, 394 on its base; `claude/n14` `74e3abd`, gate passed, [hle-c3-b4c.md](../../docs/tests/hle-c3-b4c.md)); 4 C differences for Gemini (cprep23, fixed); merged 2026-12-27 with N12 (472 hooks) |
| Relax N3/N4 | Drop the declines cprep4 made unnecessary in `navi_stats.c` and `map_script.c` | — | cprep4 (merged) | any | **done 2026-12-28**, [hle-relax.md](../../docs/tests/hle-relax.md); **relax 2 done 2026-12-28:** ops 04/06/1E/1F/20/21 (cprep48), 07, 24-26 |
| Relax N5/N6/N10 | Drop the declines cprep7 made unnecessary; hook the cutscene frame stepper `0x0802CFF2` (cprep9's camera sub-VM); move wrappers to the canonical C copies (cprep9 D2) | — | cprep7, cprep9, the N5/N6/N10 merge | any | **partly done 2026-12-28**, [hle-relax.md](../../docs/tests/hle-relax.md) (cprep7 flags, ops 09/0D/0E/1B, D2/D3, cprep13/14); cutscene ops 02/03/0A/11/12 done in relax 2 (2026-12-28); left: Custom D4-D6, the frame stepper, the canonical-copy move, `sprite_loader` `*Ex` |
| C3-gate | Exit gate: corpus across Standard / Mega / Giga / P.A. chips and Soul unisons | — (new scripted battles and saves) | N2, N3, N5, N8, N11 | any | open |
| C4-B1 | Camera shake `0x0802608C`, appear bits `0x080019A8..`, BG scroll callbacks `0x08001ED0..0x08001F88`, blend/render clears `0x08001D80..` | `core_camera_rom.c`, `core_bgscroll_rom.c` | — (started before step 0, block rules) | C2-B5, C3-B1, C2-B6 | merged 2026-12-26 (20 hooks) |

**N1-N12** come from [07-batch-survey.md](07-batch-survey.md) (2026-12-26) and replace the old C3-B2..B4 and C4-B2..B3 rows with smaller scopes. The cprep rounds are Gemini's C for them (`decomp/notes/handoff-claude-to-gemini-2026-12-26-cprep*.md`). Harness limits that shape the batches: [hle-c2.md, "Harness limits to know"](../../docs/tests/hle-c2.md).

Files without `_rom` in their name may be behavioural C rather than ROM-traced. Each batch's survey checks which functions have C that follows the asm, and lists the rest as work for Gemini.

## Per-batch protocol

1. **Survey** (integrator): scope list, addresses, deltas, first words, exits, C files, corpus reach, free fuzz scratch range. Add the batch to the queue table.
2. **Brief** (integrator to agent), with these parts:
   - goal and scope list;
   - the files to read first;
   - the isolation rules: worktree; junctions for `roms/`, `tools/`, `ext/`; own build, scratch and saves; only stop its own processes;
   - where its code and docs go;
   - the commands with expected results;
   - the batch 3 lessons: declined inputs run the asm, BIOS scratch, cycle charges;
   - the git rules;
   - the report format.
3. **Work** (agent): wrappers, fuzz, mutations, corpus, `--diff`, GCC, `make modern-test` and `make -B compare` if it changed C. It commits on its branch and reports.
4. **Merge** (integrator), in this order:
   1. Cherry-pick the agent's commit onto `main`. Since step 0, a conflict can only come up in `registry.c`'s `HLE_AREAS` list, in `hle_util.h`, or in a shared doc.
   2. Rebuild, then rerun the whole gate on all hooks: the fuzz on every function, the new mutations, the corpus check, `--diff` on all three runs, `make modern-test`, `make -B compare` for RS and BM, the smoke suite (Python with `MMBN_PY_TOOLS=1` and Rust, identical; without the variable `smoke.py` runs the Rust tool), GCC, and the Wii U build if `emu_mgba.c` changed.
   3. Check the batch's `required` flags, then update the shared docs, this queue and the memory notes.
   4. Run the timing A/B when no agent is running.
   5. Commit and push, then delete the worktree.
5. **If an agent fails** or runs out of budget, its branch still holds its partial work. The integrator reads the report and either finishes the batch itself or gives a new agent the same brief plus "continue from branch X".

## Brief template

Copy this into the agent prompt and fill in the `<...>` parts. It collects the setup lessons from batches 4 to 6, C3-B1 and C4-B1.

```text
Goal: <batch id>: <one line>. Scope: <functions, with addresses, or "survey only">.

Read first: AGENTS.md; MMBN4-Decomp/plan/decomp/06-agent-batches.md;
MMBN4-Decomp/docs/tests/<latest hle-*.md>; ports/common/hle/hle_util.h;
<area file(s)>; <the decomp C files in scope>.

Setup (in your worktree, from the worktree root):
1. git checkout -B claude/<branch> <main sha>
   (the worktree starts at the main checkout's HEAD, which can be a Gemini branch)
2. Junctions, links only:  mklink /J MMBN4-Decomp\tools <main>\MMBN4-Decomp\tools
   and the same for ext. Copy the ROMs into MMBN4-Decomp\roms (do not link them).
3. Own build folder, own scratch folder <scratchpad>\<branch>, own saves copy.
4. mmbn4.exe is a GUI-subsystem binary: pipe its output (| Out-String or > file)
   so PowerShell waits for it. Stop only processes you started.

Where things go:
- Hooks: ports/common/hle/<area>.c only (a new area = new file + one HLE_AREAS row
  in registry.c). Shared helpers in hle_util.h only if two areas need them.
- Results: docs/tests/<hle-batch>.md, plus one row in docs/README.md.
- New decomp C (if needed): new files in decomp/src/modern/, plus a
  decomp/notes/handoff-claude-to-gemini-<date>-<batch>.md. Never edit TODO.md.

Rules: declined inputs run the asm; no writes to BIOS scratch outside FUZZ_SCRATCH;
charge cycles with the HLE_CYCLES_* helpers; mark a hook required only if the
corpus reaches it.

Gate (all must pass; give the numbers in the report):
- --hle check fuzz RS and BM: 0 bad, every new function called
- one mutation per new function: caught
- corpus runs (RS walk, BM battle, RS forced): 0 bad
- --diff on all three runs: converged (exit 3)
- smoke -k hle in both languages, identical hle line: Python with MMBN_PY_TOOLS=1
  (python patch/test/smoke/smoke.py -k hle; without the variable it hands over to
  mmbn-qa), and Rust (decomp/tools/rust/target/release/mmbn-qa.exe smoke -k hle,
  built from your own worktree)
- GCC syntax check of ports/common/hle/*.c: no warnings
- if decomp C changed: make modern-test, make -B compare VERSION=rs and bm

Git: stage by explicit path, commit on your branch, do not push, no ROM data.

Cleanup at the end: delete the tools/ext junctions and any baserom.gba links
(links only, never their targets), delete the ROM copies.

Report: branch and commit id; functions hooked, declined, deferred (with why);
gate numbers; files touched outside your area file; open questions.
```

## Owner decisions (2026-12-26)

- **Agents may write new C in `decomp/src/modern/`** where a batch needs it, e.g. the GBA-address object list and sprite cache for C2-B6. They do it in new files, keep `make modern-test` and `make -B compare` passing, and leave a handoff for Gemini.
- **Up to 4 agents at once.** Refined 2026-12-27: **3 Claude agents plus Gemini** (2 hook batches, 1 side agent, Gemini on its cprep); see assignment rule 5.
