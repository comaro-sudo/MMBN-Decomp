# Handoff: Claude, Violet Eclipse patch, ports and docs (updated 2026-12-14; see the update below the title)

## Update 2026-12-14

This section is newer than everything below it. Below it is the 2026-11-27 handoff, kept as **history**: where it disagrees with this section (marked *superseded* in places), this section wins. Verify ids with `git log`.

**What changed since 2026-11-27**

- **Decomp:** **99.1%** excluding the m4a audio tail (95.3% counting it) after batch 11 (Gemini, merged 2026-12-26 in `b2a6186`; batch 10 `efa50a3`, full `regen.sh` proof 2026-12-25), fully reproducible (re-baselined at 93.3% in `b4b73f0`; Claude-to-Gemini handoff `0685186`, `decomp/notes/`). Only the 63 functions in `decomp/src/*.c` are matching decompilation; `decomp/src/modern/` is portable C (85 of 139 modules traced to ROM routines, `decomp/notes/modern-c-provenance.md`, 2026-12-26).
- **Rust tools:** `plan/rust-tools-port.md`. `mmbn-regen` (R-1) is the default in `regen.sh` (`MMBN_PY_TOOLS=1` returns to Python); `mmbn-qa` (R-4, `1c6db7b`) is the default behind `smoke.py`. `mmbn-build` (R-3, `88bf3bc`) gives identical output but is **not faster**, so Python `patch/build.py` stays the main build. Byte-identity proofs are in `docs/tests/rust-port-*.md`.
- **v1.0.0 owner decisions (`c00e89e`, 2026-12-13):** licence **GPL-3.0-or-later** ("comaro-sudo and contributors", `patch/LICENSE`, bundled in the release zip by `patch/tools/release.py`, `5cbd314`); **SemVer**, first release v1.0.0; **Duo and Grand Prix Power stay out of the Chip Library**; **WP-A3** (story/gauntlet drops) and **non-Soul lobby rematch NPCs skipped**; **WP-A5** (START fast-forward) and **WP-A6** (ToyRobo 3 runs to 1) **deferred to v1.1.0**; **DSi/NDS port (`D-EL5`) on hold**. Details: `docs/pending/tier-a-leftovers-and-qol.md`, `docs/pending/patch-licence.md`.
- **PC port:** E-1 save manager (`2d856a0`: auto-backup at boot, last 10; F3 / Saves menu; `mmbn-save` import/export of `.sav`, `.sps`; Legacy Collection unsupported), E-2 first-run ROM setup and Setup menus (`02f26fa`: SHA-1 check, BPS applier in C, settings, controls remapping, version choice, update link), cached-ROM refresh on a new `.bps` and the x64 build (`cd2c755`). Tests: `docs/tests/pc-e1-save-manager.md`, `pc-e2-launcher-settings.md`, `pc-cache-refresh.md`, `pc-x64-build.md`. Player-facing text: `docs/ports-player-guide.md`.
- **Playthrough checklist:** `docs/tests/v1.0.0-playthrough-checklist.md` (`f481272`), linked from `docs/release-checklist.md` §3.

**Remaining blockers for v1.0.0** (`docs/release-checklist.md`)

1. A full continuous human playthrough of RS and BM on the PC port, using the checklist above (the public build, not the private-art one).
2. Release date, release commit and the final patched SHA-1s in the release notes; then tag `v1.0.0`.
3. Hand tests that cannot be automated: the PC native file dialog and gamepad button capture (and the update link, Saves menu clicks, a restore across a real restart).
4. ~~Patches inside the packaged PC zip~~: verified 2026-12-26 (`docs/release-checklist.md` §4b); rebuild the zips from the release commit. The same day the release was rebuilt after WP-D5: SHA-1s in the checklist and release notes agree, `bps_audit.py` finds 0 copied runs, Flips apply matches.

Still open from before: a real Wii U `bench.log`, devkitPro `3ds-dev` for the 3DS build, the first-run rebuild on a real x64 PC.

**Next steps (replaces the list below):** run the playthrough; fix what it finds; fill in release date, commit and SHA-1s; do the hand tests; build the release with `patch/tools/release.py` and `package_pc.py`; tag.

---

## History: handoff of 2026-11-27 (superseded where it differs from the above)

Claude's handoff for `patch/`, `ports/`, `plan/` and `docs/`. Paths are inside `MMBN4-Decomp/` unless they start with `/`. Read with it:
- `TODO.md` (Gemini's tracker, the ordered backlog);
- `patch/README.md` (every package and its test status);
- `decomp/notes/handoff-2026-11-26-gemini-decomp.md` (the decomp).

## Goal & Current Status

**Goal:** *Mega Man Battle Network 4: Violet Eclipse* (`plan/DEFINITIVE-EDITION.md`; the owner confirmed the name on 2026-11-25): every Soul, chip and boss in one save. First as a ROM patch (`patch/`), then on the ports.

**Repo:** `main` = `origin/main`. Verified 2026-11-27 by Claude:
- `python patch/build.py` and `--check` PASS for both versions;
- the decomp `make -B compare` is OK for both RS and BM.

**Ownership:** from 2026-11-23 to Friday 2026-11-27, Gemini led and could edit `patch/` and `docs/` (`AGENTS.md` §1). **After Friday, the normal tables apply again:** Claude owns `patch/`, `docs/`, `plan/`, `ports/`; Gemini owns `decomp/` and `TODO.md`.

**Patch (Phase 1):** every package PASSes in-game (`patch/README.md`, `decomp/notes/patch-test-results-6.md`). The automated C1–C5 matrix is 16/16 on RS and BM (`patch-test-results-7-c1-c5.md`). What's in it:
- **Economy:** WoodMan fix; battle Zenny ×1.5; key-item and upgrade prices at 40% (option 2), with existing saves synced on load; random RS/BM drops; Bass gives both chips.
- **Souls:** all 12 + the **Duo Soul**: unite, MetalSoul sprite with a Duo palette, AirShoes/FloatShoes + Reflect passive, a 3-page status screen. The completion star needs 12.
- **Tournaments:** fixed canon pairs; the Free Tournament fields all 12 Soul Navis; **9 friendly matches** (`FC 0E`).
- **Rematches:** a lobby with 11 operators and the trash can to JunkMan, climbing V1 → V2 → V3 → SP → **SP+**. **Duo rematches** in Meteor Comp 1 climb V1 → α → β → Ω → SP+ on S ranks. The Duo story/rematch grant gives the Duo Soul and Duo D.
- **SP+:** 4,095 HP, ATK ×1.5, speed ×1.25, reward 80% 15,000Z base (22,500Z paid, with the WP-A2 ×1.5 battle-Zenny bonus) / 20% 50 BugFrags.
- **Chips & Mystery Data:**
  - Z-Saver and GP Power Blue Mystery Data;
  - Duo and GP Power names and descriptions, plus local chip art (`--public` leaves it out);
  - the Frequency Tuner, and GMDs that follow it.
- **Safety & infrastructure:** the Waiting Room slot guard; lazy LZ77 NPC sprites; the battle-exit clear.

**Ports:**
- **PC:** EL-0 to PC-6 done (`ports/common/`, the SDL3 frontend, ARM64 + x64 zips). *Superseded: E-1, E-2, cache refresh and x64 verification came after, see the update above.*
- **Wii U:** WU-1 to WU-6 verified in Cemu.
- **New 3DS:** source written (`ports/3ds/`); not compiled yet (needs devkitPro `3ds-dev`).

**Owner decisions recorded since 2026-11-24:**
- RS/BM = **Option C**: two complete patches, RS and BM;
- hardware `D-EL1` = Wii U, New 3DS, DSi;
- ports licence `D-EL3` = GPL-3.0 (the patch is GPL-3.0-or-later since 2026-12-13);
- Principia Trilogy later;
- Tier A leftovers saved for later (`docs/pending/tier-a-leftovers-and-qol.md`).

## Key Decisions & Constraints

- **Owner decisions:** `docs/pending/*.md` (latest: `owner-decisions-2026-11-24.md`), `docs/completion/*.md`, `plan/00-decisions-and-feasibility.md`.
- **Patch conventions:** see `decomp/notes/handoff-claude-to-gemini-2026-11-23.md`.
  - No ROM bytes; both versions.
  - A free-space slot with an overrun guard in `defines.asm`.
  - Veneers in the verified dead pools `sub_0800A144` and `sub_08001784`.
  - `FS_TEXT` is now `0x087FD000`.
  - The FC commands are `09`–`0E`.
  - armips labels are case-insensitive.
  - `*.tpl` only under `patch/src/scripts/`.
- **Chip art is Capcom art:** local only (`ref/chip-art/`); public builds use `--public` until placeholder art is decided.
- **Decomp metrics:** only the 63 functions in `decomp/src/*.c` are matching decompilation. `decomp/src/modern/` (127 modules) is portable re-implementation: 73 modules are traced to ROM routines and 54 are untraced port scaffolding (`decomp/notes/modern-c-provenance.md`, 2026-12-13). Neither counts as matching decomp.

## Modified & Relevant Files

- `patch/`: see `patch/README.md` (its package table is the reference). Round-13 commits: `4de9524` (prices), `71d149e` (Waiting Room guard), `acf65ad` (Duo S-rank climb), `a6cf221` (results-screen fix), `ede0993` (lazy sprites, existing-save prices).
- `ports/common/`, `ports/pc/`, `ports/wiiu/`, `ports/3ds/`: see each folder's README and TODO "Done".
- `docs/pending/`: open and recorded owner decisions.

## Open Issues / Blockers

- **Owner:**
  - placeholder art for `--public`;
  - the GBARunner licence for DSi/NDS (`D-EL5`): DSi/NDS port on hold (owner, 2026-12-13);
  - Tier A leftovers (later).
- **Needs the owner's hardware or setup:**
  - a real Wii U `bench.log` (gate G-WU);
  - devkitPro `3ds-dev` for the `.3dsx` (`apt.devkitpro.org` blocks CLI installs).
- **Not yet done:** a full continuous human playthrough (C1–C5) on the PC port, RS and BM.

## Immediate Next Steps

1. Full playthrough testing on the PC port (TODO step 3).
2. Ports: the 3DS build once devkitPro is installed; the Wii U hardware bench; DSi/NDS on hold (owner, 2026-12-13).
3. Public-release prep: placeholder Duo/GP Power art, a release checklist, the patch README for players.
4. Decomp (Gemini): Phase A, and matching C traced to ROM addresses.
