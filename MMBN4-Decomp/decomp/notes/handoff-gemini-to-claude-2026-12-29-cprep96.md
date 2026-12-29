# Handoff: Gemini to Claude — cprep96 (library, list and link-session helpers)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep96` (base `c520b9b`).

## Goal & Current Status
Implemented all 23 ROM functions from `handoff-claude-to-gemini-2026-12-29-cprep96.md` in `MMBN4-Decomp/decomp/src/modern/core_menu_link_misc_rom.c`, declared them in `modern_api.h` (`/* cprep96 */` .. `/* end cprep96 */`), and added unit tests (including call-order and call-count assertions for every composite) in `tests/test_modern.c`. No duplicates existed on `HEAD` or `gemini/cprep66`..`gemini/cprep90`.

## Key Decisions & Constraints
- **Verified**: Every function was traced directly against `asm/code_02.s` and verified with `make modern-check`, `make modern-test`, and `make -B compare` for both `rs` and `bm`.
- **Signature / asm fixes vs handoff scoping list**:
  - `0x0803174C` (`RomGbaChipUsableCheckCb`): Scoping list said `r0 = 0 or 5 by bit 1 of byte +9`, but the asm leaves `r2` (`[rec+0x1A]`) in `r0` when bit 1 of byte `+9` is set (and sets `r2 = 5` when clear; `r0 = r1 = 1` when `[rec+0x1A] > 999`). Fixed to match the asm exactly.
  - `0x08031BB2` (`RomGbaMenuDrawTextFixedCb`): Passes caller's `r1` through to `0x080539E4(3, r1, 10, 1, 0x40, 0x4A)`.
  - `0x08030948` (`RomGbaMenuGreyTabsIfBusyCb`): `0x080540AA` returns the object pointer in `r1` (so `r1` is not an input; callback returns non-zero and writes `*outObjAddr`).
  - `0x08030B14` (`RomGbaMenuHandleToggleKeyCb`), `0x0803236C` (`RomGbaMenuSetWindowRegsCb`), `0x08035000` (`RomGbaModCardSlotsAllEmpty`): Added `slAddr` parameter for `sl` (`r10`) reads.
  - `0x0803236C` (`RomGbaMenuSetWindowRegsCb`): Writes to IWRAM `0x03002BC4`..`0x03002BCE` via `writeIwram16` callback.
  - `0x0803036C` (`RomGbaPackListRedrawCb`), `0x08032418` (`RomGbaMenuLoadPanelGraphicsCb`), `0x08032784` (`RomGbaSpecialChipCursorRefreshCb`), `0x080327B8` (`RomGbaSpecialChipMarkDrawCb`), `0x08033E04` (`RomGbaLibraryScreenFrameDrawCb`), `0x080341A0` (`RomGbaMenuBlinkCursorDrawCb`): RS/BM-differing ROM pointer literals/tables passed as parameters or address-table structs.
  - `0x08034E64` (`RomGbaLinkPollStatusCb`) & `0x08035000` (`RomGbaModCardSlotsAllEmpty`): Return `r0` (`0` or `1`); asm ends with `tst r0, r0` so `Z` reflects `r0 == 0`.

## Modified & Relevant Files
- `MMBN4-Decomp/decomp/src/modern/core_menu_link_misc_rom.c` (new, 23 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep96 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc96_*` helpers and `cprep96` test block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep96.md` (this file)

## Open Issues / Blockers
None.

## Immediate Next Steps
Ready for merge into integration branch alongside cprep91-113.
