# Handoff: Gemini to Claude — cprep33d (TopMan & SparkMan, 2026-12-27)

## Goal & Current Status

- **Branch:** `gemini/cprep33d` (branched from `main` @ `6d4aad6`).
- **Completed:** Created new `decomp/src/modern/core_navi_boss3_rom.c` (does **not** touch `core_navi_boss2_rom.c`) with **22 ROM-traced functions**:
  - **TopMan** (`0x080B68B0..0x080B739C`, BM = RS + `0x0C`, 12 functions): type routine, update, state 3 flinch, decision + `BN4_TOPMAN_DAMAGE` sync, spin velocity/bounce/edge helpers, state 7 wait, state 8 teleport (3-row wait table `0x080B6E30`), state 9 spin dash (`0x080B6F88` straight-vs-diagonal probability), state 10 mini-tops (`0x080D0528`, 2 for V1 / 3 for V2+), state 11 air-drop crush (`0x080B72C4` `{30, 90, 150, 300}`).
  - **SparkMan** (`0x080B7734..0x080B7D94`, BM = RS + `0x0C`, 10 functions): type routine, update, state 6->7 leaf, panel reserve, `ChooseNext` (`0x080B7A18` SparkWave prob `{6,10,13,15}/16`), state 7 hide+pick (`BN4_SPARKMAN_KEPT` `0x080B7A62`), state 8 teleport (`0x080B7AF4` `{60,35,27,20}`), state 9 SparkWave (`0x080D0F1A`, `{20,60,100,200}`), state 10 SparkArm (`0x080D1252`, `{20,60,100,200}`), state 11 Flash (`0x080E2B38`) + SparkBolt (`0x080D171A`, `{20,60,100,200}`).

## Key Decisions & Constraints

- **Separate file:** Placed in `decomp/src/modern/core_navi_boss3_rom.c` with its own `struct RomGbaNaviBoss3Cbs` (`}; /* RomGbaNaviBoss3Cbs */`) so `cprep33c` and `cprep33d` merge cleanly side-by-side.
- **Note for CMake:** When hooking `cprep33d`, add `core_navi_boss3_rom.c` to the PC port's CMake source list.
- **Merge conventions:** `/* cprep33d */ ... /* end cprep33d */` in `modern_api.h`, `} /* cprep33d */\n\n` in `test_modern.c`, `# cprep33d` in `names.txt`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_boss3_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/symbols/names.txt`
- `MMBN4-Decomp/decomp/tests/test_modern.c` (incl. ROM-byte verification of 8 TopMan & SparkMan tables)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep33d.md`

## Verification

- Verified `make modern-check` (152 files), `make modern-test`, and `make -B compare` for both `rs` and `bm`.
