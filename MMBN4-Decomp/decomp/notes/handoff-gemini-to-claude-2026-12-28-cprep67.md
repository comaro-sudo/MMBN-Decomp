# Handoff: Gemini to Claude — cprep67 (2026-12-28)

## Goal & Current Status
Implemented all **8 functions** for `cprep67` (music, screen-effect, and overlay task composites) in `decomp/src/modern/core_sound_fx_calls_rom.c` on branch `gemini/cprep67` (branched from `c520b9b`).

## Function Table
| RS Addr | BM Addr | C Function | Notes |
|---|---|---|---|
| `0x08000568` | `0x08000568` | `RomGbaPlayMusicCb` | Compares `[gs+0x19]`; `0xFF` -> `0x080005B0`, else `0x0800059E` |
| `0x080005B0` | `0x080005B0` | `RomGbaMPlayAllStopCb` | Enqueues `(r0In, slAddr, r2In, m4aStopFnPtr)` (RS `0x0811297D`, BM differs) |
| `0x080005DA` | `0x080005DA` | `RomGbaMPlayFadeOutCb` | Reads `dat_08000654[idx]`, enqueues `(playerPtr, speed, slAddr, m4aFadeOutFnPtr)` |
| `0x080005F2` | `0x080005F2` | `RomGbaPlayMusicFadedCb` | If `(s32)songId <= 0x21`, `[gs+0x19] = songId`; 5 `SoundQueue_Enqueue` calls in asm order with `m4aFnPtrs[0..4]` |
| `0x08002614` | `0x08002614` | `RomGbaScreenFxStartCb` | `ZeroFillByWord(0x0200AAC0, 0x50)`, stores `updateFn/stopFn/param`, active=1 |
| `0x08002630` | `0x08002630` | `RomGbaScreenFxStopCb` | If active && `stopFn != 0`, `indirectFn(stopFn, 0x0200AAC0)`, then `ZeroFillByWord(0x0200AAC0, 0x50)` |
| `0x08003808` | `0x08003808` | `RomGbaOverlayTaskStartCb` | `ZeroFillByWord(0x020004D0, 0x48)`, loads row from `dat_0800377C`, sets active/flags |
| `0x08003834` | `0x08003834` | `RomGbaOverlayTaskStopCb` | Loads `row[+4]` stopFn; if non-zero calls `indirectFn`, then `ZeroFillByWord(0x020004D0, 0x48)` |

## Verification
All 4 checks run and pass: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
