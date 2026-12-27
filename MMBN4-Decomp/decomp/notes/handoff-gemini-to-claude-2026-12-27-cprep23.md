# Handoff: Gemini to Claude — cprep23 (Part A Fixes A1–A6 & Part B Deferred Callers)

## Goal & Current Status

- **Branch:** `gemini/cprep23` (branched from `gemini/cprep28` @ `c4adbb1`, keeping the linear stack intact).
- **Part A (all 6 C-vs-asm fixes applied, each with a regression test that fails on the old C):**
  - **A1** `RomGbaWriteChipKey` (`0x080063B4`, `core_pa_rom.c`): swapped `SAVE_XOR_KEY_1` to `0x64` (RS) / `0x47` (BM), matching `include/macros.inc`.
  - **A2** `RomGbaPickGateCheck` & `RomGbaPickGateCheckIcon` (`0x080085F4` / `0x08008592`, `core_custom_pick_rom.c`): same `0x64` (RS) / `0x47` (BM) fix. Grepped all of `src/modern/*.c` — zero other swapped copies exist.
  - **A3** `RomStatusNormalizeHitPower` (`0x08012860`, `core_status_effects_rom.c`): fixed bit masks from `0x4000`/`0x2000` (bits 14/13) to **`0x8000`/`0x4000` (bits 15/14)**, matching `lsls r4, #0x11; blo` and `lsls r4, #1; blo`.
  - **A4** `RomGbaChipAttackResolve` / `RomGbaChipAttackResolveEx` (`0x0800D4B4`, `core_soul_rules_rom.c`): fixed hand base to **`0x02035CB0 + side * 0x50`** (was `0x020374B0 + side * 0x4C`) and added `RomGbaChipAttackResolveEx(..., const u8 *rom, u32 romSize, ...)` to read encounter flags `[[st+0x3C]+6]` from ROM when `enc >= 0x08000000` (keeping `RomGbaChipAttackResolve` signature intact for existing callers).
  - **A5** `RomGbaRecalcMaxHp` (`0x0802D4D4`, `core_karma_rom.c`): changed `maxHp` from `u16` to **`u32`** so `maxHp + naviCust` is compared in 32 bits against `curHp` before storing `(u16)maxHp` (fixes StatMAX `+400` HP wrap).
  - **A6** `RomBattleHpBugDrainStep` (`0x0800C164`, `core_battle_fx_rom.c`): changed timer increment to 32-bit `u32 nextTimer = (u32)(*ioTimer) + 1u` before storing `(u8)nextTimer`, so `0xFF -> 0x100 >= drainInterval` drains 1 HP as in asm.
  - **Open Issue 2 (hooks on main):** Grepped `ports/common/hle/` — 0 references to A1/A2/A3/A5/A6 on this branch.
- **Part B (15 ROM-traced EWRAM functions in `core_status_effects_rom.c`, zero new `.c` files, zero cross-file deps):**
  - All 12 missing-C callees + all 3 deferred callers: `0x08010C38` (`BattleMegaManTimeStopStep`), `0x08013A48` (`BattleMegaManApplyHit`), and `0x080135A8` (`BN4_NAVI_PRESTEP`).

## Part B Function Table (15 functions — Verified, all RS == BM)

| RS Addr | BM Addr | Name (`names.txt`) | C Function (`core_status_effects_rom.c`) | Missing-C Callees / Callbacks | Test |
|---|---|---|---|---|---|
| `0x08008BB6` | `0x08008BB6` | `BattleSpawnCounterChipFx` | `RomGbaBattleSpawnCounterChipFx` | `spawnEffectFn` (`0x080E18EE`) | cprep23 block |
| `0x08009086` | `0x08009086` | `BattleCanCounterDimChip` | `RomGbaBattleCanCounterDimChip` | pure EWRAM (`0x0203BF90`) | cprep23 block |
| `0x080090D2` | `0x080090D2` | `BattleRegisterDimChipObj` | `RomGbaBattleRegisterDimChipObj` | pure EWRAM (`0x0203BF90`) | cprep23 block |
| `0x0800C75C` | `0x0800C75C` | `BattleAddSideDamageTaken` | `RomGbaBattleAddSideDamageTaken` | pure EWRAM (`0x02035B20`) | cprep23 block |
| `0x0800B8B0` | `0x0800B8B0` | `BattleCheckSoulUniteReq` | `RomGbaBattleCheckSoulUniteReq` | pure EWRAM | cprep23 block |
| `0x0800C6A6` | `0x0800C6A6` | `BattleAngerRedFlashStep` | `RomGbaBattleAngerRedFlashStep` | pure EWRAM | cprep23 block |
| `0x0800BB18` | `0x0800BB18` | `BattleDarkSoulBlueFlashStep` | `RomGbaBattleDarkSoulBlueFlashStep` | pure EWRAM | cprep23 block |
| `0x0800BD88` | `0x0800BD88` | `BattleEnsureAttackAuraFx` | `RomGbaBattleEnsureAttackAuraFx` | `spawnAuraFxFn` (`0x080E228E`) | cprep23 block |
| `0x0800B0F6` | `0x0800B0F6` | `BattleCheckGuardHitFx` | `RomGbaBattleCheckGuardHitFx` | `sfxFn` (`0x6E`), `spawnGuardVfxFn` (`0x080E2140`) | cprep23 block |
| `0x08013288` | `0x08013288` | `BattleAccumOppHits3A` | `RomGbaBattleAccumOppHits3A` | pure EWRAM | cprep23 block |
| `0x080132E6` | `0x080132E6` | `BattleCheckHolyPanelBreak` | `RomGbaBattleCheckHolyPanelBreak` | `setPanelFn` (`0x08009DC4` optional) | cprep23 block |
| `0x0801335A` | `0x0801335A` | `BattleCheckIcePanelSlide` | `RomGbaBattleCheckIcePanelSlide` | pure EWRAM | cprep23 block |
| `0x08010C38` | `0x08010C38` | `BattleMegaManTimeStopStep` | `RomGbaBattleMegaManTimeStopStep` | `RomGbaMegaManTimeStopCbs` (`BN4_CHIP_ROUTINES` indirect) | cprep23 block |
| `0x08013A48` | `0x08013A48` | `BattleMegaManApplyHit` | `RomGbaBattleMegaManApplyHit` | `RomGbaMegaManApplyHitCbs` | cprep23 block |
| `0x080135A8` | `0x080135A8` | `BN4_NAVI_PRESTEP` | `RomGbaBattleNaviPrestep` | `RomGbaNaviPrestepCbs` (`0x080129FC` -> `0x08009ADC`/`0x08012A98`/`0x08013058`, `0x0801309E`, `0x0800AC3A` -> `0x08022258`) | cprep23 block |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_pa_rom.c` (A1)
- `MMBN4-Decomp/decomp/src/modern/core_custom_pick_rom.c` (A2)
- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (A3 + 15 Part B functions)
- `MMBN4-Decomp/decomp/src/modern/core_soul_rules_rom.c` (A4 + `RomGbaChipAttackResolveEx`)
- `MMBN4-Decomp/decomp/src/modern/core_karma_rom.c` (A5)
- `MMBN4-Decomp/decomp/src/modern/core_battle_fx_rom.c` (A6)
- `MMBN4-Decomp/decomp/include/modern_api.h` (A4 `*Ex` + 15 Part B prototypes)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+13 names)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+Part A & Part B edge tests; updated 3 legacy pre-fix assertions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep23.md` (this file)

## Verification (All 4 Checks Passed — Verified)

- `make modern-check`: **OK (140 files)** (`-Wall -Wextra -Werror`)
- `make modern-test`: **ALL PASSED**
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1776 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1776 symbols)
