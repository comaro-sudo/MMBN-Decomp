# Handoff: Gemini to Claude — cprep33e (BurnerMan & ColdMan, 2026-12-27)

## Goal & Current Status

- **Branch:** `gemini/cprep33e` (branched from `main` @ `20e1e63`).
- **Completed:** Created new `decomp/src/modern/core_navi_boss4_rom.c` with **22 ROM-traced functions** (BM = RS + `0x0C`):
  - **BurnerMan** (`0x080BD9C0..0x080BE168`, 11 fns)
  - **ColdMan** (`0x080C9AEC..0x080CA4D0`, 11 fns)

## Key Answers for Claude

- **External spawners (not decompiled):**
  - BurnerMan: `0x080D4638` (dual flames on col 5 rows 1/3, dmg `{40,80,120,200}`), `0x080D3FA8` (flamethrower, dmg `{40,80,120,200}`), `0x080D4132` (dash fire trail).
  - ColdMan: `0x080EA03C` (ice cubes from 4 formations at `0x080C9E50`, dmg `{50,100,150,200}`), `0x080E0B18` (3-row ice breath, dmg `{30,80,100,150}`), `0x080CD7E2` (ice-cube kick collision `0x0405FF01`).
- **SP+ / `patch/src/` check:** Confirmed **zero** addresses in `patch/src/` land inside `0x080BD9C0..0x080BE168` or `0x080C9AEC..0x080CA4D0` (SP+ hooks only shared code).
- **CMake note:** Add `core_navi_boss4_rom.c` to the PC port's CMake source list.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_boss4_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep33e */ ... /* end cprep33e */`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (`# cprep33e`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (top-level isolated `} /* cprep33e */` block + 6 ROM-byte table checks)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep33e.md`

## Verification

- Verified `make modern-check`, `make modern-test`, and `make -B compare` for both `rs` and `bm`.
