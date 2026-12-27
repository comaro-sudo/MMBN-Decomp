# Handoff: Gemini to Claude — cprep33 (Boss Navi Survey & Round 33a: Roll, WindMan, ThunderMan)

## Goal & Current Status

- **Branch:** `gemini/cprep33` (branched from `gemini/cprep32b` @ `855a75c`).
- **Part A (Complete Boss Navi Survey):** Audited all 23 remaining Navi types from `BN4_ENEMY_STATS` (`0x08011888`, 12-byte records, enemy IDs `0x80..0xE6`) and `BN4_T1_TYPES` (`0x08003A24`). Every boss Navi in `code_07`/`code_08` and all `code_08`/`code_09` executors in 33a have **exact BM = RS + `0x0C`**.
- **Part B (Round 33a — Roll, WindMan, ThunderMan):** Created `MMBN4-Decomp/decomp/src/modern/core_navi_boss2_rom.c` with **32 ROM-traced EWRAM-only C functions** (zero cross-file C dependencies), covering all 3 Red Sun Soul Navi bosses + all 12 of their `code_08`/`code_09` executors + 4 Roll panel/row helpers.

## Part A: Complete Boss Navi Survey (All Remaining Navis)

### Architectural Findings & Open Issue Answers
1. **Open Issue 1 (Tournament Navis & Bass vs. Soul Navis):** **YES — every single Tournament/Story Navi and Bass uses `BN4_NAVI_RUNNER` (`0x08013DB4`) and shares the exact same generic Navi states 0–5** (`3..6` of 6 entries point directly to `0x08010D30..0x08010FAE`). The key split is where attack executors live:
   - **All 12 Soul Navis** place their attack executors in `code_08`/`code_09` (`0x080ED...`–`0x080F5...`), shared with MegaMan's Soul Unison / Navi chip actions. **NumberMan** (`0x080B3CE4`) reuses `Navi_MoveChipEnd` (`0x080EDD2E`, already in `core_navi_boss_attacks_rom.c`) AND shares `0x080EE752` with **WoodMan**.
   - **All 8 Tournament/Story Navis, 5 Generic/Dark Navis, and Bass** have `c9 = 0` — all attack states live inline in `code_07`/`code_08`.
2. **Open Issue 2 (Boss Navi vs. Navi Chip Object):** **NO — they are separate `BN4_T1_TYPES` routines.** E.g. `BN4_GUTSMAN` (`T1[0x0A]`) vs `BN4_GUTSMAN_CHIP_NAVI` (`T1[0x14]`), `BN4_ROLL_NAVI` (`T1[0x1D]`) vs `BN4_ROLLARO_NAVI` (`T1[0x41]`), `BN4_GUTPNCH_NAVI` (`T1[0x42]`). Only the `code_09` attack executors are shared with MegaMan's action table.

### Complete Survey Table (All 23 Remaining Navi Types; BM = RS + `0x0C` for all)

| Navi | Enemy IDs | T1 | Type Routine (RS) | State Table (RS) | States (Gen 0–5) | `code_09` Execs | Est. Fns | Version |
|---|---|---|---|---|---:|---:|---:|---|
| **Roll** | `0x80..83` | `0x1D` | `0x080BC0E4` (`BN4_ROLL_NAVI`) | `0x080BC184` | 12 (4/6) | 5 (`080EF87C..080EFEC8`) | 14 (done 33a) | RS |
| **WindMan** | `0x88..8B` | `0x30` | `0x080C3234` (`BN4_WINDMAN`) | `0x080C32F4` | 11 (4/6) | 4 (`080F0AF8..080F0DC4`) | 9 (done 33a) | RS |
| **ThunderMan** | `0x94..97` | `0x32` | `0x080C37F4` (`BN4_THUNDERMAN`) | `0x080C38A4` | 10 (5/6) | 3 (`080F20FC..080F22FC`) | 9 (done 33a) | RS |
| **SearchMan** | `0x8C..8F` | `0x2B` | `0x080C11F8` (`BN4_SEARCHMAN`) | `0x080C128C` | 11 (5/6) | 4 (`080F0F64..080F1448`) | ~10 | RS |
| **ProtoMan** | `0x98..9B` | `0x38` | `0x080C5B84` (`BN4_PROTOMAN`) | `0x080C5C24` | 12 (5/6) | 5 (`080F250C..080F2D42`) | ~12 | BM |
| **NumberMan** | `0x9C..9F` | `0x03` | `0x080B3C44` (`BN4_NUMBERMAN`) | `0x080B3CE4` | 12 (6/6) | 5 (reuses `080EDD2E` + `080EE752`) | ~10 | BM |
| **MetalMan** | `0xA0..A3` | `0x3F` | `0x080C7868` (`BN4_METALMAN`) | `0x080C7924` | 12 (5/6) | 5 (`080F3A04..080F3EB6`) | ~12 | BM |
| **JunkMan** | `0xA4..A7` | `0x47` | `0x080C91A8` (`BN4_JUNKMAN`) | `0x080C9248` | 10 (5/6) | 3 (`080F401C..080F4200`) | ~9 | BM |
| **WoodMan** | `0xAC..AF` | `0x46` | `0x080C8EC0` (`BN4_WOODMAN`) | `0x080C8F54` | 11 (6/6) | 4 (shares `080EE752`) | ~9 | BM |
| **TopMan** | `0xB0..B3` | `0x09` | `0x080B68B0` (`BN4_TOPMAN`) | `0x080B694C` | 12 (5/6) | 0 (inline 2.8 KB) | ~14 | Both |
| **SparkMan** | `0xC0..C3` | `0x0B` | `0x080B7734` (`BN4_SPARKMAN`) | `0x080B77C4` | 12 (6/6) | 0 (inline 1.7 KB) | ~11 | Both |
| **BurnerMan** | `0xB8..BB` | `0x22` | `0x080BD9C0` (`BN4_BURNERMAN`) | `0x080BDABC` | 11 (4/6) | 0 (inline 2.0 KB) | ~12 | Both |
| **ColdMan** | `0xBC..BF` | `0x4A` | `0x080C9AEC` (`BN4_COLDMAN`) | `0x080C9B90` | 13 (3/6) | 0 (inline 2.5 KB) | ~14 | Both |
| **VideoMan** | `0xD8..DB` | `0x2F` | `0x080C2A9C` (`BN4_VIDEOMAN`) | `0x080C2B54` | 13 (5/6) | 0 (inline 1.9 KB) | ~12 | Both |
| **KendoMan** | `0xD4..D7` | `0x2D` | `0x080C1B54` (`BN4_KENDOMAN`) | `0x080C1BE4` | 14 (4/6) | 0 (inline 3.1 KB) | ~16 | Both |
| **ShadeMan** | `0xB4..B7` | `0x04` | `0x080B40C8` (`BN4_SHADEMAN`) | `0x080B417C` | 13 (4/6) | 0 (inline 3.9 KB) | ~18 | Both |
| **LaserMan** | `0xD0..D3` | `0x29` | `0x080BFAEC` (`BN4_LASERMAN`) | `0x080BFB94` | 13 (5/6) | 0 (inline 2.3 KB) | ~13 | Both |
| **Bass** | `0xE4..E6` | `0x36` | `0x080C4694` (`BN4_BASS`) | `0x080C474C` | 13 (4/6) | 0 (inline 4.7 KB) | ~24 | Both |
| **HealNavi (1)** | `0xC4..C7` | `0x35` | `0x080C3FB4` | `0x080C4048` | 11 (6/6) | 0 (inline 1.8 KB) | ~9 | Both |
| **NormalNavi** | `0xC8..CB` | `0x05` | `0x080B4FDC` | `0x080B5084` | 12 (6/6) | 0 (inline 3.2 KB) | ~12 | Both |
| **HealNavi (2)** | `0xCC..CF` | `0x1C` | `0x080BB62C` | `0x080BB6E0` | 12 (5/6) | 0 (inline 2.7 KB) | ~11 | Both |
| **NavShado** | `0xDC..DD` | `0x3A` | `0x080C6278` | `0x080C6304` | 11 (6/6) | 0 (inline 1.5 KB) | ~8 | Both |
| **NavBlack** | `0xDE..DF` | `0x3B` | `0x080C6850` | `0x080C68E0` | 11 (6/6) | 0 (inline 1.7 KB) | ~8 | Both |

### Proposed Round Split (Soul Navis First, 25–30 Fns Each)
- **33a (Done here):** Roll + WindMan + ThunderMan (32 fns, RS Soul Navis).
- **33b (~30 fns):** SearchMan + ProtoMan + NumberMan (finishes RS Soul Navis + starts BM Soul Navis; reuses `Navi_MoveChipEnd` `0x080EDD2E`).
- **33c (~30 fns):** MetalMan + JunkMan + WoodMan (finishes all 12 Soul Navis; shares `0x080EE752` with NumberMan).
- **33d (~25 fns):** TopMan + SparkMan (Tournament Navis 1).
- **33e (~26 fns):** BurnerMan + ColdMan (Tournament Navis 2).
- **33f (~28 fns):** VideoMan + KendoMan (Tournament Navis 3).
- **33g (~31 fns):** ShadeMan + LaserMan (Story Boss Navis).
- **33h (~24 fns):** Bass V1 / Ω / XX (Secret Boss — standalone round due to 4.7 KB block + 3 forms).
- **33i (~32 fns):** NormalNavi + HealNavi 1 & 2 (Generic Tournament Navis, optional).
- **33j (~16 fns):** NavShado + NavBlack (DarkSoul/Shadow Navis, optional).

### Bass & SP+ Patch Interactions (Verified in `patch/src/common/*.asm`)
- **`wp_d3_sp_plus.asm`:** Hooks `0x08006806` (HP/setup), `0x08013A06` (ATK ×1.5 on hit intake), `0x08003196` (speed ×1.25 in `BN4_OBJECT_RUNNER`), and `SP_REWARD_HOOK`. **Does NOT patch any address inside Roll, WindMan, ThunderMan, or Bass's AI blocks (`0x080B..0x080F`).**
  - **Does SP+ reach Roll, WindMan, and ThunderMan's attacks?** **YES — 100%.** All their attack objects (`0x080CD7E2`, `0x080CE80E`, `0x080D9DB2`, `0x080DA1F6`, `0x080DA690`, `0x080DB6CE`, `0x080DB524`, `0x080C3D84`) deal damage through `0x08013A06`, and all 3 bosses (plus Roll's virus summons) tick in `BN4_OBJECT_RUNNER` (`0x08003196`).
- **`wp_d3_bass_both_chips.asm`:** Hooks `BASS_PAIR_HOOK` (`0x080216E2` RS / `0x080216E6` BM in `BattleResultsGrantReward`). Does NOT touch Bass's battle AI (`0x080C4694..0x080C5920`).

## Part B: Round 33a Function Summary (32 Functions in `core_navi_boss2_rom.c`)

- **Roll (14):** `RomGbaRollTypeRoutine` (`0x080BC0E4`), `RomGbaRollPre` (`0x080BC340`), `RomGbaRollUpdate` (`0x080BC168`), `RomGbaRollState1` (`0x080BC1B4`), `RomGbaRollState2` (`0x080BC308`), `RomGbaRollFindFreeSummonSlot` (`0x080BC328`), `RomGbaRollNextSummonEnemyId` (`0x080BC3B4`), `RomGbaRollPickMovePanel` (`0x080BC35E`), `RomGbaRollDecision` (`0x080BC1C0`), `RomGbaRollPickWhipPanel` (`0x080EFF98`), `RomGbaRollPickDodgePanel` (`0x080F0012`, preserves `lsls r0,#2` fallback quirk), `RomGbaRollCheckPlayerSameRow` (`0x080F0078`), `RomGbaRollExecWhip` (`0x080EF87C`), `RomGbaRollExecArrow` (`0x080EFA9A`), `RomGbaRollExecWaitDodge` (`0x080EFB60`), `RomGbaRollExecSummon` (`0x080EFD06`), `RomGbaRollExecMove` (`0x080EFEC8`, preserves `beq _080EFF60` quirk). *(17 total incl. 3 helpers)*
- **WindMan (9):** `RomGbaWindManTypeRoutine` (`0x080C3234`), `RomGbaWindManUpdate` (`0x080C32DE`), `RomGbaWindManState3` (`0x080C3320`), `RomGbaWindManState4` (`0x080C333C`), `RomGbaWindManDecision` (`0x080C3358`), `RomGbaWindManExecMove` (`0x080F0AF8`), `RomGbaWindManExecTornado` (`0x080F0BCE`), `RomGbaWindManExecPropeller` (`0x080F0C9E`), `RomGbaWindManExecWindRacket` (`0x080F0DC4`).
- **ThunderMan (9):** `RomGbaThunderManTypeRoutine` (`0x080C37F4`), `RomGbaThunderManUpdate` (`0x080C388C`), `RomGbaThunderManSetMoveDelay` (`0x080C3966`), `RomGbaThunderManPickMovePanel` (`0x080C398C`), `RomGbaThunderManPickLightningTarget` (`0x080C3A44`), `RomGbaThunderManSetupAttackDmg` (`0x080C3AA8`), `RomGbaThunderManExecMove` (`0x080F20FC`), `RomGbaThunderManExecBolt` (`0x080F21B0`), `RomGbaThunderManExecShockwave` (`0x080F22FC`), `RomGbaThunderManDecision` (`0x080C38D4`). *(10 total; 36 functions total across all 3 bosses!)*
- **Unported callees (via callbacks):** Projectile/FX spawners (`0x080CD6E0`, `0x080CD7E2`, `0x080CE80E`, `0x080E3AD8`, `0x080D9DB2`, `0x080DA1F6`, `0x080DA690`, `0x080DB4CC`, `0x080DB524`, `0x080DB6CE`), wind object (`0x080E68F8`, `0x080E69BC`), `BN4_SPAWN_ENEMY` (`0x080F00F4`), WindMan panel pickers (`0x080F0EA6`, `0x080F0F1C`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_boss2_rom.c` (new, 36 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep33 */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep33` block, 41 new symbols incl. unnamed boss Navis)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep33 */` tests + ROM-byte table verification)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep33.md` (this file)

## Verification (Verified)

All 4 WSL checks passed on `gemini/cprep33`:
- `make modern-check`: `OK (144 files)`
- `make modern-test`: `ALL PASSED` (`-Wall -Wextra -Werror`, including ROM-byte verification of all copied tables against `bn4_rs_us.gba`)
- `make -B compare VERSION=rs`: `build/rs/bn4_rs.gba: OK` (`symbols: 1935`)
- `make -B compare VERSION=bm`: `build/bm/bn4_bm.gba: OK` (`symbols: 1935`)

## Immediate Next Steps

1. Add rounds `33b`–`33j` to `plan/decomp/09-cprep-queue.md` from the survey table above.
2. Merge `gemini/cprep33` into the hook branch for batch N24 (Roll, WindMan, ThunderMan).
3. Next boss Navi round: `cprep33b` (SearchMan, ProtoMan, NumberMan — reusing `Navi_MoveChipEnd` `0x080EDD2E` from `core_navi_boss_attacks_rom.c`).
