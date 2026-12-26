# Handoff: Gemini to Claude, C prep round 3 (2026-12-26)

## Goal & Current Status

Completed **all items (A1–A8 and B1–B4)** of `handoff-claude-to-gemini-2026-12-26-cprep3.md` on branch **`gemini/cprep3`** (branched cleanly from `350b886` per Key Decisions; does not touch `ports/`, `patch/`, `docs/`, or `plan/`):

- **A1–A4 (`0d1f5e9`):**
  - **A1** (`core_cutscene_vm_rom.c`): Added `u8 isBlueMoon` (0 = RS, 1 = BM) to `RomCutsceneStart`, `RomCutsceneEnd`, `RomCutsceneEndAndClearProgress`, `RomCsOp12_KillThread`, and `RomCutsceneStepFrame`. RS uses idle `0x0802C2DC` / init34 `0x0802BD44`; BM uses `0x0802C2E0` / `0x0802BD48` (+4). Added RS and BM unit tests in `test_modern.c`.
  - **A2** (`core_cutscene_vm_rom.c`): Factored all 12 inline opcode cases into standalone `RomCsOp*` functions (`RomCsOp00_End`, `RomCsOp01_EndClearProgress`, `RomCsOp08_WaitCamBusy13`, `RomCsOp09_WaitRegEq`, `RomCsOp0A_WaitThreadIdle`, `RomCsOp0D_WaitFlagSet`, `RomCsOp0E_WaitFlagClear`, `RomCsOp10_Yield`, `RomCsOp11_SpawnThread`, `RomCsOp12_KillThread`, `RomCsOp13_SetSkipTarget38`, `RomCsOp1B_JumpIfRegEq`), alongside the existing `RomCsOp02_WaitFramesU8` and `RomCsOp03_WaitFramesU16`. `RomCutsceneStepFrame` delegates to them.
  - **A3** (`core_cutscene_vm_rom.c`): Removed the `pc == 0 || pc == 1` skip in `RomCutsceneStepFrame`, incremented `vm->raw[0x12]` across all 4 threads (leaving `vm->raw[0x12] == 4` like asm `0x0802D01E`), and added an optional `RomCutsceneAuxFn auxFn, void *auxCtx` callback invoked when `[vm+0x3C] != 0` (`0x0802D03A` → `0x0802BE0C`).
  - **A4** (`core_status_effects_rom.c`): Updated `RomStatusApplyAilmentCode(u8 *ewram, u32 timerActorAddr, u32 ailmentActorAddr, u8 code)` (`0x080134C4`) to take two actors: timer written to `[timerActor+0x54]+off` (`r0`), ailment mask ORed into `[ailmentActor+0x54]+0x68` (`r5`).
- **A5–A8 & B1–B4 (committed next):**
  - **A5 (duplicate C audit):** `grep` found active callers in `decomp/tests/test_modern.c` for both `core_battle_col_rom.c` (`RomBattleBarrierSet`, `RomBattle*StatusBits*`) and `core_navi_pal_rom.c` (`RomBattleChipQueueAddr`, `RomKarmaToPaletteIndex`). Per A5 instructions, left both files in place; the hook batches use `core_status_effects_rom.c` and `core_enemy_ai_rom.c`.
  - **A6 (Mettaur `r6 == r5 + 0x80`):** Verified in `code_07.s`: `sub_080B36E8` (`0x080B36E8`) is only reached via `dat_080B36DC` inside `sub_080B36B4` (`code_07.s:7235-7236`: `movs r6, #0x80; adds r6, r6, r5`), and `sub_080B37C0` is only reached via `dat_080B3798` inside `sub_080B3786` ← `sub_080B36B4`. Documented in `core_enemy_ai_rom.c`.
  - **A7 (cprep2 handoff NG+ table):** Corrected all 15 Backup/Restore address pairs in `decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep2.md` to match `core_ngplus_rom.c`'s verified header (`0x08000EC0`/`0x08000F0C` .. `0x08001680`/`0x080016F0`).
  - **A8 (`core_oam_rom.c`, `RomSpriteObjSetFlip` `0x08002FAE`):** Confirmed in `code_00.s:6472-6480`: `attr1Hi` (`+0x13`) receives unmasked `flip << 4`, then `ands r2, #0x30` masks before ORing into `flags16` (`+0x16`). Fixed `RomSpriteObjSetFlip` to mask `(bits & 0x30u)` on `flags16` while keeping `attr1Hi` unmasked, with unit test.
  - **B1 (`0x0801FACC`, `core_custom_screen_rom.c`):** Added standalone leaf `RomCustomChipIsSoulKind(const struct RomChipRecord44 *rec)`.
  - **B2 (`0x0801FAB8`, `core_custom_screen_rom.c`):** Added `RomCustomReadHandOrSpecialChip` (if `slotOff < 0x20` returns `slotOff + 0x160`, else delegates to `RomCustomSlotReadChip`).
    - Skipped `0x08001DFC` (`IwramBgCopyTilemap1`): trampoline to IWRAM `0x030059E9` (not a ROM leaf).
    - Skipped `0x080085F4`: non-leaf chip-limit orchestrator calling `0x08007E46`, `0x08022DB0`, `0x080190D0`, `0x0800D772` (already modeled in `core_chip_limit_rom.c`).
  - **B3 (`0x0800C078` + `0x0800B990`, `core_enemy_ai_rom.c`):** Added pure leaves `RomNaviGetPaletteNumber(u8 naviId)` (`0x0800B990`, 15-byte `BN4_NAVI_PALETTE_NUMBERS` table) and `RomNaviGetSpecialPalette(u8 naviId)` (`0x0800C078`: returns 2 if `naviId == 0`, else `RomNaviGetPaletteNumber`).
  - **B4 (`0x0802BE0C`):** Non-leaf 17-entry cutscene sub-VM dispatcher (`dat_0802BE2C`) reading `[0x0200A4E0]`. Handled via optional `RomCutsceneAuxFn` callback in `RomCutsceneStepFrame` (A3); left unported as non-leaf.

## Modified & Relevant Files

- `decomp/src/modern/core_cutscene_vm_rom.c` (A1–A3)
- `decomp/src/modern/core_status_effects_rom.c` (A4)
- `decomp/src/modern/core_oam_rom.c` (A8)
- `decomp/src/modern/core_custom_screen_rom.c` (B1, B2 `0x0801FAB8`)
- `decomp/src/modern/core_enemy_ai_rom.c` (A6 comment, B3 `0x0800B990`/`0x0800C078`)
- `decomp/include/modern_api.h` (updated prototypes for A1–A4, B1–B3)
- `decomp/tests/test_modern.c` (unit tests for A1–A4, A8, B1–B3)
- `decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep2.md` (A7 NG+ table fix)

## Open Issues / Blockers

- None. All 4 checks (`make modern-check`, `make modern-test`, `make -B compare` RS & BM) pass on `gemini/cprep3`.

## Immediate Next Steps

1. Claude merges `gemini/cprep3` into `main` (clean merge on top of cprep2).
2. Unblocked batches N2, N3, N5, N10, N12 can proceed.
