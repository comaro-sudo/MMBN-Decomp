# Handoff: Gemini to Claude — cprep26 (AI Framework Leaves & Generic Navi States 0–5)

## Goal & Current Status

- **Branch:** `gemini/cprep26` (branched from `gemini/cprep24` @ `eee2a73`, initiated autonomously from `plan/decomp/09-cprep-queue.md` row 26 while Claude was on cooldown).
- **Survey of AI framework (`0x0800BFB6..0x0800C09A`):** Verified all 12 functions in `0x0800BFB6..0x0800C09A` (`BN4_AI_OF_SIDE`, `BN4_AI_REQUESTS_CLEAR`, `BN4_AI_TAKE`, etc.) already have C in `core_enemy_ai_rom.c` / `core_navi_pal_rom.c` / `core_battle_action_rom.c`.
- **Scope ported:** **17 ROM-traced EWRAM-only C functions** — 5 missing-C leaves (`0x080079C6`, `0x0800ACA6`, `0x080124C8`, `0x08022218`, `0x0801052C`) plus all 12 Generic Navi State 0–5 & `DuoDeletionState` functions (`0x08010D30..0x08010FAE`) in existing `decomp/src/modern/core_status_effects_rom.c` (no new `.c` files, no new cross-file C dependencies).

## Key Decisions & Constraints

- **Zero new `.c` files and zero new cross-file C dependencies:** All 17 functions live in `decomp/src/modern/core_status_effects_rom.c` (no `ports/pc/CMakeLists.txt` changes needed).
- **Patch interaction (WP-D2):** `0x08010DF8` (`DuoDeletionState`) has its state-table entry hooked by WP-D2; the decomp stays vanilla and wrappers should decline on patched ROMs.
- **Counter width rule:** All timer decrements (`[actor+0x20]`) use 32-bit signed `s32 rem = (s32)ew_r16(...) - 1` matching ARM7TDMI `subs; bge`.

## Ported Function Table (17 functions — Verified against RS/BM asm)

| RS Addr | BM Addr | Name (`names.txt`) | C Function (`core_status_effects_rom.c`) | Callers | Callees / Callbacks | Test |
|---|---|---|---|---|---|---|
| `0x080079C6` | `0x080079C6` | `BattleSideAliveCountDec` | `RomGbaBattleSideAliveCountDec` | `0x08010D68` | pure EWRAM leaf | cprep26 block |
| `0x0800ACA6` | `0x0800ACA6` | `BattleActorGetSide` | `RomGbaBattleActorGetSide` | `0x08010D68/E88/F08` | pure EWRAM leaf | cprep26 block |
| `0x080124C8` | `0x080124C8` | `BattleCollFreeRecord` | `RomGbaBattleCollFreeRecord` | `0x0801052C` | pure EWRAM leaf (`0x020364AC`) | cprep26 block |
| `0x08022218` | `0x0802221C` | `BattleSharedDamageClearActor` | `RomGbaBattleSharedDamageClearActor` | `0x08010D96`, `0x08010E62` | pure EWRAM leaf (`0x0203C050`) | cprep26 block |
| `0x0801052C` | `0x0801052C` | `BattleActorCleanupAndDelete` | `RomGbaBattleActorCleanupAndDelete` | `0x08010F60` | `0x080124C8`, `0x08007990`, `deleteObjFn` (`0x080033D4`) | cprep26 block |
| `0x08010D30` | `0x08010D30` | `BattleNaviState0Appear` | `RomGbaBattleNaviState0Appear` | Navi state 0 | dispatches `0x0800FCDE` / `0x0800FE00` via `dispatchFn` | cprep26 block |
| `0x08010D4C` | `0x08010D4C` | `BattleNaviState2DeletionDispatch` | `RomGbaBattleNaviState2DeletionDispatch` | Navi state 2 | table `dat_08010D60` (`0x08010D68`, `0x08010D96`) | cprep26 block |
| `0x08010D68` | `0x08010D68` | `BattleNaviDeletionInit` | `RomGbaBattleNaviDeletionInit` | `0x08010D4C`, `0x08010DF8` | pure EWRAM (all callees inlined/local) | cprep26 block |
| `0x08010D96` | `0x08010D96` | `BattleNaviDeletionStep` | `RomGbaBattleNaviDeletionStep` | `0x08010D4C` | `explosionsFn` (`0x080E33D4`), `spawnEffectFn` (`0x080E18EE`) | cprep26 block |
| `0x08010DF8` | `0x08010DF8` | `DuoDeletionState` | `RomGbaBattleDuoDeletionDispatch` | Duo state 2 (WP-D2) | table `dat_08010E0C` (`0x08010D68`, `0x08010E18`, `0x08010E62`) | cprep26 block |
| `0x08010E18` | `0x08010E18` | `BattleDuoDeletionFlashStep` | `RomGbaBattleDuoDeletionFlashStep` | `0x08010DF8` | `explosionsFn` (`0x080E33D4`), `fadeStartFn` (`0x08005AFC`) | cprep26 block |
| `0x08010E62` | `0x08010E62` | `BattleDuoDeletionFadeWait` | `RomGbaBattleDuoDeletionFadeWait` | `0x08010DF8` | `fadeBusyFn` (`0x08005B7C`) | cprep26 block |
| `0x08010E88` | `0x08010E88` | `BattleNaviState3Flinch` | `RomGbaBattleNaviState3Flinch` | Navi state 3 | pure EWRAM | cprep26 block |
| `0x08010F08` | `0x08010F08` | `BattleNaviState4StunHold` | `RomGbaBattleNaviState4StunHold` | Navi state 4 | pure EWRAM | cprep26 block |
| `0x08010F60` | `0x08010F60` | `BattleNaviDeleteWithFlag` | `RomGbaBattleNaviDeleteWithFlag` | Navi state 8 | `getBossIdxFn` (`0x080083E8`), `setEventFlagFn` (`0x0802504C`), `deleteObjFn` | cprep26 block |
| `0x08010FA6` | `0x08010FA6` | `BattleNaviState1IdleWrapper` | `RomGbaBattleNaviState1IdleWrapper` | Navi state 1 | dispatches `0x0801013A` via `dispatchFn` | cprep26 block |
| `0x08010FAE` | `0x08010FAE` | `BattleNaviState5FreezeDispatch` | `RomGbaBattleNaviState5FreezeDispatch` | Navi state 5 | table `dat_08010FC0` (`0x08010FCC`, `0x08011058`, `0x0801111A`) | cprep26 block |

## Missing-C Callees Still Remaining for Later Rounds

- `0x0800FCDE`, `0x0800FE00` (`BN4_APPEAR`, planned for `cprep30` virus/appear engine)
- `0x0801013A` (idle state body)
- `0x08010FCC`, `0x08011058`, `0x0801111A` (state 5 freeze/bubble sub-states)
- `0x080E33D4` (`BN4_EXPLOSIONS_SPAWN`, VFX spawn)

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (+17 ROM-traced EWRAM functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+17 prototypes + 6 callback typedefs)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+16 symbol names; 1701 total)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep26 edge test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep26.md` (this file)

## Verification (All 4 Checks Passed — Verified)

- `make modern-check`: **OK (140 files)** (`-Wall -Wextra -Werror`)
- `make modern-test`: **ALL PASSED**
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1701 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1701 symbols)

## Immediate Next Steps

1. Claude reviews and merges `gemini/cprep26` into `main` (feeds N18: AI framework & unblocks Duo cprep27–29).
2. Next autonomous round if needed: `cprep27` (Duo 1: `BN4_NAVI_PRESTEP_DUO` `0x0801374A` & `dat_080C04F8`) or `cprep34` (field camera RE).
