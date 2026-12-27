# WP-D7: a NaviCust program for a 10-chip Custom screen (plan)

Status: **built, both versions (2026-12-27); in-game tests PASS on RS and BM (2026-12-27), with every manual row automated (S3) and its DarkChip bug fixed (§7).** Written 2026-12-27. Source: `patch/src/common/wp_d7_custom3.asm`.

**Owner decisions (2026-12-27):**
- A new program, **Custom3**, **Yellow**, **2×2** (a solid program, so it must touch the Command Line).
- Unlocked when the **Standard and Mega Libraries** are both complete.
- **Custom3 gives +5 on its own** (5 base + 5 = 10 chips), and it is meant to be the only CustomN in use (see §3a).

**Effect, as a number:** the screen deals **10 chips instead of 5**, or instead of 8 with Custom1 + Custom2. The pick limit stays **5 per turn**: the player picks from more chips, not more chips per turn.

> §3 below is the first draft (+2, stacking with Custom1/2). §3a, the owner's version, replaces it where they differ.
Marks: **V** = verified in code; **T** = tentative.

## 1. Goal

Today the Custom screen deals at most **8** chips. The goal is a program that lets the player reach **10**: two full rows of 5. The pick limit stays 5 per turn (ADD is unchanged).

## 2. What the game does today

| Fact | Where | Mark |
|---|---|---|
| The hand size is byte `+0x11` of the Custom state (`0x02036440`). At battle start it is set from navi stat `0x12` of the player's side (`BN4_NAVI_BYTE_SIDE`, `sub_0800D772`). Tutorials (battle mode `0x40..0x43`) force 5 | `code_01.s` near `_0801DCB2` | V |
| **The engine already supports 10.** In the same setup, when `[custom+0xF] == 8` the hand is set to 10 (`movs r0,#0xa` and the store at `_0801DCB2`). `+0xF` is the second return (r1) of `BN4_EMOTION` (`sub_0800F49C`). What state gives 8 is not known | same | V (code), T (meaning) |
| A second path caps the hand at 8 when `[custom+0xF] == 8` and battle mode is 3 or more | `code_01.s` near `0x0801DF0E` | V (code), T (meaning) |
| The cursor tables cover 10 slots: index = row × 5 + col, rows 0..1, cols 0..4; `0xF` means the OK/ADD button. Up/down, left and right all have 10 entries | `RomCustomHandleInput` (`0x08020350`), `decomp/src/modern/core_custom_screen_rom.c` | V |
| Hand slots are u16 at `custom+0x20 + idx*2`. The deal loop is bounded by `slotOff < 0x38` (12 slots), so 10 fits | `core_custom_screen_rom.c` (deal loop) | V |
| The pick limit is 5 (`custom+0x12 >= 5`); the pick queue at `custom+0x47+n` is unchanged | same | V |
| Var `0x12` (the NaviCust chip count) is raised by Custom1 (+1), Custom2 (+2) and HubBatc (+1), and by `sub_080429D8` (+3). All four cap it at **8**. `sub_08042A18` (−1) and `sub_08042A38` (−2) floor it at 2 | `code_03` handlers, [navicust-rules.md](../docs/re/navicust-rules.md) | V |
| How var `0x12` reaches navi stat `0x12`, and whether that copy also caps at 8 | not traced yet | **open** |
| Whether slots 8 and 9 (bottom row, cols 3..4) are drawn (tilemap at `0x02036170`, stride `0x1E`, plus slot OAM) outside the emotion-8 path | not traced yet | **open** |

Conclusion (T): because the emotion-8 path already deals 10 chips, the screen's logic, cursor and buffers likely handle 10. The work is mostly raising the caps, plus a new source of +2.

## 3. Approach

1. **Raise every cap from 8 to 10:** the Custom1, Custom2 and HubBatc handlers, and `sub_080429D8`. Each is one `cmp`/`mov` immediate. Base hand 5 + Custom1 + Custom2 = 8, as today, so nothing changes for a normal setup.
2. **Add a new program, "Custom3" (recommended name), +2 to var `0x12`, cap 10.** With Custom1 and Custom2 that makes 10. It uses the same handler shape as WP-D6 `StatMAX` (`push {lr}`; getter `sub_0800D792` / setter `sub_0800D78A`; `pop {pc}`). It needs a free record and handler group (group 40 is taken by StatMAX; finding a free one is step 1 of §6).
3. **Bug class 3** (same as Custom1/2), so it obeys the same Navi Customizer rules.
4. **Draw check:** if the open points in §2 show that slots 8 and 9 are not drawn in the normal path, also patch the tilemap and OAM for them. That is the main risk to the effort.

## 3a. Custom3 +5, exclusive with Custom1 and Custom2 (owner's version, recommended design)

- **Handler:** var `0x12` = min(v + 5, 10).
- **Raise the other caps to 10 anyway** (Custom1, Custom2, HubBatc, `sub_080429D8`). Today they write min(v + n, 8). If one of them runs after Custom3, it would lower 10 to 8. With a cap of 10, stacking gives nothing extra and takes nothing away.
- **Why the game's "same family" rule can't be used as-is:** rule 0 (`0x08047380`) makes a bug when two placed programs share a non-zero exclusivity group (`+0`). Custom1 and Custom2 have group 0. Giving all three one group would also make the vanilla Custom1 + Custom2 setup a bug.
- **New bug rule (recommended):** a small hook in `NaviCustCompileBugs` (`0x08047344`). If Custom3 is placed together with Custom1 or Custom2, it adds 1 to Custom3's bug class (3, the same class as Custom1/2: var `0xF`, 6/4/3, meaning T). The player sees the bug after Run, like any other conflict. The compiler has no HLE hook in the PC port (checked 2026-12-27), so patching it is safe for the port.
- **Colour, for free:** Custom3 is Yellow like Custom2, so placing them side by side is also rule 3's colour bug. That only fires when they touch, so it is not enough on its own.

## 4. Ports and HLE

- The modern C (N5 and N13 Custom-screen hooks) already uses 10-entry tables, so no C change is expected. Check mode compares C against the asm, so a gap would show as a mismatch.
- The PC port uses the patched ROM, so it needs no change. Run the PET and smoke gates after the patch.
- Test: a save with Custom1 + Custom2 + Custom3 placed shows 10 chips on turn 1, RS and BM. Check the cursor reaches all 10, and ADD still works.
- Gemini handoff cprep17 task C asks for the screen-side RE (every 8 and 5 cap, the draw routines), for RS and BM.

## 5. Owner decisions

| # | Question | Recommendation |
|---|---|---|
| Q1 | A new program (+2), or only raise the caps (10 can then only be reached with HubBatc and bugs)? | New program |
| Q2 | Name and colour | "Custom3", Yellow (Custom2's colour) |
| Q3 | Shape and size | 2×2 or a 4-cell L (it should cost Navi Customizer space) |
| Q4 | Unlock | A hard post-game goal, e.g. all three Libraries complete, or a Duo SP+ win if StatMAX moves elsewhere |

## 6. Steps once decided

1. Find a free NaviCust record and handler group (table `0x0804563C` RS / `0x08045644` BM, handlers `0x08041A50` / `0x08041A58`).
2. Trace the var `0x12` → navi stat `0x12` copy and the slot 8/9 draw (or take Gemini's cprep17 task C results).
3. Write `patch/src/common/wp_d7_custom_ten.asm`: the cap patches, the record, the handler, the grant.
4. Add the name and description text, add a `verify_*` check in `patch/build.py`, run `--check`.
5. In-game test as in §4; update `patch/README.md` and this plan.

## 7. As built (2026-12-27)

Gemini's cprep17 Part C audit (`decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep17.md`) settled the open points in §2:
- emotion 8 is **NumberSoul**, which already deals 10 chips;
- `CustomScreen_Init` (`0x0801DC28`) does not cap var `0x12`;
- all 10 slots, tilemap rects, VRAM icon slots and cursor positions exist;
- slots 8 and 9 are shared with DarkChips, JunkSoul and SearchSoul's SHUFFLE button.

| Part | Where (RS / BM) | What |
|---|---|---|
| Program | record `0x84` (item `0x144`, was Invisibl, group 33, never obtainable) | Custom2's bytes `00 00 01 03 03`: solid, Yellow, bug class 3; ElecWepn's 2×2 shapes 61/62 (RS `0x08046801`/`0x0804681A`, BM +8) |
| Handler | `NCP_HANDLERS[33]` → `custom3_handler` (`FS_CUSTOM3`, `0x087FCFA0`) | var `0x12` = min(v + 5, 10) |
| Caps 8 → 10 | Custom1/HubBatc `0x08041B18`, Custom2 `0x08041B30`, ModCard +2 `0x08042134`, ModCard +3 `0x080429D8` (BM +8), at +0xA and +0xE | so none can cut 10 back to 8. Side effect: HubBatc (always a bug) + Custom1 + Custom2 now gives 9 instead of 8 |
| Bug rule | `NaviCustCompileBugs`' last `bl` (RS `0x0804737A` / BM `0x08047382`) → veneer `0x0800BA50` → `custom3_bug_rule` | runs the original rule 5, then: Custom3 placed with Custom1 or Custom2 → bug class 3 + 1 |
| Hand clamp | `CustomScreen_Init` `bl BN4_NAVI_BYTE_SIDE` at `0x0801DCAE` (RS == BM) → veneer `0x0800BA58` → `custom3_hand_size` | hand over 8 is cut to 8 in SearchSoul (state 4) and JunkSoul (0x0A) |
| DarkChips | `CustomScreen_CheckDarkChips` at `0x0801DF08` (RS == BM) | `ldrb r0,[r5,#0xF]; cmp #8; bne` → `ldrb r0,[r5,#0x11]; cmp #8; ble`: any hand over 8 is cut to 8 (was NumberSoul only). That clamp is on the boss path (`r4 == 3`) only, so the worried (emotion 1) and dark (5) paths' `beq` to the spawn, at `0x0801DEEC` and `0x0801DEF8`, now go through it (fix of 2026-12-27; before it the 10-chip deal overwrote the DarkChips) |
| Grant | NaviCust menu init `bl NaviCustLoadToWorkBuf` (RS `0x080353D0` / BM `0x080353D8`) → veneer `0x0800179C` → `custom3_menu_hook` | flag `0x0E74` clear and `GetLibraryCountStandard` ≥ 150 and `GetLibraryCountMega` ≥ 60 → set the flag, `InventoryAddNaviCust(0x144, Yellow, 1)`; then the original load |
| Text | `navicust_names.tpl` / `navicust_descs.tpl` script 33 | "Custom3", "Custom+5 / No Cust1/2" |
| Space | `FS_CUSTOM3` `0x087FCFA0`, `0x160` B (code ends at `0x087FD07B`); `FS_TEXT` moved from `0x087FD000` to `0x087FD100` | |

**Notes:**
- `0x080017C8` was not used as a veneer: the PC port hooks it (CardinalDirToVec, `ports/common/hle/physics.c`).
- `0x0800BA50` (dead `sub_0800BA50`) has no caller and no pointer in either ROM.
- No PC-port HLE hook covers a patched function (checked `ports/common/hle/*.c`).

**Checks done:** `build.py` builds both versions and `verify_custom3` passes. It checks the record, the shapes, the unused variants, the handler, the four caps, the three `bl`s and the DarkChips bytes. `verify_stat_program` now skips record `0x84` and handler 33. `--check` passes. The RS code was disassembled and matches the source.

**In-game test:** automated part **PASS** on RS and BM, 2026-12-27 ([`docs/tests/wp-d6-d7.md`](../docs/tests/wp-d6-d7.md), `patch/test/navicust/ncp_test.py`): the grant (and none at 149/59, once only), 10 chips with Custom3 alone, the bug with Custom1, the clamp to 8 with the Soul byte forced to SearchSoul/JunkSoul. **Manual rows, automated by S3 (2026-12-27):** a real Soul Unison and JunkSoul's recycled chips, DarkChips offered with a hand over 8 (FAIL, then fixed and PASS), the cursor over all 10 chips and OK/UNITE with 10, all PASS on both versions. S5 (2026-12-27) added dark MegaMan (emotion 5), Duo's boss path (`r4 == 3`) alone and in a Soul, JunkSoul with two recycled chips, and all twelve Souls with and without Custom3: the full run is 134 PASS, no FAIL or SKIP. The original procedure:
1. **Grant:** on a save with the Standard and Mega Libraries complete, open the Navi Customizer. Custom3 (Yellow) is in the list, and flag `0x0E74` is set. Open it again: still one copy.
2. **10 chips:** place Custom3 alone on the Command Line and Run. The first Custom screen deals 10 chips, the cursor reaches all 10, and OK and UNITE work.
3. **Bug:** add Custom1 (or Custom2). Run reports a bug, and the hand stays 10.
4. **Clamp:** in SearchSoul and JunkSoul the hand is 8, and SHUFFLE or the recycled chips show in slots 8 and 9. When a DarkChip is offered the hand is 8.
5. **BM:** repeat steps 1 and 2.
