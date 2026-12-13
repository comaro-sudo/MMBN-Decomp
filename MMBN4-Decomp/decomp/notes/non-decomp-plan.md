# MMBN4: Violet Eclipse — Non-Decomp Plan & Open Owner Decisions

*Created: 2026-12-13 (Gemini, kept in `decomp/notes/` per [`AGENTS.md`](../../../AGENTS.md) §1 so Claude's `plan/` and `docs/` remain untouched). Summarizes all remaining non-decomp work across the `v1.0` `.bps` release, emulation-layer ports, post-1.0 patch QoL, Rust desktop/CI tooling, and future projects.*

---

## Track 1 — Owner Decisions (Unblocks `v1.0` Release & DSi Port)

1. **Patch & `.bps` licence** ([`docs/pending/patch-licence.md`](../../docs/pending/patch-licence.md)):
   - Ports are already **GPL-3.0** (`D-EL3`). Choose for `patch/` sources & `.bps` files:
     - **Option A:** `GPL-3.0-or-later` (one licence for the whole project)
     - **Option B:** `MIT` (permissive)
     - **Option C:** `CC0 1.0` (public-domain waiver, excluding Prof. 9's WoodMan fix & MIT notices)
   - Also specify: copyright holder name (handle, real name, or `"the Violet Eclipse authors"`), whether `docs/` follows the same licence, and `LICENSE` file placement.
2. **Version scheme** ([`docs/release-notes-template.md`](../../docs/release-notes-template.md)):
   - e.g., semantic (`v1.0.0`), simple (`v1.0`), or date-based (`2026-12-13`).
3. **Duo & Grand Prix Power in the Chip Library** ([`docs/pending/findings-2026-11-27.md`](../../docs/pending/findings-2026-11-27.md), [`docs/tests/library-flags.md`](../../docs/tests/library-flags.md)):
   - Leave out of the Library for `v1.0` (like original e-Reader chips; completion stars unaffected), or implement the 3-part Library patch (Mega slot 61 / Giga slot 6 + listing filter + star-count guard) before `v1.0`?
4. **Tier A leftovers & QoL** ([`docs/pending/tier-a-leftovers-and-qol.md`](../../docs/pending/tier-a-leftovers-and-qol.md)) — pick **include in 1.0**, **defer to post-1.0**, or **skip** for each:
   - **WP-A3:** Results screens & drops on scripted story / tournament gauntlet battles.
   - **WP-A5:** Hold/press `START` to fast-forward cutscenes & tournament bracket animations.
   - **WP-A6:** ToyRobo slide puzzle: 1 run instead of 3.
   - **Non-Soul boss rematches:** Roaming SP ghosts + SP+ sufficient for TopMan, ShadeMan, BurnMan, ColdMan, SparkMan, LaserMan, KendoMan, VideoMan, and Bass, or add dedicated lobby/fixed rematch NPCs?
5. **DSi / NDS port licence (`D-EL5`)** ([`plan/emulation-layer/06-milestones-and-risks.md`](../../plan/emulation-layer/06-milestones-and-risks.md)):
   - Contact Gericom regarding the GBARunner licence, or keep DSi on hold for now?

---

## Track 2 — Violet Eclipse `v1.0` Public `.bps` Release

Most of [`docs/release-checklist.md`](../../docs/release-checklist.md) is already complete (`--public` builds, original procedural chip art emblems, BPS copyright audit, 16/16 automated C1–C5 matrix, standalone mGBA 0.10.5 check, EN + ES player README drafts).

| Step | Task | Exit Gate |
|---:|---|---|
| 2.1 | Fill licence + version number into `docs/player-readme-draft.md`, `docs/player-readme-es-draft.md`, and `docs/release-notes-draft.md` (with refreshed SHA-1s) | Player docs & release notes finalized |
| 2.2 | **Full continuous human playthrough** of Red Sun and Blue Moon (new game → post-game, all 13 Souls, friendly matches, lobby & Duo rematches through SP+, completion stars) | Zero soft-locks or regressions |
| 2.3 | Final `python patch/tools/release.py` + `mmbn-bps-audit` / `mmbn-patcher verify` on clean US RS & BM ROMs | Both `.bps` + SHA-1s verified |
| 2.4 | Tag the `v1.0` release commit and publish the `.bps` bundle (RS + BM + EN/ES READMEs + SHA-1s) | Public `v1.0` shipped |

---

## Track 3 — Emulation-Layer Console & PC Ports (No Decomp Required)

All platforms share `ports/common/` (dual-screen PET with Status / Folder / NetMap / Custom tabs, live Frequency Tuner, touch input).

| Platform | Current State | Remaining Steps |
|---|---|---|
| **PC (Windows ARM64 & x64)** | Complete (`EL-0`..`PC-6`), release zips verified | Optional Linux/macOS builds; final QA during Track 2.2 playthrough; bundle GPL-3.0 `LICENSE` & `docs/ports-player-guide.md` |
| **Wii U (`.wuhb`)** | Complete (`WU-1`..`WU-6`), verified in Cemu ARM64 | **Gate G-WU:** run on real Wii U hardware, capture `bench.log` (verify 60 fps, VPAD touch, Pro Controller, Off-TV `ZR`, SD save flush) |
| **New 3DS (`.3dsx`)** | Compiles via Docker (`devkitpro/devkitarm`), verified in Azahar 2127.1 Vulkan | 1. **3DS-N1 GPU Top Screen** (`C3D_RenderTarget` + GX Morton-tiling DMA for `Fit 360×240` / `Full 400×240` / `1:1 240×160` + linear/nearest toggle).<br>2. Explicit SD save flush on `APTHOOK_ONSUSPEND` / `APTHOOK_ONSLEEP`.<br>3. **Gate G-3DS:** run on real New 3DS hardware (`bench.txt`, 804 MHz mode, bottom-screen PET touch, sleep/HOME resume). |
| **DSi / NDS** | Planned (`plan/emulation-layer/05-nds.md`) | Pending `D-EL5` (GBARunner licence), then bottom-screen PET frontend + real DSi hardware test |

---

## Track 4 — Violet Eclipse `v1.1+` Patch Content & QoL (Optional)

1. Chip Library integration for Duo & Grand Prix Power (if deferred past `v1.0`).
2. Tier A leftovers chosen for post-1.0 (`WP-A3`, `WP-A5`, `WP-A6`, optional non-Soul boss rematch NPCs).
3. Optional hand-drawn original pixel art upgrading the procedural `--public` Duo & Grand Prix Power emblems (`patch/tools/chipart_emblem.py`).

---

## Track 5 — End-User Tooling, CI & Multi-Game Infrastructure

1. **Violet Eclipse Desktop Launcher / Patcher GUI (`egui` or `iced`):**
   - One-click ROM drag-and-drop patching powered by `mmbn-patcher` + `mmbn-assets verify` (automatic US RS/BM SHA-1 check — replaces external `flips`).
   - Built-in save inspector & backup manager powered by `mmbn-save`.
   - NetBattle peer/lobby setup powered by `mmbn-net` once online play lands.
2. **GitHub Actions CI / Release Pipeline:**
   - Run `cargo test --workspace` on every push (zero ROMs required).
   - Build PC (Windows/Linux/macOS), Wii U `.wuhb`, and New 3DS `.3dsx` (via official devkitPro Docker images) automatically on release tags.
3. **Shared Root Tooling Migration** ([`AGENTS.md`](../../../AGENTS.md) §4):
   - When BN6 starts, promote `tools/`, `ext/`, and the Rust workspace (`decomp/tools/rust/`) to the repo root so all 6 games share one toolchain.

---

## Track 6 — Future Non-Decomp Projects

- **MMBN Principia Trilogy** ([`MMBN-Principia-Trilogy/README.md`](../../../MMBN-Principia-Trilogy/README.md)): Original fan-game/ports-only trilogy — deferred until after Violet Eclipse `v1.0` and the main collection work.
