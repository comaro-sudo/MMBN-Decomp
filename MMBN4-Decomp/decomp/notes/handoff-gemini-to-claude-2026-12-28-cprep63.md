# Handoff: Gemini to Claude — cprep63 (cutscene/map-script callee leaves, preset-folder loader chain)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep63` (branched from `main` @ `82dfa08`).

## Goal & Current Status

**Complete and verified.** All 27 functions implemented with BM addresses verified against `build/bm/bn4_bm.map`.

### Part A: new `core_cutscene_leaf_rom.c` (19 functions)
- `code_06.s` (all verified BM = RS + 0x0C):
  - `0x080A6E28` / `0x080A6E34` `RomGbaMoveStepsSetSpeed`
  - `0x080A6E38` / `0x080A6E44` `RomGbaSub080A6E38` (returns `0u`)
  - `0x080A6ED2` / `0x080A6EDE` `RomGbaPlayerSetFacingByte`
  - `0x080A6EE6` / `0x080A6EF2` `RomGbaPlayerAffineReset` (confirmed fall-through into `0x080A6EEC`)
  - `0x080A6EEC` / `0x080A6EF8` `RomGbaPlayerAffineSet`
  - `0x080A6F00` / `0x080A6F0C` `RomGbaPlayerAffineAdd`
  - `0x080A6F18` / `0x080A6F24` `RomGbaPlayerFlashClear` (confirmed fall-through into `0x080A6F1A`)
  - `0x080A6F1A` / `0x080A6F26` `RomGbaPlayerFlashSet`
  - `0x080A6F4C` / `0x080A6F58` `RomGbaPlayerGetAnimFrameStatusCb` (calls `0x08002E56` via callback)
  - `0x080A6FF4` / `0x080A7000` `RomGbaMoveStepsSetPtr`
- `code_02.s` (all verified BM = RS + 4):
  - `0x0802DA1C` / `0x0802DA20` `RomGbaCam2DA1CTestMask` (`[0x0200F778] & mask`, sets Z)
  - `0x0802BCCC` / `0x0802BCD0` `RomGbaMapMusicLookup` (caller-passed `BN4_MAP_MUSIC`)
  - `0x0802BD00` / `0x0802BD04` `RomGbaMapMusicPlayCb` (`BN4_PLAY_MUSIC` callback)
  - `0x080273E0` / `0x080273E4` `RomGbaMapColCellIndex` (returns `r1 = [r5+8]`)
  - `0x08026806` / `0x0802680A` `RomGbaMapColBinSearch` (returns `r2 = entryAddr` or 0)
  - `0x080276F2` / `0x080276F6` `RomGbaMapColQueryCb` (returns `r0`, outputs `r1`/`r2`; indirect via `dat_08027788`, flag gate `r0 + 0x114F` when `<= 0x0E`)
  - `0x080297AC` / `0x080297B0` `RomGbaMapHelper297ACCb` (`PlaySoundEffect(0x9C)` callback when `>= 3`)
  - `0x0802D4C4` / `0x0802D4C8` `RomGbaHealFullHp`
  - `0x0802D508` / `0x0802D50C` `RomGbaApplyHpMemItemCb` (`TestEventFlagHL(0x0C, 0x49)` callback)

### Part B: new `core_preset_folder_rom.c` (8 functions)
- `code_03.s` (all verified BM = RS + 8):
  - `0x080430AC` / `0x080430B4` `RomGbaLoadPresetFolderCb`
  - `0x08043128` / `0x08043130` `RomGbaPresetFolderDecPackCb`
  - `0x08043154` / `0x0804315C` `RomGbaPresetFolderLoadSlotCb`
  - `0x08043170` / `0x08043178` `RomGbaPresetFolderCopySlotCb`
  - `0x080431CC` / `0x080431D4` `RomGbaSub080431CC`
- `code_01.s` (all verified RS == BM):
  - `0x0801917A` `RomGbaChipPackAddWithFlagCb`
  - `0x080191AA` `RomGbaChipPackSlotAddClamped` (returns `r3`: 0=ok, 1=already 0x63, 2=clamped)
  - `0x080192BC` `RomGbaChipPackSlotAddrCb` (returns EWRAM pack slot addr)

### Verified
- `make modern-check`: **OK (167 files)**.
- `make modern-test`: **ALL PASSED** (`-Wall -Wextra -Werror`).
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`**.
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`**.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_cutscene_leaf_rom.c` (new)
- `MMBN4-Decomp/decomp/src/modern/core_preset_folder_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep63 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc63_*` helpers + `{ /* cprep63: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep63.md`

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep63` and hooks the cutscene/map-script callee leaves and preset-folder chain.
