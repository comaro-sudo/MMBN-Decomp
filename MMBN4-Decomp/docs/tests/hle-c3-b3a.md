# Plan C-3 batch 3a (N2): status effects (2026-12-26)

Batch N2 of [`plan/decomp/07-batch-survey.md`](../../plan/decomp/07-batch-survey.md): status bits, ailment timers, barrier, shadow timer (`0x08012DB2`..`0x08013588`) and the per-frame step of the five timed statuses (`0x0800AE58`). The harness and the per-call proof are those of [hle-c3.md](hle-c3.md).

## Result

27 more functions, in `ports/common/hle/status_effects.c`. All match the asm on random inputs, and the 7 the battle runs reach match in the game. **No mismatch with the C** (`decomp/src/modern/core_status_effects_rom.c`, added to `ports/pc/CMakeLists.txt`); no decomp C changed. Red Sun and Blue Moon share the addresses and bytes.

All take the actor in r5 and work on its status struct at actor+0x54 ("coll": status bits +0x64, ailment bits +0x68). The wrappers decline an actor or struct that is not aligned EWRAM, or that overlap.

| Function | Address | Contract the wrapper keeps |
|---|---|---|
| `StatusStepAllTimed` | `0x0800AE58` | push {r4, r6, r7, lr} and the entry ailment word; timers +0x10, +0x12, +0x16, +0x14, +0x1C. r1 = coll, r2 = status, r0 = 8 or 0; C from the last `subs`. Declines the two paths that spawn a VFX (`sub_080E23B2`), before writing |
| `StatusCollSyncPanel`, `CollDeactivate`, `CollSetActive` | `0x08012DB2`, `DC0`, `DC8` | coll+8/9 and +1 |
| `StatusBarrierSet` | `0x08012DCE` | r0 = the 6-byte entry at `0x080185E0`, r1 = duration, r3 = coll; NZCV clear. Declines kind >= 8 |
| `StatusBarrierClear` | `0x08012DEC` | actor+0x50 and coll+4 = 0 |
| `StatusSetBits`, `ClearBits`, `GetBits` | `0x08012F82`, `F8C`, `F96` | r1 = coll, r2 = the new word (NZ); get: r0 |
| `StatusSetAilmentBits`, `ClearAilmentBits`, `GetAilmentBits` | `0x08012F9C`, `FA6`, `FB0` | the same on +0x68 |
| `StatusSetGiven` | `0x08013212` | coll+0x0E |
| `StatusClearAllAilments`, `ClearStunAilment` | `0x08013218`, `3234` | push {lr}; r0 = 0, r3 = coll, lr from the second `bl` |
| `StatusCheckHitStop` | `0x0801324A` | actor+0x2A = 0xFFFF if coll+0x54 & 0x10; flags of `tst` |
| `StatusDecFlinchTimer` | `0x080133C0` | coll+0x0B down to 0 |
| `StatusSetParam` | `0x08013444` | coll+0x74; C, V of the `adds` |
| `StatusApplyPendingAilment`, `...Group1` | `0x08013470`, `3498` | code at coll+0x0F through the table at `0x08018550`. Declines a code the table does not hold (group 0 or above 4, tier above 3) |
| `StatusApplyAilmentCode` | `0x080134C4` | **r0** = the actor whose timer is set, r1 = code, **r5** = the actor whose bit is set. Declines as above |
| `StatusClearScratch` | `0x080134EC` | coll+0x6C, +0x70 |
| `StatusStepShadowTimer` | `0x080134F6` | push {r6, lr}; three ends with different C. Declines the expiry that plays SFX 0xB0 |
| `StatusCancelShadowOnHit`, `ClearShadowTimer` | `0x08013548`, `3560` | coll+0x18 |
| `StatusResetHitFrameState`, `ZeroHitDamageSlots` | `0x08013568`, `3588` | BIOS. `ZeroFillByHalfword`'s frame (`0x08000918`) modelled; 13588 returns with lr = `0x0800092F` |

`core_battle_col_rom.c` has second versions of the barrier and status-bit functions; they are not used.

**Required** (the game must reach them): `StepAllTimed`, `SetBits`, `ClearBits`, `GetBits`, `ClearAilmentBits`, `GetAilmentBits`, `StepShadowTimer`.

Cycle charges are `--hle probe` medians for those 7 (398, 139, 12, 6) and estimates for the other 20, which no corpus run calls.

## Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function, RS and BM | **0 mismatches**; all 27 called. Declined (RS): `StepAllTimed` 17, `BarrierSet` 15, `ApplyPendingAilment` 62, `ApplyAilmentCode` 66, `StepShadowTimer` 22 |
| Mutation, each of the 27, 30 fuzz calls | all caught |
| Corpus `--hle check`, all hooks | 0 mismatches, no declines in this batch |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| GCC `-std=c11 -Wall -Wextra` | clean |

Fuzz scratch: `0x02022400..0x020227FF`.

| Function | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `StatusGetBits` | 0 | 2,287 | 4,088 |
| `StatusClearBits` | 0 | 1,618 | 2,928 |
| `StatusGetAilmentBits` | 0 | 1,438 | 2,567 |
| `StatusClearAilmentBits` | 0 | 846 | 1,517 |
| `StatusStepAllTimed` | 0 | 254 | 467 |
| `StatusStepShadowTimer` | 0 | 84 | 116 |
| `StatusSetBits` | 0 | 7 | 7 |

## Merge (2026-12-26)

Merged into `main` with Gemini's C prep rounds 4, 5 and 6 (`4cf90e0`, `0305b27`, `2092a5b`, one merge of `gemini/cprep6`), so one gate covers all four. 257 hooks.

| Check | Result |
|---|---|
| Fuzz RS/BM and the three corpus `--hle check` runs | 257 rows each, 0 bad |
| `--diff --hle all` | converged: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| PET menu runs, 6,000 frames (check and diff, RS and BM) | 0 bad; converged 6..4942 (RS), 6..5852 (BM) |
| `make modern-check` / `modern-test` | OK (140 files) / all passed |
| `make -B compare` RS and BM | OK |
| Smoke `-k hle`, Python (346 s) and Rust (324 s) | identical: PASS, 1,977,970 calls of 257 functions, 93 required |

One wrapper change: the two side-address functions now take `u32`, so `side_address` in `navi_stats.c` takes that type (GCC warned about the old one). It still declines a side above `0xFF`. The check outputs after the change are byte-identical to the gate's.

The widened C that the `navi_stats.c` and `map_script.c` wrappers call needed nothing else: they zero-initialize `RomMapScriptMemView`, so the new `ext` callbacks are NULL, and they call one opcode function each, not `RomMapScriptRunAt`.

