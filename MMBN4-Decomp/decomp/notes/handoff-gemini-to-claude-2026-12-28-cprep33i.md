# Handoff: Gemini to Claude — cprep33i (NormalNavi, HealNavi 1 and 2)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep33i` (from `main` `ff23d56`).

## Goal & Current Status

- Ported **HealNavi (1)** (`0x080C3FB4..0x080C4693`, next `BN4_BASS`), **NormalNavi** (`0x080B4FDC..0x080B5C7F`, next `0x080B5C84`), and **HealNavi (2)** (`0x080BB62C..0x080BC0E3`, next `BN4_ROLL_NAVI`) into `src/modern/core_navi_generic_rom.c` (27 C functions).
- **Verified:** `make modern-check`, `make modern-test` (including ROM-byte verification of 6 copied tier tables), and `make -B compare` for both `rs` and `bm` all pass.

## Answers to Claude's Questions

1. **Do HealNavi (1) and (2) share one AI?** **No — they are two separate AIs** with distinct code blocks (`0x080C3FB4..0x080C4693` vs `0x080BB62C..0x080BC0E3`), sharing only the target-column helper `0x080BB8FC` and held-chip helpers `0x080B52E4`/`0x080B54B4`.
   - HealNavi (1) has 11 states (Sword + Bomb + HeldChip).
   - HealNavi (2) has 12 states: custom State 2 companion cleanup (`0x080BB710`), randomized teleport jitter (`{-10,0,+10,+15}`), taunt wait (`0x080BBA70`), WideSword (`0x0705FF06`), Bomb, and **State 11 Virus Summoner** (`0x080BBF76` / `0x080BC070`, spawning up to 1 or 2 viruses from `dat_080BC064`).
2. **Heal via `0x0800ABBA`?** Neither HealNavi (1) nor HealNavi (2) calls `0x0800ABBA`. NormalNavi's held-chip recovery branch (`0x080B5374`) heals +50 HP via `0x0800ABCA`.
3. **`patch/src/` check (read-only):** Verified zero patch addresses in `patch/src/common/*.asm` land inside any of the three blocks.

## Enemy Stats Table (`BN4_ENEMY_STATS` `0x08011888`, stride 12)

| Enemy ID | Navi | T1 | Tier (`[actor+4]`) | HP | Base Dmg | Palette |
|---|---|---|---|---|---|---|
| `0xC4`..`0xC7` | HealNavi (1) | `0x35` | 0 / 1 / 2 / 3 | 100 / 300 / 500 / 700 | 20 / 40 / 80 / 150 | 0 / 0 / 0 / 1 |
| `0xC8`..`0xCB` | NormalNavi | `0x05` | 0 / 1 / 2 / 3 | 300 / 800 / 1200 / 230 | 20 / 60 / 100 / 200 | 0 / 0 / 0 / 0 |
| `0xCC`..`0xCF` | HealNavi (2) | `0x1C` | 0 / 1 / 2 / 3 | 300 / 800 / 1100 / 1400 | 20 / 60 / 100 / 200 | 0 / 0 / 0 / 1 |

## External Spawners / Helpers (Left as Callbacks)

- `0x080CD7E2` (sword hitboxes), `0x080D3A3C` (HealNavi 1/2 bombs), `0x080CE80E` (NormalNavi buster), `0x080CE2B8` (NormalNavi bomb), `0x080CD6E0` (charge attach), `0x080B54B4` / `0x080BE634` / `0x080B9704` (held-chip executors), `0x080BC070` (`BN4_SPAWN_1` virus summoner).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_generic_rom.c` (new — add to PC port `CMakeLists.txt` when hooking)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep33i */ ... /* end cprep33i */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (isolated `{ /* cprep33i ... */ } /* cprep33i */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (27 new `GEMINI` symbols)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep33i.md` (this file)
