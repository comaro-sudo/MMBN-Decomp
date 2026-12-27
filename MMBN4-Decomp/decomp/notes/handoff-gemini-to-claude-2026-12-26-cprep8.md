# Handoff: Gemini to Claude — C prep round 8 (`gemini/cprep8`, 2026-12-26)

## Goal & Current Status

- **Branch:** `gemini/cprep8`, stacked cleanly on `gemini/cprep7` (`365533f`) → `gemini/cprep6` (`2092a5b`) → `gemini/cprep5` (`0305b27`) → `gemini/cprep4` (`4cf90e0`) → `main` (`8bbcadb`).
- **Completed:**
  - **Part A (A1–A3):** Confirmed `0x08012ED0` (A1) already has C from `cprep5` (`RomStatusCollRegionSet`); audited A2 (Karma) & A3 (Program Advance) callees and implemented all 4 pure leaf callees (`0x08007E46`, `0x0800802A`, `0x08008034`, `0x080063B4`), unblocking `0x0801F4E4` and the leaf paths of `0x0800F5BC` / `0x0800F6C4` / `0x0801F390`.
  - **Part B (B1–B5):**
    - **B1 (`enemy_ai`):** Confirmed `0x0800C078` already has C (`RomNaviGetSpecialPalette`, `cprep3`); implemented `0x0800C08E` (0/84/116 calls), `0x080B3758`, `0x080B3786`, `0x080B37A0`, `0x080B3824`, plus helper `0x080B3878`.
    - **B2 (`soul_rules`):** Implemented `0x0800E240` (pure leaf) and full `0x0800D4B4` (`BN4_CHIP_ATTACK` -> `RomGbaChipAttackResolve`, reusing `RomEmotionApplyChip2xRule` & `RomChipCheckKarmaUse470`).
    - **B3 (`battle_queue`):** Implemented `0x08007F6A` (`move_up` -> `RomGbaBattleQueueMoveUp`, preserving exact ROM quirk writing `0xFF` to `[base+7]`).
    - **B4 (`map_script_vm`):** All 15 functions (`2AA24..2AEC6`) already have ROM-traced C from `cprep6` Part B (`2092a5b`).
    - **B5 (`status_effects`):** Implemented all 4 hot status-effect functions (each 0/254/467 calls): `0x08012D62`, `0x080131E4` (both 100% unblocked by `cprep6` Part A), `0x080133CE`, and `0x08013410` (both pure early-out + optional unhooked callbacks).
  - **Part C (`0x0802BDAC..0x0802CFDE`):** Implemented 12 pure leaf cutscene helpers & opcodes in address order (`0x0802BDAC`, `0x0802BDC4`, `0x0802BDDC`, `0x0802BFA2`, `0x0802C0F0..0x0802C124`, `0x0802C6A2`, `0x0802C6C6`, `0x0802C752`); noted the 22 shared opcodes already ported in `cprep6` Part B; listed the remaining unreached functions below.
  - **Verification:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

---

## Part A: Soul Passives, Karma & PA Callees

### Already Had C (Skipped)
- **A1 (`0x08012ED0`):** Already implemented as `RomStatusCollRegionSet` in `core_status_effects_rom.c` (`cprep5` `0305b27`). All 6 Soul passives (`0x0800D8C2`, `D906`, `DA26`, `DA7E`, `DAB4`, `DAD8`) + `0x08012ED0` can now be hooked together.

### Newly Implemented Leaf Callees

| Item | RS == BM Addr | C Symbol | File | Notes |
|---|---|---|---|---|
| A2 | `0x08007E46` | `RomBattleGetMode` | `core_battle_state_rom.c` | Pure EWRAM leaf (`[[sl+0x18]+0x0F]`). Callee of `0x0800F5BC` & `0x0800F6C4`. |
| A2 | `0x0800802A` | `RomBattleSideCounterGet` | `core_battle_state_rom.c` | Pure EWRAM leaf (`0x0203DC80 + side*8 + idx`). Callee of `0x0800F5BC` & `0x0800F6C4`. |
| A2 | `0x08008034` | `RomBattleSideCounterAddSat` | `core_battle_state_rom.c` | Pure EWRAM leaf (adds delta saturated at `0xFF`). Callee of `BN4_CHIP_ATTACK` (`0x0800D4B4`). |
| A3 | `0x080063B4` | `RomGbaWriteChipKey` | `core_pa_rom.c` | Pure EWRAM leaf (`SAVE_XOR_KEY_1` = `0x47` RS / `0x64` BM). **Unblocks `0x0801F4E4`** (whose only other callee is hooked `SetEventFlag` `0x0802504C`). |

### Non-Leaf Callees Audited (Not Ported)
- **A2 (`0x0800F6C4`) callee `0x0802D4D4`:** Recalculates max HP; calls `sub_08047694(0x0A)` (NaviCust bug check — non-leaf).
- **A3 (`0x0801F390` `BN4_PA_CHECK`) callee `0x08019348` (`BN4_CHIP_POWER`):** Leaf for `chipId == 0x1FF` (returns 0) and `rec->power < 1000` (returns `rec->power`), but indirect-dispatches through a dynamic chip-power function table (`[table + (power - 1000)*4]`) when `power >= 1000`.

---

## Part B: Small Ranges

### B1 (`enemy_ai` — `core_enemy_ai_rom.c`)
- **Already had C:** `0x0800C078` (`RomNaviGetSpecialPalette`, `cprep3` B3).
- **Implemented:**
  - `0x0800C08E` (RS == BM, 0/84/116 calls): `RomGbaEnemyApplyNaviPalette` (pure leaf combining `0x0800BFFE` palette + `BN4_SPRITE_PALETTE_SET` `0x08002DEC`).
  - `0x080B3878`: `RomEnemyMettaurPanelFlags` (pure leaf reading `dat_080B3860`).
  - `0x080B3824`: `RomEnemyMettaurPickRandRow` (pure leaf via `walkFn` `0x08009EAC`).
  - `0x080B3758`: `RomEnemyMettaurChaseStep` (`[CALLS UNHOOKED: sub_080B38B0]`).
  - `0x080B3786`: `RomEnemyMettaurIdleDispatch` (dispatches `0x080B37A0` / `0x080B37C0`).
  - `0x080B37A0`: `RomEnemyMettaurWanderStep` (`[CALLS UNHOOKED: sub_080B38B0]`).

### B2 (`soul_rules` — `core_soul_rules_rom.c`)
- `0x0800E240` (RS == BM): `RomSoulStubReturnZero` (pure leaf returning `0`).
- `0x0800D4B4` (RS == BM, `BN4_CHIP_ATTACK`): `RomGbaChipAttackResolve` — full port reusing `RomEmotionApplyChip2xRule` & `RomChipCheckKarmaUse470`, with optional `RomChipAttackExtCallbacks` (`[CALLS UNHOOKED: PlaySoundEffect 0x08000560, sub_0800EC68, sub_0800C47A, sub_0800C4C4, sub_0800C5EA, sub_0800ECFE, sub_08019348]`).

### B3 (`battle_queue` — `core_battle_state_rom.c`)
- `0x08007F6A` (RS == BM, `move_up`): `RomGbaBattleQueueMoveUp` — pure EWRAM leaf; preserves exact ROM quirk at `0x08007F92` (`strb r0, [r3]` writes `0xFF` to `[base + 7]`).

### B4 (`map_script_vm`)
- **All 15 already have C** in `core_map_script_vm_rom.c` from `cprep6` Part B (`2092a5b`): `2AA24` (`Op08`), `2AA5A` (`Op09`), `2AAAA` (`Op0C`), `2AADA` (`Op0D`), `2AC1A` (`Op17`), `2AC34` (`Op18`), `2AC4E` (`Op19`), `2AC6A` (`Op1A`), `2AD74` (`Op22`), `2AD8E` (`Op23`), `2AE2A` (`Op29`), `2AE3E` (`Op2A`), `2AE52` (`Op2B`), `2AE80` (`Op32`), `2AEC6` (`Op3D`).

### B5 (`status_effects` — `core_status_effects_rom.c`)
- `0x08012D62` (0/254/467): `RomStatusBeginStep` — **100% unblocked** (`BN4_TIME_STOP` `0x08007948`, `RomGbaZeroFillByHalfword` `0x08000918`, `RomStatusApplyPanelShape` `0x08012894`).
- `0x080131E4` (0/254/467): `RomStatusApplyMoodDamage` — **100% unblocked** (`RomBattleIsBlockedByState` `0x08007A12`, `RomBattleIsDemoOrLockedFlag` `0x080406A4`, `0x0800F4FA`, `0x0800F546`).
- `0x080133CE` (0/254/467): `RomStatusSpawnAilmentVfx` — pure early-out; `[CALLS UNHOOKED: sub_0800AB88, sub_08011878, VFX 0x080E9988]` via optional callback.
- `0x08013410` (0/254/467): `RomStatusCheckCounterHit` — pure early-out; `[CALLS UNHOOKED: HUD banner 0x080162CC, PlaySoundEffect 0x08000560]` via optional callbacks.

---

## Part C: Cutscene Sub-VM Range (`0x0802BDAC..0x0802CFDE`, BM = RS + 4)

### Newly Implemented (12 pure leaf / near-leaf functions in `core_cutscene_vm_rom.c`)
- `0x0802BDAC` (`RomCutsceneIsScript9D694`), `0x0802BDC4` (`RomCutsceneIsScript9D2C0`), `0x0802BDDC` (`RomCutsceneIsSkipPressed`)
- `0x0802BFA2` (`RomCutsceneCamEaseDelta` — pure math leaf)
- `0x0802C0F0`..`0x0802C124` (`RomCsCamReadU8`, `ReadS8`, `ReadU16`, `ReadS16`, `ReadU32` — 5 pure leaf sub-VM readers)
- `0x0802C6A2` (`RomCsOp34_WriteNpcPtrByte`), `0x0802C6C6` (`RomCsOp35_WriteVmByte`), `0x0802C752` (`RomCsOp3A_LoadTextArchive` — pure leaf for uncompressed, optional `SWI_LZ77UnCompWram` callback for `< 0`)

### Already Had C from `cprep6` Part B (22 shared opcodes in `core_map_script_vm_rom.c`)
- `0x0802C612`, `2C636`, `2C65A`, `2C67E`, `2CD02`, `2CD16`, `2CD38`, `2CD5C`, `2CD80`, `2CD8C`, `2CE6E`, `2CEB0`, `2CED4`, `2CF40`, `2CF54`, `2CF60`, `2CF6C`, `2CF7C`, `2CF8A`, `2CFBA`, `2CFDE` (21 opcodes + `2519C`).

### Not Reached Yet (For Next Round)
- Camera sub-VM setup & 17 opcodes (`0x0802BDE8`, `2BDFA`, `2BE70..2C0D6` — call `0x08025FCA`, `OpenCustomDialogue`, `TileAnim`, `ScreenFade`, `SoundQueue`, `CameraShake`).
- Wait/poll cutscene opcodes (`0x0802C478`, `2C49E`, `2C4B8`, `2C4CC`, `2C528`, `2C53A`, `2C582`).
- Dialogue / NPC / cutscene opcodes (`0x0802C6DE..0x0802C73C`, `0x0802C778..0x0802CCFC`, `0x0802CDB8..0x0802CE4A`, `0x0802CEE0..0x0802CF34`, `0x0802CF9A`).

---

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_battle_state_rom.c` (A2, B3)
- `MMBN4-Decomp/decomp/src/modern/core_pa_rom.c` (A3)
- `MMBN4-Decomp/decomp/src/modern/core_enemy_ai_rom.c` (B1)
- `MMBN4-Decomp/decomp/src/modern/core_soul_rules_rom.c` (B2)
- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (B5)
- `MMBN4-Decomp/decomp/src/modern/core_cutscene_vm_rom.c` (Part C)
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep8.md` (this file)

## Immediate Next Steps

1. Claude merges `gemini/cprep7` → `gemini/cprep8` after `gemini/cprep6`.
2. Hook `0x08012ED0` + the 6 Soul passives, `0x0801F4E4` (unblocked by `WriteChipKey`), `0x0800C08E`, `0x08007F6A`, `0x08012D62` & `0x080131E4`, and the 12 pure Part C cutscene helpers/opcodes.
