# Handoff: Gemini to Claude — cprep24 (Battle Runners)

## Goal & Current Status

- **Branch:** `gemini/cprep24` (branched from `gemini/cprep22` @ `e3cde4d`).
- **Scope:** Ported **14 ROM-traced EWRAM-only C functions** (11 runner callees + all 3 per-frame battle runners: `BN4_STATE_RUNNER` `0x08013C48`, `BN4_NAVI_RUNNER` `0x08013DB4`, `BN4_ACTOR_RUN` `0x08013F3E`) in existing `decomp/src/modern/core_status_effects_rom.c` (no new `.c` files, no new cross-file C dependencies).
- **Verified `BN4_PLAYER_TICK` (`0x08022E3C`, BM `0x08022E40`)** in `decomp/src/modern/core_side_tick_rom.c`: **matches asm 100%** (see section below).
- **Deferred `BN4_NAVI_PRESTEP` (`0x080135A8`):** Deferred per handoff rule because 3+ of its 5 missing-C callees pull in further missing-C code (exact list below).
- **`0x0800C164` fix:** Left in `core_battle_fx_rom.c` for cprep23 as requested.

## Key Decisions & Constraints

- **Zero new `.c` files and zero new cross-file C dependencies:** All 14 functions were added to `decomp/src/modern/core_status_effects_rom.c`, which already owns `RomStatus*` and cprep22's leaves. No `ports/pc/CMakeLists.txt` changes needed.
- **State index passed un-clamped:** All three runners read `u8 state = ew_r8(ewram, actorAddr + 9u)` and pass `(stateTableAddr, state, actorAddr, ctx)` verbatim to `runStateFn`.
- **Counter width rule:** Preserved 32-bit signed arithmetic on all timer decrements/compares (`s32 next = (s32)t - 1`).
- **Patch interactions (WP-D4 Duo Soul `[navi+0x24]`, WP-D6 StatMAX max HP):** **Verified (V):** None of the 14 ported functions read `[navi+0x24]` (Soul form) or max HP (`[actor+0x26]` / `0x020097F8`). They only read/write current HP (`[actor+0x24]`) and `[navi+0x22]` (counter-flash flag in `0x08010576`).

## Ported Function Table (14 functions — Verified against RS/BM asm)

| RS Addr | BM Addr | Name (`names.txt`) | C Function (`core_status_effects_rom.c`) | Callers | Callees / Callbacks | Test |
|---|---|---|---|---|---|---|
| `0x0800EEA2` | `0x0800EEA2` | `BattlePickCloserPanelXY` | `RomGbaBattlePickCloserPanelXY` | `0x0800EE4C` | pure leaf | cprep24 block |
| `0x0800EE4C` | `0x0800EE4C` | `BattleRecordHitPanelPos` | `RomGbaBattleRecordHitPanelPos` | `STATE_RUNNER`, `NAVI_RUNNER`, `0x08013A48` | `0x0800EEA2` (EWRAM `0x02037A90`/`0x02037C60`) | cprep24 block |
| `0x08010F00` | `0x08010F00` | `BattleNaviKnockbackDispatch` | `RomGbaBattleNaviKnockbackDispatch` | `NAVI_RUNNER` | `0x08010278` via `dispatchFn` | cprep24 block |
| `0x080103BC` | `0x080103BC` | `BattleActorPoisonFlashStep` | `RomGbaBattleActorPoisonFlashStep` | `STATE_RUNNER`, `NAVI_RUNNER`, `0x08013A48` | `0x08012F96`, `0x08007BE4`, `0x08002F22` (all EWRAM) | cprep24 block |
| `0x08010408` | `0x08010408` | `BattleActorStunFlashStep` | `RomGbaBattleActorStunFlashStep` | `STATE_RUNNER`, `NAVI_RUNNER`, `0x08013A48` | `0x08012F96`, `0x08007BE4`, `0x08002F22` (all EWRAM) | cprep24 block |
| `0x08010576` | `0x08010576` | `BattleActorCounterFlashStep` | `RomGbaBattleActorCounterFlashStep` | `STATE_RUNNER`, `NAVI_RUNNER`, `0x08013A48` | `0x08007A12`, `0x0800D772`, `0x08007BE4`, `0x08002F22` (all EWRAM) | cprep24 block |
| `0x080104DC` | `0x080104DC` | `BattleActorTimeStopJitterOnly` | `RomGbaBattleActorTimeStopJitterOnly` | `STATE_RUNNER`, `NAVI_RUNNER` | `0x08014620` (`GetRNG` `0x02001790`) (all EWRAM) | cprep24 block |
| `0x08010430` | `0x08010430` | `BattleActorUpdateVisAndBlind` | `RomGbaBattleActorUpdateVisAndBlind` | `STATE_RUNNER`, `NAVI_RUNNER`, `0x08013A48` | `0x08007948`, `0x0800C456`, `0x08012F96`; `blindClearFn` (`0x08015E78`), `blindSetFn` (`0x08015B9E`) | cprep24 block |
| `0x080E65C2` | `0x080E65CE` | `searchman_derived_his.spawned_2` | `RomGbaBattleSpawnHideFx` | `0x0800C0A6` | `spawnObj4Fn` (`0x08003344`, kind `0x3E`) | cprep24 block |
| `0x080E65DA` | `0x080E65E6` | `BattleDeleteHideFx` | `RomGbaBattleDeleteHideFx` | `0x0800C0A6` | pure EWRAM leaf (`[obj+8] = 8`) | cprep24 block |
| `0x0800C0A6` | `0x0800C0A6` | `BN4_HIDE_STEP` | `RomGbaBattleHideStep` | `NAVI_RUNNER`, `0x08013A48` | `0x08012F96`, `0x080E65C2`, `0x080E65DA` (`spawnObj4Fn`) | cprep24 block |
| `0x08013C48` | `0x08013C48` | `BN4_STATE_RUNNER` | `RomGbaBattleStateRunner` | 21 in `code_07` | `RomGbaBattleRunnerCbs` (VFX, banner, SFX, mood, knockback, blind, `runStateFn`) | cprep24 block |
| `0x08013DB4` | `0x08013DB4` | `BN4_NAVI_RUNNER` | `RomGbaBattleNaviRunner` | 28 in `code_07` | `RomGbaBattleRunnerCbs` (+ `spawnObj4Fn` for hide FX) | cprep24 block |
| `0x08013F3E` | `0x08013F3E` | `BN4_ACTOR_RUN` | `RomGbaBattleActorRun` | 10 in `code_08` | `sfxFn`, `freezeCrushFn`, `bubbleTrapFn`, `runStateFn` | cprep24 block |

## Open Issues Answered (All Verified — V)

### 1. Step-by-step Runner Order (`0x08013C48` & `0x08013DB4`)
1. `0x080133CE` (weakness ailment VFX) → `0x08013410` (counter-hit banner + SFX `0x10A`/`0x73`).
2. Pending hit damage `[coll+0x28]`: if `!= 0` → `SpriteObj_SetPaletteBankMax`, `PlaySoundEffect(0x6D)`, `0x0800EE4C` (`BattleRecordHitPanelPos`), `0x08013560` (`RomStatusClearShadowTimer`), `BattleActorSubHP([coll+0x28])`; if HP == 0 → mark dead (`ailment |= 1`).
3. If not dead: `BattleActorSubHP([coll+0x34])` (poison/DOT); if `[actor+0x24] == 0` → mark dead (`ailment |= 1`).
4. `0x080131E4` (hit mood delta).
5. Death & time-stop gate: if `status & 0x100` → jump to step 10; if `ailment & 1` → clear `ailment & 1`, set `status |= 0x100`, `state = 2`, `substate = 0`, jump to step 10; if `BN4_TIME_STOP != 0` → jump to step 10.
6. `[actor+0x18] = 0`; (`NAVI_RUNNER` only: `0x080134F6` shadow timer + SFX `0xB0`).
7. Knockback: `ailment & 0x10` (clear + dispatch `0x08010278`/`0x08010F00`) or `status & 0x1000` (dispatch), else `[actor+0x1F] = 0`.
8. Flinch/paralysis state `5`: if `ailment & 0x100` → clear `0x100`, clear stun if `(ailment & 0x8000) == 0`, clear `0x8000`, save `[actor+0x5C] = [actor+8]` if 0, set `state = 5`, `substate = 0`, `[actor+0x0D] = 0`, jump to step 10; else if `status & 0x100000` → `state = 5`, jump to step 10; else `[actor+0x0D] = 0`.
9. Normal tick:
   - `STATE_RUNNER`: decrement `[coll+0x18]` (`u16` invuln blink; `> 0` sets `status |= 0x200`, else clears `status &= ~0x202`), then `0x0800AE58` (`RomStatusStepAllTimed`).
   - `NAVI_RUNNER`: if `ailment & 4` → clear `4`, clear stun if `(ailment & 0x8000) == 0`, clear `0x8000`, `state = 3`, `substate = 0`; then `0x0800AE58` + `0x0800C0DA` (`BN4_INVISIBLE_STEP`, SFX `0xB0`).
10. Post-step: `SpriteObj_ClearFlashColor`, clear `ailment & 0x8000`, `0x080103BC` (poison flash), `0x08010408` (stun flash), `0x08010430` (vis/blind), `0x08010576` (counter flash), (`NAVI_RUNNER` only: `0x0800C0A6` `BN4_HIDE_STEP`).
11. Final dispatch: if `(status & 0x100) != 0 || BN4_TIME_STOP == 0` → `stateTable[state]`; else → `0x080104DC` (`BattleActorTimeStopJitterOnly`).

### 2. Line-by-line Diff: `0x08013C48` (`BN4_STATE_RUNNER`) vs `0x08013DB4` (`BN4_NAVI_RUNNER`)
- `BN4_NAVI_RUNNER` loads `r7 = [r5, #0x58]` at entry (unused inside runner itself, passed through to state handlers).
- `BN4_NAVI_RUNNER` calls `0x080134F6` (`RomStatusStepShadowTimer`), `0x08010F00` (wrapper over `0x08010278`), `0x0800C0DA` (`BN4_INVISIBLE_STEP`), and `0x0800C0A6` (`BN4_HIDE_STEP`).
- In normal tick (step 9), `BN4_STATE_RUNNER` ticks `[coll+0x18]` invuln blink (`0x200`/`0x202`), whereas `BN4_NAVI_RUNNER` checks `ailment & 4` → flinch state `3`.
- In step 8 (`ailment & 0x100`), `BN4_STATE_RUNNER` runs `0x08013234` before saving `[actor+0x5C]`, while `BN4_NAVI_RUNNER` saves `[actor+0x5C]` before `0x08013234` (observably identical).
- `BN4_ACTOR_RUN` (`0x08013F3E`) is **100% identical in logic** to `0x0801427A` (`BattleEnemyHitAndRunBoss`: `killMask = 0x0C800002`, allows state `0` during time stop).

### 3. `BN4_PLAYER_TICK` (`0x08022E3C`, BM `0x08022E40`) Check — Verified (V)
- `RomPlayerTickStep` in `decomp/src/modern/core_side_tick_rom.c` follows `sub_08022E3C` (`code_02.s:4003`) faithfully: early return on `BN4_TIME_STOP != 0`, decrements 4 `u16` Plus-chip timers at `[ai+0x3C..0x42]`, decrements `u16` side-record timers `+0x2E`, `+0x3A`, `+0x3C`, `+0x16` (pulsing `sub_0800B018(2)` when `+0x16 != 0`) when `[sideRec+0] != 0`, and decrements `[ai+0x3A]` (`u16`) and `[ai+0x1A]` (`u8`).

### 4. Caller State-Table Examples (`code_07.s`) — Verified (V)
- **One state table per actor kind** (array of Thumb function pointers indexed by `u8 [actor+9] * 4`):
  - `sub_080B3614` (`code_07.s:7167`, Mettaur) calls `BN4_STATE_RUNNER` (`0x08013C48`) with `dat_080B362C` (8 entries: states `0..7`).
  - `sub_080B355E` (`code_07.s:7080`) calls `BN4_NAVI_RUNNER` (`0x08013DB4`) with `dat_080B3574` (7 entries: states `0..6`).

### 5. Deferred: `BN4_NAVI_PRESTEP` (`0x080135A8`)
Deferred because 3+ of its 5 missing-C callees pull in further missing-C code:
- `0x0800B0F6` → calls `0x080E2140` (NO C, VFX spawn)
- `0x080129FC` → calls `0x08009ADC`, `0x0800AB8A`, `0x08012980`, `0x08012A98`, `0x08013058` (all NO C)
- `0x080132E6` → calls `0x08009DC4` (NO C)
- Plus `BN4_NAVI_PRESTEP` itself also calls `0x0800B08E`, `0x0801309E`, and `0x0800AC3A` (which calls `0x08022258`, NO C).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (+14 ROM-traced EWRAM functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+14 prototypes, `struct RomGbaBattleRunnerCbs`, `RomGbaBattleBitMaskFn`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+9 symbol names; 1685 total)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep24 edge test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep24.md` (this file)

## Verification (All 4 Checks Passed — Verified)

- `make modern-check`: **OK (140 files)** (`-Wall -Wextra -Werror`)
- `make modern-test`: **ALL PASSED**
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1685 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1685 symbols)

## Immediate Next Steps

1. Claude merges `gemini/cprep24` into `main` (no `CMakeLists.txt` changes needed).
2. Next round (`cprep23`): N12–N14 gaps + `0x0800C164` 32-bit timer width fix + collision/prestep callees as prioritized by Claude.
