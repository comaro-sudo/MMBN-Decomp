# RE: what `BN4_CHIP_CODE_LISTS` is for (2026-11-29)

**V** = read in the asm (RS addresses; `code_03` is +8 in BM) or the ROM bytes. **T** = tentative. No ROM text or bytes are copied here, only structure and addresses.

## Answer

The four lists are the **prize pools of the chip-trading machine** (game mode `0x28`, opened by script command `ScriptCmd_startBugFragTrader`, RS `0x08050280` -> `sub_08005884` -> `sub_0804BED8`; state machine `sub_0804BF00`, dispatch table `dat_0804BF28`). **V**
There is one pool per trading spot, not one per rarity or per shop. The pool is picked by the map the player stands in. A pool holds the chips that spot can hand out and which codes each chip may come with. **V**

They are **not** shop stock (that is `BN4_SHOP_STOCK_INIT`), not the Number Trader (`BN4_NUMBER_TRADER_TABLE`, a separate table that follows right after) and not battle drops (`BN4_ENEMY_HELD_CHIPS`).

## The descriptor table `dat_0804DE0C` (RS, 4 x 12 bytes) **V**

`sub_0804DDE0` (RS `0x0804DDE0`) is its only reader. It takes `[sl+0x40]` bytes 4 and 5 (the current map: group, number), forms `key = group<<8 | number`, and scans the 4 entries:

| Entry | key | Map (BN4_MAP_NAMES, read from the RS ROM) | List (RS) | Records | Weights ptr |
|---|---|---|---|---|---|
| 0 | `0x0006` | (00,06) Higsby's | `0x0804CFF8` | 59 | `0x0804CF94` |
| 1 | `0x9407` | (94,07) BlackEarth2 | `0x0804D796` | 143 | `0x0804CF99` |
| 2 | `0x0401` | (04,01) ColosseumAve | `0x0804D160` | 108 | `0x0804CF99` |
| 3 | `0x0101` | (01,01) Elec Town2 | `0x0804D3E8` | 157 | `0x0804CF99` |

Entry layout: `{u32 key, u32 list ptr, u32 weights ptr}`. If no key matches the routine returns garbage, so the machine only works on these four maps (T: the script that opens it is only placed there). Each list is `chip_codes id, c0..c3` records, 6 bytes, ended by a record with id 0. In the ROM the lists are stored Higsby's, ColosseumAve, Elec Town2, BlackEarth2 (smallest to largest pool, the biggest at the end of the game), while the descriptor table lists them Higsby's, BlackEarth2, ColosseumAve, Elec Town2.

Chip `+5` ("class", 0-4; V it is read, T what it means: 0 = plain, 4 = strongest) of the records: Higsby's 0-2 (28/22/9 chips), ColosseumAve 0-3, Elec Town2 0-3, BlackEarth2 0-4. So later spots can give better chips.

## How a prize is rolled: `sub_0804DAF0` (RS) **V**

Called from state `0x10` of the machine (`sub_0804C068`), after `sub_0804C680` has taken the offered chips out of the pack (`sub_080191E2`, remove qty) and added each to the Higsby's chip-order stock (`ShopRestockItem(16, id)`). The prize is then given with `ChipGive(id, code, 1)`. State `[r5+0x12]` holds how many chips were offered; the roll itself does not depend on that count. (T: the number only gates the screen.)

1. `sub_0804DDE0` picks the list and weights for the current map.
2. Seen/unseen roll: weights `dat_0804CF90 = {0xC0, 0x40}` through `sub_0804DB6C` (weighted pick, RNG masked to 10 bits, modulo the weight sum 256). 75%: use only chips whose Library flag `0x16C0+id` is **set** (`sub_0804DBA4`); 25%: only chips whose flag is **not** set (`sub_0804DC0C`). If the chosen subset is empty it tries the other, and repeats until one is non-empty.
3. Class roll: each candidate is counted by its chip-record class (+5). The weights pointer gives 5 class weights: Higsby's `{0x70,0x60,0x18,0x10,0x08}`, the other three `{0x30,0x48,0x48,0x30,0x10}`. The pick chooses a row of `dat_0804CFA0` (5 rows, e.g. `01 00 02 03 04`) = the order in which classes are tried. The first class in the row that has a candidate wins (`sub_0804DC78`), then one candidate of that class is picked uniformly.
4. Duplicate throttle (`sub_0804DCDC`), only for chip class >= 3: let n = pack count of that chip (`ChipPackCountById`, capped at 4). Reject weights `dat_0804CFD0[n]` = n0 `{0x00,0xFF}` (never reject), n1 `{0x40,0xC0}` (25%), n2 `{0x80,0x80}` (50%), n3 `{0xA0,0x60}` (62.5%), n4+ `{0xC0,0x40}` (75%). **On reject, `sub_0804DD84` picks one `(chip, code)` pair uniformly from the whole list**, ignoring seen/class. (Odd but that is what the code does.)
5. Code choice (`sub_0804DD08`): the chip's codes split by pack count of `(chip, code)` (`sub_08019214`: nonzero = owned). Weights `dat_0804CFF0 = {0xC0, 0x40}`: 75% pick among codes the player has none of, 25% among owned codes (if one group is empty, the other). Within a group equal weights (`dat_0804CFF2`).

## The four lists, summarised

| What | Status |
|---|---|
| Prize pools of the chip trading machine, one per map (Higsby's, ColosseumAve, Elec Town2, BlackEarth2) | **V** (key table, readers, ChipGive call) |
| Machine locations equal those four maps | **V** from the key table; T that a machine exists in each in play |
| Machine name in game (Chip Trader vs the script name `startBugFragTrader`) | **T**. `ScriptCmd_startBugFragTrader` is Gemini's name. Its handler has a BugFrag branch (param 1, needs >= 10 BugFrags) and a chip branch that reaches mode `0x28`; which branch is which shop was not traced |
| Meaning of chip `+5` as a rarity class | **T** |
| Identical in RS and BM | **V** (`emit_chip_code_lists.py` asserts it) |

## Proposed names (add to `docs/re/proposed-names.txt` format by the main session)

- `ChipTraderRollPrize` = `sub_0804DAF0` (RS `0x0804DAF0`)
- `ChipTraderFindPool` = `sub_0804DDE0` (`0x0804DDE0`), `BN4_CHIP_TRADER_POOLS` = `dat_0804DE0C` (4 x 12 B)
- `WeightedPick` = `sub_0804DB6C` (r0 weights, r1 count; returns index)
- `ChipTraderPoolSeen` / `ChipTraderPoolUnseen` = `sub_0804DBA4` / `sub_0804DC0C`
- `ChipTraderPickByClass` = `sub_0804DC78`, `ChipTraderDupThrottle` = `sub_0804DCDC`, `ChipTraderPickCode` = `sub_0804DD08`, `ChipTraderPickAny` = `sub_0804DD84`
- `ChipTraderTakeOffered` = `sub_0804C680`, `ChipPackTake` = `sub_080191E2`, `ChipPackCount` = `sub_08019214`
- Change the `BN4_CHIP_CODE_LISTS` note to "4 prize pools of the chip trading machine, via BN4_CHIP_TRADER_POOLS".

## Open questions

- Open the machine in game on each of the four maps and confirm its UI and cost (the PC port, `--save` temp file).
- Class (+5) meaning, and whether the machine also takes BugFrags.
- Does any patch need these pools? Blue Moon/Red Sun version-exclusive and Navi chips are only reachable here if listed: list the ids absent from all four pools before promising a source for them.

**Update 2026-11-29 (`docs/tests/chip-trader.md`):** the machine is the **Chip Trader**, seen in Elec Town2 (Blue Moon):
- the screen is titled "CHIP TRADER";
- you give 10 chips from your pack and get 1 back; it costs no Zenny or BugFrags;
- the chip branch of `startBugFragTrader` is this machine.

Not found yet in Higsby's (only the Number Trader answered there), ColosseumAve or BlackEarth2. They may need a story flag. A per-map dump of the NPC pool would locate them.
