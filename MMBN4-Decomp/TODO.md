# Violet Eclipse (MMBN4) TODO

Updated: 2026-12-27 by Gemini, after **99.1% decomp excluding the m4a audio tail (95.3% counting it; owner decision 2026-12-26: `1,124,528 / 1,179,456` B source; `code_00`/`code_07`/`code_09` at 100%; `54,928` B `incrom` left = `44,596` B m4a audio in `code_10` + `10,332` B non-m4a ROM assets; `1,612` verified symbols)**, **63 matching SDK C functions + 140 portable C99 modules in `libmmbn4_modern.a` (`cprep15` complete with WP-D6 research & NaviCust apply step)**, **563 ROM-traced HLE hooks live on `main` (N15 part 6, gate PASS 22/22, 2026-12-28)**, **WP-D6 `StatMAX` built on `main` (T2 Duo grant PASS)**, **RT-1 Rust build path done (merged after gate; `split` ~4× faster, `c_to_inc` 1.6×–3.6× faster; `MMBN_PY_TOOLS=1` fallback)**, and **PC / Wii U / New 3DS (`.3dsx` via Docker, verified in Azahar)** ports.
This file is Gemini's (see [`AGENTS.md`](../AGENTS.md)).

Handoffs:
- [`HANDOFF.md`](../HANDOFF.md), [`docs/handoff-violet-eclipse.md`](docs/handoff-violet-eclipse.md), & [`decomp/notes/handoff-claude-to-gemini-2026-12-25.md`](decomp/notes/handoff-claude-to-gemini-2026-12-25.md) (Claude);
- [`decomp/notes/handoff-gemini-to-claude-2026-12-13.md`](decomp/notes/handoff-gemini-to-claude-2026-12-13.md) & [`decomp/notes/session-log-2026-12-13.md`](decomp/notes/session-log-2026-12-13.md) (Gemini).

Decisions waiting for the owner: [`docs/pending/`](docs/pending/) (consolidated non-decomp plan & open questions: [`decomp/notes/non-decomp-plan.md`](decomp/notes/non-decomp-plan.md)). The patch packages and their test status: [`patch/README.md`](patch/README.md).

## Coordination

- **Gemini** owns `decomp/` and this file; Claude may also work in `decomp/`.
- **Claude** owns `plan/`, `docs/`, `patch/`, `ports/`, and both `README.md` files.
- New game folders (`MMBN6-Decomp/`, `MMBN5-Decomp/`, `MMBN3-Decomp/`, `MMBN2-Decomp/`, `MMBN1-Decomp/`, and the Principia Trilogy) are Claude's.
- Stage by explicit path, never `git add -A`. Never commit ROM bytes.
- [ ] **Push to GitHub:** `main` has local commits ahead of `origin/main` (Wildcard Chips, `E-1` save manager, `mmbn-qa`, Batch 9 `93.7%` merge & doc sync); awaiting owner confirmation to push.

## Done (through 2026-12-26)

| Area | What | Where |
|---|---|---|
| Decomp | RS and BM build byte-identical from one shared tree (DC-4; full rebuild via `tools/regen.sh` verified clean) + **DC-5 matching SDK C (`pret/agbcc` + `old_agbcc` + `arm-none-eabi-gcc`, 16 C files / 63 matching C functions)** + **portable C99 (`src/modern/`: 140 modules -> `libmmbn4_modern.a` + C/C++-verified `include/modern_api.h`; `cprep1`–`cprep15` complete including 96/96 cutscene VM, Custom Screen C1–C5, and NaviCust apply step; `make modern-check` + `make modern-lib` + `make modern-test` ALL PASSED)** + **563 ROM-traced HLE hooks live on `main` (N1–N15 part 6)** + **99.1% asm coverage excl. m4a audio (95.3% counting it; owner 2026-12-26; b12 confirmed `AGENTS.md` ceiling)** (`1,124,528 / 1,179,456` B source, `54,928` B `incrom` left = `44,596` B audio + `10,332` B non-m4a assets; `code_00`/`code_07`/`code_09` at 100%) + **`1,612` verified symbols**; ordered roadmap in [`decomp/notes/decomp-plan.md`](decomp/notes/decomp-plan.md) & [`decomp/notes/native-c-and-3ds-port-plan.md`](decomp/notes/native-c-and-3ds-port-plan.md) | `540102a`, `09e89a6`, `e036d70`, `9ad6696` |
| Rust Tooling (R1–R10 + RT-1 + R-3/R-4/E-1) | Pure-`std` Cargo workspace in `decomp/tools/rust/`: `mmbn-save` (`E-1` save manager + PC auto-backup + PET Saves menu), `mmbn-qa` (**now the main smoke-test tool**; `smoke.py` delegates to it), `mmbn-build`, `mmbn-bps-audit`, `mmbn-contract`, `mmbn-split` (**RT-1 done, merged after gate**: `make` uses Rust `split` ~4× faster & `c_to_inc` 1.6×–3.6× faster, `MMBN_PY_TOOLS=1` fallback), `mmbn-diff`, `mmbn-net` + `mmbn_net.h`, `mmbn-analyze`, `mmbn-disasm`, `mmbn-patcher`, `mmbn-text`, `mmbn-assets`, `mmbn-emit` (**new emitters written in Rust first as `mmbn-emit` subcommands, owner 2026-12-26**; existing Python emitters stay behind `MMBN_PY_TOOLS=1` until RT-2; [`decomp/notes/rust-tooling-plan.md`](decomp/notes/rust-tooling-plan.md)) | `2c7c6a5`..`724560f`, `2d856a0`, `88bf3bc`, `1c6db7b` |
| Ports (PC / EL-0..PC-6) | **EL-0 through PC-6 complete**: shared `ports/common/` (`gba_mem.h`, `emu_backend.h`, `emu_mgba.c` with idle-loop detection, `game.c` for **both RS & BM** + ROM map names, `ui_draw.h`, `pet_model.c` with live ROM chip ATK/element, `pet_ui.c` with **Status / Folder / NetMap / Custom tabs**, live Tuner write, touch input injection, `bench.c`) + SDL3 PC frontend (`ui_draw_sdl3.c`, `config.c` `mmbn4.ini` remappable keys, `F2` Off-TV single-window mode, `--bench`, `--pet-tab`, `package_pc.py`); **ARM64 & x64 builds + release zips verified** | `c934453`, `8094af4`, `288d986`, `27b37ef` |
| Ports (Wii U / WU-1..6) | **WU-1 through WU-6 built & verified in Cemu ARM64**: static big-endian PPC `libmgba.a` (`MINIMAL_CORE=1`) + `build/wiiu/mmbn4.wuhb` (1.1 MB) via `python3 ports/wiiu/build_wiiu.py`; **dual-screen TV (6× centered) + GamePad touch PET (`ui_draw_sdl2.c` + calibrated VPAD touch + `ZR` Off-TV) + Pro Controller (`KPAD`) + original Violet Eclipse icon/TV/DRC splash art**; verified booting `bn4_rs_overhaul.gba` (`AGB-B4WE`) + 600-frame `bench.log` in Cemu | `07232d6`, `7fe5a68`, `d5625d0`, `a3f14ed` |
| Ports (New 3DS / 3DS-1..3) | **New 3DS port (`ports/3ds/`) built & verified in Azahar 2127.1 Vulkan**: `build/3ds/mmbn4.3dsx` compiled via Docker (`devkitpro/devkitarm:latest`), `citro2d` bottom-screen PET + touchscreen (`ui_draw_c2d.c`), 804 MHz speedup, top-screen GBA blit, `L+R` / `bench.txt` benchmark | `e01a011` |
| Patch: economy & drops | WP-A1 WoodMan fix; WP-A2 Zenny × 1.5; **WP-A3 key-item/upgrade shop prices at 40% (Option 2, 34 slots + existing-save `SaveLoad` sync hook)**; WP-D2 random RS/BM drops; WP-D3 Bass gives both chips | PASS in-game (`4de9524`, `patch-test-results-6.md`) |
| Patch: Souls & Duo Soul | All 12 + **13th Duo Soul** (unite, MetalSoul sprite + custom Duo palette, Air/Float + B+Left Reflect passive, clean emotion window, MetalSoul icon); completion star needs 12; **3-page Status screen (L/R)**; Black Earth gate keeps 6 (owner, no patch); `FC 0C` grant-Soul command | PASS in-game (`4c71998`, `31261d5`, `patch-test-results-6.md`) |
| Patch: tournaments & friendly matches | WP-B1 canon pairs (AquaMan, Roll, ProtoMan) & deterministic bracket; Free Tournament fields all 12 Soul Navis (36 secret chips); **9 friendly tournament matches** (3 per venue, `FC 0E`, round-gated, retry on loss, win grants Soul & hides NPC, `b4 = 0x3D` results fix, Higsby & Sal lazy LZ77 sprite load) | PASS in-game (`bac8ce9`, `c9d36cf`, `9ab3301`, `a6cf221`) |
| Patch: lobby, Duo & SP+ | 9 operators in Higsby's + 2 on street + debris-pile trash can (`list[7] 0x4A` -> `WtrGodComp1`); **lobby rematches climb V1 → V2 → V3 → SP → SP+** (`b4 = 0x3D`); **Duo rematches** in Meteor Comp 1 (`list[7] 0x07` crest, `FC 0D`) with **S-rank climb V1 → α → β → Ω → SP+** (`0x08007692`); **Duo story/rematch grant** (`dat_080C04F8[2]`, Duo Soul + Duo D; obsolete `wp_d2_duo_chip_reward.asm` retired); **SP+ difficulty** (4,095 HP, ATK ×1.5, Speed ×1.25, 80/20 15,000Z / 50 BF reward); battle-exit marker clear | PASS in-game (`76383e4`, `f8da808`, `532543d`, `acf65ad`, `a6cf221`) |
| Patch: chips, MD & QoL | Z-Saver BMD (Undernet 1); **Grand Prix Power BMD (ACDC Area 2, PASS in-game)**; Duo & GP Power chip names/descriptions (TextPet + e-Reader threshold `0x1000`, PASS in-game); **original `--public` chip art emblems** (`patch/tools/chipart_emblem.py`, verified in-game RS & BM); Frequency Tuner (WP-B2, soft-lock fixed `f90e7de`); GMD follows Tuner (WP-B4); **Waiting Room Guard A** (`1 <= r6 <= 7`, WP-B6); NPC lists in free space; **on-demand LZ77 sprite decompression** (`wp_d0_sprite_lazy.asm` for Higsby `0x08` & Sal `0x2C`, PASS in-game); 2 verified `code_00` veneer pools (`sub_0800A144`, `sub_08001784`) | PASS in-game (`71d149e`, `f90e7de`, `55edb4f`, `patch-test-results-6.md`) |
| RE | Save, flags, Souls, shops, Mystery Data, encounters, tournaments, free space, every save slot, veneers, props, BattleModeFlags, Duo rank, chip keys, Chip Trader pools, NaviCust programs, panel types, songs | `docs/re/`, `decomp/notes/` |

## Order of the remaining work

Owner decisions marked ⚠ come first.

| # | Task | Depends on / notes |
|---|---|---|
| 1 | **Finalize `v1.0.0` release docs & checks (Claude):** `GPL-3.0-or-later` `LICENSE` bundled (`5cbd314`) & decisions applied (`c00e89e`); finish remaining Wildcard Chips checks (pack screen, Folder Edit, re-saving in original ROM) and final release zip | Owner decisions settled 2026-12-13 ([`decomp/notes/non-decomp-plan.md`](decomp/notes/non-decomp-plan.md)) |
| 2 | **Full-playthrough testing (human/long-run)** on the PC port (RS & BM) + credits | Automated C1–C5 matrix & `--public` release checks PASS; full continuous playthrough still to run |
| 3 | **Ports:** Real Wii U `bench.log` (Gate G-WU) → real New 3DS hardware test (`.3dsx` already compiles via Docker & runs in Azahar) → GPU top-screen 3DS (`3DS-N1`) → DSi | **PC (ARM64+x64), Wii U (Cemu), and New 3DS (Docker + Azahar) built & verified**; hardware confirmed (**Wii U, New 3DS, DSi**); **GPL-3.0 OK** (`D-EL1`/`D-EL3`). ⚠ Only `D-EL5` (GBARunner licence for DSi/NDS) remains (on hold) |
| 4 | **Decomp & Native C Port ([`decomp-plan.md`](decomp/notes/decomp-plan.md), [`native-c-and-3ds-port-plan.md`](decomp/notes/native-c-and-3ds-port-plan.md)):** cprep61 (Gemini) + the HLE hook list in **Ports and functional C** below (Claude) | **99.1% asm coverage excl. m4a audio (95.3% counting it; owner 2026-12-26)**, **`1,612` symbols**, **63 matching SDK C + 140 portable C99 modules**, **588 HLE hooks live on `main`**, **RT-1 Rust build path done** (`split` ~4×, `c_to_inc` 1.6×–3.6× faster), RS & BM byte-identical |
| 5 | **The collection:** BN6, BN5, BN3, BN2, BN1 decomps (easiest first; owner 2026-11-29) → the MMBN Principia Trilogy (ports only) | After BN4 (`MMBN6-Decomp/plan/README.md`) |

## Ports and functional C (Claude, updated 2026-12-28)

Hooks: 591 rows on `main`. Log: [`docs/tests/hle-n15.md`](docs/tests/hle-n15.md).

- [x] **N15 part 6** (`53a38c5`): `ClearEventFlagHL`, `OamAffinePoolFree`, `SpriteObj_FreeAffine`, `ObjectKind5_Delete`, and the `PlaySoundEffect` / `SoundQueue_*` wrappers. 563 rows; gate PASS 22/22.
- [x] **N15 parts 7–9** (gate PASS 22/22, 2026-12-29; 572 rows): fades (`PaletteEffect_Stop`, `ScreenFadeStopChannel`, `ScreenFadeStartCh0`), deletes (`ObjectKind0/2_Delete`, `ObjectDeleteKindsByMask`), `ObjectKind2_Spawn`, `NpcSpawnEntry`, `NpcSpawnList`; plus Gemini's cprep62–65 merged.
- [x] **N15 part 10** (gate PASS 22/22, 2026-12-29; 588 rows): cutscene ops 1E/1F/22/23/55, `NpcClearList`, `MapSpawnNPCs`, `PaletteEffect_Set`, four TileAnim handlers, `TileAnim_Start/Stop/StartList/UpdateAll`.
- [x] **N15 part 11** (gate PASS 22/22, 2026-12-29; 591 rows): `TileAnimHandler_ComposeTiles`, `ObjectKind0_Spawn`, `Object_SpawnList`; `TileAnim_Start`/`UpdateAll` restore r8, sb, ip.
- [ ] **Next hooks (part 12+):** a per-call probe log, then `ZeroFillByEightWords` / `CopyByEightWords` and `OpenCustomDialogue` / `0x0805393C`; the patch-map handler (map redraw `0x0802650C`); cprep63's preset-folder C; cprep64's save-stats rebuild; cprep65's Mod Card handlers; then the C from cprep66–90 (`plan/decomp/09-cprep-queue.md` says what each unblocks).
- [ ] **Scene requests and warp** `0x080054EE`–`0x08005710`. Needs part 7's fades plus `0x08001CB4` and the teardown hooks.
- [x] **Gemini's cprep66–113 merged** (`claude/merge10`, `claude/merge11`, 2026-12-29). Still out: cprep61, cov100-b.
- [ ] **DarkHoleCleanse:** hook it once Gemini returns **cprep61**, which makes the last step match `SetPanelType`.
- [ ] **Cutscene frame stepper:** hook it after its 103 op handlers are hooked.
- [ ] ⚠ **N17 (blocked, owner decision):** its runners call `PlaySoundEffect` and ROM state handlers mid-game, so it needs a re-entrant ROM call in the emulator layer.
- [ ] **Port hardware:** a real Wii U `bench.log` (G-WU), then a New 3DS hardware test, the 3DS GPU top screen (`3DS-N1`), and a first-run rebuild on a real x64 PC.

## Coverage to 100% (owner, 2026-12-28)

- [ ] **cov100-a (Gemini):** inventory of every `incrom` range, plain tables as source, and the build-time extract pipeline (`mmbn-assets extract`, round-trip check). Plan: [`plan/decomp/10-coverage-100.md`](plan/decomp/10-coverage-100.md); D-100a..d settled (100% = 0 opaque bytes, nothing extracted committed).
- [ ] Later rounds: the m4a audio tail (44.6 KB), the graphics, the text and unknown blobs, then the three-column coverage report.

## Definitive ROM work (Claude, updated 2026-12-28)

- [x] WP-D5; WP-D6 `StatMAX` (T2 Duo grant PASS); WP-D7 Custom3 (T3 PASS after the DarkChip fix).
- [ ] **Full continuous playthrough** (C1–C5) on the PC port, RS and BM, plus the credits. Then fix what it finds.
- [ ] **v1.0.0 release:** finish the Wildcard Chips checks (pack screen, Folder Edit, re-saving in the original ROM) and the hand tests; fill in the release date, commit and SHA-1s; build with `patch/tools/release.py` and `package_pc.py`; tag.
- [ ] **v1.1.0 (deferred by the owner):** WP-A5 (START fast-forward), WP-A6 (ToyRobo runs 3 → 1).

## Owner decisions (settled 2026-12-13 & 2026-12-26)

- [x] **Headline coverage & Rust-first emitters (2026-12-26):** Headline coverage is **99.1% excluding the m4a audio tail** (with **95.3%** quoted as "counting the audio"); new asm emitters are written in **Rust first** as `mmbn-emit` subcommands in `decomp/tools/rust/` (existing Python emitters remain behind `MMBN_PY_TOOLS=1` until RT-2).

- [x] **Patch & `.bps` licence (2026-12-13):** `GPL-3.0-or-later` (same as ports), copyright `comaro-sudo and contributors`, same licence for `docs/`.
- [x] **Version scheme (2026-12-13):** Semantic Versioning (`v1.0.0`, `v1.0.1`, `v1.1.0`).
- [x] **Duo & GP Power in Library (2026-12-13):** Leave out for `v1.0.0` (defer/skip).
- [x] **Tier A leftovers & QoL (2026-12-13):** Skip WP-A3 & non-Soul lobby rematch NPCs; defer WP-A5 (`START` cutscene skip) & WP-A6 (ToyRobo 1 run) to `v1.1.0`.
- [x] **DSi / NDS (`D-EL5`, 2026-12-13):** Hold DSi for now; focus on `v1.0.0` + PC, Wii U, and New 3DS hardware verification.
- *(Earlier decisions: RS/BM = **Option C** two complete patches; hardware `D-EL1` = Wii U, New 3DS, DSi; ports licence `D-EL3` = GPL-3.0 OK; public chip art = **Option A** original emblems; collection order = BN4 → BN6 → BN5 → BN3 → BN2 → BN1; Principia Trilogy = later.)*

## Before committing

- [ ] `git diff --check`; both forced byte-match builds (`make -B compare VERSION=rs` and `VERSION=bm`); `make modern-check && make modern-lib && make modern-test` (modern C); `python patch/build.py --check` (patch); coverage when the asm changes.
