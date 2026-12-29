# Handoff: Gemini to Claude — cprep94 (graphics loads and collision geometry)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep94` (base `c520b9b`).

## Goal & Current Status
Implemented all 23 ROM functions from `handoff-claude-to-gemini-2026-12-29-cprep94.md` in `MMBN4-Decomp/decomp/src/modern/core_gfxload_collision_rom.c`, declared them in `modern_api.h` (`/* cprep94 */` .. `/* end cprep94 */`), and added unit tests (including call-order and call-count assertions for every composite) in `tests/test_modern.c`. No duplicates existed on `HEAD` or `gemini/cprep66`..`gemini/cprep90`.

## Key Decisions & Constraints
- **Verified**: Every function was traced directly against `asm/code_02.s` and verified with `make modern-check`, `make modern-test`, and `make -B compare` for both `rs` and `bm`.
- **Signature / asm fixes vs handoff scoping list**:
  - `0x08025A0A` (`RomGbaSpriteLoadBySlotCb`) and `0x08025A14` (`RomGbaSpriteLoadBySlotNoOffsetCb`): Scoping list marked them `leaf`, but their shared body at `0x08025A22` calls `bl sub_08025C84` (IWRAM OAM queue trampoline). Implemented in callback form with `struct RomGbaSpriteLoadBySlotCalls` and `u32 tableAddr` (`0x08025AB0` RS / `0x08025AB4` BM), taking `x, y, slot, palOff`.
  - `0x08025C10` (`RomGbaSpriteSlotPoolResetCb`): Writes `0` to IWRAM `0x03002A40` in addition to `CopyWords` / `WordFill` / `ZeroFillByEightWords`, so added `writeIwram32` to `struct RomGbaSpriteSlotPoolResetCalls` and `u32 tableAddr` (`0x08025C50` RS / `0x08025C54` BM).
  - `0x08026A8A` (`RomGbaMapTileQueuePush`): Preserves `r0, r4, r5, r7` via stack save/restore; returns `1u` when pushed and `0u` when skipped (duplicate tile or queue full).
  - `0x08026AFC` / `0x08026B74` / `0x08026BEC` / `0x08026C64`: Shared body `col_clip_segment_common` with `invertCmp` (0 for A/B, 1 for C/D); returns `(r0, r1)` via `s32 *outR0, s32 *outR1`.
  - `0x08026D30` (`RomGbaColDivideBySubtraction`): Returns `r7` (quotient) and writes `r6` (remainder with quotient's sign) to `*outRem`.
  - `0x08027448` (`RomGbaColShapeRead`): `[0x0200A100+0x14]` may point into ROM or EWRAM, so takes `(ewram, rom, romSize, mode, &out)`. Returns `r0` (signed byte +0); fills `r0, r1` (when `mode == 1`), `r3`, and `r5 = 0x0200A100`.
  - `0x080275F8` (`RomGbaColModeSelect`): Returns `r0` (`3` if `mode == 1`, else `2`) and sets `*outR5 = 0x0200D8C0`.
  - `0x080256C0` (`RomGbaTextWaitAdvanceTickCb`): Verified `sub_08041394` ends with `adds r0, r6, #0; tst r0, r0`, so `Z` flag equals `r0 == 0`.

## Modified & Relevant Files
- `MMBN4-Decomp/decomp/src/modern/core_gfxload_collision_rom.c` (new, 23 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep94 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc94_*` helpers and `cprep94` test block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep94.md` (this file)

## Open Issues / Blockers
None.

## Immediate Next Steps
Ready for merge into integration branch alongside cprep91-113.
