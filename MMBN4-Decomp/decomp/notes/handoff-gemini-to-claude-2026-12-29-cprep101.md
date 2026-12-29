# Handoff: Gemini to Claude — cprep101 (NaviCust map tests, shop and pack lists, text drawing)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep101` (base `c520b9b`).

## Goal & Current Status

Ported all 26 functions of cprep101 from `asm/code_03.s` and `asm/code_04.s` into `MMBN4-Decomp/decomp/src/modern/core_navicust_list_rom.c`, appended declarations to `modern_api.h` (`/* cprep101 */`), and added unit tests with call-order/call-count checks to `tests/test_modern.c` (`ew101`).

Verified:
- Grep across `HEAD` and `gemini/cprep66`..`gemini/cprep90` confirmed 0 duplicates.
- All 26 functions traced line-by-line against `asm/code_03.s` and `asm/code_04.s`, and RS/BM ROM literals compared directly against `bn4_rs_us.gba` and `bn4_bm_us.gba`.
- `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm` all pass.

## Key Decisions & Constraints

- **Signature / asm fixes vs handoff**:
  - `0x08047000` (`RomGbaNaviCustMemMapByte`): calls existing `RomNaviCustRotateShape5x5` from `core_navicust_rom.c`, taking `isBlueMoon` for `BN4_NAVICUST_PROGRAMS` (`0x0804563C` RS / `0x08045644` BM), returning `0x0200A5E0`.
  - `0x08047216` (`RomGbaNaviCustOverlapTestCb`): **fixed coordinate registers** — asm reads `x` from input `r2` (`[sp,#8]`) and `y` from input `r3` (`[sp,#0xC]`), not `r1`/`r2`; takes `slAddr` for `[sl+0x5C]`.
  - `0x08048130` (`RomGbaKeyTestByTable`): `r0` (`byteOff`) is a byte offset into the u16 table (`ldrh r0, [r2, r0]`), not an element index; returns `mask & val` (0 iff Z=1).
  - `0x080487F0` / `0x08048818` (`RomGbaSaveCopyCheckCountA/B`): note asm quirk where `r1 > 5` skips `ldrb r2, [r5, #0xe]` and compares against caller's `r2`; C loads both `[r5+0xC]` and `[r5+0xE]` safely.
  - `0x080494FC` (`RomGbaLinkListTickCb`): takes `slAddr` (`[sl+0x1C]+7`).
  - `0x08049A9C` (`RomGbaMenuTilesCopyStaticCb`): takes `slAddr` (`[sl+0x28]+0x180`) and `isBlueMoon` (`0x08048F8C` RS / `0x08048F94` BM).
  - `0x08049AB8` (`RomGbaMenuPaletteCopyCb`): takes `isBlueMoon` (`0x086FA78C` RS / `0x086FA280` BM).
  - `0x0804A418` (`RomGbaScrambledValueCompare`): returns `1` when decoded `[r5+0x30] == r0` (Z=1), else `0`.
  - `0x0804A438` (`RomGbaShopTryPurchaseCb`): takes `isBlueMoon` for `BN4_SHOP_STOCK_INIT` (`0x0804ADA0` RS / `0x0804ADA8` BM); returns `0` on success (Z=1), `1` on refusal (Z=0).
  - `0x0804A870` (`RomGbaShopEntryDrawCb`): **added missing `r2` and `slAddr` parameters** — asm pushes `r2` before `0x0804ACF4` and tests `r2 == 0` for colour `0x11`, and writes returned `r1` to `[[sl+0x38]+4]`.
  - `0x0804DB6C` (`RomGbaWeightedPickCb`): BIOS `svc #6` routed through `swiDivMod` callback.
  - `0x08053B74` (`RomGbaTextDrawGlyphShifted`): loops `0xB` down to `0` (**12 rows**, not 11) and uses `arm_shl32`/`arm_shr32` helpers so shifts `>= 32` yield `0` matching ARM7TDMI without C UB.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navicust_list_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep101 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc101_*` helpers and `cprep101` block; 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep101.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

Ready for Claude to merge `gemini/cprep101` after `gemini/cprep66`..`90`.
