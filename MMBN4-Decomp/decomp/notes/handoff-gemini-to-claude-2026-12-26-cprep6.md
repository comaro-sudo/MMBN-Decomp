# Handoff: Gemini to Claude — C prep round 6 (`gemini/cprep6`, 2026-12-26)

## Goal & Current Status

- **Branch:** `gemini/cprep6`, stacked on `gemini/cprep5` (`0305b27`), which is stacked on `gemini/cprep4` (`4cf90e0`) from `main` (`8bbcadb`).
- **Completed:**
  - **Part A (A1–A8):** ROM-traced C for the leaf/near-leaf callees that blocked `cprep5`'s skipped hot functions (`0x08000918`, `0x08012968`, `0x08012980`, `0x08012894`, `0x08007A12`, `0x080406A4`, `0x08007E4E`, `0x0801FDA4`, `0x0801FE44`, `0x0801FE78`), plus exact callee audits for non-leaf/IWRAM functions (`0x080162CC`, `0x0801EEB8`/`0x08001DFC`/`0x0801EE6C`, `0x0801F8D6`, `0x0801F73C`) and a full input-path audit of `0x08020350`.
  - **Part B (Map Script VM `dat_0802A7D0`):** Implemented all **36** remaining opcodes (`0x08..0x0D`, `0x10..0x11`, `0x17..0x1A`, `0x22..0x23`, `0x29..0x35`, `0x37..0x3F`) plus `0x0802519C` (`SetEventFlagLogged1200`) in `core_map_script_vm_rom.c`. All 64 opcodes (`0x00..0x3F`) are now ported.
  - **Verification:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

---

## Part A: Implemented Functions & Non-Leaf Audits

### Implemented Functions

| Item | RS Addr | BM Addr | C Symbol | File | Notes |
|---|---|---|---|---|---|
| A1 | `0x08000918` | `0x08000918` | `RomGbaZeroFillByHalfword` | `core_util_rom.c` | Pure EWRAM leaf (`ZeroFillByHalfword`); aligns `dst & ~1`, halfword count `len >> 1`. Unblocks `0x08012D62`, `0x08013568`, `0x08013588`. |
| A2 | `0x08012968` | `0x08012968` | `RomStatusPanelBitOr` | `core_status_effects_rom.c` | Pure EWRAM leaf; ORs `[coll + 0x78]` bit into `0x020360C0 + row*0x30 + col*6`. |
| A2 | `0x08012980` | `0x08012980` | `RomStatusPanelBitClear` | `core_status_effects_rom.c` | Pure EWRAM leaf; clears `[coll + 0x78]` bit from `0x020360C0 + row*0x30 + col*6`, returns 1 if bit was set else 0. |
| A2 | `0x08012894` | `0x08012894` | `RomStatusApplyPanelShape` | `core_status_effects_rom.c` | Panel-shape loop; takes `RomPanelCheckFn` (`0x08009EAC`) and `RomPanelMarkFn` (`0x08009ADC`) callbacks. Unblocks `0x08012D62`. |
| A3 | `0x08007A12` | `0x08007A12` | `RomBattleIsBlockedByState` | `core_battle_state_rom.c` | Pure EWRAM leaf; reads `[[sl + 0x18] + 0x12]` & `+0x13` (returns 1 if either is 0). Unblocks `0x080131E4`. |
| A3 | `0x080406A4` | `0x080406AC` | `RomBattleIsDemoOrLockedFlag` | `core_karma_rom.c` | Pure EWRAM leaf; tests event flag `0x1187` via `RomGbaEventFlagTest`. Unblocks `0x080131E4` & `0x08007E4E`. |
| A5 | `0x08007E4E` | `0x08007E4E` | `RomBattleCanShowAddButton` | `core_battle_state_rom.c` | Pure EWRAM leaf; checks `[st+0x0F] == 0x46`, `([st+0x08] & 0x10) == 0`, and `!flag(0x1187)`. Unblocks early-out path of `0x0801EE6C`. |
| A6 | `0x0801FDA4` | `0x0801FDA4` | `RomCustomGetCursorDescBank` | `core_custom_screen_rom.c` | Pure leaf; resolves cursor chip description bank (`0x0874CBE0` vs `0x0874F03C`) and `*outIndex`. |
| A7 | `0x0801FE44` | `0x0801FE44` | `RomCustomPushPreviewOkDma` | `core_custom_screen_rom.c` | Near-leaf via `RomDmaPushFn` (`0x08000A80`); pushes 4 VRAM/PAL DMA entries for OK preview. Unblocks `0x0801FC00`. |
| A7 | `0x0801FE78` | `0x0801FE78` | `RomCustomPushPreviewAddDma` | `core_custom_screen_rom.c` | Near-leaf via `RomDmaPushFn` (`0x08000A80`); pushes 5 VRAM/PAL DMA entries for ADD preview (including digit tile from `[custom+0x12]`). Unblocks `0x0801FC00`. |

### Skipped Non-Leaves & IWRAM Callers (Exact Callees)

- **A4 (`0x080162CC`, needed by `0x08013410`):** Non-leaf HUD counter-hit banner renderer.
  - Callees: `0x08015B9E` (HUD banner sprite/object setup) and `0x0805397C` (battle HUD/text helper).
- **A5 (`0x0801EEB8`, `0x08001DFC`, needed by `0x0801EE6C`):**
  - `0x0801EEB8` calls `BgFillRect` (`0x08001E18` -> IWRAM `0x03005A5D`).
  - `0x08001DFC` (`IwramBgCopyTilemap1`) jumps directly to IWRAM `0x030059E9`.
  - Both targets are runtime-copied IWRAM tilemap routines. `0x0801EE6C` can currently be hooked on its `RomBattleCanShowAddButton == 0` early-out path; full hooking requires harness wrappers for the two IWRAM tilemap routines.
- **A6 (`0x0801F8D6`, chip unpick) & A8 (`0x0801F73C`, chip pick):** Both are non-leaf Custom Screen UI orchestrators:
  - `0x0801F73C` calls `0x0801F728`, `0x0801FAF8`, `0x0801F9E0`, `0x0801FA68`, and sprite/OAM update helpers.
  - `0x0801F8D6` calls `0x0801FAF8`, `0x0801F9E0`, and sprite/OAM update helpers.
  - Intentionally NOT written: `PlaySoundEffect` (`0x08000560`), VFX spawn (`0x080E9988`), sprite spawn (`0x080CD276`), `OpenCustomDialogue` (`0x0804E3B4`).

### A6 Input-Path Audit: `0x08020350` (Custom Screen Main Cursor Input)

Reads newly-pressed keys (`[r7 + 2]`) and repeated keys (`[r7 + 4]`):

| Input | Condition / Branch | Callees Reached | Hookable Without Sound/Dialogue? |
|---|---|---|---|
| **A** (`bit 0`, `0x0001`) | Cursor on chip slot (`[r5+0x14]==0`) | `0x0801F73C` (pick UI) + `PlaySoundEffect` (`0x08000560`) | No (calls `0x0801F73C` + SFX) |
| **A** (`bit 0`, `0x0001`) | Cursor on ADD (`[r5+0x14]!=0`, `[r5+0x0B]==0`) | `0x0802019E` (ADD confirm) or `PlaySoundEffect(0x69)` | No (SFX / ADD UI) |
| **B** (`bit 1`, `0x0002`) | Unpick last chip | `0x0801F8D6` (unpick UI) + `PlaySoundEffect` (`0x08000560`) | No (calls `0x0801F8D6` + SFX) |
| **R** (`bit 8`, `0x0100`) | Chip description | `0x0801FDA4` (`RomCustomGetCursorDescBank`) + `OpenCustomDialogue` (`0x0804E3B4`) | No (calls `OpenCustomDialogue`) |
| **L** (`bit 9`, `0x0200`) | Run / Escape (`0x080205C6`) | If `[r5+0x1D]` in `0x40..0x43`: pure state write (`[r5+0x61..0x65]`, `[r5+2]=0x20`). Otherwise: `BattleGetModeFlags` (`0x08007EEC`) + `OpenCustomDialogue` (`0x0804E3B4`). | Only the `0x40..0x43` sub-branch is leaf |
| **START** (`bit 3`, `0x0008`) | Jump to OK (`_080204A8`) | Sets `[r5+0x0B]=0, [r5+2]=8`, then `_0802048C`: `PlaySoundEffect(0x7D)` + `0x0801FC00` | No (calls SFX + `0x0801FC00`) |
| **SELECT** (`bit 2`, `0x0004`) | `sub_080205B8` (hide window) | **Pure leaf**: `[r5+0x18]=[r5+2]; [r5+1]=0x0C; [r5+2]=0` (u16), returns cleanly without SFX! | **Yes (pure leaf)** |
| **D-pad Up/Down/Left/Right** (`0x40`/`0x80`/`0x10`/`0x20` on `[r7+4]`) | Cursor move (`0x0801FEE4`) | If `0x0801FEE4` returns `-1` on Up/Down: returns early without SFX (**leaf**). If cursor moves (or Left/Right hits `-1` -> `_080204A8`): calls `PlaySoundEffect(0x7D)` + `0x0801FC00`. | Only no-op / no-input frames |
| **No buttons pressed** | All tests fail | Returns immediately (`pop {r0}; pop {pc}`). | **Yes (pure leaf — most of the ~3,600 calls/run)** |

---

## Part B: All 36 Remaining Map Script Opcodes (`core_map_script_vm_rom.c`)

All addresses in `code_02.s` have **BM = RS + 4**. `RomMapScriptMemView` gained three optional fields at the end (`const struct RomMapScriptExtCallbacks *ext`, `u32 flagsBaseAddr`, `u8 isBlueMoon`) so zero-initialized callers stay 100% backwards-compatible.
- The **6 new pure/EWRAM opcodes** run directly in `RomMapScriptRunAt` even when `ext == NULL`.
- The **30 external-subsystem opcodes** run faithfully when `mem->ext` provides the callback, and stop with `*outUnhandledOp = op` when `ext == NULL` (or the callback is NULL) so runner hooks (`0x0802AEF6`, `0x0802AF2A`, `0x0802AF4E`) cleanly decline scripts reaching unhooked game code.

### 6 New Pure / EWRAM Opcodes

| Op | RS Addr | BM Addr | Len | C Function | Notes |
|---|---|---|---|---|---|
| `0x0A` | `0x0802C612` | `0x0802C616` | 6 | `RomMsOp0A_JumpIfGs10Eq` | Pure leaf (`gs[0x10] == imm8`). |
| `0x0B` | `0x0802C636` | `0x0802C63A` | 6 | `RomMsOp0B_JumpIfGs10Ne` | Pure leaf (`gs[0x10] != imm8`). |
| `0x10` | `0x0802C65A` | `0x0802C65E` | 6 | `RomMsOp10_JumpIfGs0AEq` | Pure leaf (`gs[0x0A] == imm8`). |
| `0x11` | `0x0802C67E` | `0x0802C682` | 6 | `RomMsOp11_JumpIfProgress0ANe` | Pure leaf (`progress[0x0A] != imm8`). |
| `0x33` | `0x0802CE6E` | `0x0802CE72` | 2 | `RomMsOp33_SwapOpponentProgress` | Pure leaf; swaps `gs[6..7]` with `progress[0xE..0xF]`, reading `dat_0802C2DD` (RS) / `0x0802C2E1` (BM). |
| `0x3E` | `0x0802CFBA` | `0x0802CFBE` | 4 | `RomMsOp3E_SetFlagLoggedRange` | Pure EWRAM leaf via `RomGbaSetEventFlagLogged1200` (`0x0802519C`, BM `0x080251A0`); **do-while** (`count <= 0` runs 1 iteration). |

### 30 External-Subsystem Opcodes (`[CALLS UNHOOKED: ...]`)

| Op | RS Addr | BM Addr | Len | C Function | Unhooked Callee(s) |
|---|---|---|---|---|---|
| `0x08` | `0x0802AA24` | `0x0802AA28` | 8 | `RomMsOp08_JumpIfItemCountInRange` | `sub_0802D4A8` |
| `0x09` | `0x0802AA5A` | `0x0802AA5E` | 10 | `RomMsOp09_JumpIfChipPackCountInRange` | `ChipPackCountById` (`0x0801922C`) / `ChipPackCount` (`0x08019214`) |
| `0x0C` | `0x0802AAAA` | `0x0802AAAE` | 6 | `RomMsOp0C_JumpIfMapColEq` | `sub_080276F2` |
| `0x0D` | `0x0802AADA` | `0x0802AADE` | 6 | `RomMsOp0D_JumpIfMapColNe` | `sub_080276F2` |
| `0x17` | `0x0802AC1A` | `0x0802AC1E` | 5 | `RomMsOp17_JumpIfFadeNotBusy` | `ScreenFadeIsBusy` (`0x08005B7C`) |
| `0x18` | `0x0802AC34` | `0x0802AC38` | 5 | `RomMsOp18_JumpIfScreenEffectActive` | `ScreenEffect_IsActive` (`0x0800266C`) |
| `0x19` | `0x0802AC4E` | `0x0802AC52` | 5 | `RomMsOp19_JumpIfCamWaitActive` | `sub_0802DA1C(1)` |
| `0x1A` | `0x0802AC6A` | `0x0802AC6E` | 4 | `RomMsOp1A_StartScreenFade` | `ScreenFadeStart` (`0x08005AFC`) |
| `0x22` | `0x0802AD74` | `0x0802AD78` | 9 | `RomMsOp22_CallNative` | indirect `bx r4` |
| `0x23` | `0x0802AD8E` | `0x0802AD92` | 9 | `RomMsOp23_StartCutscene` | `BN4_START_CUTSCENE` (`0x0802BD10`) |
| `0x29` | `0x0802AE2A` | `0x0802AE2E` | 5 | `RomMsOp29_TileAnimStart` | `TileAnim_Start` (`0x08002048`) |
| `0x2A` | `0x0802AE3E` | `0x0802AE42` | 5 | `RomMsOp2A_TileAnimStartList` | `TileAnim_StartList` (`0x08002500`) |
| `0x2B` | `0x0802AE52` | `0x0802AE56` | 2 | `RomMsOp2B_TileAnimStop` | `TileAnim_Stop` (`0x08002098`; `0xFF` stops `0..17`) |
| `0x2C` | `0x0802CD02` | `0x0802CD06` | 3 | `RomMsOp2C_PlaySfx` | `PlaySoundEffect` (`0x08000560`) |
| `0x2D` | `0x0802CD16` | `0x0802CD1A` | 3 | `RomMsOp2D_PlayMusic` | `BN4_PLAY_MUSIC` (`0x08000568`) / `sub_0802BCCC`+`0802BD00` |
| `0x2E` | `0x0802CD38` | `0x0802CD3C` | 5 | `RomMsOp2E_PlayMusicFaded` | `sub_080005F2` |
| `0x2F` | `0x0802CD5C` | `0x0802CD60` | 3 | `RomMsOp2F_MusicFadeOut` | `SoundQueue_MPlayFadeOut` (`0x080005DA`) + `gs[0x19]=0xFF` |
| `0x30` | `0x0802CD80` | `0x0802CD84` | 1 | `RomMsOp30_StopAllSound` | `SoundQueue_StopAllAndClearBgm` (`0x080006D4`) |
| `0x31` | `0x0802CD8C` | `0x0802CD90` | 4 | `RomMsOp31_ItemAddOrRemove` | `sub_0802D42C` / `sub_0802D488` |
| `0x32` | `0x0802AE80` | `0x0802AE84` | 3 | `RomMsOp32_MapHelper297AC` | `sub_080297AC` |
| `0x34` | `0x0802CEB0` | `0x0802CEB4` | 13 | `RomMsOp34_ScreenEffectStart` | `ScreenEffect_Start` (`0x08002614`) |
| `0x35` | `0x0802CED4` | `0x0802CED8` | 1 | `RomMsOp35_ScreenEffectStop` | `ScreenEffect_Stop` (`0x08002630`) |
| `0x37` | `0x0802CF40` | `0x0802CF44` | 2 | `RomMsOp37_OverlayTaskStart` | `OverlayTask_Start` (`0x08003808`) |
| `0x38` | `0x0802CF54` | `0x0802CF58` | 1 | `RomMsOp38_OverlayTaskStop` | `OverlayTask_Stop` (`0x08003834`) |
| `0x39` | `0x0802CF60` | `0x0802CF64` | 1 | `RomMsOp39_Call0800F59C` | `sub_0800F59C` |
| `0x3A` | `0x0802CF6C` | `0x0802CF70` | 1 | `RomMsOp3A_Call08035130And2D4C4` | `sub_08035130`, `sub_0802D4C4` |
| `0x3B` | `0x0802CF7C` | `0x0802CF80` | 1 | `RomMsOp3B_Call0800D67E` | `sub_0800D67E(0)` |
| `0x3C` | `0x0802CF8A` | `0x0802CF8E` | 1 | `RomMsOp3C_Call08036CC0And0F59C` | `sub_08036CC0`, `sub_0800F59C` |
| `0x3D` | `0x0802AEC6` | `0x0802AECA` | 3/6 | `RomMsOp3D_ObjectSpawnOrDelete` | `Object_SpawnList` (`0x080034E4`) / `Object_DeleteKindsByMask` (`0x08003516`) |
| `0x3F` | `0x0802CFDE` | `0x0802CFE2` | 3 | `RomMsOp3F_WriteChipKey` | `WriteChipKey` (`0x080063B4`) |

---

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_util_rom.c` (A1)
- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (A2)
- `MMBN4-Decomp/decomp/src/modern/core_battle_state_rom.c` (A3, A5)
- `MMBN4-Decomp/decomp/src/modern/core_karma_rom.c` (A3)
- `MMBN4-Decomp/decomp/src/modern/core_custom_screen_rom.c` (A6, A7)
- `MMBN4-Decomp/decomp/src/modern/core_map_script_vm_rom.c` (Part B)
- `MMBN4-Decomp/decomp/include/modern_api.h` (Part A + Part B prototypes)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (Part A + Part B unit tests)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep6.md` (this file)

## Immediate Next Steps

1. Claude merges `gemini/cprep4` -> `gemini/cprep5` -> `gemini/cprep6` into `main` (clean linear stack from `8bbcadb`).
2. Hook the newly unblocked Part A callees and Part B map script runner pure opcodes (`0x0A`, `0x0B`, `0x10`, `0x11`, `0x33`, `0x3E`), declining scripts that hit any of the 30 unhooked-subsystem opcodes (`*outUnhandledOp != 0xFF`).
