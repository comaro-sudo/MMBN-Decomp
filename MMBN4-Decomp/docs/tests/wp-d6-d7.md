# WP-D6 StatMAX and WP-D7 Custom3 in-game (side agent S1)

Date: 2026-12-27. Script: [`patch/test/navicust/ncp_test.py`](../../patch/test/navicust/ncp_test.py). Procedures: [`plan/stat-program.md`](../../plan/stat-program.md) §5 and [`plan/custom-ten.md`](../../plan/custom-ten.md) §7.

**Result (2026-12-27): PASS on Red Sun and Blue Moon.** S3 found one patch bug: with Custom3 (10-chip hand), DarkChips were never shown ([below](#fixed-bug-darkchips-were-overwritten-by-the-10-chip-hand)). The main session fixed it the same day, and `-k dark` passes on both. Every other automated row passes on both, including the cursor over all 10 slots, picks from slots 8-9 and real Soul Unisons. The Duo grant for StatMAX and New Game+ are not covered (SKIP rows).

Builds: patch and PC port from `232d92f` (`bn4_rs_overhaul.gba` SHA-1 `aebde1280c329d8e44ad7ce651838836a9cd1308`, `bn4_bm_overhaul.gba` `f2168174b21545e9eefe42cde046b8cdb7086138`), `pc-arm64`. S3 re-ran every row on `d31fc5c`: the same two ROM SHA-1s.

```
python patch/build.py
python ports/pc/build_pc.py
python patch/test/navicust/ncp_test.py            # all rows; --ver rs|bm, -k grant|hand|clamp|statmax|cursor|unison|dark, --shots DIR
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
| 3 Cursor over all 10 slots | PASS | PASS | (row, col) = (0,0)..(1,4), sub-state 4 at each |
| 3 Pick slots 8 and 9, OK | PASS | PASS | slots 8-9 `0310 0312` (picked); hand queue `0x02033000`, battle phase `0x0C`: chips 1, 5 (RS) and 5, 7 (BM), then `0xFFFF` |
| 3 UNITE with a 10-chip hand | PASS | PASS | hand 10, UNITE state `[+0x0C]`=2; RS RollSoul, SearchSoul; BM NumberSoul, AquaSoul, JunkSoul |
| 4 Forced SearchSoul (4) | PASS | PASS | var `0x12`=10, hand=8; SHUFFLE drawn in the freed slots (BM screenshot) |
| 4 Forced JunkSoul (`0x0A`) | PASS | PASS | hand=8 |
| 4 Forced NumberSoul (8) | PASS | PASS | hand=10 |
| 4 Forced no Soul (0) | PASS | PASS | hand=10 |
| 4 Real RollSoul (1) Unison, next turn | PASS | — | hand 10, slots 8-9 `0110 0112` |
| 4 Real SearchSoul (4) Unison, next turn | PASS | — | hand 8, slots 8-9 `0900 0900` (SHUFFLE) |
| 4 Real NumberSoul (8) Unison, next turn | — | PASS | hand 10, slots 8-9 `0110 0112` |
| 4 Real AquaSoul (11) Unison, next turn | — | PASS | hand 10, slots 8-9 `0110 0112` |
| 4 Real JunkSoul (10) Unison, next turn | — | PASS | hand 8, slot 8 `1100` (a recycled chip), slot 9 `0000` (one chip to recycle); slots 0-7 dealt |
| 4 DarkChips, control: no Custom3 | PASS | PASS | emotion 1, hand 5, slots 8-9 `2106 2108` |
| 4 DarkChips offered with a hand of 10 | PASS | PASS | emotion 1, hand 8, slots 8-9 `2106 2108`, DarkChips chosen `0xBF`, `0xC1` (after the fix; before it: hand 10, slots 8-9 `0110 0112`, FAIL on both) |
| 5 Control: StatMAX owned, not placed | PASS | PASS | vars 5-7 = 0,0,0; HP bonus `[[sl+0x6C]]`=0 |
| 5 Off the Command Line: levels | PASS | PASS | vars 5-7 = 4,4,4; bug counters all 0 |
| 5 Off the Command Line: HP | PASS | PASS | HP bonus 0 → 400 |
| 5 On the Command Line | PASS | PASS | bug class 6 counter=1. The stats still apply (4,4,4 and 400) |
| 5 Name and description in the list | PASS | PASS | "StatMAX", "BusterMAX / HP+400!", white icon (screenshots, checked by eye; not in the script) |
| Grant: beating Duo gives one StatMAX (flag `0x0E73`), once | SKIP | SKIP | manual: a scripted win against Duo isn't available |
| New Game+ keeps the programs and gives no second copy | SKIP | SKIP | manual |

## Fixed bug: DarkChips were overwritten by the 10-chip hand

**Route (nothing forced):** Custom3 placed, first Custom screen: OK with no pick, take hits for 1,500 frames, press R. MegaMan is worried (`[custom+0x10]`=1, mood `0x1` RS / `0xA` BM), so the game offers DarkChips.

| Value at `0x02036440` | No Custom3 (control) | Custom3 |
|---|---|---|
| `+0x06`, `+0x08` (DarkChips chosen) | `0x36BF 0x36C1` (RS), `0x36BD 0x36BC` (BM) | `0x36BF 0x36C1` |
| `+0x11` (hand) | 5 | **10, expected 8** |
| `+0x30`, `+0x32` (slots 8-9) | `0x2106 0x2108` (DarkChips) | **`0x0110 0x0112`** (deck chips) |

**Cause (read from `decomp/asm/code_01.s`, `sub_0801DE90`):** the patched clamp at `0x0801DF08` is only on the path with `r4 == 3` (enemies `0xB4`-`0xB6`, turn 3 or later). A worried (emotion 1) or dark (5) MegaMan branches straight to `_0801DF26`, past it. `SpawnDarkChips` writes slots 8-9, then `DealHandFromDeck` fills all 10 slots over them. `verify_custom3` checks the bytes, not the path, so it passes.

**Fix (main session, 2026-12-27, `patch/src/common/wp_d7_custom3.asm`):** no veneer was free, and none was needed. The clamp at `0x0801DF08` already cuts `[r5+0x11]` to 8 and ends in `b _0801DF26`. The worried and dark paths' `beq _0801DF26` now go to it instead: `0x0801DEEC` `1BD0` → `0CD0` (emotion 5), `0x0801DEF8` `15D0` → `06D0` (emotion 1), RS == BM. `sub_0801DF38` reads only `r0` and `r4`, and the clamp keeps `r4`. `verify_custom3` checks both branches. **Verified:** `-k dark` PASS on RS and BM, and the full `ncp_test.py` on both (see the result line). **Tentative:** the dark (emotion 5) branch is checked by reading only (row for S5).

## How the Custom-screen rows work (S3)

- A save state is made at the first Custom screen of a battle (BM: random battle; RS: forced battle), and every case continues from it with timed button presses.
- **Edited:** besides Custom3, all three folders are filled with chips of the wanted kind (slot values are read back from the deck at `0x0203BE80`). SearchSoul uses 5 copies a folder of the Mega chip `0xE6` among `*` chips; its two Standard chips (`0x85`, `0x86`) showed no art and got no UNITE.
- The cursor is `[+0x0A]` (column) and `[+0x0B]` (row); `[+2]` is the sub-state (4 hand, 8 OK, `0x0C` UNITE).

## Limits

- **StatMAX is injected** into the inventory by the save edit; only its record, list entry and apply step are tested here.
- **The "forced" Soul rows force the Soul byte** (`[0x02036440+0x0F]`) in a test-only ROM copy whose `CustomScreen_Init` gets constants instead of calling `BN4_EMOTION`. They test the clamp code only; the "real" rows play a Unison.
- **Not covered:** Red Sun's other Souls and Blue Moon's Proto, Metal and Wood; a dark (emotion 5) MegaMan (same branch as worried); two recycled chips in slots 8 and 9.
- **Bug effects in battle** (class 3 with Custom1, class 6 on the Command Line) were not observed, only the compiled counters.

## Notes for later save-editing tests

- An inventory count alone is not enough: the game treats the item as not owned unless its check byte matches (`sub_08006394`; `[[sl+0x80]+id]` = `[0x02000240+id]` XOR a per-save key).
- Removing placed programs by editing the save also needs the colour list (save offset `0x190`, 32 bytes) and the colour count (block `+0x14`) cleared, or the "too many colours" bug stays.
- The game's Library counts (`GetLibraryCountStandard`/`Mega`) skip the other version's chips: save `22565` counts 60 Mega, while `savetool.py` prints 80. "60 Mega" means all of this version's Mega chips.
