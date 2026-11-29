# NaviCust colours in-game (task 11, `docs/re/navicust-programs.md` open question 1)

Date: 2026-11-29. Tester: Claude (batch-6 agent, task 11). ROM: vanilla Red Sun US (`roms/bn4_rs_us.gba`), PC port `mmbn4.exe --test` (headless, scripted input, screenshots). Save: community Red Sun save `ref/saves/mega-man-battle-network-4.22565.sps` (56 programs in the inventory), converted to a temporary `.sav` outside the repo and never edited. The live PC saves were not touched. No ROM bytes, saves or screenshots are committed.

**Result: the colour order is confirmed. Colour `+3` = 4 is Red and 5 is Blue (and 1 White, 2 Pink, 3 Yellow, 6 Green). Every program checked shows the colour the table in `navicust-programs.md` predicts. Status: verified in the running game.**

## How

Menu (START) > 4th entry "MegaMan" > "NaviCust" > A. On the Navi Customizer screen the right-hand list shows the parts you own and, at the cursor, a small icon of the part's shape drawn in the part's colour. I moved the cursor with DOWN (frame-timed `--input`, about 12 frames per press, after a 1,900-frame boot + menu wait) and took a screenshot at about 30 cursor positions, reading the name and the icon colour.

Note: the list does **not** show programs already placed on the grid (SprArmr and Custom2 were missing from it, though owned in the save), so those two could not be read from the list. (Verified by seeing the list start at Custom1, and the save's inventory having `0xC7`, `0xCF`.)

## Result per program (icon colour seen on screen vs the table's `+3`)

| Program | Seen | Table (`+3`, variant index:colour) | Match |
|---|---|---|---|
| Custom1 | Blue | 3:B | yes |
| MegFldr1 | Green | 3:G | yes |
| MegFldr2 | Green | 3:G | yes |
| GigFldr1 | **Red** | 0:R | yes |
| FstBarr | White | 3:W | yes |
| Shield | **Blue** | 3:B | yes |
| Reflect | **Blue** | 3:B | yes |
| AntiMagc | **Red** | 3:R | yes |
| FlotShoe | Green | 3:G | yes |
| AirShoes | **Blue** | 0:B | yes |
| UnderSht | White | 0:W | yes |
| SneakRun | Yellow | 2:Y | yes |
| OilBody | **Red** | 3:R | yes |
| Fish | **Blue** | 1:B | yes |
| Battery | Yellow | 3:Y | yes |
| Jungle | Green | 0:G | yes |
| Collect | White | 1:W | yes |
| Humor | Pink | 1:Pk | yes |
| BustPack | **Red** | 0:R | yes |
| BodyPack | **Blue** | 0:B | yes |
| Tango | Green | 1:G | yes |
| Attack+1 (three entries) | White, Pink, Yellow | 0:W 1:Pk 2:Y | yes |
| Speed+1 (entries) | Pink, Yellow | 1:Pk 2:Y | yes |
| HP+50 | Pink | variant 1:Pk | yes |
| HP+200 | Pink, Yellow | 1:Pk 2:Y | yes |

Red (4) and Blue (5) are clearly different on screen (AntiMagc, OilBody, GigFldr1, BustPack red; Shield, Reflect, Fish, AirShoes, BodyPack, Custom1 blue), and they match the Red/Blue the doc assigned to those groups. So the assumption taken from the Spinner item order (`SpinRed` before `SpinBlue`) is right.

Also seen: an owned count (`x2`) appears next to a name when you hold two of the same colour (Attack+1, Speed+1).

## Which program each group is

The group names in the list are the archive names already used in `navicust-programs.md` (e.g. group at item `0xE0` is Shield, `0xE8` AntiMagc, `0xFC` OilBody), so the `+0..+4` columns (exclusivity, plus flag, class) now sit on correctly named, correctly coloured programs. Nothing contradicted the names.

## Not verified / open

- SprArmr (`3:R` in the table) and Custom2 (`3:Y`) are on the grid in this save so they are not in the list: **tentative** (they match the table's colour only by the table, not seen).
- Colours for variants not owned in the save (all programs the save lacks, e.g. Rush `2:Y`, Beat `0:B`) were not seen.
- I did not check the in-game text of the "INFORMATION" box beyond a few lines (e.g. Jungle "Attracts Wood viruses!", HP+100 "MAX HP +100!").
- Only the Red Sun US ROM was used; Blue Moon uses the same table by the doc, not re-checked here.

## Suggested edit for `docs/re/navicust-programs.md` (main session to apply)

Replace open question 1 with: "1. Colour order confirmed in-game (`docs/tests/navicust-colours.md`, 2026-11-29): 4 = Red, 5 = Blue; ~25 programs checked on the Navi Customizer list, all match." and, in the `+3` row, change "not seen on screen" to "seen on screen, see `docs/tests/navicust-colours.md`" and mark the colour names V.
