# HLE relax batch: dropping declines the C fixes made unnecessary (2026-12-28)

Rows "Relax N3/N4" and "Relax N5/N6/N10" of [plan/decomp/06-agent-batches.md](../../plan/decomp/06-agent-batches.md),
plus the follow-ups from N8, N11 and N5 that Gemini's cprep4, cprep7, cprep13 and cprep14 made possible.
Branch `claude/relax`, base `main` at `93045ec` (521 hooks). No hook was added or removed; no decomp C changed.

A wrapper **declines** a call (returns -1, the asm runs) when its C does not model the input. Gemini's C rounds
since the N batches added 32-bit, EWRAM-address forms (`RomGba*`, `*Ex`) that model what the asm does with wide
or out-of-range inputs. This batch switches the wrappers to those forms and drops the declines they cover.

## What changed, per file

| File (batch) | Hooks | Now accepted (the C that covers it) | Still declined |
|---|---|---|---|
| `navi_stats.c` (N3) | the 10 stat getters and setters, `NaviStatsAddr`, `GetNaviStat16`, `BattleChipQueueAddr`, `BattleAiOfSide`, `EmotionRecordArm`, `BattleGetEmotion`, the 4 mood writers, `GetChipRecord` | any side and offset, odd halfword offsets (rotated `ldrh`, aligned `strh`), mood deltas above 0xFF, chip ids of 0x400 and up (cprep4 B: `RomGbaNaviStat*`, the `u32` mood and side functions, `RomGbaChipRecordAddr`) | a stat, mood or anger byte outside EWRAM |
| `map_script.c` (N4) | `SetEventFlagRange`, `ClearEventFlagRange`, `TestEventFlagRangeAll`; ops `03`, `05`, `1C`, `1D` | counts of 0 or less (one pass), flag ids from 0x1F00 up, register offsets past the 0x34-byte VM and odd ones (cprep4 A: `RomGbaEventFlag*Range`, `RomGbaVmReadRegU16`, `RomGbaMsOp03/05/1C/1D`) | flag bytes outside EWRAM; more than 0x1F00 passes (harness cost); ops `04`, `06`, `1E`, `1F` and the flag lists keep the old bounds (no EWRAM form of their C yet) |
| `rng_flags.c` (C-1) | `TestEventFlag`, `SetEventFlag`, `ClearEventFlag`, `ToggleEventFlag` | any 32-bit id (cprep4 A1: `RomGbaEventFlag*`) | a flag byte outside EWRAM |
| `npc_vm.c` (N6) | ops `04`..`07` | flag ids from 0x1F00 up (cprep7 A1: `mem.ewram` + `flagsBaseAddr`) | a flag byte outside EWRAM |
| `cutscene.c` (N10) | ops `09`, `0D`, `0E`, `1B` | register offsets past the 0x84-byte VM, flag ids from 0x1F00 up (cprep7 A1, A4: `RomGbaCsOp09/0D/0E/1B`) | a byte outside EWRAM or on the dead stack |
| `actor_status.c` (N11) | `SideRecordSubHp28`, `BattleMegaManSubHP`, `BattlePanelDirection`, `ElemWeaknessShift` | any side and amount, overflowing coordinate differences, elements past the 5 x 5 table read from the bus (cprep13 B1-B3: `RomGbaSideRecordSubHp28Ex`, the compare form of `RomBattlePanelDirection`, `RomGbaElemWeaknessShiftEx`) | a side record outside EWRAM; the record overlapping the actor |
| `soul_rules.c` (N8) | `BattleFindPlayer`, `SoulChipSpecialBonus`, `SoulProtoSwordBonus`, `ChipCheckKarmaHeld480` | sides and Souls above 0xFF, chip ids of 0x400 and up (cprep14 B8: the `*Ex` forms; the record bytes are read from the bus) | the hand-queue walk keeps its slot-6 bound (cprep20 put it back into the C) |
| `custom_screen.c` (N5) | `CustomMarkUsedSoulBit`, `CustomHandHasDeckOff`, `CustomDealHandFromDeck` | Soul shifts of 32 and up, any mask in r7 and a hand of 0 (cprep7 D2, D3: `RomCustomHandHasDeckOffEx`); `CustomDealHandFromDeck` passes its own `r7 = 0x200` to it | see "Not done" |

The fuzz sends the formerly declined inputs about one call in four. The flag writers' far ids stay within
0x400-0x1000 bytes of the flag bytes, so the asm's own stores cannot wreck the run.

## Two wrapper bugs the fuzz found (fixed)

The first gate run failed on the fuzz only (4 bad rows in each language's run); the game corpus, diffs, decomp
and PET runs passed.

- **Mood writers, `r1`:** with a delta wider than a byte, the asm leaves `r1` = the full 32-bit sum (or
  difference) when it does not clamp; only `strb` truncates. The wrapper reported the stored byte. Fixed in
  `navi_stats.c`. The flags were already right once the compare is signed (`bgt`/`blt`), which this batch
  also changed.
- **`CustomHandHasDeckOff`, C flag:** for a hand of 0 the walk starts at `r3 = -2`, so the last `subs r3, #2`
  does not borrow and leaves C = 1; the wrapper always cleared C on "not found". Fixed in `custom_screen.c`.

## Where the game's declines come from (traced)

A temporary trace (removed before the commit) logged the source line of every decline during the three corpus
runs. **No game decline is a C difference.** Of the relaxed hooks only `TestEventFlag` and `GetChipRecord`
show game declines (7,350 and 4, the same before and after), and both come from the harness `skip` path: neither
wrapper has a decline left. The rest:

| Hook | Declines per run | Why |
|---|---|---|
| `CopyWords`, `CopyHalfwords`, `DmaQueue_Process`, `SoundQueue_Process` | thousands | harness: copies to VRAM/PRAM, DMA, sound |
| `TestEventFlag` | ~3,400-3,900 (battle runs) | the harness skips the hook (its `skip` path counts as a decline); the wrapper itself never declined |
| `CustomHandleInput` | 41-146 | keys that play a sound or open a dialogue; Up/Down that find a slot (scope) |
| `CustomRedrawChipWindow` | 1-106 | phase 4 with no Unite: calls an unhooked routine (scope) |
| `CustomStepUniteArrow` | 9 of 19 | the drawing steps call the unhooked IWRAM tilemap copy (harness) |

## Not done (left for a later batch)

- `custom_screen.c`: `ComputeRefillCount` with a negative count, `RecomputeSelectable` with 5 picks (needs
  `RomCustomRecomputeSelectableEx`'s stack inputs), `DeckShiftLeft` at the list's end (cprep7 D4-D6). Their
  wrappers model more registers than the C returns, so each needs a closer look.
- `cutscene.c` ops `02`/`03` (counter in the wait bits, cprep7 A3/A5), `0A` (pc outside ROM, A6), `11`/`12`
  (slots below 0x1C and unaligned, A7/A8).
- `map_script.c` op `07` and ops `24`-`26` (unaligned and non-RAM loads/stores through the bus callbacks of
  `RomMapScriptMemView`), and EWRAM forms of ops `04`/`06`/`1E`/`1F` and the flag lists (no such C yet: for
  Gemini).
- `sprite_loader.c` (the `*Ex` loaders) and the move of wrappers to the canonical C copies (cprep9 D2).
- The cutscene frame stepper `0x0802CFF2`.

## Results
Gate of record: `mmbn-qa gate` on `claude/relax` (base `93045ec`), 2026-12-28. **PASS, 22 of 22, 52m12s.**

| Step | Result |
|---|---|
| fuzz RS, fuzz BM | 521 rows each, 0 bad |
| corpus walk RS, battle BM, forced RS | 0 bad |
| diffs | converged on the reference ranges (6..2185, 6..1727, 6..802) |
| GCC, `hle/*.c` | 24 files, 0 fails |
| decomp | modern-check OK (154 files), modern-test ALL PASSED, RS and BM byte-identical |
| smoke Python = Rust | 2,679,901 calls of 521 functions match the asm (RS, BM) |
| PET | converged, RS 6..5853, BM 6..5852 |
| Wii U | `emu_mgba.c` unchanged |

The first gate run failed on the two wrapper bugs above (4 bad fuzz rows per language, and the smoke); this is
the second run, after the fixes.

**Mutations:** all 46 hooks the batch touched were rerun with `--hle-mutate` (20 fuzz calls each): 46 of 46
caught. After the two fixes the 4 changed hooks (`MoodAddClampedFF`, `MoodAddClampedFE`, `MoodSubClamped1`,
`CustomHandHasDeckOff`) were mutated again: 4 of 4 caught.

**Declines,** baseline (`f0ab6b4`, the RT-3 logs) against this branch. Total fuzz declines 7,274 → 3,358; game
declines (walk, battle, forced) 7,354 → 7,354; no bad rows.

| Hook | fuzz RS calls / declined, before -> after | fuzz BM calls / declined, before -> after | game declined (3 runs), before -> after |
|---|---|---|---|
| `BattleAiOfSide` | 1748 / 31 -> 1739 / 0 | 1748 / 31 -> 1739 / 0 | 0 -> 0 |
| `BattleChipQueueAddr` | 1800 / 39 -> 1800 / 0 | 1800 / 39 -> 1800 / 0 | 0 -> 0 |
| `BattleFindPlayer` | 1598 / 11 -> 1598 / 0 | 1598 / 11 -> 1598 / 0 | 0 -> 0 |
| `BattleGetEmotion` | 779 / 35 -> 770 / 0 | 779 / 35 -> 770 / 0 | 0 -> 0 |
| `BattleMegaManSubHP` | 300 / 22 -> 300 / 0 | 300 / 22 -> 300 / 0 | 0 -> 0 |
| `BattlePanelDirection` | 351 / 1 -> 351 / 0 | 351 / 1 -> 351 / 0 | 0 -> 0 |
| `ChipCheckKarmaHeld480` | 300 / 43 -> 300 / 24 | 300 / 43 -> 300 / 24 | 0 -> 0 |
| `ClearEventFlag` | 2559 / 8 -> 2358 / 23 | 2557 / 8 -> 2356 / 23 | 0 -> 0 |
| `ClearEventFlagRange` | 600 / 32 -> 600 / 0 | 600 / 32 -> 600 / 0 | 0 -> 0 |
| `CsOp09_WaitRegEq` | 300 / 21 -> 300 / 12 | 300 / 21 -> 300 / 12 | 0 -> 0 |
| `CsOp0D_WaitFlagSet` | 300 / 14 -> 300 / 7 | 300 / 14 -> 300 / 7 | 0 -> 0 |
| `CsOp0E_WaitFlagClear` | 300 / 19 -> 300 / 6 | 300 / 19 -> 300 / 6 | 0 -> 0 |
| `CsOp1B_JumpIfRegEq` | 300 / 20 -> 300 / 12 | 300 / 20 -> 300 / 12 | 0 -> 0 |
| `CustomDealHandFromDeck` | 300 / 0 -> 300 / 0 | 300 / 0 -> 300 / 0 | 0 -> 0 |
| `CustomHandHasDeckOff` | 1539 / 16 -> 1155 / 0 | 1539 / 16 -> 1155 / 0 | 0 -> 0 |
| `CustomMarkUsedSoulBit` | 300 / 5 -> 300 / 0 | 300 / 5 -> 300 / 0 | 0 -> 0 |
| `ElemWeaknessShift` | 300 / 39 -> 300 / 0 | 300 / 39 -> 300 / 0 | 0 -> 0 |
| `EmotionRecordArm` | 300 / 10 -> 300 / 0 | 300 / 10 -> 300 / 0 | 0 -> 0 |
| `GetChipRecord` | 15379 / 628 -> 15529 / 531 | 15282 / 664 -> 15411 / 555 | 4 -> 4 |
| `GetNaviStat16` | 302 / 13 -> 302 / 0 | 302 / 13 -> 302 / 0 | 0 -> 0 |
| `MoodAddClampedFE` | 300 / 35 -> 300 / 0 | 300 / 35 -> 300 / 0 | 0 -> 0 |
| `MoodAddClampedFF` | 374 / 31 -> 374 / 0 | 374 / 31 -> 374 / 0 | 0 -> 0 |
| `MoodSet` | 680 / 24 -> 680 / 0 | 680 / 24 -> 680 / 0 | 0 -> 0 |
| `MoodSubClamped1` | 420 / 33 -> 420 / 0 | 420 / 33 -> 420 / 0 | 0 -> 0 |
| `MsOp03_IfFlagSet` | 300 / 20 -> 300 / 17 | 300 / 20 -> 300 / 17 | 0 -> 0 |
| `MsOp05_IfFlagClear` | 300 / 11 -> 300 / 13 | 300 / 11 -> 300 / 13 | 0 -> 0 |
| `MsOp1C_SetFlag` | 300 / 12 -> 300 / 30 | 304 / 12 -> 304 / 30 | 0 -> 0 |
| `MsOp1D_ClearFlag` | 300 / 15 -> 300 / 23 | 300 / 15 -> 300 / 23 | 0 -> 0 |
| `NaviByte` | 4663 / 159 -> 4655 / 0 | 4663 / 159 -> 4655 / 0 | 0 -> 0 |
| `NaviByteSet` | 2861 / 95 -> 2861 / 0 | 2861 / 95 -> 2861 / 0 | 0 -> 0 |
| `NaviByteSide` | 660 / 180 -> 651 / 6 | 660 / 54 -> 651 / 18 | 0 -> 0 |
| `NaviHalf` | 300 / 63 -> 300 / 0 | 300 / 63 -> 300 / 0 | 0 -> 0 |
| `NaviHalfSet` | 300 / 74 -> 300 / 0 | 300 / 74 -> 300 / 0 | 0 -> 0 |
| `NaviHalfSide` | 300 / 83 -> 300 / 0 | 300 / 83 -> 300 / 0 | 0 -> 0 |
| `NaviHalfTableB` | 300 / 71 -> 300 / 0 | 300 / 71 -> 300 / 0 | 0 -> 0 |
| `NaviStatSetU16` | 300 / 76 -> 300 / 0 | 300 / 76 -> 300 / 0 | 0 -> 0 |
| `NaviStatSetU8` | 300 / 31 -> 300 / 0 | 300 / 31 -> 300 / 0 | 0 -> 0 |
| `NaviStatsAddr` | 14045 / 650 -> 13996 / 35 | 14045 / 578 -> 13996 / 61 | 0 -> 0 |
| `SetEventFlag` | 4441 / 7 -> 4563 / 30 | 4439 / 7 -> 4561 / 30 | 0 -> 0 |
| `SetEventFlagRange` | 608 / 31 -> 608 / 0 | 608 / 31 -> 608 / 0 | 0 -> 0 |
| `SideRecordSubHp28` | 600 / 46 -> 600 / 0 | 600 / 46 -> 600 / 0 | 0 -> 0 |
| `SoulChipSpecialBonus` | 458 / 20 -> 458 / 0 | 458 / 20 -> 458 / 0 | 0 -> 0 |
| `SoulProtoSwordBonus` | 442 / 37 -> 442 / 0 | 442 / 37 -> 442 / 0 | 0 -> 0 |
| `TestEventFlag` | 30883 / 884 -> 30874 / 879 | 28125 / 884 -> 28122 / 879 | 7350 -> 7350 |
| `TestEventFlagRangeAll` | 900 / 23 -> 900 / 0 | 900 / 23 -> 900 / 0 | 0 -> 0 |
| `ToggleEventFlag` | 300 / 0 -> 300 / 0 | 300 / 0 -> 300 / 0 | 0 -> 0 |

What the remaining fuzz declines are:

- `TestEventFlag`, `GetChipRecord`: the harness `skip` path, as in the game.
- `SetEventFlag`, `ClearEventFlag`, `MsOp1C`/`1D`, `MsOp03`/`05`, `CsOp09`/`0D`/`0E`/`1B`, `NaviStatsAddr`,
  `NaviByteSide`: the fuzz now also sends ids or sides whose byte lies outside EWRAM,
  which the hooks still decline (the asm would write or read I/O, ROM or open bus). A few writers decline *more*
  than before for that reason: the old fuzz never reached those ids.
- `ChipCheckKarmaHeld480`: a fuzzed actor whose side byte is not in EWRAM (any chip id is accepted now).
- `CsOp*`, `MsOp*`: also the dead-stack register reads and ops the batch left alone (see "Not done").

## Relax 2 (2026-12-28)

Branch `claude/relax2`, from `ff23d56`. It drops most of the declines that "Not done" lists above.

| Hook | Was declined | Now | Why it is safe |
|---|---|---|---|
| `MsOp07_IfMemEq` | unaligned addresses; anything but ROM/RAM | unaligned accepted; palette, VRAM and OAM accepted | the C rotates `ldrh`/`ldr` like the ARM (`MsArmLdrh`/`MsArmLdr`) |
| `MsOp24`/`25`/`26_WriteMem*` | unaligned addresses | accepted | `strh`/`str` align, in the asm and the C |
| `MsOp04`/`06`, `MsOp1E`/`1F` | count 0, ids past `0x1F00` | accepted, any flag byte in EWRAM | Gemini's cprep48 EWRAM forms (`RomGbaMsOp04_*` ...) |
| `MsOp20`/`21` (lists) | ids past `0x1F00`, a list inside the flag bytes | accepted; the list is read live through the bus | cprep48; one decline kept: a list that holds a byte the op writes |
| `CsOp02`/`03_WaitFrames*` | a counter read from the wait bits; an odd op 03 counter | accepted | cprep7 A3/A5: the bit is set before the read, `ldrh` rotates |
| `CsOp0A_WaitThreadIdle` | a thread pc outside the ROM | RAM pcs accepted | cprep7 A6 |
| `CsOp11`/`12` | slots below `0x1C`, unaligned slots | accepted | cprep7 A7/A8 |

**Still declined, on purpose:**
- `MsOp07` loads from IO: VCOUNT, DISPSTAT and the timers change between the C's read and the asm's. The fuzz caught it: 4 bad calls in 300, all reading VCOUNT.
- `CsOp0A` with a pc below RAM, such as 1 for an ended thread 0: the CPU reads open bus in the BIOS. Also an unaligned slot: `ldr` rotates it, but the C aligns it.
- Writes outside RAM: check mode can only undo RAM.

**Results.** Per hook, RS and BM: 300 fuzz calls, 0 bad. A 20-call mutation run per hook: all 15 caught. Declined calls in those runs:

| Hooks | Declined of 300 |
|---|---|
| `MsOp07` | 8 (IO addresses, sent on purpose) |
| `MsOp24`-`26`, `MsOp04`/`06`/`1E`/`1F` | 0 |
| `MsOp20`/`21` | 20 and 17 (odd lists and lists over the limit) |
| `CsOp02`/`03`, `11`/`12` | 19-23 (slots past the VM) |
| `CsOp0A` | 62 (pc 1 and unaligned slots) |

The full gate result for the branch is below.

**Gate (`mmbn-qa gate` on `claude/relax2`): PASS, 22 of 22, 26m47s.** Fuzz RS and BM: 528 rows each, 0 bad. Corpus: 0 bad. Diffs and PET converged on the reference ranges. GCC: 25 files, 0 fails. Decomp: modern-check OK (161 files), modern-test ALL PASSED, RS and BM OK. Smoke, Python = Rust: 2,690,674 calls of 528 functions match the asm (183 required reached).

**Still not done:** the Custom Screen leftovers (D4-D6), `sprite_loader`'s `*Ex` loaders, moving the wrappers to the canonical C copies, and the cutscene frame stepper `0x0802CFF2`.

## Relax 3: the Custom Screen leftovers (2026-12-28)

Branch `claude/n15b` (with N15 part 2). Each hook: 300 fuzz calls and a 20-call mutation run, RS and BM.

| Hook | Was declined | Now | Fuzz | Mutation |
|---|---|---|---|---|
| `CustomRefillCount` `0x080202A4` (D4) | more picked chips than the hand can hold (a negative count) | runs; the C's signed count gives the same 32-bit `r0` as the asm | 0 bad, 0 declined | caught |
| `CustomRecomputeSelectable` `0x0801F9E0` (D5) | 5 picks | runs; state 4, and `RomCustomRecomputeSelectableEx` gets the stale locals `[sp+4]`, `[sp+0xC]` from the dead stack | 0 bad, 0 declined | caught |
| `DeckShiftLeft` `0x0801EFC2` (D6) | a start at or past the end (`r1 + 2 >= r6`) | runs when a `0xFFFF` lies within 0x400 bytes: `r2` never meets `r6`, so the asm and the C copy on to it | 0 bad, 0 declined | caught |

- The fuzz now makes these cases: a quarter of the `CustomRefillCount` calls have more picked than left, `CustomRecomputeSelectable` gets 0-5 picks with random stale locals, and a quarter of the `DeckShiftLeft` calls start at or past the end.
- **Still not done:** `sprite_loader`'s `*Ex` loaders, moving the wrappers to the canonical C copies, and the cutscene frame stepper `0x0802CFF2`.

**Gate (`mmbn-qa gate` on `claude/n15b`, with N15 part 2, relax 3 and Gemini's 51/49/47b/31g/31h): PASS, 22 of 22, 29m36s.** Fuzz RS and BM: 536 rows each, 0 bad. Corpus: 0 bad. Diffs and PET converged on the reference ranges. GCC: 25 files, 0 fails. Decomp: modern-check OK (162 files), modern-test ALL PASSED, RS and BM OK. Smoke, Python = Rust: 2,697,573 calls of 536 functions match the asm (183 required reached).
