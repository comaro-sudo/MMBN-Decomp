# Plan C-3 batch 4a: navi stats, emotion, mood and karma hooks

Batch N3 of the [survey](../../plan/decomp/07-batch-survey.md). The hook harness, the per-call proof, the fuzz and the diff are those of C-1 and C-2: [hle-c1.md](hle-c1.md), [hle-c2.md](hle-c2.md).

## 2026-12-26

**Result:** 21 of the 22 functions are hooked, 162 hooks in all. All 21 match the asm on random inputs, and the 13 that the battle runs reach match there too. `sub_0800DA7C` is not hooked.

The C is `decomp/src/modern/core_navi_stats_rom.c`, `core_karma_rom.c`, `core_navi_pal_rom.c`, `core_records_rom.c` and the new `core_karma_record_rom.c` (`0x0800F480` had none). The wrappers are in `ports/common/hle/navi_stats.c`. All are `code_00` and `code_01`, so Blue Moon addresses are the same.

| Function | Address | Contract the wrapper keeps |
|---|---|---|
| `NaviStatsAddr` | `0x0800D742` | r0 = `0x0203BEC0` + 0x40 × side, r1 = the base; flags of the `adds` |
| `NaviStatSetU8`, `SetU16` | `0x0800D756`, `D764` | push {r6, r7, lr}; store; r0, r1, flags of the address; lr = the inner `bl`'s return |
| `NaviByteSide`, `NaviHalfSide` | `0x0800D772`, `D77E` | push {r6, lr}; r0 = the value |
| `NaviByteSet`, `NaviHalfSet`, `NaviByte`, `NaviHalf` | `0x0800D7AA`, `D7BA`, `D7CA`, `D7D8` | the same, side from `[r5+0x16]` |
| `NaviHalfTableB` | `0x0800D82A` | push {r4, lr}; the table at `0x0203BCC0` |
| `GetNaviStat16` | `0x0800D7A2` | r3 = `[sl+0x78]`, r0 = the halfword at offset r0; flags kept |
| `BattleChipQueueAddr`, `BattleAiOfSide` | `0x0800BFEA`, `BFF4` | r0 = base + side × 0x50 or 0xC0, r1 = the base; flags of the `adds` |
| `EmotionRecordArm` | `0x0800F480` | the record at `0x0203C030` + 16 × side; r0 = 0, r2 = 16 × side, r3 = the record; NZCV = 0100 |
| `BattleGetEmotion` | `0x0800F49C` | push {r4, r6, lr}; r0 = emotion, r1 = form (0 for 0 or 0x0F), r2 = mood, r3 = anger timer once read; flags of the deciding test |
| `MoodSet`, `AddClampedFF`, `AddClampedFE`, `SubClamped1` | `0x0800F4DE`..`F546` | the pushes and `sub_080406A4`'s own (event flag `0x1187` locks the mood); r3 = the flag byte; lr differs between RS and BM when locked (read from the `bl`) |
| `KarmaToInitialMood` | `0x0800F56A` | push {lr}; r0..r3 and flags per exit, BIOS Div on 470..999 |
| `GetChipRecord` | `0x080190D0` | r0 = `0x080197EC` + 0x2C × id, r1 = the table, r2 = 0x2C |

### Declined inputs (the asm runs)

| Function | Declined |
|---|---|
| stat accessors | side above 1; offset of 0x40 or more (0x80 for `GetNaviStat16`); a halfword at an odd offset |
| `BattleChipQueueAddr`, `BattleAiOfSide` | side above 0xFF |
| `EmotionRecordArm`, `BattleGetEmotion`, the mood writers | side above 1 |
| the mood add and subtract writers | delta above 0xFF |
| `GetChipRecord` | id of 0x400 or more |

No corpus run has a declined call.

### Not hooked

| What | Why |
|---|---|
| `sub_0800DA7C` | a single `mov pc, lr`: entry and return are the same instruction |

### Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function, RS walk and BM battle | **0 mismatches** in all hooks; all 21 new functions called |
| Mutation, each of the 21 (RS, 1,400 frames, 20 fuzz calls) | all caught on call 1 |
| Game corpus, all hooks | 0 mismatches (table below) |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| GCC `-Wall -Wextra` | clean |
| `make modern-test`, `make -B compare` RS and BM | pass; both ROMs `OK` |
| `smoke.py -k hle`, Python and Rust | identical: 730,368 calls of 162 functions match, 77 required reached, broken `GetRNG` caught |

Calls per run under `--hle check` (all match):

| Function | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `NaviStatsAddr` | 0 | 9,165 | 8,633 |
| `BattleAiOfSide` | 0 | 3,942 | 3,319 |
| `BattleGetEmotion` | 0 | 3,940 | 3,317 |
| `NaviByteSide` | 0 | 3,845 | 3,307 |
| `GetChipRecord` | 861 | 1,267 | 322 |
| `NaviByte` | 0 | 949 | 1,301 |
| `MoodSubClamped1` | 0 | 254 | 467 |
| `NaviByteSet` | 0 | 86 | 118 |
| `GetNaviStat16` | 4 | 4 | 4 |
| `NaviHalf` | 0 | 3 | 3 |
| `NaviHalfSide`, `BattleChipQueueAddr`, `KarmaToInitialMood` | 0 | 1 | 1 |

These 13 are marked `required`. The other 8 are proven by the fuzz only.

### Cycle charges

`--hle probe` medians: address 17, stat get 41 (43 with the side from the actor), byte set from the actor 45, `GetNaviStat16` 6, side addresses 17, emotion 130, mood subtract 132, karma 46 (176 with the Div), chip record 17. Estimates for what no run reaches: set by side 43, record 25, locked mood 95, and the other mood writers use 132.

## Later: relax batch (2026-12-28)

Some of the declines listed here were dropped once the C took any input; see [hle-relax.md](hle-relax.md).
