# Handoff: Gemini to Claude — cprep88 (`core_screen03b_rom.c`)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep88` (base `c520b9b`).

## Goal & Current Status

Implemented all 11 `code_03` link/tournament screen functions (`0x0803D344`–`0x0804131C`) in `decomp/src/modern/core_screen03b_rom.c`, declared them in `decomp/include/modern_api.h` (`/* cprep88 */`), and added unit tests + call-order/call-count checks in `decomp/tests/test_modern.c`.

### Verified
- All 11 functions traced directly against `asm/code_03.s` and verified with `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm`.

### Tentative
- None.

## Function Summary, Signature Fixes & Register Outputs

| RS | BM | C Name | Signature / Fix Notes | Return / Register Outputs |
|---|---|---|---|---|
| `0x0803D344` | `0x0803D34C` | `RomGbaLinkPacketGetValidatedBufCb` | Kept `(ewram, packetKind, r5, calls, ctx)`. | `r0`: validated EWRAM buffer addr (`0x02028000`/`0x02028800`/`0x0201D000`/`0x0201D010`) or `0xFF`. |
| `0x0803D4E4` | `0x0803D4EC` | `RomGbaLinkPacketWriteHeader` | Leaf `(ewram, field8, field6, field4)`. | Writes `"EW4B"` header at `0x0200B720`; asm leaves `0x42345745` in `r0`. |
| `0x0803E73C` | `0x0803E744` | `RomGbaLinkTradeScreenRefreshCb` | Dropped unused `r7` from proposed sig. | `void` (no caller reads `r0`). |
| `0x0803E884` | `0x0803E88C` | `RomGbaLinkTradeDrawLabelCb` | Dropped unused `ewram`/`rom`/`romSize`; takes RS/BM ROM table addresses (`emptyTableAddr`, `iconTableAddr`, `extraAddr`) as params. | `void` (tail result from `sub_0805397C`). |
| `0x0803F904` | `0x0803F90C` | `RomGbaLinkMsgOpenTourneyACb` | Dropped unused `rom`/`romSize`; takes RS/BM `defaultTableAddr`, `altTableAddr`. | `void`. |
| `0x08040518` | `0x08040520` | `RomGbaLinkMsgOpenTourneyBCb` | Identical logic to `0x0803F904`; takes RS/BM `defaultTableAddr`, `altTableAddr`. | `void`. |
| `0x080411DC` | `0x080411E4` | `RomGbaLinkCopyTourneyTilemapACb` | Dropped unused `ewram`/`rom`/`romSize`; takes RS/BM `tilemapSrcAddr`. | `void`. |
| `0x080412C0` | `0x080412C8` | `RomGbaLinkCopyTourneyTilemapBCb` | Dropped unused `ewram`/`rom`/`romSize`; takes RS/BM `tilemapSrcAddr`. | `void`. |
| `0x080412D8` | `0x080412E0` | `RomGbaLinkDrawCursorCb` | `drawCursor` callback returns updated `r2` stored to `[r5+0x0E]`. | `void`. |
| `0x08041304` | `0x0804130C` | `RomGbaLinkOpenMsgIfChangedCb` | Dropped unused `slAddr` from proposed sig. | `void`. |
| `0x0804131C` | `0x08041324` | `RomGbaLinkPoll4PlayerReadyCb` | Kept `(ewram, r5, calls, ctx)`. | Returns `r6` (`0` => Z=1 ready, `0xFF` => Z=0 not ready; asm ends with `tst r6, r6`). |

## Modified & Relevant Files
- `MMBN4-Decomp/decomp/src/modern/core_screen03b_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep88 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc88_*` and `{ /* cprep88 */ }`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep88.md` (new)

## Open Issues / Blockers
- None.

## Immediate Next Steps
- Merge `gemini/cprep88` after `cprep66`–`cprep74` and hook the 11 functions in the PC port.
