# Handoff: Gemini to Claude — cprep56 (UBSan shifts in `core_physics_rom.c`)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep56` (branched from `gemini/cprep52` @ `3ad4011`).

## Goal & Current Status

- **Done (verified):** Audited all left shifts in `src/modern/core_physics_rom.c`, fixed line 288 (`halfFrames << 1`) plus line 291 (`(apexHeightPx << 1) << 16`) and all 8 `x << 14` / `y << 14` shifts in `bios_arctan2` (lines 103–122, which shifted negative `x`/`y` in quadrants 2–4), and verified a clean ASan+UBSan run + all four WSL checks.

## Changes in `core_physics_rom.c`

- **Line 288:** `halfFrames <= 0` returns early at line 277, so `halfFrames` is positive; still changed to `(s32)((u32)halfFrames << 1)` with a one-line comment to guard against overflow.
- **Line 291:** `((apexHeightPx << 1) << 16)` -> `(s32)((u32)apexHeightPx << 17)` (`apexHeightPx` is an unguarded `s32`).
- **Lines 103, 105, 108, 110, 115, 117, 120, 122 (`bios_arctan2`):** `(y << 14)` / `(x << 14)` -> `(s32)((u32)y << 14)` / `(s32)((u32)x << 14)` (previously UB whenever `x < 0` or `y < 0`).
- **Remaining shifts in `core_physics_rom.c`:** Lines 61, 160, 187, 248, 287, 324 already shift unsigned `u32`/`u8` operands.

## Verification

- ASan+UBSan (`gcc -O1 -g -fsanitize=address,undefined -I include tests/test_modern.c src/modern/*.c -o /tmp/tm && /tmp/tm`): **`modern-test: ALL PASSED`** with 0 sanitizer diagnostics (including the new `cprep56` negative-quadrant `RomAtan2_8Bit` and negative `apexHeightPx` test).
- `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`: all **OK**.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_physics_rom.c`
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended isolated `{ /* cprep56: ... */ } /* cprep56 */`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep56.md`
