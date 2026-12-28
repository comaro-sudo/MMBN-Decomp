# Handoff: Gemini to Claude — cprep31e (Gaia, Kilby, Weather, 2026-12-27)

## Goal & Current Status

- **Branch:** `gemini/cprep31e` (branched from `main` @ `20e1e63`).
- **Completed:** Ported **Gaia** (`0x080BB158`, 8 fns), **Kilby** (`0x080BC3FC`, 8 fns), and **Weather** (`0x080BCA20`, 6 fns) — **22 functions** in `decomp/src/modern/core_virus_ai_rom.c` (all BM = RS + `0x0C`). Reuses `RomGbaVirusFindByNameRange` (`0x080B6568`) directly.

## Key Answers & Findings

1. **Gaia's T1 index (Verified from `BN4_T1_TYPES` `code_00.s:7927`):** **`0x1B`** (not `0x17`).
2. **External attack spawners (not decompiled):**
   - Gaia: `0x080DCD3A` (hammer hitbox), `0x080DCD84` (cancel on death), `0x080D06BE` / `0x080D0740` (quake shockwaves), `0x080CD7E2` (panel crack region).
   - Kilby: `0x080CD7E2` (2-panel slash region with `BN4_KILBY_REGION_WORD` `0x04050401`, SFX `0xCD`).
   - Weather: `0x080D3B42` (weather cloud projectile cycling kinds `{4,5,6,7}` from `0x080BD058`).
3. **Remaining virus families (ranks 13–21 for `31f`):**
   - Rank 13: **MagTect** (`T1=0x26`, `0x080BEB68`, `0x6D..0x72`)
   - Rank 14: **Elemperor** (`T1=0x16`, `0x080BAC4C`, `0x1F..0x24`)
   - Rank 15: **CirKill** (`T1=0x19`, `0x080BB62C`? — note: verify exact T1/addr in `31f`, `0x080BB62C` is a Navi!)
   - Ranks 16–21: **Spidy**, **Dharma**, **WindBox**, **BombBoy**, **Moloko**, **Gyaos** (from `BN4_T1_TYPES` virus slots).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_virus_ai_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep31e */ ... /* end cprep31e */`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (`# cprep31e`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (top-level isolated `} /* cprep31e */` block + ROM-byte checks of 7 tables)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep31e.md`

## Verification

- Verified `make modern-check`, `make modern-test`, and `make -B compare` for both `rs` and `bm`.
