# Handoff: Gemini to Claude — C prep round 7 (`gemini/cprep7`, 2026-12-26)

## Goal & Current Status

- **Branch:** `gemini/cprep7`, stacked cleanly on `gemini/cprep6` (`2092a5b`).
- **Completed:**
  - **Part A (A1–A8):** All 8 C-vs-asm differences found by N6 (NPC VM) and N10 (cutscene VM) fixed.
  - **Part B (NPC VM N9 prep):** Added opcodes `0x03`, `0x17` (pure leaf), `0x21`, `0x22`, `0x23`, GBA EWRAM dispatchers `0x080A857C` (`RomGbaNpcRunPrimary`) & `0x080A8598` (`RomGbaNpcRunSecondary`), and `0x080A8D7C` (`RomGbaNpcPushCollision`, calls `CylinderCol_Push` `0x0800366C`).
  - **Part C (Cutscene stepper):** Updated `RomCutsceneAuxFn` to return `u32` and store `(u8)ret` at `vm->raw[0x13]` in `RomCutsceneStepFrame` (`0x0802CFF2`); audited `sub_0802BE0C` (17-opcode camera sub-VM, non-leaf; callees listed below).
  - **Part D (Custom Screen D1–D8):** All 6 N5 differences fixed (`RomCustomStepUniteArrowAnim`, `RomCustomMarkUsedSoulBit`, `RomCustomHandHasDeckOffEx`, `RomCustomRecomputeSelectableEx`, `RomDeckShiftLeft`, `RomCustomComputeRefillCount`), `0x08020028` re-traced, and `0x080085F4` (`RomGbaPickGateCheck`) implemented as a pure EWRAM/ROM leaf to unblock `BN4_PICK_GATE` (`0x08020306`).
  - **Verification:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

---

## Signature Changes & New Functions (For Wrapper Updates)

Only **one** existing signature changed:
- **`RomCutsceneAuxFn`** (`modern_api.h`): changed from `void (*)(void *)` to `u32 (*)(void *)` so `RomCutsceneStepFrame` stores `(u8)auxFn(auxCtx)` at `vm->raw[0x13]` (Part C).

Two structs gained optional trailing fields (zero-init remains 100% backwards-compatible):
- **`struct RomNpcVmMemView`**: appended `u8 *ewram; u32 flagsBaseAddr; const struct RomNpcExtCallbacks *ext; u8 isBlueMoon;`.

All other fixes either updated existing functions in-place without changing signatures, or added new `RomGba*` / `*Ex` variants alongside the existing functions:

### Part A (A1–A8)

| Item | Function(s) | Change |
|---|---|---|
| A1 | `core_npc_vm_rom.c` ops `0x04..0x07`, `RomGbaNpcStepOpcode`, `RomGbaCsOp0D_WaitFlagSet`, `RomGbaCsOp0E_WaitFlagClear` | Use `RomGbaEventFlagTest`/`Set`/`Clear` on EWRAM (no `0x1F00` bound). |
| A2 | `RomGbaNpcStepOpcode`, `RomGbaNpcWaitTimerStep`, `RomGbaNpcCheckInteractHit`, `RomGbaNpcRunPrimary`, `RomGbaNpcRunSecondary` | ARM7TDMI rotated `ldr`/`ldrh` and aligned `str`/`strh` on GBA `ewram` + `npcAddr` (handles unaligned `r5`). |
| A3 | `RomCsOp02_WaitFramesU8`, `RomCsOp03_WaitFramesU16`, `RomGbaCsOp02_*`, `RomGbaCsOp03_*` | Call `SetWaitBit` **before** reading the counter at `regOff` (in-place fix). |
| A4 | `RomGbaCsOp02_WaitFramesU8`, `RomGbaCsOp03_WaitFramesU16`, `RomGbaCsOp09_WaitRegEq`, `RomGbaCsOp1B_JumpIfRegEq` | New GBA EWRAM variants taking `(ewram, vmAddr, ...)` so `u8` offsets up to `0xFF` can read past `0x84`. |
| A5 | `RomCsOp03_WaitFramesU16`, `RomGbaCsOp03_WaitFramesU16` | Rotated `ldrh` on odd `regOff` (in-place fix + GBA variant). |
| A6 | `RomCsOp0A_WaitThreadIdle` | Reads any address via `busRead8` / ROM / EWRAM / IWRAM / idle (in-place fix). |
| A7 | `RomCutsceneSetWaitBit`, `ClearWaitBit`, `TestWaitBit`, `RomCsOp11_SpawnThread` | Dropped `bit < 32` guard; shift uses `bit & 0xFF` (so `tOff=0x0C` clears bit 0). |
| A8 | `RomCsOp11_SpawnThread`, `RomCsOp12_KillThread` | Aligns `tOff & ~3u` on `str` (in-place fix). |

### Part B (NPC VM for Batch N9 — `core_npc_vm_rom.c`)

All `code_06.s` NPC VM addresses have **BM = RS + 0x0C**.

| RS Addr | BM Addr | C Symbol / Opcode | Leaf / Callees |
|---|---|---|---|
| `0x080A8714` | `0x080A8720` | Op `0x03` (`DeleteAndLoadSprite`) | `[CALLS UNHOOKED: BN4_SPRITE_LOAD 0x0800287C, IwramSpriteCall_632C_Obj 0x0800283C, ObjectKind2_Delete 0x0800427A]` via `mem->ext`; returns unhandled when `ext` is NULL. |
| `0x080A8880` | `0x080A888C` | Op `0x17` (`NpcCmd_SetCharSprite`) | **Pure leaf**; scans `BN4_NPC_CHAR_SPRITES` (`0x080A805C` RS / `0x080A8068` BM). |
| `0x080A8934` | `0x080A8940` | Op `0x21` (`SpriteFlag3Bit2`) | `[CALLS: SpriteObj_SetFlag3Bit2 0x08002FE2]` via `mem->ext`. |
| `0x080A8946` | `0x080A8952` | Op `0x22` (`SpritePauseAnim`) | `[CALLS: SpriteObj_PauseAnim 0x08002E96]` via `mem->ext`. |
| `0x080A8958` | `0x080A8964` | Op `0x23` (`SpriteResumeAnim`) | `[CALLS: SpriteObj_ResumeAnim 0x08002EAC]` via `mem->ext`. |
| `0x080A857C` | `0x080A8588` | `RomGbaNpcRunPrimary` | GBA EWRAM primary dispatcher (`+0x19`, `+0x50`). Stops with `*outUnhandledOp` on missing `ext` callbacks. |
| `0x080A8598` | `0x080A85A4` | `RomGbaNpcRunSecondary` | GBA EWRAM secondary dispatcher (`+0x1F`, `+0x5C`, `+0x22`). |
| `0x080A8D7C` | `0x080A8D88` | `RomGbaNpcPushCollision` | Note: this is NPC collision push (not a script runner). Calls `CylinderCol_Push` (`0x0800366C`, already hooked) via `RomNpcCylinderPushFn` when `(npc[0] & 1) != 0`, then zeros `u32[npc + 0x54]`. |

### Part C (Cutscene Stepper & `sub_0802BE0C` Audit)

- **`RomCutsceneStepFrame` (`0x0802CFF2`):** Now stores `(u8)(auxFn(auxCtx) & 0xFFu)` into `vm->raw[0x13]`.
- **`sub_0802BE0C` (NOT ported — 17-opcode camera-cutscene sub-VM `dat_0802BE2C`):**
  - Dispatches `sub_0802BE70..sub_0802C0D6` via `[0x0200A4E0]`.
  - Unhooked callees across its 17 opcodes: `OpenCustomDialogue` (`0x0804E3B4`), `sub_08053918` (dialogue busy), `TileAnim_Start` (`0x08002048`), `TileAnim_Stop` (`0x08002098`), `ScreenFadeStart` (`0x08005AFC`), `ScreenFadeIsBusy` (`0x08005B7C`), `SoundQueue_MPlayFadeOut` (`0x080005DA`), `BN4_PLAY_MUSIC` (`0x08000568`), `CameraShakeSet` (`0x0802608C`), `sub_08025FCA` (camera follow), plus `SetEventFlag` (`0x0802504C`) and `ClearEventFlag` (`0x08025068`).

### Part D (Custom Screen D1–D8)

| Item | RS == BM Addr | Function | Change |
|---|---|---|---|
| D1 / D7 | `0x08020028` | `RomCustomStepUniteArrowAnim` | Re-traced from `code_01.s`: when `r1 != 0` (`skipCopy != 0`), asm jumps straight to `pop {r4,r5,r6,pc}` without executing `adds r0, r6, #1`, leaving `r0` = tile table pointer (`0x080200C4` / `D0` / `DC` / `E8`). Updated in-place. (`r1 == 0` still reaches `0x08001DFC`, declined.) |
| D2 | `0x0801F1FE` | `RomCustomMarkUsedSoulBit` | `(sh < 32u) ? ((1u << sh) >> 1) : 0u` where `sh = soulId & 0xFFu` (in-place fix). |
| D3 | `0x0801F63C` | `RomCustomHandHasDeckOffEx` (new) / `RomCustomHandHasDeckOff` | Takes `maskR7` and uses exact ROM `do-while` loop (still reads `0x0203645E` when hand size is 0). Old 2-arg wrapper forwards `0x0200u`. |
| D4 | `0x0801F9E0` | `RomCustomRecomputeSelectableEx` (new) / `RomCustomRecomputeSelectable` | Takes `initSp04` & `initSp0C` for the `pickCount == 5` path (`[sp+8] = 4`, skips writing `[sp+4]` and `[sp+0xC]`). Old wrapper forwards `0u, 0u`. |
| D5 | `0x0801EFC2` | `RomDeckShiftLeft` | Dropped early `if (src >= maxEntries)` guard; uses exact ROM `do-while` loop copying until `0xFFFF` (in-place fix). |
| D6 | `0x080202A4` | `RomCustomComputeRefillCount` | Changed `if (avail <= pickedCount) return 0;` to `if (count == 0) return 0;` so `pickedCount > avail` goes negative and still checks RegChip (in-place fix). |
| D8 | `0x080085F4` | `RomGbaPickGateCheck` (new, `core_custom_pick_rom.c`) | **Pure EWRAM/ROM leaf** combining `sub_08007E46`, `sub_08022DB0`/`sub_08007A8C`, `BN4_GET_CHIP`, `RomGbaNaviStatGetU8` (`0x0800D772`), and `sub_0800642C`/`sub_080063C8` (`SAVE_XOR_KEY_1` = `0x47` RS / `0x64` BM). Returns `r6` and sets `*outGatePassed` (CPSR Z=1). Unblocks `BN4_PICK_GATE` (`0x08020306`). |

---

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_cutscene_vm_rom.c` (A1, A3–A8, Part C)
- `MMBN4-Decomp/decomp/src/modern/core_npc_vm_rom.c` (A1, A2, Part B)
- `MMBN4-Decomp/decomp/src/modern/core_custom_unite_rom.c` (D1, D5, D7)
- `MMBN4-Decomp/decomp/src/modern/core_custom_screen_rom.c` (D2, D3)
- `MMBN4-Decomp/decomp/src/modern/core_custom_pick_rom.c` (D4, D6, D8)
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep7.md` (this file)

## Immediate Next Steps

1. Claude merges `gemini/cprep7` after `gemini/cprep6`.
2. Drop the declined-input guards in `npc_vm.c`, `cutscene.c`, and `custom_screen.c` using the updated / new `RomGba*` and `*Ex` functions, and hook `BN4_PICK_GATE` (`0x08020306`) using `RomGbaPickGateCheck` (`0x080085F4`).
