# Handoff: Gemini to Claude — cprep87 (`core_screen03a_rom.c`)

Written 2026-12-29 by Gemini on branch `gemini/cprep87` (base `c520b9b`).

## Goal & Current Status

Implemented all 14 `code_03` screen functions (`0x08037BC4..0x0803B3E0`) in `decomp/src/modern/core_screen03a_rom.c`, declared them in `decomp/include/modern_api.h`, and added unit tests (including call-order and call-count checks for every composite) in `decomp/tests/test_modern.c`.

## Signature & Naming Fixes (asm vs. register scan)

| RS | BM | C Name | Return / Register Notes | Signature Fixes vs. Handoff |
|---|---|---|---|---|
| `0x08037BC4` | `0x08037BCC` | `RomGbaPackGetAltPalette` | `u32` (loaded into `r4`; `r0` preserved) | Dropped unused `ewram` and dead `r7` (`ldrb r4,[r7,#4]` is immediately overwritten by `ldrb r4,[r0,#1]`); parameterized `tableAddr` (`dat_08037BE0`). |
| `0x08037CBC` | `0x08037CC4` | `RomGbaPackRedrawRightPaneCb` | `void` (exits via `_08037D86`) | Dropped unused `slAddr` and `r4`; parameterized `iconTmplAddr` (`dat_08036DD4`). |
| `0x08037FEC` | `0x08037FF4` | `RomGbaPackRenderChipNamesCb` | `void` | Added `rom, romSize` and RS/BM bank table params (`chipNameBankTableAddr` = `dat_08038138`, `blankNameBankTableAddr` = `dat_08038144`). Verified `sub_08038150` advances `r2,r3` by `0x10` so loop stride is `0x20`. |
| `0x08038184` | `0x0803818C` | `RomGbaPackBlitNameColumnCb` | `void` | Added missing `x` (`r0`) and `y` (`r1`) passed through to `0x08001E18`/`0x08001DFC`. |
| `0x08038340` | `0x08038348` | `RomGbaPackFrameUpdateCb` | `void` | Exact match (`r5`). |
| `0x080384E0` | `0x080384E8` | `RomGbaMenuDrawCursorSpriteCb` | `u32` (updated `r2` frame counter) | Parameterized `animTableAddr` (`dat_08038588`); returns updated `r2`. |
| `0x080385FC` | `0x08038604` | `RomGbaMenuDrawScrollbarThumbCb` | `void` | Dropped unused `ewram`; added missing `x` (`r0`), `baseY` (`r1`), `trackLen` (`r3`) saved across `push {r0,r1,r3}`; routed `svc #6` through `biosDiv` callback. |
| `0x080389CC` | `0x080389D4` | `RomGbaMenuListScrollInputCb` | `u32` (`r7`: `0xFF` if changed, `0` otherwise) | Exact match (`inputMask, visibleCount, wrapFlag, r5, fieldOff`). |
| `0x0803A844` | `0x0803A84C` | `RomGbaSubmenuDrawBg1AndBg2Cb` | `void` | Dropped unused `ewram, rom, romSize`; parameterized `bg1TilemapAddr`, `bg2TilemapAddr`. |
| `0x0803A878` | `0x0803A880` | `RomGbaSubmenuDrawDescBoxBg3Cb` | `void` | Dropped unused `ewram, rom, romSize`; parameterized `tilemapAddr`. |
| `0x0803A8F8` | `0x0803A900` | `RomGbaSubmenuDrawStatusPanelsCb` | `void` | Dropped unused `rom, romSize`; parameterized `topTilemapAddr`, `botTilemapAddr`. |
| `0x0803A9F8` | `0x0803AA00` | `RomGbaSubmenuUpdateDialogIfChangedCb` | `void` | Exact match (`slAddr, msgIdx, r5`). |
| `0x0803B10C` | `0x0803B114` | `RomGbaCommMenuInitSessionCb` | `void` | Parameterized `modeTableAddr` (`dat_0803B148`). |
| `0x0803B3E0` | `0x0803B3E8` | `RomGbaCommMenuPollConnectCb` | `u32` (`r0` = status from `[r5 + 0x44]`) | Exact match (`r5`). |

## Verification

- Verified: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
- Tentative: None.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_screen03a_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep87 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc87_*` helpers and `{ /* cprep87 */ }` block appended)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep87.md` (new)

## Immediate Next Steps

Merge `gemini/cprep87` when rebuilding `modern_api.h` and `test_modern.c`.
