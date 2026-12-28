# Handoff: Gemini to Claude — cprep46 (OBJ Depth Cues, OAM Queue & IWRAM Sprite Cull)

## Goal & Current Status

- **Branch:** `gemini/cprep46` (branched from `main` @ `6d4aad6`).
- **New C file:** `MMBN4-Decomp/decomp/src/modern/core_sprite_depth_rom.c` (**6 ROM-traced functions**):
  - `RomGbaSpriteObjSetBlendMode` (`0x08002CEA`, RS == BM)
  - `RomGbaSpriteObjSetSemiTransparent` (`0x08002D22`, RS == BM)
  - `RomGbaOamQueuePush` (`0x080078A8`, RS == BM — appends 16-byte entry at IWRAM `0x03003260`, increments count at `0x03002038`)
  - `RomGbaOamQueueReset` (`0x080078CC`, RS == BM — zeroes `0x03002038`)
  - `RomGbaIwramSpriteCullPoint` (IWRAM `0x03005E86` / ROM `0x08212D86` — exact bounds `X ∈ [sl-64, sl+305)`, `Y ∈ [-32, 193)`)
  - `RomGbaIwramSpriteCullSubOamMask` (IWRAM `0x03005E32` / ROM `0x08212D32` — 32-bit visibility mask over 5-byte sub-OAM table)
- **Notes:** Created `MMBN4-Decomp/decomp/notes/sprite-depth.md` documenting OAM priority/mode fields, IWRAM queue layout, and exact widescreen cull expansion for 384×216 (PC/Wii U) and 400×224 (3DS).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_sprite_depth_rom.c` (new, 6 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep46 */ ... /* end cprep46 */`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep46`: `OamQueue_Push`, `OamQueue_Reset`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`} /* cprep46 */` block + exact cull boundary tests)
- `MMBN4-Decomp/decomp/notes/sprite-depth.md` (new)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep46.md` (this file)

## Verification (Verified)

All 4 WSL checks passed on `gemini/cprep46`:
- `make modern-check`: `OK (152 files)`
- `make modern-test`: `ALL PASSED` (`-Wall -Wextra -Werror`)
- `make -B compare VERSION=rs`: `build/rs/bn4_rs.gba: OK` (`symbols: 2068`)
- `make -B compare VERSION=bm`: `build/bm/bn4_bm.gba: OK` (`symbols: 2068`)
