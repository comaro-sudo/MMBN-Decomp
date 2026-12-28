# Handoff: Gemini to Claude — cprep31h (Spidy, BomBoy, WindBox — Virus Series Closure)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep31h` (branched from `main` @ `3df9579`).

## Goal & Current Status

- **Done (verified):** Ported the final three virus families — **Spidy** (`T1=0x27`), **BomBoy** (`T1=0x28`), and **WindBox/VacuumFan** (`T1=0x39`) — into a new file `src/modern/core_virus_ai2_rom.c` (22 C functions, both RS and BM via `C31H_BM(rs, isBlueMoon)` with `BM = RS + 0x0C`).
- **Verification:** `make modern-check`, `make modern-test` (including ROM-byte verification of all 7 per-tier/config tables against `../roms/bn4_rs_us.gba`), `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.
- **Shared helper note:** Copied `c31h_tier6` as `static` (`/* TODO(shared): same as core_virus_ai_rom.c's c31g_tier6 */`).

## Families & Block Boundaries (Verified from `code_07.s`)

| Family | T1 | Enemy IDs | Block Range (RS) | Block Range (BM) | Next Routine (RS) |
|---|---|---|---|---|---|
| **Spidy** | `0x27` | `0x4F..0x54` | `0x080BF0E0..0x080BF657` | `0x080BF0EC..0x080BF663` | `0x080BF658` (`BomBoy_TypeRoutine`) |
| **BomBoy** | `0x28` | `0x73..0x78` | `0x080BF658..0x080BFAEB` | `0x080BF664..0x080BFAF7` | `0x080BFAEC` (`BN4_LASERMAN`) |
| **WindBox** | `0x39` | `0x79..0x7E` | `0x080C6064..0x080C6277` | `0x080C6070..0x080C6283` | `0x080C6278` (`BN4_NAVSHADO`) |

## External Attack Spawners (Left as Callbacks)

- **Spidy:** `0x080D4E9C` (spider-web trap, dmg `{40, 70, 100, 130, 160, 200}`), `0x080E18EE` (teleport FX `0x13`/`0x14`), `0x08009EAC` (open-panel check).
- **BomBoy:** `0x080D51D6` (rolling bomb spawn, dmg `{30, 60, 90, 120, 160, 200}`), `0x080D520C` (bomb push), `0x080D528E` (bomb sync in state 5), `0x080D52DE` (bomb detonate), `0x0800A10E` (back-column retreat picker).
- **WindBox:** `0x080D68AC` (`BN4_GUST_SPAWN`, gust/vacuum wave), `0x0800A1AE` + `0x08009A86` (gust target panel scan), `0x0800B272` (`BN4_OBSTACLE_REMOVE`).

## Virus Series Closure: Complete `BN4_T1_TYPES` (`0x08003A24`) Status

All **21** standard virus families (and all **22** boss/generic/dark Navis) in `BN4_T1_TYPES` (`0x00..0x40`) now have ROM-traced C once `31g` and `31h` merge:

| T1 | RS Addr | Kind / Family | C File / Round |
|---|---|---|---|
| `0x00` | `0x080B34D8` | MegaMan (player) | `core_status_effects_rom.c` / player runners |
| `0x01` | `0x080B34E0` | Stub / dummy T1 | (stub) |
| `0x02` | `0x080B3594` | **Mettaur** (`0x01..0x06`) | `core_enemy_ai_rom.c` (cprep26) |
| `0x03` | `0x080B3C44` | **Spikey** (`0x07..0x0C`) | `core_virus_ai_rom.c` (cprep31) |
| `0x04` | `0x080B40C8` | ShadeMan (Boss) | `core_navi_boss6_rom.c` (cprep33g) |
| `0x05` | `0x080B4FDC` | NormalNavi (Generic) | `core_navi_generic_rom.c` (cprep33i) |
| `0x06` | `0x080B5C80` | Stub (`bx lr`) | (stub) |
| `0x07` | `0x080B5C84` | **Moloko** (`0x61..0x66`) | `core_virus_ai_rom.c` (cprep31g) |
| `0x08` | `0x080B6208` | **VolGear** (`0x0D..0x12`) | `core_virus_ai_rom.c` (cprep31c) |
| `0x09` | `0x080B68B0` | TopMan (Boss) | `core_navi_boss3_rom.c` (cprep33d) |
| `0x0A` | `0x080B73C8` | **Billy** (`0x13..0x18`) | `core_virus_ai_rom.c` (cprep31) |
| `0x0B` | `0x080B7734` | **Champy** (`0x19..0x1E`) | `core_virus_ai_rom.c` (cprep31d) |
| `0x0C` | `0x080B7DB4` | **Lark** (`0x1F..0x24`) | `core_virus_ai_rom.c` (cprep31d) |
| `0x0D` | `0x080B820C` | **Gaia** (`0x25..0x2A`) | `core_virus_ai_rom.c` (cprep31e) |
| `0x0E` | `0x080B8520` | **Powie** (`0x37..0x3C`) | `core_virus_ai_rom.c` (cprep31e) |
| `0x0F` | `0x080B87AC` | **VulGear/Volcano** (`0x43..0x48`) | `core_virus_ai_rom.c` (cprep31b/31d) |
| `0x10` | `0x080B89C0` | **Dominerd** (`0x49..0x4E`) | `core_virus_ai_rom.c` (cprep31e) |
| `0x11` | `0x080B8BB8` | **Melody** (`0x55..0x5A`) | `core_virus_ai_rom.c` (cprep31c) |
| `0x12..0x14` | `0x080B92A2..0x080B999C` | **Shrimpy / Kilby / Boomer** | `core_virus_ai_rom.c` (cprep31–31e) |
| `0x15` | `0x080B9B44` | **Dharma** (`0x3D..0x42`) | `core_virus_ai_rom.c` (cprep31g) |
| `0x16` | `0x080BA0AC` | **Shrimpy** (`0x13..`) | `core_virus_ai_rom.c` (cprep31) |
| `0x17..0x1F` | `0x080BA404..0x080BCA20` | Viruses + HealNavi 2 (`0x1C`) | `core_virus_ai_rom.c` / `core_navi_generic_rom.c` |
| `0x20` | `0x080BD094` | **CirKill** (`0x5B..0x60`) | `core_virus_ai_rom.c` (cprep31f) |
| `0x21` | `0x080BD4B0` | **Trumpy** (`0x2B..0x30`) | `core_virus_ai_rom.c` (cprep31g) |
| `0x22..0x25` | `0x080BD9C0..0x080BE888` | BurnerMan + Metal/Wood/etc. | `core_navi_boss*_rom.c` |
| `0x26` | `0x080BEB68` | **MagTect** (`0x31..0x36`) | `core_virus_ai_rom.c` (cprep31f) |
| `0x27` | `0x080BF0E0` | **Spidy** (`0x4F..0x54`) | `core_virus_ai2_rom.c` (cprep31h) |
| `0x28` | `0x080BF658` | **BomBoy** (`0x73..0x78`) | `core_virus_ai2_rom.c` (cprep31h) |
| `0x29..0x2D` | `0x080BFAEC..0x080C1B54` | LaserMan, Duo, SearchMan, Navis | `core_navi_boss*_rom.c` |
| `0x2E` | `0x080C2790` | **Elemperor** (`0x6D..0x72`) | `core_virus_ai_rom.c` (cprep31f) |
| `0x2F..0x38` | `0x080C2A9C..0x080C5B84` | Soul/Boss Navis, HealNavi 1, Bass | `core_navi_boss*_rom.c` / `core_navi_bass_rom.c` |
| `0x39` | `0x080C6064` | **WindBox** (`0x79..0x7E`) | `core_virus_ai2_rom.c` (cprep31h) |
| `0x3A..0x3B` | `0x080C6278..0x080C6850` | NavShado & NavBlack | `core_navi_dark_rom.c` (cprep33j) |
| `0x3C..0x40` | `0x080C6ED4..0x080C7D44` | Special/minigame/scenario battle objects (non-virus) | (out of virus scope) |

**Result:** Every standard virus family in `BN4_ENEMY_STATS` (`0x01..0x7E`) now has ROM-traced C! The virus series (`31a–31h`) is complete.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_virus_ai2_rom.c` (new, 22 C functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep31h */ ... /* end cprep31h */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (isolated `{ /* cprep31h: ... */ } /* cprep31h */`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (22 new `GEMINI` symbols)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep31h.md` (this file)
