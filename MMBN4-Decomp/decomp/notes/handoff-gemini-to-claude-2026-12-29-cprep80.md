# Handoff: Gemini to Claude — cprep80

Written 2026-12-29 by Gemini. Branch: `gemini/cprep80` (base `c520b9b`).

## Goal & Current Status

Implemented all 18 ROM-traced EWRAM / callback functions for panel mutators, panel collectors, random-panel pickers, and obstacle registry in `decomp/src/modern/core_panel_ewram_rom.c`.

Verified:
- `make modern-check` passes (0 warnings/errors).
- `make modern-test` passes (`modern-test: ALL PASSED`), covering all 18 functions including fixed RNG, empty/full lists, eviction, and call order/count.
- `make -B compare VERSION=rs` (`build/rs/bn4_rs.gba: OK`) and `make -B compare VERSION=bm` (`build/bm/bn4_bm.gba: OK`).

## Signature / Name Fixes vs. Auto-Scan

| RS | BM | Final Name & Signature | Fix / Notes |
|---|---|---|---|
| `0x0800F734` | `0x0800F734` | `u32 RomGbaBattlePickRandomPanelCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5, u32 *outCol, u32 *outRow, calls, ctx)` | Returns `(col, row)` in `(r0, r1)` via out-params (returns `col`); `svc #6` via `biosDivRem`. |
| `0x0800F83C` | `0x0800F83C` | `u32 RomGbaBattlePickRandomRelPatternCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5, u32 *outCol, u32 *outRow, calls, ctx)` | Added `rom, romSize` for `r4` pattern table; `svc #6` via `biosDivRem`; returns `col` (0 if none). |
| `0x08009FC4` | `0x08009FC4` | `u32 RomGbaPanelCollectMatchingExceptCb(const u8 *ewram, u32 r2, u32 r3, u32 r5, u8 *outBuf, u32 outCap, calls, ctx)` | Added missing `r2, r3, outBuf, outCap`; returns count in `r0`. |
| `0x0800A0A2` | `0x0800A0A2` | `u32 RomGbaPanelCollectExceptRowCb(u32 skipRow, u32 r2, u32 r3, u8 *outBuf, u32 outCap, calls, ctx)` | Replaced `ewram`/`r7` with `outBuf, outCap`; returns count in `r0`. |
| `0x0800A0D8` | `0x0800A0D8` | `u32 RomGbaPanelCollectColCb(u32 col, u32 r2, u32 r3, u8 *outBuf, u32 outCap, calls, ctx)` | Replaced `ewram`/`r7` with `outBuf, outCap`; returns count in `r0`. |
| `0x0800A10E` | `0x0800A10E` | `u32 RomGbaPanelCollectRowCb(u32 row, u32 r2, u32 r3, u8 *outBuf, u32 outCap, calls, ctx)` | Replaced `ewram`/`r7` with `outBuf, outCap`; returns count in `r0`. |
| `0x0800A244` | `0x0800A244` | `u32 RomGbaPanelCollectFrontlineOwnedCb(const u8 *ewram, u32 side, u32 r2, u32 r3, u8 *outBuf, u32 outCap, calls, ctx)` | Replaced `r7` with `outBuf, outCap`; returns count in `r0`. |
| `0x08009AEC` | `0x08009AEC` | `u32 RomGbaPanelCrackCb(u8 *ewram, u32 col, u32 row, calls, ctx)` | Added missing `col, row` (`r0, r1`); returns 1 or 0 in `r0`. |
| `0x08009BAC` | `0x08009BAC` | `u32 RomGbaPanelBreakFreeCb(u8 *ewram, u32 col, u32 row, calls, ctx)` | Added missing `col, row` (`r0, r1`); returns 1 or 0 in `r0`. |
| `0x08009C4C` | `0x08009C4C` | `u32 RomGbaPanelBreakOrCrackCb(u8 *ewram, u32 col, u32 row, calls, ctx)` | Added missing `col, row` (`r0, r1`); returns 1 or 0 in `r0`. |
| `0x08009E00` | `0x08009E00` | `void RomGbaPanelSetOwnerCb(u8 *ewram, u32 col, u32 row, u32 owner, calls, ctx)` | Calls `0x08009ADC` only when `[panel] != 0`. |
| `0x08009E38` | `0x08009E38` | `void RomGbaPanelBlinkSet(u8 *ewram, u32 col, u32 row, u32 r2, u32 r3)` | Writes `0x02037B36 + col + (row << 3)` and `+0x28`. |
| `0x08009E74` | `0x08009E74` | `void RomGbaPanelBlinkClearBit40(u8 *ewram, u32 col, u32 row)` | Clears bit 6 at `0x02037B36 + col + (row << 3)`. |
| `0x08009ECC` | `0x08009ECC` | `u32 RomGbaActorOnFloorCb(const u8 *ewram, u32 r5, calls, ctx)` | Returns `0x10` or `0` in `r0`. |
| `0x08009EE4` | `0x08009EE4` | `void RomGbaActorApplyPanelPatternCb(const u8 *ewram, u32 r5, calls, ctx)` | Renamed from `RomGbaSub08009EE4Cb`. |
| `0x08009EF6` | `0x08009EF6` | `void RomGbaPanelPatternCb(const u8 *rom, u32 romSize, u32 baseCol, u32 baseRow, u32 patIdx, u32 side, calls, ctx)` | Dropped unused `ewram`; reads `dat_080125B0`. |
| `0x0800B230` | `0x0800B230` | `void RomGbaObstacleRegistryAdd(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2)` | Evicts oldest obstacle (sets `[old+0x24] = 0`) when full. |
| `0x0800B272` | `0x0800B272` | `void RomGbaObstacleRegistryRemove(u8 *ewram, u32 slAddr, u32 r5)` | Clears matching slots among 6 entries at `[[sl+0x18]+0x68]`. |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_panel_ewram_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep80 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc80_*` helpers + `{ /* cprep80: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep80.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Ready for Claude to merge `gemini/cprep80` alongside cprep75-90.
