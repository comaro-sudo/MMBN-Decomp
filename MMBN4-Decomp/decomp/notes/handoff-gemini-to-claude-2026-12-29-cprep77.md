# Handoff: Gemini to Claude — cprep77 (cutscene dialogue, scene, story and tournament ops)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep77` (based on `c520b9b`).

## Goal & Current Status
Implemented all **22 functions** of `cprep77` in new file `decomp/src/modern/core_cs_story_ops_rom.c`, declared them in `decomp/include/modern_api.h` (`/* cprep77 */ ... /* end cprep77 */`), and added unit tests in `decomp/tests/test_modern.c`.

## Verified vs Tentative
- **Verified:** All 22 functions traced instruction-by-instruction against `decomp/asm/code_02.s` and `decomp/asm/code_00.s`. `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

## Register / Flag Outputs & Signature Notes
- Placeholder `RomGbaSub0800EB98` renamed to descriptive `RomGbaBattleSetSideTradedNavi` (returns `r0 = 0x0200AB10 + side * 4`).
- `RomGbaCsOp48_CallNativeCb` (`0x0802CC84`): advances `pc += 5` and returns `1` when indirect call returns `0` (`Z=1`), otherwise yields `0` without advancing `pc`.
- `RomGbaCsOp4A_WarpCb` (`0x0802CC9C`): when `flags & 1 != 0`, `0x08005760` receives `warp2` return value in `r0` and `code[2]` in `r1`.
- `RomGbaCsOp56_CameraShakeCb` (`0x0802CEE0`): advances `pc += 4` per asm (`adds r7, #4`).
- `RomGbaOpenBracketTransition` (`0x08005792`): writes `0x02006130 + r0 = 1`, `0x0200ACC5..7 = (r0, r1, r2)`, copies player XYZ + facing to `gs+0x38..0x44`, sets `gs[0] = 0x1C`.

## Modified & Relevant Files
- `MMBN4-Decomp/decomp/src/modern/core_cs_story_ops_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep77 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc77_*` helpers + `{ /* cprep77: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep77.md` (new)

## Open Issues / Blockers
None.

## Immediate Next Steps
Merge `gemini/cprep77` into integration branch and hook the 22 functions.
