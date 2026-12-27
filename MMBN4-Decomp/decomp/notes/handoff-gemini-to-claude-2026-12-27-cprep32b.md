# Handoff: Gemini to Claude — cprep32b (Attacks of GutsMan, FireMan, and AquaMan)

## Goal & Current Status

- **Branch:** `gemini/cprep32b` (branched from `gemini/cprep32` @ `9cb6d1e`).
- **New C file:** `MMBN4-Decomp/decomp/src/modern/core_navi_boss_attacks_rom.c` (**29 ROM-traced EWRAM-only C functions**, zero cross-file C dependencies; all BM = RS + `0x0C`).
- **Covers:** All **13** attack/move executors deferred by cprep32 (4 GutsMan, 5 FireMan, 4 AquaMan), all **11** attack object spawners they call, and **5** helpers (`RomGbaFireManPickPanelMask`, `RomGbaAquaManCountPipes`, `RomGbaAquaManTrySpawnPipe`, `RomGbaFireCompanionSpawn`, `RomGbaFireCompanionTell`).

## Answers to Open Issues & Patch Interactions

1. **Is `0x080EDD2E` shared?** **Yes.** It is referenced in three tables: FireMan state 7 (`dat_080B7E5C`), another Navi at `dat_080B3CE4` (state 8), and the global Navi-chip / Soul-action table (`code_08.s:58742`). Named `Navi_MoveChipEnd` (`RomGbaNaviMoveChipEnd`). Unlike GutsMan (`0x080F0434`) and AquaMan (`0x080F4434`), it ends with `BN4_CHIP_ATTACK_END` (`0x0800C9FC`) and sets status bit `1 << 0x13` after teleporting.
2. **FireMan's companion flame (`[actor+0x74]`):** Not spawned by an executor; spawned in `BN4_FIREMAN` init (`code_07.s:17083`) via `BN4_FIRE_COMPANION_SPAWN` (`0x080CC5F4`, kind-1 type `0x57`). It has its own per-frame update table (`dat_080CC500`: `0x080CC50C`, `0x080CC584`, `0x080CC5B4`, plus `BN4_FIRE_COMPANION_SPRITE` `0x080CC5D0`). FireMan state 8 (`0x080F1848`) notifies it via `BN4_FIRE_COMPANION_TELL` (`0x080CC61A`) on attack start, and states 3–5 dismiss it via the same call.
3. **SP+ boss boost (WP-D3) coverage (Verified against `patch/src/common/wp_d3_sp_plus.asm`):**
   - **ATK ×1.5 (Hook 2 at `0x08013A06`):** Hooks right after `sub_08013410` inside MegaMan's hit application and multiplies `[r6+0x28]` (damage taken by MegaMan) by 1.5. Because all 13 executors and all spawned attacks deliver damage through the standard battle hit pipeline, **SP+ ATK ×1.5 reaches 100% of these attacks**.
   - **Speed ×1.25 (Hook 3 at `0x08003196`):** Hooks `BN4_OBJECT_RUNNER` and runs a 2nd tick 1 in 4 frames (`phase == 0`) for active kind-1 enemy objects (`[r5+2]&0xF == 1`, `[r5+0x16] != 0`, `cur_hp > 0`). Because GutsMan, FireMan, and AquaMan are kind-1 enemy objects ticking their executors every frame, **SP+ Speed ×1.25 reaches all 13 executors** (boss timers, animations, and decision cadence). Spawned attack objects (kind-3) tick at 1×.

## Function Table (All BM = RS + `0x0C`)

| RS | BM | C Name | Role | Deferred / Callback Callees |
|---|---|---|---|---|
| `0x080EDD2E` | `0x080EDD3A` | `RomGbaNaviMoveChipEnd` | Shared move executor (FireMan 7) | `BN4_CAN_MOVE`, `[r7+0x1C]`, `BN4_RESERVE_PANEL`, `080143CA`, `0800AB64`, `08012D9A`, `BN4_CHIP_ATTACK_END` |
| `0x080F0434` | `0x080F0440` | `RomGbaGutsManExecMove` | GutsMan state 7 move | Same + `BN4_ATTACK_END` |
| `0x080F050A` | `0x080F0516` | `RomGbaGutsManExecHammer` | GutsMan state 8 Hammer | `0800AFBC`, `0800AB88`, `080D0894`, `080CD7E2`, `BN4_ATTACK_END` |
| `0x080F05BA` | `0x080F05C6` | `RomGbaGutsManExecPunch` | GutsMan state 9 Punch | `0800AFBC`, `0800AB88`, `080CD7E2`, `080D0B9E`, `PlaySoundEffect` |
| `0x080F069A` | `0x080F06A6` | `RomGbaGutsManExecMachineGun` | GutsMan state 10 MachineGun | `0800AFBC`, `0800AB88`, `0800AB3E`, `080CE80E`, `PlaySoundEffect` |
| `0x080F1810` | `0x080F181C` | `RomGbaFireManExecFireArm` | FireMan state 8 FireArm | `080CC61A` (direct), `080F1B68`/`70`, `080D0D42`, `PlaySoundEffect` |
| `0x080F18F4` | `0x080F1900` | `RomGbaFireManExecFlameTower` | FireMan state 9 FlameTower | `0800AFBC`, `0800AB88`, `080CE49C`, `PlaySoundEffect` |
| `0x080F19D6` | `0x080F19E2` | `RomGbaFireManExecFireStorm` | FireMan state 10 FireStorm | `0800AFBC`, `0800AB88`, `080D02DA`, `BN4_ATTACK_END` |
| `0x080F1AAC` | `0x080F1AB8` | `RomGbaFireManExecSuperFlame` | FireMan state 11 SuperFlame | `0800AFBC`, `0800AB88`, `080D10B0`, `PlaySoundEffect` |
| `0x080F1B70` | `0x080F1B7C` | `RomGbaFireManPickPanelMask` | FireMan 2nd-shot panel picker | `08009EAC`, `08009FC4`, `GetPositiveSignedRNG` |
| `0x080F4434` | `0x080F4440` | `RomGbaAquaManExecMove` | AquaMan state 7 move | Same as GutsMan move (passes `[r7+0x16..17]`) |
| `0x080F450E` | `0x080F451A` | `RomGbaAquaManExecAquaShot` | AquaMan state 8 AquaShot | `0800AFBC`, `0800AB88`, `080D1420`, `0800ACA6`, `BN4_SPAWN_EFFECT` |
| `0x080F45EC` | `0x080F45F8` | `RomGbaAquaManExecWaterBomb` | AquaMan state 9 WaterBomb | `0800AFBC`, `BN4_FIND_PLAYER`, `080D1658`, `PlaySoundEffect` |
| `0x080F46A0` | `0x080F46AC` | `RomGbaAquaManExecPipe` | AquaMan state 10 Pipe | `080F4970` (direct), `080F48C8` (direct), `BN4_ATTACK_END` |
| `0x080F4970` | `0x080F497C` | `RomGbaAquaManCountPipes` | Pure leaf pipe counter | None (pure leaf) |
| `0x080F48C8` | `0x080F48D4` | `RomGbaAquaManTrySpawnPipe` | Pipe slot picker & spawner | `0800A1AE`, `08009EAC`, `080D1BF4` |
| `0x080CD7E2`..`0x080D1BF4` | `+0x0C` | 11 Spawners + `FireCompanionTell` | `BN4_SPAWN_3` / `BN4_SPAWN_1` wrappers | `BN4_SPAWN_3` / `BN4_SPAWN_1` callback |

- **Deferred (Spawned Objects' Per-Frame Updates):** Kind-3 types `0x03`, `0x09`, `0x0B`, `0x1A`, `0x1C`, `0x1E`, `0x1F`, `0x21`, `0x23`, `0x24`, `0x27` and FireMan companion update (`dat_080CC500`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_boss_attacks_rom.c` (NEW — 29 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep32b */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep32b` block, 25 symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep32b */` test block + ROM-byte table verification against `../roms/bn4_rs_us.gba`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep32b.md` (this file)

## Verification (Verified)

All four checks passed in WSL on `gemini/cprep32b`:
- `make modern-check` — `OK (143 files)`
- `make modern-test` — `ALL PASSED` (including ROM-byte comparison against `../roms/bn4_rs_us.gba` for `dat_080F1C24`, `dat_080F1C34`, `dat_080F4950`, `dat_080B73AC`, `dat_080B81AC`, `dat_080B84EC`)
- `make -B compare VERSION=rs` — `build/rs/bn4_rs.gba: OK` (`symbols: 1894`)
- `make -B compare VERSION=bm` — `build/bm/bn4_bm.gba: OK` (`symbols: 1894`)

## Immediate Next Steps

- Hook batch N23 can now hook `cprep32` + `cprep32b` together (GutsMan, FireMan, AquaMan full decision + attack/move executors + spawners).
