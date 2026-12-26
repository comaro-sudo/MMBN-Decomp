# WP-D5: a `*` (wildcard) version of every chip

Plan, 2026-12-25 (owner request: "a wildcard version of every chip, very expensive at the shop, only after unlocking the normal version"). Status: **planned; owner decisions D1–D6 made on 2026-12-25 (§6); §7 step 1 (RE) done 2026-12-25 ([`docs/re/wildcard-chips.md`](../docs/re/wildcard-chips.md)); D7 decided (patch it out); **parts 1-3 built 2026-12-25** (`patch/src/common/wp_d5_wildcard_chips.asm`: `*` in the records, the PA row check, the Free Tournament picks); **the Wildcard Order built and tested in-game 2026-12-25** (`wp_d5_wildcard_shop.asm`, Higsby submenu); **the `*` PA seen in-game 2026-12-25** (three Cannon `*` → GigaCan1, Blue Moon); **player docs written 2026-12-25** (`docs/player-readme-draft.md`, the Spanish draft, `docs/release-notes-draft.md`, `docs/known-issues.md`)**. **V** = verified in the asm, the ROM tables or the 15 community saves. **T** = tentative.

## 1. What the player gets

- Every chip in the game can be owned with the code `*`, and so fits any folder.
- The `*` copies are sold by a new **Wildcard Order** service at Higsby's, at a high price.
- A chip appears there only once the player has obtained that chip in any code (its Library flag), so each `*` copy is a reward for collecting the chip first.
- Normal codes, drops, the Chip Trader and the Number Trader stay as they are.

## 2. Findings that shape the plan (V)

### 2.1 A chip can only hold the codes listed in its record

- Pack slot lookup `sub_080192BC` (RS `0x080192BC`) searches the code among the 4 code bytes `+0..+3` of the chip record (`BN4_CHIP_RECORDS`, `0x080197EC + 0x2C × id`). The pack has one counter per slot (save slot `+0x50`, 12 bytes per chip: 4 × u8 count, then 4 × u16 order stamp).
- A code that is not in the record **falls back to slot 0**. `ChipGive(id, *)` on a chip without `*` would silently add a copy of its first code. So the records must list `*` first.

### 2.2 Every chip has room for `*`

Over the 279 records with Library numbers 1–299 (Program Advances and the 80 empty ids left out; **correction 2026-12-25:** one of them, `0x184`, is a dummy with no codes and a duplicate Library number, so the real chips are **278** and the records changed **191**), counted from the RS ROM (the records are identical in BM):

| Kind | Already has `*` | Has a free code slot | All 4 slots used by letters |
|---|---|---|---|
| Standard (1–150) | 71 | 80 | 0 |
| Secret (151–186) | 10 | 26 | 0 |
| Mega (200+) | 6 | 73 | 0 |
| Giga (280+) | 0 | 13 | 0 |
| **Total** | **87** | **192** | **0** |

So the data change is: in 192 records, write `0x1A` (`*`) into the **first** `0xFF` code slot. The codes stay contiguous (readers that stop at `0xFF` still work). The record size and layout do not change.

### 2.3 Old saves are safe

In all 15 community saves (13 unique: 5 BM, 8 RS, first to fifth playthroughs), for each of the 192 chips, both the count byte and the u16 order stamp of the new `*` slot are 0. So adding `*` gives nobody phantom copies, and no save conversion is needed. (`ChipPackTake` also clears the stamp when a count reaches 0, `sub_080431F0`.)

### 2.4 The chip-order shop already has the right gate, but no room

- Shop 16 (Higsby's chip order, kind 2, [`docs/re/shops.md`](../docs/re/shops.md)) lists 266 chips. `ShopBuildChipOrderList` shows a chip only if its Library flag `0x16C0 + id` (or `0x18C0`/`0x1AC0 + id`) is set. That is exactly the "unlocked the normal version" rule.
- But its stock lives in the save (slot `+0x58`), with quantity 1 per chip, restocked by the Chip Trader. The 0xDC0-byte copy leaves room for only 46 more entries, and a ROM edit reaches new games only.
- Today it sells 18 entries already at `*`. Prices: standard 500–30,000 Z (median 9,400), secret 10,000–20,000, Mega 10,000–30,000. The 13 Gigas are absent except one.
- Wallet cap: 999,999 Z (`AddZenny`, `0x0802D59A`). Prices are u16 × 100 Z, so any price up to 999,900 Z fits.

## 3. Design

### 3.1 Data: add `*` to the 192 records (both versions)

- A build-time tool (`patch/tools/`, Rust per the project rule, or Python inside `build.py` first) reads the player's ROM, finds each real chip without `*`, and emits `org record+slot; db 0x1A` lines. The committed file holds only ids and slot numbers, no ROM bytes.
- A `--check` assertion: after patching, every real chip has `*` exactly once.

### 3.2 A new shop, record 17 "Wildcard Order", stock in ROM

- **Stock:** one 8-byte entry per chip `{type 2, qty 0xFF, id, code 0x1A, 0, price}`, sorted like shop 16 (the record's `+0x1C` field). That is 279 entries (or 192, see §6 D2), about 2.2 KB in free space ([`docs/re/free-space.md`](../docs/re/free-space.md)).
- **Quantities (owner, D6, 2026-12-25):** each standard or secret chip at most **3** `*` copies, each Mega **2**, each Giga **1**. These are copies *bought*, counted for good, not copies owned at the moment. This applies to all 279 chips, including the 87 that already had `*`.
- **Where the bought counts live (V for the space, 2026-12-25):** a 2-bit counter per chip (0–3), 279 × 2 bits = **70 bytes**, kept in an unused stretch of the shop-stock save slot (`+0x58`).
  - Shop 16's list ends at slot 266 (`+0xC50`, type 0). Bytes `+0xC50`–`+0xD8F` (320 bytes) are **zero in both ROMs' `BN4_SHOP_STOCK_INIT` and in all 15 community saves**. Data resumes at `+0xD90`.
  - Place the counters at the far end, `+0xD48`–`+0xD8D`, leaving the start of the gap free in case shop 16 ever grows.
  - Old saves read 0 (nothing bought), so the shop works on them at once. A new game copies the zeros from the ROM table, so the limits restart in a new game (and in NG+ if WP-B5 reuses `NewGameInit`).
  - **V (RE step 1):** nothing writes past slot 266. The list builder stops at the terminator, kind-2 purchases only decrement, `ShopRestockItem` only raises existing entries, and `ShopAddStockList` is dead code (no reference in either ROM).
  - Why not event flags: 545+ flags would not fit safely in the free part of `0x0D00`–`0x10FF`.
- **Stock table in ROM, live copy in EWRAM:** the ROM table holds every entry with qty `0xFF`. When the shop opens, a hook copies it to an EWRAM buffer and, for each Mega or Giga, sets qty = limit − bought (limit 3, 2 or 1 by kind). `ShopTakeStock` then works unchanged on the copy. Shop 17 is kind 2, so a purchase only decrements, and a bought-out entry **stays listed at quantity 0**, as in shop 16 (V). T: how the list draws a quantity-0 entry. T: find a free EWRAM buffer of about 2.2 KB while the shop is open (`0x02026000`, the shop's own work buffer, is a candidate).
- **Hooks (small ASM):**
  1. `ShopInit` (`0x08049DB4`): index 17 → a new 16-byte record in free space (kind 2, shop 16's dialogue pointer, slot count 279). Either relocate `BN4_SHOP_RECORDS` with an 18th entry and repoint its literal(s), or branch on 17.
  2. `ShopGetStock` (`0x0804BC38`): index 17 → the EWRAM copy instead of `[sl+0x58] + record+8`. The copy is built in `ShopStateOpen` (`0x08049E40`) before `ShopBuildChipOrderList` runs.
  3. The buy path (`ShopTakeStock`, `0x0804BC4C`, from `sub_08049FF4` / `sub_0804A1DC`): for shop 17, also add 1 to that chip's bought counter.
  4. `ShopBuildChipOrderList` writes byte `+5` ("new" marker): harmless, since it lands in the EWRAM copy.
- **Gate:** the existing kind-2 Library test. Decide whether to keep the `0x18C0`/`0x1AC0` alternatives or require `0x16C0` only (T: what those two flag ranges mean).

### 3.3 How the player opens it

- **Owner decision (D5, 2026-12-25): option A**, done as a **submenu** (RE step 1): the top menu ("Buy chips" / order / "Cancel") already fills the 3-line box, so the order option opens a new 3-option menu, normal order (`startShop 16`), "Wildcard order" (`startShop 17`, `FB 05 11`) and cancel.
- Scripts to change, the same in both versions: script 8 of archive RS `0x0877D944` / BM `0x0877D3D4` and script 45 of RS `0x0877E0B0` / BM `0x0877DB40` (the two story phases). Each becomes the submenu. New scripts take ids after the last one (45 and 46), e.g. 47–48. One `.tpl` per version, with only those scripts and the new text ([`text-insertion.md`](text-insertion.md), verified round trip).
- The choice appears only once the player has at least one chip in the Library (always true after the start of the game), so no extra gate is needed.
- Not chosen: a new terminal or NPC in Higsby's (WP-D0 NPC lists), or a merchant Navi in a net area.
- Because a menu choice is easy to miss, the player README and the release notes should mention it.

### 3.4 Prices (owner, D3)

| Kind | Rule | Range |
|---|---|---|
| Standard | 10 × its shop-16 price, at least 50,000 Z | 50,000–300,000 Z |
| Secret | 10 × shop-16 price | 100,000–200,000 Z |
| Mega | 10 × shop-16 price | 100,000–300,000 Z |
| Giga | flat | 500,000 Z |

With WP-A2 (Zenny × 1.75), a post-game player earns this in reasonable time, and a full set stays a long-term goal. Each buy is capped by the wallet (999,999 Z).

### 3.5 Program Advances with three `*` chips (owner, 2026-12-25)

Goal: three `*` copies of a PA's chips form the PA, e.g. Cannon `*` `*` `*` → GigaCan1. With the limit of 3 per standard chip (D6), a player can buy exactly one such set per chip.

**How BN4 checks a PA today (V, RS `code_01.s`):**
- `BN4_PA_CHECK` (`0x0801F390`) is the only checker. Both Custom Screen callers (`code_01.s` lines 21118 and 21707) use it. It splits each picked chip into id and code, then tries every recipe of `BN4_PA_LIST` (`0x080212B0`) from each place in the hand.
- There are 37 recipes, all of 3 chips, in two kinds:
  - **Kind 1, listed chips** (8 recipes: LifeSrd ×2, DarkNeo ×2, HeatSprd, P.Driver, PoisPhar, BodyGrd). `BN4_PA_CHECK_LISTED` (`0x0801F4B2`) compares **only the ids**, in order. The Custom Screen already makes the picked chips share a code (or be `*`). So three `*` copies (e.g. Sword `*`, WideSwrd `*`, LongSwrd `*`) should already work. **V (in-game 2026-12-25, Blue Moon, `patch/test/wildcard/pa_battle.py`): Sword `*`, WideSwrd `*`, LongSwrd `*` form LifeSrd; no code change.**
  - **Kind 0, one chip with consecutive codes** (29 recipes: GigaCan1–3, SuprSpr1–3, FlmCros1–3, PitRng1–3, BstFang1–3, PitHoky1–3, MagShok1–3, HeatSprd ×3, BubSprd ×3, TimeBom+, H-Burst). `BN4_PA_CHECK_ROW` (`0x0801F46A`) takes the base code from the first chip, or from the second chip − 1 if the first is `*`. It lets **one** `*` stand in for one missing code. Two or three `*` fail, so `* * *` gives no PA today.

**The fix: rewrite `BN4_PA_CHECK_ROW` in place** (72 bytes at `0x0801F46A`–`0x0801F4B1`, both versions; `code_01` has no RS/BM shift).
- New rule: every chip must be the recipe's chip. `*` codes are skipped. Every other code must fit one run, `code_i − i` the same for each and not negative. All `*` passes.
- **Checked by a model (V, 2026-12-25):** over all 27³ hands of 3 codes, the new rule accepts every hand the old one accepted, rejects nothing new, and adds exactly the 73 hands with two or three `*` (`***`, `**x`, `*x*`, `x**`). `* A B` still fails, as before. Keep this model as an automated test in `patch/test/`.
- Draft (Thumb, 30 halfwords = 60 bytes, fits in place). It keeps the caller's contract: in r3 = recipe, r4 = hand ids (u16, codes at `r4+0x30`); out r0 = 1/0; r3–r7 preserved (the caller reads r3 and r5 afterwards).

```asm
PaCheckRow:                 ; replaces BN4_PA_CHECK_ROW at 0x0801F46A
    push {r5-r7, lr}
    ldrb r5, [r3]           ; n
    lsls r5, r5, #1         ; 2n
    movs r2, #0             ; 2i
    movs r7, #0
    mvns r7, r7             ; base = -1 (not set)
@@loop:
    ldrh r1, [r4, r2]       ; hand id
    ldrh r0, [r3, #4]       ; recipe chip
    cmp r0, r1
    bne @@fail
    adds r0, r2, #0
    adds r0, #0x30
    ldrh r1, [r4, r0]       ; hand code
    cmp r1, #0x1A           ; '*'
    beq @@next
    lsrs r0, r2, #1         ; i
    subs r1, r1, r0         ; b = code - i
    bmi @@fail
    cmp r7, #0
    blt @@set               ; first lettered chip sets the base
    cmp r1, r7
    bne @@fail
@@set:
    adds r7, r1, #0
@@next:
    adds r2, #2
    cmp r2, r5
    bne @@loop
    movs r0, #1
    pop {r5-r7, pc}
@@fail:
    movs r0, #0
    pop {r5-r7, pc}
```

- Pad the remaining 12 bytes. Nothing branches into the middle of the old routine; its only caller is the `bl sub_0801F46A` right after the kind test at `0x0801F3CA` (`code_01.s` line 21506).
- Optional, owner: also let three `*` copies of *different* chips of a kind-0 family count (e.g. Cannon `*`, HiCannon `*`, M-Cannon `*`). **Not planned:** the game has no such recipes.

## 4. Side effects to check (RE before building)

- **Readers of the record codes `+0..+3` (V, RE step 1):** of the 142 `BN4_GET_CHIP` calls, only the **Free Tournament** prize picks (`0x080454E4`, `0x08045540`) change: the 26 secret chips that gain `*` would come as `*` in 25% of prizes. All other readers want `*` (validity, pack slot, pack lists) or stay the same (`sub_080F5DDC` stops at the first `*`). See D7.
- **Library screen:** **V (2026-12-25, BM, PC port):** the Library shows no codes (each card has one empty code box), and a full save still reads Standard 150/150 with the patch. Library completion counts chips, not codes.
- **Program Advances:** `*` copies make PAs easier to build, and §3.5 lets three `*` form one. That is the point of `*`, but it is a balance change.
- **Other readers of the PA tables (V, RE step 1):** none. The 5 `code_02` references are the list's own pointer entries, and `BN4_PA_CHECK` is the only code that reads it.
- **Folder rules** (copies per chip, MB, 5 Mega, 1 Giga) are unchanged. A `*` Giga or Mega is strong: see §6 D1.
- **Shop 16** keeps its own 18 `*` entries. Leave them.

## 5. Tests

- `patch/build.py --check`: the `*` assertion (§3.1) plus the existing checks, in RS and BM.
- `patch/test/`: a save test (`savetool`) that gives `(id, *)` for one chip of each kind and checks the count lands in the new slot, not slot 0.
- In-game (PC port, temp save):
  - the Wildcard Order lists only chips with Library flags;
  - a standard chip can be bought 3 times, a Mega twice, a Giga once, and then it disappears from the list; the limit survives a save and reload;
  - buying one takes the right Zenny, and refuses when you can't pay;
  - the chip shows as `*` in the pack, the folder and the Custom Screen;
  - it combines with any code in a battle;
  - PAs (§3.5): Cannon `* * *` → GigaCan1; Cannon `A * *` and `* * C` → GigaCan1; HeatShot `* * *` → HeatSprd; Sword `*`, WideSwrd `*`, LongSwrd `*` → LifeSrd (kind 1). Regression: Cannon `A B C` and `A * C` still work; Cannon `* A B` and `A B D` still fail.
- A regression run of an old community save: no new chips appear in the pack.

## 6. Owner decisions

| # | Question | Decision |
|---|---|---|
| D1 | Which kinds get `*` | **All kinds**, Mega and Giga included (owner, 2026-12-25) |
| D2 | Sell `*` also for the 87 chips that already have it | **Yes, all 279** (owner, 2026-12-25) |
| D3 | Price rule (§3.4) | **10 × order price, floor 50,000 Z, Giga 500,000 Z** (owner, 2026-12-25) |
| D4 | Gate | **Library flag only**, no post-game condition (owner, 2026-12-25) |
| D5 | Where it opens (§3.3) | **Option A: a third choice, "Wildcard order", in Higsby's chip-order dialogue** (owner, 2026-12-25) |
| D6 | Quantities | **Each standard or secret chip at most 3, each Mega 2, each Giga 1** (owner, 2026-12-25; storage in §3.2). T: secret chips counted with standard, as they are neither Mega nor Giga |
| D7 | Free Tournament prizes coming as `*` 25% of the time for 26 secret chips (§4) | **Patch it out** (owner, 2026-12-25): both picks retry on any code above `Z`, so prizes never come as `*` (this also covers the 10 secret chips that had `*` before; `*` copies now come only from the shop). Built |

## 7. Work order and size

1. ~~RE: readers of the record codes, the Higsby scripts, the PA readers, the save gap~~ **done 2026-12-25** ([`docs/re/wildcard-chips.md`](../docs/re/wildcard-chips.md)). Still open: the meaning of flags `0x18C0`/`0x1AC0`, a free EWRAM buffer of about 2.2 KB (§3.2), and how a quantity-0 entry is drawn.
2. ~~Data: the `*` insertion and its build check~~ **built 2026-12-25** (a checked list in the package; `build.py` checks all 279 chips).
3. ~~Shop 17~~ **built 2026-12-25.** As built, it differs from §3.2: no EWRAM copy (the stock stays in ROM at quantity `0xFF`; the limits are written into the shown list's copies when the shop opens, and the kind-2 buy state decrements those itself); counters indexed by chip id (79 bytes at `+0xD3C`); seen-only chips filtered out (D4). Details in `patch/README.md`.
4. ~~Dialogue~~ **built 2026-12-25** (submenu in scripts 8 / 45, new scripts 200 / 201), seen in-game in both versions.
5. ~~PA row check (§3.5)~~ **built 2026-12-25**, tested in an emulator (`patch/test/wildcard/pa_emu.py`) and **in-game 2026-12-25** (`patch/test/wildcard/pa_battle.py`, Blue Moon, PC port): three Cannon `*` form GigaCan1, vanilla keeps three Cannons. Red Sun too (a forced battle: its net save has no random battles), same result.
6. Tests (§5), then docs: `patch/README.md`, `docs/completion/chips.md`, the player README and the release notes. (S)

Overall size: **M**. No decomp (`decomp/`) change is needed. The patch reads everything from the player's ROM at build time.
