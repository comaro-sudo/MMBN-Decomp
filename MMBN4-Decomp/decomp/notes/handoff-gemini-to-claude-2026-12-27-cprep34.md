# Handoff: Gemini to Claude — cprep34 (Field Camera Follow, Map Bounds & BG Scroll Delta)

## Goal & Current Status

- **Branch:** `gemini/cprep34` (branched from `gemini/cprep27` @ `cbff507`, initiated from `plan/decomp/09-cprep-queue.md` row 34).
- **RE + C complete:** Located, named, and ported the entire **15-function field camera follow, map-bounds clamp, iso/ortho projection, and BG HOFS/VOFS shadow writer** block (`0x08025D6C..0x08026096`, `code_02.s`, all `BM = RS + 4`) in existing `decomp/src/modern/core_camera_scroll_rom.c` (no new `.c` files, no new cross-file C dependencies).

## 16:9 Widescreen Findings (Verified — V)

- **Field Camera Struct (`[sl + 0x0C]`, `0x48` bytes):**
  - `+0x02` (`u8`): camera mode (`0, 4, 8, 12, 16`; `12` = Ortho with map-bounds clamp; `0/4/8/16` = Isometric).
  - `+0x03` (`u8`): follow enabled (`0` = manual, `1` = copy `[+0x10]+0/4/8` each frame).
  - `+0x04/+0x06` (`s16`): current `screenX` / `screenY`; `+0x08/+0x0A` (`s16`): previous frame `screenX` / `screenY`.
  - `+0x10` (`u32`): follow target pointer (player world Q16.16 `(x, y, z)`).
  - `+0x14/+0x18` (`s32`): `minX` / `maxX` (Q16.16); `+0x1C/+0x20` (`s32`): `maxY` / `minY` (Q16.16).
  - `+0x2C/+0x30/+0x34` (`s32`): target `(x, y, z)`; `+0x38/+0x3C/+0x40` (`s32`): post-shake / clamped `(x, y, z)`.
- **Exact GBA Viewport Constants in `FieldCamInitBoundsAndPos` (`0x08025DA8`, `code_02.s:10554`):**
  - Reads map tile dimensions at **`0x0200D8E0`** (`widthTiles`) and **`0x0200D8E1`** (`heightTiles`).
  - `maxX = (widthTiles - 0x1E) << 18`, `minX = -maxX` — **`0x1E` = 30 tiles = 240 px** (GBA width!). For 16:9 widescreen (e.g. 400 px = 50 tiles on 3DS, or 424 px = 53 tiles), this single constant controls the horizontal map-edge clamp.
  - `maxY = (heightTiles - 0x14) << 18`, `minY = -maxY` — **`0x14` = 20 tiles = 160 px** (GBA height).
- **BG Scroll Shadow Writers (`[sl + 0x08]`):**
  - `+0x10/+0x12`: `BG0HOFS`/`BG0VOFS` shadow; `+0x14/+0x16`: `BG1HOFS`/`BG1VOFS` shadow; `+0x18/+0x1A`: `BG2HOFS`/`BG2VOFS` shadow.
  - Updated incrementally by `0x08025F6C` (BG0+BG1), `0x08025F8E` (BG1), `0x08025FAC` (BG0) during `FieldCamUpdateTick` (`0x08025E40`), and absolutely by `0x08026096` (`0x080260BC..0x08026122`) during `FieldCamInitBoundsAndPos` (`0x08025DA8`).
- **`WorldToScreen_*` callers surveyed (for `cprep35`/`cprep36`):**
  - `WorldToScreen_Iso` (`0x080035E0`): `sub_08002684` (`code_00.s:5060`).
  - `WorldToScreen_Ortho` (`0x08003578`): `sub_0800FCFC` (`code_00.s:33170`), `sub_08014860`, `sub_08014EB8`, `sub_08015678` (`code_01.s`).

## Ported Function Table (15 functions — Verified, all BM = RS + 4)

| RS Addr | BM Addr | Name (`names.txt`) | C Function (`core_camera_scroll_rom.c`) | Test |
|---|---|---|---|---|
| `0x08025D6C` | `0x08025D70` | `FieldCamDiv256ByStep` | `RomFieldCamDiv256ByStep` | cprep34 block |
| `0x08025D88` | `0x08025D8C` | `FieldCamClearAuxBuffers` | `RomFieldCamClearAuxBuffers` | cprep34 block |
| `0x08025DA8` | `0x08025DAC` | `FieldCamInitBoundsAndPos` | `RomFieldCamInitBoundsAndPos` | cprep34 block |
| `0x08025E40` | `0x08025E44` | `FieldCamUpdateTick` | `RomFieldCamUpdateTick` | cprep34 block |
| `0x08025EA0` | `0x08025EA4` | `FieldCamProjectByMode` | `RomFieldCamProjectByMode` | cprep34 block |
| `0x08025EC8` | `0x08025ECC` | `FieldCamProjectIso` | `RomFieldCamProjectIso` | cprep34 block |
| `0x08025EF8` | `0x08025EFC` | `FieldCamProjectOrthoClamp` | `RomFieldCamProjectOrthoClamp` | cprep34 block |
| `0x08025F50` | `0x08025F54` | `FieldCamSavePrevScreenPos` | `RomFieldCamSavePrevScreenPos` | cprep34 block |
| `0x08025F5A` | `0x08025F5E` | `FieldCamFollowNoop` | `RomFieldCamFollowNoop` | cprep34 block |
| `0x08025F5C` | `0x08025F60` | `FieldCamFollowTarget` | `RomFieldCamFollowTarget` | cprep34 block |
| `0x08025F6C` | `0x08025F70` | `FieldCamAddDeltaBg01` | `RomFieldCamAddDeltaBg01` | cprep34 block |
| `0x08025F8E` | `0x08025F92` | `FieldCamAddDeltaBg1` | `RomFieldCamAddDeltaBg1` | cprep34 block |
| `0x08025FAC` | `0x08025FB0` | `FieldCamAddDeltaBg0` | `RomFieldCamAddDeltaBg0` | cprep34 block |
| `0x08025FD4` | `0x08025FD8` | `FieldCamSetTargetPos` | `RomFieldCamSetTargetPos` | cprep34 block |
| `0x08026096` | `0x0802609A` | `FieldCamApplyScrollByMode` | `RomFieldCamApplyScrollByMode` | cprep34 block |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_camera_scroll_rom.c` (+15 field camera functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+15 prototypes + `RomFieldCamShakeFn`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+15 names)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep34 edge test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep34.md` (this file)

## Verification (All 4 Checks Passed — Verified)

- `make modern-check`: **OK (140 files)** (`-Wall -Wextra -Werror`)
- `make modern-test`: **ALL PASSED**
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1732 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1732 symbols)
