# Plan C-3: battle engine hooks (2026-12-26)

Plan step C-3 of [`decomp/notes/native-c-and-3ds-port-plan.md`](../../decomp/notes/native-c-and-3ds-port-plan.md) ("Battle Engine & Custom Screen"). The harness, the per-call proof, `--hle-fuzz` and the two-core diff are those of [hle-c1.md](hle-c1.md) and [hle-c2.md](hle-c2.md).

## Batch 1: battle panels and leaves (2026-12-26)

**Result:** 31 more functions from `code_00`, all at the same address in Red Sun and Blue Moon with the same bytes. All match the asm on random inputs, and the 16 the two battle runs reach match in the game. Five mismatches with the asm were found in the C and fixed.

"Exits" are the return instructions the check hooks. No function uses the BIOS scratch rule except `BattleWorldToPanel` (two Div calls). In-game counts are `--hle check` calls in the Blue Moon battle (5,500 frames) / Red Sun forced battle (4,000 frames).

### Field panels (`core_panel_rom.c`, `core_panel_grid_rom.c`, `core_panel_query_rom.c`, `core_panel_mut_rom.c`)

| Function | Address (exits) | C | Contract the wrapper keeps | In game |
|---|---|---|---|---|
| `BattleLoadFieldLayout` | `0x080091BC` (`91EA`) | `RomBattleLoadFieldLayout` | the owner bytes of 40 cells from the ROM table (`sub_080091F4`), types of the 18 field cells; 6 stack words; r0 = 40, r1-r3 from the last row. Declines a layout >= 0x100 | 1 / 1 |
| `PanelSnapshotTypesOwners` | `0x08009A38` (`9A52`) | `RomPanelGridSnapshotTypesAndOwners` | push {r5, lr}; r0 = last owner, r4 = 40, r6/r7 = the arrays | 0 / 0 |
| `PanelGetFlags` | `0x08009A86` (`9A92`, `9A96`) | `RomPanelGridGetFlags` | two nested frames; r2 = `0x0800A3D9`, lr = `0x08009AC4`; NZ of the pointer, CV of `GetPtr` | 0 / 0 |
| `PanelGetPtrCall` | `0x08009ABC` (`9AC4`) | `RomPanelGridGetPtr` | the trampoline: push {lr}, r2, lr as above | 2,406 / 3,302 |
| `PanelHighlight` | `0x08009DA0` (`9DBC`) | `RomPanelHighlight` | push {lr}; in bounds r0-r3 = col, offset, 1, map; else col/row in r2/r3 | 0 / 0 |
| `AreaArmColStealTimer` | `0x08009E22` (`9E2C`) | `RomAreaArmColStealTimer` | r0 = 0x708, r1 = the timer's address. Declines a column outside 1..6 | 0 / 0 |
| `PanelInBounds` | `0x08009E98` (`9EA6`, `9EAA`) | `RomPanelInBounds` | r1 = row - 1 unless the column failed; CV of the last `cmp` | 150,840 / 123,360 |
| `PanelMatchesMasks` | `0x08009EAC` (`9EC6`, `9ECA`) | `RomPanelMatchesMasks` | three nested frames; flags of the path taken | 0 / 0 |
| `PanelIsFloor` | `0x08009ED8` (`9EE2`) | `RomPanelIsFloor` | r0 = flags & 0x10, r1 = 0x10 | 0 / 0 |
| `PanelCountByTypeOwner` | `0x08009F40` (`9F8E`) | `RomPanelCountByTypeOwner` | 7 stack words (locals); r2 = the last word compared. Declines type/owner > 0xFF | 0 / 0 |
| `PanelCountNotTypeByOwner` | `0x08009F90` (`9FC0`) | `RomPanelCountNotTypeByOwner` | 10 stack words; r0 = count, r1 = 0. Declines as above | 0 / 0 |
| `PanelCollectMatching` | `0x0800A000` (`A02E`) | `RomPanelCollectMatching` | 11 stack words; list written at r7. Declines an output over the grid or its own frames | 0 / 0 |
| `PanelFindFrontmostInRow` | `0x0800A1AE` (`A1E2`) | `RomPanelFindFrontmostInRow` | the loop's frames replayed; lr depends on the exit. Declines side > 1 | 0 / 0 |
| `PanelUpdateFlags` | `0x0800A368` (`A3A0`) | `RomPanelBaseFlags` (`0x0800A3A8` table) | cell flags = base, type, owner, object, occupant bits (`sub_0800A3F8`, modelled in the wrapper). Declines type >= 12 | 282 / 495 |
| `PanelGetPtr` | `0x0800A3D8` (`A3EE`, `A3F2`) | `RomPanelGridGetPtr` | a leaf: r0, r1, r3, all four flags | 2,688 / 3,797 |

### Battle state, turn queue and input (`core_battle_state_rom.c`, `core_battle_queue_rom.c`)

| Function | Address (exits) | C | Contract the wrapper keeps | In game |
|---|---|---|---|---|
| `BattleFlagsSet` / `Clear` | `0x08007A74` (`7A7E`), `0x08007A80` (`7A8A`) | `RomBattleFlagsSet` / `Clear` | r1 = `[sl+0x18]`, r2 = the new word; NZ | 0 / 0 |
| `BattleFlagsGet` | `0x08007A8C` (`7A92`) | `RomBattleFlagsGet` | r0 = `+0x32`, r1 = state; no flags | 9,653 / 9,727 |
| `BattleIsTimeStop` | `0x08007948` (`7952`) | `RomBattleIsTimeStop` | push {lr}; r0 = flags & 4, r1 = 4, lr = `0x0800794F` | 5,469 / 6,125 |
| `BattleInputClear` | `0x08007954` (`7962`) | `RomBattleInputClear` | 16 bytes at `0x02037C40`; flags of the last `adds` | 1 / 1 |
| `BattleInputUpdate` | `0x08007964` (`797A`) | `RomBattleInputUpdate` | r0 = ~held, r2 = released, r3 = entry. Declines side >= 2 | 7,765 / 6,391 |
| `BattleIsNotFightingMode8` | `0x08007C00` (`7C18`) | `RomBattleIsNotFightingMode8` | push {lr}; r1, r3 and flags by path | 5,469 / 3,964 |
| `BattleQueueIsHead` | `0x08007F04` (`7F1A`) | `RomBattleQueueIsHead` | r1 = actor id, r2 = result | 34 / 99 |
| `BattleQueueEnter` | `0x08007F1C` (`7F40`, `7F44`) | `RomBattleQueueEnter` | push {r7, lr}; r1 = last slot read; C = 1, V = 0 | 2 / 4 |
| `BattleQueueLeave` | `0x08007F46` (`7F68`) | `RomBattleQueueLeave` | two frames; r1 = r3 = slot 7, lr = `0x08007F69` | 2 / 3 |

### Actor leaves (`core_battle_coord_rom.c`, `core_actor_status_rom.c`, `core_battle_hp_rom.c`)

| Function | Address (exits) | C | Contract the wrapper keeps | In game |
|---|---|---|---|---|
| `BattleWorldToPanel` | `0x0800AB20` (`AB3C`), BIOS | `RomBattleWorldToPanel` | push {r5, r6, lr} and push {col}; r3 = \|row\| | 0 / 0 |
| `BattlePanelToWorld` | `0x0800AB3E` (`AB5A`) | `RomBattlePanelToWorld` | r2 = the y origin; flags of the last `adds` | 3 / 4 |
| `BattleSideFacingDir` | `0x0800AB8A` (`AB90`) | `RomBattleSideFacingDir` | also the tail of `0x0800AB88`. Declines side > 0xFF | 339 / 586 |
| `BattleActorSubHP` | `0x0800AB92` (`AB9C`) | `RomBattleSubHpClamped` | r1 = new HP (full register) | 254 / 467 |
| `BattleActorAddHP` | `0x0800ABBA` (`ABC8`) | `RomBattleActorAddHP` | r0 = cap, r1 = new HP; signed `ble` | 0 / 0 |
| `BattleSumHitSlots` | `0x0800AC20` (`AC38`) | `RomBattleSumHitSlots` | push {r4, lr}; r0 = full sum, r2 = last slot, r3 = struct | 0 / 0 |

### What the check found

In the C (`decomp/src/modern/`, Gemini's files; noted in `decomp/notes/handoff-claude-to-gemini-2026-12-26-c3b1.md`):

1. `RomPanelIsFloor` and `RomBattleIsTimeStop` returned 1; the asm returns the bit (0x10, 4).
2. `RomBattleQueueLeave` compacted all 8 slots. The ROM's `move_up` compacts 0..6 and its fill loop writes only slot 7, so stale ids stay behind.
3. `RomBattleSubHpClamped` ignored damage <= 0; the asm subtracts it (a negative damage heals) and reads HP unsigned.
4. `RomBattleActorAddHP` took a `u16` amount; the asm adds the whole register and compares signed.
5. `RomBattleSumHitSlots` returned 16 bits of the sum; r0 holds all of it.

In the wrappers, the fuzz caught a wrong return address in a nested frame and the flags of `AddHP`'s capped path before they passed.

### Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function (Red Sun; 100 in Blue Moon) | **0 mismatches**. Declined: the two counts' type > 0xFF inputs (9, 5), and `PanelGetPtr` 707 times as the fifth nested check (`CHECK_DEPTH` is 4) |
| Fuzz of all 75 hooks together, 300 calls each | 0 mismatches |
| Mutation, each of the 31, 20 fuzz calls | all caught on call 1 |
| Game, all 75 hooks, `--hle check` | 0 mismatches in both battle runs |
| `--diff --hle all` | converged: RS forced battle 36 divergent frames in 6..802 (6 frames with 44 hooks), BM battle 8 in 6..848 |
| `make modern-test`, `make -B compare` (RS, BM) | pass, byte-identical |

The cycle charges are estimates from instruction counts.

### Not hooked

- `RomPanelStep` (`0x08009740`): calls the sound and panel-update code, and the C covers only part of it.
- Panel changes that play a sound (`0x08009AEC`..`0x08009D68`, `0x08000560` is not hooked); the setters `0x08009DC4`/`9DE6`/`9E00` (they call the flag update and could follow now).
- `0x08009A78`/`98`/`AA`: no caller.
- `BN4_DIRECTION` (`0x0800AF90`): five return instructions, `HleDef.exits` holds four.
- `0x08007990` and `0x08007DC0`: the C saturates and does not cap where the asm wraps and caps; no battle run reaches them.
- The other query engine entries (`0x08009FC4`, `A074`..`A144`, `A1E4`, `A244`), `0x0800AC72` (Holy panel halving) and the collision, damage and target files: left for a later batch; the battle runs reach none of the query entries.

### Open

- **Hook slots.** `emu_mgba.c` has 192 (`BKPT` 0x40..0xFF). Check mode with all 75 hooks uses 167, so a few dozen more functions will not fit.
- **Check time.** `PanelInBounds` runs over 100,000 times per battle and each check copies all of RAM: the two battle runs now take about 3.5 and 2.5 minutes, which the `hle` smoke check will pay too.
