# Manual and hardware test backlog (2026-12-27)

Every test that is still pending, in one list: what it checks, where the procedure is, and whether a person must do it or an automated run can. Automated in-game tests run the PC port with `--test` (never without it). Tick a row by moving it to the "Done" list with its date and result.

| # | Test | Procedure | Who | Blocks |
|---|---|---|---|---|
| T1 | **StatMAX (WP-D6):** the stats after Run (vars 5-7 at 4, HP +400) | [plan/stat-program.md](../../plan/stat-program.md) §5 | **PASS** RS and BM, 2026-12-27 ([wp-d6-d7.md](wp-d6-d7.md)) | v1.0.0: ships if T1+T2 pass (owner, 2026-12-27) |
| T2 | **StatMAX grant:** win against Duo V1; flag `0x0E73` set and item `0x160` at 1; a second win still 1 | stat-program §5 step 2 | **PASS** RS and BM, 2026-12-28, automated: `python patch/test/navicust/ncp_test.py -k duogrant` ([wp-d6-d7.md](wp-d6-d7.md)). The "second win" is checked as a win with `0x0E73` already set | v1.0.0: ships if T1+T2 pass |
| T3 | **Custom3 (WP-D7):** the grant on opening the Navi Customizer with both Libraries complete; 10 chips; the bug with Custom1/2; the cut to 8 in SearchSoul, JunkSoul and with DarkChips; BM | [plan/custom-ten.md](../../plan/custom-ten.md) §7 | **PASS** RS and BM, 2026-12-27, after a patch fix: S3 found DarkChips overwritten by the 10-chip hand; fixed in `wp_d7_custom3.asm`, `-k dark` PASS ([wp-d6-d7.md](wp-d6-d7.md)). S5 then covered dark MegaMan, Duo's boss path, two recycled chips and all twelve Souls: 134 PASS, no FAIL. Everything else PASS, including real Unisons, the cursor over all 10 and OK/UNITE with 10. Nothing left for the owner | v1.0.0: ships if T3 passes (owner, 2026-12-27) |
| T4 | **Wildcard Chips:** the pack screen, Folder Edit, and re-saving in the original ROM | [docs/known-issues.md](../known-issues.md), [plan/wildcard-chips.md](../../plan/wildcard-chips.md) | Owner by eye; partly automatable | v1.0.0 |
| T5 | **The `*` Program Advances not yet seen in-game** | `patch/test/wildcard/pa_battle.py` (RS needs the forced-battle ROM copy) | Automated | — |
| T6 | **A full continuous playthrough, RS and BM**, new game to post-game | [v1.0.0-playthrough-checklist.md](v1.0.0-playthrough-checklist.md) | **Owner (long)** | v1.0.0 |
| T7 | **PC port: the first-run file dialog and gamepad capture** (Setup > Controls) | `plan/10-pc-port.md` PC-6 | Owner | v1.0.0 |
| T8 | **Real GBA hardware** (flash cart) | — | Owner | Not a blocker (known issue) |
| T9 | **Wii U real hardware:** `bench.log` (gate G-WU) | the Wii U port README | Owner | Ports |
| T10 | **New 3DS real hardware** (`sdmc:/3ds/dspfirm.cdc` for audio; HOME-menu close) | the 3DS port README | Owner | Ports |
| T11 | Hello-world patch manual check (2026-11 setup item) | `plan/09-milestones.md`, action 8 | — | Obsolete: superseded by the C1-C5 matrix. Close it |

## Order

T1, T3 and T5 (automated, now) → T2 and T4 (scope decided 2026-12-27: StatMAX and Custom3 ship if their tests pass) → T7 → **T6** (the long one) → T8-T10 whenever hardware time allows.

## Done

(none yet)
