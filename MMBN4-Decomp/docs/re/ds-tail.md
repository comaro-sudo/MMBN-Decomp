# `dat_08018F10`: two unused battle-folder templates after BN4_DS_POWERS

Claude RE lane, 2026-11-29. Source: the RS US and BM US ROMs (the 448 B are identical in both), `git show HEAD:MMBN4-Decomp/decomp/asm/code_00.s` and `code_01.s`. Mark: **verified** = read in the ROM or the asm; **tentative** = inferred.

## Summary

- **Verified:** `dat_08018F10` (`code_01`, `0x08018F10`-`0x080190D0`, 448 B = 2 x 0xE0) is **not part of `BN4_DS_POWERS`**. `BN4_DS_POWERS` is 44 rows x 22 B = 968 B = `0x08018B48`-`0x08018F10`; the tail starts exactly where it ends.
- **Verified:** the tail is **two copies of one 0xE0-byte structure**, at `0x08018F10` and `0x08018FF0`. It has the layout of the per-side battle structure at RAM `0x020358B0` (one 0xE0 slot per side, indexed by `[r5,#0x16]`, the side) that `code_00` `0x0800E910`-`0x0800EB84` reads.
- **Verified:** nothing in the ROM reads the tail. No 4-aligned word in the ROM points into `0x08018F00`-`0x080190D8` (checked RS US over the whole ROM). The only hit, `0x08019028` at `0x0806E18C`, is inside an NPC script (`code_04d`, the `0x0806E178` script, `npc_set_pos 0x01D8,...` bytes), not a pointer. The magic `0x01234567 0x89ABCDEF` appears only in the two templates (no code has it as a literal). So it is **unreferenced** (dev/debug leftover or an old initial-state template). Tentative: that last reading.
- Related: `NaviPatternInitAll` / `...InitMegaMan` (`0x0800E8DA`, `0x0800E8EC`) fill 0xE0-byte slots with 0xFF at runtime, instead of copying this template.

## Layout of one 0xE0 slot (offsets from the slot start)

| Offset | Size | Template 1 (`0x08018F10`) | Template 2 (`0x08018FF0`) | Meaning |
|---|---|---|---|---|
| +0x00 | 33 x u16 | `01 30 1D 01 01 01 01 32 32 32 32 6B 6B 75 75 31 03 0C 0F 10 74 7A 0D 0E 02 16 13 DD E0 F2 E9 FB CC` | `0x0133` x 33 | chip ids of the folder (list `[0..0x2A)` of u16) |
| +0x42 | u16 | `0x8000` | `0x8000` | entry 33: bit 15 set, id 0 |
| +0x44 | 7 x u16 | `0xFFFF` | `0xFFFF` | empty entries 34-40 |
| +0x52 | u16 | `0x0158` | `0x0158` | entry 41 (the last of 42) |
| +0x54 | u32 | `0x23` (35) | `0x23` (35) | count (read as `[r4,#0x54]` by `0x0800E9B4` and `0x0800EB60`) |
| +0x58 | 8 x 16 B | see below | same | records, one per slot, address `0x020358B0 + side*0xE0 + 0x58 + n*0x10` (`0x0800E9A0`) |
| +0xD8 | 8 B | `67 45 23 01 EF CD AB 89` | same | `0x01234567 0x89ABCDEF` (little-endian), a sentinel after the records |

Record (16 B, all 8 identical in both templates): `u16 0x00FF, u16 4, u16 1, u16 0xFFFF x3, u32 0`. **Tentative:** `0x00FF` is "no chip", `0xFFFF` "none"; field meaning not read.

Notes on the reader code (**verified**, `code_00` asm):
- `0x0800E910` / `0x0800E952`: scan the u16 list (first 0x1E / 0x2A entries), skip `0xFFFF`, skip entries with bit 15 set (`lsls r6,#0x11; bhs`), look the id up with `BN4_GET_CHIP` (`0x080190D0`) and swap the first entry with the first one whose chip-record flag (`+0xE`, bit 0 / bit 1) is set.
- `0x0800E9B4` / `0x0800EB60`: rotate/shuffle the list using the count at +0x54 (the first entry becomes `0xFFFF`, then goes to entry count-1; `0x0800EB60` swaps the first with a random one, `svc #6` is the division).
- `0x0800E994`: returns the u16 at slot +0 of the side (the next chip).

So the slot is the side's **battle folder** (the chips in the order drawn in battle) plus a 8-record table: in line with the `NaviPattern*` names Gemini gave nearby, but those fill save slot +0x7C (also 0xE0 stride); same stride and layout suggest the save's +0x7C slots are this same struct. **Tentative.**

## Template contents (tentative)

- Template 1 is a 33-chip test folder (ids `1, 0x30, 0x1D, 1, 1, 1, 1, 0x32 x4, 0x6B x2, 0x75 x2, 0x31, 3, 0xC, 0xF, 0x10, 0x74, 0x7A, 0xD, 0xE, 2, 0x16, 0x13, 0xDD, 0xE0, 0xF2, 0xE9, 0xFB, 0xCC`).
- Template 2 is 33 copies of chip `0x0133` (307, the chip RS sells in the BugFrag shop 13, see `docs/re/shops.md`; BM sells 305 there, but the template is byte-identical in both ROMs, so it is not a version difference).
- I did not map the ids to names here (see `docs/re/chip-keys.md`).

## Proposed macro / names

Keep it opaque (`incrom`), since it is unreferenced and ROM data. If it is decoded anyway, as a structure macro:

```
.macro folder_slot  c0..c32   @ 33 x .hword, then
    .hword 0x8000
    .rept 7 ; .hword 0xFFFF ; .endr
    .hword 0x0158
    .word  35
    .rept 8 ; .hword 0x00FF, 4, 1, 0xFFFF, 0xFFFF, 0xFFFF ; .word 0 ; .endr
    .word 0x01234567, 0x89ABCDEF
.endm
```

Proposed names (for `proposed-names.txt`): `0x08018F10 data CLAUDE BN4_BATTLE_FOLDER_TEMPLATE_A "unreferenced 0xE0 battle-folder slot template, 33 test chips"`, `0x08018FF0 data CLAUDE BN4_BATTLE_FOLDER_TEMPLATE_B "same, 33 x chip 0x133"`, RAM `0x020358B0 ram CLAUDE BN4_BATTLE_FOLDERS "per-side 0xE0 slots: u16 chips[42], u32 count at +0x54, 8 x 16 B records at +0x58, sentinel at +0xD8"` (the last is tentative).

## Open

- Does the save's +0x7C slot copy this layout exactly? (needs the save loader read.)
- The record fields at +0x58 are not decoded.
- `incrom 0x18F10, 0x1C0` could be split in the asm at `0x18FF0` (two `0xE0` blocks) when Gemini next regenerates.
