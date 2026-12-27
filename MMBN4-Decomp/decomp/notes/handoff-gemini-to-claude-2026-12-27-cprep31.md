# Handoff: Gemini to Claude — cprep31 (Virus Families Group 1: Ranking, Shared Present, Billy & Shrimpy)

## Goal & Current Status

- **Branch:** `gemini/cprep31` (branched from `gemini/cprep25` @ `36e2789`, per `decomp/notes/handoff-claude-to-gemini-2026-12-27-cprep31.md`).
- **New C file:** `MMBN4-Decomp/decomp/src/modern/core_virus_ai_rom.c` (auto-discovered by `Makefile` `MODERN_SRCS`; 141 modern files total; zero cross-file C dependencies).
- **Answer to Open Issue 2 (Shared Virus Base):** **YES (V).** Every virus family shares `BN4_STATE_GENERIC_0..5` (`0x0800FCAC`, `0x0801013A`, `0x0801014C`, `0x08010276`, `0x080104AC`, `0x080105BC`), `BN4_PRESTEP` (`0x080137BC`), and `BN4_VIRUS_PRESENT` (`0x08010736`, ported here once!). Only states `6..9` are family-specific.
- **Patch Interactions (V):** Grep of `patch/src/common/*.asm` confirmed **0** patches touch `0x08010736`, Billy (`0x080B94E4..0x080B999A`), or Shrimpy (`0x080BA0AC..0x080BA400`). Future virus balance/drop patches (WP-D5/WP-B8) would edit `BN4_ENEMY_STATS` (`0x08011888`) or `BN4_REWARD_ROWS` (`0x080F5F50`).

## Step 1: Encounter Ranking (Method: Sum of Formation Weights Across All 512 Cyberworld Tables in `re06-encounters.md`)

| Rank | Family | `BN4_T1_TYPES` | Entry (RS / BM) | Enemy IDs | Total Weight | Formations | Early-Area Weight | Status |
|---|---|---|---|---|---|---|---|---|
| 1 | Mettaur | `0x02` | `0x080B3594` / `+0xC` | `0x01..0x06` | 15,864 | 497 | 6,408 | Done & hooked (N12) |
| **2** | **Billy** | **`0x13`** | **`0x080B94E4` / `0x080B94F0`** | **`0x0D..0x12`** | **6,272** | **196** | **2,368** | **Ported in cprep31 (in RS corpus forced battle!)** |
| **3** | **Shrimpy** | **`0x16`** | **`0x080BA0AC` / `0x080BA0B8`** | **`0x1F..0x24`** | **3,440** | **108** | **1,024** | **Ported in cprep31 (complete)** |
| 4 | Spikey | `0x17` | `0x080BA404` / `0x080BA410` | `0x19..0x1E` | 3,240 | 103 | 1,504 | Deferred (group 2; 20 fns) |
| 5 | Lark | `0x18` | `0x080BA7F4` / `0x080BA800` | `0x25..0x2A` | 3,104 | 97 | 1,344 | Deferred (group 2) |
| 6 | Melody | `0x11` | `0x080B8BB8` / `0x080B8BC4` | `0x37..0x3C` | 2,440 | 77 | 936 | Deferred (group 2) |
| 7 | VolGear | `0x08` | `0x080B6208` / `0x080B6214` | `0x07..0x0C` | 2,376 | 76 | 832 | Deferred (group 2) |

## Per-Level Tables (V1 / V2 / V3 / V1EX / V2EX / V3EX = Tiers 0..5)

### Billy (`0x0D..0x12`, `BN4_ENEMY_STATS` + Code Tables in `code_07.s`)
| Tier | ID | HP (Data) | Warp Cooldown (`0x080B9888`) | Thunder Dmg (`0x080B9960`) | Thunder Param4 (`0x080B996C`) | Palette |
|---|---|---|---|---|---|---|
| 0 (V1) | `0x0D` | 50 | 50f (`0x32`) | 15 | `0x00100400` | 0 |
| 1 (V2) | `0x0E` | 120 | 30f (`0x1E`) | 30 | `0x00100500` | 2 |
| 2 (V3) | `0x0F` | 160 | 30f (`0x1E`) | 60 | `0x00110500` | 4 |
| 3 (EX) | `0x10` | 200 | 26f (`0x1A`) | 100 | `0x00110600` | 6 |
| 4 (2EX) | `0x11` | 250 | 26f (`0x1A`) | 150 | `0x00120600` | 8 |
| 5 (3EX) | `0x12` | 300 | 22f (`0x16`) | 200 | `0x00120700` | 10 |

### Shrimpy (`0x1F..0x24`, `BN4_ENEMY_STATS` + Code Tables in `code_07.s`)
| Tier | ID | HP (Data) | Attack Odds (`0x080BA1E8`, moves 0..8) | Slide Dur (`0x080BA344`) | Slide Y Vel (`0x080BA328`) | Bubble Dmg (`0x080BA3E8`) |
|---|---|---|---|---|---|---|
| 0 (V1) | `0x1F` | 60 | `[0,0,0,2,4,6,7,8,8]` (min 3 moves) | 30f | `0x0000CCCD` | 30 |
| 1 (V2) | `0x20` | 100 | `[0,1,2,3,4,5,6,7,8]` (min 1 move) | 24f | `0x00010000` | 60 |
| 2 (V3) | `0x21` | 140 | `[0,1,2,3,4,5,6,7,8]` | 20f | `0x00013333` | 90 |
| 3 (EX) | `0x22` | 180 | `[0,1,2,3,4,5,6,7,8]` | 17f | `0x00016666` | 120 |
| 4 (2EX) | `0x23` | 230 | `[0,1,2,3,4,5,6,7,8]` | 15f | `0x0001999A` | 150 |
| 5 (3EX) | `0x24` | 280 | `[0,1,2,3,4,5,6,7,8]` | 15f | `0x0001999A` | 200 |

## Ported Functions (26 ROM-Traced EWRAM-Only C Functions in `core_virus_ai_rom.c`)

- **Shared (1):** `RomGbaVirusPresent` (`0x08010736`, RS == BM).
- **Billy (14, BM = RS + 0x0C):** `RomGbaBillyTypeRoutine` (`0x080B94E4`), `RomGbaBillyUpdateDispatch` (`0x080B9568`), `RomGbaBillyState6Dispatch` (`0x080B95A8`), `RomGbaBillyAiSub0Dispatch` (`0x080B95DC`), `RomGbaBillyAiInitWait` (`0x080B95F8`), `RomGbaBillyAdvanceMoveCount` (`0x080B969E`), `RomGbaBillyResetToWait` (`0x080B9720`), `RomGbaBillyState7Wait` (`0x080B979C`), `RomGbaBillyState8WarpDispatch` (`0x080B97B0`), `RomGbaBillyWarpStart` (`0x080B97D4`), `RomGbaBillyWarpArrive` (`0x080B9820`), `RomGbaBillyWarpCooldown` (`0x080B985E`), `RomGbaBillyFinishToState6` (`0x080B988E` & `0x080B9984`), `RomGbaBillyState9AttackDispatch` (`0x080B98A6`), `RomGbaBillyAttackCharge` (`0x080B98C4`), `RomGbaBillyAttackFire` (`0x080B98F0`). *(Deferred: `0x080B9508` init, `0x080B960A` move/attack selector calling `0x080B6568`/`0x0800F83C`, `0x080B96DC`/`0x080B96F0`/`0x080B9704` held-chip stubs, `0x080B973A` held-chip check, and Thunder object `0x080D2000`.)*
- **Shrimpy (11, BM = RS + 0x0C):** `RomGbaShrimpyTypeRoutine` (`0x080BA0AC`), `RomGbaShrimpyUpdateDispatch` (`0x080BA12E`), `RomGbaShrimpyDecideAction` (`0x080BA1B4`), `RomGbaShrimpyPickMove` (`0x080BA21E`), `RomGbaShrimpyStartAttack` (`0x080BA294`), `RomGbaShrimpyState7Wait` (`0x080BA2A4`), `RomGbaShrimpyState8MoveDispatch` (`0x080BA2B8`), `RomGbaShrimpySlideStart` (`0x080BA2D4`), `RomGbaShrimpySlideStep` (`0x080BA34A`), `RomGbaShrimpyState9AttackDispatch` (`0x080BA390`), `RomGbaShrimpyAttackSpawn` (`0x080BA3AC`), `RomGbaShrimpyAttackRecover` (`0x080BA3EE`). *(Deferred: `0x080BA0D0` init and Bubble object `0x080D2B28`.)*

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_virus_ai_rom.c` (NEW — 28 functions covering 29 ROM addresses)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+28 prototypes + 2 callback typedefs)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+29 new symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep31 test block with per-tier Billy & Shrimpy tests)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep31.md` (this file)

## Verification (Verified)

All four required checks passed on WSL (`Ubuntu-24.04`):
- `make modern-check`: **OK (141 files)**
- `make modern-test`: **ALL PASSED** (zero warnings with `-O2 -Wall -Wextra -Werror`)
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1846 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1846 symbols)

## Immediate Next Steps

- Ready for Claude review and hooking (batch N22; add `core_virus_ai_rom.c` to `ports/pc/CMakeLists.txt`).
- Next virus group (if scheduled): Spikey (`0x080BA404`), Lark (`0x080BA7F4`), Melody (`0x080B8BB8`), VolGear (`0x080B6208`), plus Billy's remaining `0x080B960A` selector.
