# Handoff: Gemini to Claude — cprep71 (2026-12-28)

## Goal & Current Status
Implemented all **10 functions** (plus `0x0801913E` `ChipPackAdd` discovered immediately after `0x08019130`) for `cprep71` in `decomp/src/modern/core_item_gate_rom.c` on branch `gemini/cprep71` (branched from `c520b9b`).

## Important Asm Discovery (`0x08019130` vs `0x0801913E`)
In `asm/code_01.s:15542`, `sub_08019130` is a 5-instruction leaf (`push {lr}; lsrs r1, r0, #9; ldr r2, _0801913C; ands r0, r2; pop {pc}`). The literal `.word 0xB51001FF` at `0x0801913C` overlaps with the entry point of `ChipPackAdd` at **`0x0801913E`** (`0xB510` = `push {r4, lr}`), which is where the 5 calls (`WriteChipKey`, `SetEventFlag`, `0x080192BC`, `0x080191AA`, `0x080431CC`) actually live. Both are provided:
- `0x08019130` -> `RomGbaUnpackFolderEntry` (leaf)
- `0x0801913E` -> `RomGbaChipPackAddCb` (callback form)

## Function Table
| RS Addr | BM Addr | C Function | Notes |
|---|---|---|---|
| `0x080063C8` | `0x080063C8` | `RomGbaChipGate` | `isBlueMoon` selects XOR key `0x47` (BM) vs `0x64` (RS); returns `chipId` + `*outMatch=1` (Z=1) on match, else `1` + `*outMatch=0` |
| `0x08006380` | `0x08006380` | `RomGbaWriteItemKey` | `isBlueMoon` selects XOR key `0x71` (BM) vs `0x2C` (RS) |
| `0x08006394` | `0x08006394` | `RomGbaItemGate` | `isBlueMoon` selects XOR key `0x71` (BM) vs `0x2C` (RS); returns `itemId` + `*outMatch=1` (Z=1) on match, else `1` + `*outMatch=0` |
| `0x080063E8` | `0x080063E8` | `RomGbaChipCodeGateCb` | Returns `0` (Z=1) on pass, `1` (Z=0) on fail; handles `code == 0xFF` path |
| `0x08019130` | `0x08019130` | `RomGbaUnpackFolderEntry` | Leaf; `r0 = packed & 0xB51001FF`, `*outCode = packed >> 9` |
| `0x0801913E` | `0x0801913E` | `RomGbaChipPackAdd71Cb` | 5 callbacks in asm order; returns `0/1/2` (named `*71Cb` to avoid colliding with cprep63's `RomGbaChipPackAddCalls`) |
| `0x08019214` | `0x08019214` | `RomGbaChipPackCountCb` | Checks `0x080063E8`, reads `[slotAddr]` |
| `0x0801922C` | `0x0801922C` | `RomGbaChipPackCountByIdCb` | Checks `0x080063C8`, sums 4 code bytes at `[[sl+0x50] + chipId*12]` |
| `0x0802D42C` | `0x0802D430` | `RomGbaInventoryAddItemCb` | Cap `0xFF` / `[inv+0xA5]` (`0xB0..0xB5`) / `9` (`>=0xC0`); returns `0/1/2` |
| `0x0802D4A8` | `0x0802D4AC` | `RomGbaInventoryGetItemCb` | Checks `0x08006394`, reads `[[sl+0x54] + itemId]` |
| `0x0802D570` | `0x0802D574` | `RomGbaInventoryRecalcMemory` | Leaf; stores `[inv+0xA2] + 2*[inv+0xA3] + 3*[inv+0xA4]` to `[gs+0x18]` |

## Verification
All 4 checks run and pass: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
