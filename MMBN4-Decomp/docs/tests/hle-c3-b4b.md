# Plan C-3 batch 4b (N8): Soul rules and bonuses (2026-12-26)

Batch N8 of [`plan/decomp/07-batch-survey.md`](../../plan/decomp/07-batch-survey.md): the Soul rules and bonuses `0x0800C43C`..`0x0800E28A`, plus the karma getter `0x0800F5A6` that one of them calls. The harness and the per-call proof are those of [hle-c3.md](hle-c3.md).

## Result

16 more functions, 273 hooks in all, in `ports/common/hle/soul_rules.c`. All match the asm on random inputs, and the 3 the battle runs reach match in the game. The C is `core_soul_rules_rom.c`, `core_soul_bonus_rom.c` (both added to `ports/pc/CMakeLists.txt`), `core_navi_stats_rom.c` and `core_karma_rom.c`; no decomp C changed. Red Sun and Blue Moon share the addresses.

| Function | Address | Contract the wrapper keeps |
|---|---|---|
| `BattleApplyAutoBarrier3` | `0x0800C43C` | push {lr} and `D7CA`'s frame; form 0x0F: coll+0x18 = 3, status bit 1 |
| `BattleFindPlayer` | `0x0800C456` | push {r4, lr}; r0 = the actor from `[sl+0x18]`, r1, r3 and flags per exit |
| `SoulChipSpecialBonus`, `SoulProtoSwordBonus` | `0x0800C47A`, `C4C4` | push {r4, lr}, {r1}; r0 = bonus (flags of `adds`), r1 = the last load, r2 = soul |
| `BattleIncSoulCounter`, `ResetSoulCounter` | `0x0800C500`, `C50A` | the word at AI+0x54 |
| `ChipCheckKarmaHeld480` | `0x0800D608` | the frames of `D608` and `F5A6`; r0 = usable, r1 = karma, r2 = 480 |
| `EmotionCheckSynchroAura` | `0x0800D98A` | the frames of `D7CA`, `F49C`, `D7AA` in order; r7 = AI+0x60 on the Full Synchro path (the asm does not restore it) |
| `SoulPassivesGuts` | `0x0800DA9A` | status bits 0x60000, navi stats 1 and 4 = 1 |
| `SoulBoostHandNull10`, `NullBreak30`, `Wind10` | `0x0800E194`, `E1CA`, `E208` | the hand queue at `0x02035CB0`: damage at chip+0x24; r0 = r1 = 0xFFFF |
| `SoulIsChargeCountReady` | `0x0800E244` | r0 = AI+5 >= 5, r3 = AI |
| `SoulArmTimer1`, `IncChargeCount` | `0x0800E256`, `E26E` | AI+0x2C = 1, or AI+5 counted to 5, unless form 0 or 0x0F |
| `BattleGetSideKarma` | `0x0800F5A6` | push {lr}; r0 = the halfword at navi stats+0x36 |

### Declined inputs (the asm runs)

All wrappers decline an actor, collision or AI struct that is not aligned EWRAM, or that overlap, and a side above 1.

| Function | Also declined |
|---|---|
| `EmotionCheckSynchroAura` | **the aura spawn path** (`bl sub_080CD276`, a sprite spawn with `SWI 0x0B`, not modelled), decided before anything is written |
| the three hand boosts | cursor above 6; no `0xFFFF` by slot 6; a chip id of 0x400 or more |
| `SoulChipSpecialBonus`, `ProtoSwordBonus` | chip id of 0x400 or more; soul above 0xFF |
| `BattleFindPlayer` | side above 0xFF |
| `ChipCheckKarmaHeld480` | chip id of 0x400 or more |

No corpus run has a declined call, so no run reached the spawn path.

## Checks

| Check | Result |
|---|---|
| Fuzz, 300 calls per function, RS walk and BM battle | **0 mismatches** in all 273 hooks; all 16 new functions called. New-function declines (RS): hand boosts 49..59 of 300, the others 0..43 |
| Mutation, each of the 16 (RS, 1,400 frames, 30 fuzz calls, `check:GetRNG,NAME`) | all caught |
| Corpus `--hle check`, all hooks | 273 rows, 0 bad on RS walk, BM battle and RS forced |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| GCC `-std=c11 -Wall -Wextra` | clean |
| `smoke.py -k hle`, Python and Rust | identical: PASS, 1,998,803 calls of 273 functions, 96 required |

Fuzz scratch: `0x02023800..0x02023BFF`.

Calls per run under `--hle check` (all match); the other 13 are reached by no run and are proven by the fuzz only:

| Function | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `BattleFindPlayer` | 0 | 170 | 351 |
| `BattleGetSideKarma` | 0 | 85 | 117 |
| `EmotionCheckSynchroAura` | 0 | 84 | 116 |

These 3 are marked `required`. Their cycle charges are `--hle probe` medians (15, 39, 448); the others are estimates from their instructions.

## C versus asm, for Gemini

No decomp C was edited. The wrappers work around these:

1. `struct RomBattleHandQueueDmg` (`modern_api.h`) puts `dmg[]` at offset 0x0E, straight after `chips[6]`. In the ROM the damage of a chip is at chip+0x24, so `dmg[0]` is at queue+0x26. The wrapper copies the fields in and out, but the struct cannot be laid over GBA memory.
2. `RomSoulBoostHand*` stop at slot 6; the asm stops only at the `0xFFFF` halfword.
3. `RomBattleFindPlayer`, `RomSoulChipSpecialBonus` and `RomSoulProtoSwordBonus` take `u8` where the asm compares the whole register.

## Later: relax batch (2026-12-28)

Some of the declines listed here were dropped once the C took any input; see [hle-relax.md](hle-relax.md).
