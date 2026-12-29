# Handoff: Gemini to Claude — cprep83 (`core_tick_leaf_ewram_rom.c`)

Date: 2026-12-29. Branch: `gemini/cprep83` (based on `c520b9b`).

## Goal & Current Status

- Implemented all 21 EWRAM/callback ROM-traced functions for overlay/screen-effect ticks, cutscene camera readers/easing, battle records, mystery data, encounter reward row, completion stars, and sprite sub-OAM mask in `decomp/src/modern/core_tick_leaf_ewram_rom.c`.
- Added declarations and callback structs under `/* cprep83 */ ... /* end cprep83 */` at the end of `decomp/include/modern_api.h` (avoided colliding with `gemini/cprep67`'s `RomGbaScreenFxCalls`).
- Added unit tests (including RS/BM completion stars and call-order/count checks) in `decomp/tests/test_modern.c`.
- **Verified**: `make modern-check`, `make modern-test` (`ALL PASSED`), `make -B compare VERSION=rs` (`OK`), `make -B compare VERSION=bm` (`OK`).

## Signature & Naming Fixes (Asm vs Proposed Table)

- `0x0800265A / 0x0800265A` `RomGbaScreenFxUpdateCb`: uses `RomGbaScreenFxUpdateCalls` (avoids collision with `RomGbaScreenFxCalls` in `cprep67`); passes `r5 = 0x0200AAC0` to `indirectFn`.
- `0x0800389E / 0x0800389E` `RomGbaOverlayTaskUpdateCb`: added `const u8 *rom, u32 romSize` to read `dat_0800377C` row pointer; passes `(target, r5=0x020004D0, r7=rowAddr)`.
- `0x08005B54 / 0x08005B54` `RomGbaScreenFadeClearChannelCb`: converted from leaf to callback form because it branches to `0x08005B5E` which calls `sub_08005BB4(0, 0x0200A7A0)` and `sub_08000938(0x0200A7A0, 0x20)`.
- `0x0802C0F0..0x0802C124` (`BM +4`) `RomGbaCsCamRead{U8,U16,S16,U32}`: added `const u8 *rom, u32 romSize` so scripts in either EWRAM or ROM can be read byte-wise unaligned; returns value in `r0`.
- `0x0802BFA2 / 0x0802BFA6` `RomGbaCutsceneCamEaseDelta`: dropped unused `ewram`; pure arithmetic on `s32 delta` (asm returns result in `r3`), delegates to `RomCutsceneCamEaseDelta`.
- `0x080078D8` `RomGbaBattlePauseSet`: leaves `r0 = 1`.
- `0x08007EEC` `RomGbaBattleGetModeFlags`: delegates to `RomBattleGetModeFlags`.
- `0x080083E8` `RomGbaBattleFindBossIndex`: dropped unused `rom/romSize`, delegates to `RomBattleFindBossIndex`.
- `0x080084DC` `RomGbaBattleEval3RoundMatch`: delegates to `RomBattleEval3RoundMatch`.
- `0x0800B990` `RomGbaNaviPaletteBaseStepCb`: dropped unused `ewram`; calls `sub_0800D7CA(r5, 0x23)` and indexes `dat_0800B9B1` (with `RomNaviGetPaletteNumber` fallback).
- `0x0800BD48` `RomGbaBattleLoadFormLoadoutCb`: calls `sub_0800D7CA` once for `form != 0` (loads 4-byte row from `dat_080184F0`) or 4 times (`0x24`, `9`, `0x0A`, `0x0C`) for `form == 0`.
- `0x080ADF5C / 0x080ADF68` `RomGbaMysteryDataContentByteOffsetCb`: dropped unused `ewram`/`slAddr`; returns `tableBaseAddr + min(playthrough, 2) * 68` when `kind == 5`, else `tableBaseAddr`.
- `0x080F5EC4 / 0x080F5ED0` `RomGbaRewardRowForEncounterCb`: dropped unused `ewram`/`slAddr`; calls `0x080083E8`, `0x0800F5A6(0)`, `0x0800802A(0,1)`, `0x0800802A(0,2)` in asm order.
- `0x08000D28` `RomGbaGetCompletionStarsCb`: dropped unused `ewram`/`slAddr`/`rom`/`romSize`, added `u8 isBlueMoon` (for `dat_08000DB4` RS `0x17..0x1C` vs BM `0x1D..0x22`) and `u32 *outMask` (asm returns count in `r0`, bitmask in `r1`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_tick_leaf_ewram_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep83 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc83_*` helpers and `{ /* cprep83 */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep83.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep83` into integration branch and hooks these functions in `ports/pc/`.
