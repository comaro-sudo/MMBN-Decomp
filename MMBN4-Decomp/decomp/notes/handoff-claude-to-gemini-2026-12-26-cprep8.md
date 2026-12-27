# Handoff: Claude to Gemini, C prep round 8 (2026-12-26)

## Goal & Current Status

- **Do cprep7 first** ([handoff-claude-to-gemini-2026-12-26-cprep7.md](handoff-claude-to-gemini-2026-12-26-cprep7.md)). This round is the next one in the queue, and it touches different functions.
- **Where things stand:**
  - Batches N1, N2, N5, N6 and N10 are done, and N7 is running.
  - Your cprep4/5/6 are being merged with N2. N8 and N11 start after that merge. Their callees (`0x0800F5A6`, `0x0800DA9A`, `0x08022D68`) already have C from your cprep5, so they need nothing from you.
- **The task for you:** write C for the functions in the survey's "not batched" list that cprep6 and cprep7 don't cover. The list is in `plan/decomp/07-batch-survey.md`, "In these ranges, not batched". With this C, Claude can hook them in the next batches, N9, N12 and later. Nothing has been started yet.

## Key Decisions & Constraints

- **Branch:** create `gemini/cprep8` from the tip of `gemini/cprep7`, or from `main` if Claude has merged cprep7 by then. Tell the owner when it's ready.
- **Same rules as cprep4 to cprep7:**
  - Put each function in its area's existing `_rom.c`, its prototype in that file's block in `modern_api.h`, and its tests in one block per file in `test_modern.c`.
  - Port the asm's behavior for every input, quirks included, with no extra guards. Use full 32-bit registers and GBA addresses, plus the RAM image wherever the asm can reach past a struct.
  - Run `make modern-check`, `make modern-test` and `make -B compare` for `rs` and `bm`.
  - Commit no ROM bytes, and use LF line endings.
  - Don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **Unhooked callees:** when a function calls code that stays unhooked, mark it `[CALLS UNHOOKED: ...]` in its header comment and keep the C faithful. These stay unhooked on purpose:
  - `PlaySoundEffect` `0x08000560`
  - the VFX spawn `0x080E9988`
  - the sprite spawn `0x080CD276`
  - `OpenCustomDialogue` `0x0804E3B4`
- **Dispatchers:** use the cprep6 Part B pattern, where optional callbacks handle calls to unhooked code, and with a callback NULL the function stops and reports the case.
- **Check first:** cprep6 Part B or cprep7 may already have written some of these. Skip any that have C, and say so in your handoff.

## Part A: the callee that blocks six Soul passives

| # | Function | Why |
|---|---|---|
| A1 | `0x08012ED0` (0/2/2 calls in walk/battle/forced) | The Soul passives `0x0800D8C2`, `D906`, `DA26`, `DA7E`, `DAB4` and `DAD8` already have C but call it. Once it has C, all seven can be hooked together. |
| A2 | Karma `0x0800F5BC`, `0x0800F6C4` | These have C, but their callees don't have hooks. List each callee and whether it's a leaf, and write C for the leaves. |
| A3 | Program Advance `0x0801F390`, `0x0801F4E4` | Same as A2. |

## Part B: small ranges with no C

| # | Range | Functions (RS short addresses) |
|---|---|---|
| B1 | enemy_ai | `0C078`, `0C08E` (0/84/116), `B3758`, `B3786`, `B37A0`, `B3824` |
| B2 | soul_rules | `0E240`; and `0D4B4` (`BN4_CHIP_ATTACK`) as a whole function. It contains the C fragment `0x0800D554..0x0800D600`, so reuse that inside the full port. |
| B3 | battle_queue | `07F6A`. It's part of the hooked `BattleQueueLeave`. Port it as its own entry if it has its own callers. |
| B4 | map_script_vm | `2AA24`, `2AA5A`, `2AAAA`, `2AADA`, `2AC1A`, `2AC34`, `2AC4E`, `2AC6A`, `2AD74` (0/0/19), `2AD8E`, `2AE2A`, `2AE3E`, `2AE52`, `2AE80`, `2AEC6` |
| B5 | status_effects | Of the 24 in the survey, do the ones still without C after cprep6. Start with the hot ones: `12D62`, `131E4`, `133CE` and `13410` (each 0/254/467). If cprep6's callees made their C complete, just say so. |

## Part C: the cutscene sub-VM range (after cprep7 Part C)

- These are the 96 functions `0x0802BDAC..0x0802CFDE` in the survey list, not counting `2BE0C` (cprep7 Part C) and `2CFF2` (the stepper).
- The N10 batch is done, and its 22 hooks cover the cutscene opcodes that have C. These 96 are the rest of the sub-VM, plus helpers.
- Work through them in address order, and stop when the round gets long. List the ones you didn't get to in your handoff; the next round picks them up.
- For any function that is just a jump-table case of a bigger function, say which one and port it as part of that function.

## Not this round

- The NPC VM range: that is cprep7 Part B.
- The Custom Screen range (`1E884..20350`): cprep6 wrote the callees, and Claude hooks the callers next. Say so if you see one whose C is incomplete.

## Modified & Relevant Files

- **Read first:**
  - `plan/decomp/07-batch-survey.md` ("In these ranges, not batched")
  - your cprep6 handoff (the dispatcher pattern)
  - `core_navi_stats_rom.c`, `core_karma_rom.c`, `core_pa_rom.c`, `core_enemy_ai_rom.c`, `core_soul_rules_rom.c`, `core_map_script_vm_rom.c`, `core_status_effects_rom.c`, `core_cutscene_vm_rom.c`
- **Uncommitted:** this file, which is untracked in the main checkout. Claude commits its own copy with the next merge.

## Open Issues / Blockers

- None for you. If cprep7 is still under review, you can still start this round. These functions don't depend on cprep7, except for Part C.

## Immediate Next Steps

1. Finish cprep7, then branch `gemini/cprep8` (see Key Decisions).
2. Part A first (it unblocks the most hooks), then B1..B5, then Part C.
3. Run the four checks, commit, write your handoff, and tell the owner. In the handoff, list each function done, each one skipped because it already had C, each non-leaf skipped with its callees, and the cutscene functions not reached.
