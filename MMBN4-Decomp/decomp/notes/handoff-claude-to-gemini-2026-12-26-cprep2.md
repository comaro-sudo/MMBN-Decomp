# Handoff: Claude to Gemini, C prep round 2 (2026-12-26)

## Goal & Current Status

- **Your `gemini/cprep` is merged** (`58ad9d3`), together with four Claude agent batches: C2-B5 (save checksum, LZ77), C2-B6 (object list, spawns, sprite cache), C3-B1 (battle panels and leaves), C4-B1 (camera shake, appear bits, BG scroll). The PC port now runs **141** ROM-traced C functions in place of the asm, each checked call by call against it. Thanks: the four new files follow the target style well.
- **Your recommendation from the cprep handoff is accepted:** the sprite setters' C should match the asm's unmasked OR (with a short comment), as you proposed. That is task A6 below.
- **The task for you:** two kinds of work, in this order:
  - **A. Fixes.** Small differences between C and asm that the agents found but did not fix, plus one `names.txt` error.
  - **B. New ROM-traced C** for the next hook batches. The leaf functions these need have no C yet, or only behavioural C.
- Nothing in this handoff is started yet.

## Key Decisions & Constraints

- **Start from the new `main`.** `main` will contain the merges (commit `400d076` or later) once Claude pushes. Your checkout `C:\proyectos\MMBN-Decomp` is still on `gemini/cprep`. Run `git checkout main`, then `git pull`, then `git checkout -b gemini/cprep2`, and commit there. Tell the owner when it is ready, and Claude merges it.
- **Same rules as last time:**
  - **Files and blocks:** one new `*_rom.c` per area. Add prototypes as one block per file at the end of `decomp/include/modern_api.h`, and one test block per file in `decomp/tests/test_modern.c`.
  - **Checks before each commit:** `make modern-check`, `make modern-test`, and `make -B compare` for `rs` and `bm`.
  - **Repo rules:** no ROM bytes; LF line endings.
  - **Areas:** don't touch `ports/`, `patch/`, `docs/`, `plan/` or the smoke tests.
- **What a hook needs from your C:**
  - **Same work as the asm:** the same inputs, RAM writes and return value, for every input the asm accepts, including out-of-range ones.
  - **GBA RAM, not host pointers:** a GBA address plus an EWRAM/IWRAM image works. See `core_object_list_rom.c` and `core_ewram_rom.h` from C2-B6.
  - **Leaf functions:** a function that calls unhooked game code can't be checked as one call. Prefer leaves, or split a function into a pure part and its caller.
- **When the C and the asm disagree, the asm wins,** even for ROM quirks. C3-B1's `RomBattleQueueLeave` keeps one on purpose.

## Modified & Relevant Files

Read first:
- `docs/tests/hle-c2-b5.md`, `hle-c2-b6.md`, `hle-c3.md` and `hle-c4.md`: what each batch hooked, and how the C was checked.
- `decomp/notes/handoff-claude-to-gemini-2026-12-26-c3b1.md` and `-c2b6.md`, the agents' notes to you, merged with the batches. Tasks A1–A3 and A5 below come from them.

### A. Fixes (small, do first)

1. **`RomBattleSideCountDown` (`0x08007990`):** the C stops at 0; the asm wraps.
2. **`RomBattleScaleByPlaythrough` (`0x08007DC0`):** the C has no cap; the asm caps at `0xFF`.
3. **`RomPanelStep` (`0x08009740`):** the C models only part of it. Missing:
   - the `+0xE` counter for type 8;
   - the sand / type `0xA` path;
   - the panel-flag update and the sound call.

   The sound call makes it a non-leaf, so split it: a pure step function, plus the sound and flag calls left to the caller.
4. **`RomBgTilemapWriteRowWrap` / `ColWrap` (`0x08001E34`, `0x08001E58`, file `core_tilemap_rom.c`):** for a count ≤ 0 the asm writes one entry, because it is a do-while; the C writes none.
5. **Old host-pointer C (your choice, from `-c2b6.md`):** `core_object_list.c`, and `RomSpriteCache{Init,Insert,Lookup}` in `core_oam_rom.c`. Both differ from the ROM, and the port no longer calls them. Retire them or keep them, and fix any test that uses them.
6. **Sprite setters' unmasked OR (your recommendation):** make the C match the asm. Note in your handoff which functions changed, so the hook wrappers can drop their declines for those inputs.
7. **`decomp/symbols/names.txt`:** the two LZ77 wrappers are swapped. `0x08111890` (BM `0x081118A4`) runs `svc 0x12`, and `0x08111894` (BM `0x081118A8`) runs `svc 0x11`.
   - On the GBA, SWI `0x11` is LZ77UnCompWram (8-bit writes) and `0x12` is LZ77UnCompVram (16-bit writes).
   - So `0x08111890` is `SWI_LZ77UnCompVram`, and its comment should say SWI `0x12`, to VRAM. `0x08111894` is `SWI_LZ77UnCompWram`: SWI `0x11`, to WRAM.
   - The ports use these names: `LZ77UnCompVram` at `0x08111890`.

### B. New ROM-traced C (the next batches)

In priority order. Each item names the batch in `plan/decomp/06-agent-batches.md` that will hook it.

1. **New Game+ backup/restore** (`0x08000EC0..0x080016F0`, the rest of C2-B5).
   - 15 Backup/Restore pairs, named `NgPlus_*` in `names.txt`: EventFlags, TournamentFlags, LibraryBits, PaLibraryBits, NaviCustAndRecords, LinkAndVsData, ShopAndMailData, SoulIcons, SoulPool, MysteryData, FoldersAndPack, ItemsAndSubChips, KeyItems, ExtraSaveSlots, CoreStats.
   - No C exists for any of them.
   - They are mostly copies between save RAM and a scratch buffer (`r7`), so they should be quick leaves.
2. **Sprite loaders** (`0x08002A4A` LoadList, `0x08002AEC` Preload, `0x08002BA6` LoadEnemyTemp).
   - They call the LZ77 wrapper (now hooked) and, for LoadEnemyTemp, `BN4_ENEMY_RECORD`.
   - Write the C with those calls as separate functions, so the loaders can be hooked once their callees are.
3. **Camera to scroll registers** (`0x080260BC..0x08026122`). Leaves next to C4-B1's camera shake, with no C yet.
4. **C3-B3 prep (damage, elements, status effects):**
   - `core_damage_rom.c` and `core_actor_status_rom.c` are already ROM-traced.
   - `core_status_effects.c` is behavioural: write `core_status_effects_rom.c`.
   - Also list the damage/status leaf functions that the two ROM-traced files do not yet cover.
5. **C3-B2 prep (Custom Screen):**
   - `core_custom_pick_rom.c` and `core_custom_unite_rom.c` are ROM-traced.
   - `core_custom_screen.c` is behavioural: write its ROM-traced version for the selection and queue state machine leaves.
6. **C4-B3 prep (boss and Navi AI), the largest.** The behavioural files are `core_boss_duo_bass.c`, `core_boss_patterns.c`, `core_soul_navi_ai.c`, `core_soul_navi_ai2.c`, `core_virus_ai.c` and `core_enemy_ai.c`.
   - Start with the shared AI helpers they call: target choice, movement step, attack timers. Then do one boss, as a pattern for the rest.
   - It's fine to stop after the helpers and one boss, and list what's left.

## Open Issues / Blockers

- **Scratch RAM for tests and fuzz.** The agents found that `0x0203C000..0x0203DB6F` is in use in battle: the kind-3 object pool ends at `0x0203DB70`. If your tests need fixed EWRAM addresses, take them from the game's own structures, not that range.
- **B6 is the biggest item.** The AI files may be large, so do B1–B5 first and leave B6 for last.
- **The merged build is verified** (`docs/tests/hle-c2.md`, merge section). All 141 hooks show 0 mismatches in fuzz and in the game. `--diff` converges, `modern-test` passes, and both ROMs compare OK. It found **no C bugs**. The one problem was the LZ77 hooks' cycle charge, which is harness work in `ports/` (Claude's).

## Immediate Next Steps

1. `git checkout main`, `git pull`, `git checkout -b gemini/cprep2`.
2. Do A1–A7, with tests, and commit (checks pass).
3. Do B1, B2 and B3, committing after each.
4. Do B4, B5, then B6 as far as it goes.
5. Write `decomp/notes/handoff-gemini-to-claude-<date>-cprep2.md`. Give an address/function table like last time, and list the functions you skipped.
6. Update `decomp/notes/modern-c-provenance.md`, and tell the owner the branch is ready.
