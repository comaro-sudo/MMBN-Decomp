# Handoff: Gemini to Claude — cprep73 (2026-12-28)

## Goal & Current Status
Implemented all **32 functions** (plus the 2 `_Raw` entries `0x08002C9E` and `0x08002D8C`) for `cprep73` (sprite-object API + `ObjectKind0_Delete`/`ObjectKind2_Delete` callback forms) in `decomp/src/modern/core_sprite_api_rom.c` on branch `gemini/cprep73` (branched from `c520b9b`).

## Key Notes
- IWRAM trampolines (`0x0800282C`, `0x0800285C`, `0x0800286E`) were skipped as requested.
- `0x0800295C` (`SpriteCopyPaletteToShadow`) writes to IWRAM (`0x03002640 + palSlot*0x20`) and calls `0x03005AC9` via `RomGbaSpriteCopyPalCalls`.
- `0x08002908`/`0x0800290C`, `0x08002C90`/`0x08002C9E`, and `0x08002D80`/`0x08002D8C` share single bodies with separate entry points.
- `0x0800390E` (`ObjectKind0_Delete`, mask word `0x0200A5FC`) and `0x0800427A` (`ObjectKind2_Delete`, mask word `0x020015D0`) both take `spriteObjFreeAffine` as a callback.

## Verification
All 4 checks run and pass: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
