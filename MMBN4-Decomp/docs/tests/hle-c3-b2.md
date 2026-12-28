# Plan C-3 batch 2: Custom Screen hand, deck and selection hooks

Batch N5 of the [survey](../../plan/decomp/07-batch-survey.md). The hook harness, the per-call proof, the fuzz and the diff are those of C-1 and C-2: [hle-c1.md](hle-c1.md), [hle-c2.md](hle-c2.md).

## 2026-12-26

**Result:** 28 functions hooked, 226 hooks in all on this branch. All match the asm on random inputs, and the ones the battle runs reach match there too. `BN4_PICK_GATE` (`0x08020306`) is not hooked.

The C is `decomp/src/modern/core_custom_screen_rom.c`, `core_custom_pick_rom.c`, `core_custom_unite_rom.c`, `core_battle_queue_rom.c` and `core_pa_rom.c` (four of them new in the PC build). `CopyHalfwords` has no C: the wrapper copies, as a BIOS CpuSet wrapper. The wrappers are in `ports/common/hle/custom_screen.c`. Red Sun and Blue Moon addresses are the same.

| Function | Address | Contract the wrapper keeps |
|---|---|---|
| `CopyHalfwords` | `0x08000982` | push {r0-r3, lr}; C = bytes & 1, N and Z of bytes >> 1; lr = its own `bl` |
| `BattleSideCountDown`, `BattleScaleByPlaythrough` | `0x08007990`, `7DC0` | scratch registers and the flags of the last operation |
| `CustomTilemapFillRect` | `0x0801ED30` | push/pop of all but r2; r2 = tile + w * h |
| `CustomSlotReadChip`, `CustomSlotConsume`, `DeckShiftLeft`, `DarkPoolCompact` | `0x0801EF4C`..`EFE8` | Z = 0 only for a dark-pool slot (callers branch on it); the pushes; the registers the shift loops leave |
| `CustomMarkUsedSoulBit`, `CustomConsumeRegChipFlag` | `0x0801F1FE`, `F210` | all registers kept; flags |
| `PaCheckRow`, `PaCheckListed` | `0x0801F46A`, `F4B2` | r0 = match, r1, r2 and the flags of the deciding compare |
| `CustomCodeTileAddr`, `CustomDealHandFromDeck`, `CustomHandHasDeckOff` | `0x0801F5CC`..`F63C` | the deal pops the deck step into r0 and writes F63C's frame |
| `CustomRecomputeSelectable`, `CustomReadHandOrSpecialChip`, `CustomChipIsSoulKind` | `0x0801F9E0`, `FAB8`, `FACC` | registers and the whole stack as the asm and its callees leave them |
| `CustomUpdateHandTilePalettes`, `CustomChipNameBank` | `0x0801FAF8`, `FD80` | scratch registers, flags |
| `CustomScanActiveSlot`, `CustomSelectButtonState`, `CustomCheckSoulUnite`, `CustomStepUniteArrow` | `0x0801FEE4`..`0x08020028` | as above; the Soul check runs `BN4_AI_OF_SIDE` and `TestEventFlag` |
| `CustomShuffleUnpickedDeck`, `CustomPrepareShuffleScratch`, `CustomWriteBackShuffledDeck`, `CustomRefillCount` | `0x080200F4`..`202A4` | the secondary RNG shuffles; lr = the last inner `bl` of the callee that popped pc |

### Declined inputs (the asm runs)

| Function | Declined | Why |
|---|---|---|
| `CopyHalfwords` | destination not EWRAM or IWRAM, odd address, 256 KB or more, over the stack in use | VRAM and PRAM copies are not modelled (almost every corpus call) |
| `CustomTilemapFillRect` | width or height 0 or above 0x100, rectangle outside EWRAM | the C guards 0, the asm loops |
| `CustomMarkUsedSoulBit` | r7 & 0xFF of 32 or more | the C's shift is undefined there |
| `CustomHandHasDeckOff` | r7 not 0x200, hand size 0 | the C fixes the mask; with 0 the asm still reads a slot |
| `CustomRecomputeSelectable` | 5 or more picks | the asm reads two stack locals it never wrote |
| `CustomCheckSoulUnite` | Soul tables in the ROM differ from the C's | patched ROMs |
| `CustomStepUniteArrow` | every drawing step, step 19 or more | r1 == 0 calls the unhooked `0x08001DFC`; r1 != 0 returns the tile pointer, the C the step |
| `CustomSlotConsume`, `DeckShiftLeft` | odd or out-of-hand offsets, a deck entry of 0x3A or more | the asm's loops do not end where the C stops |
| slot readers | an odd list entry | unaligned `ldrh` |
| shuffle group | fewer cards left than locked, fewer flagged slots than locked, deck or hand above the list sizes, more picks than cards | negative counts or unbounded loops in the asm |
| `PaCheckRow`, `PaCheckListed` | recipe length outside the C's 2..5 and 1..5 | the C returns 0 |

The corpus declines only `CopyHalfwords` and 9 drawing steps of the arrow per battle run.

### Not hooked

| What | Why |
|---|---|
| `BN4_PICK_GATE` (`0x08020306`) | every chip but 0x1FF calls the unhooked `0x080085F4` |

### Differences between the C and the asm (for Gemini)

| C | Difference |
|---|---|
| `RomCustomStepUniteArrowAnim` | with `skipCopy` set it returns the step; the asm returns the tile table pointer |
| `RomCustomMarkUsedSoulBit` | shifts by 32 or more are undefined in C; the asm gives 0 |
| `RomCustomHandHasDeckOff` | mask fixed at 0x200 (asm: r7); returns 0 for a hand of 0 |
| `RomCustomRecomputeSelectable` | does not model 5 picks |
| `RomDeckShiftLeft` | an offset at the end of the list writes a terminator; the asm keeps copying to the next 0xFFFF |
| `RomCustomComputeRefillCount` | returns 0 when picks exceed the cards; the asm goes negative |

### Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function, RS walk and BM battle | **0 mismatches** in all 226 hooks; every one called |
| Fuzz, 1,000 calls of the 28 new functions, RS walk | 0 mismatches |
| Mutation, each of the 28 (RS, 1,400 frames, 40 fuzz calls) | all caught |
| Game corpus, all hooks | 0 mismatches (table below) |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..848, RS forced 6..802 (as with 198 hooks) |
| GCC `-Wall -Wextra` | clean |
| `smoke.py -k hle`, Python (`MMBN_PY_TOOLS=1`, 630 s) and Rust (417 s) | identical: 848,359 calls of 226 functions match, 99 required reached, broken `GetRNG` caught |

Handled calls per run under `--hle check` (all match; the RS walk reaches only `CopyHalfwords`, and declines all 3,260):

| Function | BM battle (5,500) | RS forced (4,000) |
|---|---|---|
| `CustomSlotReadChip` | 176 | 65 |
| `CustomScanActiveSlot` | 126 | 1 |
| `CustomChipNameBank` | 106 | 1 |
| `CustomTilemapFillRect` | 25 | 25 |
| `CustomStepUniteArrow` | 10 | 10 |
| `CustomCodeTileAddr` | 8 | 8 |
| `CustomHandHasDeckOff` | 8 | 5 |
| `CopyHalfwords` | 2 | 1 |
| `CustomUpdateHandTilePalettes`, `CustomSelectButtonState` | 2 | 2 |
| `CustomDealHandFromDeck`, `CustomRecomputeSelectable`, `CustomReadHandOrSpecialChip`, `CustomChipIsSoulKind`, `CustomCheckSoulUnite` | 1 | 1 |

These 15 are marked `required`. The other 13 are proven by the fuzz only.

### Cycle charges

`--hle probe` medians (means where the call is past the probe's 512-cycle buckets): slot read 35, code tile 29, name bank 38, arrow 42, soul kind 50, scan 56, hand or special 61, button 123, rect 145, hand search 160, Soul check 420, palettes 970, recompute 1,470, deal 1,600, `CopyHalfwords` 100 + 12 per halfword. The rest are estimates: no run reaches them.

## Later: relax batch (2026-12-28)

Some of the declines listed here were dropped once the C took any input; see [hle-relax.md](hle-relax.md).
