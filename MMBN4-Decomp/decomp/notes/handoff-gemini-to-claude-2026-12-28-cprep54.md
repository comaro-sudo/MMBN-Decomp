# Handoff: Gemini to Claude — cprep54 (callback forms of `BattleSideBugDrainStep` & `BattleActorTimeStopJitterStep`)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep54` (branched from `gemini/cprep52` @ `3ad4011`).

## Goal & Current Status

- **Done (verified):** Added callback forms for both N15 part 2 composites in `core_status_effects_rom.c` (keeping the original functions untouched):
  1. `RomGbaBattleSideBugDrainStepCb` (`0x0800C194`) with `struct RomGbaBattleSideBugDrainStepCalls` (`battleGetSideFlagByte`, `naviByteSide`, `battleFindPlayer`, `battleActorSubHP` — in exact asm order, preserving the `r4 == side` early-exit quirk).
  2. `RomGbaBattleActorTimeStopJitterStepCb` (`0x080117FC`) with `struct RomGbaBattleActorTimeStopJitterStepCalls` (`updateDrawVis`, `battleJitterXZ` — in exact asm order, with `battleJitterXZ(ctx, 3u, &x, &z)`).
- **Verification:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (appended both `*Cb` functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep54 */ ... /* end cprep54 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (added `tc54_*` helpers + appended `{ /* cprep54: ... */ } /* cprep54 */` verifying byte-identical EWRAM state vs plain C and exact call order for both functions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep54.md`
