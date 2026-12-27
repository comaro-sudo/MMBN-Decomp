# Violet Eclipse: public release checklist (draft, 2026-11-27; re-verified 2026-12-26)

What has to be true before a public `.bps` of *Mega Man Battle Network 4: Violet Eclipse* goes out. Release model (owner, 2026-11-25, Option C): **two complete patches**, one for each US ROM. Items marked ⚠ need an owner decision.

## 1. Content and legal

- [x] **No Capcom data in the release.** Build with `python patch/build.py --public`, which leaves out the Duo / Grand Prix Power art from `ref/chip-art/`. Check that the `.bps` contains no copied ROM data beyond what BPS needs to describe the changes. (2026-11-28: `python patch/tools/bps_audit.py build/release/*.bps`: each `.bps` stores about 4.2 KB of literal bytes and no 16-byte run of them occurs in either US ROM; everything else refers to the player's ROM by offset. Re-run it after any patch change. 2026-12-26, after WP-D5: each `.bps` stores 7,511 literal bytes, 0 runs found in a US ROM.)
- [x] **Duo and Grand Prix Power art for public builds:** owner chose original placeholder art (2026-11-28). `--public` now draws two emblems with `patch/tools/chipart_emblem.py` (no Capcom data).
- [x] **Credits:** (2026-11-28: all five are in the player README's "Credits" section, with licences in `docs/credits.md`. Still open there, about use rather than credit: StraDaMa's chip tables and bn6f/exe4rs have no licence, `docs/credits.md` §5.)
  - Prof. 9 (the WoodMan scenario fix, WP-A1, byte-identical to his IPS);
  - the authors of the tools the build uses: armips, TextPet, Flips;
  - the community chip tables (`ext/mmbn-chip-tables`);
  - the decomp symbol sources (`CE`, `BN6F` names);
  - the community saves used for testing.
- [x] **Licence:** (owner, 2026-12-13) `GPL-3.0-or-later` for `patch/`, the `.bps` and `docs/`, copyright "comaro-sudo and contributors", same as the ports (`D-EL3`). Full text in `patch/LICENSE`; Prof. 9's credit stays in `wp_a1_woodman_fix.asm`. `patch/LICENSE` is bundled in the release zip by `patch/tools/release.py` (done 2026-12-13). SPDX headers in the patch sources are optional.

## 2. Build and verification

- [x] `python patch/build.py --public` and `--check` PASS for both versions. (2026-11-27: `python patch/tools/release.py` built `--public` for both and ran the identity tests; all PASS.)
- [x] Record each output's SHA-1 in the release notes. (2026-12-26, rebuilt after WP-D5 with `release.py`, at `b82c03a`; the release notes have the same values. Re-check after any later patch change.)
  - Red Sun: `.bps` `c08fea44c631c280857aea5c998a5df939fb86ed` (13,160 bytes), patched ROM `c46a51f5b0f33f5427a44ed40515b4312d852e59`
  - Blue Moon: `.bps` `27de09648031913bd0199f98fea38b53014bc175` (13,133 bytes), patched ROM `a3070a265a537e20e8fcd8dcb3ce3920f00ace22`
- [x] Input ROMs (`build.py` checks them; both verified 2026-11-27):
  - Red Sun (USA): `a97e96a7da03abd70f7953328e511b9fa29179f1`
  - Blue Moon (USA): `5e017c803ddc768efb8010314b46bc17e9757f71`
- [x] The `.bps` round-trip (`build.py` does it) and one apply with Flips on a clean ROM for each version. (2026-11-27: `flips --apply` of each `.bps` on a clean copy of its US ROM gave Red Sun `8ccc929a...ed` and Blue Moon `a2c5295d...db`, both equal to `RELEASE-SHA1.txt`. Repeated 2026-12-26 on the WP-D5 build: both outputs equal the SHA-1s above.)

## 3. Testing

- [x] Automated C1–C5 matrix: 16/16 (`decomp/notes/patch-test-results-7-c1-c5.md`; on `--public`: 10/10 non-battle checks in `docs/tests/c1-c5-release.md`, 6/6 battle checks C3a/C3b/C4 in `docs/tests/c3c4-release.md`, 2026-11-29).
- [ ] **A full continuous playthrough** ([checklist](tests/v1.0.0-playthrough-checklist.md)) of each version on the PC port, from a new game to the post-game. Check the story, the 13 Souls, the friendly matches, the lobby and Duo rematches through SP+, and the completion stars.
- [x] Existing saves: load a vanilla mid-game save and a post-game save. Check the price sync, Souls and the status pages. (2026-11-27: `docs/tests/existing-saves.md` + status page-3 `0x18`-byte fill fix merged and verified by `smoke.py` on RS & BM.)
- [x] Real hardware or an accurate emulator (mGBA) for each `.bps`, not only the PC port. (2026-11-27: `docs/tests/mgba.md`, PASS in standalone mGBA 0.10.5 for both `--public` builds; real hardware not yet tested.)

## 4. Player documentation

- [x] A player README: (2026-11-29: `docs/player-readme-draft.md` and the Spanish copy have all six parts. Licence and version are decided (GPL-3.0-or-later, v1.0.0; 2026-12-13): fill them into both READMEs and the release notes at release time.)
  - what Violet Eclipse changes (the package list in plain words);
  - which ROM to use and its SHA-1;
  - how to apply the patch (Flips);
  - save compatibility;
  - known issues;
  - credits.
- [x] A short list of where the new content is (2026-11-29: the README's "Where to find the new content" table covers all seven, each checked in-game: `docs/tests/duo-signal-route.md` and the batch-4 task-7 checks): the lobby operators, the trash can to JunkMan, the Frequency Tuner, the Duo signal in Meteor Comp 1, the Z-Saver and GP Power Mystery Data, the friendly matches.

## 4b. PC port and tools (added 2026-12-14)

- [x] PC save manager (E-1, `2d856a0`), first-run ROM setup and Setup menu (E-2, `02f26fa`), cached ROM refresh on a new `.bps` and x64 build (`cd2c755`): tests in `docs/tests/pc-e1-save-manager.md`, `pc-e2-launcher-settings.md`, `pc-cache-refresh.md`, `pc-x64-build.md`.
- [ ] Hand tests of the PC file dialog and gamepad capture (not automatable; listed open in `plan/10-pc-port.md` PC-6).
- [x] Patches in the packaged PC zip once the release `.bps` files exist (`ports/pc/package_pc.py`). (2026-12-26: after `release.py --no-zip`, `package_pc.py` wrote `build/mmbn4-pc-arm64.zip` with `mmbn4/patches/` holding both `.bps` and `RELEASE-SHA1.txt`, plus `LICENSES/` and `NOTICE.txt`; no ROM in it. Rebuild both zips (arm64 and `--arch x64`) from the tagged release commit.)
- [x] Rust host tools: identical output proven for `mmbn-regen`, `mmbn-emit`, `mmbn-build` and `mmbn-qa` (`docs/tests/rust-port-r1.md` to `r4.md`). Release builds still use Python `patch/build.py` and `release.py` (the Rust build is identical but not faster).
- [x] Decomp: 99.1% excluding the audio tail (95.3% counting it), both ROMs byte-identical, `regen.sh` reproduces the tree (batch 11, 2026-12-26). Not part of the `.bps`.

## 5. After release

- [ ] Tag the release commit `v1.0.0` (SemVer: owner, 2026-12-13); keep the release notes in `docs/`.
- [ ] Ports (`ports/`) ship separately, under GPL-3.0, with their own READMEs.
