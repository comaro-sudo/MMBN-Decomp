# Handoff: Gemini to Claude — cprep86 (`core_screen02_rom.c`)

Written 2026-12-29 by Gemini on branch `gemini/cprep86` (base `c520b9b`).

## Goal & Current Status

Implemented all 14 `code_02`/`code_03` screen helper functions in `decomp/src/modern/core_screen02_rom.c`, declared them in `decomp/include/modern_api.h`, and added unit tests (including call-order and call-count checks for every function) in `decomp/tests/test_modern.c`.

## Signature & Naming Fixes (asm vs. register scan)

| RS | BM | C Name | Return / Register Notes | Signature Fixes vs. Handoff |
|---|---|---|---|---|
| `0x0802F714` | `0x0802F718` | `RomGbaMenuThemeGetAssetCb` | `u32` (`r0 = assetPtr`) | Parameterized RS/BM tables `assetTableAddr` (`dat_0802F774`), `colorTableAAddr` (`dat_0802F98C`), `colorTableBAddr` (`dat_0802F974`). |
| `0x08031710` | `0x08031714` | `RomGbaMenuSpriteSpawnListCb` | `void` | Added `rom, romSize` because `listAddr` (`r0`) can point into ROM or EWRAM. |
| `0x0803172C` | `0x08031730` | `RomGbaObjVramZeroFillCb` | `void` | Dropped unused `ewram`. |
| `0x0803173C` | `0x08031740` | `RomGbaMenuPlaySfx11BCb` | `void` | Dropped unused `ewram` and bogus `r2` from register scan. |
| `0x08032468` | `0x0803246C` | `RomGbaMenuDrawHpBoxCb` | `void` | Dropped unused `rom, romSize`; parameterized RS/BM ROM pointers (`frameTilemapAddr`, `slashNormalAddr`, `slashLowAddr`) and `scratchBufAddr` (16-byte `sp` buffer). |
| `0x08032730` | `0x08032734` | `RomGbaMenuSpawnTabSpriteCb` | `void` | Exact match (`arg0`, `r5`). Note `r7=0; subs r7,#1; bge` runs once. |
| `0x08033EC4` | `0x08033EC8` | `RomGbaMenuDrawDescBoxBg3Cb` | `void` | Dropped unused `ewram, rom, romSize`; parameterized `tilemapAddr` (`dat_086D7A24` RS). |
| `0x08034258` | `0x0803425C` | `RomGbaMenuDrawPanelACb` | `void` | Dropped unused `rom, romSize`; parameterized `tilemapAddr` (`dat_08032F98` RS). |
| `0x08034390` | `0x08034394` | `RomGbaMenuDrawPanelBCb` | `void` | Dropped unused `rom, romSize`; parameterized `tilemapAddr` (`dat_08033048` RS). |
| `0x0803440C` | `0x08034410` | `RomGbaMenuDrawPanelCCb` | `void` | Dropped unused `rom, romSize`; parameterized `tilemapAddr` (`dat_080330CC` RS). |
| `0x0803442C` | `0x08034430` | `RomGbaMenuRenderVisibleLabelsCb` | `void` | Dropped unused `rom, romSize`; parameterized `textArchiveAddr` (`dat_086E7FC8` RS). |
| `0x080347E0` | `0x080347E4` | `RomGbaMenuOpenAreaDialogWrapperCb` | `void` | Dropped unused `ewram`. |
| `0x08034878` | `0x0803487C` | `RomGbaMenuOpenAreaDialogCb` | `void` | Parameterized `archiveAAddr` (`dat_086DEFFC`) and `archiveBAddr` (`dat_086E16BC`). |
| `0x08035848` | `0x08035850` | `RomGbaMenuLoadThemePaletteAndInitCb` | `void` | Dropped unused `ewram` and `slAddr` (passed through `ctx` to `0x08035894`). |

## Verification

- Verified: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
- Tentative: None.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_screen02_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep86 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc86_*` helpers and `{ /* cprep86 */ }` block appended)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep86.md` (new)

## Immediate Next Steps

Merge `gemini/cprep86` when rebuilding `modern_api.h` and `test_modern.c`.
