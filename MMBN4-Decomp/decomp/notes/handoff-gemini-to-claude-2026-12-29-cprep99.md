# Handoff: Gemini to Claude — cprep99 (trade, shop and chip trader screens)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep99` (base `c520b9b`).

## Goal & Current Status

Implemented all 22 rows of cprep99 in `MMBN4-Decomp/decomp/src/modern/core_shop_trader_rom.c`, appended declarations to `modern_api.h` (`/* cprep99 */`..`/* end cprep99 */`), and added unit + call-order tests in `tests/test_modern.c` (0 deletions).

All 22 rows were checked against `HEAD` and `gemini/cprep66`..`gemini/cprep90`; none were duplicates.

## Verified vs Tentative

- **Verified**: All 22 functions traced directly against `asm/code_03.s`; `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.
- **Tentative**: PC port hook wiring for these functions (out of scope for this round).

## Signature Fixes & Register Notes

1. **`0x0803D5CC` / BM `0x0803D5D4` — `RomGbaTradeShowMessageCb`**: Takes `msgTableAddr` (RS `dat_0803D634`).
2. **`0x0803D63C` / BM `0x0803D644` — `RomGbaChipFolderReturnAllCb`**: Added `slAddr` (reads `[sl+0x50]` as `CopyByEightWords` dst). `sub_080192BC` returns both `r0` and `r3` (via `*outR3`), which are passed as `(r0, r1)` to `sub_080431CC`.
3. **`0x0803E1C8` / BM `0x0803E1D0` — `RomGbaListScrollOnKeyBCb`**: Fixed signature from handoff: `r7` is NOT an input (it is the return value of `sub_0803E1F4`), while `r3` (`scrollDir`) IS an input stored at `[r5+0x10]` when `[r5+0x18]` changes. Returns `1` (`r1=1`, Z=0) or `0` (`r1=0`, Z=1).
4. **`0x0803E4E4` / BM `0x0803E4EC` — `RomGbaShopScreenDrawFrameCb`**: Takes the 4 tilemap addresses (`bgAddr`, `panel1Addr`, `panel2Addr`, `panel3Addr`) as parameters for RS/BM portability; does not access `ewram`/`r5`.
5. **`0x0803E5F8` / BM `0x0803E600` — `RomGbaShopItemNameDrawCb`**: Takes `archiveAddr` (RS `dat_086E81A4`) and `fontAddr` (RS `dat_086C7C50`).
6. **`0x0803E834` / BM `0x0803E83C` — `RomGbaShopBlinkMarkerCb`**: Added `slAddr` (reads `[sl+0x24]`) and `markerTilemapAddr` (RS `dat_086DAC0C`).
7. **`0x0803E8E4` / BM `0x0803E8EC` — `RomGbaShopDrawHeaderTilesCb`**: Takes `rightHeaderAddr` (RS `dat_0803D994`) and `leftHeaderAddr` (RS `dat_0803D974`).
8. **`0x0803E920` / `0x0803E968` — `RomGbaShopShowMessageCb` / `RomGbaShopShowMessageAndMarkCb`**: Take `msgTableAddr` (RS `dat_0803E99C`).
9. **`0x0803F528` / BM `0x0803F530` — `RomGbaTraderScreenDrawBgCb`**: Takes `bgTilemapAddr` (RS `dat_086DB01C`).
10. **`0x0803F548` / BM `0x0803F550` — `RomGbaTraderCursorDrawCb`**: BIOS `svc #6` goes through `biosDiv(ctx, num, 2, &rem)`.
11. **`0x0803F570` / BM `0x0803F578` — `RomGbaTraderListCompactCb`**: Note asm keeps `adds r4, #2` outside the `0xFF` skip, so valid entries are written to their original slot index in `0x0201A000` (not compacted). Returns valid count in `r1`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_shop_trader_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `cprep99` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc99_*` helpers and `cprep99` test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep99.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep99` alongside cprep91-113 and wire PC port hooks as needed.
