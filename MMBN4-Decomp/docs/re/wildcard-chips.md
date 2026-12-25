# RE: WP-D5 wildcard chips, step 1 (2026-12-25)

Research for [`plan/wildcard-chips.md`](../../plan/wildcard-chips.md) §7 step 1. **V** = read in the asm (RS addresses; `code_03` is +8 in BM) or checked on the ROMs and the 15 community saves. **T** = tentative. No ROM text or bytes are copied here: the Higsby dialogue was read from a local TextPet dump, and only its structure is described.

## 1. Higsby's chip-order menu (V)

| | Red Sun archive | Blue Moon archive | Menu scripts | Targets | Chip order |
|---|---|---|---|---|---|
| Story phase A | `0x0877D944` | `0x0877D3D4` | 4 (vertical), 5 (horizontal) | 7 buy / 8 order / 9 cancel | script 8 = `startShop 16` |
| Story phase B | `0x0877E0B0` | `0x0877DB40` | 41 (vertical), 42 (horizontal) | 44 / 45 / 46 | script 45 = `startShop 16` |

- These are the only two `startShop 16` in the game's 794 archives. In each version, the two archives are identical apart from their `@archive` offset.
- Each menu has three options ("Buy chips", the order option, "Cancel") linked by `option` up/down indices, then a `select` with targets `[7, 8, 9, continue]` (or `[44, 45, 46, continue]`).
- The vertical menu already fills the 3-line message box. **So option A is done as a submenu**: the order script (8 / 45) becomes a 3-option menu, normal order (`startShop 16`), wildcard order (`startShop 17`) and cancel. The top menu stays unchanged.
- Free script ids: archive `77D944` ends at script 45 and `77E0B0` at 46. New scripts go after those (e.g. 47–48), and TextPet relocates the grown archive (`plan/text-insertion.md`).

## 2. Readers of the chip record codes (`+0..+3`) (V)

All 142 calls of `BN4_GET_CHIP` (`sub_080190D0`, the only code that loads `BN4_CHIP_RECORDS`) were scanned, following copies of the returned pointer. Readers of the code bytes:

| Routine | What it does with the codes | Effect of adding `*` |
|---|---|---|
| `sub_080063E8`, `sub_0800642C`, `sub_08006462` | Is this code in the record (and owned)? | `(id, *)` becomes valid: wanted |
| `sub_080192BC` (pack slot), `sub_08030698`, `sub_08109AB8` | Index of the code in the record | `*` gets its own slot: wanted |
| `sub_080192E8`, `sub_080301F0`, `sub_080304BC`, `sub_08030754`, `sub_0803D6F8` | Loop over codes until `0xFF`, read pack counts | `*` copies are counted and listed: wanted |
| `BattleResultsGrantReward` (`sub_08021684`) | Gives the reward chip only if its code is in the record | Unchanged: rewards name their code |
| `sub_080F5DDC` | Random code: counts the codes before the first `*` or `0xFF`, picks one; `*` if none | **Unchanged**, because `*` goes after the letters (no record has a gap or a `*` before a letter, checked on all 389) |
| **`FreeTournamentPickSecretChip` (`0x080454E4`) and `FreeTournamentPickMissingSecretChip` (`0x08045540`)** | Random slot `RNG & 3`, retried up to 5 times while it is `0xFF`, else code 0 | **Changes.** The 26 secret chips that gain `*` (all have 3 letters) would come as `*` in 25% of Free Tournament prizes. Owner decision D7 |

## 3. Other readers of the PA tables (V)

The 5 `code_02` references are the entries of `BN4_PA_LIST` itself (pointers to the recipes), not code. The only code that reads the list is `BN4_PA_CHECK` (`code_01.s`, literal at line 21659). Nothing else implements the row rule.

## 4. The save gap for the purchase counters (V)

Shop-stock save slot `+0x58`: bytes `+0xC50`–`+0xD8F` are shop-16 slots 266–305 (of its 320). Slot 266 is the list's terminator (type 0).
- `ShopBuildChipOrderList` (`0x0804BD18`) stops at the first type-0 slot.
- `ShopTakeStock` (`0x0804BC4C`): for kind 0 and 1 shops it shifts the following slots up **to the slot count** (8 for shops 0–15, so within their block). For **kind 2** (`r4` = the record's kind, loaded at both call sites, `code_03.s` lines 39009 and 39127) it **only decrements**, and an entry at 0 stays in the list. Shop 16 is kind 2, so no purchase moves the gap.
- `ShopRestockItem` (`0x0804BBFC`) only raises existing entries with that id.
- `ShopAddStockList` (`0x0804BB78`), the only routine that fills empty slots, is **dead code**: no `bl`, no literal in the asm, and no pointer to it (`|1` or not) anywhere in either ROM.
- With the zeros in both ROM tables and all 15 saves (plan §3.2), `+0xD48`–`+0xD8D` is safe for the 70-byte counter array.

Consequence for the plan: shop 17 is kind 2 too, so a bought-out entry stays listed at quantity 0. The EWRAM copy sets qty = limit − bought and leaves the entry in place. T: how the kind-2 list draws a quantity-0 entry (shop 16 shows them after a purchase, before a Chip Trader restock).
