# Chip keys: how BN4 checks that a chip is owned

Claude, 2026-11-29. **V** = verified (code with addresses, or seen in the running game). **T** = tentative. Asm read with `git show HEAD:MMBN4-Decomp/decomp/asm/code_00.s`.

## The rule (V)

Two parallel tables of 0x200 bytes, indexed by chip id:

| Table | Where | Meaning |
|---|---|---|
| Seed table | EWRAM `0x02000670 + id`, i.e. byte `0x670 + id` of the saved EWRAM image (**fixed address, not shifted with the save block**) | per-save random bytes; saved and loaded with the image |
| Key table | save block `+0x37CC + id` (`eToolkit[+0x84]`, **inside the relocating block**, base `0x2130 + shift`) | the owner's key for that chip |

`sub_080063C8` (`BN4_CHIP_GATE`, code_00.s ~12142): `ok = ([0x02000670+id] XOR SAVE_XOR_KEY_1) == eToolkit[+0x84][id]`.
`sub_080063B4` (`WriteChipKey`) writes that byte. `SAVE_XOR_KEY_1` is a build constant (`decomp/include/macros.inc`): **`0x64` in Red Sun, `0x47` in Blue Moon.**

Consequences:
- A chip whose key is missing or wrong is treated as not owned: `ChipPackCountById` (`0x0801922C`) returns 0, `sub_08019214`/`sub_080063E8` refuse it, and the Folder list draws **entirely blank** (seen in-game: one bad chip blanks the whole folder view).
- `sub_080065E2` (`CheckChipKeys`) walks the Library flags `0x16C0+i` (gate 1 only), `0x18C0+i` and `0x1AC0+i` (`sub_080065BE`: gate 1, else the second table) and returns 1 on a mismatch. Library flag set but key wrong = cheat detection, so a save edit that sets the Library flag must write the key too.
- Second table (`sub_08006594`, `sub_080065BE`): save `+0x39D0 + id` = `EWRAM[0x19A0 + id] XOR SAVE_XOR_KEY_2` (`0x38` RS, `0x8E` BM), written only for ids whose flag `0x18C0+id` is set. Real saves: all 0x18C0 flags are clear except BM 4891 (147 set, all 147 match with `0x8E`). **It is not needed for the Folder list** (the Folder uses only gate 1). The old recipe's second key was wrong for BM too (`0x38`).
- The same scheme guards items (`0x02000240`, key 0), navi stats etc.

## Why the old recipe failed (T for the cause, V for the fix)

The recipe in `docs/pending/public-chip-art.md` used `0x64` in both versions: wrong for Blue Moon (`0x47`). For Red Sun I could not reproduce "matches some chips only": over all 15 community saves, **every chip with Library flag `0x16C0+id` set matches the rule exactly** (RS `0x64`, BM `0x47`, 100%, 0 exceptions). Only unowned chips mismatch (their key bytes hold leftovers), which is probably what the earlier check saw (it counted all ids, or read EWRAM at the wrong moment). Check script: decode with `savetool.decode`, compare `dec[blk+0x37CC+id]` with `dec[0x670+id] ^ K1`.

## Working recipe (both versions) (V)

On the decoded save image `dec` (`savetool.decode` returns `dec, blk`):

1. `dec[blk + 0x37CC + id] = dec[0x670 + id] ^ K1`, with `K1 = 0x64` (RS) or `0x47` (BM). Read the seed from the **same save's** `dec[0x670+id]` (absolute offset, no `blk`).
2. Folder slot: u16 at `blk + 0x4FC + 2*slot` (folder 1; folders are 30 slots) = `id | code_index << 9` (`code_index` = index of the code in the chip record's 4 code bytes; Duo `0x137` has codes `03 FF FF FF`, so D = 3).
3. Optional (not needed for the Folder): Library flag `0x16C0 + id` (flag bit `0x80 >> (f & 7)` of byte `blk + 0x118 + (f >> 3)`), pack count.
4. Fix the checksum (`sum(dec) + 0x16` RS / `0x22` BM with the field `prog+0x34` zeroed, as `smoke.edit_save` does) and re-scramble.

## Proof in-game (V, `--public` patched ROMs built in this worktree, PC port, headless)

- **Blue Moon**, save `4891` with Duo (`0x137`, D) in Fldr1 slot 5, key `^ 0x47`: Chip Folder (Menu, Chipfldr, LEFT to Fldr1) lists `Duo`, code D, 99 MB, with the emblem icon. Folder Edit (A, A on Fldr1, cursor down 4) shows **Duo's card**: emblem picture, `D`, ATK 200, "Fist of Justice: MetKnuk!". With Library flag omitted: same result. 
- Controls on the same save: no key written: the whole Fldr1 list blank; key written with `0x64` (the old recipe): blank.
- **Red Sun**, save `22565` (Duo in Fldr1, key `^ 0x64`): Chip Folder lists Duo, D, 99 MB, emblem icon. (Folder Edit card not repeated in RS; it was seen earlier with save 4462.)
- Input script used (after the smoke `BOOT`): `1300=START,1306=,1360=A,1366=,1420=LEFT,1426=,1470=A,1476=,1520=A,1526=,1600=DOWN,1606=,1620=DOWN,1626=,1640=DOWN,1646=,1660=DOWN,1666=`, 1760 frames. The BM save starts on Fldr2 (equipped); LEFT goes to Fldr1. RS 22565 starts on Fldr1. Saves with the equipped folder elsewhere need other key presses; pressing A in the menu can equip a folder, so use temp saves only.

## Text for `docs/pending/public-chip-art.md` (for the main session)

> **Chip-key recipe (corrected 2026-11-29, `docs/re/chip-keys.md`).** `save[blk+0x37CC+id] = save[0x670+id] ^ K1`, where `0x670+id` is an absolute offset in the decoded EWRAM image (not relative to the block) and `K1` is `0x64` in Red Sun and **`0x47` in Blue Moon**. The second table (`+0x39D0`) is not needed for the Folder. Seen in-game: Duo in a Blue Moon folder (save 4891) shows its list icon and its Folder Edit card; Red Sun shows it in the Chip Folder list.
