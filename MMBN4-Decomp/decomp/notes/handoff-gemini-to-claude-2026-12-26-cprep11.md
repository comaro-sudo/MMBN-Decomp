# Handoff: Gemini to Claude, C prep round 11 (2026-12-26)

## Goal & Current Status

Completed **Parts A, B (B1 + B2–B6 audit), C (C1, C2, C3), and D (D1, D3, D4 + `code_06` audit)** of `handoff-claude-to-gemini-2026-12-26-cprep11.md` on branch **`gemini/cprep11`** (branched from `gemini/cprep10` @ `8d40f1a`).

- **No existing function signatures were changed.**
- **No duplicate C files/functions were deleted** (`core_battle_col_rom.c` and `RomAi*` in `core_enemy_ai_rom.c` remain untouched).
- **Verified checks:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs` (`bn4_rs.gba: OK`), `make -B compare VERSION=bm` (`bn4_bm.gba: OK`).

---

## Part A: IWRAM Trampolines (`0x08001DFC`, `0x08001E18`) & Unblocked Custom Screen Functions

### Major Discovery — ZERO VRAM Writes!
`crt0.s:101-103` copies **`0x17D0`** bytes from ROM **`dat_08212700`** (`0x08212700`, identical in RS & BM) to IWRAM **`0x03005800`** (`0x03005800..0x03006FCF`).

- **`0x08001DFC`** (`IwramBgCopyTilemap1`) jumps to IWRAM **`0x030059E9`** (**Thumb**, ROM `0x082128E8`, 29 insns).
- **`0x08001E18`** (`BgFillRect`) jumps to IWRAM **`0x03005A5D`** (**Thumb**, ROM `0x0821295C`, 27 insns).

**Neither routine writes to VRAM.** Both write 16-bit tile entries into the **EWRAM BG shadow tilemap buffer** at `[sl + 0x28] + (layer << 11)` (2,048 bytes per 32×32 layer), clipping each `(x, y)` with `((x | y) & ~31) != 0` and running nested `do-while` loops over `height` and `width`.

This completely unblocks:
- `0x08001DFC` and `0x08001E18` themselves as **pure EWRAM/ROM leaves**;
- `0x0801EE6C` (**3,674 calls/battle**!), `0x0801EEB8`, `0x0801FAE0`, `0x0801FB6E`, `0x0801F898`;
- The `r1 == 0` drawing path of `0x08020028`.

### Ported Functions (Part A)

| RS Addr | BM Addr | C Function | File | Leaf / Callees |
|---|---|---|---|---|
| `0x08001DFC` | `0x08001DFC` | `RomGbaIwramBgCopyTilemap1` | `core_tilemap_rom.c` | **Pure leaf** (EWRAM shadow tilemap + ROM/EWRAM src) |
| `0x08001E18` | `0x08001E18` | `RomGbaIwramBgFillRect` | `core_tilemap_rom.c` | **Pure leaf** (EWRAM shadow tilemap) |
| `0x0801EEB8` | `0x0801EEB8` | `RomCustomClearAddButtonTilemap` | `core_custom_screen_rom.c` | **Pure leaf** (calls `0x08001E18`) |
| `0x0801EE6C` | `0x0801EE6C` | `RomCustomUpdateAddButtonBlink` | `core_custom_screen_rom.c` | **Pure leaf** (calls `0x08001DFC` + `0x08001E18` + `TestEventFlag`) |
| `0x0801FAE0` | `0x0801FAE0` | `RomCustomRefreshHandTilemap` | `core_custom_screen_rom.c` | **Pure leaf** (calls `0x08001E18` + `0x0801FB6E`) |
| `0x0801FB6E` | `0x0801FB6E` | `RomCustomDrawPickedSlotFrame` | `core_custom_screen_rom.c` | **Pure leaf** (calls `0x08001E18`) |
| `0x0801F898` | `0x0801F898` | `RomCustomRefreshAllSelectionUi` | `core_custom_screen_rom.c` | Calls `0x0801FAE0` directly + 3 callbacks (`recomputeFn`, `uniteCheckFn`, `buttonStateFn`) |

---

## Part B: Custom Screen Functions (B1 Ported + B2–B6 Audit)

### Ported Functions (B1)

| RS Addr | BM Addr | C Function | File | Leaf / Callees |
|---|---|---|---|---|
| `0x0801E89C` | `0x0801E89C` | `RomCustomWaitFadeStep` | `core_custom_screen_rom.c` | **Pure leaf** (takes `fadeBusy` result of `0x08000560`) |
| `0x0801EA9A` | `0x0801EA9A` | `RomCustomClampNaviStatOverride` | `core_custom_screen_rom.c` | **Pure leaf** (reads `0x02036840` override table) |
| `0x0801EB06` | `0x0801EB06` | `RomCustomCountFolderChipClasses` | `core_custom_screen_rom.c` | **Pure leaf** (counts Std/Mega/Giga/Dark in folder) |
| `0x0801F548` | `0x0801F548` | `RomCustomCheckPaFromList` | `core_custom_screen_rom.c` | Copies 5-slot list into PA scratch + calls `paCheckFn` (`0x0801F474`, already has C) |

### Audit Notes (B2–B6)
- **B5 (`0x0805397C` HUD text renderer):** Trampoline to IWRAM **`0x0300677D`** (**Thumb**, ROM `0x0821367C`). This is the in-IWRAM glyph renderer (blocks `1FC40` and `1FC00` on their text-render paths).
- **`0x0801EA1E`:** Calls `0x0800BFEA` (unhooked), `0x080134C4` (hooked), `0x0801EA9A` (now ported in B1), and `0x0800D756` (hooked `RomGbaNaviStatSetU8`).
- **`0x0801E96C`:** Calls unhooked battle HUD setup routines (`0x0801E1B4`, `0x080166F0`, `0x080159A6`, `0x08015B9E`, `0x08015B24`, `0x08015B54`).
- **`0x0801F73C` / `0x0801F8D6` / `0x08020350`:** Pick UI (`1F73C`) and unpick UI (`1F8D6`) call `1F728`/`1FAF8`/`1F9E0`/`1FA68`/`1F898` plus sprite/OAM updaters; the input loop (`20350`, ~3,600 calls/battle) calls `1F73C`, `1F8D6`, `1FC00` (blocked on `0x0805397C`), `PlaySoundEffect`, and `OpenCustomDialogue` (its no-input and SELECT paths are pure leaves, as noted in `cprep6`).
- **`0x0801F226`, `0x0801F242`, `0x0801F29A`, `0x0801F674`, `0x0801F034`:** Larger leaf-candidates with 0 or low battle call counts; deferred for a future round if needed.

---

## Part C: NPC VM Wrappers (BM = RS + `0xC`)

### Ported Functions (C1, C2, C3)

| RS Addr | BM Addr | C Function | File | Notes |
|---|---|---|---|---|
| `0x08002E10` | `0x08002E10` | `RomGbaSpriteObjSetAnimIndexAlt` | `core_oam_rom.c` | **Pure leaf** (C3 callee) |
| `0x08043F4C` | `0x08043F4C` | `RomGbaTournamentGetRound` | `core_npc_vm_rom.c` | **Pure leaf** (C2 callee) |
| `0x080A8C80` | `0x080A8C8C` | Op `0x42` (wired in `RomGbaNpcStepOpcode`) | `core_npc_vm_rom.c` | Uses `RomGbaTournamentGetRound` |
| `0x080A8C9C` | `0x080A8CA8` | Op `0x43` (wired in `RomGbaNpcStepOpcode`) | `core_npc_vm_rom.c` | Uses `RomGbaTournamentGetRound` |
| `0x080A8A6E` | `0x080A8A7A` | `RomGbaNpcOp2B_SetFlashColor` | `core_npc_vm_rom.c` | **Pure leaf** (inline `SpriteObj` flash color) |
| `0x080A8A7E` | `0x080A8A8A` | `RomGbaNpcOp2D_SetMosaic` | `core_npc_vm_rom.c` | **Pure leaf** |
| `0x080A8AA2` | `0x080A8AAE` | `RomGbaNpcOp2F_SetAffine` | `core_npc_vm_rom.c` | Callback `setAffineFn` (`SpriteObj_SetAffine`) |
| `0x080A8ABA` | `0x080A8AC6` | `RomGbaNpcOp30_FreeAffine` | `core_npc_vm_rom.c` | Callback `freeAffineFn` (`SpriteObj_FreeAffine`) |
| `0x080A8AC4` | `0x080A8AD0` | `RomGbaNpcOp31_SetAlphaBlend` | `core_npc_vm_rom.c` | **Pure leaf** |
| `0x080A8CF0` | `0x080A8CFC` | `RomGbaNpcOp46_SetMode2Bits` | `core_npc_vm_rom.c` | **Pure leaf** |
| `0x080A8D1A` | `0x080A8D26` | `RomGbaNpcOp48_SetFlag3Bit5` | `core_npc_vm_rom.c` | **Pure leaf** |
| `0x080A8D24` | `0x080A8D30` | `RomGbaNpcOp49_ResumeAnim` | `core_npc_vm_rom.c` | **Pure leaf** |
| `0x080A8E1E` | `0x080A8E2A` | `RomGbaNpcRestoreAfterTalk` | `core_npc_vm_rom.c` | Calls `RomGbaSpriteObjSetAnimIndexAlt` + `spriteCall632CFn` (`IwramSpriteCall_632C_Obj`) |

Left alone per brief: `0x080A89AC`, `0x080A8D0A`, `0x080A89BC`.

---

## Part D: Cutscene VM (Last 20 Functions, BM = RS + 4)

### Ported Functions (D1, D3, D4) — `core_cutscene_vm_rom.c`

| RS Addr | BM Addr | C Function | Notes |
|---|---|---|---|
| `0x0802C778` | `0x0802C77C` | `RomCsOp3B_NpcActionTable15` | Dispatches 15-entry `dat_0802C794` via `dispatchFn(tableByteOff)` |
| `0x0802C7D0` | `0x0802C7D4` | `RomCsOp3C_NpcParamTable4` | Dispatches 4-entry `dat_0802C800` via `dispatchFn(tableByteOff, arg)` |
| `0x0802CAA8` | `0x0802CAAC` | `RomCsOp43_SpawnObjKind5` | Callback `spawnFn` |
| `0x0802CAF2` | `0x0802CAF6` | `RomCsOp44_SpawnObjKind5Rel` | Callback `spawnFn` |
| `0x0802CB56` | `0x0802CB5A` | `RomCsOp45_SpawnObjKind5AtSlot` | Callback `spawnFn` |
| `0x0802CBCA` | `0x0802CBCE` | `RomCsOp46_DeleteObjKind5` | Callback `delFn` |
| `0x0802CBEC` | `0x0802CBF0` | `RomCsOp47_DeleteObjKind5All` | Callback `delAllFn` |
| `0x0802CC14` | `0x0802CC18` | `RomCsOp49_SceneOrMapReload` | Callback `reloadFn` |
| `0x0802CC9C` | `0x0802CCA0` | `RomCsOp4A_Warp` | Callback `warpFn` |
| `0x0802CEFC` | `0x0802CF00` | `RomCsOp57_Call080430AC` | Callback `fn` (`0x080430AC`) |

### Audit of All 19 `code_06` Table Entries (`dat_0802C794` & `dat_0802C800`)
All 19 entries are 5–9 instructions:
- **11 pure leaves:** `0x080A6D3E`, `0x080A6D54`, `0x080A6E40`, `0x080A6E4C`, `0x080A6E58`, `0x080A6E64`, `0x080A6E7A`, `0x080A6F5A`, `0x080A6F6A` (in `dat_0802C794`), plus `0x080A6E70`, `0x080A6ED2` (in `dat_0802C800`).
- **6 thin wrappers over hooked `SpriteObj_*`:** `0x080A6E86`, `0x080A6E94`, `0x080A6EA2`, `0x080A700E` (in `dat_0802C794`), plus `0x080A6EB0`, `0x080A7000` (in `dat_0802C800`).
- **2 wrappers over `Set/ClearEventFlag` + `A6CE6`/`A6CDA`:** `0x080A6CF2`, `0x080A6D62` (in `dat_0802C794`).

### Updated Cutscene VM Coverage
- **86 of 96** survey cutscene functions now have C (up from 76/96 in `cprep10`).
- **10 remaining without C:** the 9 `code_06` NPC-cutscene movement/script opcodes (`0x0802C810`, `0x0802C8A0`, `0x0802C920`, `0x0802C940`, `0x0802C954`, `0x0802C9DC`, `0x0802CA08`, `0x0802CA3C`, `0x0802CA74`, which call `0x080A6D7C..0x080A6FF4`), plus `0x0802CEFC`'s callee `0x080430AC` (`0x0802CEFC` itself is ported via callback).

---

## Modified & Relevant Files (Committed on `gemini/cprep11`)

- `MMBN4-Decomp/decomp/src/modern/core_tilemap_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_custom_screen_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_oam_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_npc_vm_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_cutscene_vm_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep11.md`
