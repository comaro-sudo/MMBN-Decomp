# Handoff: Gemini to Claude — C prep round 10 (`gemini/cprep10`, 2026-12-26)

## Goal & Current Status

- **Branch:** `gemini/cprep10`, stacked cleanly on `gemini/cprep9` (`c8c76ac`).
- **No existing signatures changed; no duplicate C copies deleted or renamed.**
- **Completed:**
  - **Part D (Custom Screen — all 46 survey functions audited):** 14 already had C (`cprep5`/`cprep6`/`core_pa_rom.c`/`core_custom_pick_rom.c`), **9 new functions implemented** (plus pure leaf callees `0x08008592` & `0x08007ECA`), and 23 blocked/orchestrator functions tabulated with exact callees below.
  - **Part B (Mettaur `0x080B38B0` — 100% complete):** Implemented all 4 leaf callees (`0x080143A8`, `0x080143CA`, `0x0800AB64`, `0x08012D9A`), all 4 cases (`0x080B38D4`, `0x080B3918`, `0x080B3940`, `0x080B3972`), and the dispatcher `0x080B38B0` (`RomEnemyMettaurMoveStep`), with only `BN4_SPAWN_EFFECT` (`0x080E18EE`) behind an optional callback.
  - **Part A (Cutscene opcodes — A1, A3, A4, A5 + A2 `2CC84` done):** Implemented 12 cutscene opcodes + 6 pure leaf callees (`0x080538F8`, `0x08053908`, `0x0804E558`, `0x08043190`, `0x080431A8`, `0x080431B4`). Only **20** of the 96 survey cutscene functions still have no C (all in A2 `0x0802C778..0x0802CC9C` + `0x0802CEFC`).
  - **Part C (NPC VM 19 functions):** Implemented 5 pure/near-leaf functions (`A8A56`, `A8A96`, `A8CB8`, `A8D2E`, `A8DCA`); audited the remaining 14 (all tiny SpriteObj/Sound/MD/Tournament wrappers) below.
  - **Verification:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

---

## Part D: All 46 Custom Screen Functions (`0x0801E884..0x08020350`, RS == BM)

### Already Had C (14)
- `1ED74` (0/3574/2955, `RomCustomDrawCursorMain`, `cprep5`)
- `1EDA4` (0/100/0, `RomCustomDrawCursorSub`, `cprep5`)
- `1EE38` (0/3674/2955, `RomCustomPushCursorOam`, `cprep5`)
- `1EECC` (0/3584/2965, `RomCustomDrawGaugeScroll`, `cprep5`)
- `1EF00` (0/3674/0, `RomCustomDrawOkButton`, `cprep5`)
- `1F390` (`RomPaCheck`, `core_pa_rom.c`)
- `1F4E4` (`RomPaLibraryEventFlag` + `RomGbaWriteChipKey`, `core_pa_rom.c`)
- `1F58C` (0/15/15, `RomCustomPushChipIconDma`, `cprep5`)
- `1F59C` (0/15/15, `RomCustomGetChipIconAddr`, `cprep5`)
- `1FAB8` (`RomCustomReadHandOrSpecialChip`, `core_custom_pick_rom.c`)
- `1FDA4` (`RomCustomGetCursorDescBank`, `cprep6`)
- `1FDEC` (0/148/3, `RomCustomPushDmaRepeat64`, `cprep5`)
- `1FE44` (`RomCustomPushPreviewOkDma`, `cprep6`)
- `1FE78` (`RomCustomPushPreviewAddDma`, `cprep6`)

### Newly Implemented in `cprep10` (9 + 2 leaf callees)

| Addr | Calls | C Symbol | File | Notes |
|---|---|---|---|---|
| `0x08008592` | callee | `RomGbaPickGateCheckIcon` | `core_custom_pick_rom.c` | Pure EWRAM/ROM leaf (callee of `202D6`). |
| `0x080202D6` | 0/15/15 | `RomGbaCustomIconGate` | `core_custom_pick_rom.c` | Pure EWRAM/ROM leaf via `0x08008592` + `1EF4C`. |
| `0x0801EDD4` | 0/0/0 | `RomCustomDrawCursorMainAt38_80` | `core_custom_screen_rom.c` | Calls `1EE38` with `dat_0801EDE8`. |
| `0x0801EE08` | 0/0/0 | `RomCustomDrawCursorSubAt` | `core_custom_screen_rom.c` | Calls `1EE38` with `dat_0801EE18`. |
| `0x0801F580` | 0/15/15 | `RomCustomGateAndPushChipIconDma` | `core_custom_screen_rom.c` | Calls `202D6` + `1F58C`. |
| `0x0801F5BC` | 0/8/8 | `RomCustomPushChipCodeDma` | `core_custom_screen_rom.c` | Calls `1F5CC` + `DmaQueue_PushMode2`. |
| `0x0801F728` | 0/6/6 | `RomCustomPushPickedSlotIconDma` | `core_custom_screen_rom.c` | Calls `1F580` (`dst = 0x0600A340 + slot*0x80`). |
| `0x0801F8BC` | 0/0/0 | `RomCustomTryActivateUnitePhase` | `core_custom_screen_rom.c` | Pure EWRAM leaf (`+0x0D != 0 && +0x0C != 2 -> +0x0C = 2`). |
| `0x0801FDFE` | 0/20/0 | `RomCustomPushPreviewFrameDma` | `core_custom_screen_rom.c` | Calls `1FDEC` + `DmaQueue_PushMode2`. |
| `0x08007ECA` | callee | `RomBattleStateSetFlags11` | `core_custom_screen_rom.c` | Pure EWRAM leaf (`[[sl+0x18]+0x11] |= mask`). |
| `0x08020340` | 0/1/1 | `RomCustomExitRestoreState` | `core_custom_screen_rom.c` | Pure EWRAM leaf via `0x08007ECA`. |

### Blocked (23, with Exact Blocking Callees)
- **IWRAM trampoline `0x08001DFC` / `0x08001E18`:** `1EE6C` (0/3674/2955, reaches `1EEB8`/`1DFC` unless early-out `0x08007E4E==0`), `1EEB8` (`BgFillRect` `0x08001E18`), `1FAE0` (`1DFC`), `1FB6E` (`1DFC`), `1F898` (calls `1FAE0`/`1FB6E`).
- **HUD/Text renderer `0x0805397C`:** `1FC40` (0/106/1, calls `0x0805397C`), `1FC00` (0/126/1, calls `1FC40`).
- **UI/Sound/Dialogue orchestrators:** `1F73C` (0/41/41, pick UI), `1F8D6` (unpick UI), `20350` (0/3573/2954, input loop calling `1F73C`/`1F8D6`/`PlaySoundEffect`/`OpenCustomDialogue`), `1E884` (`0x08016148`), `1E8BC` (`OpenCustomDialogue`), `1E96C` (battle HUD setup: `1E1B4`, `166F0`, `159A6`, `15B9E`, `15B24`, `15B54`), `1EA1E` (`0x080134C4`, `0x0800D756`).
- **Larger leaf-candidate routines deferred (low/zero battle calls):** `1E89C` (`ScreenFadeIsBusy`), `1EA9A` (`0x0800D772`), `1EB06` (`BN4_GET_CHIP`), `1F034` (battle-start commit, 108 insns), `1F226`/`1F242`/`1F29A` (chip deck/list builders), `1F548` (PA wrapper around `1F390`), `1F674` (hand redraw wrapper, 71 insns).

---

## Part B: Mettaur Move State Machine `0x080B38B0` (`core_enemy_ai_rom.c`)

- `0x080143A8` `RomGbaPanelReserve` (pure EWRAM leaf)
- `0x080143CA` `RomGbaPanelUnreserve` (pure EWRAM leaf)
- `0x0800AB64` `RomGbaActorSnapPosToPanel` (pure EWRAM leaf)
- `0x08012D9A` `RomGbaActorUpdateFacingFromMove` (pure EWRAM leaf via `RomBattlePanelDirection`)
- `0x080B38D4` `RomEnemyMettaurMoveCase0` (`[CALLS UNHOOKED: BN4_SPAWN_EFFECT 0x080E18EE]` via optional `spawnFxFn`)
- `0x080B3918` `RomEnemyMettaurMoveCase1`, `0x080B3940` `Case2`, `0x080B3972` `Case3` (all pure EWRAM leaves)
- `0x080B38B0` `RomEnemyMettaurMoveStep` (4-case dispatcher over `[actor + 0x0A]`)

---

## Part A: Cutscene Opcodes (`core_cutscene_vm_rom.c`, BM = RS + 4)

### Newly Implemented (12 opcodes + 6 pure leaf callees)
- **A1:** `0x080538F8` (`RomGbaDialogueSetFlags`), `0x08053908` (`RomGbaDialogueClearFlags`), `0x0804E558` (`RomGbaDialogueClose`), `0x0802C70C` (`Op37`), `0x0802C718` (`Op38`) — all pure EWRAM leaves.
- **A2:** `0x0802CC84` (`Op48` CallNative callback).
- **A3:** `0x0802CDEE` (`Op51` StoryBattle), `0x0802CE1E` (`Op52` StartTournament), `0x0802CE32` (`Op53` AdvanceRound), `0x0802CE4A` (`Op54` OpenBracket) — all via optional callbacks.
- **A4:** `0x080431B4` (`RomGbaGsSetState2`), `0x08043190` (`RomGbaCutsceneSetFlag1165AndState2`), `0x080431A8` (`RomGbaCutsceneClearFlag1165`), `0x0802CF10` (`Op58`), `0x0802CF1C` (`Op59`), `0x0802CF28` (`Op5A`) (all pure EWRAM leaves), `0x0802CF34` (`Op5B` `ResetHBlankAndVBlankCallbacks` callback).
- **A5:** `0x0802CF9A` (`Op64` `BattleSetSideTradedNavi` callback).

### Cutscene VM Coverage Status (`0x0802BDAC..0x0802CFF2`, 96 survey functions)
- **76 of 96 now have C** across `core_cutscene_vm_rom.c` and `core_map_script_vm_rom.c`.
- **20 remaining without C:** `0x0802C778` (15-entry `code_06` table `dat_0802C794`: `0x080A6CF2..0x080A700E`), `0x0802C7D0` (4-entry `code_06` table `dat_0802C800`), `2C810`, `2C8A0`, `2C920`, `2C940`, `2C954`, `2C9DC`, `2CA08`, `2CA3C`, `2CA74` (NPC/overworld cutscene commands calling `0x080A6D7C..0x080A6FF4`), `2CAA8`, `2CAF2`, `2CB56` (`ObjectKind5_Spawn`), `2CBCA`, `2CBEC` (`ObjectKind5_Delete`), `2CC14` (scene/map reload), `2CC9C` (warp), and `2CEFC` (`sub_080430AC`).

---

## Part C: Remaining 19 NPC VM Functions (`core_npc_vm_rom.c`, BM +0xC)

- **Implemented (5):** `0x080A8A56` (op `0x2A`, pure leaf), `0x080A8A96` (op `0x2E`, pure leaf), `0x080A8CB8` (op `0x44`, pure leaf), `0x080A8D2E` (`RomGbaNpcOp4A_CameraShake`, pure EWRAM leaf), `0x080A8DCA` (`RomGbaNpcPushInteractCol`, `CylinderCol_Push` `0x0800366C`).
- **Audited / Remaining 14 (all tiny external-subsystem wrappers):**
  - Sound/Music (stay unhooked): `A89AC` (`PlaySoundEffect`), `A8D0A` (`BN4_PLAY_MUSIC`).
  - SpriteObj wrappers (callees already hooked in `sprites.c`): `A8A6E` (`SetFlashColor`), `A8A7E` (`Disable/SetMosaic`), `A8AA2` (`Free/Alloc/SetAffine`), `A8ABA` (`FreeAffine`), `A8AC4` (`Disable/EnableAlphaBlend`), `A8CF0` (`ClearModeBits`/`SetMode2Bits`), `A8D1A` (`SetFlag3Bit5`), `A8D24` (`ResumeAnim`).
  - Unhooked callees: `A89BC` (MysteryData spawn `0x080ADF80` + `BN4_SPRITE_LOAD` + `ObjectKind2_Delete`), `A8C80`/`A8C9C` (`TournamentGetRound` `0x08043F4C`), `A8E1E` (`SpriteObj_SetAnimIndex_Alt` + `IwramSpriteCall_632C_Obj`).

---

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_custom_pick_rom.c` (Part D)
- `MMBN4-Decomp/decomp/src/modern/core_custom_screen_rom.c` (Part D)
- `MMBN4-Decomp/decomp/src/modern/core_enemy_ai_rom.c` (Part B)
- `MMBN4-Decomp/decomp/src/modern/core_cutscene_vm_rom.c` (Part A)
- `MMBN4-Decomp/decomp/src/modern/core_npc_vm_rom.c` (Part C)
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep10.md` (this file)
