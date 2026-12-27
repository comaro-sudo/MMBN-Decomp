# Handoff: Gemini to Claude — cprep29 (Duo 3: Attack Spawners, Sub-States, 4 Forms & Spawned Objects)

## Goal & Current Status

- **Branch:** `gemini/cprep29` (branched from `gemini/cprep36` @ `2a17138`, per `decomp/notes/handoff-claude-to-gemini-2026-12-27-cprep29.md`).
- **Correction to cprep28 handoff (V):** `DuoHandWait1` (`0x080C0E46`) checks **Duo's** `[actor+0x24] <= ([actor+0x26] >> 1)`, NOT MegaMan's. **WP-D6 (StatMAX) has zero interaction** with Duo's half-HP check.
- **Patch interactions (V):**
  - **WP-D2** (`DUO_DELETE_STATE_PTR` = `0x080C0500`) hooks `DuoDeletionState` (cprep26); no interaction with cprep29.
  - **WP-D3** (`wp_d3_duo_rematch.asm`, `b6 = 0x9F` disables auto tier raise in `BattleSpawnEnemy` `0x080067B4` / `0x0800B036` tier-raise check); no interaction with cprep29 functions.
  - **WP-D4** (Duo Soul) writes MegaMan's `[navi+0x24]`, not Duo's; no interaction.

## Duo's Four Forms — Verified ROM Proof (Answers Open Issues 1 & 2)

**Answer to Open Issue 1:** Form differences are **BOTH data AND code**:
1. **Enemy Record (`BN4_ENEMY_STATS` @ `0x08011888`, stride 12, identical in RS & BM):**
   | Form | Enemy ID | `[actor+4]` Tier | HP (`+0..1`) | Base Atk (`+10`) | Main Attack Dmg (Sweep/Meteor/Fist/Hand/Laser) | Barrage Dmg (`0x080C0924`) | Code Branches on Tier |
   |---|---|---|---|---|---|---|---|
   | **Duo V1** | `0xE0` | `0` | **2000** (`0x07D0`) | `50` | **100** (`0x0064`) | **50** (`0x0032`) | Standard FX/arm |
   | **Duo α** | `0xE1` | `1` | **2500** (`0x09C4`) | `100` | **200** (`0x00C8`) | **100** (`0x0064`) | Different pattern row in `dat_080C0720` |
   | **Duo β** | `0xE2` | `2` | **3000** (`0x0BB8`) | `150` | **300** (`0x012C`) | **150** (`0x0096`) | Different pattern row in `dat_080C0720` |
   | **Duo Ω** | `0xE3` | `3` | **3500** (`0x0DAC`) | `200` | **400** (`0x0190`) | **200** (`0x00C8`) | Explicit `tier == 3` branches: Meteor launch/return FX `+0x0A` (`0x0A014C`/`0x0A014D`), chest arm `0x1A33` vs `0x1A29`, plus `r4 = tier` passed to Meteor Knuckle (`0x080D941C`) and Barrage Wave (`0x080DAA6C`) |
2. **Answer to Open Issue 2 (Attack Choice per Form + ARM7TDMI Unaligned-LDR Quirk in `0x080C06B8`):**
   - All 4 forms share the same 6 attack types (no attack is hard-locked to α/β/Ω), **but** `DuoPatternShuffle` (`0x080C06B8`) selects different Barrage pattern sequences per `(phase, tier)` from `dat_080C0720`.
   - **Verified ROM Quirk:** `dat_080C0720` is padded to 4-byte rows (32 bytes), but `0x080C06B8` indexes it by `((phase << 2) + tier) * 3` and executes an unaligned `ldr r1, [r0]`, which on ARM7TDMI rotates the aligned word right by `(addr & 3) * 8` bits. `RomGbaDuoPatternShuffle` reproduces this exact rotation.

## Survey of Spawned Attack Objects (Answer to Open Issue 3)

Each attack has its **own** dedicated Type-3 object spawner and state table (not shared):
- **Small helpers ported in cprep29:**
  - `0x080CD6E0` (`BN4_ARM_SPAWN`, Type-3 `0x02`) & `0x080CD708` (`DuoArmDismiss`) — chest/shield arm `[duo+0x4C]`.
  - `0x080D9A70` (`DuoHandRetract`), `0x080D9A90` (`DuoHandReturnObj`), `0x080D9AB8` (`DuoHandSetAnim3`) — side/hand helper `[duo+0x70]`.
- **Larger projectile objects (surveyed, deferred to a future round):**
  - `0x080CD7E2` (BM `0x080CD7EE`): Giant Fist (Type-3 `0x03`, state table `0x080CD728`).
  - `0x080D941C` (BM `0x080D9428`): Meteor Knuckle (Type-3 `0x5E`, receives `r4 = tier`).
  - `0x080D9C20` (BM `0x080D9C2C`): Hand Strike (Type-3 `0x62`, receives `r4 = 1/0`).
  - `0x080D9E9A` (BM `0x080D9EA6`): Column Sweep (Type-3 `0x64`, receives `r4 = 0/1`).
  - `0x080DA3D2` (BM `0x080DA3DE`): Laser (Type-3 `0x66`, receives `r4 = idx & 1`).
  - `0x080DA83E` (BM `0x080DA84A`): Barrage Missile (Type-3 `0x68`, receives `r4 = row`).
  - `0x080DAA6C` (BM `0x080DAA78`): Barrage Wave (Type-3 `0x69`, receives `r4 = (dir << 8) | tier`).

## Ported Functions (24 ROM-Traced EWRAM-Only C Functions in `core_status_effects_rom.c`)

| RS Addr | BM Addr | C Function | Leaf? | Unhooked/Cb Callees |
|---|---|---|---|---|
| `0x080C06B8` | `0x080C06C4` | `RomGbaDuoPatternShuffle` | Leaf w/ 1 cb | `0x08000AAA` (`ShuffleByteList_PrimaryRNG`) |
| `0x080C07B0` | `0x080C07BC` | `RomGbaDuoSweepSpawn` | Leaf w/ 1 cb | `0x080D9E9A` |
| `0x080C07E0` | `0x080C07EC` | `RomGbaDuoSpawnFxOffset` | Leaf w/ 2 cbs | `0x0800AB3E`, `0x080E18EE` |
| `0x080C0804` | `0x080C0810` | `RomGbaDuoCrackFrontPanels` | Leaf w/ 3 cbs | `0x0800AB88`, `0x08009A86`, `0x08009AEC` |
| `0x080C0856` | `0x080C0862` | `RomGbaDuoBarrageFireStep` | Leaf w/ 5 cbs | `0x0800A17A`, `0x08000AAA`, `0x080DA83E`, `0x080DAA6C`, `0x080E18EE` |
| `0x080C0908` | `0x080C0914` | `RomGbaDuoBarrageParamInit` | Pure leaf | None |
| `0x080C0B08` | `0x080C0B14` | `RomGbaDuoMeteorInit` | Leaf w/ 4 cbs | `0x0800AB3E`, `0x080E18EE`, `0x08000560`, `0x08012DC0` |
| `0x080C0B5E` | `0x080C0B6A` | `RomGbaDuoMeteorSpawn` | Leaf w/ 2 cbs | `0x0800AB88`, `0x080D941C` |
| `0x080C0BB8` | `0x080C0BC4` | `RomGbaDuoMeteorFinish` | Leaf w/ 4 cbs | `0x0800AB3E`, `0x080E18EE`, `0x08012DC8`, `0x080032F0` |
| `0x080C0C3C` | `0x080C0C48` | `RomGbaDuoFistInit` | Leaf w/ 1 cb | `0x08000560` |
| `0x080C0C62` | `0x080C0C6E` | `RomGbaDuoFistStep` | Leaf w/ 7 cbs | `0x0800AB3E`, `0x080E18EE`, `0x0800AB88`, `0x080CD7E2`, `0x08009A86`, `0x08009AEC`, `0x0802608C` |
| `0x080C0D4E` | `0x080C0D5A` | `RomGbaDuoFistRecover` | Leaf w/ 3 cbs | `0x08002E56`, `0x0800AB3E`, `0x080E18EE` |
| `0x080C0DD4` | `0x080C0DE0` | `RomGbaDuoHandAim1` | Leaf w/ 3 cbs | `0x080C3024`, `0x08009DA0`, `0x080D9C20` |
| `0x080C0E78` | `0x080C0E84` | `RomGbaDuoHandAim2` | Leaf w/ 3 cbs | `0x080C3024`, `0x08009DA0`, `0x080D9C20` |
| `0x080C0F06` | `0x080C0F12` | `RomGbaDuoHandReturn` | Pure leaf | None (calls `RomGbaDuoHandReturnObj` + `RomGbaDuoRecoilStart`/`Step`) |
| `0x080C0F58` | `0x080C0F64` | `RomGbaDuoSweepAim1` | Leaf w/ 2 cbs | `0x08009DA0`, `0x080D9E9A` |
| `0x080C0F9E` | `0x080C0FAA` | `RomGbaDuoSweepAim2` | Leaf w/ 2 cbs | `0x08009DA0`, `0x080D9E9A` |
| `0x080C1018` | `0x080C1024` | `RomGbaDuoLaserInit` | Leaf w/ 1 cb | `0x08000AAA` |
| `0x080C1074` | `0x080C1080` | `RomGbaDuoLaserFireStep` | Leaf w/ 2 cbs | `0x08009DA0`, `0x080DA3D2` |
| `0x080CD6E0` | `0x080CD6EC` | `RomGbaDuoArmSpawn` | Leaf w/ 1 cb | `0x080032F0` (`BN4_SPAWN_3`) |
| `0x080CD708` | `0x080CD714` | `RomGbaDuoArmDismiss` | Pure leaf | None |
| `0x080D9A70` | `0x080D9A7C` | `RomGbaDuoHandRetract` | Pure leaf | None |
| `0x080D9A90` | `0x080D9A9C` | `RomGbaDuoHandReturnObj` | Pure leaf | None |
| `0x080D9AB8` | `0x080D9AC4` | `RomGbaDuoHandSetAnim3` | Pure leaf | None |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (+24 Duo 3 functions; zero new `.c` files, zero new cross-file C deps)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+24 prototypes + 12 callback typedefs)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+23 new symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep29 test block covering all 4 forms V1/α/β/Ω, unaligned LDR quirk, Omega FX/arm variants, Fist panel crack, Hand Aim/Return, Sweep, Laser, Barrage)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep29.md` (this file)

## Verification (Verified)

All four required checks passed on WSL (`Ubuntu-24.04`):
- `make modern-check`: **OK (140 files)**
- `make modern-test`: **ALL PASSED** (zero warnings with `-O2 -Wall -Wextra -Werror`)
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1816 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1816 symbols)

## Immediate Next Steps

- Ready for Claude review and hooking on `gemini/cprep29` (completing all three Duo rounds: cprep27, cprep28, cprep29).
- Deferred for a future round: the 7 larger spawned projectile objects (`0x080CD7E2`, `0x080D941C`, `0x080D9C20`, `0x080D9E9A`, `0x080DA3D2`, `0x080DA83E`, `0x080DAA6C`).
