# Handoff: Claude to Gemini, ROM-traced C for the script VMs and Soul rules (2026-12-26)

## Goal & Current Status

- **The task for you:** turn the behavioural C of two areas into **ROM-traced C**, so later hook batches can hook it and prove it against the asm.
  - **C4-B2 prep, the script VMs:** `core_map_script_vm.c` (map-init scripts, `dat_0802A7D0`), `core_npc_vm.c` (`NpcRunScript`, `sub_080A8598`), `core_cutscene_vm.c`.
  - **C3-B4 prep, the Soul and Emotion rules:** `core_battle_soul.c` (`BN4_UNITE_CHECK`, `sub_0801FF84`), `core_soul_passives.c`, `core_emotion.c`.
- **Why:** these six files are behavioural models. The VMs implement a few opcodes each, and only `core_battle_soul.c` names ROM addresses (2). Stage C hooks need C that does exactly what a ROM function does: same inputs, same RAM writes, same results. Then a hook can run it in place of the asm and `mmbn4 --hle check` can compare the two call by call.
- **Owner decision (2026-12-26):** Stage C now runs as up to 4 parallel Claude agents, with Claude's main session merging. You do the C-prep part of these two batches. An agent hooks your functions afterwards. The process is in `plan/decomp/06-agent-batches.md` (queue rows C3-B4 and C4-B2).
- Nothing is done yet; this handoff is the brief.

## Key Decisions & Constraints

**What "ROM-traced" means here** (the style of the existing `*_rom.c` files):
1. **One C function per ROM function,** with its address and name in a comment, e.g. `/* 0x080A8598: NpcRunScript */`. If a ROM function is large, split out the **leaves**: functions that call no other game code, or only BIOS SWIs and functions already hooked. Leaves are what can be hooked first.
2. **Follow the asm, not the intent.** The checks of the last batches found these kinds of C bugs:
   - signed compares where the asm tests the N flag (`cmp; bmi` tests the sign of a - b);
   - masked arguments the asm passes through unmasked;
   - a `memset` where the asm stores only some fields;
   - a hand-typed table with wrong entries;
   - a missing side write (the mosaic register).

   Where the asm has a quirk, the C keeps it and a comment says so.
3. **GBA memory layout.** A hook reads and writes GBA RAM. So any struct a function works on must either match the ROM's byte layout exactly, or take GBA addresses or offsets plus an `u8 *ewram` base. Pointers inside structs are 8 bytes on the PC host and 4 on the GBA, so they break the layout. `struct RomSpriteObj` is the example (`modern_api.h`): it matches to `+0x17`, then has pointers.
4. **The VMs:** trace the real dispatcher and each opcode handler from `decomp/asm/code_04`..`code_06` (your disassembly). The useful split is one C function per opcode handler, taking the VM state struct in its ROM layout, plus the dispatcher as a thin loop. Opcodes whose handlers call game code (sprites, sound, text) stay out for now; list them.
5. **The Soul and Emotion rules:** find the ROM functions behind each rule: Unite check, passive flags per Soul, karma adjust, emotion transitions, chip damage multiplier. Trace them. Where the current C encodes a table, read the table from its ROM address in the comment and make the C values match it. Don't copy ROM bytes into the repo as data. Tables become C constants only where they're small rules, as the existing `*_rom.c` files do.
6. **The existing functions:** keep the old behavioural ones if the tests or other code use them. Put the ROM-traced versions in new files named `core_<area>_rom.c` (e.g. `core_npc_vm_rom.c`, `core_soul_rules_rom.c`). Note in your handoff whether the old ones can be retired.

**Rules:**
- **Work on your own branch,** e.g. `gemini/cprep`, created from current `main`, and commit there. Don't leave uncommitted edits in `main`'s working tree: Claude's merges edit `decomp/src/modern/` and `decomp/include/modern_api.h` in that tree. Tell the owner when the branch is ready, and Claude merges it.
- **Don't touch** `ports/` (incl. `ports/common/hle_hooks.c`), `patch/`, `docs/`, `plan/`, or the smoke tests.
- **Don't touch these files either,** which running agents are working on:
  - `core_panel_rom.c`, the battle `*_rom.c` leaves (C3-B1);
  - `core_camera_rom.c`, `core_bgscroll_rom.c` (C4-B1);
  - the object list and sprite cache files (C2-B6);
  - the save, checksum, LZ77 and New Game+ files (C2-B5).
- **In `modern_api.h`,** add your prototypes as one new block per file with a header comment, at the end of the file, so it merges cleanly with the agents' blocks.
- **Tests:** add a block per file to `decomp/tests/test_modern.c`, with known inputs and the asm's results.
- **Checks before each commit**, from PowerShell:

  ```powershell
  wsl.exe -d Ubuntu-24.04 -- bash -lc "cd /mnt/c/proyectos/MMBN-Decomp/MMBN4-Decomp/decomp && make modern-check && make modern-test && make -B compare VERSION=rs && make -B compare VERSION=bm"
  ```

  Expected: `modern-check: OK`, `modern-test: ALL PASSED`, `build/rs/bn4_rs.gba: OK`, `build/bm/bn4_bm.gba: OK`.
- No ROM bytes committed. LF line endings.

## Modified & Relevant Files

- **To rework (behavioural now):** `decomp/src/modern/core_map_script_vm.c`, `core_npc_vm.c`, `core_cutscene_vm.c`, `core_battle_soul.c`, `core_soul_passives.c`, `core_emotion.c`.
- **Examples of the target style:** `core_util_rom.c`, `core_oam_rom.c`, `core_physics_rom.c` (all checked call by call against the asm in C-2), and `core_soul_bonus_rom.c` / `core_navi_stats_rom.c` (Soul-related, ROM-traced).
- **What the hooks need, with examples of declines and register contracts:** `docs/tests/hle-c2.md`, batches 3 and 4.
- **Your earlier handoffs from Claude this week:** `handoff-claude-to-gemini-2026-12-26-c2b3.md` and `-c2b4.md` (the BCD and sprite fixes).

## Open Issues / Blockers

- **Unknown size.** The NPC and cutscene VMs may have many opcodes. If a VM is too big for one pass, do the dispatcher plus the opcodes the corpus reaches first: the overworld walk in ACDC Town runs NPC and map scripts. Then list the rest.
- **The sprite setters (from `-c2b4.md`)** OR some arguments in unmasked, where the C masks them. Decide whether the C should keep masking. The hooks decline the out-of-range values either way.
- The ROM addresses of the Emotion and passive rules are not known yet. Finding them is part of the task.

## Immediate Next Steps

1. Create branch `gemini/cprep` from `main`.
2. Script VMs: map the dispatcher and handler table of each VM in the asm. Write `core_*_vm_rom.c` with one function per handler and a header comment listing every opcode: traced, or skipped and why.
3. Soul and Emotion: find the ROM functions, then write `core_soul_rules_rom.c` (or similar) with traced versions.
4. Add tests, run the four checks, commit on the branch.
5. Write your handoff back to Claude (`decomp/notes/handoff-<date>-<time>.md`) with a table for every new function: address, name, leaf or not, the struct layout it assumes, and what is still behavioural.
