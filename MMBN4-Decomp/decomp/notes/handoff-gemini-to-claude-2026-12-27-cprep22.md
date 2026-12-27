# Handoff: Gemini to Claude — cprep22 (Hit & Damage Application)

## Goal & Current Status

- **Branch:** `gemini/cprep22` (branched from `gemini/cprep21` @ `548d9b4`).
- **Scope:** Ported **13 ROM-traced EWRAM-only C functions** (8 leaves + 5 `BattleActorSubHP` callers) in existing `decomp/src/modern/core_status_effects_rom.c` (no new `.c` files, no new cross-file C dependencies), verified `0x0800C164` (`core_battle_fx_rom.c`) against asm, completed the damage-field writer RE (`[col+0x28]`, `[col+0x2A..0x32]`, `[col+0x34]`, `[col+0x54]`), added 13 symbol names to `decomp/symbols/names.txt`, and added edge tests in `decomp/tests/test_modern.c`.
- **Deferred (missing-C callees listed below):** `0x08010C38` (3 missing-C callees + `BN4_CHIP_ROUTINES` indirect dispatch) and `0x08013A48` (`BattleMegaManApplyHit`, 11 missing-C callees).
- **Not touched (cprep24):** `0x08013C48`, `0x08013DB4`, `0x08013F3E`.

## Key Decisions & Constraints

- **Zero new `.c` files and zero new cross-file C dependencies:** All 13 functions were added to `decomp/src/modern/core_status_effects_rom.c`, which is already compiled by `ports/pc/CMakeLists.txt` and already owns `RomStatus{Get,Set,Clear}Bits` and `RomStatus{Get,Set,Clear}AilmentBits`. Tiny EWRAM helpers (`0x08007948`, `0x0800C456`, `0x0800AB92`, `0x08001B00`, `0x08002E1C`, `0x08002F3A`) are inlined as `static` helpers using `core_ewram_rom.h`.
- **ROM quirk preserved in `0x0800C194` (`RomGbaBattleSideBugDrainStep`):** On early exit when `sideFlag & 1 == 0` or `NaviByte(side, 0x0F) == 0`, the asm jumps to `_0800C1D0` while `r4` still holds `side` (`0` or `1`, BIOS ROM) and executes `strb r0, [r4, #4]` (a hardware no-op on GBA). Checking `ew_ok(r4, 4, 1)` naturally reproduces this no-op for non-EWRAM `r4` and writes `[aux58+4] = 0` after a real drain. Also preserves the 32-bit `r3 = [aux58+4] + 1` compare (`0xFF -> 0x100 >= r6`).
- **Max-HP reader check (WP-D6 StatMAX awareness):** **Verified (V):** None of the 13 ported functions read max HP (`[actor+0x26]`, `0x020097F8`, or NaviStats maxHP). They only read/write current HP (`[actor+0x24]`).
- **Sibling runner distinction (`0x08014058` / `0x0801416C` / `0x0801427A`):** All three are identical except for two parameters:
  - `0x08014058` (`BattleEnemyHitAndRunNormal`): `killMask = 0x00800002`, allows `state == 0` during `BN4_TIME_STOP`.
  - `0x0801416C` (`BattleEnemyHitAndRunStopAll`): `killMask = 0x0C800002`, blocks ALL states during `BN4_TIME_STOP` (calls `0x080117FC`).
  - `0x0801427A` (`BattleEnemyHitAndRunBoss`): `killMask = 0x0C800002`, allows `state == 0` during `BN4_TIME_STOP`.

## Ported Function Table (13 functions — Verified against RS/BM asm)

| RS Addr | BM Addr | Name (`names.txt`) | C Function (`core_status_effects_rom.c`) | Callers | Callees / Callbacks | Test |
|---|---|---|---|---|---|---|
| `0x08007EE2` | `0x08007EE2` | `BattleGetSideFlagByte` | `RomGbaBattleGetSideFlagByte` | `0x0800C194` | leaf | cprep22 block |
| `0x0800C194` | `0x0800C194` | `BattleSideBugDrainStep` | `RomGbaBattleSideBugDrainStep` | `code_00.s` (2) | `0x08007EE2`, `0x0800D772`, `0x0800C456`, `0x0800AB92` (all inlined EWRAM) | cprep22 block |
| `0x08010278` | `0x08010278` | `BattleActorKnockbackDispatch` | `RomGbaBattleActorKnockbackDispatch` | `code_01.s` (6, incl. `0x08013A48`) | table `dat_0801028C` (`0x08010294`, `0x080102FC`) via `dispatchFn` | cprep22 block |
| `0x080115A2` | `0x080115A2` | `BattleActorFreezeCrushDispatch` | `RomGbaBattleActorFreezeCrushDispatch` | `0x08014058/16C/27A` | table `dat_080115B4` (6 entries) via `dispatchFn` | cprep22 block |
| `0x080116EA` | `0x080116EA` | `BattleActorBubbleTrapDispatch` | `RomGbaBattleActorBubbleTrapDispatch` | `0x08014058/16C/27A` | table `dat_080116FC` (`0x08011704`, `0x08011746`) via `dispatchFn` | cprep22 block |
| `0x080117B6` | `0x080117B6` | `BattleActorUpdateDrawVis` | `RomGbaBattleActorUpdateDrawVis` | `0x080117FC`, `0x08014058/16C/27A` | `0x08007948`, `0x0800C456`, `0x08012F96` (all EWRAM) | cprep22 block |
| `0x080117FC` | `0x080117FC` | `BattleActorTimeStopJitterStep` | `RomGbaBattleActorTimeStopJitterStep` | `0x08014058/16C/27A` | `0x080117B6`, `0x08014620` (`GetRNG` `0x02001790`) (all EWRAM) | cprep22 block |
| `0x08014058` | `0x08014058` | `BattleEnemyHitAndRunNormal` | `RomGbaBattleEnemyHitAndRunNormal` | `code_08.s:23437` | `sfxFn` (`0xC8`), `freezeCrushFn`, `bubbleTrapFn`, `runStateFn` | cprep22 block |
| `0x0801416C` | `0x0801416C` | `BattleEnemyHitAndRunStopAll` | `RomGbaBattleEnemyHitAndRunStopAll` | `code_08.s:12902` | `sfxFn` (`0xC8`), `freezeCrushFn`, `bubbleTrapFn`, `runStateFn` | cprep22 block |
| `0x0801427A` | `0x0801427A` | `BattleEnemyHitAndRunBoss` | `RomGbaBattleEnemyHitAndRunBoss` | `code_08.s:25182` | `sfxFn` (`0xC8`), `freezeCrushFn`, `bubbleTrapFn`, `runStateFn` | cprep22 block |
| `0x080E387A` | `0x080E3886` | `BattleSpawnPanelCrackFx` | `RomGbaBattleSpawnPanelCrackFx` | `0x080E53D0` | `spawnObj4Fn` (`0x08003344`, kind `0x14`) | cprep22 block |
| `0x080E4568` | `0x080E4574` | `BN4_PANEL_CHANGER_SPAWN` | `RomGbaBattlePanelChangerSpawn` | `0x080E53D0` | `spawnObj4Fn` (`0x08003344`, kind `0x1F`) | cprep22 block |
| `0x080E53D0` | `0x080E53DC` | `BattlePanelDamageApplyStep` | `RomGbaBattlePanelDamageApplyStep` | `code_08.s` | `0x0800AB92`, `0x0800AB3E`, `0x080E387A` (×2), `0x080E4568` | cprep22 block |

## Verification of Existing `0x0800C164` (`core_battle_fx_rom.c`) — Verified (V)

- `RomBattleHpBugDrainStep` in `decomp/src/modern/core_battle_fx_rom.c` matches `sub_0800C164` (`code_00.s:24743`) for all normal in-game timer values (`*ioTimer < 0xFF`).
- **One edge-case discrepancy found (V):** In the asm, `ldrb r3, [r4, #3]; adds r3, #1; strb r3, [r4, #3]; cmp r3, r0; blt _0800C192` compares the **32-bit** incremented `r3` against `drainInterval` (`r0`). When `[r4, #3] == 0xFF`, `r3` becomes `0x100` (storing `0x00` to `[r4, #3]`), and `0x100 < drainInterval` is FALSE for any `u8` interval, so the asm **drains 1 HP** and resets `[r4, #3] = 0`. In `RomBattleHpBugDrainStep`, `*ioTimer = (u8)(*ioTimer + 1u)` wraps `0xFF -> 0`, so `0 < drainInterval` is TRUE and it does **not** drain. (Left untouched per "check only"; flag for a later fix if HLE fuzz hits `timer == 0xFF`.)

## Damage-Field Writer RE (Collision Record `[actor+0x54]`) — Verified (V)

Incoming hit damage applied by `BattleActorSubHP` callers is read from `[col + 0x28]` (`u16` total damage) and `[col + 0x34]` (`u16` poison/DOT damage), with hit/kill flags at `[col + 0x54]`:

1. **Hit resolution & per-channel damage (`[col + 0x2A..0x32]`, 5 `u16` slots, plus `[col + 0x54]`):**
   - `0x08012AFC` (`code_01.s:5294`, **NO C**): Main collision hit resolver (checks `BN4_TIME_STOP`, Invis/guard/barrier/element/counter-hit, writes `[col + 0x54]` flags and `[col + 0x2A..0x32]` damage slots). Calls `0x08012C94`, `0x08012CC0`, `0x08012CF2` (all **NO C**).
2. **Summation into `[col + 0x28]` (Holy panel halving + shared damage):**
   - `0x0800AC20` (**has C** in `core_battle_hp_rom.c`): sums the 5 `u16` slots at `[col + 0x2A..0x32]` → `[col + 0x28]`.
   - `0x0800AC3A` (**has C** in `core_battle_hp_rom.c`): halves each slot on Holy panel (`panelType == 9`, `(d + 1) >> 1`), sums all 5 slots, calls `0x08022258` (**NO C**, shared-damage / LifeSync accumulator), stores into `[col + 0x28]`.
   - `0x0800AC72` (**has C** in `core_battle_hp_rom.c`): same Holy-panel halving + sum into `[col + 0x28]`, without `0x08022258`.
   - `0x0800B466` (**NO C**, `code_00.s:22784`): identical to `0x0800AC3A` (obstacle/alternate entry point).
3. **Poison / DOT damage (`[col + 0x34]`):**
   - `0x08012FF2` (`PoisonAndGrassPanelStep`, **has C** in `core_status_effects_rom.c` & `core_battle_col_rom.c`): increments `[col + 0x34]`.
4. **Per-frame clear:**
   - `0x0800AFDA` / `0x0800AFF6` (**has C** in `core_battle_coll_rom.c`): zeroes `[col + 0x28]` and `[col + 0x2C..0x36]` (plus `[col + 0x34]` in `0x0800AFF6`).

## Deferred Functions & Missing-C Callees (for cprep23)

- **`0x08010C38` (`code_01.s:1566`, 122 lines):** Missing-C callees: `0x08009086`, `0x080090D2`, `0x08008BB6` + indirect chip routine dispatch through `dat_080220E0` (`BN4_CHIP_ROUTINES`).
- **`0x08013A48` (`BattleMegaManApplyHit`, `code_01.s:7305`, 227 lines):** Missing-C callees (11): `0x0800C75C`, `0x0800EE4C`, `0x0800B8B0`, `0x0800C6A6`, `0x080103BC`, `0x08010408`, `0x08010430`, `0x08010576`, `0x0800BB18`, `0x0800BD88`, `0x0800C0A6` (plus `0x08010C38`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (+13 ROM-traced EWRAM functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+13 prototypes + 4 callback typedefs)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+13 symbol names; 1676 total)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep22 edge test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep22.md` (this file)

## Verification (All 4 Checks Passed — Verified)

- `make modern-check`: **OK (140 files)** (`-Wall -Wextra -Werror`)
- `make modern-test`: **ALL PASSED**
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1676 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1676 symbols)

## Immediate Next Steps

1. Claude merges `gemini/cprep22` into `main` (no `CMakeLists.txt` changes needed; all 13 functions live in `core_status_effects_rom.c`).
2. Next C-prep round (`cprep23`): port `0x08012AFC` + `0x08012C94`/`0x08012CC0`/`0x08012CF2` + `0x0800B466` + `0x08022258` (collision damage math) and/or the missing-C callees of `BattleMegaManApplyHit` (`0x08013A48`).
