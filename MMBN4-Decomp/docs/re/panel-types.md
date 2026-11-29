# Battle-field panel types (BN4)

Task `panel-types`. Sources: the decomp asm at `HEAD` of `main` (read with `git show`) and, for the data tables
only, the player's US ROMs (nothing from them is committed). Addresses are Red Sun US; the layout table and the
story-record table are byte-identical at the same addresses in Blue Moon US.

**Verified** = seen in code (address given) or computed from the tables. **Tentative** = inferred; no in-game
screenshot was taken (see Open questions).

> **Update 2026-11-29 (`docs/tests/panel-types-ingame.md`):** types 4-10 seen in game by forcing layouts. **7 is Ice and 8 is Lava** (the code-based guesses below had them swapped); 5 Metal, 6 Grass, 9 Holy, 0xA Sand. The name `BN4_REGION_SPAWN_FROZEN` (panel-changer kind 1, which makes type 8) is therefore probably wrong: kind 1 makes lava.

## How a layout is stored and loaded (verified)

- `BN4_FIELD_LAYOUTS` (`0x0800A424`): 148 layouts x 12 bytes = 3 words, one word per row (rows 1, 2, 3).
- `BattleLoadFieldLayout` (`0x080091BC`, r0 = layout id) takes the three words at `table + 12*id` and, for each
  row, peels the word **from the low nibble up**: the nibble is stored as byte +0 (the panel type) of the next
  panel record, stepping `0x20` per column, starting at `0x0203AD90` (= `BN4_FIELD_PANELS 0x0203AC70 + (1*8+1)<<5`,
  row 1 column 1), then `+0x40` to skip to the next row. So the stored word's nibbles are **columns 1 to 6 from
  the low nibble up**. The `field_layout` macro already writes each row in column order (it reverses the nibbles,
  `include/data_macros.inc`), so in the source the **left-most** digit is column 1: `field_layout 0x232322` reads
  2, 3, 2, 3, 2, 2 from column 1 to 6 (the player's side is columns 1-3, the enemy's 4-6; main-session correction). Only rows 1-3 and columns 1-6 are written; the border stays type 0.
- Per-type flags: `0x0800A368` builds a panel's flag word at `panel+4` as
  `type | BN4_PANEL_FLAGS_OF[type] | side<<5 | 0x80 (if +0x14) | occupants`. `BN4_PANEL_FLAGS_OF` is
  `0x0800A3A8`, 12 words for types 0-0xB.
- **The layout id of a battle is byte +1 of its 12-byte battle record** (verified, `0x08007ACA`..`0x08007AE6`:
  `ldrb r0,[r1,#1]; strb r0,[r3,#6]`, r1 = the record, r3 = the battle state; `0x08006C48` then calls
  `0x08009120(state[6])`, which calls `BattleLoadFieldLayout`). Same function: record byte +4 is the battle mode
  (`BattleGetMode`), byte +3 the song, byte +5 the backdrop (`0x08085BAC`), byte +6 flags.

## Panel type values

| Value | Name | Evidence | Status |
|---|---|---|---|
| 0 | None (no panel; the stage has a gap) | flag word `0x18000` has no floor bit `0x10`; `BN4_PANEL_STEP` (`0x08009740`) returns at once on 0; `BN4_SET_PANEL_TYPE` (`0x08009DC4`) refuses it; the layouts with 0 are the ones with missing columns | verified |
| 1 | Broken (hole that heals) | `PANEL_STEP` counts `+0xC` (600 frames, `0x258`) down, then sets type 2 (`0x0800977E`); `BN4_PANEL_CRACK`/`BREAK` set it; flags `0x14000` | verified |
| 2 | Normal | the reset value (`movs r2,#2; bl SET_PANEL_TYPE`, about 20 callers); flags `0x10010` | verified |
| 3 | Cracked | `PANEL_STEP` (`0x080097AC`): once something that stood on it has left (flags test `0x0F800000`) it becomes 1 with sound `0x95`; flags `0x10050` | verified |
| 4 | Poison | `BN4_POISON_STEP` (`0x08013010`) is entered on `cmp r0,#4`; panel-changer kinds 8 and 13 make it; flags `0x10110` | verified |
| 5 | **Metal** (seen in game, layout 48) | the only type with flag `0x20000` (word `0x30010`), which `BN4_PANEL_BREAK_FREE` (`0x08009BAC`) tests; panel-changer kind 5 makes it; no step of its own; the all-5 stages use it | flag verified, name verified in game |
| 6 | **Grass** (seen in game, layouts 32 and 64) | the burn code `0x08013058` turns a 6 into 2 when the hitter's element byte is 1; panel-changer kind 3; flags `0x10410` | element link verified, name tentative |
| 7 | **Ice** (seen in game, layout 80 all ice; was guessed Lava/Sand-like here) | `0x08013370`: a Navi on a 7 hit by an element other than 2 gets a bit ORed into its `+0xD` from the 5-byte table `dat_080133B4`; panel-changer kind 2; flags `0x10810` | behaviour verified, name verified in game |
| 8 | **Lava** (seen in game, layouts 112 and 145 row 1; was guessed Ice here, the 960-frame revert and the element-2 reset fit lava cooling) | `PANEL_STEP` (`0x080097E0`) turns it back into 2 after `0x3C0` = 960 frames (blinking in the last 60); panel-changer kind 1's routine spawns the frozen region (`BN4_REGION_SPAWN_FROZEN`); `0x08013088` turns an 8 into 2 for element 2; flags `0x11010` | timer verified, name tentative |
| 9 | **Holy** (seen in game, layout 128) | `0x080132E6`: a 9 under a Navi whose side's karma (`0x0800F5A6`) is at most `0x1F3` (499) becomes 2, the mirror of `BN4_HOLE_CLEANSE` (`0x08013318`, same call, karma above 499, on type 0xB); panel-changer kinds 6 (one panel) and 7 (whole side); flags `0x12010` | karma link verified, name tentative |
| 0xA | **Sand** (seen in game as orange quicksand, layout 64; holds the occupant) | `BN4_CAN_MOVE` (`0x0800AD2A`): an occupant cannot leave it unless it floats; `PANEL_STEP` (`0x0800980E`) counts `+0x12` (`BN4_PANEL_TIMER`) down and then makes it 2; panel-changer kind 4; flags `0x10210` | behaviour verified; in-game name tentative (acts like the Sand panel) |
| 0xB | Hole (the DS "dark hole") | `BN4_DS_POWER` counts them by `BN4_PANEL_COUNT`; DS chips set it (`movs r2,#0xb`, e.g. `code_07` 59492, `code_08` 11059, 26310, 51210); panel-changer kinds 9, 10, 12; flags `0x10010`; pulsing palette | verified |
| 0xC, 0xD | unused | the tile table `BN4_PANEL_TILES_REF` (`0x0800944C`) has 14 types but the flags table only 12; no layout uses them | verified |

Panel-changer kinds (`BN4_PANEL_CHANGER_KINDS`, `0x080E423C`, byte +0 = type): kind 0..13 make types
`2, 8, 7, 6, A, 5, 9, 9, 4, B, B, 2, B, 4`.

## Layout families (verified from the table)

Panel counts over all 148 layouts: 2 = 1006, 5 = 410, 6 = 409, 7 = 232, 3 = 147, 9 = 119, 4 = 112, A = 94,
0 = 90, 8 = 45; types 1 and 0xB never appear in a layout.

| Layout ids | Content |
|---|---|
| 0 | all normal |
| 1-14 | normal with cracked (3) patterns; 15 all cracked |
| 16-31, 144, 146, 147 | missing panels (0) at the edges; 144 has a whole missing row |
| 32-47 | grass (6): 32 all 6, 33-42 patterned with 2, 43-47 grass + cracked |
| 48-63, 79, 95, 111, 119-127 | type 5 (48, 62, 63, 79, 95, 111, 119-127 are all 5; 49-61 mix it with 2, 3 and 0) |
| 64-78 | grass (6) with holding (A) panels |
| 80-94 | ice (7) (80 all ice; 81-89 mixed with 2; 90-94 with a gap, 0) |
| 96-101 | poison (4) with normal; 102-105 grass + poison; 106-110 poison + ice |
| 112-118 | ice (8) with grass (112-114) or normal (115-118) |
| 128-143 | holy (9): 128 all 9, the rest patterned with 2 |
| 145 | row 1 all lava (8), row 2 normal, row 3 all ice (7) (a special arena; seen in game) |

## Layout ids used by story battles (verified, same in Red Sun and Blue Moon)

`BN4_STORY_BATTLES` (`0x080FA900`) holds 245 real 12-byte records (index 0-244; from index 245 on the bytes are
other data: byte +11 is no longer `0x08`). Record index -> byte +1:

- **Layout 0 (all normal)**: 0-31, 36-43, 46-53, 57-80, 90-92, 95-97, 103, 120-128, 132, 137, 161, 162, 168-176,
  186, 196, 206-232, 235-244 (computed).
- **Non-zero**: 32-35 and 154-157, 197 -> 97 (poison + normal); 44 -> 25; 45, 177 -> 9; 54-56 -> 19; 81 -> 57;
  82 -> 59; 83, 190 -> 58; 84 -> 60; 85, 179 -> 51; 86 -> 46; 87 -> 47; 88 -> 69; 89, 115-119, 133-136, 193 -> 80
  (all type 7); 93, 94 -> 147; 98-102, 184 -> 15 (all cracked); 104, 233, 234 -> 82; 105-107, 181 -> 90;
  108-110 -> 91; 111-114 -> 93; 129-131 -> 76; 138-140 -> 77; 141-145 -> 81; 146 -> 99; 147, 148 -> 100;
  149-153, 201 -> 101; 158-160 -> 110; 163 -> 105; 164 -> 106; 165, 199 -> 104; 166 -> 103; 167, 205 -> 102;
  178 -> 32 (all grass); 180 -> 73; 182 -> 118; 183 -> 135; 185 -> 20; 187 -> 144; 188 -> 146; 189 -> 141;
  191 -> 128 (all holy); 192 -> 30; 194 -> 75; 195 -> 50; 198 -> 92; 200 -> 117; 202 -> 107; 203 -> 7; 204 -> 96.
- Layout ids no story record uses (computed; they can still come from random encounters or tournaments): 1-6, 8, 10-14, 16-18, 21-24, 26-29, 31, 33-45, 48-49, 52-56, 61-68, 70-72, 74, 78-79, 83-89, 94-95, 98, 108-109, 111-116, 119-127, 129-134, 136-140, 142-143, 145.

## Open questions

1. The names for 5, 6, 7, 8, 9 and A are from code behaviour, not from screens. A screenshot of one battle per
   type settles them: story record 178 (layout 32, all grass?), 191 (layout 128), 89 (layout 80), 187 (layout 144),
   and layouts 48, 96, 112, 145. The headless PC build has no "start battle N" switch, so none was taken.
2. Random encounters: `BN4_BATTLE_TABLES` (`0x08017FB8`) records (`BN4_RECORD_SIZE`) are probably read the same
   way (byte +1 = layout) but that table was not decoded here.
3. Which chip makes each panel-changer kind (0-13) was not matched to chip ids.
