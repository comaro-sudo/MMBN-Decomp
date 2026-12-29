# Handoff: Gemini to Claude — cprep98 (link and trade helpers)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep98` (base `c520b9b`).

## Goal & Current Status

Implemented all 18 rows of cprep98 in `MMBN4-Decomp/decomp/src/modern/core_link_trade_rom.c`, appended declarations to `modern_api.h` (`/* cprep98 */`..`/* end cprep98 */`), and added unit + call-order tests in `tests/test_modern.c` (0 deletions).

All 18 rows were checked against `HEAD` and `gemini/cprep66`..`gemini/cprep90`; none were duplicates.

## Verified vs Tentative

- **Verified**: All 18 functions traced directly against `asm/code_03.s`; `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.
- **Tentative**: PC port hook wiring for these functions (out of scope for this round).

## Signature Fixes & Register Notes

1. **`0x0803A894` / BM `0x0803A89C` — `RomGbaMenuYesNoInputCb`**: Added `slAddr` (reads `[sl+4]`), removed `r7` (clobbered by `[sl+4]`), kept `r8Val` (`r0` input saved in `r8` for `sub_080389CC`). Returns `1`, `2`, or `0` in `r0`.
2. **`0x0803A9D4` / BM `0x0803A9DC` — `RomGbaMenuDrawTextRectCb`**: Does not access `ewram`/`rom` directly; takes `fontAddr` (RS `dat_086C7C50`) for RS/BM portability.
3. **`0x0803AA6C` / BM `0x0803AA74` — `RomGbaRewardPickRandomCb`**: Returns `r0` directly and `r1` via `u32 *outR1`; BIOS `svc #6` remainder goes through `biosDivRem`. Takes `moduliTableAddr` (RS `dat_0803AA98`) and `idTableAddr` (RS `dat_0803AAA4`).
4. **`0x0803B234` / BM `0x0803B23C` — `RomGbaLinkTradeStartSessionCb`**: Added `rom, romSize, modeTableAddr` (RS `dat_0803B270`).
5. **`0x0803B304` / BM `0x0803B30C` — `RomGbaLinkTradeAbortSessionCb`**: Added `slAddr` (reads `r5 = [sl+0x34]`).
6. **`0x0803B844` / BM `0x0803B84C` — `RomGbaLinkPacketBuild`**: Leaf. Note ARM7TDMI hardware quirk in asm: `adds r6, #2` makes `r6 = 0x0200A3D2`, and subsequent `str` at `[r6, #0x44/+0x20/+0x24]` silently word-aligns down to `0x0200A3D0 + 0x44/+0x20/+0x24` (`0x0200A414`, `0x0200A3F0`, `0x0200A3F4`). C writes to those exact word-aligned addresses.
7. **`0x0803BA9C` / BM `0x0803BAA4` — `RomGbaLinkPlayerDataOffsetCb`**: Does not access `ewram` directly; returns `base + (slot - 1) * 2` or `base` in `r0`.
8. **`0x0803BE50` / BM `0x0803BE58` — `RomGbaLinkScreenDrawBgCb`**: Takes `bgTilemapAddr` (RS `dat_086D975C`); does not access `ewram`/`r5`.
9. **`0x0803CFBC` / BM `0x0803CFC4` — `RomGbaTradeSelectionMarksCb`**: Takes `mark1Addr` (RS `dat_0803C5F0`) and `mark2Addr` (RS `dat_0803C610`).
10. **`0x0803D004` / BM `0x0803D00C` — `RomGbaTradeHighlightClearCb`**: Does not access `ewram`/`r5`.
11. **`0x0803D2A8` / BM `0x0803D2B0` — `RomGbaTradeBlinkMarkerCb`**: Added `slAddr` (reads `[sl+0x24]`) and `markerTilemapAddr` (RS `dat_086DAC0C`).
12. **`0x0803D2F4` / BM `0x0803D2FC` — `RomGbaTradeEntryStateCb`**: Added `slot` (`r0` passed straight to `sub_0803D344`). Returns `0`, `1`, or `2` in `r0`.
13. **`0x0803D384` / BM `0x0803D38C` — `RomGbaSaveSlotValidateCb`**: Added `r5` (writes `[r5+0x54]`), `ptrTableAddr` (RS `dat_0803D4AC`), `verTableAddr` (RS `dat_0803D4D4`). Returns valid copy pointer or `0xFF` in `r0`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_link_trade_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `cprep98` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc98_*` helpers and `cprep98` test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep98.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep98` alongside cprep91-113 and wire PC port hooks as needed.
