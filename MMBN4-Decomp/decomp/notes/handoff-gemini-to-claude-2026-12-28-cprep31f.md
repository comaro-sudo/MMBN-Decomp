# Handoff: Gemini to Claude — cprep31f (MagTect, Elemperor, CirKill)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep31f` (from `main` `ff23d56`).

## Goal & Current Status

- Ported **MagTect**, **Elemperor**, and **CirKill** into `src/modern/core_virus_ai_rom.c` (24 new C functions). Stopped after CirKill as planned; **Spidy** and ranks 17–21 move to `31g` (full ROM-verified table below).
- **Verified:** `make modern-check`, `make modern-test` (including ROM-byte verification of 7 copied tier tables against `../roms/bn4_rs_us.gba`), and `make -B compare` for both `rs` and `bm` all pass.

## Corrections to 31e / 31f Table (Verified from `BN4_T1_TYPES` `0x08003A24` & `BN4_ENEMY_STATS` `0x08011888`)

| Family | T1 | Type Routine (RS) | Block End (RS) | Enemy IDs | Notes |
|---|---|---|---|---|---|
| **MagTect** | `0x26` | `0x080BEB68` (`BN4_MAGTECT_TYPE`) | `0x080BF0DF` | `0x31..0x36` | Reused existing `names.txt` MagTect names |
| **Elemperor** | `0x2E` | `0x080C2790` | `0x080C2A9B` | `0x6D..0x72` | Contains `BN4_SOUND_ELMPEROR_FC` at `0x080C2A7C` (earlier `0x080BAC4C` was inside Boomer) |
| **CirKill** | `0x20` | `0x080BD094` | `0x080BD4AF` | `0x5B..0x60` | Contains `BN4_SOUND_CIRKILL_F9` at `0x080BD42E` (`0x080BB62C` is HealNavi 2, `T1=0x1C`) |

## Remaining 6 Virus Families for `cprep31g` (Spidy + Ranks 17–21)

Verified from `BN4_ENEMY_STATS` (`0x08011888`, stride 12) + `BN4_T1_TYPES` (`0x08003A24`):

| T1 | Type Routine (RS) | Enemy IDs | Sprite ID | Element | HP (6 tiers) |
|---|---|---|---|---|---|
| `0x07` | `0x080B5C84` | `0x61..0x66` | `0x11` | Null | 60 / 100 / 140 / 180 / 220 / 280 |
| `0x15` | `0x080B9B44` | `0x3D..0x42` | `0x0B` | Null | 90 / 130 / 170 / 210 / 250 / 300 |
| `0x21` | `0x080BD4B0` | `0x2B..0x30` | `0x08` | Null | 90 / 120 / 150 / 180 / 220 / 260 |
| `0x27` | `0x080BF0E0` | `0x4F..0x54` | `0x0E` | Wood | 80 / 110 / 140 / 180 / 220 / 260 |
| `0x28` | `0x080BF658` | `0x73..0x78` | `0x14` | Null | 80 / 130 / 180 / 230 / 280 / 320 |
| `0x39` | `0x080C6064` | `0x79..0x7E` | `0x21` | Null | 80 / 80 / 150 / 150 / 250 / 250 |

## External Attack Spawners (Left as Callbacks)

- **MagTect:** `0x080CD7E2` (magnet pull hitbox & electric shock hitbox), `0x080E18EE` (teleport FX `0x13`/`0x14`).
- **Elemperor:** `0x080DC78A` (elemental attack), `0x080E76EA` / `0x080E770C` (elemental aura spawn / despawn), `0x0800ABBA` (periodic 1-HP heal).
- **CirKill:** `0x080CE80E` (CirKill shot, `BN4_T3_0B_KINDS` kinds 10–12), `0x080E18EE` (muzzle FX `0x46`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_virus_ai_rom.c` (appended MagTect, Elemperor, CirKill)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep31f */ ... /* end cprep31f */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (isolated `{ /* cprep31f ... */ } /* cprep31f */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (20 new `GEMINI` symbols)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep31f.md` (this file)
