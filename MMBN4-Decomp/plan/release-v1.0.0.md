# Plan: shipping Violet Eclipse v1.0.0 (2026-12-27)

Written by Claude. The tick-list is [../docs/release-checklist.md](../docs/release-checklist.md); this plan puts the remaining items in order and flags the open decisions. Known limits are in [../docs/known-issues.md](../docs/known-issues.md). Earlier owner decisions (2026-12-13, `TODO.md`):
- SemVer, with the first release v1.0.0;
- GPL-3.0-or-later;
- Duo and Grand Prix Power stay out of the Chip Library;
- WP-A3 skipped;
- WP-A5, WP-A6 and netplay E-3 after v1.0.0;
- the DSi port on hold.

## 1. Scope (decided 2026-12-27)

| Package | State | In v1.0.0? |
|---|---|---|
| Tier A, B, D0-D5 (all of Phase 1 through Wildcard Chips) | Built; in-game PASS (C1-C5 matrix), except the Wildcard checks in §3 | Yes (decided) |
| **WP-D6 StatMAX** | Built 2026-12-26; in-game test pending | **Yes if its tests pass** (owner, 2026-12-27): S1's automated tests (T1) and the Duo V1 grant (T2). A failing test that can't be fixed before the playthrough moves it to v1.1.0 |
| **WP-D7 Custom3** | Built 2026-12-27; T3 PASS on RS and BM 2026-12-27, after the DarkChip fix ([wp-d6-d7.md](../docs/tests/wp-d6-d7.md)) | **Yes if its tests pass** (owner, 2026-12-27): the same rule, with the NumberSoul/JunkSoul/SearchSoul/DarkChips Custom-screen checks included (T3) |

Both are small and stand alone. If one is deferred, take it out of `main.asm`, its text scripts and its `build.py` check for the release build, on a release branch, rather than shipping it half-tested.

## 2. Order of the remaining work

| # | Step | Who | Depends on |
|---|---|---|---|
| 1 | Decide §1 | Owner | S1's report |
| 2 | Finish the Wildcard checks: the pack screen, Folder Edit, and re-saving in the original ROM (`docs/known-issues.md`: keep the warning) | Claude (automated where possible), owner (by eye) | — |
| 3 | Refresh the release SHA-1s and the `.bps` sizes after WP-D6/D7 (`patch/README.md`, the release notes) | Claude | #1 |
| 4 | Player docs: the StatMAX and Custom3 entries (S2 drafts them), and a final read of the EN and ES readmes | Claude, then the owner | #1 |
| 5 | **A full continuous playthrough of each version** on the PC port, new game to post-game ([tests/v1.0.0-playthrough-checklist.md](../docs/tests/v1.0.0-playthrough-checklist.md)); add StatMAX (Duo V1) and Custom3 (Libraries) to the checklist if they ship | Owner (human, long) | #1 |
| 6 | PC port hand tests: the first-run file dialog and gamepad capture in Setup > Controls (`plan/10-pc-port.md` PC-6) | Owner | — |
| 7 | Build the `--public` release zip: the two `.bps` files, the readmes, LICENSE, credits; `--check` PASS | Claude | #2-#4 |
| 8 | Final release notes (`docs/release-notes-draft.md` → the release text) | Claude, then the owner | #7 |
| 9 | **Tag `v1.0.0` and publish.** Ports ship separately, with their own READMEs | **Owner approves** the tag and the push | #5-#8 |

## 3. Risks

- **The playthrough is the long pole.** Everything else is a day or two. Start #5 as soon as #1 is decided, and do #2-#4 in parallel.
- **A late patch change means a new playthrough.** After #5 starts, only bug fixes go into the patch, each with `--check` and a targeted in-game retest. No new features.
- **Real GBA hardware is not tested** (known issue). It is not a v1.0.0 blocker (decided by leaving it in known issues), but say so in the release notes.

## 4. After v1.0.0

The v1.1.0 list is [v1.1.0-backlog.md](v1.1.0-backlog.md).
