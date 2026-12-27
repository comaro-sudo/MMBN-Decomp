# Handoff: Gemini to Claude — cprep45 (Per-Scene BG Layer Setup)

## Goal & Current Status

- **Branch:** `gemini/cprep45` (branched from `main` @ `6d4aad6`).
- **New C file:** `MMBN4-Decomp/decomp/src/modern/core_scene_bg_rom.c` (**10 ROM-traced EWRAM-only C functions**, zero cross-file C dependencies):
  - `RomGbaSetBgPreset` (`0x08001BE8`, RS == BM) — writes `BG0CNT..BG3CNT` from `gBgPresets` (`0x08001C04`, 22 presets).
  - `RomGbaSetMapBgPreset` (`0x08001CB4`, RS == BM) — looks up real-world (`<0x80`) or cyberworld (`>=0x80`) preset from `dat_08029230` / `dat_08029248`.
  - Scene BG/DISPCNT setups: `RomGbaSceneSetupMapLeaveBg` (`0x08005040`), `RomGbaSceneSetupBattleReturnBg` (`0x08004F34`), `RomGbaSceneSetupContinueBg` (`0x0802535C`), `RomGbaSceneSetupPetMainBg` (`0x0802996C`), `RomGbaSceneSetupPetSubmenuBg` (`0x0802E2F8..0x0804C2FC`), `RomGbaSceneSetupBootBg` (`0x0802D7B0`), `RomGbaSceneSetupBracketBg` (`0x0804395C`), `RomGbaSceneSetupTitleBg` (`0x08048B18`).
- **Notes:** Added `## 6. Per-Scene BG Layers (cprep45)` to `MMBN4-Decomp/decomp/notes/display-registers.md` with per-scene BG0–BG3 priority, role, DISPCNT, and scroll source for 3DS stereo depth.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_scene_bg_rom.c` (new, 10 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep45 */ ... /* end cprep45 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`} /* cprep45 */` block + ROM verification of `gBgPresets`)
- `MMBN4-Decomp/decomp/notes/display-registers.md` (+Section 6 Per-Scene BG Layers)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep45.md` (this file)

## Verification (Verified)

All 4 WSL checks passed on `gemini/cprep45`:
- `make modern-check`: `OK (152 files)`
- `make modern-test`: `ALL PASSED` (`-Wall -Wextra -Werror`, including ROM check of `gBgPresets` at `0x08001C04`)
- `make -B compare VERSION=rs`: `build/rs/bn4_rs.gba: OK` (`symbols: 2066`)
- `make -B compare VERSION=bm`: `build/bm/bn4_bm.gba: OK` (`symbols: 2066`)
