# Violet Eclipse: Known Issues (2026-11-27, reviewed 2026-12-14)

Player-visible issues, limits, and items waiting on an owner decision across the patch and ports. Resolved items (Frequency Tuner soft-lock, status screen page 3 with 9–12 Souls) are excluded.

## Patch (`.bps`)

| Issue | Kind | Source |
|---|---|---|
| **Public builds (`--public`): Duo and Grand Prix Power show original placeholder emblems,** not the official chip art (which isn't in any ROM and can't be shipped). | Limit (owner decision 2026-11-28) | `docs/pending/public-chip-art.md`, `patch/README.md` |
| **Duo and Grand Prix Power do not appear in the Chip Library (all builds).** Both chips can be obtained and used in battle, but vanilla omits e-Reader chips from the Library and listing them safely requires new slot-table entries and updated completion-star count checks. | Limit (owner decision 2026-12-13: stays out of the Library for v1.0.0) | `docs/pending/findings-2026-11-27.md` §1, `docs/tests/library-flags.md` |
| **Bass dual-chip drop names only one chip on the results screen.** Both versions' Bass chips are added to the pack; the second is added silently. | Limit | `patch/README.md` (WP-D3) |
| **Duo Soul reuses MetalSoul's status icon and sprite** (drawn with a custom Duo palette in battle). | Limit | `patch/README.md` (WP-D4) |
| **HP Memory total after the 40% price cut is 83,100Z** rather than an exact 83,000Z, because each of the 14 shop entries is rounded to 100Z. | Limit | `docs/pending/findings-2026-11-27.md` §4 |
| **Saves with Wildcard Order `*` chips should not go back to the original ROM.** 191 chips have a `*` code only in the patched game; the original ROM's records don't list it. Checked 2026-12-25 (Blue Moon, PC port, Sword `*` in a folder and the pack): the original ROM loads the save and battles run, but it shows those folder chips with no name or picture, can't pick them in the Custom Screen, and hides the pack copies. Saving there keeps them byte for byte (only 2 unrelated bytes changed), so they are back on return to Violet Eclipse. Not checked: moving such a blank chip in the original's Folder Edit (it could land on the chip's first code). |
| **Not every `*` Program Advance checked in-game.** Seen in Blue Moon: Cannon `*` `*` `*` → GigaCan1 (row PA) and Sword `*`, WideSwrd `*`, LongSwrd `*` → LifeSrd (listed-chip PA). Red Sun: Cannon `*` `*` `*` → GigaCan1 too. The other PAs use the same two checks (the row check tested in an emulator over every 3-code hand, both versions). | Testing gap | `plan/wildcard-chips.md` §3.5, §5 |
| **Not yet tested on real GBA hardware or a full continuous playthrough.** Both `--public` `.bps` builds passed standalone mGBA 0.10.5 and automated PC-port smoke checks, but a start-to-postgame human playthrough and real cartridge/flashcart check remain open. | Testing gap | `docs/tests/mgba.md`, `docs/release-checklist.md` §3 |

## Ports (`ports/`)

| Issue | Kind | Source |
|---|---|---|
| **PET Status tab footer shows PC keyboard hints on Wii U and New 3DS** (`Arrows move X=A Z=B...` in `ports/common/pet_ui.c`). | Bug (low) | `docs/ports-3ds-review.md` |
| **PET Folder tab shows `--` for chip IDs >= 389** (`cid < 389` in `ports/common/pet_model.c`). | Bug (low) | `docs/ports-3ds-review.md` |
| **PC port: the file dialog (first-run ROM setup) and gamepad capture (Setup > Controls) have not been hand-tested.** Both are covered by code and the automated checks only (`docs/tests/pc-e2-launcher-settings.md`). | Testing gap | `plan/10-pc-port.md` PC-6 |
| **PC port cannot read Legacy Collection saves.** No public documentation of that format exists. | Limit | `docs/re/legacy-collection-saves.md` |
| **New 3DS port is untested on real hardware.** Requires `sdmc:/3ds/dspfirm.cdc` for audio (runs silent without it), and closing from the HOME menu does not force an immediate SRAM flush. | Limit | `docs/ports-3ds-review.md` |
