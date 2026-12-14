# Violet Eclipse: public release checklist (draft, 2026-11-27)

What has to be true before a public `.bps` of *Mega Man Battle Network 4: Violet Eclipse* goes out. Release model (owner, 2026-11-25, Option C): **two complete patches**, one for each US ROM. Items marked ⚠ need an owner decision.

## 1. Content and legal

- [x] **No Capcom data in the release.** Build with `python patch/build.py --public`, which leaves out the Duo / Grand Prix Power art from `ref/chip-art/`. Check that the `.bps` contains no copied ROM data beyond what BPS needs to describe the changes. (2026-11-28: `python patch/tools/bps_audit.py build/release/*.bps`: each `.bps` stores about 4.2 KB of literal bytes and no 16-byte run of them occurs in either US ROM; everything else refers to the player's ROM by offset. Re-run it after any patch change.)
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
- [x] Record each output's SHA-1 in the release notes. (2026-11-28, refreshed after the placeholder chip art, in `build/release/RELEASE-SHA1.txt`; the release notes still have to copy them.)
  - Red Sun: `.bps` `95fd128ed9b65f5fc9dfffce4722e040ed7dbe8e`, patched ROM `52184af84afc245480fa163c865513ed24ad423e`
  - Blue Moon: `.bps` `5830b4cd1baeed3ae878040f57242cea342dcdd0`, patched ROM `bccea25c6a539c36ff939b18b040d8b02e420ad8`
- [x] Input ROMs (`build.py` checks them; both verified 2026-11-27):
  - Red Sun (USA): `a97e96a7da03abd70f7953328e511b9fa29179f1`
  - Blue Moon (USA): `5e017c803ddc768efb8010314b46bc17e9757f71`
- [x] The `.bps` round-trip (`build.py` does it) and one apply with Flips on a clean ROM for each version. (2026-11-27: `flips --apply` of each `.bps` on a clean copy of its US ROM gave Red Sun `8ccc929a...ed` and Blue Moon `a2c5295d...db`, both equal to `RELEASE-SHA1.txt`.)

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
- [ ] Patches in the packaged PC zip once the release `.bps` files exist (`ports/pc/package_pc.py`).
- [x] Rust host tools: identical output proven for `mmbn-regen`, `mmbn-emit`, `mmbn-build` and `mmbn-qa` (`docs/tests/rust-port-r1.md` to `r4.md`). Release builds still use Python `patch/build.py` and `release.py` (the Rust build is identical but not faster).
- [x] Decomp: 93.3%, both ROMs byte-identical, `regen.sh` reproduces the tree (2026-12-14). Not part of the `.bps`.

## 5. After release

- [ ] Tag the release commit `v1.0.0` (SemVer: owner, 2026-12-13); keep the release notes in `docs/`.
- [ ] Ports (`ports/`) ship separately, under GPL-3.0, with their own READMEs.
