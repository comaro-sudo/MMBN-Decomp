# Handoff: Claude to Gemini, C prep round 5 (2026-12-26)

## Goal & Current Status

- **Hook batches so far:** 230 functions run as your C in the PC port once N1 (New Game+, 32 hooks) is pushed. N2 (status effects, 27) is waiting to be merged. N5, N6 and N10 are running as Claude agents.
- **The task for you:** new ROM-traced C for the functions the game calls most that still have none, plus a few callees that block functions in the batches. The list comes from the survey's section "In these ranges, not batched" (`plan/decomp/07-batch-survey.md`), which also gives the call counts (RS walk / BM battle / RS forced). Nothing has been started yet.
- **Order with cprep4:** finish cprep4 first. cprep5 doesn't touch the files cprep4 changes, except Part C item C1, which comes last.

## Key Decisions & Constraints

- **Branch:** if cprep4 is merged, branch `gemini/cprep5` from `main`. If it isn't merged yet, branch from the tip of `gemini/cprep4`, so the two stack cleanly. Tell the owner when it's ready.
- **Same rules as before:** one new `*_rom.c` per area, or add to the area's existing `_rom.c`; prototypes in that file's block in `decomp/include/modern_api.h`; one test block per file in `decomp/tests/test_modern.c`; `make modern-check`, `make modern-test` and `make -B compare` for `rs` and `bm` before each commit; no ROM bytes; LF line endings; don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **What a hook needs from your C** (lessons from N1-N4):
  - The same work as the asm for every input it accepts, quirks included. Do-while loops run once for a count of 0; `ldrh`/`ldr` rotate at an unaligned address; `strh`/`str` align; a store happens wherever the pointer goes. Don't add guards the asm lacks, and don't narrow a 32-bit register to `u8`/`u16`.
  - GBA addresses plus the EWRAM/IWRAM image where the asm can reach past a struct (`core_object_list_rom.c` is the pattern).
  - **Leaves first.** A function that calls unhooked game code can't be checked as one call. If one of these is not a leaf, say which callees it needs, write C for small leaf callees, and skip the rest.
- **Each function's header comment** gives its RS address, the BM address if it differs, and what it does, as in your other `_rom.c` files.

## Part A: the most-called functions without C (priority order)

Short addresses are `0x080xxxxx`. Counts are calls per corpus run (RS walk / BM battle / RS forced).

| # | Area (existing C file) | Functions | Calls |
|---|---|---|---|
| A1 | Custom Screen (`core_custom_screen_rom.c`) | `1ED74`, `1EE38`, `1EE6C`, `1EECC`, `1EF00`, `20350` | about 3,000-3,700 each in the battle runs |
| A2 | Custom Screen | `1FDEC` (148/3), `1FC00` (126/1), `1FC40` (106/1), `1EDA4` (100/0), `1F73C` (41/41), `1FDFE` (20/0), `1F580`, `1F58C`, `1F59C`, `202D6` (15/15 each) | 15-148 |
| A3 | Status effects (`core_status_effects_rom.c`) | `12D62`, `131E4`, `133CE`, `13410` (254/467 each), `12EF6` (10/12), `12ED0` (2/2) | 2-467 |
| A4 | Enemy AI (`core_enemy_ai_rom.c`) | `0C08E` (84/116) | 84-116 |

`12ED0` also unblocks six Soul passive functions that have C but call it (`0D8C2`, `0D906`, `0DA26`, `0DA7E`, `0DAB4`, `0DAD8`).

## Part B: callees and fragments that block batched functions

| # | For batch | What | Why |
|---|---|---|---|
| B1 | N8 (Soul rules) | `0x0800DA9A`: give it its own function. Today it is only a `case` of `RomBattleApplySoulPassives`. | Its row has no C to call. |
| B2 | N8 | `0x0800F5A6`, called by `BN4_CHIP_HELD_TEST` (`0x0800D608`): check whether it has C; write it if it is a leaf. | Without it, `0x0800D608` can't be checked as one call. |
| B3 | N11 (actor status) | `0x08022D68`, called by `BattleMegaManSubHP` (`0x0800AB9E`, `RomBattleSubHpClamped`'s second entry) | Same reason. |
| B4 | N11 | `0x08000560`, called by `BN4_INVISIBLE_STEP` (`0x0800C0DA`): looks like a sound-effect call. Say what it is. If it is only a sound call, skip it: the hook will decline that path. | Same reason. |

## Part C: optional, larger

| # | What | Calls | Note |
|---|---|---|---|
| C1 | Map script runners `2AF2A`, `2AF4E` (and `2AEF6`): the 36 opcodes still missing (28 of 64 have C) | 2,491/747/18 | `core_map_script_vm_rom.c`, which cprep4 also changes: do this last, on top of cprep4. |
| C2 | NPC runners `A857C`, `A8598`, `A8D7C` and the opcodes without C | 575/747/54 | Wait until the N6 agent (NPC opcodes `0x00..0x20`) reports, so its findings can go in first. |

## Modified & Relevant Files

- Read first: `plan/decomp/07-batch-survey.md` ("In these ranges, not batched" and the per-file tables), `docs/tests/hle-c4-b2a.md` (the kinds of C/asm differences N4 found), and your cprep4 handoff.
- Uncommitted: none.

## Open Issues / Blockers

- The call counts come from the plain asm (the survey's corpus runs, 2026-12-26). They show what the game runs most in those three runs, not in all of the game.

## Immediate Next Steps

1. Finish and report cprep4.
2. Branch `gemini/cprep5` (see Key Decisions).
3. A1, then A2-A4, then B1-B4. C1 and C2 only if there's time, and C2 only after N6 reports.
4. Run the four checks, commit, write your handoff (list every function you skipped as non-leaf, with its callees), and tell the owner.
