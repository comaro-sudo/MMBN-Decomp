# Handoff: Gemini to Claude — cprep31c (Shared Virus Helpers, Melody, VolGear & Full Virus Ranking)

## Goal & Current Status

- **Branch:** `gemini/cprep31c` (branched from `gemini/cprep31b` @ `88771d4`, since Claude's stack merge gate is still running).
- **Extended:** `MMBN4-Decomp/decomp/src/modern/core_virus_ai_rom.c` (**+25 ROM-traced EWRAM-only C functions**, all BM = RS + `0x0C`):
  - **Shared helpers (2):**
    - `RomGbaVirusHeldChipThrow` (`0x080B3C1A` / BM `0x080B3C26`, `BN4_METTAUR_HELD_OTHER`) — shared by Mettaur (`0x080B3926`), VolGear (`0x080B63EE`), and **Dharma** (`0x080B9DD4`, `code_07.s:21448`, `T1=0x15`, `eids 0x3D..0x42`).
    - `RomGbaVirusFindByNameRange` (`0x080B6568` / BM `0x080B6574`, `BN4_BY_NAME_RANGE`) — shared by Melody (`0x37..0x3C`) and VolGear (`0x07..0x0C`).
  - **Rank 6 — Melody (`0x080B8BB8..0x080B9294`, 12 fns):** `TypeRoutine`, `Update`, `State6Decision`, `State7Wait`, `State8Move`, `JumpStart`, `JumpStep`, `State9Attack`, `CalcJumpArc`, `UpdateAirCollision`, `PickRandomEnemyPanel`, `FlashTargetPanel`.
  - **Rank 7 — VolGear (`0x080B6208..0x080B68A8`, 11 fns):** `TypeRoutine`, `Update`, `State6Decision` (preserving ROM quirk `ands r1, r1` at `0x080B6338` that always increments move count by 2), `CheckHeldChip`, `PickMoveAway`, `PickMoveAny`, `Pick3VolcanoPanels`, `State7Wait`, `State8Warp`, `State9MagmaShot`, `State10Volcano`.
- **Correction note on 31b:** `T1=0x18` (`0x080BA7F4`, `eids 0x25..0x2A`) is **Boomer** (Boomerang); **Lark** is `T1=0x24` (`0x080BE34C`, `eids 0x55..0x5A`).

## Specific Asks Answered

1. **Third caller of `BN4_METTAUR_HELD_OTHER` (`0x080B3C1A`):** **Dharma** (`T1=0x15`, `0x080B9B44`, `eids 0x3D..0x42`) at `0x080B9DD4` (`code_07.s:21448`).
2. **`BN4_MELODY_2E` (`0x080B8C38`):** Indexed by **`[actor+4]` = enemy level (0..5)**, NOT RS/BM version. All 6 bytes are `0x1E` (`30`), stored into `[actor+0x2E]`.

## Per-Level Tables (Verified Against `bn4_rs_us.gba` in `test_modern.c`)

- **Melody (`0x37..0x3C`, tiers 0..5):** `BN4_MELODY_2E` (`0x080B8C38`) = `30/30/30/30/30/30`; move-count decrement (`0x080B8EAC`) = `3/2/1/2/1/1`; attack hop count (`0x080B8EB8`) = `1/2/2/3/3/4`; post-move wait (`0x080B8F5C`) = `20/16/16/12/12/8`f; post-land wait (`0x080B915C`) = `8/8/4/4/4/4`f.
- **VolGear (`0x07..0x0C`, tiers 0..5):** pre-warp wait (`0x080B65E4`) = `15/15/12/12/8/8`f; post-warp wait (`0x080B66C8`) = `20/20/16/16/12/12`f; MagmaShot / Volcano dmg (`0x080B68A4`) = **20 / 50 / 100 / 150 / 200 / 250** (even tiers fire MagmaShot `0x080D02DA`, odd/EX tiers fire 3-panel Volcano `0x080D00B8`).

## Full Virus Encounter Ranking (Ranks 8–21, Deduplicated Cyberworld Tables `0x08018014`)

| Rank | Family | `T1` | Type Routine (RS; BM = +0xC) | Enemy IDs | Weight | Formations | Status |
|---:|---|---|---|---|---:|---:|---|
| 1–7 | Mettaur, Billy, Shrimpy, Spikey, Boomer (0x18), Melody, VolGear | — | — | — | — | — | Done (N12, 31, 31b, 31c) |
| **8** | **Lark** | `0x24` | `0x080BE34C` | `0x55..0x5A` | 2,848 | 90 | Next (`31d`) |
| **9** | **Walla** | `0x25` | `0x080BE888` | `0x67..0x6C` | 2,752 | 85 | Next (`31d`) |
| **10** | **Gaia** | `0x1B` | `0x080BB158` | `0x13..0x18` | 2,608 | 82 | `31d` / `31e` |
| **11** | **Kilby** | `0x1E` | `0x080BC3FC` | `0x43..0x48` | 2,000 | 63 | `31e` |
| **12** | **Weather** | `0x1F` | `0x080BCA20` | `0x49..0x4E` | 1,920 | 55 | `31e` |
| **13** | **Dharma** | `0x15` | `0x080B9B44` | `0x3D..0x42` | 1,664 | 53 | `31f` (reuses `0x080B3C1A`) |
| **14** | **Moloko** | `0x07` | `0x080B5C84` | `0x61..0x66` | 1,520 | 48 | `31f` |
| **15** | **MagTect** | `0x26` | `0x080BEB68` | `0x31..0x36` | 1,376 | 44 | `31g` |
| **16** | **Trumpy** | `0x21` | `0x080BD4B0` | `0x2B..0x30` | 1,280 | 41 | `31g` |
| **17** | **Spidy** | `0x27` | `0x080BF0E0` | `0x4F..0x54` | 1,280 | 40 | `31h` |
| **18** | **CirKill** | `0x20` | `0x080BD094` | `0x5B..0x60` | 1,088 | 34 | `31h` |
| **19** | **BomBoy** | `0x28` | `0x080BF658` | `0x73..0x78` | 928 | 29 | `31i` |
| **20** | **Elmperor** | `0x2E` | `0x080C2790` | `0x6D..0x72` | 896 | 26 | `31i` |
| **21** | **WindBox** | `0x39` | `0x080C6064` | `0x79..0x7E` | 384 | 12 | `31i` |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_virus_ai_rom.c` (+25 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep31c */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep31c` block, 21 new unique symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep31c */` block + ROM-byte table verification)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep31c.md` (this file)

## Verification (Verified)

All 4 WSL checks passed on `gemini/cprep31c`:
- `make modern-check`: `OK (141 files)`
- `make modern-test`: `ALL PASSED` (`-Wall -Wextra -Werror`, including ROM-byte verification of all 9 Melody & VolGear tables against `bn4_rs_us.gba`)
- `make -B compare VERSION=rs`: `build/rs/bn4_rs.gba: OK` (`symbols: 1887`)
- `make -B compare VERSION=bm`: `build/bm/bn4_bm.gba: OK` (`symbols: 1887`)

## Immediate Next Steps

1. Merge `gemini/cprep31c` for virus hook batch N22 (31 + 31b + 31c).
2. Plan rounds `31d`–`31i` from the rank 8–21 table above (`31d`: Lark + Walla).
