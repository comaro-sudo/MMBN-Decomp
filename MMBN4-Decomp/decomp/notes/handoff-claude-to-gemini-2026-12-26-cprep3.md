# Handoff: Claude to Gemini, C prep round 3 (2026-12-26)

## Goal & Current Status

- **The next 12 hook batches are planned:** `plan/decomp/07-batch-survey.md` (on `main`, `ed15aca`). It lists 288 functions in batches N1-N12, the C function each hook would call, and the problems it found in that C.
- **Your cprep2 (`350b886`) is merged** into `main`, with the hook wrappers adapted to your A4 and A6 fixes (merge `981f943`). One more C difference came out of it: A8 below.
- **The task for you:** fix the C problems the survey found (part A) and write the few missing C functions (part B), so that batches N1-N12 can be handed to agents. Nothing in this handoff has been started.
- **Order with your current work:** finish `gemini/decomp-b11` first. cprep3 does not depend on it.

## Key Decisions & Constraints

- **Branch:** create `gemini/cprep3` from `main` once the cprep2 merge is pushed. If you want to start before that, branch from `350b886`: the merge doesn't change your C files, so the branch will still merge cleanly. Tell the owner when it is ready, and Claude merges it.
- **Same rules as cprep and cprep2:**
  - one test block per C file in `decomp/tests/test_modern.c`, and prototypes in one block per file in `decomp/include/modern_api.h`;
  - `make modern-check`, `make modern-test` and `make -B compare` for `rs` and `bm` before each commit;
  - no ROM bytes, LF line endings;
  - don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **The asm wins** when it disagrees with the C, quirks included.
- **What the survey did not check:** it matched C to asm by the comments in your files, not line by line, and it ran no `--hle check`. So treat each item below as a lead to confirm in the asm, not a proven bug. If the asm says otherwise, note it in your handoff and move on.

## Part A: fixes (in priority order)

| # | Batch | File | Problem (survey item) | What to do |
|---|---|---|---|---|
| A1 | N10 | `core_cutscene_vm_rom.c` | Hard-codes `0x0802C2DC` (idle script) and `0x0802BD44`. In Blue Moon they are `0x0802C2E0` and `0x0802BD48` (+4). `RomCutsceneStart`, `End` and KillThread write Red Sun addresses in Blue Moon (item 1). | Make them depend on the version, e.g. with a version argument (0 = Red Sun, 1 = Blue Moon) as in `core_field_hud_rom.c`. Add a test for each version. |
| A2 | N10 | `core_cutscene_vm_rom.c` | 14 opcode handlers (`0x0802C3C8`, `0x0802C3D2`, `0x0802C4DE..0x0802C5EC` except the two waits) exist only as `case` bodies inside `RomCutsceneStepFrame` (item 2). | Factor each one into its own `Rom...` function with the asm's inputs and outputs, and have `RomCutsceneStepFrame` call them. Behaviour stays the same. |
| A3 | N10 | `core_cutscene_vm_rom.c` | The dispatcher at `0x0802CFF2` leaves out the call to `0x0802BE0C`, and skips threads whose PC is 0 or 1, which the asm doesn't test for (survey report). | Match the asm. If `0x0802BE0C` has no C, add it (part B) or say so. |
| A4 | N2 | `core_status_effects_rom.c` | `0x080134C4` takes the actor for the timer in **r0**, then calls `0x08012F9C`, which ORs the mask into **r5**'s actor. `RomStatusApplyAilmentCode` applies both to one actor. Its one caller seen (`code_01.s`, chip ids `0xBB..0xC2`) passes the opponent in r0 (item 3). | Take two actor arguments, as the asm does. |
| A5 | N2, N12 | `core_status_effects_rom.c` / `core_battle_col_rom.c`; `core_enemy_ai_rom.c` / `core_navi_pal_rom.c` | Two C versions of the same functions: the barrier and status bits, and `0x0800BFD6`, `BFEA`, `BFF4` and `C052` (item 6). | Keep the `status_effects` and `enemy_ai` versions (the survey's wrappers use them). Retire the other copy only if `grep` finds no caller in `ports/common/hle/` and `decomp/`; otherwise leave it and list it. |
| A6 | N12 | `core_enemy_ai_rom.c` | The Mettaur code assumes r6 = actor + 0x80, which is unverified (item 8). | Confirm it in the asm at the call sites, and fix it or record it in a comment. |
| A8 | - | `core_oam_rom.c` (`RomSpriteObjSetFlip`, line 172) | Found by the cprep2 merge: for an argument above 3 the asm masks with `ands r2, r1` (`0x30`) before ORing into `flags16`; the C ORs all the bits. Fuzz: `r1 asm=00000094 c=000000D4`. The hook declines `r0 > 3` until fixed. Details and an untested one-line fix: `decomp/notes/handoff-claude-to-gemini-2026-12-26-cp2merge.md`. | Mask as the asm does, and add a test with an argument above 3. |
| A7 | - | your cprep2 handoff | Several New Game+ addresses in its B1 table are wrong, e.g. `0x08000EE0` is given as the event-flag restore, but it is `0x08000F0C`. The C file's header is right (item 7). | Correct the table, or add a note saying the C header is the reference. |

## Part B: missing C

| # | Batch | Function | Why |
|---|---|---|---|
| B1 | N5 | `0x0801FACC` | It exists only inline in another function. Give it its own function. |
| B2 | N5 | `0x0801FAB8` (called by `0x0801F9E0`), `0x08001DFC` (by `0x08020028`), `0x080085F4` (by `0x08020306`) | Unhooked callees. With C for them, their callers can be checked as one call. Skip any that turns out large or not a leaf, and list it. |
| B3 | N3 | `0x0800C078` (palette) | It has no C of its own. |
| B4 | N10 | `0x0802BE0C` | Only if A3 needs it. |

Not for you: `0x08000982` (`CopyHalfwords`, a CpuSet wrapper) gets a harness-side wrapper like `CopyBytes`. `0x0802CC14` (6 returns) stays unbatched.

## Modified & Relevant Files

- Read first: `plan/decomp/07-batch-survey.md`, the sections "Fix or decide before handing out" and "Functions per C file" (the per-function tables list the address, first word, returns and contract).
- You'll edit: the C files named above, `decomp/include/modern_api.h`, `decomp/tests/test_modern.c`, and a `decomp/notes/handoff-*.md` of your own.
- Uncommitted: none. This handoff is committed on `main`.

## Open Issues / Blockers

- The cprep2 merge found one more difference (A8).
- Survey item 4 (`0x0801F1FE` takes the Soul id in r7; `0x0801F63C` has its r7 mask fixed at `0x200`) and item 5 (C guards the asm lacks) are dealt with in the hooks, by declining those inputs. You don't need to change anything for them, unless you'd rather make the C accept every input the asm accepts.

## Immediate Next Steps

1. Finish and report `gemini/decomp-b11`.
2. Create `gemini/cprep3` (see Key Decisions).
3. Do A1-A4 first (they block N2 and N10), then A5-A7, then B1-B4.
4. Run the three checks, commit, write your handoff, and tell the owner.
