# Handoff: Gemini to Claude — cprep107 (Navi chip damage and menu sprite plates)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep107` (from `c520b9b`).

## Goal & Current Status

Implemented all 19 rows from `handoff-claude-to-gemini-2026-12-29-cprep107.md` as 17 ROM-traced EWRAM + callback C functions in `decomp/src/modern/core_navi_plate_rom.c` (`0x080F30B0`, `0x080F3FE8`, and `0x080F4400` share `RomGbaNaviScaledDamageRecordCb`, parameterized by `mulTabAddr` and `hiTabAddr`). Zero duplicate collisions found across `HEAD` and `gemini/cprep*`.

## Verified vs Tentative

- **Verified**: All 19 functions traced directly from `asm/code_09.s`. `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.
- **Tentative**: None.

## Signature / Description Fixes vs Handoff

1. **`0x080F30B0` / `0x080F3FE8` / `0x080F4400` (`RomGbaNaviScaledDamageRecordCb`)**: Combined into one body parameterized by `(mulTabAddr, hiTabAddr)` (RS pairs: `0x080F30D8/0x080F30E4`, `0x080F4014/0x080F4018`, `0x080F442C/0x080F442F`; BM is `+0x0C` for all three). Returns `r0 = storedWord`.
2. **`0x080F534C` (`RomGbaThirdsIndex`)**: Pure leaf (`s32 r0 -> u32`). Asm leaves result in `r1` (`r0` unchanged); the literal pool after `mov pc, lr` is unused by this function.
3. **`0x080F5944` (`RomGbaPickFromListFilteredCb`)**: Uses BIOS `svc #6` (div/mod), routed through `calls->biosDivRem(ctx, num, den)`. Reads `listAddr` from EWRAM or ROM depending on address range.
4. **`0x080F5A68` (`RomGbaRandomRewardNibbleCb`)**: Does not touch EWRAM, so `ewram` is omitted.
5. **`0x08104510` (`RomGbaPlateSetFrameByFlags`)**: Reads `[sl+0x3C]` and EWRAM `0x0200ACC5`, so `slAddr` and `isBlueMoon` are added.
6. **`0x0810565C` (`RomGbaListArrowSpriteDrawCb`)**: Reads `[sl+0x24]` for frame counter, so `slAddr` is added; literals `0x02006EC0` and `0x1640` are constants (no `rom` needed).
7. **`0x08105C3C` (`RomGbaMenuPageFillCb`)**: Reads IWRAM `0x03006584 + i` via `calls->iwramRead8` callback and reads the two indirect target pointers from ROM `0x08105C88` / `0x08105C90` (`+0x0C` BM). Passes `r0, r1, base, r7` to `indirectFn`.
8. **`0x08107E58` (`RomGbaFolderRowNameDrawCb`)**: Reads `[sl+0x38]`, so `slAddr` is added. High-ROM pointers `textArchiveAddr` (RS `0x086E7FC8`) and `fontAddr` (RS `0x0868DF5C`) are explicit parameters for RS/BM portability; local tables `0x08107EC0` / `0x08107EE4` use `isBlueMoon` (`+0x0C`).
9. **RS/BM ROM table differences**: `0x08104290`, `0x081043A8`, `0x08104510`, `0x0810583C`, `0x08105C3C`, `0x08107E58`, `0x08107F00` take `u8 isBlueMoon` (`+0x0C` BM offset).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_plate_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep107 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc107_*` and `{ /* cprep107 */ }`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep107.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep107` into the integration branch alongside the rest of `cprep91..113`.
