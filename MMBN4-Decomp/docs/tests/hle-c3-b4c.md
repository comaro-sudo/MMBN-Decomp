# Plan C-3 batch 4c: Soul passives, battle karma, the Program Advance check and BN4_CHIP_ATTACK

Batch N14 (proposed plan id C3-B4c): the functions Gemini's cprep8 and cprep9 unblocked. The hook harness, the per-call proof, the fuzz and the diff are those of C-1 and C-2: [hle-c1.md](hle-c1.md), [hle-c2.md](hle-c2.md).

## 2026-12-27

**Result:** 30 hooks, 394 table rows with `main` (364 before). All 30 match the asm on random inputs. The wrappers are a new area, `ports/common/hle/soul_battle.c`; most call other functions, so each plays one ROM function on the live registers (`s_*`) and the hooks compose them. The C is `core_soul_rules_rom.c`, `core_soul_bonus_rom.c`, `core_enemy_ai_rom.c`, `core_karma_rom.c`, `core_navi_pal_rom.c`, `core_pa_rom.c`, `core_status_effects_rom.c`, `core_battle_state_rom.c` and the new `core_chip_hist_rom.c` (combo history flush and the Program Advance hand collapse, which had no C).

Addresses are Red Sun's. `0x0802D4D4` is 4 bytes later and `0x08047694` 8 bytes later in Blue Moon; the rest are the same.

| Function | Address |
|---|---|
| `StatusCollMask`, `StatusCollRegionSet` | `0x08012EF6`, `0x08012ED0` |
| `BattleResetFormPassives`, `BattleApplyNaviPassives`, `BattleApplySoulPassives` | `0x0800D8C2`, `D906`, `DA26` |
| `SoulPassiveAirShoes`, `SoulPassiveShoes`, `SoulPassiveArmorShoes` | `0x0800DA7E`, `DAB4`, `DAD8` |
| `BattleGetMode`, `BattleSideCounterGet`, `BattleSideCounterAddSat` | `0x08007E46`, `802A`, `8034` |
| `WriteChipKey`, `PaUnlock`, `PaCheck` | `0x080063B4`, `0x0801F4E4`, `0x0801F390` |
| `KarmaPostBattle`, `DarkChipDrainMaxHp`, `RecalcMaxHp`, `NaviCustBugLevel` | `0x0800F5BC`, `F6C4`, `0x0802D4D4`, `0x08047694` |
| `NaviApplyPalette`, `SoulStubReturnZero`, `BattleQueueMoveUp` | `0x0800C08E`, `E240`, `0x08007F6A` |
| `ClearAngerState`, `ResetEmotionHistBuf` | `0x0800C5EA`, `C67E` |
| `ChipUsageRecord`, `ChipUsageAddA`, `ChipUsageAddB` | `0x0800EC68`, `ECE6`, `ECF2` |
| `ChipComboHistPush`, `ChipComboHistFlush` | `0x0800ECFE`, `ED46` |
| `ChipPower`, `ChipAttack` | `0x08019348`, `0x0800D4B4` |

### Declined inputs (the asm runs)

| Function | Declined |
|---|---|
| all | a toolkit or actor pointer outside EWRAM, misaligned or overlapping; a side above 1 |
| `StatusCollRegionSet` and the passives | status halfword `actor+0x2C` with bit 13, 14 or 15 set (see the C difference below) |
| `BattleResetFormPassives` | `ai+0x5C` not 0 (the wind path) |
| `BattleApplySoulPassives` | navi stat `0x23` above 12 |
| `NaviApplyPalette` | navi stat `0x23` not 0 (`sub_0800B95E`, no C) |
| `RecalcMaxHp`, `DarkChipDrainMaxHp` | a new max HP above `0xFFFF` |
| `ChipComboHistPush`, `Flush` | a flush whose direction would be read from stack words the call never wrote |
| `ChipPower` | power 1000 or more with the SP, deletion-time or hole-panel handlers (`0x0801949E`, `19518`, `1955A`), a handler index of 51 or more, or no player to read |
| `PaCheck` | no hand terminator in 6 entries, a hand count above 5, a result chip outside `0x140..0x15F` or with power 1000 or more |
| `ChipAttack` | the two `PlaySoundEffect` paths (chip bonus bit 15; Full Synchro with a chip whose flags have bit 1), a chip id of `0x400` or more, a hand position above 5 |

Not hooked: `sub_08012860` (the C differs), `sub_08008020` (no C, done inside `ChipAttack`), `sub_0800DA7C` (`mov pc, lr` alone), `0x0800C43C..C50A`, `DA9A` and `F5A6` (batch N8 hooks them; the wrappers call the same C), `0x0800BFFE` (another batch).

### Gate

| Check | Result |
|---|---|
| `--hle check --hle-fuzz 300`, RS walk and BM battle | 394 rows, 0 bad; all 30 new functions called |
| Mutation of each new function | 30 of 30 caught |
| Corpus runs (RS walk 3300, BM battle 5500, RS forced 4000) | 394 rows, 0 bad |
| `--diff --hle all` | converged (exit 3) on all three: 6..2185, 6..1727, 6..802 (the ranges of the base) |
| GCC `-Wall -Wextra`, `ports/common/hle/*.c` | no warnings |
| `make modern-check`, `modern-test`; `make -B compare` RS and BM | 141 files OK, ALL PASSED; both OK |
| Smoke `-k hle`, Python (`MMBN_PY_TOOLS=1`) and Rust (`mmbn-qa`) | both ok, same line: 2,260,818 calls of 394 functions match; the 137 required reached; a broken GetRNG is caught |

### What the corpus reaches

| Function | RS walk | BM battle | RS forced | Cycles (`--hle probe` median) |
|---|---|---|---|---|
| `StatusCollMask` | 0 | 10 | 12 | 28 |
| `StatusCollRegionSet` | 0 | 2 | 2 | 168 |
| `BattleResetFormPassives` | 0 | 1 | 1 | 776 (one call) |
| `BattleGetMode` | 0 | 3982 | 3254 | 6 |
| `WriteChipKey` | 38 | 38 | 38 | 28 |
| `NaviCustBugLevel` | 45 | 60 | 60 | 16 |
| `NaviApplyPalette` | 0 | 84 | 116 | 445 to 455 |
| `BattleQueueMoveUp` | 0 | 2 | 3 | 296 |
| `ResetEmotionHistBuf` | 0 | 1 | 1 | 2324 |
| `ChipPower` | 0 | 106 | 1 | 79 |

The other 20 are not reached; their cycle counts are estimates and they are not marked required. `ChipAttack` has no corpus call, so no share of real calls is known for its declines; on the fuzz inputs it declined 56 of 300.
