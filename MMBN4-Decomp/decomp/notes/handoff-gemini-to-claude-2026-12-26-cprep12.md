# Handoff: Gemini to Claude, C prep round 12 (2026-12-26)

## Goal & Current Status

Completed **Parts A, B, C (C1–C5), and D (D1–D3)** of `handoff-claude-to-gemini-2026-12-26-cprep12.md` on branch **`gemini/cprep12`** (branched from `gemini/cprep11` @ `d79775a`).

- **Cutscene VM coverage:** **96 of 96 (100%)** survey cutscene functions now have ROM-traced C!
- **No existing function signatures were changed** (all new bus/u32/full variants added alongside existing functions).
- **No duplicate C files/functions were deleted** (`core_battle_col_rom.c` and `RomAi*` in `core_enemy_ai_rom.c` remain untouched).
- **Verified checks:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs` (`bn4_rs.gba: OK`), `make -B compare VERSION=bm` (`bn4_bm.gba: OK`).

---

## Part A: Batch N7 Fixes (Sprite Loaders & DMA Push List)

| # | RS/BM Addr | New / Updated C Function | File | Fix |
|---|---|---|---|---|
| A1/A2 | `0x08002A4A` | `RomGbaSpriteCacheLoadListEx` | `core_sprite_loader_rom.c` | Full GBA bus callbacks (`RomGbaBusRead8Fn`/`32Fn`) + ARM7TDMI rotated `ldr` on unaligned addresses |
| A1/A2 | `0x08002AEC` | `RomGbaSpriteCachePreloadEx` | `core_sprite_loader_rom.c` | Full GBA bus callbacks + rotated `ldr` + `RomEnemySpriteKeyExFn` (`u32 enemyId`) |
| A1/A2 | `0x08002BA6` | `RomGbaSpriteCacheLoadEnemyTempEx` | `core_sprite_loader_rom.c` | Full 32-bit `r0` `u32 enemyId` + `RomGbaBusRead32Fn` + rotated `ldr` |
| A3 | `0x080008C4`/`DC`/`F4` | `RomDmaQueuePushList` + `RomDmaQueuePushListEx` | `core_queues_rom.c` | No longer stops when `q->count >= 96`; keeps calling `RomDmaQueuePush` until `list->src == NULL`. `*Ex` also outputs `outTotalVisited` and `outLastR3` (`0x0200B134` when full, `kDmaQueueModeControl[mode]` when pushed). |

---

## Part B: `code_06` Table Entries, Last 9 Cutscene Opcodes & `0x080430AC` — **96 of 96 (100%)**

All in `core_cutscene_vm_rom.c` (BM = RS + 4 for cutscene, +0xC for `code_06`):
- **B1 (`dat_0802C794` 15 entries & `dat_0802C800` 4 entries + `A6CDA`/`A6CE6`):**
  - Ported all 19 entries (`RomGbaCsNpcFlag1174Set`/`Clear`, `EnterCutsceneMode`, `ExitCutsceneMode`, `EnableMoveSteps`, `DisableMoveSteps`, `RomGbaCsPlayerSetFieldU8`, `RomGbaCsPlayerGetFacing`, `RomGbaCsPlayerSpriteAction` covering all 6 `SpriteObj_*` actions).
  - Added `RomGbaCsOp3B_NpcActionTable15Full` (`0x0802C778`) and `RomGbaCsOp3C_NpcParamTable4Full` (`0x0802C7D0`), which run directly over all 19 entries with `overrideDispatchFn == NULL` (keeping `overrideDispatchFn` as an optional override).
- **B2 (all 9 remaining cutscene movement/dispatch opcodes + their `code_06` leaves):**
  - Leaves: `A6D7C` (`RomGbaCsNpcSetFacingFlag`), `A6DD0` (`SetTargetPos`), `A6DB4` (`SetPlayerAndTargetPos`), `A6E0A` (`AddTargetPos`), `A6DE8` (`AddPlayerAndTargetPos`), `A6E28`, `A6EDC`, `A6EE6`/`A6EEC`/`A6F00`, `A6F18`/`A6F1A`, `A6FF4`.
  - Opcodes: `0x0802C810` (`RomGbaCsOp3D_MoveOrSetPos`), `0x0802C8A0` (`Op3E_MoveAlongFacing`), `0x0802C920` (`Op3F_SetMoveStepsSpeed`), `0x0802C940` (`Op40_SetMoveStepsPtr`), `0x0802C954` (`Op41_PlayerScaleAffine`), `0x0802C9DC` (`Op42_PlayerFlashTimer`), `0x0802CA08` (`Op_SetPlayerFacing`), `0x0802CA3C` (`Op_CopyNpcPosToPlayer`), `0x0802CA74` (`Op_ObjKind5Dispatch`, dispatching to the 5 already-ported `2CAA8..2CBEC` functions).
- **B3 (`0x080430AC` + `0x0802CEFC`):**
  - Ported `0x080430AC` (`RomGbaLoadPresetFolder`, with its 3 tiny helpers `43128`, `43154`, `43170` inlined cleanly — pure EWRAM + ROM `BN4_PRESET_FOLDERS`).
  - Added `RomGbaCsOp57_LoadPresetFolder` (`0x0802CEFC`) calling `RomGbaLoadPresetFolder` directly (no callback).

---

## Part C: Custom Screen Functions (C1–C5)

All in `core_custom_screen_rom.c`:
- **C1 (`0x0801EA1E`):** `RomCustomApplyNaviCustomBuffs` — calls `RomBattleChipQueueAddr`, `RomStatusApplyAilmentCode`, `RomCustomClampNaviStatOverride`, `RomGbaNaviStatSetU8` directly (zero callbacks!).
- **C2 (all 5 deferred leaf candidates + 2 tiny helpers):**
  - `0x0801F242` `RomCustomMergeSinglePlusChip` (pure EWRAM leaf)
  - `0x0801F226` `RomCustomMergeAllPlusChips` (pure EWRAM leaf)
  - `0x0801F29A` `RomCustomSoulElementBonus` (pure EWRAM leaf)
  - `0x0801F674` `RomCustomUploadHandSlotIconsDma` (uses existing C + `dmaPushFn`)
  - `0x0801F1FE` `RomCustomMarkDarkChipBit` & `0x0801F210` `RomCustomConsumeRegFlagToSlot` (pure leaves)
  - `0x0801F034` `RomCustomCommitPickedChips` (uses existing C + `chipPowerFn` / `paCheckFn`)
- **C3 (IWRAM glyph renderer audit + `1FC40` & `1FC00`):**
  - **Audit of `0x0805397C` → IWRAM `0x0300677D` (Thumb, ROM `0x0821367C`):** **ZERO VRAM writes!** It writes 4bpp 64B tiles from ROM font (`r6`) + color table `{0x00000000, 0x44444444, 0x88888888, 0xCCCCCCCC}` (`0x0300676C` / ROM `0x0821366C`) into the EWRAM buffer (`r2`), updates text scratch `[sl+0x38]`, and ends with one `DmaQueue_PushMode2(dstStart, vramDst, bytes)` (`0x0800087D`).
  - Ported as `RomGbaIwramHudRenderText` (supports `0x00..0xE3`, `0xE4 <ext>`, `0xE5` end+pad, `0xE8` newline+pad; returns `-1` for rare dialogue-only control codes `>= 0xE6` other than `0xE8`).
  - Ported `0x0801FC40` (`RomCustomDrawChipPreviewDma`) and `0x0801FC00` (`RomCustomDrawSelectedPreview`).
- **C4 (`1F73C` & `1F8D6`):**
  - **Already had C (skipped):** `0x0801FAF8` (`RomCustomUpdateHandTilePalettes`), `0x0801FA68` (label inside `0x0801F9E0` `RomCustomRecomputeSelectable`).
  - Ported `0x0801F73C` (`RomCustomPickCurrentChip`) and `0x0801F8D6` (`RomCustomUnpickLastChip`), calling existing C directly (incl. RS `0x5B` vs BM `0x16` tutorial chip ID).
- **C5 (`0x08020350`, ~3,600 calls/battle):**
  - Ported `0x080205B8` (`RomCustomOpenSubmenuState`) and `0x08020350` (`RomCustomHandleInput`) with `0x080205C6` (L-button flee) inlined cleanly and callbacks only for `PlaySoundEffect` (`0x08000560`), `OpenCustomDialogue` (`0x0804E3B4`), `addShuffleFn` (`0x0802019E`), and preview/recompute/DMA helpers.

---

## Part D: Battle HUD Setup Audit & Answers to D2 / D3

- **D1 (`0x0801E96C` & 6 battle HUD callees):**
  - **Ported pure leaves:** `0x0801599C` (`RomBattleHudSetFlags`: `[0x020363F0+0x48] |= mask`) and `0x080159A6` (`RomBattleHudClearFlags`: `[0x020363F0+0x48] &= ~mask`).
  - **Blocked / non-leaf dispatchers:** `0x08015B9E` and `0x08015E78` are 24-entry HUD widget bitmask dispatchers (`dat_08015BC4`, `dat_08015E9C`), which block `0x08015B24`, `0x08015B54`, `0x080166F0`, `0x0801E1B4`, and `0x0801E96C` (`1E96C` also calls link-battle sync `0x080088EA`/`8A0C`/`8A00`/`8916`/`B9C0`).
- **D2 (`0x0801E89C` `RomCustomWaitFadeStep`):**
  - Confirmed in `code_01.s:20217`: it calls **`sub_08005B7C` (`ScreenFadeIsBusy`)**, NOT `0x08000560` (`PlaySoundEffect`). The `0x08000560` address was a typo in my `cprep11` handoff table only — `RomCustomWaitFadeStep` in `core_custom_screen_rom.c` already takes `u32 fadeBusy` and has the correct comment and behavior.
- **D3 (`RomGbaNpcOp2F_SetAffine` & `Op30_FreeAffine`):**
  - Verified in `code_00.s:5903` and `code_00.s:6109`: `SpriteObj_SetAffineParams` (`0x08002C90`) calls **`sub_08025CD6`** and `SpriteObj_FreeAffine` (`0x08002DBE`) calls **`sub_08025CC6`** (the OAM affine matrix pool allocator/freer, which has no C yet). Keeping the callbacks in `RomGbaNpcOp2F_SetAffine` and `RomGbaNpcOp30_FreeAffine` is correct.

---

## Modified & Relevant Files (Committed on `gemini/cprep12`)

- `MMBN4-Decomp/decomp/src/modern/core_sprite_loader_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_queues_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_cutscene_vm_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_custom_screen_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep12.md`
