# Plan C-3 batch 3b (N11): actor status and damage (2026-12-26)

Batch N11 of [`plan/decomp/07-batch-survey.md`](../../plan/decomp/07-batch-survey.md): HP subtraction, the CanMove tests, panel direction, the invisibility timer and three damage lookups. The harness and the per-call proof are those of [hle-c3.md](hle-c3.md).

## Result

13 more functions, in `ports/common/hle/actor_status.c`: the 12 rows of the batch, plus `sub_08022D68`, which `BattleMegaManSubHP` calls. All match the asm on random inputs. The C is `core_actor_status_rom.c`, `core_damage_rom.c`, `core_side_tick_rom.c` and, for the status word, `core_status_effects_rom.c`; `core_damage_rom.c`, `core_side_tick_rom.c` and `core_battle_coll_rom.c` (a link dependency) were added to `ports/pc/CMakeLists.txt`. No decomp C changed.

The addresses are the same in Red Sun and Blue Moon, except `0x08022D68` (Blue Moon `0x08022D6C`).

| Function | Address | Contract the wrapper keeps |
|---|---|---|
| `SideRecordSubHp28` | `0x08022D68` | record of side r0 (`0x020374B0` + 0x1B0 x side), +0x28 minus r1, floor 0; r2 = the record |
| `BattleMegaManSubHP` | `0x0800AB9E` | the side record loses amount << 7, then actor+0x24 loses amount, floor 0 |
| `BattleCanMove`, `Kin`, `Third` | `0x0800AD2A`, `AD54`, `AD7E` | status masks `0x5040`, `0x1040`, `0x105040`; panel type 0x0A blocks unless status bit 0x20 |
| `BattlePanelDirection` | `0x0800AF90` | 5 returns; r0 = 0..4 |
| `BattleInvisStep`, `InvisOnHit`, `Hide`, `Show` | `0x0800C0DA`, `C110`, `C126`, `C13C` | timer coll+0x1A, status bit 4 |
| `ElemWeaknessShift` | `0x08012C94` | byte of the table at `0x08012CA4` |
| `EmotionDamageScale` | `0x08012CC0` | calls the `BattleGetEmotion` wrapper of `navi_stats.c` |
| `PanelElemBonusDamage` | `0x08012CF2` | element 1 on panel type 6, or 3 on type 7: the halfword at attack+0x1E |

### Declined inputs (the asm runs)

| Function | Declined |
|---|---|
| all that take r5 | actor or status struct not aligned EWRAM, or overlapping |
| `SideRecordSubHp28`, `BattleMegaManSubHP` | side 2 or above; an amount that overflows the C's signed subtraction |
| `BattleCanMove*`, `PanelElemBonusDamage` | a panel outside the field (the asm reads address 0); for the bonus, a record outside RAM or at an odd address |
| `BattlePanelDirection` | a coordinate difference that overflows 32 bits |
| `BattleInvisStep` | the step from 1 to 0, which plays SFX 0xB0 (`PlaySoundEffect` is not modelled) |
| `ElemWeaknessShift` | element 5 or above |
| `EmotionDamageScale` | a record outside RAM; side 2 or above when the emotion is read |

## Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function, RS and BM | **0 mismatches**; all 13 called. Declined (the same in both ROMs): `SideRecordSubHp28` 46 of 600 (300 of the calls are nested ones), `BattleMegaManSubHP` 22, CanMove 6 to 8, `Direction` 1, `InvisStep` 44, `Weakness` 39, `Scale` 15, `PanelBonus` 21 |
| Mutation, each of the 13, 30 fuzz calls | all caught |
| Corpus `--hle check`, all hooks | 270 rows, 0 mismatches in all three runs (RS walk 217,850 calls, BM battle 344,448, RS forced 259,581); no declines in this batch |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| `smoke -k hle`, Python (451 s) and Rust (525 s) | identical: PASS, 1,989,208 calls of 270 functions, 94 required |
| GCC `-std=c11 -Wall -Wextra` | clean |

Fuzz scratch: `0x02024400..0x020247FF`. The fuzz also writes the navi stats, the panel grid and the two side records.

The corpus reaches **1 of the 12** rows: `BattleInvisStep`, 0 / 84 / 116 calls (RS walk, BM battle, RS forced), all compared and matching (the timer never runs out there, so nothing is declined). It is the only hook marked `required`. The other 12 functions are proven by the fuzz only.

Cycle charges: `--hle probe` median for `BattleInvisStep` (63); estimates for the other 12, which no corpus run calls.

## Later: relax batch (2026-12-28)

Some of the declines listed here were dropped once the C took any input; see [hle-relax.md](hle-relax.md).
