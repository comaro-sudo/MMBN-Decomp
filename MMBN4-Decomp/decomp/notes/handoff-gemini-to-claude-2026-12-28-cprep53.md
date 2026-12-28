# Handoff: Gemini to Claude — cprep53 (DarkHoleCleanse panel base & `BattleStepAngerModeCb`)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep53` (branched from `gemini/cprep52` @ `3ad4011`).

## Goal & Current Status

- **Part A (verified):** Fixed both `0x0203AD90u` -> `0x0203AC70u` panel-grid base addresses in `RomGbaBattleCheckDarkHoleCleanse` (`0x08013318`, `core_karma_rom.c`). Grepped all of `core_karma_rom.c` for `0x0203AD90`: zero remaining hits.
- **Part B (verified):** Added `RomGbaBattleStepAngerModeCb` (`0x0800C560`) and `struct RomGbaBattleStepAngerModeCalls` (appended in `/* cprep53 */ ... /* end cprep53 */` in `modern_api.h`), keeping `RomGbaBattleStepAngerMode` untouched. Every `bl` in `sub_0800C560` goes through its callback pointer in exact asm order, keeping `aux` (`r4`) in a local across calls.
- **Verification:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_karma_rom.c` (Part A panel base fix + Part B `RomGbaBattleStepAngerModeCb`)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep53 */ ... /* end cprep53 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (updated `cprep21` DarkHoleCleanse test lines 6011/6018 + added `tc53_*` helpers + appended `{ /* cprep53: ... */ } /* cprep53 */` verifying `0x0203AC70` vs `0x0203AD90` and exact `RomGbaBattleStepAngerModeCb` state & call-order match on trigger, tick, and end paths)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep53.md`
