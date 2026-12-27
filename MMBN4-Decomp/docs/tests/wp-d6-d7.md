# WP-D6 StatMAX and WP-D7 Custom3 in-game (side agent S1)

Date: 2026-12-27. Script: [`patch/test/navicust/ncp_test.py`](../../patch/test/navicust/ncp_test.py). Procedures: [`plan/stat-program.md`](../../plan/stat-program.md) §5 and [`plan/custom-ten.md`](../../plan/custom-ten.md) §7.

**Result: every automated step passes on Red Sun and Blue Moon. No patch bug found.** The Duo grant for StatMAX, New Game+ and a real Soul Unison are not covered (SKIP rows).

Builds: patch and PC port from `232d92f` (`bn4_rs_overhaul.gba` SHA-1 `aebde1280c329d8e44ad7ce651838836a9cd1308`, `bn4_bm_overhaul.gba` `f2168174b21545e9eefe42cde046b8cdb7086138`), `pc-arm64`.

```
python patch/build.py
python ports/pc/build_pc.py
python patch/test/navicust/ncp_test.py            # all rows; --ver rs|bm, -k grant|hand|clamp|statmax, --shots DIR
```

## Method

- Saves: Red Sun `22565` (grant) and `4440` (battles, in the net; Libraries completed by setting flags), Blue Moon `4891` (both). Edited copies in a temporary folder, checksum fixed.
- The Navi Customizer is emptied by the save edit, then the real menus are driven: START > MegaMan > NaviCust, place, START (Run), quit, and into a battle. Values are read from the EWRAM dump (eToolkit `0x02009E70`).
- Blue Moon walks into a random battle. Red Sun's net save has none, so a save state made with the patched ROM is loaded into the smoke test's forced-battle ROM copy.

## Results

The values are the same on RS and BM unless a row says otherwise.

| Step | RS | BM | Values seen |
|---|---|---|---|
| 2a Save complete, NaviCust not yet opened | PASS | PASS | Library 150 Standard, 60 Mega; flag `0x0E74`=0, item `0x144`=0 |
| 2a Open the NaviCust | PASS | PASS | flag=1, item `0x144`=1. Custom3 is already in the list on this first open |
| 2a Quit and reopen | PASS | PASS | flag=1, item=1 |
| 2a Control: vanilla ROM | PASS | PASS | flag=0, item=0 |
| 2b Standard 149 | PASS | PASS | Library 149 / 60; flag=0, item=0 |
| 2b Mega 59 | PASS | PASS | Library 150 / 59; flag=0, item=0 |
| 2b Exactly 150 / 60 | PASS | PASS | flag=1, item=1 |
| 2c Already owned (flag set, 1 copy) | PASS | PASS | flag=1, item=1 |
| 3 Control: empty NaviCust | PASS | PASS | var `0x12`=5; hand (`0x02036451`)=5 |
| 3 Custom3 alone, Run | PASS | PASS | var `0x12`=10; bug counters all 0 ("OK!") |
| 3 First Custom screen | PASS | PASS | hand=10; 10 chips drawn |
| 3 Custom1 + Custom3, Run | PASS | PASS | placed records `0x0B`, `0x84`; bug class 3 counter=1 |
| 3 Custom1 + Custom3 hand | PASS | PASS | hand=10 |
| 3 Cursor over all 10, OK, UNITE at 10 | SKIP | SKIP | not scripted |
| 4 Forced SearchSoul (4) | PASS | PASS | var `0x12`=10, hand=8; SHUFFLE drawn in the freed slots (BM screenshot) |
| 4 Forced JunkSoul (`0x0A`) | PASS | PASS | hand=8 |
| 4 Forced NumberSoul (8) | PASS | PASS | hand=10 |
| 4 Forced no Soul (0) | PASS | PASS | hand=10 |
| 4 Real Soul Unison, recycled JunkSoul chips | SKIP | SKIP | no scripted route to a Unison |
| 4 DarkChips offered with a hand over 8 | SKIP | SKIP | no scripted route to DarkChips |
| 5 Control: StatMAX owned, not placed | PASS | PASS | vars 5-7 = 0,0,0; HP bonus `[[sl+0x6C]]`=0 |
| 5 Off the Command Line: levels | PASS | PASS | vars 5-7 = 4,4,4; bug counters all 0 |
| 5 Off the Command Line: HP | PASS | PASS | HP bonus 0 → 400 |
| 5 On the Command Line | PASS | PASS | bug class 6 counter=1. The stats still apply (4,4,4 and 400) |
| 5 Name and description in the list | PASS | PASS | "StatMAX", "BusterMAX / HP+400!", white icon (screenshots, checked by eye; not in the script) |
| Grant: beating Duo gives one StatMAX (flag `0x0E73`), once | SKIP | SKIP | manual: a scripted win against Duo isn't available |
| New Game+ keeps the programs and gives no second copy | SKIP | SKIP | manual |

## Limits

- **StatMAX is injected** into the inventory by the save edit; only its record, list entry and apply step are tested here.
- **The Soul rows force the Soul byte** (`[0x02036440+0x0F]`) in a test-only ROM copy whose `CustomScreen_Init` gets constants instead of calling `BN4_EMOTION`. They test the clamp code, not a Unison.
- **Bug effects in battle** (class 3 with Custom1, class 6 on the Command Line) were not observed, only the compiled counters.

## Notes for later save-editing tests

- An inventory count alone is not enough: the game treats the item as not owned unless its check byte matches (`sub_08006394`; `[[sl+0x80]+id]` = `[0x02000240+id]` XOR a per-save key).
- Removing placed programs by editing the save also needs the colour list (save offset `0x190`, 32 bytes) and the colour count (block `+0x14`) cleared, or the "too many colours" bug stays.
- The game's Library counts (`GetLibraryCountStandard`/`Mega`) skip the other version's chips: save `22565` counts 60 Mega, while `savetool.py` prints 80. "60 Mega" means all of this version's Mega chips.
