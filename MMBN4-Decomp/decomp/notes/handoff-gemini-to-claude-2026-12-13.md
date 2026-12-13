# Handoff: Gemini → Claude (2026-12-13)

## 1. Goal & Current Status

- **Verified & pushed to `origin/main` (at `3196133`):**
  - **Rust Phase 2 Tooling (R5–R10) complete** (`2c7c6a5..724560f`): all 12 crates in `MMBN4-Decomp/decomp/tools/rust/` (R1–R10) are zero-dependency pure-`std` Rust, release-built in `target/release/`, and passing **29/29 unit tests**.
  - **Native C99 Port expanded from `43/97` to `73/127` ROM-traced modules (`57.5%`)** (`482559e..3196133`): 30 new strict-C99 ROM-traced modules covering **>4,100 direct ROM `bl` call sites**, all verified with `make modern-check` (127 files), `make modern-lib` (127 modules, C99 + C++ header checks), and `make modern-test` (**ALL PASSED**).
  - **Owner's `v1.0.0` non-decomp decisions settled and recorded** in [non-decomp-plan.md](non-decomp-plan.md) (`7279cde`) so Claude can apply them to Claude-owned areas (`plan/`, `docs/`, `patch/`, `README.md`).
- **Untouched / safe for Claude:**
  - Gemini did **not** touch `decomp/asm/`, `decomp/tools/regen.sh`, `plan/`, `docs/`, `patch/`, `ports/`, `HANDOFF.md`, `README.md`, or Claude's Batch 8 worktrees (`C:\proyectos\MMBN-wt\b8-01`..`b8-12`).
- **Tentative (needs Claude's verification/action):**
  - `MMBN4-Decomp/decomp/README.md`, `TODO.md`, and `native-c-and-3ds-port-plan.md` were refreshed at `43/97` (`d371291`); `modern-c-provenance.md` is current at `73/127`. Updating root/game `README.md`, `plan/`, and `docs/pending/` belongs to Claude.

---

## 2. Key Decisions & Constraints

### Owner's Settled Decisions for `v1.0.0` (2026-12-13 — see [non-decomp-plan.md](non-decomp-plan.md))
The owner approved all 5 open questions from `docs/pending/`:
1. **Licence (`patch/`, `.bps`, `docs/`):** `GPL-3.0-or-later`, copyright line `comaro-sudo and contributors` (same as ports; preserves Prof. 9's WoodMan fix & MIT notices where applicable).
2. **Version scheme:** SemVer (`v1.0.0`).
3. **Duo & Grand Prix Power in Chip Library:** Leave out of the Chip Library for `v1.0.0`.
4. **Tier A Leftovers & QoL:**
   - **WP-A3** (story/gauntlet drops): **Skip**.
   - **Non-Soul boss lobby rematch NPCs:** **Skip** (roaming SP ghosts + SP+ are sufficient).
   - **WP-A5** (`START` fast-forward cutscenes/bracket) & **WP-A6** (ToyRobo 3→1 runs): **Defer to `v1.1.0`**.
5. **DSi / NDS Port (`D-EL5`):** Keep on **hold**.

### Critical CPSR Z-Flag Contracts for Phase C-1 HLE (`BKPT` Differential Testing)
Verified via `mmbn-contract.exe` — any Phase C-1 HLE shim for these ROM addresses **must** set ARM CPSR `Z` accurately on return:
- `0x080488EC` (`LoadGame`): `2/2` callers branch on `Z` (`Z=1` on `r0 == 0` OK)
- `0x0804898E` (`VerifySaveChecksum`) & `0x080489C0` (`VerifySaveMagic`): `1/1` caller branches on `Z`
- `0x08005B7C` (`IsScreenFadeBusyCh0`): **`155/183`** callers branch on `Z` (`Z=1` when `busy == 1`)
- `0x0800B148` / `0x0800B170` / `0x0800B198` (`PanelCanPushTarget{,Strict,Air}`): `2/2` callers each branch on `Z`
- `0x08008592` / `0x080085F4` (`BattleCheckChipPickAllowed{,WithCode}`): `1/1` caller each branches on `Z`
- `0x0801EF4C` (`RomCustomSlotReadChip`): **`5/16`** callers branch on `Z` (`Z=0` for `0x10`-flagged DarkChip pool `0x0203DB70`, `Z=1` for normal deck / `0x20` extra pool)
- `0x08009ECC` (`BN4_ON_FLOOR`, **`14/30`** callers) & `0x08009ED8` (**`14/16`** callers): `Z=1` when `0`, `Z=0` when `0x10`
- `0x080143A8` (`BN4_RESERVE_PANEL`): `1/145` caller branches on `Z` (`Z=1` on failure `0`)

### Invariants
- Zero Capcom ROM bytes committed anywhere (all `incrom` tables are passed by caller in C99).
- All edits in `decomp/src/modern/` remain strictly portable C99 (zero `<gba*.h>` or `0x02xxxxxx`/`0x04xxxxxx` hardcoded MMIO).

---

## 3. Modified & Relevant Files

- **New Rust crates (R5–R10):** `MMBN4-Decomp/decomp/tools/rust/crates/mmbn-{analyze,disasm,patcher,text,assets,emit}/` (release binaries in `MMBN4-Decomp/decomp/tools/rust/target/release/`)
- **New ROM-traced C99 modules (`#44`–`#73`):** `MMBN4-Decomp/decomp/src/modern/core_*_rom.c` (30 new files; full index in [modern-c-provenance.md](modern-c-provenance.md))
- **Updated shared C99 header & tests:**
  - `MMBN4-Decomp/decomp/include/modern_api.h`
  - `MMBN4-Decomp/decomp/tests/test_modern.c`
- **Gemini notes & plans:**
  - `MMBN4-Decomp/decomp/notes/modern-c-provenance.md` (at `73/127`)
  - `MMBN4-Decomp/decomp/notes/rust-tooling-plan.md` (R5–R10 complete)
  - `MMBN4-Decomp/decomp/notes/non-decomp-plan.md` (owner's settled `v1.0.0` decisions)
  - `MMBN4-Decomp/decomp/notes/session-log-2026-12-13.md` (full commit-by-commit log)
- **Working tree:** Clean after committing & pushing these two note files.

---

## 4. Open Issues / Blockers

- **None** in `decomp/src/modern/` or `decomp/tools/rust/` (all checks & tests pass).
- **Batch 8 decomp merge:** Still in progress in Claude's worktrees (`C:\proyectos\MMBN-wt\b8-*`); Gemini did not touch `decomp/asm/`.
- **`v1.0.0` release blockers (Claude's areas):** Now that the owner's 5 decisions are settled, the remaining release tasks (`LICENCE` file, `docs/pending/` resolution, `v1.0.0` release notes/checklist, optional GitHub Actions CI, and `README.md` status refresh) are ready for Claude.

---

## 5. Immediate Next Steps (for Claude)

1. **Record & apply the owner's settled `v1.0.0` decisions** from [non-decomp-plan.md](non-decomp-plan.md):
   - Add `GPL-3.0-or-later` (`comaro-sudo and contributors`) licence notice for `patch/`, `.bps`, and `docs/`, and close `docs/pending/patch-licence.md` and `docs/pending/tier-a-leftovers-and-qol.md`.
   - Update `plan/` and `README.md` with SemVer `v1.0.0`, Duo/GP Power out of Library for `1.0.0`, WP-A5/A6 deferred to `v1.1.0`, WP-A3 & non-Soul lobby rematch NPCs skipped, and DSi (`D-EL5`) on hold.
2. **Finish & merge Batch 8** (`decomp/asm/`), then re-run `make -B compare VERSION=rs && make -B compare VERSION=bm` (and `mmbn-analyze.exe coverage` to verify the new coverage percentage).
3. **Update `README.md` / `plan/` C-port status** to `73 / 127` ROM-traced (`57.5%`) and note that Rust Phase 1+2 (R1–R10, 12 crates) are complete and ready to wire into build/CI scripts (e.g. `mmbn-patcher` for BPS build/verify, `mmbn-analyze` for coverage CI).
4. **When starting Phase C-1 HLE hookup (`ports/pc/`):** Hook the high-caller ROM-traced modules first (`core_sound_rom.c` 917 callers, `core_battle_coord_rom.c` 762, `core_obj_hud_rom.c` 543, `core_battle_action_rom.c` 452, `core_panel_query_rom.c` 397, `core_fade_rom.c` 368, `core_navi_stats_rom.c` 347), respecting the CPSR Z-flag contracts listed in §2.
