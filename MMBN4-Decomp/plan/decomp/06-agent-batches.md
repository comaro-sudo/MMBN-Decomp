# Running Stage C batches with parallel agents

How the HLE hook batches of Stage C (plans C-2 to C-4, [03-functional-c.md](03-functional-c.md)) are split across agents running at the same time. Written 2026-12-26, after the first two parallel batches (C-2 batch 5 and C-3 batch 1) ran next to the main session's batch 4.

## What collides

Running batches side by side this session showed where two agents get in each other's way:

| Shared thing | What goes wrong |
|---|---|
| `ports/common/hle_hooks.c` | Every batch adds wrappers, `DEFS` rows and `fuzz_setup` cases to the same file. Merges conflict unless each batch keeps to its own block. |
| Harness changes | One batch changed check mode (shared exit hooks, locate-before-patch) while an agent worked from an older base without them. That agent then had to avoid functions with shared exits. |
| Smoke lists | `HLE_FUNCS` and the summary text live in both `patch/test/smoke/smoke.py` and `decomp/tools/rust/mmbn-qa/src/main.rs`, and must stay identical. |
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
   - `ports/common/hle_core.c` keeps the harness: install, check, probe, fuzz loop and the shared helpers (moved to `hle_util.h`).
   - Each batch becomes `ports/common/hle/<batch>.c`, e.g. `c2b3_util.c` or `c3b1_panels.c`. It exports its own `const HleDef` table and a `fuzz_setup` function.
2. **Add a registry**, `ports/common/hle/registry.c`. It is the only shared line per batch:
   - the batch's table, fuzz function and fuzz scratch range;
   - a check at startup that no two batches overlap in addresses, exits or scratch RAM.
3. **CMake** collects `ports/common/hle/*.c` by glob, so a new batch needs no CMake edit. The decomp C files a batch needs are listed in the registry entry's comment and added by the integrator.
4. **Results files:** one per batch in `docs/tests/hle/<batch>.md`. The phase pages (`hle-c2.md`, `hle-c3.md`) become short indexes, and the integrator folds the headline numbers into them.
5. **Smoke lists move to data.** Each table row marks whether the game must reach it (`HleDef.required`). Python and Rust both read the list from `mmbn4 --hle-required` instead of hard-coding it, so a batch no longer edits two languages.

**Progress (2026-12-26).** Done in two stages on branch `claude/step0`:
- **Stage 1** (done): the `required` flag and `--hle-required`; `smoke.py` and `mmbn-qa` read it; the table is grouped by area; the fuzz seeds each function from its name, so adding or moving a row changes no other function's inputs (that is what lets stage 2 prove the split byte-identical).
- **Then** C2-B6, C3-B1, C4-B1 and C2-B5 are merged into the single file (they were written against it), and the full gate is rerun (done: 141 hooks, [hle-c2.md](../../docs/tests/hle-c2.md) merge section).
- **Stage 2:** the split itself, proved by an identical `--hle check` output (fuzz and the three corpus runs) before and after.

Until step 0 is done, the rules of the current briefs apply: one contiguous block per batch in `hle_hooks.c`, at fixed anchors, plus a separate results file.

## Assignment rules

1. **One batch, one address range, one set of C files.**
   - Two batches running at once never share a decomp C file, and never have functions that tail-call into or share a return with the other's.
   - Adjacent ranges in the same file (`code_00` setters next to the sprite cache, say) go to the same agent, or run one after the other.
2. **Size:** 15–30 functions per batch, or one subsystem if it is smaller.
3. **Leaves first.** A function that calls unhooked game code can't be checked as one call. Its parents wait until its callees are hooked, or are split into a pure function and a caller.
4. **The integrator surveys first.** Before an agent starts, it lists the functions, RS addresses, Blue Moon deltas, first words, exits, the C files, and which corpus run reaches what. The brief carries that list, so the agent doesn't spend half its time finding the scope.
5. **At most 4 agents at once** (owner, 2026-12-26). Timing A/Bs wait for a moment with no agents running.
6. **Every agent starts from the current `main`**, after the last merge, so it has the newest harness.

## The batch queue

Status 2026-12-26. "Parallel with" names batches that may run at the same time as this one.

| ID | Scope | C files (`decomp/src/modern/`) | Needs | Parallel with | Status |
|---|---|---|---|---|---|
| C2-B5 | New Game+ backup/restore `0x08000EC0..0x080016F0`, save checksum `0x08048960`/`0x0804898E`, LZ77 wrappers | NG+ (to find), `core_sram_save_rom.c`, `core_save.c`, `core_lz77.c` | — | C3-B1 | merged 2026-12-26 (4 hooks; NG+ has no C yet: Gemini, cprep2) |
| C3-B1 | Field panels (`0x080091BC`, `0x08009740`, `0x0800A3A8`) and battle leaves | `core_panel_rom.c`, battle `*_rom.c` leaves | — | C2-B5 | merged 2026-12-26 (31 hooks) |
| Step 0 | Split the hook file, registry, smoke lists as data | `ports/` only | B5 and C3-B1 merged | none (integrator) | stage 1 done, merges done (141 hooks), split next |
| C2-B6 | Object list leaves `0x0800312C..0x080033D4` and sprite cache Lookup `0x08002ACA` / ClearNextSlot `0x08002C54` (the load functions wait: they call the LZ77 wrapper of C2-B5) | new GBA-address C (owner: an agent may write it) | — (started before step 0, block rules) | C2-B5, C3-B1, C4-B1 | merged 2026-12-26 (17 hooks) |
| C2-gate | Exit gate: `--diff` over all corpus runs plus a new PET menu run, passing 100% | — (corpus inputs and saves) | C2-B6 | any | open |
| C3-B2 | Custom Screen: chip selection and queue state machine | `core_custom_pick_rom.c`, `core_custom_unite_rom.c`, `core_battle_queue_rom.c`, `core_queues_rom.c` | Step 0 | C2-B6, C4-B1 | open |
| C3-B3 | Damage, elements, status effects | `core_damage_rom.c`, `core_actor_status_rom.c` | C3-B1 merged (whatever B1 took from these files) | C4-B1 | open |
| C3-B4 | Emotion / Full Synchro, Double Soul and Duo Soul rules | `core_soul_bonus_rom.c`, `core_navi_stats_rom.c`, `core_navi_pal_rom.c` | C3-B3 | C4-B2 | open |
| C3-gate | Exit gate: corpus across Standard / Mega / Giga / P.A. chips and Soul unisons | — (new scripted battles and saves) | C3-B2..B4 | any | open |
| C4-B1 | Camera shake `0x0802608C`, appear bits `0x080019A8..`, BG scroll callbacks `0x08001ED0..0x08001F88`, blend/render clears `0x08001D80..` | `core_camera_rom.c`, `core_bgscroll_rom.c` | — (started before step 0, block rules) | C2-B5, C3-B1, C2-B6 | merged 2026-12-26 (20 hooks) |
| C4-B2 | Map, NPC and cutscene script VMs | `core_map_script_vm.c`, `core_npc_vm.c`, `core_cutscene_vm.c` (check which are ROM-traced) | C4-B1 | C3-B4 | open |
| C4-B3 | Boss and Navi AI | `core_boss_*.c`, `core_soul_navi_ai*.c`, `core_virus_ai.c` | C3-B3 (damage), C4-B2 | — | open |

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
   1. Cherry-pick the agent's commit onto `main` and resolve conflicts at the block anchors.
   2. Rebuild, then rerun the whole gate on all hooks: the fuzz on every function, the new mutations, the corpus check, `--diff` on all three runs, `make modern-test`, `make -B compare` for RS and BM, the smoke suite (Python and Rust identical), GCC, and the Wii U build if `emu_mgba.c` changed.
   3. Update the smoke lists (until step 0), the shared docs, this queue and the memory notes.
   4. Run the timing A/B when no agent is running.
   5. Commit and push, then delete the worktree.
5. **If an agent fails** or runs out of budget, its branch still holds its partial work. The integrator reads the report and either finishes the batch itself or gives a new agent the same brief plus "continue from branch X".

## Owner decisions (2026-12-26)

- **Agents may write new C in `decomp/src/modern/`** where a batch needs it, e.g. the GBA-address object list and sprite cache for C2-B6. They do it in new files, keep `make modern-test` and `make -B compare` passing, and leave a handoff for Gemini.
- **Up to 4 agents at once.**
