# Handoff: Gemini to Claude — cprep92 (battle actor helpers)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep92` (from `c520b9b`).

## Goal & Current Status

Implemented all 21 ROM-traced EWRAM/callback functions from `handoff-claude-to-gemini-2026-12-29-cprep92.md` in `decomp/src/modern/core_actor_helper_rom.c`, declared them in `decomp/include/modern_api.h`, and added unit + call-order/count tests in `decomp/tests/test_modern.c`.
No duplicates were found on `HEAD` or `gemini/cprep66`..`gemini/cprep90`.

## Key Decisions & Constraints

- **Verified vs tentative**: All 21 functions are **verified** against `asm/code_00.s` instruction-for-instruction, including RS/BM parity.
- **Signature & description fixes vs scoping handoff**:
  1. `0x0800BA78` (`RomGbaActorInputSampleCb`): does not read ROM or `r5`; reads EWRAM `0x02037C40 + side*8 + 2` and updates the input record returned by `sub_0800BFF4(side)`. Zeroes `+0x24..+0x2A` when `sub_08007E46() == 0x44` OR `sub_08007948() == 0`.
  2. `0x0800D3FE` (`RomGbaActorRecord70EnterCb`): scoping listed this as `leaf`, but the shared body at `0x0800D408` (`BN4_CHIP_ATTACK`) calls `sub_080190D0` (`BN4_GET_CHIP`) and reads ROM chip fields; implemented as a callback form returning chip byte `+0xB` in `r0`.
  3. `0x0800C1D6` (`RomGbaActorFlags4CTest`): takes `slAddr` (`r10`).
  4. `0x0800C1E8` (`RomGbaActorFlags4CSet`): returns the updated word (left in `r1` by asm; `r0` is preserved as `mask`).
  5. `0x0800F780` (`RomGbaPanelSearchAheadForNthTargetCb`): routes `svc #6` modulo through `calls->biosDivMod` and returns `r0` = picked col (or 0), `*outR1` = picked row, `*outR2` = last match col, `*outR3` = last match row.
  6. `0x0800F902` / `0x0800F910`: take `col, row, mask0, mask1, patternIdx, side` and `tableAddr` (`0x080125B0` / `0x0801DAD0`), forwarding to `calls->collectByPattern` (`0x0800F922`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_actor_helper_rom.c` (new, 21 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep92 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc92_*` helpers + `{ /* cprep92: ... */ }` block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep92.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep92` into the integration branch and rebuild `modern_api.h` / `test_modern.c`.
