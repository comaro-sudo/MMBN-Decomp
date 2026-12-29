# Handoff: Gemini to Claude — cprep85 (`core_map_engine_rom.c`)

Written 2026-12-29 by Gemini on branch `gemini/cprep85` (base `c520b9b`).

## Goal & Current Status

Implemented all 16 `code_02` map-engine functions in `decomp/src/modern/core_map_engine_rom.c`, declared them in `decomp/include/modern_api.h`, and added unit tests (including call-order and call-count checks for every composite) in `decomp/tests/test_modern.c`.

## Signature & Naming Fixes (asm vs. register scan)

| RS | BM | C Name | Return / Register Notes | Signature Fixes vs. Handoff |
|---|---|---|---|---|
| `0x08021A02` | `0x08021A06` | `RomGbaTilemap24CopyRect` | `void` (`r0=width`, `r1=height`, `r2=srcEnd`) | Added `rom, romSize` because `srcAddr` (`r2`) can point into ROM or EWRAM. |
| `0x08022DBC` | `0x08022DC0` | `RomGbaNaviWaitRollCb` | `u32` (`r0 = table[naviByte] + (rng & 7)`) | Dropped unused `ewram`; added `tableAddr` (`dat_08022DD8` RS / `+4` BM). |
| `0x08022DE8` | `0x08022DEC` | `RomGbaNaviActionTriggerCb` | `void` | Added missing `arg0` (`r0`), `arg1` (`r1`), `arg2` (`r2`) saved across `push {r0,r1,r2}`, plus `specialCbAddr` (`sub_080EF5D4` RS). |
| `0x08022FFA` | `0x08022FFE` | `RomGbaBattleSlotClear` | `u32` (`r0 = 0x02037A70 + slotIdx*0x10`) | Renamed `r0` -> `slotIdx`. |
| `0x08026144` | `0x08026148` | `RomGbaMapGfxSelectArea` | `void` (`r0=tilemapHdr`, `r1=0x02014000`) | Signed `s32 areaGroup` (`cmp r0, #0x80; bge`); parameterized 4 RS/BM ROM table addresses. |
| `0x080261BA` | `0x080261BE` | `RomGbaMapGfxLoadCb` | `void` | Added `rom, romSize` (reads tileset descriptor and mapEntry from ROM). |
| `0x08026234` | `0x08026238` | `RomGbaMapOverlayDecompCb` | `void` | Added `rom, romSize` (descriptor / sub-pointer can be in ROM or EWRAM). |
| `0x08026266` | `0x0802626A` | `RomGbaMapOverlayUploadCb` | `void` | Added `rom, romSize` (reads wordCount and tilemap header dimensions from ROM/EWRAM). |
| `0x0802678C` | `0x08026790` | `RomGbaMapCoordLoadCb` | `void` | Dropped unused `ewram`; signed `s32 areaGroup`; parameterized `coordTableRwAddr` / `coordTableNetAddr`. |
| `0x08026D98` | `0x08026D9C` | `RomGbaMapCoordApplyDelta` | `void` | Exact match (`dx`, `dy`). |
| `0x08027416` | `0x0802741A` | `RomGbaMapCoordCalcLocalPos` | `u32` (`r0 = 0x02010C00`) | Callers (`0x08027480` etc.) push `r0`; returns `0x02010C00u`. |
| `0x08027528` | `0x0802752C` | `RomGbaMapWarpCheckCb` | `u32` (`r0` from indirect handler, or `2`) | Parameterized `handlerTableAddr` (`dat_08027590` RS). |
| `0x080277F4` | `0x080277F8` | `RomGbaMapSpecialGetParam` | `u32` (`r0 = byte` or `0`) | Exact match. |
| `0x080293B4` | `0x080293B8` | `RomGbaMapWeatherDispatchCb` | `void` | Parameterized `rwTableAddr` (`dat_080293FC`) and `netTableAddr` (`dat_0802941C`). |
| `0x0802A338` | `0x0802A33C` | `RomGbaMapAreaChangeScriptCb` | `void` | Dropped unused `rom, romSize`; parameterized `scriptAAddr` (`dat_0809D328`) and `scriptBAddr` (`dat_0809D358`). |
| `0x0802DF2C` | `0x0802DF30` | `RomGbaMapEnterMenuModeCb` | `void` | Exact match. |

## Verification

- Verified: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
- Tentative: None.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_map_engine_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep85 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc85_*` helpers and `{ /* cprep85 */ }` block appended)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep85.md` (new)

## Immediate Next Steps

Merge `gemini/cprep85` when rebuilding `modern_api.h` and `test_modern.c`.
