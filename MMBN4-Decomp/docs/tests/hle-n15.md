# HLE batch N15, part 1: cprep21-22 battle leaves (2026-12-28)

The first slice of N15 ([tasks sheet](../tasks-claude-agent-2026-12-27b.md), "N15"): the cprep21-22 battle functions (`core_karma_rom.c`, `core_status_effects_rom.c`) that take no callback, plus the small composites whose callees are hooked already. New area file `ports/common/hle/battle_mood.c`. All addresses are the same in RS and BM.

## Hooked (7)

| Hook | RS = BM | Kind | Reached in the corpus | Cycles |
|---|---|---|---|---|
| `NaviCustClearMoodVar0` | `0x0800F59C` | leaf | no | 9 (estimate) |
| `BattleCountEnemiesInIdRange` | `0x08007CE6` | leaf | no | 120 (estimate) |
| `BattleSetSideFlag` | `0x08008020` | leaf | no | 14 (estimate) |
| `BattleGetSideFlagByte` | `0x08007EE2` | leaf | yes: 3,084 calls (RS forced), 3,771 (BM battle) | 8 (probe) |
| `BattleAddSideDamageTaken` | `0x0800C75C` | composite (`BattleAiOfSide`) | no | 60 (estimate) |
| `BattleAccumOppHits3A` | `0x08013288` | composite (`BattleAiOfSide`) | no | 60 (estimate) |
| `BattleAngerRedFlashStep` | `0x0800C6A6` | composite (`SpriteObj_SetFlashColor`) | yes: 116 (RS forced), 84 (BM battle) | 16 (probe, no call) |

- The two reached hooks are marked required for the smoke test.
- Every hook declines when a byte it touches is outside EWRAM, where the C does nothing.

## Not hooked

- **`BattleCheckSoulUniteReq` `0x0800B8B0`: a C bug, sent to Gemini.** The asm calls `AiGetRequestBits2` (`0x0800BFD0`: `ldr r3, [r5, #0x58]; ldr r0, [r3, #0x44]`) and tests `& 0x1000` on that. `RomGbaBattleCheckSoulUniteReq` tests the word at `0x02035B20 + side × 0xC0` instead. The fuzz showed it: 94-96 bad calls out of 300, with the C writing `0x0F` to `[actor+0x58]+0x10` where the asm did not.
- **Already hooked by earlier batches** (under other names): `0x08007A12`, `0x08007A8C`, `0x0800C67E`, `0x0800C5EA`, `0x080131E4`.
- **Part 2, callees all hooked:** `BattleSideBugDrainStep` `0x0800C194`, `BattleStepAngerMode` `0x0800C560`, `BattleCheckIcePanelSlide` `0x0801335A`, `BattleActorUpdateDrawVis` `0x080117B6`, `BattleCheckDarkSoulAutoFlag` `0x0800EBC8`.
- **Part 2, need an unhooked callee first:** `0x08013318` (`0x08009DC4`), `0x08009086` and `0x080090D2` (`0x080090FE`), `0x0800BB18` (`0x08007BE4`), `0x0800EE4C` (`0x0800EEA2`), `0x080117FC` (`0x08014620`).
- **The callback-heavy N15 rows** (the three enemy hit handlers, `BattleMegaManApplyHit`, `BN4_NAVI_PRESTEP`) need nested ROM state handlers. They go with N17's runner work.

## Results

Per hook, RS and BM: 300 fuzz calls and a 20-call mutation run.

| Hook | Fuzz (RS, BM) | Mutation |
|---|---|---|
| all 7 | 300 calls, 0 bad, 0 declined | caught |

- The first fuzz run caught two wrong `bl` addresses, which give a wrong return address in `lr`: `0x0800C6B0` should be `0x0800C6B2`, and `0x0800B8BC` should be `0x0800B8BE`. Both are fixed.
- The full gate ran on the whole branch (relax2, the stereo prototype, this batch, and Gemini's 48/31f/33i/33j); see [hle-relax.md](hle-relax.md), "Relax 2".
