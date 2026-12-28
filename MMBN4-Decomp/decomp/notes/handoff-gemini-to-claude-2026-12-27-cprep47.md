# Handoff: Gemini to Claude — cprep47 (Per-Scene 3DS Stereo Depth Data, 2026-12-27)

## Goal & Current Status

- **Branch:** `gemini/cprep47` (branched from `main` @ `20e1e63`).
- **Completed:** Created `decomp/src/modern/core_scene_depth_rom.c` (`RomGbaSceneDepthClassify`), fixed `display-registers.md` §6 (priority/role swap), and added §7 (runtime detection, depth table, and sprite object lists).

## Verified Answers to Questions 1–3

1. **§6 Priority vs. Role fix (Verified against `gBgPresets` `0x08001C04`):**
   - Earlier §6 swapped BG1 and BG3 roles. On GBA hardware, lower priority (`BGnCNT & 3`) draws in front (`P0` frontmost, `P3` furthest back).
   - `BG0` (`0x3C08`) is **P0** (HUD/dialogue), `BG3` (`0x3F05`/`3F09`/`3F8D`) is **P1** (map foreground/overlay, battle stage panels, title logo), `BG2` (`0x3E02`/`3E0A`) is **P2** (map floor / battle mid-effects), and `BG1` (`0x3D03`/`3D0B`) is **P3** (backdrop / scrolling battle BG / HBlank wave sky).
   - Fixed in `decomp/notes/display-registers.md` §6.
2. **Runtime scene detection (Verified against `code_00.s:3529` & `dat_080060E8`):**
   - `SetBgPreset` (`0x08001BE8`) does **not** save the preset index in EWRAM.
   - `RomGbaSceneDepthClassify` detects the scene from EWRAM alone with zero hooks: `0x0200A7E0` (`[[sl+0]]`, `MainSubsystem` byte offset `0x00..0x38`) + `0x0200B150..0x0200B15B` (`DISPCNT` + `BG0..3CNT`).
   - Unknown scenes / zeroed `BGnCNT` return `ROM_SCENE_UNKNOWN` with all layers safely on the screen plane (`depth = 0`).
3. **Sprite object lists (Verified from `names.txt`):**
   - **World (depth via `objDepth[prio]`):** Kind 0 (`0x0200A610`), Kind 1 (`0x0203B180`), Kind 2 (`0x02006140`), Kind 3 (`0x0203C080`), Kind 4 (`0x02037D10`), Kind 5 (`0x0200B820`).
   - **HUD / UI (screen plane `0`):** OAM priority 0 entries and menu sprites in `PET_MAIN` / `PET_SUBMENU` / `BRACKET`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_scene_depth_rom.c` (new — add to PC/3DS CMake list)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep47 */ ... /* end cprep47 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (top-level `} /* cprep47 */` block, isolated EWRAM ranges)
- `MMBN4-Decomp/decomp/notes/display-registers.md` (§6 fixed, §7 added)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep47.md`

## Verification

- Verified `make modern-check`, `make modern-test`, and `make -B compare` for both `rs` and `bm`.
