# Gemini Session Log — 2026-12-13

Summary of work completed on `main` (`d371291..3196133`, **40 Gemini commits**, zero conflicts with Claude's Batch 8 worktrees).

---

## 1. Documentation Refresh & Owner `v1.0.0` Decisions

- **`d371291`**: Refreshed Gemini-owned living docs ([TODO.md](../../TODO.md), [decomp/README.md](../README.md), [decomp-plan.md](decomp-plan.md), [native-c-and-3ds-port-plan.md](native-c-and-3ds-port-plan.md)) to reflect `91.5%` decomp coverage (`1,079,068 / 1,179,456` B; `95.5%` excl. `code_10` audio tail), `1,612` verified symbols, and Rust Phase 1 (R1–R4).
- **`7bcdc48`**: Created [rust-tooling-plan.md](rust-tooling-plan.md) specifying Rust Phase 2 (R5–R10).
- **`3639aaa` → `7279cde`**: Created [non-decomp-plan.md](non-decomp-plan.md) and recorded the owner's settled `v1.0.0` decisions (2026-12-13):
  - **Licence:** `GPL-3.0-or-later`, copyright `comaro-sudo and contributors` (for `patch/`, `.bps`, and `docs/`).
  - **Version scheme:** SemVer (`v1.0.0`).
  - **Duo & Grand Prix Power:** Leave out of the Chip Library for `v1.0.0`.
  - **Tier A Leftovers / QoL:** Skip WP-A3 (story/gauntlet drops) and non-Soul lobby rematch NPCs; defer WP-A5 (`START` cutscene fast-forward) and WP-A6 (ToyRobo 3→1 runs) to `v1.1.0`.
  - **DSi / NDS Port (`D-EL5`):** On hold.

---

## 2. Rust Phase 2 Tooling (R5–R10 Complete)

All **12 workspace crates** (R1–R10) in `MMBN4-Decomp/decomp/tools/rust/` are pure-`std` zero-dependency Rust, release-built in `target/release/`, and passing **29/29 unit tests**:

| Commit | Track | Crate | Capabilities |
|---|---|---|---|
| `2c7c6a5` | R5 | `mmbn-analyze` | `coverage` (exact match with `coverage.py`: `1,079,068 / 1,179,456` = `91.5%`), `gaps`, `vdiff`, `survey` |
| `4a47e97` | R6 | `mmbn-disasm` | Pure-Rust ARMv4T Thumb-1 19-format decoder + RS/BM `.if VERSION_BM` merger |
| `b24d8a6` | R7 | `mmbn-patcher` | Pure-Rust BPS1 `create`/`apply`/`verify`/`info` + IEEE CRC32 |
| `853e4d6` | R8 | `mmbn-text` | GBA LZ77 `0x10` codec + u16 pointer-table MMBN text archive `extract`/`compile` |
| `15a4de8` | R9 | `mmbn-assets` | FIPS SHA-1 ROM verifier + GBA BGR555/4bpp BMP + TOML manifest unpacker |
| `724560f` | R10 | `mmbn-emit` | Schema-driven TOML → GNU `as` table emitter |

---

## 3. Native C99 Port: 30 New ROM-Traced Modules (`43/97` → `73/127`, `57.5%`)

Every module was directly translated from verified `0x08xxxxxx` Thumb routines in `decomp/asm/*.s`, checked for register/CPSR contracts with `mmbn-contract.exe`, exposed in [modern_api.h](../include/modern_api.h), tested on host in [test_modern.c](../tests/test_modern.c), logged in [modern-c-provenance.md](modern-c-provenance.md), and verified with:
- `make modern-check` (**127 files**, zero GBA hardware deps)
- `make modern-lib` (**127 modules**, `-Wall -Wextra -Werror`, C99 & C++ header checks)
- `make modern-test` (**ALL PASSED**)

| # | Commit | Module | ROM Scope | Highlights & Caller Count |
|---|---|---|---|---|
| 44 | `482559e` | `core_library_rom.c` | `0x080373A8..0x080374F0`, `0x08000D28` | `GetLibraryCount*`, `GetCompletionStars` (`0x80..0x02` mask) |
| 45 | `de24f29` | `core_folder_rom.c` | `0x0802EF88..0x0802F00C`, `0x08030698..0x080307D4` | Regular-chip rotation, `0xF00` pack backup/deduct, `DebugGiveAllChips`, UI commit |
| 46 | `f8a1e24` | `core_sram_save_rom.c` | `0x08048858..0x08048AC0` | Save checksum/magic, `0x1C`-byte `SystemBlock` + flag `0x1188` |
| 47 | `675b00a` | `core_toolkit_rom.c` | `0x080060CC..0x080061AC` | `InitToolkit`, `RelocateSaveBlock` (13 callers), `RebuildSavePointers` |
| 48 | `351d84e` | `core_battle_deck_rom.c` | `0x08007AE8..0x08007DC0` | `BattleInitDeck` + top-15 Giga reroll, `CountActorsInColRange`, `GetBackgroundOrMode` |
| 49 | `4d79f98` | `core_fade_rom.c` | `0x08005AFC..0x08005C70` | 2-channel `ScreenFade` (**368 callers**; 155/183 CPSR Z-flag on `IsBusy`) |
| 50 | `cfca7bd` | `core_camera_rom.c` | `0x08025FE0..0x08026094`, `0x080019A8..0x080019CE` | `BN4_CAMERA_SHAKE` (53 callers), `BN4_SHAKE_TABLE`, `BN4_APPEAR_BITS_*` |
| 51 | `8ad825e` | `core_battle_coll_rom.c` | `0x0800AFBC..0x0800B0F4` | `BattleCollSetCounter` (84 callers), timers, `BN4_ID_RAISE` (**110 callers**) |
| 52 | `69ca41c` | `core_battle_fx_rom.c` | `0x08014620..0x0801469E`, `0x0800C164` | `BattleJitterXZ` (26 callers), `RelDirMask`, `BN4_PAUSED_BLINK`, HP-bug drain |
| 53 | `1c954cd` | `core_battle_coord_rom.c` | `0x0800AB14..0x0800AB90` | `WorldToPanel`/`PanelToWorld` Q16.16, `SideFacingDir` (**762 callers**) |
| 54 | `392a102` | `core_knockback_rom.c` | `0x0800B148..0x0800B22F` | `PanelCanPushTarget{,Strict,Air}`, `BattleResolveKnockback` (**50% milestone**) |
| 55 | `19ceec1` | `core_soul_bonus_rom.c` | `0x0800C43C..0x0800C50E` | `BN4_FIND_PLAYER` (54 callers), Thunder/Metal/Aqua/Proto Soul chip bonuses |
| 56 | `7d69c88` | `core_battle_hp_rom.c` | `0x0800ABBA..0x0800AC98`, `0x080CDCE4` | `AddHP`, `SumHitSlots{,HolyPanel}` (ceil-half), `BN4_HIT_TAKEN` (22 callers) |
| 57 | `17b61b7` | `core_panel_grid_rom.c` | `0x08009A38..0x08009AC8`, `0x0800A3D8` | 8×5 panel grid `GetPtr` (105), `GetFlags` (92), `Snapshot` (**200+ callers**) |
| 58 | `52b9c8d` | `core_area_revert_rom.c` | `0x08009870..0x08009A37` | AreaGrab column steal timers, inward revert (6→4, 1→3), 90f blink |
| 59 | `aebacd5` | `core_panel_mut_rom.c` | `0x08009C4C..0x08009E36` | `BreakOrCrack`, `Poison`, `BN4_HIGHLIGHT_PANEL` (46), `SetType`/`Owner`, `AreaArm` |
| 60 | `c82cb9d` | `core_battle_pause_rom.c` | `0x080078AC..0x08007944` | `DrawCmdQueue`, `BN4_PAUSE_BYTE` (21 callers), START poll |
| 61 | `a534fce` | `core_chip_limit_rom.c` | `0x08008592..0x080086FC` | Mega/Giga battle limits (`0x02037BD8`) & queued-chip `0x0184` sanitizer |
| 62 | `a75e382` | `core_navi_pal_rom.c` | `0x0800BFD6..0x0800C078` | `KarmaToPaletteIndex`, `NaviGetBasePaletteIndex`, `BN4_AI_OF_SIDE` (**72 callers**) |
| 63 | `b32fab0` | `core_records_rom.c` | `0x080190D0..0x0801913E`, `0x08011878` | `BN4_GET_CHIP` (142), `BN4_ENEMY_RECORD` (11), folder codec (**157 callers**) |
| 64 | `09fda83` | `core_custom_unite_rom.c` | `0x0801EF4C..0x0801F030`, `0x0801FEE4..0x0802006C` | Custom slots, deck shift, dark-pool compact, `BN4_UNITE_CHECK` RS/BM/VE (**35 callers**) |
| 65 | `db4492a` | `core_side_tick_rom.c` | `0x08022D8A..0x08022F76`, `0x08014CC0` | `BN4_SIDE_RECORD` (33), `BN4_PLAYER_TICK`, `BN4_MARKING`, `BN4_HUD_PLUS_ICON` (**42 callers**) |
| 66 | `aa4e2ed` | `core_battle_action_rom.c` | `0x0800B950..0x0800B9B0`, `0x0800BFB6..0x0800BFD4`, `0x0800C9AC..0x0800CA60` | `BN4_SET_ACTION` (186), `QueueAction7` (60), `BN4_CHIP_ATTACK_END` (65), `BN4_ATTACK_END` (61), `BN4_NAVI_PALETTE` (**452 callers**) |
| 67 | `f75c717` | `core_panel_fx_rom.c` | `0x08009E38..0x08009F74` | `BN4_PANEL_BLINK_SET`, `BN4_ON_FLOOR` (28 Z-flag), `BN4_PANEL_PATTERN`, `BN4_PANEL_COUNT` (**85 callers**) |
| 68 | `26061c5` | `core_sound_rom.c` | `0x08000560..0x08000701` | `BN4_PLAY_SOUND` (872), `BN4_PLAY_MUSIC`, m4a `SoundQueue` API (**917 callers**) |
| 69 | `bc4be76` | `core_timefreeze_rom.c` | `0x08008B4C..0x0800911C` | Time-Freeze turn arbiter (`0x0203BF90`) & `BN4_SUPPORT_OBJECT_*` (**52 callers**) |
| 70 | `40dc29b` | `core_turn_transition_rom.c` | `0x08005490`, `0x08005792..0x08005828`, `0x0800B658..0x0800B7CC` | `BN4_FORM_TURN_START`, `HandQueueAdvance`, `BN4_START_BATTLE`, `BN4_OPEN_{FREE_,}BRACKET` |
| 71 | `d9481c8` | `core_field_hud_rom.c` | `0x08000DC2`, `0x08009240`, `0x08009556`, `0x08014B78` | `BN4_PANEL_FIELD_STEP`, 6-ch `BN4_PANEL_ANIMATE`, RS/BM `BN4_FACE_STEP`, `SaveGameClear` |
| 72 | `5be1735` | `core_battle_state_rom.c` | `0x08007A74..0x08007AE6`, `0x08007BE4..0x08007C68` | `BattleFlags` (+0x32), `BN4_STORY_BATTLE`, meta init, `BattleGetClock`, `SideCanAct` (**99 callers**) |
| 73 | `3196133` | `core_obj_hud_rom.c` | `0x080143A8..0x08014478`, `0x0801472C`, `0x08016A20` | `BN4_RESERVE_PANEL` (145), `Unreserve` (169), T1/T3 sprite step (227), `BN4_HP_LOW_STEP`, `BN4_FACE_GET` (**543 callers**) |

**Aggregate ROM call-site coverage added in this session:** **>4,100 direct `bl` call sites** traced into portable strict-C99!
