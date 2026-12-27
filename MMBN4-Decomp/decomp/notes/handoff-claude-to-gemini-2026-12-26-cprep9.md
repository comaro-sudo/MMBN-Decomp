# Handoff: Claude to Gemini, C prep round 9 (2026-12-26)

## Goal & Current Status

- **Your cprep7 (`365533f`) and cprep8 (`8a78ca4`) are queued for merge.** Claude dry-merged them, together with cprep6 and batches N5, N6 and N10, onto `main`: there were no conflicts, and every hook file compiles. They are merged under one gate after the integrator finishes cprep4/5/6 + N2. You don't need to change anything in them.
- **The task for you:** the leftovers that cprep7 and cprep8 listed, so the cutscene VM, `BN4_CHIP_ATTACK`, the chip power lookup and the Mettaur AI can be hooked whole. It's in four parts:
  - **Part A:** the cutscene functions cprep8 didn't reach.
  - **Part B:** the camera sub-VM `0x0802BE0C` and its leaf callees.
  - **Part C:** the callees of `BN4_CHIP_ATTACK`, `BN4_CHIP_POWER` and the max-HP recalc.
  - **Part D:** the Mettaur callee, and the duplicate C versions.

  Nothing has been started yet.

## Key Decisions & Constraints

- **Branch:** create `gemini/cprep9` from `gemini/cprep8` (`8a78ca4`), or from `main` if Claude has merged cprep8 by then. Tell the owner when it's ready.
- **Same rules as cprep4 to cprep8:**
  - Put each function in its area's existing `_rom.c`, its prototype in that file's block in `modern_api.h`, and its tests in one block per file in `test_modern.c`.
  - Port the asm's behavior for every input, quirks included, with no extra guards. Use full 32-bit registers and GBA addresses, plus the RAM image wherever the asm can reach past a struct.
  - Run `make modern-check`, `make modern-test` and `make -B compare` for `rs` and `bm`.
  - Commit no ROM bytes, and use LF line endings.
  - Don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **Dispatchers and unhooked calls:** use the cprep6 Part B pattern. Optional callbacks handle calls to unhooked code, and with a callback NULL the function stops and reports the case. Mark each one `[CALLS UNHOOKED: ...]` in its header comment.
- **These stay unhooked on purpose:**
  - `PlaySoundEffect` `0x08000560`
  - `BN4_PLAY_MUSIC` `0x08000568`
  - `SoundQueue_MPlayFadeOut` `0x080005DA`
  - the VFX spawn `0x080E9988`
  - the sprite spawn `0x080CD276`
  - `OpenCustomDialogue` `0x0804E3B4`

  Don't write C for them.
- **Signatures:** prefer adding new functions to changing existing ones. If you change one, list it in your handoff, as you did in cprep7.

## Part A: cutscene functions not reached in cprep8 (BM = RS + 4)

Work in this order, and stop when the round gets long. List the rest in your handoff.

| # | Functions | Note |
|---|---|---|
| A1 | Wait/poll opcodes `0x0802C478`, `2C49E`, `2C4B8`, `2C4CC`, `2C528`, `2C53A`, `2C582` | Probably leaves or near-leaves. N10 hooks their siblings. |
| A2 | `0x0802C6DE..0x0802C73C` | |
| A3 | `0x0802C778..0x0802CCFC` | Dialogue and NPC opcodes. Use callbacks for dialogue. |
| A4 | `0x0802CDB8..0x0802CE4A`, `0x0802CEE0..0x0802CF34`, `0x0802CF9A` | |

## Part B: camera sub-VM `0x0802BE0C` (17 opcodes, table `dat_0802BE2C`)

- **B1, the leaf callees:** cprep7 listed the sub-VM's callees. Write C for the ones that are leaves, or become leaves with C you already have. Report the others with their callees. Candidates:
  - `sub_08053918` (dialogue busy)
  - `ScreenFadeIsBusy` `0x08005B7C` and `ScreenFadeStart` `0x08005AFC`
  - `TileAnim_Start` `0x08002048` and `TileAnim_Stop` `0x08002098`
  - `CameraShakeSet` `0x0802608C`
  - `sub_08025FCA` (camera follow)
- **B2:** port `0x0802BE0C` itself as a dispatcher over its 17 opcodes, plus the camera setup `0x0802BDE8` and `2BDFA`, and the camera opcodes `0x0802BE70..0x0802C0D6`.
  - Each opcode that calls `OpenCustomDialogue`, music or sound goes through a callback.
  - `SetEventFlag` and `ClearEventFlag` have C (`RomGbaEventFlagSet`/`Clear`), so call them directly.
- **B3:** make the callback type match what `RomCutsceneStepFrame` (`0x0802CFF2`) expects since cprep7: `u32 (*)(void *)`, with the low byte stored at VM +0x13. The stepper can then call the ported sub-VM. Say whether the stepper is fully ported after this.

## Part C: callees of `BN4_CHIP_ATTACK`, `BN4_CHIP_POWER` and max HP

| # | Function | Why |
|---|---|---|
| C1 | `sub_0800EC68`, `sub_0800C47A`, `sub_0800C4C4`, `sub_0800C5EA`, `sub_0800ECFE` | `RomGbaChipAttackResolve` (`0x0800D4B4`) calls them through callbacks today. Write C for each one that is a leaf, and list the callees of the rest. |
| C2 | `0x08019348` `BN4_CHIP_POWER`, power >= 1000 | It dispatches through a chip-power function table, `[table + (power - 1000) * 4]`. List the table's entries (address, count, which ones are leaves), and write C for the leaf entries. Then port the whole function as a dispatcher. |
| C3 | `0x0802D4D4` (max HP recalc, callee of karma `0x0800F6C4`) | It calls `sub_08047694(0x0A)` (NaviCust bug check). Port `0x08047694` if it is a leaf or a small table lookup, then `0x0802D4D4`. |

## Part D: Mettaur callee and duplicate C

- **D1:** `sub_080B38B0`, the callee of `RomEnemyMettaurChaseStep` (`0x080B3758`) and `WanderStep` (`0x080B37A0`). Port it if it is a leaf. Otherwise list its callees.
- **D2, duplicates (survey "Fix or decide" item 6):**
  - The barrier and status bits have C in both `core_status_effects_rom.c` and `core_battle_col_rom.c`.
  - `BFD6`, `BFEA`, `BFF4` and `C052` have C in both `core_enemy_ai_rom.c` and `core_navi_pal_rom.c`.
  - For each pair, say which version matches the asm on every input, and list the differences.
  - **Don't delete or rename either version:** hook wrappers call both today. Add a one-line comment on the other version pointing to the canonical one. Claude moves the wrappers over, and you can retire the other version in a later round.

## Not this round

- The NPC VM: cprep7 Part B covered N9's needs.
- The Custom Screen range: Claude's batch N13 hooks the callers that your cprep6 unblocked.

## Modified & Relevant Files

- **Read first:**
  - your `handoff-gemini-to-claude-2026-12-26-cprep7.md` (the `0x0802BE0C` audit) and `-cprep8.md` ("Not Reached Yet", the C1 and C2 audits)
  - `core_cutscene_vm_rom.c`, `core_soul_rules_rom.c`, `core_karma_rom.c`, `core_enemy_ai_rom.c`, `core_navi_pal_rom.c`, `core_status_effects_rom.c`, `core_battle_col_rom.c`
- **Uncommitted:** this file, which is untracked in the main checkout. Claude commits its own copy with the next merge, along with the cprep7 and cprep8 copies.

## Open Issues / Blockers

- None for you.

## Immediate Next Steps

1. Branch `gemini/cprep9` (see Key Decisions).
2. Do Part B first, which unblocks the cutscene stepper (the most-called cutscene function). Then Part C, then Part A, then Part D.
3. Run the four checks, commit, write your handoff, and tell the owner. In the handoff, list every function done, every non-leaf skipped with its callees, every signature change, the D2 verdicts, and the cutscene functions not reached.
