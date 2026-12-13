# MMBN4 Decompilation Plan (Ordered Roadmap)

*Updated: 2026-12-13 (Gemini): **91.5% code ownership** (`1,079,068 / 1,179,456` bytes, `100,388` bytes `incrom` remaining — **95.5%** excluding `code_10`'s `49,992 B` audio tail); **63 byte-identical SDK C functions** across 16 files; **97 portable C99 modules** in `src/modern/` packaged as `libmmbn4_modern.a` + C/C++-verified `include/modern_api.h` (**43/97 verified ROM-traced**; see [`modern-c-provenance.md`](modern-c-provenance.md)); **1,612** verified symbols; **Rust R1–R4 tooling workspace** (`decomp/tools/rust/`, 6 crates; Phase 2 plan in [`rust-tooling-plan.md`](rust-tooling-plan.md)); RS & BM 100% byte-identical via `tools/regen.sh`.*

> **Provenance:** Only the **43/97** ROM-traced modules listed in [`modern-c-provenance.md`](modern-c-provenance.md) count toward Phase C-1 HLE hooks; the remaining **54/97** are port scaffolding until each function cites its ROM address and verified constants. See [`native-c-and-3ds-port-plan.md`](native-c-and-3ds-port-plan.md) for the C-port & native 3DS roadmap.

## Where the Remaining `100,388 B` of `incrom` Lives

| Bucket | Segments | Owned / Total | Remaining `incrom` | % of Remaining |
|---|---|---:|---:|---:|
| SDK / `m4a` / `code_10` tail | `code_10` | `44,074 / 90,384 B` | `46,310 B` | 46.1% |
| Scripts, map-init & cutscene data | `code_04`..`code_06` | `368,980 / 397,250 B` | `28,270 B` | 28.2% |
| Engine tables & pools | `code_00`..`code_03` | `307,194 / 323,520 B` | `16,326 B` | 16.3% |
| Battle / AI / chip tables | `code_07`..`code_09` | `358,416 / 367,890 B` | `9,474 B` | 9.4% |
| Boot / IRQ table | `crt0`, `intr_table` | `404 / 412 B` | `8 B` | <0.1% |

---

## Phase A — Finish Bytecode, Script & Table Disassembly (91.5% → ~95%+)

Goal: Eliminate nearly all opaque `incrom` inside `code_00`..`code_10` using verified, RS+BM-shared symbolic macros and data tables (zero new `.if VERSION_BM` blocks unless truly version-specific).

| Task | Scope | Target |
|---|---|---|
| **A1** | ~~**Finish initial batch:**~~ **DONE (2026-11-26):** Cycle guards + pointer/cutscene/map-script emitters. | Done |
| **A2** | ~~**Audit `code_10` tail (`0x08113CB6..0x08120000`, `50 KB`):**~~ **DONE (2026-11-26):** Confirmed `0x08113CB8..0x08120000` (`49,992 B`) is build timestamp + `m4a` audio data (stays `incrom` per no-ROM-data rule). | Done |
| **A3** | **Complete `code_04`–`code_06` script & data decoding:** Now **92.9%** combined (`code_04` **96.2%**, `code_04b` **92.6%**, `code_04c` **94.8%**, `code_04d` **89.4%**, `code_05` **91.5%**, `code_06` **93.8%**; `28,270 B` remaining). Batch 8 agents actively decoding remaining tables. | `code_04`..`code_06` (92.9% → 96%+) |
| **A4** | **Carve remaining `code_00`–`code_03` tables (`16.3 KB`):** Now **95.0%** combined (`code_00` **98.2%**, `code_01` **97.7%**, `code_02` **93.8%**, `code_03` **92.1%**). | `code_00`..`code_03` (95.0% → 98%+) |
| **A5** | **Carve remaining `code_07`–`code_09` tables (`9.5 KB`):** Now **97.4%** combined (`code_07` **97.5%**, `code_08` **97.4%**, `code_09` **97.4%**). | `code_07`..`code_09` (97.4% → 99%+) |
| **A6** | **Symbols & full-tree reproducibility:** `1,612` verified symbols in `symbols/names.txt`; `tools/regen.sh` rebuilds the entire RS/BM tree cleanly (`540102a` + `a78bf35`..`a9a4d33`). | Ongoing with Batch 8 |

---

## Phase B — Nintendo SDK & Library C Decompilation (`code_10` → 100% C)

Goal: Finish all third-party/SDK C libraries first — they are cleanly compiled with `pret/agbcc` / `old_agbcc` and give reusable headers/types for the rest of the game.

| Task | Scope | Target |
|---|---|---|
| **B1** | **Complete `m4a` C (`src/m4a_*.c`):** *(48 C funcs done — ~92% of all `m4a.c` bytes!: `m4a_api.c` [11: `m4aSoundInit`..`m4aMPlayFadeOut`], `m4a_body.c` [3], complete `m4a_cgb.c` [3: `CgbOscOff`, `CgbModVol`, `CgbSound`], `m4a_cmds.c` [9], `m4a_ctrl.c` [3], `m4a_freq.c` [1], `m4a_imminit.c` [2], `m4a_init.c` [9], `m4a_lfo.c` [2], `m4a_start.c` [1], `m4a_stop.c` [1], `m4a_xcmd.c` [2], `m4a_xwave.c` [1].)* Remaining: 7 tiny `old_agbcc` register-order quirks (`MPlayContinue`, `MPlayFadeOut`, `m4aMPlayFadeOutTemporarily`, `m4aMPlayFadeIn`, `m4aMPlayTempoControl`, `ClearModM`, `ply_memacc`); `MPlayMain`/`TrackStop`/`ply_note` are hand-written `m4a_1.s` asm. | `code_10` (~7 small funcs left) |
| **B2** | **GBA BIOS / libc / libgcc helpers (`code_10`):** *(All 9 GBA BIOS SWI wrappers matching C: `bios_swi.c` [8] + `bios_sound_bias.c` [1: SWI `0x2A` `SoundBias`], plus `agb_sram.c` [6/6].)* Remaining: runtime `libgcc` helpers (`__divsi3`/`_call_via_rX` stay asm). | `code_10` SDK complete |

---

## Phase C — Core Engine & Shared Headers (`code_00`–`code_03` → Matching C)

Goal: Establish canonical C headers (`include/gba.h`, `include/structs.h`, `include/toolkit.h`, `include/save.h`) and decompile core engine modules bottom-up (leaf functions → managers).

| Task | Scope | Target |
|---|---|---|
| **C1** | ~~**Core headers & Toolkit struct (`include/`):**~~ **DONE (2026-11-26):** `include/gba_types.h`, `include/gba_io.h`, `include/gamestate.h` (`MainState`, `JoypadState`, `GameState`, `ProgressState`), `include/toolkit.h` (all 39 `sl`/`r10` slots `+0x00..+0x98`), and `include/battle.h` (`BattleChipData`, `BattleNaviState`, `DoubleSoulId`, RNG). Verified with `_Static_assert` + `gcc`/`agbcc`/`old_agbcc`. | Shared C headers |
| **C2** | **Core utility & math (`code_00`):** *(In progress: `core_progress.c` [11], `core_input.c` [5], `core_lz77.c` [2], `core_oam_dma.c` [4], `core_sound_mgr.c` [5], `core_camera.c` [3], `core_fade.c` [3], `core_fixed_math.c` [5: Q16.16 mul/lerp, Manhattan, 8-way facing], verified by `make modern-check` + `make modern-test`.)* | `src/modern/core_*.c` |
| **C3** | **Overworld, flags, save & inventory (`code_01`–`code_02`):** *(In progress: `src/modern/core_save.c` [5 funcs], `src/modern/core_inventory.c` [9 funcs], `src/modern/core_folder.c` [3 funcs: `FolderValidate`, `FolderCanSetRegular`, `FolderShuffleDeck`], `src/modern/core_map.c` [4 funcs], verified by `make modern-test`.)* Remaining: full map tile/collision loader, overworld script VM. | `src/modern/core_*.c` |
| **C4** | **Menus, text & UI (`code_03`–`code_04`):** *(In progress: `src/modern/core_world.c` [4], `core_shop.c` [5], `core_subchips.c` [3], `core_chip_trader.c` [3], `core_navicust.c` [5], `core_navi_stats.c` [4], `core_mail.c` [4], `core_text_script.c` [3], `core_library.c` [4], all verified by `make modern-test`.)* Remaining: PET menu renderer/layout hooks. | `src/modern/core_*.c` |

---

## Phase D — Battle Engine & AI (`code_07`–`code_09` → Matching C)

Goal: Decompile the combat system, chip behaviors, Souls, and boss/virus AI.

| Task | Scope | Target |
|---|---|---|
| **D1** | **Battle core & Custom Screen (`code_07`):** *(In progress: `src/modern/core_battle_soul.c`, `src/modern/core_battle_score.c`, `src/modern/core_battle_grid.c`, `src/modern/core_battle_loop.c`, `src/modern/core_battle_turn.c` [4 funcs: Intro/Custom/Combat/Victory/Defeat coordinator + DoubleSoul 3-turn timer], `src/modern/core_custom_screen.c`, and `src/modern/core_emotion.c`, all verified by `make modern-test`.)* Remaining: full entity/projectile scheduler. | `src/modern/core_*.c` |
| **D2** | **Chip attacks & projectiles (`code_07`–`code_08`):** *(In progress: `src/modern/core_chips.c` [5 funcs] + `src/modern/core_projectiles.c` [3 funcs: `ProjectileSpawn`, `ProjectileStep`, `ProjectileCheckHit`], verified by `make modern-test`.)* Remaining: Standard, Mega, Giga, Dark, and P.A. attack state machines. | `src/modern/core_*.c` |
| **D3** | **Virus & Navi AI (`code_08`–`code_09`):** *(In progress: `core_enemy_ai.c` [5], `core_battle_rewards.c` [3], `core_status_effects.c` [4], `core_virus_ai.c` [4], `core_boss_patterns.c` [3: HP enrage phase, Bass Aura regen, counter-hit window], verified by `make modern-test`.)* Remaining: per-boss attack tables. | `src/modern/core_*.c` |

---

## Phase E — Verification, Portability & Violet Eclipse Integration

| Task | Scope | Target |
|---|---|---|
| **E1** | **100% matching RS & BM verification:** Both `make -B compare VERSION=rs` and `VERSION=bm` pass with 0 `incrom` code bytes left (currently **91.5%** total / **95.5%** excl. `code_10` audio tail). | 100% matching decomp |
| **E2** | **Non-matching / portable C build (`MODERN` target):** *(In progress: C/C++-verified `include/modern_api.h` + `make modern-check` [ARM7TDMI Thumb `-Wall -Wextra -Werror`] + `make modern-lib` [`build/modern/libmmbn4_modern.a`, **97 modules** of which **43/97** are verified ROM-traced] + `make modern-test` [ALL PASSED].)* Guard GBA-specific idioms so decompiled C compiles natively for PC / Wii U / 3DS / future ports. | Native C port readiness |

## Recommended Execution Order

1. **Immediate:** Finish **Batch 8** (`91.5%` → ~`93%+`) + land **Phase C-1** `BKPT` HLE hook harness & `--diff` runner (`mmbn-diff.exe`) in `ports/common/emu_mgba.c` for the first 5 proof-of-concept ROM-traced hooks.
2. **Short term:** Continue converting the remaining **54/97** scaffolding modules in `src/modern/` to ROM-traced C99 with verified `mmbn-contract.exe` register/CPSR contracts.
3. **Medium/long term:** Expand Phase C-2 through C-6 (core engine → battle → overworld/AI → pure-native cutover) and Native 3DS (`3DS-N1`..`3DS-N5`) per [`native-c-and-3ds-port-plan.md`](native-c-and-3ds-port-plan.md).
