# HLE batch N15: cprep21-22 battle leaves and composites (2026-12-28)

The first slice of N15 ([tasks sheet](../tasks-claude-agent-2026-12-27b.md), "N15"): the cprep21-22 battle functions (`core_karma_rom.c`, `core_status_effects_rom.c`) that take no callback, plus the small composites whose callees are hooked already. New area file `ports/common/hle/battle_mood.c`. All addresses are the same in RS and BM.

## Part 1: hooked (7)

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

- **`BattleCheckSoulUniteReq` `0x0800B8B0`: a C bug, sent to Gemini (fixed in cprep49, with two more functions that had the same mistake; hooked in part 2).** The asm calls `AiGetRequestBits2` (`0x0800BFD0`: `ldr r3, [r5, #0x58]; ldr r0, [r3, #0x44]`) and tests `& 0x1000` on that. `RomGbaBattleCheckSoulUniteReq` tests the word at `0x02035B20 + side × 0xC0` instead. The fuzz showed it: 94-96 bad calls out of 300, with the C writing `0x0F` to `[actor+0x58]+0x10` where the asm did not.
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

## Part 2: hooked (8)

Same area file. All RS = BM (bytes compared over each function).

| Hook | RS = BM | Kind | Reached in the corpus | Cycles |
|---|---|---|---|---|
| `GetClock` | `0x08007BE4` | leaf | no | 10 (estimate) |
| `BattlePickCloserPanelXY` | `0x0800EEA2` | leaf (8 dead-stack words) | no | 50 (estimate) |
| `BattleJitterXZ` | `0x08014620` | composite (`GetRNG`) | no | 30 (estimate) |
| `BattleDarkSoulBlueFlashStep` | `0x0800BB18` | composite (`GetClock`, `SpriteObj_SetFlashColor`) | yes: 116 (RS forced), 84 (BM battle) | 18 (probe, early exit) |
| `BattleRecordHitPanelPos` | `0x0800EE4C` | composite (`BattlePickCloserPanelXY`) | no | 40 (estimate) |
| `BattleCheckDarkSoulAutoFlag` | `0x0800EBC8` | composite (emotion, `NaviByte` ×2, `BattleCountEnemiesInIdRange`, `BattleSetSideFlag`) | no | 24 (estimate) |
| `BattleActorUpdateDrawVis` | `0x080117B6` | composite (`BattleIsTimeStop`, `BattleFindPlayer`, `StatusGetBits`) | no | 30 (estimate) |
| `BattleCheckSoulUniteReq` | `0x0800B8B0` | composite (`StatusGetBits`, `AiGetRequestBits2`) | no | 20 (estimate) |

- **Where the C runs.** A composite's callees run through their hooks, so a C that repeats the callee's stores must not repeat a store that is not idempotent. The C runs where its stores give the same bytes again:
  - after the body (`RecordHitPanelPos`, `UpdateDrawVis`);
  - at the first store, while it still reads the state the asm read (`DarkSoulBlueFlashStep` before `SetFlashColor`, `DarkSoulAutoFlag` before `SetSideFlag`; on its no-store path it runs at the end).
- `BattleCheckSoulUniteReq`'s fuzz sets the AI record word the old C read to disagree with `[aux+0x44]` on bit `0x1000`, so the old bug would show.
- `JitterXZ` runs the C on the RNG state from before the call and declines if the C's step does not give `GetRNG`'s value.
- `ble` after a `tst` (in `0x0800BB18`) reads whatever V flag it finds; the hook does the same, and the fuzz flips V.
- `cprep28`'s `core_battle_fx_rom.c` is now linked into the PC build (it holds `RomBattleJitterXZ`).

### Part 2 results

| Hook | Fuzz (RS, BM) | Mutation |
|---|---|---|
| all 8 | 300 calls, 0 bad | caught |
| `BattleActorUpdateDrawVis` | RS: 197 of 300 declined (a callee declines at the RS walk frame); BM: 0 | caught |

- The first run caught one flag slip: on the B path of `0x0800EEA2`, `movs r2, #0x10` sets N and Z again. It shows only on a full tie (equal \|dy\| and \|dx\|): 3 calls in 300, and 7 through `RecordHitPanelPos`. Fixed.

### Part 2: not hooked

- **Two C bugs, sent to Gemini as cprep52** (`decomp/notes/handoff-claude-to-gemini-2026-12-28-cprep52.md`):
  - `RomTimeFreezeSlotGet` `0x080090FE`: `struct RomTimeFreezeSlot` is 12 bytes (24 on a 64-bit host), but the asm's slot stride is `0x50`, so side 1 gets the wrong slot. Its callers `0x08009086` and `0x080090D2` wait with it.
  - `RomGbaBattleCheckIcePanelSlide` `0x0801335A`: the C reads the panel at `0x0203AD90 + (row × 8 + col) × 0x20`; `GetPanelPtr` (`0x0800A3D8`) uses base `0x0203AC70`, 9 cells lower. The fuzz showed 5 bad calls in 300 (an extra slide bit in `[coll+0x0D]`).
- **Counter stores that would run twice:** `BattleSideBugDrainStep` `0x0800C194`, `BattleStepAngerMode` `0x0800C560`, `BattleActorTimeStopJitterStep` `0x080117FC`. Their C makes the whole step (counters, HP, RNG), so it can't follow the callee hooks; they need a C split into the steps between calls, or a transcription check instead of a C call.
- **`0x08009ADC` and its callers** (`0x08009DC4` `SetPanelType`, `0x08013318`): `mov lr, pc; bx` gives an even `lr`, which the nested-call helper does not model yet.

**Gate (`mmbn-qa gate` on `claude/n15b`, with N15 part 2, relax 3 and Gemini's 51/49/47b/31g/31h): PASS, 22 of 22, 29m36s.** Fuzz RS and BM: 536 rows each, 0 bad. Corpus: 0 bad. Diffs and PET converged on the reference ranges. GCC: 25 files, 0 fails. Decomp: modern-check OK (162 files), modern-test ALL PASSED, RS and BM OK. Smoke, Python = Rust: 2,697,573 calls of 536 functions match the asm (183 required reached).

## Part 3: hooked (5), on cprep52's fixed C (2026-12-28)

Gemini's cprep52 (`3ad4011`) rewrote the time-freeze C to EWRAM form (`0x0203BF90 + side × 0x50`) and fixed the panel base (`0x0203AC70`) in four functions. `core_timefreeze_rom.c` is now in the PC build.

| Hook | RS = BM | Kind | Cycles |
|---|---|---|---|
| `TimeFreezeSlotGet` | `0x080090FE` | leaf | 8 (estimate) |
| `TimeFreezeSetActiveSide` | `0x08008B74` | composite (`TimeFreezeSlotGet` ×2) | 12 (estimate) |
| `BattleCanCounterDimChip` | `0x08009086` | composite (`TimeFreezeSlotGet` ×2) | 20 (estimate) |
| `BattleRegisterDimChipObj` | `0x080090D2` | composite (`TimeFreezeSetActiveSide`, `TimeFreezeSlotGet`) | 30 (estimate) |
| `BattleCheckIcePanelSlide` | `0x0801335A` | composite (`StatusGetBits` ×2, `StatusClearBits`, `PanelGetPtrCall`) | 30 (estimate) |

- None is reached by the corpus, so the cycles are estimates.
- `BattleRegisterDimChipObj`'s C can't run after the body: it re-reads the record's object (+8), which the body has just replaced. It runs first, on the state the asm reads, and the body keeps the old object it read before the C.
- Results (300 fuzz calls, RS and BM; 20-call mutation runs): all 5 have 0 bad, and every mutation is caught. Declined: `RegisterDimChipObj` 26 (a side-2/3 record whose old object is a random word outside EWRAM), `IcePanelSlide` 47 (a slide-table index of 12 or more).
- **Still not hooked:** `BattleCheckDarkHoleCleanse` `0x08013318`. cprep52's sweep found the same `0x0203AD90` panel base in its C (`core_karma_rom.c`), so it goes to Gemini as cprep53. It also calls `0x08009ADC` (`mov lr, pc; bx`).


**Gate (`mmbn-qa gate` on `claude/n15c`, with part 3 and Gemini's cprep52): PASS, 22 of 22, 27m40s.** Fuzz and PET RS and BM: 541 rows each, 0 bad. Diffs and PET converged on the reference ranges. GCC: 25 files, 0 fails. Decomp: modern-check OK (162 files), modern-test ALL PASSED, RS and BM OK. Smoke, Python = Rust: 2,704,043 calls of 541 functions match the asm (183 required reached).

## Part 4: hooked (5), on cprep53/54's callback forms (2026-12-28)

Branch `claude/merge8`: Gemini's cprep53, 54, 55 and 56 merged on main `91b62f5`, the shared `modern_api.h` and `test_modern.c` rebuilt from base `3ad4011` plus each branch's blocks (all 409 + 98 added lines present, brace balance 0). modern-check OK (162 files), modern-test ALL PASSED, RS and BM OK.

| Hook | RS = BM | Area | Kind | Cycles |
|---|---|---|---|---|
| `PanelUpdateFlagsCall` | `0x08009ADC` | `battle_panels.c` | trampoline (`mov lr, pc; bx` into `PanelUpdateFlags`) | 12 (estimate) |
| `PanelSetType` | `0x08009DC4` | `battle_panels.c` | composite (`PanelGetPtrCall`, `PanelUpdateFlagsCall`) | 24 (estimate) |
| `BattleStepAngerMode` | `0x0800C560` | `battle_mood.c` | composite, cprep53's `RomGbaBattleStepAngerModeCb` (9 callees) | 30 (estimate) |
| `BattleSideBugDrainStep` | `0x0800C194` | `battle_mood.c` | composite, cprep54's `...BugDrainStepCb` (4 callees) | 30 (estimate) |
| `BattleActorTimeStopJitterStep` | `0x080117FC` | `battle_mood.c` | composite, cprep54's `...TimeStopJitterStepCb` (2 callees) | 40 (estimate) |

- **Callback-form hooks.** Each callback sets the registers and flags the asm has at its `bl` and runs the callee's own hook. A context field `last` records the last callee: it tells apart call sites of the same callee (`StatusClearAilmentBits` has three in `StepAngerMode`) and finds the exits that end on the function's own flags (`tst`/`beq`, `subs`/`bgt`), which the body then rebuilds.
- **Flags before leaf calls matter.** The status leaves (`0x08012F82`–`0x08012FB0`) don't touch the flags, so the `movs`/`lsls` flags before each `bl` (C = 0) reach the exit. Without them, 51 of 300 (RS) and 158 of 300 (BM) calls had the wrong C flag.
- **`bios` is inherited.** `ClearAngerState` is a `bios` row (a BIOS SWI under it), so `StepAngerMode`, which calls it, is too; without the flag, 4 of 300 RS calls differed in a BIOS scratch word below sp.
- `PanelUpdateFlagsCall` makes its call by hand: the callee's pushed lr is the even `0x08009AE4` that `mov lr, pc` leaves, not `hle_call`'s `bl + 4 | 1`.
- `PanelSetType` declines an out-of-range cell (`GetPanelPtr` returns 0 and the asm would read address 0).
- Results (300 fuzz calls, RS and BM; 20-call mutation runs): all 5 have 0 bad, and every mutation is caught. Declined: `PanelSetType` 130 (out-of-range cells, types of 12 or more), RS `BugDrainStep` 179 and RS `TimeStopJitterStep` 192 (in the RS save's state the callees decline: no player found or `UpdateDrawVis` out of range); BM 0.
- **Still not hooked:** `BattleCheckDarkHoleCleanse` `0x08013318`. Its C (fixed base, cprep53) makes the last step itself, as a single type store. The asm calls `SetPanelType`, which also skips type-0 cells, sets the `+0x12` timer to `0xBE` and calls `PanelUpdateFlags`. Sent to Gemini as cprep61 (a callback form). The earlier note that it calls `0x08009ADC` was wrong: it calls `0x08009ABC` (`PanelGetPtrCall`), and `0x08009ADC` is reached only through `SetPanelType`.
- Cutscene frame stepper `0x0802CFF2` (cprep55's `RomCutsceneStepFrameEx`): not hooked yet.

**Gate (`mmbn-qa gate` on `claude/merge8`, with part 4 and Gemini's cprep53–56): PASS, 22 of 22, 26m32s.** Fuzz, corpus and PET RS and BM: 546 rows each, 0 bad. Diffs and PET converged on the reference ranges. GCC: 25 files, 0 fails. Decomp: modern-check OK (162 files), modern-test ALL PASSED, RS and BM OK. Smoke, Python = Rust: 2,728,868 calls of 546 functions match the asm (183 required reached).

## Part 5: hooked (10), on cprep57–60's C (2026-12-28)

Branch `claude/merge9`: Gemini's cprep57 (`1415c5a`), 58 (`00380d8`), 59 (`987a5a9`) and 60 (`1e4ff97`) merged on main `a365fb1`, the shared files rebuilt from base `91b62f5` plus main's and each branch's blocks (header 328 = 98 + 65 + 72 + 47 + 46 added lines, tests 988 = 409 + 147 + 141 + 164 + 127, brace balance 0). modern-check OK (165 files), modern-test ALL PASSED, RS and BM OK.

| Hook | RS (BM) | Area | Kind | Cycles |
|---|---|---|---|---|
| `ObjectKind5_Spawn` | `0x08004460` | `objects.c` | leaf (32-slot scan) | 40 (estimate) |
| `ObjectSpawn_4_Effect` | `0x080E18EE` (`+0xC`) | `objects.c` | composite, `RomGbaSpawnEffectCb` (`ObjectSpawn_4`); `bios` | 12 (estimate) |
| `ObjectSpawn_4_Parent6B` | `0x080E9988` (`+0xC`) | `objects.c` | composite, `RomGbaSpawnKind4WithParent6BCb` (`ObjectSpawn_4`); `bios` | 16 (estimate) |
| `SceneWarpRequest` | `0x08005664` | `scene_flow.c` (new area) | leaf | 14 (estimate) |
| `SceneWarpIsPending` | `0x08005674` | `scene_flow.c` | leaf | 10 (estimate) |
| `SceneRequestMode10` | `0x08005760` | `scene_flow.c` | leaf | 14 (estimate) |
| `SceneSavePlayerPos` | `0x08005774` | `scene_flow.c` | leaf | 40 (estimate) |
| `StoryBattleRecord` | `0x08007BEC` | `scene_flow.c` | leaf (table from its literal; RS and BM values differ) | 12 (estimate) |
| `StoryBattleRecordAlt` | `0x08007BF6` | `scene_flow.c` | leaf | 12 (estimate) |
| `DialogueSetSubFlags` | `0x0804E660` (`+8`) | `scene_flow.c` | leaf | 16 (estimate) |

- Results (300 fuzz calls, RS and BM; 20-call mutation runs): all 10 have 0 bad, none declined, and every mutation is caught. The quick runs already reach `SceneWarpIsPending` (2,448 RS / 2,096 BM calls), `DialogueSetSubFlags` (100 BM) and `ObjectKind5_Spawn` (1 RS).
- The two effect spawners call `ObjectSpawn_4`, a `bios` row, so they are `bios` rows too. Their `bl` addresses come from the entry pc (BM is `+0xC`).
- The PC build now also compiles `core_effect_spawn_rom.c`, `core_dialogue_open_rom.c`, `core_turn_transition_rom.c` and `core_form_rom.c` (which `RomFormTurnStart` needs).
- **Already hooked before cprep57:** the seven spawn wrappers `0x080032B8`–`0x08003360` (on `BN4_SPAWN_COMMON`'s C); cprep57's copies stay unused.
- **Not hooked yet, callees without hooks:** `ObjectKind5_Delete` (`SpriteObj_FreeAffine` `0x08002DBE`), `TileAnim_StartList` (`TileAnim_Start` `0x08002048`), `Object_SpawnList` and `Object_DeleteKindsByMask` (indirect calls through ROM tables), the scene requests `0x080054EE`–`0x08005710` and `warp` (fade, sound, event-flag and teardown callees), `MapSpawnNPCs`, `0x0802A4C8`, `OpenCustomDialogue` (DMA, copies, VRAM), `0x0805393C`, and the tournament start and its callees (RNG, copies).

**Gate (`mmbn-qa gate` on `claude/merge9`, with part 5 and Gemini's cprep57–60): PASS, 22 of 22, 27m03s.** Fuzz, corpus and PET RS and BM: 556 rows each, 0 bad. Diffs and PET converged on the reference ranges. GCC: 26 files, 0 fails. Decomp: modern-check OK (165 files), modern-test ALL PASSED, RS and BM OK. Smoke, Python = Rust: 2,739,584 calls of 556 functions match the asm (183 required reached).

## Part 6: hooked (7), the callees that block the most composites (2026-12-28)

Branch `claude/n15f`, from main `fab6513`. No decomp changes.

| Hook | RS (BM) | Area | Kind | Cycles |
|---|---|---|---|---|
| `ClearEventFlagHL` | `0x08025064` (`+4`) | `ngplus.c` | leaf, a third mode of `SetEventFlagHL`'s code (`EventFlagClear`) | as `SetEventFlagHL` |
| `OamAffinePoolFree` | `0x08025CC6` (`+4`) | `objects.c` | leaf, `RomGbaOamAffinePoolFree` | 14 (estimate) |
| `SpriteObj_FreeAffine` | `0x08002DBE` | `objects.c` | composite (`OamAffinePoolFree`), `RomGbaSpriteObjFreeAffine` | 30 (estimate) |
| `ObjectKind5_Delete` | `0x0800449A` | `objects.c` | composite (`SpriteObj_FreeAffine`), cprep57's `RomGbaObjKind5DeleteCb` | 24 (estimate) |
| `SoundQueue_SongNumStart` | `0x0800059E` | `sprite_loader.c` | composite (`SoundQueue_Enqueue`; `m4aSongNumStart` from the literal at `0x08000760`, RS and BM values differ) | 14 (estimate) |
| `PlaySoundEffect` | `0x08000560` | `sprite_loader.c` | composite (`SoundQueue_SongNumStart`); 872 callers | 22 (estimate) |
| `SoundQueue_StopAllAndClearBgm` | `0x080006D4` | `sprite_loader.c` | composite (`SoundQueue_Enqueue`), plus its `[[sl+0x40]+0x19] = 0xFF` store | 24 (estimate) |

- Results (300 fuzz calls, RS and BM; 20-call mutation runs): all 7 have 0 bad, and every mutation is caught. `OamAffinePoolFree` declines 44 (a slot of 32 or more: `lsrs` takes r0's low byte, the C refuses it). The BM quick run reaches `SpriteObj_FreeAffine` and `OamAffinePoolFree` 449 times, beyond the fuzz.
- `SpriteObj_FreeAffine`'s C makes the stores and the free before the hooked call; the free's hook then clears the same bit again (idempotent).
- **What this unblocks:** every composite whose only unhooked callee was `PlaySoundEffect`, `ClearEventFlagHL` or `SpriteObj_FreeAffine`. Among cprep58's C, `MapSpawnNPCs` still waits on `0x08026748`, and the scene requests wait on `ScreenFadeStart` `0x08005AFC`.

**Gate (`mmbn-qa gate` on `claude/n15f`, with part 6): PASS, 22 of 22, 27m57s.** Fuzz and PET RS and BM: 563 rows each, 0 bad. Diffs and PET converged on the reference ranges. GCC: 26 files, 0 fails. Decomp: modern-check OK (165 files), modern-test ALL PASSED, RS and BM OK. Smoke, Python = Rust: 2,748,838 calls of 563 functions match the asm (183 required reached).

## Parts 7 and 8: hooked (6), fades and object deletes (2026-12-28)

Branch `claude/n15g`, from main `82dfa08`. No decomp changes. CMake adds `core_anim_rom.c`.

| Hook | RS | Area | Kind | Cycles |
|---|---|---|---|---|
| `PaletteEffect_Stop` | `0x08002546` | `scene_flow.c` | leaf, `RomPalFxStop` | 12 (estimate) |
| `ScreenFadeStopChannel` | `0x08005BB4` | `scene_flow.c` | composite (two calls, at `0x08005BD0` and `0x08005BD8`), its stores made directly | 40 (estimate) |
| `ScreenFadeStartCh0` | `0x08005AFC` | `scene_flow.c` | composite (call at `0x08005B10`), `RomGbaScreenFadeStartCh0` | 60 (estimate) |
| `ObjectKind0_Delete` | `0x0800390E` | `objects.c` | composite (`SpriteObj_FreeAffine`), its two stores made directly (no C yet) | 24 (estimate) |
| `ObjectKind2_Delete` | `0x0800427A` | `objects.c` | composite (`SpriteObj_FreeAffine`), its two stores made directly | 24 (estimate) |
| `ObjectDeleteKindsByMask` | `0x08003516` | `objects.c` | composite, transcribed loop; each kind's delete is called through the table (`mov lr, pc; bx r7`, lr `0x08003546`) | 30 (estimate) |

- Results (300 fuzz calls, RS and BM; 20-call mutation runs): all 6 have 0 bad, and every mutation is caught. Declines: `PaletteEffect_Stop` 37, `ScreenFadeStopChannel` 33, `ScreenFadeStartCh0` 19, `ObjectDeleteKindsByMask` 181 (a mask of 0x40 or more, or a nested delete that declines: kinds 1, 3 and 4 use `Object_Delete` `0x080033D4`, which is hooked but declines the fuzz's random objects).
- **Two fixes before the pass:**
  - `ObjectKind2_Delete` first ran its C, `RomGbaObjectKind2Delete`. That C frees the affine slot itself, so the hooked free after it saw a freed slot and returned another r0 (0x84 for 5). The hook now makes the two stores directly. Hooking the C needs a callback form, like kind 5's.
  - `ObjectDeleteKindsByMask` called the kind deletes with r15 still at its own address. The deletes find their `bl` from r15, so lr came out as `0x08003531`. r15 is now set to the target first.
- **What this unblocks:** `NpcSpawnList` `0x08026748`, which calls `ObjectDeleteKindsByMask` (it still needs cprep62's callback form), and the fade half of the scene requests.

## Part 9: hooked (3), cprep62's kind-2 spawn and the NPC spawn list (2026-12-28)

Branch `claude/n15g`, with Gemini's cprep62–65 merged (`c520b9b`). CMake adds `core_fill_rom.c`, `core_kind2_spawn_rom.c` and `core_npc_list_rom.c`.

| Hook | RS (BM) | Area | Kind | Cycles |
|---|---|---|---|---|
| `ObjectKind2_Spawn` | `0x08004224` | `objects.c` | composite, `RomGbaObjKind2SpawnCb`; its `ByteFill` made in the callback | 60 (estimate) |
| `NpcSpawnEntry` | `0x08026774` (`+4`) | `objects.c` | composite (`ObjectKind2_Spawn`), `RomGbaNpcSpawnEntryCb` | 20 (estimate) |
| `NpcSpawnList` | `0x08026748` (`+4`) | `objects.c` | composite (`ObjectDeleteKindsByMask`, then `NpcSpawnEntry` per word), `RomGbaNpcSpawnListCb`; declines a list that isn't word-aligned EWRAM or ROM, or is over 256 entries | 30 (estimate) |

- Results (300 fuzz calls, RS and BM; 20-call mutation runs): all 3 have 0 bad, and every mutation is caught.
- **`ByteFill` `0x080009BC` was hooked and then dropped.** It matched (0 bad), but its loop is `bne sub_080009BC`: it branches back to its own entry, so the hook fired on every byte and declined each time (7,077,900 declined calls in a 1,300-frame run). `ObjectKind2_Spawn` now makes that fill itself.
- **`ZeroFillByByte` `0x0800090C` was hooked and then dropped.** Every call matched (fuzz and real, 0 bad), and `--hle probe` gives exactly 12 cycles per byte minus 2 (58 for 5 B, 478 for 40 B, 15,358 for 1,280 B). But with all hooks on, the forced-battle diff stopped converging (diverged from frame 6 for good, against the reference 6..802) once its 25-byte fills from the NaviCust bug compile (`bl` at `0x080474DA`) ran as C. With only fills of 8 bytes or less it converged. Timing is the likely cause; not settled.
- **First gate (`claude/n15g`, 98 min): FAIL, 16 of 22.** Besides the forced diff above:
  - the `NpcSpawnList` fuzz passed unaligned lists. The C declines them, but in check mode the asm still ran: it read rotated words that are never `0xFF` and walked through memory (230,168 nested `NpcSpawnEntry` calls in the BM smoke run, mismatches in nested calls, and both fuzz runs crashed on illegal opcodes). The fuzz now passes aligned lists only, as the game does;
  - cycles were estimates. Now from `--hle probe` on the forced battle: `PaletteEffect_Stop` 21, `ScreenFadeStopChannel` 69 + 2 × (21 + 4) = 119, `ScreenFadeStartCh0` 162 + (119 + 4) = 285, `NpcSpawnList` 20 for the same list.
- **Second gate: stopped.** The machine slept 13.5 hours during it, and `fuzz_rs.err` had grown to 10 GB of illegal-opcode lines. The cause was the `ObjectDeleteKindsByMask` fuzz: it set random mask bits for kinds 1, 3 and 4, whose delete is `Object_Delete` (it unlinks list nodes), and the bits outlived the call, so later code ran empty slots and the asm followed garbage pointers. The quick check missed it: it fuzzes one name with only `GetRNG` beside it. The fuzz now uses kinds 0, 2 and 5 (mask `0x25`) and the game's own mask words; the full `--hle check --hle-fuzz 300` run is clean on RS and BM (0 crashes, 0 bad).
- **Third gate: FAIL, 18 of 22**, only the four fuzz steps (fuzz RS and BM, both smoke runs): 0 bad rows, but "some did not return". All 46 stuck calls were `ObjectDeleteKindsByMask` with a mask of `0x40` or more: the C declines it, but the asm reads past its tables and never returns. The fuzz now sends masks of kinds 0, 2 and 5 only; the full RS fuzz returns every call (exit 0, 0 bad).
- **A bisect trap:** a name list grepped from the `{ "Name", 0x…` rows has 522 names, not 573 (macro-built rows don't match). `--hle probe` prints every row; take the list from there.
- Nested hooks that find their `bl` addresses from r15 (`NpcSpawnEntry`, BM +4) are called through `call_at`, which sets r15 to the callee first (the same fix as part 8's).
- **What this unblocks:** `MapSpawnNPCs` (cprep58's C) and `NpcClearList` `0x0802A438` (cprep62's callback form).

**Gate 4 (`mmbn-qa gate` on `claude/n15g` `605b281`, parts 7–9 and Gemini's cprep62–65): PASS, 22 of 22, 74m46s** (the machine was busy with Gemini's builds). Fuzz, corpus and PET RS and BM: 572 rows each, 0 bad, every fuzz call returned. Diffs converged on the reference ranges (walk 6..2185, battle 6..1727, forced 6..802). GCC: 26 files, 0 fails. Decomp: modern-check OK (172 files), modern-test ALL PASSED, RS and BM OK. Smoke, Python = Rust: 2,771,469 calls of 572 functions match the asm (183 required reached). Then merged with main after cov100-a (`47a7a48`): RS and BM OK, modern-check and modern-test pass, forced diff converged 6..802.

## Part 10: hooked (16), on cprep58–68's C (2026-12-29)

Branch `claude/n15h`, from main `e369f36` (cprep66–90 merged). CMake adds `core_map_npc_spawn_rom.c` and `core_tile_anim_calls_rom.c`. New area file `ports/common/hle/tile_anim.c`. 588 rows.

| Hook | RS (BM) | Area | Kind | Cycles |
|---|---|---|---|---|
| `CsOp1E_JumpIfGs10Eq`, `CsOp1F_JumpIfGs10Ne`, `CsOp22_JumpIfGs0AEq`, `CsOp23_JumpIfProgress0ANe` | `0x0802C612`, `0x0802C636`, `0x0802C65A`, `0x0802C67E` (`+4`) | `cutscene.c` | leaves: a byte of `[sl+0x40]` (game state) or `[sl+0x44]` (progress) against code[1]; cprep63's `RomMsOp0A/0B/10/11` | 130 (estimate, no calls in the corpus) |
| `CsOp55_SwapOpponentProgress` | `0x0802CE6E` (`+4`) | `cutscene.c` | leaf: saves or restores game state +6/+7, from the opponent table; `RomMsOp33` | 90 / 60 (estimates) |
| `NpcClearList` | `0x0802A438` (`+4`) | `objects.c` | composite: `NpcSpawnList` on the empty list after it; `RomGbaNpcClearListCb` | 16 (estimate) |
| `MapSpawnNPCs` | `0x0802A3D2` (`+4`) | `objects.c` | composite: `TestEventFlagHL` (0x1181), the RW/CW map table, `NpcSpawnList`, `ClearEventFlagHL`; `RomGbaMapSpawnNpcsCb` | 83 + callees (probe 195) |
| `PaletteEffect_Set` | `0x08002524` | `tile_anim.c` | leaf, `RomGbaPalFxSet` | 41 / 33 (probe) |
| `TileAnimHandler_DmaCopy`, `_PaletteEffect`, `_PlaySound`, `_EventFlag` | `0x08002168`, `0x080024BC`, `0x080024D6`, `0x080024E4` | `tile_anim.c` | composites, one callee each; cprep68's handler C | 33, 44 (probe); 30, 34 (estimates) |
| `TileAnim_Start`, `TileAnim_Stop`, `TileAnim_StartList`, `TileAnim_UpdateAll` | `0x08002048`, `0x08002098`, `0x08002500`, `0x080020C0` | `tile_anim.c` | composites; the handler through `mov lr, pc; bx r6` (even lr); `UpdateAll` runs every frame | 151, 40, 25 + 43 per entry, 29 + 22 per slot + 22 per active slot (probe; Stop estimated) |

- Results: quick check (300 fuzz calls, RS and BM; 20-call mutation runs): all 16 have 0 bad, and every mutation is caught. `TileAnim_UpdateAll` matches on about 1,270 real calls per run.
- **Declined on purpose:** `TileAnim_Start` and `UpdateAll` decline a call that would reach the compose (offset 4) or patch-map (offset 8) handler, whose callees have no hook yet. In the BM fuzz run, 230 of 1,572 `UpdateAll` calls decline for that reason.
- **The fuzz uses the game's own data.** Random descriptors or frames would send the asm through random flags and DMA, and slots past 17 overwrite the palette effects and the object masks (part 9's lesson). `MapSpawnNPCs` gets only groups that have a map table: 9 of the 21 CW groups (`0x83`–`0x87`, `0x89`–`0x8B`, `0x8F`) are null in both ROMs, and the asm would read a list from the BIOS.
- **The forced-battle diff found one cycle error.** With all 588 hooks it never converged; bisecting by group, then by row, gave `TileAnim_StartList`. Check mode on the forced run: 0 bad, so it was timing. The probe gave the cost: 2,188 = 25 + 2,120 (one `Start`) + 43, and 1,006 = 25 + 3 × (284 + 43). I charged 12 per entry around the nested `Start`, not 43. Fixed, the forced diff converges on 6..802 again.
- With all 588 hooks: walk (6..2185), battle (6..1727) and forced (6..802) diffs converge on the reference ranges; the full `--hle check --hle-fuzz 300` run is clean on RS and BM (exit 0, 588 rows, 0 bad, every call returned).
- **Not hooked yet:** `OpenCustomDialogue` `0x0804E3B4` needs `ZeroFillByEightWords` `0x08000958` and `CopyByEightWords` `0x080009A8` (BIOS `CpuFastSet`), whose cost depends on the length and the destination's bus; the probe's histogram stops at 511 cycles, and the dialogue's fills are thousands, so their charge needs a per-length cycle log first. `Object_SpawnList` `0x080034E4` needs kind 0's spawn `0x080038D4` hooked.

**Gate (`mmbn-qa gate` on `claude/n15h` `908e2c0`): PASS, 22 of 22, 29m36s.** Fuzz, corpus and PET RS and BM: 588 rows each, 0 bad. Diffs converged on the reference ranges (walk 6..2185, battle 6..1727, forced 6..802, PET 6..5853 / 6..5852). GCC: 27 files, 0 fails. Decomp: modern-check OK (197 files), modern-test ALL PASSED, RS and BM OK. Smoke, Python = Rust: 2,814,234 calls of 588 functions match the asm (183 required reached).

## Part 11: hooked (3), tile compose and the object spawn list (2026-12-29)

Branch `claude/n15i`, from main `2ee3cd7` (cprep91–113 merged) plus the wave-3 queue commit `f76066d`. 591 rows.

| Hook | RS (BM) | Area | Kind | Cycles |
|---|---|---|---|---|
| `TileAnimHandler_ComposeTiles` | `0x080021B8` | `tile_anim.c` | composite: per tile a copy leaf through `gTileCopyFlipHandlers` (`mov lr, pc; bx r0`), made with `RomCopyTile4bpp`; then `DmaQueue_PushMode2`; cprep68's `RomGbaTileAnimHandlerComposeCb` | 87 + 83 per tile + the leaf (normal / V flip 115, H / HV flip 392) + the DMA's 90 + 4 (probe) |
| `ObjectKind0_Spawn` | `0x080038D4` | `objects.c` | leaf, transcribed (no decomp C, like `ObjectKind0_Delete`): one 0xA8-byte slot at `0x0200A610`, mask `0x0200A5FC` | 88 (probe) |
| `Object_SpawnList` | `0x080034E4` | `objects.c` | composite: each 0x14-byte entry's spawn through `gObjectSpawnTable` `0x080030B4` (`mov lr, pc; bx r6`); every kind 0–7 now has a hook | 38 + 128 per entry + the spawn (probe) |

- **Fixes in part 10's hooks.** Compose's H flips leave r8 = `0xFF00FF00` and sb = `0xF0F0F0F0`. `TileAnim_Start` and `TileAnim_UpdateAll` end with `pop {r1-r3}; mov r8, r1; mov sb, r2; mov ip, r3`, so the C now does that too (before, no handler they reached changed r8 or sb). Only offset 8 (patch-map, a full map redraw at `0x0802650C`) is declined now.
- **Compose's stack.** `DmaQueue_PushMode2` pushes r4–r7 after compose's `pop {r0}`. The first try called it with the `{r0}` word still pushed, so its pushes landed 4 bytes low: 4 bad stack bytes per call. Fixed.
- **Compose's fuzz** needs a compose slot: a non-compose frame sends the asm to garbage (illegal opcodes). It uses the game's own slot of offset 4, or a stand-in: the ROM frame `0x08027AC0` (BM `+4`), whose list `0x0836DF38` has entries under `0x1000` (flips 0–3 only), tiles from ROM `0x08100000`, 0–8 tiles, scratch buffer 0 or 1.
- **Cycles, from the probe.** Temporary probe rows on the four copy leaves gave 115 / 392 exactly. Forced (9 normal tiles) = 1,963, and the battle's smallest mix (9 cheap, 7 flipped) = 5,288. Solved: 181 fixed + 83 per tile. Checks: the battle's 8 + 8 mixes come to 5,565 (probe max 5,583), and the run's mean comes to 5,546.6 (probe 5,547.2). `Object_SpawnList`: an empty list costs 38; walk 254 = 38 + 128 + 88 (kind 0) and forced 314 = 38 + 128 + 148 (kind 5) fit the same 128.
- **The spawn list's fuzz** uses kinds 0, 2 and 5 only (bitmask pools, with random masks). Kinds 1, 3 and 4 link list nodes, and random ones crash later frames (part 9's lesson); real calls cover them.
- Quick check (300 fuzz calls, RS and BM; 20-call mutation runs): compose 300 / 328, kind 0 spawn and spawn list 301 each, all 0 bad, every mutation caught; `TileAnim_Start` and `UpdateAll` re-checked after the r8 fix, 0 bad on both games.
- With all 591 hooks: walk (6..2185), battle (6..1727) and forced (6..802) diffs converge on the reference ranges.
- **Not hooked yet:** patch-map (offset 8) and its map redraw `0x0802650C`; `OpenCustomDialogue` (the `CpuFastSet` wrappers, as part 10 says).

**Gate (`mmbn-qa gate` on `claude/n15i` `91ffae5`): PASS, 22 of 22, 36m10s.** Fuzz, corpus and PET RS and BM: 591 rows each, 0 bad. Diffs converged on the reference ranges (walk 6..2185, battle 6..1727, forced 6..802, PET 6..5853 / 6..5852). GCC: 27 files, 0 fails. Decomp: modern-check OK (220 files), modern-test ALL PASSED, RS and BM OK. Smoke, Python = Rust: 2,817,548 calls of 591 functions match the asm (183 required reached).
