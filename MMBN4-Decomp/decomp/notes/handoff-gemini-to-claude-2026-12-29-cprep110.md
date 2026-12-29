# Handoff: Gemini to Claude — cprep110 (text-window commands, part 2 (print, sound, call, position, menu))

Written 2026-12-29 by Gemini. Branch: `gemini/cprep110` (base `c520b9b`).

## Goal & Current Status

Implemented all 69 rows from `handoff-claude-to-gemini-2026-12-29-cprep110.md` in `MMBN4-Decomp/decomp/src/modern/core_text_cmd_io_rom.c` (no duplicates found on `HEAD` or `gemini/cprep66`..`cprep102`).
All 4 checks (`make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`) will be verified before committing.

## Key Decisions & Constraints

- **Shared bodies for identical tiny rows**:
  - `0x0804FBBC`, `0x0804FBC0` -> `RomGbaTextCmdPrintNop`.
  - `0x08050070` (`PlaySoundEffect`), `0x08050084` (`BN4_PLAY_MUSIC`) -> `RomGbaTextCmdSoundU16Cb`.
  - `0x08050098` (clear `0x40`), `0x080500A8` (set `0x40`), `0x080500DC` (clear `0x80`), `0x080500EC` (set `0x80`), `0x080504EC` (set `0x1000`) -> `RomGbaTextCmdFlagMask2Cb`.
  - `0x080500B8`, `0x080504A4`, `0x080504E0` -> `RomGbaTextCmdCallVoid2Cb`.
  - `0x08050554` (`dat_08050564`), `0x08051460` (`dat_08051470`), `0x080514CC` (`dat_080514DC`) -> `RomGbaTextSkipByByteTableIo`.
  - `0x080505F4`/`0x08050620` (+2) and `0x08050678`/`0x08050680`/`0x08050688` (+3) -> `RomGbaTextCmdPositionSkipN`.
  - `0x0805115C`/`0x0805136C` (+2), `0x08051414` (+3), `0x08051368` (+4), `0x080511FC`/`0x08051364` (+5) -> `RomGbaTextSkipConst`.
- **RS/BM literal differences verified directly against both ROMs**:
  - `code_04.s` tables shift +0xC in BM (`0x0804FB70->7C`, `0x0804FB98->A4`, `0x0804FC78->84`, `0x0804FCD8->E4`, `0x0804FEA8->B4`, `0x0804FEC0->CC`, `0x08050134->40`, `0x080515B4->C0`, `0x08050564->70`, `0x080505E4->F0`, `0x080506C8->D4`, `0x08050ED4->E0`, `0x08050F54->60`, `0x08050F9C->A8`, `0x08050FF4->00`, `0x08051048->54`, `0x08051470->7C`, `0x080514DC->E8`).
  - `code_03.s` line tables shift +8 in BM (`0x0804E044->4C`, `0x0804E04C->54`).
  - Story archive `dat_086E9AF8` -> BM `0x086E95EC`.
- **Signature / asm refinements**:
  - `RomGbaTextCmdPrintWaitingRoomNameCb`, `RomGbaTextCmdPrintStoryDataCb`, `RomGbaTextCmdPrintStoryOptionCb`, `RomGbaTextCmdPrintStoryOptionRemainingCb`, `RomGbaTextCmdPrintStoryChosenCb`, `RomGbaTextCmdSoundFadeOutCb`, `RomGbaTextCmdMenuOptionName`, `RomGbaTextCmdRegisterName`, and all 4 skip-side input rollers (`0x080510C4`, `0x08051160`, `0x08051250`, `0x08051370`) take `slAddr` (`r10`) for toolkit reads.
  - `RomGbaTextCmdCheckOutsideJackInCb` (`0x0805052C`): asm reads label at `r4 + 2 + (val != 1)` (bytes 2 or 3, not 3 or 4).
  - `RomGbaTextCmdSelectPasswordCb` (`0x08050C70`): returns 1 in `r0` when jumping to a label (`!= 0xFF`), else 0.
  - `RomGbaTextCmdCheckStoryInputCb` (`0x08050E70`): returns 1 when jumping to a label (`!= 0xFF`), else 0 with `r4 += 4`.
  - `RomGbaTextSkipNameCharInputCb` (`0x08051370`): unlike the other 3 rollers, sets `[r5+2]=0` (not 1) and guards `line == 0` before indexing `dat_0804E044`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_text_cmd_io_rom.c` (new, 45 C functions covering all 69 rows)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep110 */` appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc110_*` helpers + `{ /* cprep110 */ }` block appended, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep110.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep110` with the rest of cprep91-113 and hook the print/sound/call/position/menu text command handlers in `ports/`.
