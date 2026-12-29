# Handoff: Gemini to Claude — cprep108 (menu screen helpers (code_09/10))

Written 2026-12-29 by Gemini. Branch: `gemini/cprep108` (base `c520b9b`).

## Goal & Current Status

Implemented all 20 rows from `handoff-claude-to-gemini-2026-12-29-cprep108.md` in `MMBN4-Decomp/decomp/src/modern/core_menu_screen10_rom.c` (no duplicates found on `HEAD` or `gemini/cprep66`..`cprep102`).
All 4 checks (`make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`) will be verified before committing.

## Key Decisions & Constraints

- **RS/BM literal differences verified directly against both ROMs**:
  - `0x081082A4` / `0x08108680`: pair tables RS `0x081082F0` / `0x081086CC`, BM `0x081082FC` / `0x081086D8` (selected via `tableAddr` override or `isBlueMoon`).
  - `0x0810D7F4`: archive/palette pointers RS `0x086E7FC8` / `0x086DEFFC` / `0x0868DF5C`, BM `0x086E7ABC` / `0x086DEAF0` / `0x0868DD44`; EWRAM/VRAM buffer tables RS `0x0810D84C` / `0x0810D868`, BM `0x0810D860` / `0x0810D87C`.
  - `0x0810D884`: mask table RS `0x0810D8B4`, BM `0x0810D8C8`.
  - `0x0810F6C2`: RS `(0x0810F6E4, 0x0868A69C)`, BM `(0x0810F6F8, 0x0868A484)`.
  - `0x0810F85A`: RS `(0x0810F8A0, 0x0868A69C)`, BM `(0x0810F8B4, 0x0868A484)` (both literals differ RS/BM).
  - `0x081100DA`: RS `0x0868CFDC`, BM `0x0868CDC4`.
  - `0x08110388`: RS `(0x087EF860, 0x08694F5C)`, BM `(0x087EF304, 0x08694D44)`.
- **Signature / register refinements from full asm**:
  - `RomGbaPartColourByteCb` (`0x081085DC`): reads byte +3 from the pointer returned in `r7` by `0x08046D9C`, so takes `(ewram, rom, romSize, r6, r7, calls, ctx)` and returns the byte left in `r0`.
  - `RomGbaPartShapeMaskDrawCb` (`0x08108600`): reads 25 bytes from the pointer returned in `r7` by `0x08047006`; does not use incoming `r7`, takes `(ewram, rom, romSize, r6, calls, ctx)` and returns the 25-bit mask.
  - `RomGbaChipCodePreviewBuildCb` (`0x08109AB8`): `r8 = r2` is live across all 7 preview builders (`0x08109804`..`0x081098CC`), and `0x08109874` sets `r5` which `0x081098CC` consumes; modeled via `r5Out = calls->loadChipElemGfx(...)` passed into `calls->loadChipAtkDigits(...)`.
  - `RomGbaListEntryLookupKind3Cb` (`0x0810A534`): passes `ldrh r1, [r7, #4]` (halfword, not byte) to `0x0802D6E8`.
  - `RomGbaBgEnableAndLoadMapCb` (`0x0810F292`), `RomGbaBgSetupACb` (`0x0810F6C2`), `RomGbaBgSetupBCb` (`0x0810F85A`), `RomGbaBgSetupCCb` (`0x081100DA`): take `slAddr` (`r10`) because they access `[sl+8]` (and `[sl+0x24]` for `0x0810F292`).
  - Leaf flag/multi-register outputs: `RomGbaScreenStateIs38`/`1E` return Z flag (`1`/`0`) and write `r0` to `*outR0`; `RomGbaListEntryField2`, `RomGbaScreenField6`, `RomGbaScreenField56` return `r0` and write `r1`/`Z` to `*outR1`/`*outZ`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_menu_screen10_rom.c` (new, 20 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep108 */` appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc108_*` helpers + `{ /* cprep108 */ }` block appended, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep108.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep108` with the rest of cprep91-113 and hook the menu screen helpers in `ports/`.
