# Handoff: Gemini to Claude — cprep31b (Virus Families Group 2: Spikey, Lark & Billy 0x080B960A)

## Goal & Current Status

- **Branch:** `gemini/cprep31b` (branched from `gemini/cprep31` @ `f3e6db7`).
- **Extended:** `MMBN4-Decomp/decomp/src/modern/core_virus_ai_rom.c` (**+22 ROM-traced EWRAM-only C functions**, all BM = RS + `0x0C`):
  - **Billy leftover (1):** `RomGbaBillySelectMoveOrAttack` (`0x080B960A`).
  - **Rank 4 — Spikey (13):** type routine, state-4 update, `BN4_SPIKEY_MOVES`, decision, state 7 wait, state 8 warp move (4 substates + 3 per-tier cooldown tables), state 9 Fireball attack, and spawner `0x080D2F70`.
  - **Rank 5 — Lark (8):** type routine, state-4 update (boomerang clear), state 7 wait, state 8 slide move (normal & fast 12-entry per-tier speed), state 9 Boomerang attack (preserving the `0x080BACAE` ROM cooldown quirk).
- **Deferred (budget cap 25–30):** Rank 6 **Melody** (`0x080B8BB8`, states `BN4_MELODY_STATES` `0x080B8C6C`) and Rank 7 **VolGear** (`0x080B6208`, states `BN4_VOLGEAR_STATES` `0x080B629C`) -> next round `cprep31c`.

## Answers to Open Issues
1. **Spikey vs. Shrimpy attack sharing:** Sharing is at the **attack-object / spawner module level** (`0x080D2B28..0x080D2F90`): Shrimpy calls `0x080D2D58` (Bubble) and Spikey calls `0x080D2F70` (Fireball, kind-3 type `0x30`). Their virus state machines are separate.
2. **VolGear & `BN4_METTAUR_HELD_OTHER` (`0x080B3C1A`):** VolGear (`code_07.s:13447`) calls the **exact same shared function `0x080B3C1A`** as Mettaur (`code_07.s:7749`) and a 3rd virus (`code_07.s:21448`), not a copy.

## Per-Level Tables (Verified Against `bn4_rs_us.gba` in `test_modern.c`)
- **Spikey (`0x19..0x1E`, tiers 0..5):** Fireball dmg (`0x080BA7EC`) = **30 / 60 / 90 / 120 / 150 / 200**; Warp cooldowns (`0x080BA728..34`, 3 random rows) = `[60..22]`, `[50..16]`, `[30..10]`f.
- **Lark (`0x25..0x2A`, tiers 0..5):** Boomerang dmg (`0x080BACD0`) = **15 / 30 / 60 / 100 / 150 / 200**; Slide duration (`0x080BABCC`) normal **60 / 48 / 40 / 34 / 30 / 24**f, fast **24 / 24 / 17 / 13 / 11 / 9**f.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_virus_ai_rom.c` (+22 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep31b */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep31b` block, 20 new symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep31b */` tests + ROM-byte table verification)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep31b.md` (this file)

## Verification (Verified)

All 4 WSL checks passed on `gemini/cprep31b`:
- `make modern-check`: `OK (141 files)`
- `make modern-test`: `ALL PASSED` (`-Wall -Wextra -Werror`)
- `make -B compare VERSION=rs`: `build/rs/bn4_rs.gba: OK` (`symbols: 1866`)
- `make -B compare VERSION=bm`: `build/bm/bn4_bm.gba: OK` (`symbols: 1866`)

## Immediate Next Steps

1. Merge `gemini/cprep31b` into the hook branch for virus batch N23+.
2. Schedule `cprep31c` for Melody (`0x080B8BB8`) and VolGear (`0x080B6208`) when needed.
