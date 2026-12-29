# Handoff: Gemini to Claude — cprep95 (HUD, inventory and PET menu drawing)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep95` (base `c520b9b`).

## Goal & Current Status
Implemented all 28 ROM functions from `handoff-claude-to-gemini-2026-12-29-cprep95.md` in `MMBN4-Decomp/decomp/src/modern/core_pet_menu_low_rom.c`, declared them in `modern_api.h` (`/* cprep95 */` .. `/* end cprep95 */`), and added unit tests (including call-order and call-count assertions for every composite) in `tests/test_modern.c`. No duplicates existed on `HEAD` or `gemini/cprep66`..`gemini/cprep90`.

## Key Decisions & Constraints
- **Verified**: Every function was traced directly against `asm/code_02.s` and verified with `make modern-check`, `make modern-test`, and `make -B compare` for both `rs` and `bm`.
- **Signature / asm fixes vs handoff scoping list**:
  - `0x08029F76` (`RomGbaPetOpenAllowedCb`): Scoping list said "all clear", but the asm branches to return 0 on `beq` after `0x08005B7C` (so `0x08005B7C` must be **non-zero**, while event flags `0x1176`/`0x1178`, `0x080A6F7A`, `0x08053918(0x80)`, and `0x0802BDA2` must be zero).
  - `0x08029342` (`RomGbaHpBoxLoadGraphicsCb`): Takes `slAddr` and `const struct RomGbaHpBoxGfxAddrs *addrs` for the 5 RS/BM-differing ROM graphics/palette addresses.
  - `0x080296E0` (`RomGbaHudZennyCounterDrawCb`): Takes `slAddr` and `u32 palBaseAddr` (`dat_086A009C` in RS; differs RS/BM). Note: functionally steps the overworld HP counter (`[sl+0x40]+0x20` vs maxHP `+0x22`), keeping the proposed symbol name.
  - `0x0802A760` (`RomGbaCutsceneActorSpawnEntry`): Takes `u32 tableBase` (`dat_0809CEC8` in RS; differs RS/BM) and `u32 index`.
  - `0x0802D6AC` (`RomGbaInventoryAddNaviCustCb`): Takes `(partId, colour, count)` — `r2` is forwarded as `r1` to `0x0802D42C`.
  - `0x0802DCEC` (`RomGbaMenuListCopy8Cb`) & `0x0802DD24` (`RomGbaMenuCursorSpritesCb`): Write to IWRAM `0x03002C20`/`0x03002C10+` via `writeIwram16` callback. `0x0802DD24` takes `table0Addr`/`table1Addr` (`0x0802DD6C`/`0x0802DD84` RS, +4 BM).
  - `0x0802F154` (`RomGbaMenuChipNameTilesCb`), `0x0802F434` (`RomGbaMenuTabHeaderDrawCb`), `0x0802F4C0` (`RomGbaMenuTabLabelDrawCb`), `0x0802F590` (`RomGbaMenuTextLineDrawCb`), `0x0802F6F0` (`RomGbaMenuTabIndexLookup`), `0x08030004` (`RomGbaMenuDrawScrollMarkCb`), `0x0802F2C4` (`RomGbaMenuChipListRedrawCb`), `0x080300B4` (`RomGbaFolderListRedrawCb`): All RS/BM-differing ROM pointer literals/tables are passed as parameters or address-table structs, and `slAddr` is passed wherever `sl` is read.
  - `0x0802F254` (`RomGbaMenuChipPowerCellsCb`): BIOS `svc #6` goes through `swiDiv` callback.

## Modified & Relevant Files
- `MMBN4-Decomp/decomp/src/modern/core_pet_menu_low_rom.c` (new, 28 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep95 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc95_*` helpers and `cprep95` test block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep95.md` (this file)

## Open Issues / Blockers
None.

## Immediate Next Steps
Ready for merge into integration branch alongside cprep91-113.
