# Handoff: current status (2026-12-14), history below

## Current status (2026-12-14)

Read next: `MMBN4-Decomp/plan/rust-tools-port.md` (Rust host tools, with the regen re-baseline), `MMBN4-Decomp/plan/pc-extras.md` (PC extras and owner decisions), `MMBN4-Decomp/docs/handoff-decomp-93.md` (decomp batch 8 and the re-baseline), `MMBN4-Decomp/docs/release-checklist.md`.

- **Decomp:** 93.3%, re-baselined 2026-12-14 (`b4b73f0`, `3912f97`): `decomp/tools/regen.sh` reproduces the committed tree exactly from the two ROMs, and both ROMs compare byte-identical. Batch 8 (12 agents) took it from 91.5%. Portable C: 73 of 127 modules ROM-traced (Gemini, `decomp/notes/modern-c-provenance.md`); 63 matching C functions.
- **Rust host tools:** `regen.sh` uses `mmbn-regen` (disasm and merge; core about 245 s to 55 s) and `mmbn-emit` (9 generic emitters and coverage; 2.7-7x faster) by default. `smoke.py` delegates to `mmbn-qa`. `patch/build.py` stays Python (`mmbn-build` is identical but not faster). `MMBN_PY_TOOLS=1` forces Python. Proofs: `docs/tests/rust-port-r1.md` to `r4.md`.
- **Patch / v1.0.0:** complete, all packages PASS. Owner decisions applied (2026-12-13): GPL-3.0-or-later, SemVer, Duo and GP Power out of the Library, WP-A3 and the lobby rematch NPCs skipped, WP-A5 and WP-A6 to v1.1.0, DSi/NDS on hold. `patch/LICENSE` is bundled in the release zip.
- **PC port:** E-1 save manager (`2d856a0`); E-2 first-run ROM setup and Setup menu with settings, controls, version, saves and an opt-in update link (`02f26fa`); cached ROM rebuilt on a new `.bps`, and the x64 build verified (`cd2c755`). E-3 netplay comes after v1.0.0 (direct IP plus a self-hosted relay).
- **Release blockers left:** a full playthrough of RS and BM (`docs/tests/v1.0.0-playthrough-checklist.md`); the release date, commit and SHA-1s in the release notes; hand tests of the PC file dialog and gamepad capture.
- **In progress, not done:** camera-script macro unification (`cam_`/`bcam_`/`mvs_` to `cam_*`) in the worktree `C:\proyectos\MMBN-wt\cam-unify` (branch `claude-agent/cam-unify`), awaiting a regen proof.
- **Git:** `main` matched `origin/main` at `3912f97` when this was written; push only with the owner's OK.

---

# Handoff: Claude main session (2026-11-27, written at 97% context; history)

> Older notes below. Coverage figures in them (86.5%, 91.0%, 91.5%) were superseded by 93.3%; details in `MMBN4-Decomp/docs/handoff-decomp-93.md`.

Cross-area handoff: decomp, patch, ports, docs, and parallel agents. Resume with: "Read HANDOFF.md and continue from Immediate Next Steps."

## Goal & Current Status

- **Decomp (verified, both `make -B compare` OK):**
  - `tools/regen.sh` rebuilds the whole asm tree from the two ROMs (`27de1e7`). Coverage was **86.5%** then; **91.0% on 2026-12-12** (batch 7), **91.5% on 2026-12-13** (Gemini, `a78bf35`..`a9a4d33`), with batch 8 working toward 93% (`MMBN4-Decomp/docs/tasks-claude-agent-2026-12-12.md`).
  - The stricter cutscene-seed rule is adopted (`94a58f7`).
  - Docs: `decomp/notes/handoff-2026-11-27-claude-decomp.md`.
- **Patch:** every package PASSes (see `patch/README.md`). Release dry run OK; checklist §2 ticked (`b507de8`).
- **Parallel agents:** batches 1–3 merged. Batch 4 (`MMBN4-Decomp/docs/tasks-claude-agent-2026-11-27d.md`):
  - **done & merged:** tasks 1+2 (`f90e7de` Tuner soft-lock fix; `55edb4f` + `1d1be30` status page-3 `0x18`-byte fill), task 3 Library research (`e565508`), task 4 existing saves (`ba58f86`), task 5 mGBA test (`565af34`, `docs/tests/mgba.md`), task 6 smoke checks (`5c5d86f` + `1d1be30`, all 5 checks PASS on `--public`), task 8 `--public` release check (`docs/tests/c1-c5-release.md`, 10/10 `smoke.py` checks PASS; C3a/C3b/C4 battle checks not re-run), task 9 known issues (`docs/known-issues.md` + both player README drafts updated), task 10 BN1 resources (`e0e4d1b`);
  - **task 7 done** (`f3d5f5b`); the last check closed 2026-11-28 (`MMBN4-Decomp/docs/tests/duo-signal-route.md`): **there is no Space Center jack-in**. After the credits, Continue resumes the pre-Duo save (normally inside the Meteor Comp) with flag `0x500` set, and the signal appears (checked on the PC port). Both READMEs are corrected.
  - All `d*` worktrees (junctions safely removed first) and `claude-agent/d*` branches have been cleaned up.
- `origin/main` is synced through `1d1be30` (plus the new `docs/known-issues.md`, `docs/tests/c1-c5-release.md`, checklist §2 refresh commit).

## Key Decisions & Constraints

- **Owner decisions:** `docs/pending/*.md`, including `owner-decisions-2026-11-24.md` and `findings-2026-11-27.md`.
- **Still open for the owner:**
  - the patch licence (`docs/pending/patch-licence.md`);
  - whether Duo and GP Power appear in the Library;
  - the version scheme (`docs/release-notes-template.md`);
  - the BN1 and Principia questions.
- **Parallel-agent pattern:**
  - each agent gets its own worktree, created by hand: `git worktree add -b claude-agent/<t> C:/proyectos/MMBN-wt/<t> main`. The built-in isolation fails on the drive-letter case.
  - Merge with `git cherry-pick`.
  - Before removing a worktree, check for junctions (`Get-ChildItem -Attributes ReparsePoint`); remove them with `cmd /c rmdir`, never recursively.
- **Test agents must not touch the live PC save** `%APPDATA%\MMBN4Overhaul\PC\B4WE.sav` (one did and restored it).
- **Never commit ROM bytes, saves or images.** Stage by path.

## Modified & Relevant Files

- New: `docs/tests/` (test reports), `docs/known-issues.md` (coming from `d79`), `patch/test/smoke/`.
- No uncommitted changes in `main` other than this file.

## Open Issues / Blockers

1. **Batch 4 remaining tasks (`d79`, `d8`):** `d79` (in-game "Where to find" checks + `docs/known-issues.md`) and `d8` (C1–C5 matrix on `--public` release builds) had empty worktrees when the previous session ended and still need to be run.
2. **Release dry-run SHA-1s:** `docs/release-checklist.md` §2 SHA-1s were recorded before the `d12` Tuner & status page-3 fixes landed; re-run `python patch/tools/release.py` once ready to refresh `RELEASE-SHA1.txt` and §2.

## Immediate Next Steps

1. ~~Space Center route~~: done (see above). PET panel area names now come from the ROM (`ports/common/pet_model.c`; `mmbn4.exe --test` prints `place=`).
2. Get the owner's decisions (public chip art **decided 2026-11-28: original emblems, built**; release SHA-1s refreshed in the checklist): the patch licence, whether Duo and GP Power appear in the Library (`docs/tests/library-flags.md`: a 3-part feature), the version scheme, the BN1/Principia questions.
3. Then: the first public release (`docs/release-checklist.md` §1 and §3 leftovers: a full playthrough and credits), or decomp work (`decomp/notes/handoff-2026-11-27-claude-decomp.md`).

## Resolved 2026-11-28: the page-3 fill and `0x0201D010` (Claude)

- **Not a problem.** On the status screen, `0x0201D000`–`0x0201D01F` is one 32-byte status buffer: `sub_08035A7C` (`code_03.s` ~line 1162, next to the status code) restores it as a block with `CopyByEightWords(0x0201D020 -> 0x0201D000, 0x20)`. The `0x0201D000`/`0x0201D010` pointer pair in `dat_0803D4AC` belongs to another screen, which reuses this scratch RAM at another time. The `0x18`-byte fill (`1d1be30`) stays inside the status buffer and before the page byte at `+0x18`.

## Done 2026-11-28: placeholder chip art for `--public` (Claude)

- Owner chose option A. `patch/build.py --public` (or a build without `ref/chip-art/`) now runs `patch/tools/chipart_emblem.py`: original Duo and GP Power emblems, hand-drawn 12×12 icons, and the icon frame drawn in code (only the icon palette is read from the ROM).
- **Verified:** build, `--check` and the smoke test pass; picture, palette and icon rendered from both built ROMs through the chip records look right; `release.py` re-run, new SHA-1s in `docs/release-checklist.md` §2.
- **Seen in-game** on Red Sun in Folder Edit (save 4462, both chips edited into Fldr1). Gotcha: the equipped "Xfolder" can't be edited (only "Use folder"); press RIGHT to Fldr1, then A, A for "Edit folder". Blue Moon not seen in-game.
- Release checklist §1 "No Capcom data" ticked: new `patch/tools/bps_audit.py` (no literal run of either `.bps` occurs in a US ROM). Re-run before release.
- Blue Moon chip art in-game: **GP Power and Duo seen** (GP Power after a real pickup; Duo with the corrected chip-key recipe, `docs/re/chip-keys.md`: `K1` is `0x47` in BM, `0x670+id` is absolute). The chip-key recipe in `docs/pending/public-chip-art.md` (save `+0x37CC+id` = `EWRAM[0x670+id] ^ 0x64`, `+0x39D0+id` = `EWRAM[0x19A0+id] ^ 0x38`) doesn't hold for real owned chips: in RS 4462 the first rule matches some chips only, the second none; in BM 4891 neither matches at any save offset. A hand-edited Folder with Duo/GP Power drew blank in BM. Picking GP Power up legitimately (smoke `mystery-data` setup) works: it shows at the top of the Pack. Wii U port rebuilt OK with the `ports/common` PET-name change (2026-11-28).

## Batch 5 (2026-11-28/29): 10 parallel agents, `MMBN4-Decomp/docs/tasks-claude-agent-2026-11-28.md`: all done and merged

- **Release tests:** Tuner PASS in BM; C3a/C3b/C4 PASS on `--public` (the C1-C5 checklist item is ticked; the SP+ reward is 22,500Z with the 1.5x bonus). There's a new `duo-signal` smoke check, now covering RS and BM.
- **Research:** in `docs/re/`: chip keys (BM key `0x47`), the Chip Trader pools, NaviCust programs, panel types, map event points, songs.
- **3DS:** the toolchain is missing; installing `3ds-dev` needs the owner's OK.
- All worktrees and `claude-agent/*` branches are removed.

## Batch 6 (2026-11-29): 20 parallel agents, `MMBN4-Decomp/docs/tasks-claude-agent-2026-11-29.md`: all done and merged

- **Release tests:**
  - Tuner "No" passes, RS and BM.
  - A patched save loads in the original ROM; the release notes are updated.
  - SP+ split 80/20 confirmed; non-S wins climb no tier.
  - PC guide items verified.
  - Spanish README reviewed.
- **In-game:**
  - Panel types: 7 is Ice, 8 is Lava, 5 Metal, 0xA Sand.
  - NaviCust colours: 4 is Red, 5 is Blue.
  - Chip Trader seen in Elec Town2 (10 chips for 1); the other three maps were not found.
  - The fire event is the FireBstr event, identified from its text.
- **Research (`docs/re/`):** songs follow-up, encounter rates, collision masks, DS tail (battle-folder templates), m4a-tables (not m4a), and the `code_05`/`code_06`/misc blocks.
- **BN6/BN5/BN3:** bn6f survey (Falzar only, no licence); resources for BN5 and BN3.
- **Decomp, alongside:** `BN4_HP_LINKS` and the warp tables of 16 map groups (`emit_warps.py`); coverage 88.3%.

- **3DS toolchain install (approved 2026-11-29): blocked.** devkitPro's servers return 403 to curl and wget (a Cloudflare check). Options are in `MMBN4-Decomp/docs/tests/3ds-build.md`: Docker image `devkitpro/devkitarm` (Docker Desktop must be started), or a browser download.

## Decomp at 91.5% (2026-12-13)

- Batch 7 (12 agents) decoded the opaque tables. A full `regen.sh` reproduces 91.0% with both compares OK (`540102a`). Details: `MMBN4-Decomp/decomp/notes/handoff-2026-11-28-claude-decomp.md`. All batch-7 worktrees are removed.
- Gemini then reached 91.5% (`a78bf35`..`a9a4d33`, 14 tables in `code_00`..`code_02`), plus 43/97 ROM-traced modern C modules and the Rust tools (its handoff: `MMBN4-Decomp/decomp/notes/handoff-2026-12-13-0032.md`). `make modern-check`, `modern-lib` and `modern-test` pass on `aeea85e`; 207 duplicate uncommitted lines in `include/modern_api.h` were discarded with the owner's OK.
- **Batch 8 (in progress):** 12 agents (`docs/tasks-claude-agent-2026-12-12.md`) in worktrees `C:\proyectos\MMBN-wt\b8-01`..`b8-12`, branches `claude-agent/b8-NN`, fast-forwarded to `aeea85e` on 2026-12-13. Merge each tool as for batch 7 (include, `regen.sh` entry, names, both compares), then a full `regen.sh`, then remove the worktrees with the junction-safe cleanup.
- `main` is 45 commits ahead of `origin/main`; push only with the owner's OK.
