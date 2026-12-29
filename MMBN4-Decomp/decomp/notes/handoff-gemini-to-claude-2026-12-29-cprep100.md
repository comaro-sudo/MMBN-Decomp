# Handoff: Gemini to Claude — cprep100 (menu input, folder counts, text reset)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep100` (base `c520b9b`).

## Goal & Current Status

Ported all 17 functions of cprep100 from `asm/code_03.s` into `MMBN4-Decomp/decomp/src/modern/core_menu_folder_rom.c` (18 exported C functions including the shared body `RomGbaFolderCountClassCb` plus `Class1Cb`/`Class2Cb` wrappers), appended declarations to `modern_api.h` (`/* cprep100 */`), and added unit tests with call-order/call-count checks to `tests/test_modern.c` (`ew100`).

Verified:
- Grep across `HEAD` and `gemini/cprep66`..`gemini/cprep90` confirmed 0 duplicates.
- All 17 functions traced line-by-line against `asm/code_03.s` and RS/BM ROM literals compared directly against `bn4_rs_us.gba` and `bn4_bm_us.gba`.
- `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm` all pass.

## Key Decisions & Constraints

- **Signature / asm fixes vs handoff**:
  - `0x08040134` (`RomGbaBoardScreenDrawBgCb`): does not read `ew`, `rom`, or `r5`; takes `(isBlueMoon, calls, ctx)` and passes RS/BM tilemap literals (`0x086DB4CC`/`0x086DAFC0` and `0x086D6E1C`/`0x086D6910`) to `IwramBgCopyTilemap1`.
  - `0x080411F8` (`RomGbaMenuBoardInputCb`): reads `slAddr` (`[[sl+4]+4]`). On Up (`0x40`), writes `[r5+3]=0`; on Down (`0x80`), asm does **not** write `[r5+3]`.
  - `0x0804129C` (`RomGbaMenuDrawTextRectH2Cb`): pure arg shuffle into `0x0805397C`; does not read `ew`/`rom`, takes `isBlueMoon` for font pointer (`0x086C7C50` RS / `0x086C7744` BM).
  - `0x080412F0` (`RomGbaMenuTextRefreshIfRowChangedCb`): **added missing `r0` parameter** — asm passes `r0` untouched through to `sub_08041304` (verified at caller `sub_0804155C` and callee `sub_08041304`).
  - `0x08041490` (`RomGbaMenuHasSelection`): returns Z flag (`1` when `[r5+0x28] == 0xFFFF`, else `0`).
  - `0x08042FE8` (`RomGbaHpClampToMaxCb`): takes `slAddr`; clamps HP when `testEventFlagHL(0x11, 0x7D) != 0` (asm `beq` skips on Z=1).
  - `0x080431E0` (`RomGbaChipPackHistoryRead`): asm computes `(r0 - r1) + (r1 << 1) + 4` (= `r0 + r1 + 4`) and loads `u16` from EWRAM; the load of `[0x020073D0]` into `r3` is dead/unused (copy-paste remnant from `0x080431CC`).
  - `0x08043268` / `0x080432A0` (`RomGbaFolderCountClassCb` + `Class1Cb`/`Class2Cb`): share one body parameterized by `targetClass` (1 or 2), taking `slAddr`.
  - `0x080434F4` (`RomGbaMenuDrawBannerCb`): does not read `ew`, `rom`, `r1`, or `r5`; takes `isBlueMoon` (`0x086C4C48` RS / `0x086C478C` BM).
  - `0x08043BFC` (`RomGbaHBlankWaveTableFillCb`): takes `isBlueMoon` for handler table (`0x08043C64` RS / `0x08043C6C` BM) and step table (`0x08043CB4` RS / `0x08043CBC` BM).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_menu_folder_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep100 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc100_*` helpers and `cprep100` block; 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep100.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

Ready for Claude to merge `gemini/cprep100` after `gemini/cprep66`..`90`.
