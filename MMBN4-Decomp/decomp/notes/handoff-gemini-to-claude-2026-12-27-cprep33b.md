# Handoff: Gemini to Claude — cprep33b (Shared 0x080EE752 + SearchMan, ProtoMan, NumberMan)

## Goal & Current Status

- **Branch:** `gemini/cprep33b` (branched from `gemini/cprep33` @ `97a004b`, since Claude's stack merge gate is still running).
- **Shared executor added (`core_navi_boss_attacks_rom.c`):** `RomGbaNaviWaitChipEnd` (`0x080EE752` / BM `0x080EE75E`, shared by NumberMan state 7 and WoodMan state 7 in `33c`). NumberMan state 8 reuses `RomGbaNaviMoveChipEnd` (`0x080EDD2E` from `32b`).
- **Bosses added (`core_navi_boss2_rom.c`, +30 functions, all BM = RS + `0x0C`):**
  - **SearchMan (10):** `TypeRoutine`, `Update`, `Decision`, `SetupAttackDmg`, `PickBackPanel`, `PickFrontPanel`, `ExecMove` (`0x080F0F64`), `ExecGrenade` (`0x080F1030`), `ExecScopeGun` (`0x080F12E6`), `ExecSearchEye` (`0x080F1448`). Finishes all 6 Red Sun Soul Navis!
  - **ProtoMan (13):** `TypeRoutine`, `Update`, `State1`, `Decision`, `PickMovePanel`, `SetupGuardTimers`, `SetupAttackDmg` (preserving bit-0 ×2 encoding: `0x97` → `300`), `CounterPoll` (`0x080C5FFC`), `ExecMoveGuard` (`0x080F250C`), `ExecWideSword` (`0x080F2670`), `ExecStepSword` (`0x080F2A40`), `ExecStepCross` (`0x080F2B74`), `ExecDeltaRay` (`0x080F2D42`).
  - **NumberMan (7):** `TypeRoutine`, `Update`, `Decision`, `MoveDelay`, `ExecTimeBomb` (`0x080F30EC`), `ExecNumberBall` (`0x080F31E6`), `ExecDice` (`0x080F32B0`).

## Answers to Open Issues (Verified in Disassembly)

1. **Open Issue 1 — NumberMan's RNG (NetBattle lockstep):**
   - **ALL of NumberMan's random rolls use the PRIMARY RNG (`0x02001790`)** — zero calls to the secondary RNG (`0x020015D4`):
     - Dice face roll (`0x080F32D0`): calls `GetRNG` (`0x08001B00`, primary RNG), masks `& 0xF`, indexes weighted 16-byte table `dat_080F3350` = `{1,1, 2,2,2, 3,3,3,3, 4,4,4,4, 5,5, 6}`.
     - AI dice-vs-ball branch (`0x080B3DD8`): calls `GetRNG` (`0x08001B00`).
     - NumberBall kind (`0x080B3F42`) and panel pickers (`0x080F338A`, `0x080F33F8`, `0x080F3464`): call `GetPositiveSignedRNG` (`0x08001B16`, primary RNG).
   - Therefore NumberMan's dice are **100% NetBattle lockstep-safe**.
2. **Open Issue 2 — ProtoMan's Guard & Counter:**
   - **Shield guard (`0x080F25A0` in state 7 `0x080F250C`):** uses the **standard battle guard status bit `1`** (`BattleSetStatusBits(1)` / `BattleClearStatusBits(1)`) plus visual shield spawn `sub_080E5B34`.
   - **Counter-attack (`0x080C5FFC`, called every frame in `ProtoMan_Update` for α/β/Ω `[actor+4] != 0`):** uses **his own counter-arm mechanism**, NOT `BN4_HIDE_STEP` (`0x0800C0A6`). During WideSword/StepSword anticipation (`0x080F2724`, `0x080F27AC`, `0x080F2AD6`, `0x080F2B36`), `sub_080F2758` sets `[actor+0x68] = 1` or `2`. `ProtoMan_CounterPoll` (`0x080C5FFC`) reads `[actor+0x54]+0x0D` (`& 1` = standard hit-received collision flag), cancels/absorbs the hit via `sub_08013568`, and sets `[actor+0x6C] = 2`; `sub_080F2768` then branches straight to the behind-MegaMan counter-slash substate.

## Patch Interactions (Verified)

- **SP+ (`wp_d3_sp_plus.asm`):** Hooks `0x08006806`, `0x08013A06` (ATK ×1.5), and `0x08003196` (speed ×1.25). Reaches **100%** of SearchMan, ProtoMan, and NumberMan's attacks and frame ticks; patches zero addresses inside their AI blocks.
- **Soul packages (`wp_d4_twelve_souls.asm`, `wp_d4_grant_soul.asm`, `wp_d4_star_twelve_souls.asm`, `wp_d4_duo_soul.asm`, `wp_d4_status_two_pages.asm`, `wp_d4_free_tournament.asm`):** Zero `.org` hooks touch SearchMan, ProtoMan, NumberMan, or `0x080EE752`.

## Per-Level Tables (Verified Against `bn4_rs_us.gba` in `test_modern.c`)

- **SearchMan (`0x8C..8F`):** move delay (`0x080C13F0`) = `26/24/22/20`f; Grenade dmg (`0x080C141C`) = `30/60/120/200`; ScopeGun per-shot dmg (`0x080C1420`) = `10/20/40/60`; SearchEye dmg (`0x080C1424`) = `30/60/120/200`.
- **ProtoMan (`0x98..9B`):** WideSword/StepSword/Counter dmg (`0x080C5FDC`) = `40/80/120/200`; StepCross/DeltaRay dmg (`0x080C5FE8`) = `80/160/200/300` (raw `0x97` decoded via bit-0 ×2 = `300`).
- **NumberMan (`0x9C..9F`):** move delay (`0x080B40AC`) = `30/26/22/16`f; TimeBomb & NumberBall dmg = `20/80/120/200`; Dice base dmg (`0x080B4000`) = `10/30/50/60` (× face `1..6`); Dice count (`0x080B402C`) = `1/2/3/3`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_boss_attacks_rom.c` (+1 shared fn `RomGbaNaviWaitChipEnd`)
- `MMBN4-Decomp/decomp/src/modern/core_navi_boss2_rom.c` (+30 fns: SearchMan, ProtoMan, NumberMan)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep33b */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep33b` block, 28 new unique symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep33b */` block + ROM-byte table verification)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep33b.md` (this file)

## Verification (Verified)

All 4 WSL checks passed on `gemini/cprep33b`:
- `make modern-check`: `OK (144 files)`
- `make modern-test`: `ALL PASSED` (`-Wall -Wextra -Werror`, including ROM-byte verification of all copied tables against `bn4_rs_us.gba`)
- `make -B compare VERSION=rs`: `build/rs/bn4_rs.gba: OK` (`symbols: 1963`)
- `make -B compare VERSION=bm`: `build/bm/bn4_bm.gba: OK` (`symbols: 1963`)

## Immediate Next Steps

1. Merge `gemini/cprep33b` for Soul Navi hook batch N24 (33a + 33b).
2. Next boss Navi round: `cprep33c` (MetalMan, JunkMan, WoodMan — reusing `RomGbaNaviWaitChipEnd` `0x080EE752` from `core_navi_boss_attacks_rom.c`, finishing all 12 Soul Navis).
