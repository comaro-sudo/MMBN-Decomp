# Handoff: Gemini to Claude — cprep89 (`core_screen03c_rom.c`)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep89` (base `c520b9b`).

## Goal & Current Status

Implemented all 13 `code_03` NaviCust, link, mail-list, and text-window functions (`0x08045068`–`0x0804E678`) in `decomp/src/modern/core_screen03c_rom.c`, declared them in `decomp/include/modern_api.h` (`/* cprep89 */`), and added unit tests + call-order/call-count checks in `decomp/tests/test_modern.c`.

### Verified
- All 13 functions traced directly against `asm/code_03.s` and verified with `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm`.

### Tentative
- None.

## Function Summary, Signature Fixes & Register Outputs

| RS | BM | C Name | Signature / Fix Notes | Return / Register Outputs |
|---|---|---|---|---|
| `0x08045068` | `0x08045070` | `RomGbaNaviCustHpTierGetCb` | Converted to callback form for BIOS `svc #6` (`biosDiv`); embedded 12-byte constant tables `dat_08045094`/`dat_080450A0` (identical in RS/BM). | `r0`: tier byte (`0..3`). |
| `0x08046DDC` | `0x08046DE4` | `RomGbaNaviCustDrawGridTilesCb` | Takes RS/BM `baseTableAddr` (`dat_08046E64`), `plusTableAddr` (`dat_08046E80`), initial `r7Init` (preserved across empty cells as in asm), and `iwramWrite16` callback for `0x03002B30+`. | `void`. |
| `0x08048034` | `0x0804803C` | `RomGbaLinkOpenCustomDialogueCb` | Dropped unused `ewram`/`slAddr`. | `void`. |
| `0x080480F8` | `0x08048100` | `RomGbaLinkInputMaskCopy` | Leaf `(ewram, slAddr, mask, r5)`. | `void` (asm preserves `r0..r3`). |
| `0x080481A8` | `0x080481B0` | `RomGbaLinkStateSetParams` | Leaf `(ewram, param1C, param0A, param0E)`. | `void`. |
| `0x080481B8` | `0x080481C0` | `RomGbaLinkStateInitSession` | Leaf `(ewram, transferSize, profileIdx, modeByte3, modeByte2)`; embeds the 5 EWRAM profile entries from `dat_08048158` (identical in RS/BM). | `void`. |
| `0x08048268` | `0x08048270` | `RomGbaLinkIsBusyCb` | Kept `(ewram, calls, ctx)`. | `r0`: `0` (idle) or `1` (busy). |
| `0x0804A234` | `0x0804A23C` | `RomGbaMailListRenderCb` | Added live `r5` parameter missed by register scan; all 13 callees routed through `RomGbaMailListRenderCalls` in asm order. | `void`. |
| `0x0804E06C` | `0x0804E074` | `RomGbaDialogueDecompressArchivesCb` | Dropped unused `ewram`/`slAddr`. | `void`. |
| `0x0804E0B0` | `0x0804E0B8` | `RomGbaDialogueOpenWithIconsCb` | Added live `tableAddr` (`r0`), `msgId` (`r1`), and RS/BM `srcHalfwordsAddr` (`dat_0804E0CC`) parameters. | `void`. |
| `0x0804E610` | `0x0804E618` | `RomGbaTextWindowSelectScriptCb` | Added `rom`/`romSize` so `[r5+0x30]` can point to either EWRAM or ROM. | Returns computed script pointer (asm `r4`). |
| `0x0804E66C` | `0x0804E674` | `RomGbaTextWindowClearFlags` | Leaf `(ewram, mask, r5)`. | `void`. |
| `0x0804E678` | `0x0804E680` | `RomGbaTextWindowTestFlags` | Leaf `(ewram, mask, r5)`. | `r0`: `mask & [r5+0x3E]` (sets Z flag). |

## Modified & Relevant Files
- `MMBN4-Decomp/decomp/src/modern/core_screen03c_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep89 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc89_*` and `{ /* cprep89 */ }`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep89.md` (new)

## Open Issues / Blockers
- None.

## Immediate Next Steps
- Merge `gemini/cprep89` after `cprep66`–`cprep74` and hook the 13 functions in the PC port.
