# Handoff: Gemini to Claude — cprep81

Written 2026-12-29 by Gemini. Branch: `gemini/cprep81` (base `c520b9b`).

## Goal & Current Status

Implemented all 17 ROM-traced EWRAM / callback functions for the battle pre-step composites and their collision/hazard callees in `decomp/src/modern/core_prestep_calls_rom.c`.

Verified:
- `make modern-check` passes (0 warnings/errors).
- `make modern-test` passes (`modern-test: ALL PASSED`), covering all 17 functions including early-exit conditions, call order, and call count.
- `make -B compare VERSION=rs` (`build/rs/bn4_rs.gba: OK`) and `make -B compare VERSION=bm` (`build/bm/bn4_bm.gba: OK`).

## Signature / Name Fixes vs. Auto-Scan

| RS | BM | Final Name & Signature | Fix / Notes |
|---|---|---|---|
| `0x080137BC` | `0x080137BC` | `void RomGbaPrestepCb(const u8 *ewram, u32 r5, calls, ctx)` | Dropped unused `slAddr`; up to 24 callee calls in asm order. |
| `0x0801393E` | `0x0801393E` | `void RomGbaStepBeginCb(const u8 *ewram, u32 r5, calls, ctx)` | Dropped unused `slAddr`; up to 12 callee calls in asm order. |
| `0x0801457E` | `0x0801457E` | `void RomGbaEffectPatternCb(const u8 *rom, u32 romSize, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5, u32 r7, calls, ctx)` | Added `rom, romSize, r0..r3`, dropped unused `ewram`; supports both `dat_080125B0` pattern mode and `dat_08012618` mask-grid mode. |
| `0x0801309E` | `0x0801309E` | `void RomGbaLavaPanelStepCb(u8 *ewram, u32 r5, calls, ctx)` | Dropped unused `slAddr`. |
| `0x08012DF8` | `0x08012DF8` | `void RomGbaBarrierStepAndAbsorbCb(u8 *ewram, u32 r5, calls, ctx)` | Dropped unused `slAddr`. |
| `0x08012FF2` | `0x08012FF2` | `void RomGbaBattlePoisonAndGrassStepCb(u8 *ewram, u32 slAddr, u32 r5, calls, ctx)` | Dropped unused `rom, romSize` (`_08013054` is literal bitmask `0x08000028`, not a ROM pointer). |
| `0x0800B08E` | `0x0800B08E` | `void RomGbaBattleCollCheckStunHitCb(u8 *ewram, u32 r5, calls, ctx)` | Matches asm. |
| `0x0800AC3A` | `0x0800AC3A` | `void RomGbaBattleSumHitSlotsHolyPanelCb(u8 *ewram, u32 r5, calls, ctx)` | Matches asm. |
| `0x0800B0CA` | `0x0800B0CA` | `u32 RomGbaBattleCollCheckOppositeFlagCb(const u8 *ewram, u32 slAddr, u32 r0, calls, ctx)` | Returns 0 or 1 in `r0`. |
| `0x0800B018` | `0x0800B018` | `void RomGbaBattleCollSetGuardTimerCb(u8 *ewram, u32 r0, u32 r5, calls, ctx)` | Calls `0x08012F82(8, r5)`. |
| `0x0800B026` | `0x0800B026` | `void RomGbaBattleCollClearGuardTimerCb(u8 *ewram, u32 r5, calls, ctx)` | Calls `0x08012F8C(8, r5)`. |
| `0x0800AFBC` | `0x0800AFBC` | `void RomGbaBattleCollSetCounterCb(u8 *ewram, u32 r0, u32 r5, calls, ctx)` | Dropped unused `slAddr`. |
| `0x0800BA66` | `0x0800BA66` | `void RomGbaBattleCounterWindowFramesCb(u32 r5, calls, ctx)` | Dropped unused `ewram` and `slAddr`. |
| `0x0800B1C0` | `0x0800B1C0` | `s32 RomGbaBattleResolveKnockback(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5, s32 *outDx, s32 *outDy, u32 *outExtra)` | Returns `(dx, dy, extra)` in `(r0, r1, r2)` via out-params (returns `dx`). |
| `0x08012EF6` | `0x08012EF6` | `u32 RomGbaStatusGetCollMask(const u8 *rom, u32 romSize, u32 r0, u32 r1)` | Dropped unused `ewram`; reads `dat_08012660`. |
| `0x080CDCE4` | `0x080CDCF0` | `s32 RomGbaBattleHitTakenCb(u8 *ewram, u32 r0, u32 r5, calls, ctx)` | Returns `-1`, `0`, or `1` in `r0`. |
| `0x08010560` | `0x08010560` | `void RomGbaBattleObjFreeAndDeleteCb(const u8 *ewram, u32 r5, calls, ctx)` | Renamed from `RomGbaSub08010560Cb`. |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_prestep_calls_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep81 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc81_*` helpers + `{ /* cprep81: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep81.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Ready for Claude to merge `gemini/cprep81` alongside cprep75-90.
