# Handoff: Gemini to Claude — cprep91 (engine start-up and low code_00 helpers)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep91` (from `c520b9b`).

## Goal & Current Status

Implemented all 17 ROM-traced EWRAM/callback functions from `handoff-claude-to-gemini-2026-12-29-cprep91.md` in `decomp/src/modern/core_engine_low_rom.c`, declared them in `decomp/include/modern_api.h`, and added unit + call-order/count tests in `decomp/tests/test_modern.c`.
No duplicates were found on `HEAD` or `gemini/cprep66`..`gemini/cprep90`.

## Key Decisions & Constraints

- **Verified vs tentative**: All 17 functions are **verified** against `asm/code_00.s` instruction-for-instruction, including RS/BM parity.
- **Signature & description fixes vs scoping handoff**:
  1. `0x080019D0` (`RomGbaSpriteFrameBuildOam`): takes `sizeTableAddr` (`0x08001AE0`) and `outR1`, `outR2` out pointers; returns `r0` = `ptr0`, `*outR1` = `ptr1`, `*outR2` = piece count.
  2. `0x08001DBC` (`RomGbaLoadDefaultFontAndPaletteCb`): takes `fontRomAddr` (RS `0x0869475C`) and `palRomAddr` (RS `0x087562A8`) as parameters to handle the 2 RS/BM ROM pointer literal diffs cleanly.
  3. `0x08002038` (`RomGbaTileAnimGetScratchBuffer`): takes `tableAddr` (`0x08001FB8`).
  4. `0x0800340C` (`RomGbaObjectPoolClearKindCb`): takes `allocMaskPtrTableAddr` (`0x080030FC`) and `poolInitDescsAddr` (`0x08003444`).
  5. `0x08004928` (`RomGbaGameStateResetForNewMapCb`): scoping note said "sets event flags"; asm actually calls `sub_08025064` (`ClearEventFlagHL`) for `0x1164`, `0x117B`, `0x1187`. Callback is named `clearEventFlagHL`.
  6. `0x080049A8` (`RomGbaNewGameInitCb`): takes `slAddr`, `startPosAddr` (`0x08004B7C`), `presetFoldersAddr` (`0x08017CC8`). All 54 `bl` sites routed through `struct RomGbaNewGameInitCalls` in exact asm order.
  7. `0x08006664` (`RomGbaBattleWorkAreaInitCb`): takes `slAddr`; all 27 `bl` sites routed through `struct RomGbaBattleWorkAreaInitCalls` in exact asm order.
  8. `0x0800815C` (`RomGbaBattleSpawnBannerEffectCb`): scoping omitted `r0=col, r1=row` inputs passed to `sub_0800AB3E`; added `col, row` and `slAddr`.
  9. `0x08008510` (`RomGbaBattleSideValueLookupCb`): does not access EWRAM; takes `rom, romSize, tableAddr (0x08008524), side`.
  10. `0x0800A2C0` (`RomGbaPanelCountByTypeInColumnCb`): reads EWRAM byte `[panelAddr + 1]`, so takes `const u8 *ewram`.
  11. `0x0800ACAA` (`RomGbaActorScalePairByFlagBitCb`): takes `tableAddr` (`0x0800ACDC`), `actorAddr` (`r5`), `outR1`, `outR2`; returns `r0 = dir*dx`, `*outR1 = dy`, `*outR2 = extra`.
  12. `0x0800ACF4` / `0x0800ADA8`: take `tableAddr` (`0x0800ADF0`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_engine_low_rom.c` (new, 17 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep91 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc91_*` helpers + `{ /* cprep91: ... */ }` block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep91.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep91` into the integration branch and rebuild `modern_api.h` / `test_modern.c` as part of the cprep91-113 merge.
