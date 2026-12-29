# Handoff: Gemini to Claude — cprep72 (2026-12-28)

## Goal & Current Status
Implemented all **10 functions** for `cprep72` (small cutscene-op callees) in `decomp/src/modern/core_cutscene_wrap_rom.c` on branch `gemini/cprep72` (branched from `c520b9b`).

## Function Table
| RS Addr | BM Addr | C Function | Notes |
|---|---|---|---|
| `0x08043190` | `0x08043198` | `RomGbaCsSetFlag1165Cb` | `SetEventFlagPair(0x11, 0x65)`, `[gs+0x1C]=0xFF`, `sub_080431B4` |
| `0x080431A8` | `0x080431B0` | `RomGbaCsClearFlag1165Cb` | `ClearEventFlagHL(0x11, 0x65)` |
| `0x080431B4` | `0x080431BC` | `RomGbaCsSetState2` | Leaf; `[gs+2] = 2`, returns `r0 = 2` |
| `0x0802BDE8` | `0x0802BDEC` | `RomGbaCsCamStartCb` | `[0x0200A4E0]=scriptPtr`, `[+4]=0`, `CamSetSource(0, 0x0200A4E0)` |
| `0x0802BDFA` | `0x0802BDFE` | `RomGbaCsCamStopCb` | `CamSetSource(1, [[sl+0x40]+0x28] + 0x24)` |
| `0x08025FCA` | `0x08025FCE` | `RomGbaCamSetSource` | Leaf; `[[sl+0x0C]+3]=mode`, `[+0x10]=ptr` |
| `0x0804E558` | `0x0804E560` | `RomGbaDialogueCloseCb` | `[[sl+0x2C]]=0`, `DialogueClearFlags(0xC8)` |
| `0x08053908` | `0x08053914` | `RomGbaDialogueClearFlags53908` | Leaf; `[0x0200A600] &= ~mask` (named `*53908` because `RomGbaDialogueClearFlags` already exists in `core_cutscene_vm_rom.c`) |
| `0x080A6D7C` | `0x080A6D88` | `RomGbaCsNpcSetFacingFlagCb` | `[0x0200B1F2]=facing`, `SetEventFlagPair(0x11, 0x7A)` |
| `0x0802519C` | `0x080251A0` | `RomGbaSetEventFlagLogged1200Cb` | Calls `SetEventFlag(flag)` then `SetEventFlag(flag-0x1200+0x1400)`, appends `(rel&0x3F)` to ring `0x020017A0+((rel>>6)<<6)`, increments count at `0x02001500+((rel>>6)<<2)`. All 4 literals are identical in RS & BM (RAM/flag constants). |

## Verification
All 4 checks run and pass: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
