# Plan C-4, batch 3a: shared battle AI helpers and the Mettaur (2026-12-27)

Batch N12 of the [hook batch survey](../../plan/decomp/07-batch-survey.md). The harness, the per-call proof, the fuzz and the diff are those of [hle-c4.md](hle-c4.md) and [hle-c3.md](hle-c3.md).

**Result:** 21 more functions, 385 hooks in all. All 21 match the asm on random inputs in both versions, and the 3 that the corpus runs reach match in the game. No change to the decomp C; where it differs from the asm it is not used or the inputs are declined (below).

The area file is `ports/common/hle/enemy_ai.c`. `ports/pc/CMakeLists.txt` gains `core_enemy_ai_rom.c`, `core_battle_action_rom.c`, `core_obj_hud_rom.c` and `core_soul_bonus_rom.c`. The Mettaur functions (`0x080Bxxxx`) are `0xC` later in Blue Moon; the others are at the same addresses.

## Functions

| Hook | Address | Contract the wrapper keeps |
|---|---|---|
| `AiTargetRow`, `AiTargetColRow` | `0x0800A17A`, `A192` | push {lr}; the FindPlayer call (`0x0800C456`) rebuilt in the wrapper |
| `AiInRangeExclusiveLow`, `AiInRangeInclusive` | `AE10`, `AE30` | r0 = r3 = 1/0, flags of `adds r0, r3, #0` |
| `AiSetRequestBits`, `AiClearRequestBits` | `BFB6`, `BFC0` | r1 = the new word, r3 = the AI struct |
| `AiGetRequestBits`, `AiGetRequestBits2` | `BFCA`, `BFD0` | the two copies |
| `AiCurrentQueuedChip` | `BFD6` | `RomBattleCurrentQueuedChip`; NZCV all clear |
| `NaviPaletteIndex` | `BFFE` | all paths, with `0x0800B95E` (Soul) and the side karma |
| `KarmaPaletteTier` | `C052` | `RomKarmaToPaletteIndex` |
| `AiTakeSideData` | `C09A` | writes `[r5+0x58]` |
| `MettaurDecideState` | `0x080B36E8` | queue head, status, player row |
| `MettaurChaseStep`, `MettaurIdleDispatch`, `MettaurWanderStep` | `B3758`, `B3786`, `B37A0` | the move state machine runs inside them |
| `MettaurConfusedWait` | `B37C0` | RNG 2 in 16, else a 50-frame wait |
| `MettaurNextChaseRow`, `MettaurPickRandRow`, `MettaurPanelMasks` | `B37F8`, `B3824`, `B3878` | call `PanelMatchesMasks` |
| `MettaurMoveStep` | `B38B0` | all four cases, with CanMove, the panel reservation and `BN4_SPAWN_EFFECT` |

Hooked callees of other areas are run through their table rows. `0x0800C456` and `0x0800F5A6` are batch N8's: the wrapper calls the same C without hooking them.

**Which C for the duplicated helpers:** `core_navi_pal_rom.c` for `BFD6`, `BFEA`, `BFF4` and `C052` (cprep9 D2). `BFEA` and `BFF4` were already hooked (N3) and are only called. `C09A` keeps `RomAiTakeSideData`, where the side is a byte in the asm too.

**r6 = r5 + 0x80:** the Mettaur's decision functions write through r6. `0x080B36B4`, which dispatches to them, sets it that way; any other r6 is declined.

## Where the C and the asm differ (for Gemini)

| C (`core_enemy_ai_rom.c`) | asm | Here |
|---|---|---|
| `RomGbaPanelReserve` / `Unreserve` use `0x02037A10 + (row-1)*0xA8 + (col-1)*0x1C` | `GetPanelPtr`: `0x0203AC70 + (row*8 + col)*0x20`, reserver at `+0x14` | `RomPanelReserve` / `Unreserve` of `core_obj_hud_rom.c` |
| `RomGbaActorSnapPosToPanel`: x = `(col*40-20) << 16`, y = `(row*24+54) << 16` | x = `(col*40-140) << 16`, y = `(row*24-20) << 16`, col and row sign-extended | the `BattlePanelToWorld` hook |
| `RomEnemyMettaurMoveCase0`, `Case1`, `MoveStep` use the two above | | rebuilt in the wrapper; `Case2`, `Case3` are used |
| `RomEnemyMettaurPanelFlags` masks the side with 1 | reads past the two mask pairs | side above 1 declined |
| `RomBattleCurrentQueuedChip` gives `0xFFFF` past the queue | reads on | index 39 and up declined |
| `RomAiTargetRowOrSelf` gives the own row for a target outside EWRAM | reads it | declined |

Also declined, as inputs the game does not make: misaligned or non-EWRAM actor structs, navi stat sides above 1, a Soul number from 15 up, a substate outside the jump tables, a level of 6 or more when the move cooldown is read, and a panel outside the field where CanMove reads it.

## Results

| Check | Result |
|---|---|
| Fuzz of all 385 hooks: RS walk at 300 calls each, BM battle at 200 (at 300 it ran past the 900 s limit on a loaded machine) | **0 mismatches**, every new function called. Declined among the new ones: 358 (RS), 241 (BM) |
| Mutation, each of the 21 (`--hle-mutate`, 20 fuzz calls, with `GetRNG`) | all 21 caught |
| Game corpus, `--hle check` | 0 mismatches in all three runs, with the inputs of [hle-c2-gate.md](hle-c2-gate.md) (table below) |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..1727, RS forced 6..802 (the reference frames) |
| Smoke `-k hle`, Python and Rust | both pass with the same line: 2,211,806 calls of 385 functions match the asm (RS, BM), the broken `GetRNG` is caught |
| GCC `-Wall -Wextra` | clean |

| Function (`--hle check` calls) | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `AiGetRequestBits2` | 0 | 84 | 116 |
| `NaviPaletteIndex` | 0 | 85 | 117 |
| `KarmaPaletteTier` | 0 | 85 | 117 |

The other 18 are proven by the fuzz only. `required` is set on these three. A scripted battle against a Mettaur would give in-game calls.

Cycle charges are `--hle probe` medians for the three (6, 397 in all, 20) and estimates elsewhere.

With only a few hooks installed (the mutation runs), the object list is not in the state the spawn needs and `MettaurMoveStep` declines its can-move path; the full fuzz covers it.

## A harness limit (for the integrator)

Check mode allows unpredicted writes in the 128 bytes of dead stack below the entry `sp` (`BIOS_SCRATCH_DEAD`, `hle_core.c`), for the BIOS calls under a hook. `MettaurIdleDispatch` sits five frames above the spawn's zero fill, so the BIOS's `CpuSet` frames land lower: with the spawn under it, the Blue Moon fuzz at 200 calls (the smoke test's) reported 2 mismatching bytes at `sp - 0x84` in one call, in dead stack. The same run with the window at `0x100` (a temporary build, not committed) reports 0 mismatches. The fuzz therefore runs the dispatcher with the Mettaur unable to move; the spawn path stays fuzzed through the wander, chase and move hooks. Widening the window would let that line go. A check-mode run of a real Mettaur battle could report the same false mismatch.

## Not hooked, next to this batch

| Function | C | Why |
|---|---|---|
| `0x0800C078` (special palette index) | `core_enemy_ai_rom.c` | not one of the batch's rows |
| `0x0800C08E` (apply the navi palette) | `core_enemy_ai_rom.c` | batch N14's |

## Fuzz scratch

`0x02024800..0x02024BFF`: actor, status and AI structs, a stand-in toolkit (`sl`) with a battle state, and a target actor. The fuzz also writes the navi stats, the chip queues, the panel cells and the special-mode byte, and spawns objects in the game's pools.
