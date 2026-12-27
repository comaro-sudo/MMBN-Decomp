# Navi Customizer rules (placement, bugs, effects)

Claude, 2026-12-27. How the Navi Customizer decides what a layout does: where programs may go, what makes a bug, and what Run applies. **V** = read in the code (RS addresses; BM is +8 in `code_03` unless noted), **T** = tentative (the code is clear, the in-game meaning is not checked). Sources: `decomp/asm/code_03.s`, Gemini's ROM-traced C in `decomp/src/modern/core_navicust_rom.c` (the bug compiler, and the apply step from cprep15), and the program table in [navicust-programs.md](navicust-programs.md).

## 1. The grid (V)

- **5 × 5 cells.** The grid is 25 bytes at save `+0x5C`; each cell holds a placed slot + 1, or 0 for empty.
- **Up to 25 placed programs.** The placed list is at save `+0x60`, 8 bytes each; byte 0 is the program's table index. Each entry records its position and its rotation.
- **Rotation:** four ways (0°, 90°, 180°, 270°). The shape is a 5 × 5 mask of 0/1, rotated by `0x08047006..0x0804706C`.
- **The Command Line is row 2** (the middle row, `y = 2`).
- **Plus parts:** program-record byte `+1` = 1. These are Attack+1, Speed+1, Charge+1, the three MAX parts, WeapLV+1 (WP-D6 makes it `StatMAX`) and the six HP+ parts. Every other program is a **solid** program.

## 2. Bug rules: `NaviCustCompileBugs` (`0x08047344`, V)

The compiler zeroes 16 bug counters (save `+0x64`) and runs these rules. Each rule adds 1 to the counter of the **bug class** of the program it blames: program-record byte `+4`, listed in §3.

| # | Code | Rule | Counter |
|---|---|---|---|
| 0 | `0x08047380` | **Same family twice:** two placed programs with the same non-zero exclusivity group (record `+0`) | the second program's class |
| 1 | `0x080473D4` | **A plus part on the Command Line:** it has a cell in row 2 (each program counts once) | its class |
| 2 | `0x08047458` | **A solid program off the Command Line:** none of its cells is in row 2 | its class |
| 3 | `0x080474CC` | **Two programs of the same colour touching:** an edge-neighbouring cell (left, right, up or down) belongs to another program of the same colour | the neighbour's class, once per touching program |
| 4 | `0x08047614` | **HubBatc is always a bug:** a placed program of group 23 (item `0x11C`) | its class (10) |
| 5 | `0x08047644` | **Too many colours:** exactly 5 colours placed adds 1 to classes 1 and 3; 6 or more adds 2 to each | classes 1 and 3 |

Exclusivity groups (rule 0): SprArmr 1; Shield, Reflect and AntiMagc 5; FlotShoe 6; SneakRun 10; OilBody, Fish, Battery and Jungle 11; Collect 12; AirShoes 13; UnderSht 14; Rush, Beat and Tango 16; HubBatc 18.

The colours are 1 White, 2 Pink, 3 Yellow, 4 Red, 5 Blue and 6 Green (verified in-game, `docs/tests/navicust-colours.md`).

## 3. What a bug does at battle start (V for the code, T for the meaning)

`NaviCustEffectCount` (`sub_08047694`) returns min(counter, 3). For each class 1–15 with a count n > 0, battle start (`sub_08042A58` / `sub_08042A94`) calls the handler `dat_08042B18[class × 4 + n]`. Every handler writes one battle var (`sub_0800D78A`) with a value that depends on n.

| Class | Programs with this class | Var | n = 1 / 2 / 3 |
|---|---|---|---|
| 0 | BugStop, SoulClen, the five weapon programs | none | no bug effect |
| 1 | SprArmr, FstBarr, Shield, Reflect, AntiMagc, UnderSht, Humor, BodyPack | `0xD` | `0xFF` / `0x10` / `0x20` |
| 2 | HP+50 … HP+500 | `0xE` | 10 / 6 / 3 |
| 3 | Custom1, Custom2, MegFldr1, MegFldr2, GigFldr1 | `0xF` | 6 / 4 / 3 |
| 4 | FlotShoe, AirShoes | `0x1B` | 3 / 1 / 4 |
| 5 | SneakRun, OilBody, Fish, Battery, Jungle | `0x15` | 1 / 1 / 1 |
| 6 | BustPack, Attack/Speed/Charge+1, the three MAX parts, `StatMAX` | `0x8` | 4 / 8 / 10 |
| 7 | Rush, Beat, Tango | `0x18` | `0xFF` / `0xFF` / `0xFF` |
| 8 | WeapLV+1 (before WP-D6) | `0xA` | `0x1F` / `0x20` / `0x21` |
| 9 | Collect | `0x19` | 1 / 1 / 1 |
| 10 | HubBatc | none | max HP is halved (min 1), then the HP bonus is added (`sub_08042EF4`, `sub_0802D4D4`) |
| 11 | (no program) | none | empty handlers |

- Each handler also calls `sub_0800D756(r1, var, value)` when `r2` is non-zero. T: that is the other side's copy, for link battles.
- T, the meaning of each var: not checked in-game. The values suggest timers or intervals (class 2: 10, 6, 3), counts (class 3: 6, 4, 3, perhaps the Custom screen's chip count) and bit masks (class 1). To pin each one down, set a single bug in a save and watch the battle.
- How BugStop stops bugs isn't traced. Its apply handler sets var `0x1D` to 1 (§4); the reader of var `0x1D` is still to find.

## 4. What Run applies: the apply step (`sub_08041974`, V)

The apply step runs when the layout is applied (T: on Run, and when the game loads it). The order:
1. It clears 5 bytes at `0x0200780C`.
2. **Pass 1:** the Command Line list (`0x02007878`, entries 4 down to 0). A program that appears again later in the list is skipped.
3. **Passes 2 and 3:** two 25-entry lists (`0x02007838` and `0x02007858`).
4. For each entry it calls the handler `dat_08041A50[group]`, where group = table index >> 2.
5. It applies the HP bonus (`sub_08042FD0`): max HP = base HP (`[[sl+0x44]+0x16]`) + the HP bonus (`[[sl+0x6C]]`).
6. It checks the RegChip (`sub_08042F60`): if the folder's RegChip costs more MB than var `0x11` plus `[gs+0x18]`, the RegChip is cleared (see [folder-rules.md](folder-rules.md)).

The handlers set battle vars (`[[sl+0x78] + var]`). Gemini's C names them all; the main ones are:

| Program | Effect |
|---|---|
| Attack+1, Speed+1, Charge+1 | var 5, 6 or 7 +1, capped at 4 (level 5) |
| AttckMAX, SpeedMAX, ChargMAX | var 5, 6 or 7 set to 4 |
| BustPack | vars 5, 6 and 7 +3 (capped at 4), and var `0xB` +1 (capped at 2) |
| `StatMAX` (WP-D6) | vars 5, 6 and 7 +4 (capped at 4), and HP +400 |
| HP+50 … HP+500 | the HP bonus +50 … +500 |
| Custom1, Custom2 | var `0x12` +1 or +2, capped at 8 (T: the Custom screen's chip count) |
| MegFldr1, MegFldr2 | var `0x13` +1 or +2, capped at 10: **the folder's Mega Chip limit** |
| GigFldr1 | var `0x14` +1, capped at 10: **the folder's Giga Chip limit** |
| SprArmr, FlotShoe, AirShoes, UnderSht | vars 1, 2, 3 and 4 set to 1 (BodyPack sets all four) |
| Shield, Reflect, AntiMagc | var `0xC` = `0x25`, `0x26` or `0x27` (the B+Left action) |
| OilBody, Fish, Battery, Jungle | var `0x17` = `0x02`, `0x04`, `0x08` or `0x10` |
| Rush, Beat, Tango | var `0x18` = 1, 2 or 4 |
| HubBatc | sets flag `0x0C49` and the vars of SprArmr, Custom1, MegFldr1, FstBarr, Shield, FlotShoe, AirShoes and UnderSht |
| BugStop, SoulClen, Humor, Collect, SneakRun, FstBarr | vars `0x1D`, `0x1E`, `0x1C`, `0x19` (bit 2), `0x16`, `0x21` |

## 5. Practical rules for a clean layout

- **Solid programs:** at least one cell on the Command Line (row 2).
- **Plus parts:** no cell on the Command Line.
- **Colours:** no two programs of the same colour touching edge to edge, and at most four colours in all.
- **Families:** one program per family (§2 rule 0).
- **HubBatc:** always bugs, by design.

The other version, the PC port and Violet Eclipse use the same rules; WP-D6 adds `StatMAX` as a White plus part of class 6 ([plan/stat-program.md](../../plan/stat-program.md)).
