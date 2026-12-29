# Handoff: Gemini to Claude — cprep66 (2026-12-28)

## Goal & Current Status
Implemented all **10 functions** for `cprep66` (scene-teardown leaves + `BN4_START_BATTLE`) in `decomp/src/modern/core_scene_leaf_rom.c` on branch `gemini/cprep66` (branched from `c520b9b`).

## Function Table
| RS Addr | BM Addr | C Function | Notes |
|---|---|---|---|
| `0x08048AE4` | `0x08048AEC` | `RomGbaClearSceneBuf48AE4Cb` | `ZeroFillByWord(0x02010B88, 8)` |
| `0x0802D094` | `0x0802D098` | `RomGbaClearSceneBuf2D094Cb` | `ZeroFillByWord(0x0200B138, 8)` |
| `0x0802D76C` | `0x0802D770` | `RomGbaClearSceneBuf2D76CCb` | `ZeroFillByWord(0x0200B220, 0x28)` + `[0x0200B228] = 0` |
| `0x08000284` | `0x08000284` | `RomGbaSetInterruptCallbackCb` | `REG_IME=0`, `[0x03002000+off]=fn`, `REG_IME=1` via IO/IWRAM callbacks |
| `0x08001E94` | `0x08001E94` | `RomGbaResetHBlankAndVBlankCallbacksCb` | `[0x0200ACF0/8]=0x08001FB5`, `[+4]=0x0300593D`, `SetInterruptCallback(0x0C, 0x0300593D)` |
| `0x08002028` | `0x08002028` | `RomGbaTileAnimClearAllCb` | `ZeroFillByWord(0x02009F50, 0x1B0)` |
| `0x08002554` | `0x08002554` | `RomGbaPaletteEffectClearFirst18Cb` | `ZeroFillByWord(0x0200A230, 0xD8)` |
| `0x0800264E` | `0x0800264E` | `RomGbaScreenEffectClearCb` | `ZeroFillByWord(0x0200AAC0, 0x50)` |
| `0x08001CB4` | `0x08001CB4` | `RomGbaSetMapBgPresetCb` | Signed `group < 0x80` table select (`dat_08029230` / `dat_08029248`), calls `SetBgPreset` |
| `0x08005490` | `0x08005490` | `RomGbaStartBattleCb` | Captures implicit `r4In` (`strb r4, [gs+0x0F]` before `r4=r1`), callback form for `0x08005AFC`/`0x08003516`/`0x080006D4`/`0x08000560` |

## Key Notes
- **`0x08005490` (`BN4_START_BATTLE`):** Note the quirk in the asm: `strb r4, [r5, #0xf]` executes *before* `adds r4, r1, #0`. `RomGbaStartBattleCb` takes `u8 r4In` explicitly so the hook can pass the caller's `r4` byte.
- **`0x08000284` (`SetInterruptCallback`):** Touches `REG_IME` (`0x04000208`) and IWRAM (`0x03002000 + offset`) exclusively through `RomGbaInterruptIoCalls`.

## Verification
All 4 checks run and pass: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
