# Handoff: Gemini to Claude — C prep round 9 (`gemini/cprep9`, 2026-12-26)

## Goal & Current Status

- **Branch:** `gemini/cprep9`, stacked cleanly on `gemini/cprep8` (`8a78ca4`).
- **No existing signatures changed.** All additions are new functions/structs.
- **Completed:**
  - **Part B (Camera sub-VM `0x0802BE0C` + B1/B2/B3):**
    - **B1:** Confirmed `ScreenFadeStart` (`0x08005AFC`), `ScreenFadeIsBusy` (`0x08005B7C`), `CameraShakeSet` (`0x0802608C`), `TileAnim_Start` (`0x08002048`), and `TileAnim_Stop` (`0x08002098`) already have C (`core_fade_rom.c`, `core_camera_rom.c`, `core_tilemap_rom.c`). Implemented the remaining 3 pure EWRAM leaves: `0x08053918` (`RomGbaDialogueIsBusy`), `0x08053928` (`RomGbaDialogueGetChoice`), and `0x08025FCA` (`RomGbaCameraSetFollow`).
    - **B2:** Ported `0x0802BDE8` (`RomGbaCutsceneCamStart`), `0x0802BDFA` (`RomGbaCutsceneCamStop`), and the full 17-opcode camera sub-VM `0x0802BE0C` (`RomGbaCutsceneCamSubVmStep`), with 10 pure EWRAM opcodes running directly and 7 external opcodes (`0x18`, `0x20`, `0x24`, `0x28`, `0x2C`, `0x38`, `0x3C`) routed through optional `RomCsCamExtCallbacks`.
    - **B3:** Added `RomGbaCutsceneCamSubVmAuxAdapter(void *ctx)` matching `RomCutsceneAuxFn` (`u32 (*)(void *)`). **The cutscene frame stepper `0x0802CFF2` is now portable** for all traced opcodes + pure camera sub-VM scripts (and cleanly declines scripts hitting unhooked opcodes or external cam-VM callbacks).
  - **Part C (C1–C3):**
    - **C1:** Implemented all 5 callees of `BN4_CHIP_ATTACK` (`0x0800C47A`, `0x0800C4C4`, `0x0800C5EA` + `0x0800C67E`, `0x0800EC68` + `0x0800ECE6`/`0x0800ECF2`, `0x0800ECFE`).
    - **C2:** Audited `dat_08019380` (`BN4_CHIP_POWERS`: 51 entries, 9 unique functions) and implemented all 9 handlers + the full `0x08019348` (`RomGbaChipPowerResolve`) dispatcher.
    - **C3:** Implemented `0x08047694` (`RomGbaNaviCustBugLevel`, pure EWRAM leaf) and `0x0802D4D4` (`RomGbaRecalcMaxHp`, pure EWRAM leaf) — **100% unblocks karma `0x0800F6C4`**.
  - **Part A (A1, A2, A4):** Implemented all 7 A1 wait/poll opcodes (`0x0802C478`, `2C49E`, `2C4B8`, `2C4CC`, `2C528`, `2C53A`, `2C582`), A2 `0x0802C6DE` & `0x0802C73C` (pure leaf), and A4 `0x0802CDB8` (pure leaf) & `0x0802CEE0` (pure leaf). Remaining A2/A3/A4 opcodes listed below.
  - **Part D (D1 + D2):** Audited `sub_080B38B0` (4-case non-leaf Mettaur move state machine, exact callees listed below); recorded D2 duplicate verdicts and added one-line comments to the non-canonical copies (`core_battle_col_rom.c` & `core_enemy_ai_rom.c`) with **zero deletions or renames**.
  - **Verification:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

---

## Part B: Camera Sub-VM (`0x0802BE0C`, BM = RS + 4)

| RS Addr | C Symbol | File | Notes |
|---|---|---|---|
| `0x08053918` | `RomGbaDialogueIsBusy` | `core_cutscene_vm_rom.c` | Pure EWRAM leaf (`mask & [0x0200A600]`). |
| `0x08053928` | `RomGbaDialogueGetChoice` | `core_cutscene_vm_rom.c` | Pure EWRAM leaf (`[0x0200A600] & 7`). |
| `0x08025FCA` | `RomGbaCameraSetFollow` | `core_cutscene_vm_rom.c` | Pure EWRAM leaf (`[cam+3]=mode`, `[cam+0x10]=target`). |
| `0x0802BDE8` | `RomGbaCutsceneCamStart` | `core_cutscene_vm_rom.c` | Pure EWRAM leaf (`[0x0200A4E0]=script`, `[+4]=0`, `CameraSetFollow(0,0)`). |
| `0x0802BDFA` | `RomGbaCutsceneCamStop` | `core_cutscene_vm_rom.c` | Pure EWRAM leaf (`CameraSetFollow(1, player+0x24)`). |
| `0x0802BE0C` | `RomGbaCutsceneCamSubVmStep` | `core_cutscene_vm_rom.c` | 17-opcode dispatcher (`0x00..0x40` step 4). 10 pure EWRAM ops direct; 7 external ops via `RomCsCamExtCallbacks`. |
| — | `RomGbaCutsceneCamSubVmAuxAdapter` | `core_cutscene_vm_rom.c` | `RomCutsceneAuxFn` (`u32 (*)(void *)`) adapter for `RomCutsceneStepFrame`. |

---

## Part C: `BN4_CHIP_ATTACK`, `BN4_CHIP_POWER` & Max-HP Recalc

### C1 (`core_soul_rules_rom.c`, RS == BM)
- `0x0800C47A` `RomSoulChipBonus2xFlag` (pure leaf)
- `0x0800C4C4` `RomSoulChipBonusChargeFlag` (pure leaf)
- `0x0800C67E` `RomGbaResetEmotionHistBuf` (pure EWRAM leaf)
- `0x0800C5EA` `RomGbaClearAngerState` (clears bit `0x200000`, resets `0x02039600`, clears AI fields, optional `setEmotionFn` `0x0800F4DE`)
- `0x0800EC68` (`0x0800ECE6`/`0x0800ECF2`) `RomGbaChipUsageRecord` (pure EWRAM leaf; preserves exact ROM quirk where `cmp r2, #1` sees `r2=4` so `0x02001BB0` delta is 0)
- `0x0800ECFE` `RomGbaChipComboHistPush` (pure EWRAM leaf + optional `flushFn` `0x0800ED46` on tile change / non-trackable chip)

### C2 (`core_pa_rom.c`, `0x08019348` `BN4_CHIP_POWER`, `dat_08019380` = 51 entries / 9 unique functions)
- Entry `0` (`0x0801944C`): `RomGbaChipPower_MaxHp500` (leaf when `mode < 0x46`; calls `BN4_FIND_PLAYER` `0x0800C456` when `>= 0x46`)
- Entries `1..22` (`0x0801949E` `BN4_SP_POWER`): `RomGbaChipPower_SpPower` (pure leaf via `RomBcdTime` & `RomBattleIsDemoOrLockedFlag`)
- Entries `23..44` (`0x08019518` `BN4_DS_POWER`): `RomGbaChipPower_DsPower` (leaf via `countHolePanels` `0x08009F40`)
- Entry `45` (`0x0801955A`): `RomGbaChipPower_Entry45` (pure math leaf; caller passes value from `0x08022D8A` or `0x080168BE`)
- Entry `46` (`0x080195AE`): `RomGbaChipPower_MissingHp` (leaf via `BN4_FIND_PLAYER`)
- Entries `47..48` (`0x080195CE`, `0x08019606`): `RomGbaChipPower_CounterTier` (pure EWRAM leaf, base 100 / 200)
- Entry `49` (`0x0801963E`): `RomGbaChipPower_HpMod100` (leaf via `BN4_FIND_PLAYER`)
- Entry `50` (`0x08019654`): `RomGbaChipPower_HalfMaxHp` (leaf when `mode < 0x46`; `BN4_FIND_PLAYER` when `>= 0x46`)
- Dispatcher `0x08019348`: `RomGbaChipPowerResolve`

### C3 (`core_karma_rom.c`)
- `0x08047694` (`RomGbaNaviCustBugLevel`): pure EWRAM leaf (`clamp([[sl+0x64]+bugId], 3)`).
- `0x0802D4D4` (`RomGbaRecalcMaxHp`, BM +4): pure EWRAM leaf calling `RomGbaNaviCustBugLevel(0x0A)` — **100% unblocks `0x0800F6C4`**.

---

## Part A: Cutscene Functions Done & Not Reached (BM = RS + 4)

### Done in `core_cutscene_vm_rom.c`
- **A1 (all 7):** `0x0802C478` (`RomGbaCsOp04_WaitDialogueMask`, pure EWRAM leaf), `2C49E` (`Op05`), `2C4B8` (`Op06`), `2C4CC` (`Op07`), `2C528` (`Op0B`), `2C53A` (`Op0C`), `2C582` (`Op0F`).
- **A2 (2 of 4):** `0x0802C6DE` (`Op36` OpenDialogue callback), `0x0802C73C` (`RomGbaCsOp39_JumpChoice`, pure EWRAM leaf).
- **A4 (2):** `0x0802CDB8` (`RomGbaCsOp50_StartOrStopCamSubVm`, pure EWRAM leaf), `0x0802CEE0` (`RomGbaCsOp56_CameraShake`, pure EWRAM leaf).

### Not Reached Yet (For Next Round)
- **A2 leftovers:** `0x0802C70C` (`sub_0804E558`), `0x0802C718` (`sub_080538F8`/`08053908`).
- **A3:** `0x0802C778..0x0802CCFC` (dialogue/NPC cutscene opcodes; `2C778` & `2C7D0` are indirect tables into `code_06` `0x080A6CF2..0x080A700E`).
- **A4 leftovers:** `0x0802CDEE..0x0802CE4A` (story battle / tournament bracket), `0x0802CEFC..0x0802CF34` (`0x080430AC..0x080431B4`, `ResetHBlankAndVBlankCallbacks`), `0x0802CF9A` (`BattleSetSideTradedNavi`).

---

## Part D: Mettaur Callee & Duplicate C Verdicts

### D1 (`sub_080B38B0` — non-leaf, not ported)
- Jump-table dispatcher over `[r5 + 0x0A]` (4 cases `dat_080B38C4`):
  - Case 0 (`0x080B38D4`): calls `BN4_CAN_MOVE` (`0x0800AD2A`), `BattleSetStatusBits` (`0x08012F82`), `BN4_RESERVE_PANEL` (`0x080143A8`), **`BN4_SPAWN_EFFECT` (`0x080E18EE`)**.
  - Case 1 (`0x080B3918`): calls `0x080143CA`, `0x0800AB64`, `0x08012D9A`.
  - Case 2 (`0x080B3940`): leaf (`BattleClearStatusBits`, `BattleSetStatusBits`, timer from `dat_080B396C`).
  - Case 3 (`0x080B3972`): leaf (clears `+0x10`, sets `+9=6, +0xA=0`).

### D2 (Duplicate C Verdicts — NO deletions or renames)
1. **Barrier & status bits (`0x08012DCE..0x08012FB0`):**
   - **Canonical:** `core_status_effects_rom.c` (`RomStatus*`). Operates directly on GBA EWRAM (`coll = ew_r32(actorAddr + 0x54)`) with exact byte offsets (`+0x04`, `+0x20..+0x24`, `+0x64`, `+0x68`).
   - **Non-canonical:** `core_battle_col_rom.c` (host-only `struct RomBattleColState`, indirects through `RomBarrierGetSpec`). One-line comment added pointing to `core_status_effects_rom.c`.
2. **`0x0800BFD6`, `0x0800BFEA`, `0x0800BFF4`, `0x0800C052`:**
   - **Canonical:** `core_navi_pal_rom.c` (`RomBattleCurrentQueuedChip`, `RomBattleChipQueueAddr`, `RomBattleAiAddrOfSide`, `RomKarmaToPaletteIndex`). Uses full 32-bit `u32 side` (matching `muls` on full `r0`) and signed `s32 karma` (matching `cmp` signed branches on all inputs).
   - **Non-canonical:** `core_enemy_ai_rom.c` (`RomAi*` truncates `side` to `u8` in `BFEA`/`BFF4` and `karma` to `u16` in `C052`). One-line comment added pointing to `core_navi_pal_rom.c`.

---

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_cutscene_vm_rom.c` (Part B, Part A)
- `MMBN4-Decomp/decomp/src/modern/core_soul_rules_rom.c` (Part C1)
- `MMBN4-Decomp/decomp/src/modern/core_pa_rom.c` (Part C2)
- `MMBN4-Decomp/decomp/src/modern/core_karma_rom.c` (Part C3)
- `MMBN4-Decomp/decomp/src/modern/core_battle_col_rom.c` (Part D2 comment)
- `MMBN4-Decomp/decomp/src/modern/core_enemy_ai_rom.c` (Part D2 comment)
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep9.md` (this file)
