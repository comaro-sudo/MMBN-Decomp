# Handoff: Gemini to Claude — cprep76 (map-script effect ops)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep76` (based on `c520b9b`).

## Goal & Current Status
Implemented all **21 functions** of `cprep76` in new file `decomp/src/modern/core_ms_effect_ops_rom.c`, declared them in `decomp/include/modern_api.h` (`/* cprep76 */ ... /* end cprep76 */`), and added unit tests in `decomp/tests/test_modern.c` covering all operand paths, call order, and call counts.

## Verified vs Tentative
- **Verified:** All 21 functions traced instruction-by-instruction against `decomp/asm/code_02.s`. `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

## Register / Flag Outputs & Signature Notes
Every function returns `r0 = 1` and advances `*ioPc` by its asm instruction width. Operand readers (`readU8`/`readU16`/`readS16`/`readU32`) are optional callbacks in each `Calls` struct (NULL falls back to `code[off]`). Unused `ewram`/`slAddr`/`vmAddr` parameters from the automatic register scan were omitted on ops that do not touch them directly.

Notable asm details preserved:
- `RomGbaMsOp2B_TileAnimStopCb` (`0x0802AE52`): `slot == 0xFF` loops `0..0x11` (18 calls to `0x08002098`).
- `RomGbaMsOp2D_PlayMusicCb` (`0x0802CD16`): uses signed 16-bit read (`0x0802AFA2`); negative calls `0x0802BCCC` then `0x0802BD00`; non-negative calls `0x08000568`.
- `RomGbaMsOp2F_MusicFadeOutCb` (`0x0802CD5C`): reads `r1 = code[1]`, `r0 = code[2]`, calls `0x080005DA(r0, r1)`, then writes `0xFF` to `[sl+0x40]+0x19`.
- `RomGbaMsOp31_ItemAddOrRemoveCb` (`0x0802CD8C`): reads `code[2]` (itemId), `code[3]` (qty), then `code[1]` (mode); `mode == 1` calls `0x0802D488`, else `0x0802D42C`.
- `RomGbaMsOp3E_SetFlagLoggedRangeCb` (`0x0802CFBA`): do-while loop (`bgt`), so `count == 0` still executes `0x0802519C(flagId)` once.

## Modified & Relevant Files
- `MMBN4-Decomp/decomp/src/modern/core_ms_effect_ops_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep76 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc76_*` helpers + `{ /* cprep76: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep76.md` (new)

## Open Issues / Blockers
None.

## Immediate Next Steps
Merge `gemini/cprep76` into integration branch and hook the 21 functions.
