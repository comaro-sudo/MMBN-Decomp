# WP-D6: a 1x1 NaviCust program that adds 4 to every stat (plan)

Plan, 2026-12-26 (owner request: "a 1x1 program that adds 4 of each stat, unlocked only after the first playthrough or something hard"). Status: **built in both versions on 2026-12-26** (`patch/src/common/wp_d6_stat_program.asm`, row in [`patch/README.md`](../patch/README.md)); owner decisions Q1–Q4 made the same day (§6). Gemini answered the §7 research (cprep15 Part A: description archive RS `0x6E81A4` / BM `0x6E7C98` by group; nothing gives `0x160`–`0x163`; NG+ keeps the NaviCust counts; flag `0x0E73` is free). **In-game test, automated part: PASS** on RS and BM (2026-12-27, [`docs/tests/wp-d6-d7.md`](../docs/tests/wp-d6-d7.md): not placed, off the Command Line = vars 5-7 at 4 and HP +400, on it = bug class 6). **Grant: PASS** on RS and BM (2026-12-28, automated, `ncp_test.py -k duogrant`: a scripted win against Duo V1 sets `0x0E73` and gives one copy; with the flag set, none). Still by hand: New Game+ (§5 step 4).

## 1. What the player gets

- A new NaviCust program, working name **`StatMAX`** (8 characters, like `AttckMAX`).
- **Shape:** one cell (1x1).
- **Effect:** Attack +4, Speed +4, Charge +4, **and HP +400** (Q1). The game stores the first three as 0-based levels capped at 4 (level 5). So from the base level, +4 is the maximum: `StatMAX` is AttckMAX, SpeedMAX, ChargMAX and HP+400 in one cell.
- **Plus part:** like Attack+1 and the HP+ parts, it must stay off the Command Line. Placing it on the Command Line compiles as a bug (rule 1 of `NaviCustCompileBugs`).
- **Given once,** for beating Duo V1 (§4). A second copy would add nothing, because one already reaches the cap.

## 2. How the game applies plus parts (V, RS addresses)

From `decomp/asm/code_03.s` and [`docs/re/navicust-programs.md`](../docs/re/navicust-programs.md):

- **The apply step** (`sub_08041974`) walks the placed programs three times (the Command Line slots via `sub_0804767C`, then all 25 slots via `sub_08047684` and `sub_08047688`). For each one it calls a handler from the table `dat_08041A50`, indexed by program group (`index >> 2`). The table has 47 entries, for groups 0 to 46.
- **Stat handlers:**

  | Group | Program | Handler | Effect |
  |---|---|---|---|
  | 34–36 | Attack+1, Speed+1, Charge+1 | `sub_08041D5C`, `D74`, `D8C` | battle var 5, 6 or 7 +1, capped at 4 (`sub_0800D792` reads, `sub_0800D78A` writes) |
  | 37–39 | AttckMAX, SpeedMAX, ChargMAX | `sub_08041DA4`, `DB0`, `DBC` | var 5, 6 or 7 set to 4 |
  | 40 | WeapLV+1 | `sub_08041DC8` | var `0xB` +1, capped at 2 |
  | 41–46 | HP+50 … HP+500 | `sub_08041DE0` … `E38` | adds to the HP bonus halfword at `[sl+0x6C]` |

- **Program record** (`BN4_NAVICUST_PROGRAMS`, RS `0x0804563C`, 16 B): `+0` exclusivity group, `+1` plus-part flag, `+3` colour (0 = this variant doesn't exist), `+4` effect class, `+8`/`+C` shape pointers. The item id is `0xC0 + 4 × group + variant`.

## 3. Where the program goes: reuse group 40 (recommended)

**Recommended: take over WeapLV+1, group 40 (item ids `0x160`–`0x163`).** It is a plus part already, and no copy of it can be obtained: all four variants have colour 0, so `InventoryAddNaviCust`, "give all" and the shops all skip it. It's dead content in both versions.

| Change | Where (RS) | Size |
|---|---|---|
| Record of variant 0 (`0x160`): colour 1 (White, Q2), class 6 like the other stat parts, both shapes → shape 67 (Speed+1's single cell) | `0x0804563C + 0xA0 × 16` | 16 B in place |
| Handler entry 40 → a new handler in free space: var 5, 6, 7 = min(value + 4, 4); optionally HP +400 | `dat_08041A50 + 40 × 4` | 4 B in place + about 40 B new |
| Name archive entry 40: `WeapLV+1` → `StatMAX` | `BN4_NAVICUST_NAMES` | text insertion ([text-insertion.md](text-insertion.md)) |
| Description text (the Navi Customizer's help line) | its text archive (to find: T) | text insertion |
| The grant (§4) | depends on Q3 | |

Blue Moon: the same changes at its own addresses (the BM shift is in `decomp/symbols/datashift_rs_bm.txt`).

**Why not a brand-new group 47:**
- The program table (189 records) is followed directly by the shapes table, and the handler table ends at group 46. Both would move to free space, with 3 + 1 pointers repointed.
- Three list builders (`sub_08035B00`, `sub_08035EE8`, `sub_0803E2BC`) loop to the fixed bound `0xBC` (188 records). Two of them clear RAM buffers of `0xBC × 4` bytes, so they'd need larger buffers in RAM, and that RAM isn't proven free.
- Item ids `0x17C`+ would also need checking against the inventory's size.

That's much more risk for the same result. Group 47 is worth it only if the owner wants WeapLV+1 kept as it is (Q4).

## 4. How the player unlocks it (Q3)

**Decided (owner, 2026-12-26): beating Duo V1, the story's final battle.** The hook is already there: `wp_d2_duo_story_grant.asm` replaces Duo's deletion-state pointer with `duo_defeat_hook`, which calls `duo_grant_rewards` on the first frame of Duo's deletion, in the story fight and in every rematch (that is how the Duo Soul and Duo D are given, PASS in-game). Add to `duo_grant_rewards`: if the new "`StatMAX` given" flag is clear, `InventoryAddNaviCust(0x160, White, 1)` and set the flag. The story win gives it; a save that is already past the ending gets it on its first Duo rematch (Duo's signal, Meteor Comp 1). The story fight skips the results screen, so the player first sees it in the Navi Customizer list; a message is optional (Q5, later).

The options weighed before the decision:

| Option | Condition | How it's granted | Work |
|---|---|---|---|
| **A (recommended): beat Duo SP+** | The hardest fight in Violet Eclipse: Game Clear, then S-rank Duo up through V1, α, β and Ω (WP-D3 `wp_d3_duo_rematch.asm`), then win against Duo SP+ (4,095 HP, ATK ×1.5, Speed ×1.25) | On the first win, the SP+ reward hook (`wp_d3_sp_plus.asm`, RS `0x080F5804` / BM `0x080F5810`) gives `StatMAX` instead of the Zenny/BugFrag roll, and sets a new "given" flag. Later wins give the normal reward. | Small: one branch in an existing hook, plus one free flag |
| B: after the first playthrough | Flag `0x500` (Game Clear; set by the clear save and by New Game+) | A Mystery Data in a post-game area, or a shop entry shown only when `0x500` is set | Small to medium: an MD entry or a shop-list gate like WP-D5's |
| C: all seven title-screen stars | `sub_08000D28` returns 7 (Game Clear, all Souls, all three Libraries, all 30 PAs, flag `0x6F`); with WP-D4 that includes all 12 Souls | A check at the same point as A or B | Small, but the stars are a very long road |

All three keep New Game+ safe: NaviCust programs and flags below `0x100` survive NG+ ([`docs/re/completion-and-new-game-plus.md`](../docs/re/completion-and-new-game-plus.md)). The "given" flag must be in a kept range so NG+ doesn't hand out a second copy. To check: whether the NaviCust inventory (save `+0x14B8 + id`) is in a stashed slot (T).

## 5. Ports and tests

- **PC/Wii U:** these run the patched ROM, so the program comes along. No HLE hook covers `sub_08041974`, its handlers, or `NaviCustGetProgram` (checked: the only NaviCust-related hook file is `ngplus.c`). If a later batch hooks them, its C must read the handler table and records from the ROM, not from constants.
- **Patch tests** (`python patch/build.py --check`):
  - the record, handler entry and names bytes in both ROMs
  - a save test with `StatMAX` placed off the Command Line: Attack, Speed and Charge read 4 (level 5) after Run, and there's no bug
  - the same on the Command Line: a bug
  - the unlock: before the condition, nothing; on the first time it's met, one copy plus the flag; the next time, the normal reward
  - New Game+: still one copy, no second grant
- **In-game check:** the program shows in the list with its name, icon colour and description, and the stats screen shows level 5.
- **In-game test procedure** (automated part PASS 2026-12-27, the grant in step 2 PASS 2026-12-28 with `-k duogrant`; [`docs/tests/wp-d6-d7.md`](../docs/tests/wp-d6-d7.md)):
  1. Saves past the ending (`ref/saves/index.md`, local): Red Sun `22565` and Blue Moon `4891` (both `cleared=yes`). Convert with `python patch/tools/savetool.py --convert`, then run the patched ROM on the PC port with that save (`docs/re/community-saves.md` §4).
  2. Check the grant: before the fight, flag `0x0E73` is clear and inventory item `0x160` is 0. Go to Duo's signal in Meteor Comp 1 (WP-D3) and win against Duo. On the first frame of Duo's deletion (`[r5+0x0A] == 0`, as in `decomp/notes/duo-story-grant-test.md`), `0x0E73` is set and item `0x160` is 1. Win a second time: still 1.
  3. Check the effect: in the Navi Customizer, `StatMAX` is listed in White with its name and description. Place it off the Command Line and Run: battle vars 5, 6 and 7 (`[[sl+0x78]+5..7]`) are 4, and the HP bonus `[[sl+0x6C]]` is 400 more than without it (also shown on the status screen). Placed on the Command Line, it compiles a bug.
  4. New Game+ from that save: item `0x160` and flag `0x0E73` are kept, and beating Duo again gives no second copy.
  5. Story path: a new game to Duo V1 is long; the hook is the same one the Duo Soul grant already uses in the story fight (PASS in-game), so steps 2-4 on a rematch cover it.

## 6. Owner decisions

| # | Question | Recommendation |
|---|---|---|
| Q1 | Does "4 of each stat" include HP (HP +400)? | **Owner: yes**, HP +400 too |
| Q2 | Colour | **Owner: the most helpful one → White.** Two colour rules make bugs: two programs of the same colour touching (rule 3), and more than four colours placed (rule 5). White is the colour of most programs a player places (all the Attack/Speed/Charge/HP parts come in White, plus FstBarr, UnderSht, Collect, HubBatc, BugStop and SoulClen), so `StatMAX` usually adds no new colour; and one cell is easy to keep away from other White parts |
| Q3 | Unlock | **Owner: after beating the first version of the final boss** (Duo V1, the story fight) |
| Q4 | Reuse WeapLV+1 (group 40), or add a new group 47 and keep WeapLV+1? | **Owner: as recommended**, reuse group 40 |

## 7. Steps once decided

1. RE (Claude, `docs/re/`): find the description text archive; confirm the NaviCust inventory and the chosen flag survive NG+; confirm no script or table gives `0x160`–`0x163`.
2. Patch `patch/src/common/wp_d6_stat_program.asm`: the record, the handler, the names, and the grant for the chosen unlock; plus its row in `patch/README.md`.
3. Tests from §5, `python patch/build.py --check`, then an in-game check in both versions.
