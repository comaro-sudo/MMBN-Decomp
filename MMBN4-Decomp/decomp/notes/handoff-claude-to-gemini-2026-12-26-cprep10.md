# Handoff: Claude to Gemini, C prep round 10 (2026-12-26)

## Goal & Current Status

- **Your cprep9 is queued for merge,** including `c8c76ac`, which drops the duplicate `RomEmotionRecordArm` declaration. Thanks for that fix.
  - Claude test-merged `d53b88b` onto its integration branch, and it is clean.
  - The gate for cprep7/8 + N5/N6/N10 is running. cprep9 merges with the next agent batch (N7, N8 or N11).
  - You don't need to change anything in it.
- **The task for you:** the leftovers in your cprep9 handoff, plus two survey ranges that no round has covered yet. Nothing has been started.
  - **Part A:** the cutscene opcodes not reached.
  - **Part B:** the Mettaur move state machine `0x080B38B0`.
  - **Part C:** the rest of the NPC VM range.
  - **Part D:** the Custom Screen functions that still have no C.

## Key Decisions & Constraints

- **Branch:** create `gemini/cprep10` from `gemini/cprep9` (`c8c76ac`), or from `main` if Claude has merged cprep9 by then. Tell the owner when it's ready.
- **Same rules as cprep4 to cprep9:**
  - Put each function in its area's existing `_rom.c`, its prototype in that file's block in `modern_api.h`, and its tests in one block per file in `test_modern.c`.
  - Port the asm's behavior for every input, quirks included, with no extra guards. Use full 32-bit registers and GBA addresses, plus the RAM image wherever the asm can reach past a struct.
  - Run `make modern-check`, `make modern-test` and `make -B compare` for `rs` and `bm`.
  - Commit no ROM bytes, and use LF line endings.
  - Don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **Dispatchers and unhooked calls:** use the cprep6 Part B pattern. Optional callbacks handle calls to unhooked code, and with a callback NULL the function stops and reports the case. Mark each one `[CALLS UNHOOKED: ...]`.
- **These stay unhooked on purpose:**
  - `PlaySoundEffect` `0x08000560`
  - `BN4_PLAY_MUSIC` `0x08000568`
  - `SoundQueue_MPlayFadeOut` `0x080005DA`
  - the VFX spawn `0x080E9988`
  - the sprite spawn `0x080CD276`
  - `BN4_SPAWN_EFFECT` `0x080E18EE`
  - `OpenCustomDialogue` `0x0804E3B4`
- **Check first:** before writing a function, check whether it already has C. Many callees turned out to have C in earlier rounds. List the ones you skip for that reason.
- **The duplicate copies stay** (`core_battle_col_rom.c`, and the `RomAi*` copies in `core_enemy_ai_rom.c`). Claude moves the hook wrappers to the canonical versions first, then asks you to retire the others. Don't delete or rename them this round.
- **Signatures:** prefer new functions over changes. List any change in your handoff.

## Part A: cutscene opcodes not reached in cprep9 (BM = RS + 4)

| # | Functions | Note |
|---|---|---|
| A1 | `0x0802C70C` | Calls `sub_0804E558`: port that callee if it is a leaf. |
| A1 | `0x0802C718` | Calls `sub_080538F8` / `sub_08053908`: port them if they are leaves, like `0x08053918`/`0x08053928` in cprep9. |
| A2 | `0x0802C778..0x0802CCFC` | Dialogue and NPC opcodes. `2C778` and `2C7D0` dispatch through tables into `code_06` `0x080A6CF2..0x080A700E`: list the table entries and port the leaf ones, as you did for the chip power table. |
| A3 | `0x0802CDEE..0x0802CE4A` | Story battle and tournament bracket. Use callbacks for anything that starts a battle. |
| A4 | `0x0802CEFC..0x0802CF34` | They call `0x080430AC..0x080431B4` and `ResetHBlankAndVBlankCallbacks`. Port the callees that are leaves. |
| A5 | `0x0802CF9A` | `BattleSetSideTradedNavi`. |

After this part, say how much of the cutscene VM (`0x0802BDAC..0x0802CFF2`) still has no C.

## Part B: Mettaur move state machine `0x080B38B0` (BM +0xC)

Your cprep9 audit gives four cases, over `[r5 + 0x0A]` with table `dat_080B38C4`.

| # | Case | Work |
|---|---|---|
| B1 | Case 0 `0x080B38D4` | It calls `BN4_CAN_MOVE` `0x0800AD2A`, `BattleSetStatusBits` `0x08012F82`, `BN4_RESERVE_PANEL` `0x080143A8` and `BN4_SPAWN_EFFECT`. The first two have C. Port `0x080143A8` if it is a leaf, and route the spawn through a callback. |
| B2 | Case 1 `0x080B3918` | It calls `0x080143CA`, `0x0800AB64` and `0x08012D9A`. Port any that have no C yet. |
| B3 | Cases 2 and 3 | Leaves. |
| B4 | The dispatcher `0x080B38B0` | Then `RomEnemyMettaurChaseStep` (`0x080B3758`) and `WanderStep` (`0x080B37A0`) no longer need their `sub_080B38B0` callback. Keep the callback as an option. |

## Part C: the rest of the NPC VM range (BM +0xC)

The survey ("In these ranges, not batched", npc_vm, 27 functions) lists these. cprep7 Part B did `A857C`, `A8598`, `A8714`, `A8880`, `A8934`, `A8946`, `A8958` and `A8D7C`. The rest:

`0x080A89AC`, `A89BC`, `A8A56`, `A8A6E`, `A8A7E`, `A8A96`, `A8AA2`, `A8ABA`, `A8AC4`, `A8C80`, `A8C9C`, `A8CB8`, `A8CF0`, `A8D0A`, `A8D1A`, `A8D24`, `A8D2E`, `A8DCA`, `A8E1E`.

Some may already have C as `RomNpcStepOpcode` cases. If so, say which; otherwise port them in `core_npc_vm_rom.c`.

## Part D: Custom Screen functions without C

The survey lists 46 functions in the Custom Screen range `0x0801E884..0x08020350`. cprep6 wrote callees for several of them, and N5 hooked 28 others.

- Go through the 46, and port the ones that still have no C. Start with the most-called ones (calls per walk / battle / forced run):

  | Function | Calls |
  |---|---|
  | `1ED74` | 0 / 3574 / 2955 |
  | `1EE38` | 0 / 3674 / 2955 |
  | `1EECC` | 0 / 3584 / 2965 |
  | `1EF00` | 0 / 3674 / 0 |
  | `1FDEC` | 0 / 148 / 3 |
  | `1FC40` | 0 / 106 / 1 |
  | `1F580`, `1F58C`, `1F59C` | 0 / 15 / 15 each |
  | `202D6` | 0 / 15 / 15 |

- **The IWRAM trampoline `0x08001DFC` stays declined.** If a function reaches it on every path, list it and skip it.
- For each of the 46, report in your handoff one of: done, already had C, or blocked (with the callee).

## Not this round

- Retiring the duplicate C copies (see Key Decisions).

## Modified & Relevant Files

- **Read first:**
  - your `handoff-gemini-to-claude-2026-12-26-cprep9.md` ("Not Reached Yet" and Part D1)
  - `plan/decomp/07-batch-survey.md` ("In these ranges, not batched")
  - `core_cutscene_vm_rom.c`, `core_enemy_ai_rom.c`, `core_npc_vm_rom.c`, `core_custom_screen_rom.c`, `core_custom_pick_rom.c`, `core_custom_unite_rom.c`
- **Uncommitted:** this file, which is untracked in the main checkout. Claude commits its own copy with the next merge.

## Open Issues / Blockers

- None for you.

## Immediate Next Steps

1. Branch `gemini/cprep10` (see Key Decisions).
2. Part D first: those functions are called thousands of times per battle, so they give the hooks the most in-game coverage. Then Part B, then Part A, then Part C.
3. Run the four checks, commit, write your handoff, and tell the owner. In the handoff, list every function done, every one already with C, every one blocked with its callee, and every signature change.
