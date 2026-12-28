# Handoff: Gemini to Claude — cprep33j (NavShado & NavBlack)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep33j` (branched from `main` @ `ff23d56`).

## Goal & Current Status

- **Done (verified):** Round `cprep33j` — the final round of the boss Navi series (33a–33j) — ported both **NavShado** (`T1=0x3A`, IDs `0xDC..0xDD`) and **NavBlack** (`T1=0x3B`, IDs `0xDE..0xDF`) to ROM-traced EWRAM C99 in a new file `MMBN4-Decomp/decomp/src/modern/core_navi_dark_rom.c` (17 C functions total, covering both RS and BM via `BM_OFF(rs, isBlueMoon)` with `BM = RS + 0x0C`).
- **Acceptance checks:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass (verified before commit).

## Block Boundaries & `BN4_ENEMY_STATS` (`0x08011888`, stride 12)

| Navi | Enemy IDs | T1 | Block Range (RS) | Block Range (BM) | Next Routine (RS) |
|---|---|---|---|---|---|
| NavShado | `0xDC..0xDD` | `0x3A` | `0x080C6278..0x080C684F` | `0x080C6284..0x080C685B` | `0x080C6850` (`BN4_NAVBLACK`) |
| NavBlack | `0xDE..0xDF` | `0x3B` | `0x080C6850..0x080C6ED3` | `0x080C685C..0x080C6EDF` | `0x080C6ED4` (`sub_080C6ED4`) |

| ID | Variant | HP | T1 | Spr Cat / ID | Tier (`[actor+4]`) | Base Dmg | Palette (in Init) |
|---|---|---:|---:|---|---:|---:|---:|
| `0xDC` | NavShado V1 | 200 | `0x3A` | `8 / 0x11` | 0 | 100 | 2 |
| `0xDD` | NavShado V2/Ω | 300 | `0x3A` | `8 / 0x11` | 3 | 200 | 2 |
| `0xDE` | NavBlack V1 | 250 | `0x3B` | `8 / 0x14` | 0 | 100 | 2 |
| `0xDF` | NavBlack V2/Ω | 400 | `0x3B` | `8 / 0x14` | 3 | 200 | 2 |

- **Tier indexing:** Both Navis index their 2-entry tier tables by `[actor+4] >> 1` (`0` for tier `0`, `1` for tier `3`).
- **Spawn context (question):** Both have only 2 IDs (V1 and V2/Ω) and are dark-palette (`pal=2`) variants of NormalNavi (`spr 0x11`) and HealNavi (`spr 0x14`) with status bit `1<<23` set in Init, used as the generic DarkNavi enemies in UnderNet/story DarkNavi battles. (Did not search deep into encounter scripts per handoff instruction.)

## Key Decisions, ROM Quirks & Patch Check

- **`patch/src/` check (verified):** Scanned all `patch/src/common/*.asm` files; **zero** patch addresses land inside `0x080C6278..0x080C6ED3`.
- **ROM quirks preserved verbatim:**
  1. `NavShado_State9_Buster` (`sub_080C6642`): writes `state = 6, sub = 0` then immediately overwrites `anim = 7, timer = 10, state = 7, sub = 0`.
  2. `NavBlack_Decision` (`sub_080C6950` at `0x080C69A2`): calls `GetPositiveSignedRNG` and computes `(rng & 1) + 1` in `r0`, then overwrites `r0` with `ai[8]` and adds `r1` (`= 1`), so `ai[8]` always increments by `1` while still advancing the RNG state.
  3. `NavBlack_State10_Bomb` (`sub_080C6E0C` at `0x080C6E58`): calls `sub_0800AB88` and multiplies facing sign by `4` into `r0`, then overwrites `r0` with `[actor+0x34]` and adds `r1 << 16` (`+0x40000`), so bomb X offset is always `+0x40000` regardless of facing.
- **External callees outside the blocks (behind `RomGbaNaviDarkCbs`, not decompiled here):**
  - Shared Navi/generic helpers: `sub_080143FC`, `sub_08012496`, `sub_080129AC`, `sub_08012D62`, `sub_08012F96`, `sub_0800ACA6`, `sub_0800AB3E`, `sub_0800AB64`, `sub_0800AB88`, `sub_0800AFBC`, `sub_0800A192`, `sub_08012D9A`, `sub_080143CA`.
  - Cross-Navi helpers (from NormalNavi / HealNavi 2 / Melody): `sub_080B54B4` (held chip), `sub_080B552A` (normal panel pick), `sub_080B56A4` (blind panel pick), `sub_080B5770` (panel mask check), `sub_080BB8FC` (WideSword panel pick), `sub_080B9232` (`Melody_PickRandomEnemyPanel`).
  - External attack/FX spawners: `sub_080CD6E0` (charge/warning FX), `sub_080CD7E2` (sword collision region: `0x0705FF04` for StepSword, `0x0705FF06` for WideSword), `sub_080CE80E` (NavShado buster projectile), `sub_080D3A3C` (NavBlack bomb projectile), `sub_080E18EE` (`BN4_SPAWN_EFFECT`).

## Boss Navi Series Closure Summary (33a–33j)

All 22 boss/generic/dark Navi AIs from the `cprep33` survey are now ported to ROM-traced EWRAM C99 across dedicated files:
- **32 / 32b** (`core_navi_boss_rom.c`): GutsMan, FireMan, AquaMan.
- **33 / 33b** (`core_navi_boss_rom.c` / `core_navi_boss2_rom.c`): Roll, WindMan, SearchMan, ProtoMan, NumberMan.
- **33c / 33d** (`core_navi_boss2_rom.c` / `core_navi_boss3_rom.c`): WoodMan, MetalMan, JunkMan, TopMan, SparkMan.
- **33e / 33f / 33g / 33h** (`core_navi_boss4_rom.c` / `core_navi_boss5_rom.c` / `core_navi_boss6_rom.c` / `core_navi_bass_rom.c`): BurnerMan, ColdMan, VideoMan, KendoMan, LaserMan, ShadeMan, Bass.
- **33i** (`core_navi_generic_rom.c`, 27 fns): HealNavi (1), NormalNavi, HealNavi (2).
- **33j** (`core_navi_dark_rom.c`, 17 fns — 9 NavShado + 8 NavBlack vs ~16 planned): NavShado, NavBlack.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_dark_rom.c` (new, 17 C functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep33j */ ... /* end cprep33j */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended isolated `{ /* cprep33j: ... */ } /* cprep33j */` block with ROM-byte verification of all 9 per-tier tables)
- `MMBN4-Decomp/decomp/symbols/names.txt` (appended `# cprep33j`, 17 `GEMINI` entries)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep33j.md` (this file)

## Immediate Next Steps

- Merge `gemini/cprep33j` into `main` alongside `cprep48`, `cprep31f`, and `cprep33i`.
- Add `core_navi_dark_rom.c` to the PC port CMake list when wiring the DarkNavi hook batch.
