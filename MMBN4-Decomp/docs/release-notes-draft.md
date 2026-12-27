# Mega Man Battle Network 4: Violet Eclipse v1.0.0

*Draft filled from the template (`docs/release-notes-template.md`) on 2026-11-29. Version (v1.0.0, SemVer) and licence (GPL-3.0-or-later) were decided on 2026-12-13. Open blanks: the date, the commit id, and the full-playthrough line. Re-copy the SHA-1s from `build/release/RELEASE-SHA1.txt` after the final `python patch/tools/release.py`, and re-run `python patch/tools/bps_audit.py build/release/*.bps`.*

Released: <YYYY-MM-DD>
Release commit: <git short id> (tag `v1.0.0`)
Builds: public (`--public`), so the Duo and Grand Prix Power chips use original placeholder emblems instead of the official art.

## Files

| File | For | SHA-1 |
|---|---|---|
| `bn4_rs_overhaul.bps` | Red Sun (USA) | `c08fea44c631c280857aea5c998a5df939fb86ed` |
| `bn4_bm_overhaul.bps` | Blue Moon (USA) | `27de09648031913bd0199f98fea38b53014bc175` |

## Input ROMs (the patch refuses anything else)

| Version | ROM | SHA-1 |
|---|---|---|
| Red Sun | Mega Man Battle Network 4: Red Sun (USA) | `a97e96a7da03abd70f7953328e511b9fa29179f1` |
| Blue Moon | Mega Man Battle Network 4: Blue Moon (USA) | `5e017c803ddc768efb8010314b46bc17e9757f71` |

Expected SHA-1 of the patched result, so players can check their output:

| Version | Patched ROM SHA-1 |
|---|---|
| Red Sun | `c46a51f5b0f33f5427a44ed40515b4312d852e59` |
| Blue Moon | `a3070a265a537e20e8fcd8dcb3ce3920f00ace22` |

(This is a hash only; no ROM data is shipped.)

## What changed

First public release: everything below is new.

### Economy
- Battle Zenny rewards are 1.5 times bigger.
- HP Memories, Zenny NaviCust programs, Unlockers and LocEnemies cost 40% of the original price, on new and existing saves.

### Souls
- All 12 Double Souls can be used in both versions, and the Souls completion star needs all 12.
- Duo Soul, a new 13th Soul with its own colours, charge shot and abilities: beating Duo gives it, with the Duo D chip.
- The MegaMan status screen shows the Souls in pages of 6: R for the next page, L for the previous.

### Tournaments
- Tournament opponents are the same every time (the canon Soul Navi pairs). In Red Sun the Den tutorial gives AquaSoul.
- Nine friendly matches in the three tournament halls: win one and you get that Navi's Soul. A loss can be retried.
- The Free Tournament fields the 12 Soul Navis, so all 36 secret chips can be earned.

### Rematches and SP+
- **Higsby's operators:** nine in the shop and two on the ACDC street outside. S ranks climb V1, V2, V3, SP, SP+.
- **JunkMan:** a trash can on the ACDC street warps to him.
- **Duo:** after the game, "Duo's signal" in Meteor Comp 1 lets you fight him again at higher tiers.
- **SP+ bosses:** 4,095 HP, stronger and faster. A win pays 22,500 Zenny (80%) or 50 BugFrags (20%).

### Chips and Mystery Data
- Drops that differ between Red Sun and Blue Moon can come from either version.
- A Bass battle gives both versions' Bass chips.
- New Blue Mystery Data: Z-Saver Z in Undernet 1, Grand Prix Power G in ACDC Area 2.
- Green Mystery Data follow the Frequency Tuner, so every reward is reachable on any playthrough.
- Duo and Grand Prix Power have names, descriptions and placeholder chip art.
- **Wildcard Order:** every chip now also exists in code `*`. Higsby sells the `*` copy of any chip you already have in your Library: 50,000–300,000 Zenny for standard, secret and Mega chips, 500,000 for Gigas. Each chip can be bought 3 times (standard, secret), twice (Mega) or once (Giga) per save.
- Row Program Advances (GigaCan1, HeatSprd and the like) now form with two or three `*` chips, e.g. Cannon `*` `*` `*` → GigaCan1.
- Free Tournament prizes no longer come in code `*`.

### Navi Customizer
- **StatMAX**, a new one-block White plus part (Attack, Speed and Charge at level 5, max HP +400): beating Duo gives it once.
- **Custom3**, a new Yellow 2×2 program that deals 10 chips on the Custom Screen (a bug with Custom1 or Custom2): open the Navi Customizer with the Standard and Mega Libraries complete.

### Quality of life and fixes
- An NPC in Higsby's, the Frequency Tuner, sets the virus tier: Auto, V1, V2 or V3.
- WoodMan's scenario works (Prof. 9's WoodMan Glitch Fix).
- A bad traded-Navi slot no longer corrupts the save.

Where to find the new content: see the README's "Where to find the new content" table.

## PC port and tools

Ports ship separately, under GPL-3.0 (`ports/LICENSE`); the patch above runs on any emulator or flashcart.
- **PC port (Windows ARM64 and x64):** picks your clean ROM on first run, checks its SHA-1, applies the `.bps` itself and caches the result (the cache is rebuilt when a new `.bps` is installed). A Setup menu covers settings, controls, version and saves, plus an opt-in link to the releases page. A save manager backs up saves at every start and imports and exports `.sav` and `.sps` files (`mmbn-save`). Netplay is not in v1.0.0.
- **Host tools:** the decomp rebuild and QA scripts use Rust tools by default (`MMBN_PY_TOOLS=1` forces Python). They do not change the `.bps`.
- **Decomp:** 99.1% of the code region outside the music data is disassembled (95.3% counting the music, which stays in the player's ROM), Red Sun and Blue Moon rebuild byte-identical, and `regen.sh` reproduces the tree from the two ROMs. This is source work, not part of the release files.

## Known issues

- Public builds: Duo and Grand Prix Power show placeholder emblems, not the official art.
- Duo and Grand Prix Power can be obtained and used, but they don't appear in the Chip Library (they aren't needed for any completion star). Owner decision 2026-12-13: they stay out of the Library for v1.0.0.
- Beating Bass gives both versions' Bass chips, but the results screen names only one.
- Duo Soul reuses MetalSoul's status icon and sprite, drawn with its own palette in battle.
- The HP Memory total after the price cut is 83,100 Zenny, not exactly 40% (each price is rounded to 100 Zenny).
- Not tested on real GBA hardware.
- PC port: the file dialog and gamepad capture have not been hand-tested.

Full list: `docs/known-issues.md`.

## Upgrading and saves

- Saves from the same version (Red Sun to Red Sun) load, and shop prices sync on load (checked: `docs/tests/existing-saves.md`). Back up the `.sav` first.
- First release: there is no previous release to upgrade from.
- Moving a save between Red Sun and Blue Moon is not supported.
- A save made on the patched game also loads and saves in the original ROM (checked in Red Sun and Blue Moon after Tuner changes, a lobby rematch win and Soul-flag edits): the patch's NPCs and features are just absent there, and the lowered shop prices stay. Not tested with Duo or Grand Prix Power in your folder or pack, so don't take those back to the original. The same goes for `*` chips bought from the Wildcard Order: most of them have no `*` code in the original ROM, which shows them blank in folders, hides them in the pack and won't let you pick them, but saves them intact, so they come back in Violet Eclipse (checked in Blue Moon). Don't move them in the original's Folder Edit. Keep a backup.

## Verification

- `python patch/build.py --public` and `--check`: PASS, both versions.
- `bps_audit.py`: no ROM data stored verbatim in either `.bps` (7,511 bytes of new data each; re-run 2026-12-25 with WP-D5).
- Automated matrix: C1–C5 16/16 PASS on the `--public` builds (`docs/tests/c1-c5-release.md`, `docs/tests/c3c4-release.md`). Smoke test 10/10 (re-run 2026-12-25 on the `--public` builds; the ninth check, `wildcard-pa`, covers the WP-D5 `*` Program Advances in both versions; the tenth, `hle`, is decomp work on the vanilla ROMs, not part of the release).
- In-game checks on the PC port: Wildcard Order (both versions; buying, the 3/2/1 limits and sold-out rows in Red Sun), Cannon `*` `*` `*` → GigaCan1 (both versions) and Sword/WideSwrd/LongSwrd `*` → LifeSrd (Blue Moon, `patch/test/wildcard/pa_battle.py`), Frequency Tuner (both versions), Duo's signal route, the where-to-find table, the chip art (both versions).
- Full playthrough: <Red Sun: who/when; Blue Moon: who/when>.
- Emulators and hardware: standalone mGBA 0.10.5, both builds (`docs/tests/mgba.md`). Real hardware not tested.

## Credits and licence

See `docs/credits.md` and the README's "Credits". Patch sources, `.bps` and docs: GPL-3.0-or-later, copyright comaro-sudo and contributors (`patch/LICENSE`). *Mega Man Battle Network* is a trademark of Capcom. This is an unofficial fan patch and contains no Capcom data.
