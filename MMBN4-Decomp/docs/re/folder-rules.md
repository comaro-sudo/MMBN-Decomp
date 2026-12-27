# Chip folder rules (size, Mega/Giga limits, RegChip, battle checks)

Claude, 2026-12-27. The rules a chip folder follows, from the code. **V** = read in the code (RS addresses), **T** = tentative (the code is clear, the in-game meaning or a base value is not checked). Sources: `decomp/asm/code_02.s` and `code_03.s`, Gemini's ROM-traced C (`decomp/src/modern/core_chip_limit_rom.c`, `core_navicust_rom.c`), and [save-and-flags.md](save-and-flags.md) for the save layout. The NaviCust side (the programs that raise the limits) is in [navicust-rules.md](navicust-rules.md).

## 1. Layout (V)

- **Three folders of 30 chips each,** at save `+0x4C` (`[sl+0x4C]`). Each folder is 0x3C bytes: 30 halfwords of `chip id | code << 9`, where codes 0–25 are A–Z and 26 is `*`. 4 more bytes follow the third folder.
- **The equipped folder** is the index at `[gs+2]` (`gs = [sl+0x40]`).
- **New Game+ keeps all three folders and the pack** (`NgPlus_BackupFoldersAndPack`, `0x080013B4`; [completion-and-new-game-plus.md](completion-and-new-game-plus.md) §3).
- **Fixed folders:** 12 preset folders of 30 chips at `BN4_PRESET_FOLDERS` (`0x08017CC8`; folder 11 differs in BM). There are also 75 per-battle-mode folder pointers at `BN4_MODE_FOLDER_PTRS` (`0x08018610`), where 0 means the player's folder. Some battle modes use a fixed folder instead of yours.

## 2. Chip classes (V)

The chip record (`BN4_GET_CHIP`, `0x080190D0`, 0x2C bytes) holds the class at `+8`: 0 standard, 1 **Mega**, 2 **Giga**. The other classes (secret, PA, Soul pseudo-chips) don't count against these limits.

## 3. Mega and Giga limits (V for the checks, T for the base values)

- **The limits are battle vars:** the folder's **Mega limit is var `0x13`** and its **Giga limit is var `0x14`** (`[[sl+0x78] + var]`).
- **The NaviCust raises them:** MegFldr1 adds 1 to the Mega limit, MegFldr2 adds 2, HubBatc adds 1, and GigFldr1 adds 1 to the Giga limit, each capped at 10. The base values are set before those programs apply; T: not traced yet (in-game they are expected to be 5 Mega and 1 Giga).
- **Counting:** `sub_08043268(folder)` counts the folder's chips of class 1, and `sub_080432A0(folder)` those of class 2. The argument `0xFF` means the equipped folder.
- **In Folder Edit:**
  - The editor copies the two limits into its state (`[r5+0x1C]` and `[r5+0x1D]`, `code_02` near `0x08031778`).
  - `sub_08031778` and `sub_08031788` compare the counts with them, to refuse adding one more Mega or Giga.
  - **On leaving,** `sub_08034ADC` checks again. If the folder holds more Megas than var `0x13`, or more Gigas than var `0x14`, the editor shows a warning (message `0x58`, or `0x4C` in one mode) and returns to editing (state `0x10`). T: that the player can't leave until it's fixed.
- **In battle** (`0x08008592` / `0x080085F4`, `BattleCheckChipPick*`; the Custom screen's pick gate `BN4_PICK_GATE` `0x08020306`): a picked chip of class 1 is refused when the Megas already used exceed the limit, and the same for class 2 and Gigas. The check is skipped for code `0x1B`. T: what code `0x1B` marks.

## 4. Copies of one chip (T)

`sub_0803174C(chip)` returns a per-chip number, which the editor uses as the copy limit.

| Case | Returns |
|---|---|
| default | 5 |
| the halfword at record `+0x1A` is more than 999 | 1, with a second flag of 1 |
| chip flag `+9` bit `0x02` is set | the `+0x1A` halfword itself, with flag 0 |

T: `+0x1A` is the chip's attack power elsewhere (`CHIP_OFS_DAMAGE`). So the "over 999 → 1" case marks very strong chips, and the third case needs checking in-game. `sub_0804322C(chip, folder)` counts the copies of one chip id in a folder; no direct caller was found (T: called through a pointer).

## 5. RegChip (V)

- **Each folder can have one RegChip,** which always starts in your first hand. Its original slot is at `[gs+0x1D + folder]`, `0xFF` for none. The chip itself is swapped into slot 0 of the folder.
- **MB limit:** the RegChip may cost at most var `0x11` + `[gs+0x18]` MB. T: `[gs+0x18]` is the base MB, which RegUp items raise.
- **After the NaviCust applies** (`sub_08042F60`), a RegChip over that limit is cleared: it swaps back to its slot, and both `[gs+0x1D + folder]` and `[gs+0x1C]` become `0xFF`.

## 6. Anti-cheat checks in battle (V)

- **Chip keys:** a chip id below `0x160` is refused unless its anti-cheat key is valid ([chip-keys.md](chip-keys.md)).
- **The queue sanitizer** (`BattleSanitizeQueuedChip`, `0x0800865C`) replaces a queued chip with `0x184`, the blank chip, in two cases:
  - its key is invalid and it isn't flagged special (queue flag `0x02`, T: PA);
  - it is over the Mega or Giga limit, where a special entry gets one extra.

  Ids `0x0BB`–`0x0C2` are exempt from the limit part.

## 7. Violet Eclipse notes

- **WP-D5** gives every chip a `*` code (code 26) and sells `*` copies; folder rules are unchanged ([plan/wildcard-chips.md](../../plan/wildcard-chips.md)).
- **Duo** (WP-D2) is a 99 MB chip (seen in Folder Edit, [chip-keys.md](chip-keys.md)), so as a RegChip it needs a very high MB limit; in a folder it follows its class like any other chip.
- **To check in-game (T items):** the base Mega and Giga limits; the copy limits from §4 on a few chips (a standard, a Mega, a 1000+ power chip, a flag-`0x02` chip); and whether the Folder Edit warning blocks leaving.
