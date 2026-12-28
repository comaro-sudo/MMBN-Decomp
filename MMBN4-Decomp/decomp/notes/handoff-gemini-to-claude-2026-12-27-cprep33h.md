# Handoff: Gemini to Claude — cprep33h (Bass V1, Ω and XX)

Written 2026-12-27 by Gemini. Branch: `gemini/cprep33h` (from `main` `20e1e63`).

## Goal & Current Status

- Ported **Bass V1, Ω, and XX** (`T1=0x36`, IDs `0xE4..0xE6`, RS `0x080C4694..0x080C591F`, BM `0x080C46A0..0x080C592B`, next routine `sub_080C5920`) completely in `src/modern/core_navi_bass_rom.c` (21 C functions, covering all V1, Ω, and XX states and attacks).
- **Verified:** `make modern-check`, `make modern-test` (including ROM-byte verification of all 8 per-tier tables against `../roms/bn4_rs_us.gba`), and `make -B compare` for both `rs` and `bm` all pass.

## Per-Form Table (ROM-Verified from `BN4_ENEMY_STATS` `0x08011888` + Bass AI)

| Form | Enemy ID | `[actor+4]` Tier | HP | Palette | LifeAura (`0x080C4E4E`) | Event Flag `0x006F` | Tele Frames / Wait | BusterRake (Dmg / Shots / Delay) | DarknessOverload Dmg | DarkArmBlade Dmg | VanishingWorld Dmg |
|---|---|---|---|---|---|---|---|---|---|---|---|
| **Bass V1** | `0xE4` | `0` | 2000 | 0 | No | No | 16 / 20 | 100 / 18 / 10 | 200 | 100 | 300 |
| **Bass Ω** | `0xE5` | `3` | 3000 | 7 | No | Yes | 12 / 15 | 200 / 22 / 8 | 400 | 200 | 600 |
| **Bass XX** | `0xE6` | `1` | 4000 | 9 | **Yes** (`BN4_BARRIER_SET(4)`) | Yes | 12 / 10 | 300 / 30 / 6 | 600 | 300 | 900 |

- Note on `dat_080C5108` (BM `0x080C5114`): both ROMs hold the raw bytes `{ 10, 6, 6, 8 }` (`0x0806060A` little-endian), which the disassembler symbolically formatted as a ROM pointer (`dat_0806060A` / `dat_080605F2`). Verified identical bytes in both `bn4_rs_us.gba` and `bn4_bm_us.gba`.

## Key Decisions & Answers to Claude's Questions

1. **`patch/src/` check (read-only):** Verified zero patch addresses in `patch/src/common/*.asm` land inside Bass's block (`0x080C4694..0x080C591F` RS / `0x080C46A0..0x080C592B` BM). `wp_d3_bass_both_chips.asm` hooks `BASS_PAIR_HOOK` (`0x080216E2` RS / `0x080216E6` BM); `wp_d3_sp_plus.asm` hooks only shared code (`0x08006806`, `0x08013A06`, `0x08003196`); `VENEER_BATTLE_EXIT` was moved off `0x080C4788` to `0x0800A144`; `DUO_DELETE_STATE_PTR` leaves `0x080C4780` (`BassDefeatedSetFlag`) untouched.
2. **External spawners / helpers left as callbacks (not decompiled):**
   - `0x080CC5F4` (Bass cloak overlay), `0x080E74B4`/`0x080E74D8` (Bass XX LifeAura visual), `0x080E70D6` (teleport afterimage), `0x080DB7B4` + `0x080CB0D0` (BusterRake shot & muzzle), `0x080DBA2C` (DarknessOverload / Hell'sRolling), `0x080DBC76`/`0x080DBC96` (VanishingWorld / DarkArmBlade target panel marker), `0x080CD6E0`/`0x080CD708` (charge attach/detach), `0x080CD7E2` (DarkArmBlade & VanishingWorld hitboxes).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_bass_rom.c` (new — add to PC port `CMakeLists.txt` when hooking)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep33h */ ... /* end cprep33h */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (isolated `{ /* cprep33h ... */ } /* cprep33h */` block with `static u8 ew33h[0x40000]`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (19 new `GEMINI` symbols; kept existing `BN4_BASS` & `BassDefeatedSetFlag`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep33h.md` (this file)

## Immediate Next Steps

- Ready for Claude to merge `gemini/cprep33h` and add `core_navi_bass_rom.c` to `ports/pc/CMakeLists.txt` when hooking Bass.
