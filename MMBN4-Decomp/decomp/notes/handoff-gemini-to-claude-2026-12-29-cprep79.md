# Handoff: Gemini to Claude — cprep79

Written 2026-12-29 by Gemini. Branch: `gemini/cprep79` (base `c520b9b`).

## Goal & Current Status

Implemented all 19 ROM-traced EWRAM / callback functions for battle action, sprite-step, side helpers, and HUD dispatch in `decomp/src/modern/core_action_step_calls_rom.c`.

Verified:
- `make modern-check` passes (0 warnings/errors).
- `make modern-test` passes (`modern-test: ALL PASSED`), covering all 19 functions including call order, call count, and early-exit branches.
- `make -B compare VERSION=rs` (`build/rs/bn4_rs.gba: OK`) and `make -B compare VERSION=bm` (`build/bm/bn4_bm.gba: OK`).

## Signature / Name Fixes vs. Auto-Scan

| RS | BM | Final Name & Signature | Fix / Notes |
|---|---|---|---|
| `0x0800C9AC` | `0x0800C9AC` | `void RomGbaBattleSetAction(u8 *ewram, u32 r0, u32 r5)` | Leaves `r0 = 0`. |
| `0x0800C9BA` | `0x0800C9BA` | `void RomGbaBattleQueueAction7Cb(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r5, calls, ctx)` | Calls `0x0800C9AC(7, r5)`, `0x080EB1D8(r5)`. |
| `0x0800C9FC` | `0x0800C9FC` | `void RomGbaBattleChipAttackEndCb(u8 *ewram, u32 r5, calls, ctx)` | Leaves `r0 = 0`. Saves `r7 = [r5+0x58]+0x70` across calls. |
| `0x0800CA28` | `0x0800CA28` | `void RomGbaBattleAttackEndCb(u8 *ewram, u32 r5, u32 r7, calls, ctx)` | Leaves `r0 = 0`. |
| `0x0800D78A` | `0x0800D78A` | `void RomGbaNaviCustVarSet8(u8 *ewram, u32 slAddr, u32 off, u32 val)` | Renamed from `RomGbaSub0800D78A`; leaves `r0` unchanged. |
| `0x080143FC` | `0x080143FC` | `void RomGbaObjSpriteStepT1Cb(u8 *ewram, u32 r5, calls, ctx)` | Dropped unused `slAddr` (only callees read `sl`). |
| `0x08014446` | `0x08014446` | `void RomGbaObjSpriteStepT3Cb(u8 *ewram, u32 r5, calls, ctx)` | Dropped unused `slAddr`. Note: returns early (skipping `0x0800285C`) when `anim != prev`. |
| `0x080144FE` | `0x080144FE` | `void RomGbaObjSpriteStepActiveCb(u8 *ewram, u32 r5, calls, ctx)` | Renamed from `RomGbaSub080144FECb`; dropped unused `slAddr`. |
| `0x0800AB88` | `0x0800AB88` | `s32 RomGbaBattleActorFacingSign(const u8 *ewram, u32 r5)` | Renamed from `RomGbaSub0800AB88`; falls through to `0x0800AB8A`, returns `1 - 2*side` in `r0`. |
| `0x0800AB74` | `0x0800AB74` | `void RomGbaBattleActorSyncPanelFromWorldCb(u8 *ewram, u32 r5, calls, ctx)` | `0x0800AB20` returns `(col, row)` in `(r0, r1)` via out-params. |
| `0x0800B950` | `0x0800B950` | `u32 RomGbaNaviPaletteIndex(const u8 *ewram, const u8 *rom, u32 romSize, u32 r0, u32 r5)` | Added `rom, romSize` to read `dat_0800B9B1` and `dat_0800B9AC`; returns product in `r0`. |
| `0x08015B9E` | `0x08015B9E` | `void RomGbaBattleHudMaskedDispatchCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r0, calls, ctx)` | Renamed from `RomGbaSub08015B9ECb`; reads `dat_08015BC4`, passes `r5=0x020363F0` to `indirectFn`. |
| `0x08015E78` | `0x08015E78` | `void RomGbaBattleHudDirectDispatchCb(const u8 *rom, u32 romSize, u32 r0, calls, ctx)` | Renamed from `RomGbaSub08015E78Cb`; dropped unused `ewram`; reads `dat_08015E9C`, passes `r5=0x020363F0`. |
| `0x08022D8A` | `0x08022D8E` | `u32 RomGbaSideRecordGet(u32 side)` | Dropped unused `ewram`; returns `0x020374B0 + side * 0x1B0` in `r0`. |
| `0x080078EC` | `0x080078EC` | `u32 RomGbaPauseByte(const u8 *ewram, u32 slAddr)` | Returns `u8` in `r0`. |
| `0x08007C20` | `0x08007C20` | `u32 RomGbaBattleSideCanAppearCb(u32 side, calls, ctx)` | Added missing `side` (`r0`), dropped unused `ewram`/`slAddr`; returns 0 or 1 in `r0`. |
| `0x08007C3E` | `0x08007C3E` | `u32 RomGbaBattleSideCanActCb(const u8 *ewram, u32 side, calls, ctx)` | Dropped unused `slAddr`; returns 0 or 1 in `r0`. |
| `0x0800B7AC` | `0x0800B7AC` | `void RomGbaHandQueueAdvanceCb(u8 *ewram, u32 r5, calls, ctx)` | Leaves index in `r0`. |
| `0x0801466A` | `0x0801466A` | `void RomGbaBattlePausedBlinkCb(u8 *ewram, u32 slAddr, u32 r5, calls, ctx)` | Modifies bit 1 of `[r5]`. |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_action_step_calls_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep79 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc79_*` helpers + `{ /* cprep79: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep79.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Ready for Claude to merge `gemini/cprep79` alongside cprep75-90.
