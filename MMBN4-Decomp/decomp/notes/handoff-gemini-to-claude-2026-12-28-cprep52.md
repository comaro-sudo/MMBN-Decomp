# Handoff: Gemini to Claude — cprep52 (time-freeze 0x50-byte stride & 0x0203AC70 panel grid base)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep52` (branched from `main` @ `e7afab8`).

## Goal & Current Status

- **Done (verified):** Fixed both bugs from N15 part 2 and all matching sites in `core_timefreeze_rom.c` and `core_status_effects_rom.c`, and swept the rest of `src/modern/*.c` for `0x0203AD90`.
- **Verification:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

## Bug 1: Time-Freeze Slot Stride (`core_timefreeze_rom.c` & `modern_api.h`)

- Audited all callers across `decomp/` and `ports/`: nothing outside `core_timefreeze_rom.c` and `tests/test_modern.c` called `RomTimeFreeze*` or `RomSupportObj*`.
- Rewrote all 12 functions in `core_timefreeze_rom.c` to EWRAM form using `0x0203BF90 + side * 0x50` and `ew_r8`/`ew_w8`/`ew_r16`/`ew_w16`/`ew_r32`/`ew_w32`, with `ownerObj08` as a `u32` GBA address at `slot + 8`:
  - `RomTimeFreezeSlotGet` (`0x080090FE`), `RomTimeFreezeClearAll` (`0x08009108`, zeroes `0xA0` bytes at `0x0203BF90`), `RomTimeFreezeSetState` (`0x08008B4C`), `RomTimeFreezeGetState` (`0x08008B5A`), `RomTimeFreezeRelease` (`0x08008B64`), `RomTimeFreezeSetActiveSide` (`0x08008B74`), `RomTimeFreezeIsActiveSide` (`0x08008B8A`), `RomTimeFreezeIsInitiator` (`0x08008BA0`), `RomSupportObjBegin` (`0x08008BD8`), `RomSupportObjWait` (`0x08008BF8`), `RomSupportObjDone` (`0x08008EB8`), `RomSupportObjEnd` (`0x08008EEE`).
- **`modern_api.h` lines edited (replaced lines 2389–2421):** removed host-pointer `struct RomSupportObjState` and `struct RomTimeFreezeSlot` and replaced the 12 prototypes with their EWRAM-form signatures.

## Bug 2: `0x0203AD90` vs `0x0203AC70` Panel Grid Base Sweep

All **6** occurrences of `0x0203AD90` across `src/modern/*.c` were audited against the ROM (`GetPanelPtr` `0x0800A3D8` uses base `0x0203AC70 + (row*8 + col)*0x20`):

| File:line | Function (ROM addr) | Action |
|---|---|---|
| `core_status_effects_rom.c:2146` | `cprep26_unreserve_panel` (`0x080143CA`) | **Fixed** -> `0x0203AC70u` |
| `core_status_effects_rom.c:2593` | `cprep27_reserve_panel` (`0x080143A8`) | **Fixed** -> `0x0203AC70u` |
| `core_status_effects_rom.c:3608` | `RomGbaBattleCheckHolyPanelBreak` (`0x080132E6`) | **Fixed** -> `0x0203AC70u` |
| `core_status_effects_rom.c:3654` | `RomGbaBattleCheckIcePanelSlide` (`0x0801335A`) | **Fixed** -> `0x0203AC70u` |
| `core_karma_rom.c:489, 497` | `RomGbaBattleCheckDarkHoleCleanse` (`0x08013318`) | **Out of scope (not edited)** — same bug (`0x0203AD90` should be `0x0203AC70`, along with `test_modern.c:6011,6018`) |

## Tests (`tests/test_modern.c`)

- Updated the existing `core_timefreeze_rom.c` test block (lines 3447–3482) to the new EWRAM API and updated the `cprep23` Holy panel test (lines 6919, 6923) from `0x0203AD90u` to `0x0203AC70u`.
- Appended isolated `{ /* cprep52: ... */ } /* cprep52 */` block testing:
  - Side 1 reads/writes `0x0203BF90 + 0x50 + field` while leaving side 0 untouched, and `RomTimeFreezeClearAll` clears all `0xA0` bytes.
  - `RomGbaBattleCheckIcePanelSlide` triggers on type-7 at `0x0203AC70 + (row*8+col)*0x20` and does **not** trigger when type-7 is only at `0x0203AD90 + (row*8+col)*0x20`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_timefreeze_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep52.md`
