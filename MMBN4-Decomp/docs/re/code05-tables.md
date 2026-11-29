# code_05 opaque blocks: warp tables of net groups 0x8E and 0x94 (task 7, 2026-11-29)

Read with `git show main:MMBN4-Decomp/decomp/asm/code_05.s` and the US ROMs (`roms/bn4_rs_us.gba`). Offsets below are Red Sun; Blue Moon is `+0xC` for both tables (checked: the first 48 bytes of each block are identical at BM `0x75564` and `0x820DC`). **V** = verified from code or bytes, **T** = tentative.

Summary: the two big blocks are **warp (net-link) record tables**, one table per map of a net group. The third block (`0x080892C3`) was shrunk by main to 25 bytes and is not a warp table, see section 4.

## 1. Reader and record layout (V)

- `dat_08075518` (16 pointers, RS `0x08075518`) is the table for **net group `0x8E`** (16 maps). `dat_080820B0` (8 pointers, RS `0x080820B0`) is the table for **net group `0x94`** (8 maps, Undernet). Their enter functions sit in `dat_08026634` (`BN4_MAP_ENTERS`, indexed by group minus `0x80`): index 14 = `sub_08075858`, index 20 = `sub_08082450`.
- Each enter function does `state[0x14] = table[map]`, where `state = [sl+0x14]` is the warp state and `map = [mapstate+5]`. Same code in both, different table.
- `ScriptCmd_startWarp` (`sub_080502CC`, `code_00`) takes that pointer `[state+0x14]` and the cutscene command's byte 2 as the **record index**, and calls `sub_08005664`: it stores `1` at `state+0x10`, `index+1` at `state+0x12`, the pointer at `state+0x14`. The warp itself is `sub_08005572` (`code_00`): it copies **record `([state+0x12]-1)`, 16 bytes, over `state[0..0xF]`**, then loads the player's destination from it.
- Record, 16 bytes little endian:

| Offset | Field | Evidence |
|---|---|---|
| `+0` | destination group (bit 7 set = net; the code XORs it with the current group's bit 7 to see real world <-> net and then saves a return position) | `sub_08005572`: `ldrh r6,[r7]`, low byte to `mapstate+4` (V) |
| `+1` | destination map | same `ldrh`, high byte to `mapstate+5` (V) |
| `+2` | flags: `sub_08005572` does not read it. Seen: `00 08 0C 10 18 1C` | section 3 (T) |
| `+3` | facing on arrival (`1 3 5 7`, and `4` in null records) | `ldrb r4,[r7,#3]` to `mapstate+0x44` (V) |
| `+4` | x, 16.16 (low half always 0: a signed 16-bit value in the high half) | to `mapstate+0x38` (V) |
| `+8` | y, 16.16 | to `mapstate+0x3C` (V) |
| `+0xC` | z, 16.16 (`0`, or `+-0x40`: a raised or lowered level) | to `mapstate+0x40` (V) |

- Null record: `00 00 10 04` then three zero words (group 0, map 0, flags `0x10`, facing 4). It pads maps with fewer links.

## 2. Group 0x8E (V data, T meaning)

Block RS `0x08075558`, `0x300` bytes = 16 maps x 3 records (the decomp's `incrom 0x75559, 0x2FF` plus a first byte it printed as `ms_end`, which is really the first byte of map 0's null record). Destination group is always `0x8E`, flags always `0x08` (null records `0x10`).

| 0x8E map | table entry | records: index: group/map flags dir (x,y,z) |
|---|---|---|
| 00 | `0x08075558` | 0: 00/00 f=10 d=4 (0,0,0); 1: 8E/04 f=08 d=3 (100,-100,0); 2: 8E/05 f=08 d=3 (100,-100,0) |
| 01 | `0x08075588` | 0: 8E/0C f=08 d=3 (100,-100,0); 1: 8E/09 f=08 d=7 (100,92,0); 2: 8E/02 f=08 d=3 (100,-100,0) |
| 02 | `0x080755B8` | 0: 8E/0A f=08 d=1 (-92,-4,0); 1: 8E/04 f=08 d=1 (-92,-4,0); 2: 8E/01 f=08 d=3 (100,-100,0) |
| 03 | `0x080755E8` | 0: 8E/0A f=08 d=7 (100,92,0); 1: 8E/05 f=08 d=1 (-92,-4,0); 2: 8E/0C f=08 d=1 (-92,-4,0) |
| 04 | `0x08075618` | 0: 8E/02 f=08 d=7 (100,92,0); 1: 8E/06 f=08 d=1 (-92,-4,0); 2: 8E/00 f=08 d=7 (100,92,0) |
| 05 | `0x08075648` | 0: 8E/03 f=08 d=7 (100,92,0); 1: 8E/0D f=08 d=1 (-92,-4,0); 2: 8E/00 f=08 d=3 (100,-100,0) |
| 06 | `0x08075678` | 0: 8E/04 f=08 d=7 (100,92,0); 1: 8E/0D f=08 d=3 (100,-100,0); 2: 8E/0E f=08 d=1 (-92,-4,0) |
| 07 | `0x080756A8` | 0: 8E/0B f=08 d=1 (-92,-4,0); 1: 8E/0F f=08 d=1 (-92,-4,0); 2: 8E/09 f=08 d=3 (100,-100,0) |
| 08 | `0x080756D8` | 0: 8E/0A f=08 d=3 (100,-100,0); 1: 00/00 f=10 d=4 (0,0,0); 2: 00/00 f=10 d=4 (0,0,0) |
| 09 | `0x08075708` | 0: 8E/0C f=08 d=7 (100,92,0); 1: 8E/01 f=08 d=7 (100,92,0); 2: 8E/07 f=08 d=3 (100,-100,0) |
| 0A | `0x08075738` | 0: 8E/02 f=08 d=1 (-92,-4,0); 1: 8E/03 f=08 d=1 (-92,-4,0); 2: 8E/08 f=08 d=1 (-92,-4,0) |
| 0B | `0x08075768` | 0: 8E/07 f=08 d=1 (-92,-4,0); 1: 00/00 f=10 d=4 (0,0,0); 2: 00/00 f=10 d=4 (0,0,0) |
| 0C | `0x08075798` | 0: 8E/03 f=08 d=3 (100,-100,0); 1: 8E/09 f=08 d=1 (-92,-4,0); 2: 8E/01 f=08 d=1 (-92,-4,0) |
| 0D | `0x080757C8` | 0: 8E/05 f=08 d=7 (100,92,0); 1: 8E/0E f=08 d=7 (100,92,0); 2: 8E/06 f=08 d=7 (100,92,0) |
| 0E | `0x080757F8` | 0: 8E/06 f=08 d=3 (100,-100,0); 1: 8E/0D f=08 d=7 (100,92,0); 2: 00/00 f=10 d=4 (0,0,0) |
| 0F | `0x08075828` | 0: 8E/07 f=08 d=7 (100,92,0); 1: 00/00 f=10 d=4 (0,0,0); 2: 00/00 f=10 d=4 (0,0,0) |

- Links come in pairs (map 00 record 1 goes to map 04, map 04 record 2 goes back to map 00, and so on).
- The facing/position pair is one of only three combinations: `1` at (-92,-4), `3` at (100,-100), `7` at (100,92). These are the three **entry points** of a comp map (V). Which compass side each is: T.
- Group `0x8E` is the small-comps group (`WtrGodComp1` = `(8E,00)` in the patch notes). Naming each map: T, left to a map atlas.

## 3. Group 0x94, Undernet (V data, T meaning)

Block RS `0x080820D0`: `0x260` bytes of records = 38 records, variable count per map. The last 8 bytes of the decomp's `incrom 0x820D0, 0x268` (`B0 2B 00 03 20 00 00 00`, at `0x08082330`) are **not warp records**: they begin the next structure (the `anim_frame` list at `0x08082338`) and should be split off.

| 0x94 map | table entry | records: index: group/map flags dir (x,y,z) |
|---|---|---|
| 00 | `0x080820D0` | 0: 91/03 f=00 d=3 (6,-360,0); 1: 94/01 f=00 d=7 (-280,440,64); 2: 94/01 f=00 d=7 (-120,408,0); 3: 93/03 f=00 d=3 (364,-472,-64); 4: 94/00 f=0C d=7 (324,-164,0); 5: 94/00 f=0C d=7 (-156,316,0) |
| 01 | `0x08082130` | 0: 94/00 f=00 d=3 (168,-264,64); 1: 94/00 f=00 d=3 (328,-296,0); 2: 92/00 f=00 d=5 (478,-44,0); 3: 94/02 f=00 d=7 (64,288,0) |
| 02 | `0x08082170` | 0: 94/01 f=00 d=3 (136,-264,64); 1: 94/03 f=00 d=7 (-256,480,64); 2: 94/05 f=00 d=1 (-448,-64,0); 3: 88/07 f=08 d=3 (20,-356,0); 4: 94/02 f=0C d=3 (380,-156,0); 5: 94/02 f=0C d=3 (-68,292,0); 6: 94/02 f=0C d=3 (60,-92,0); 7: 94/02 f=0C d=7 (380,-92,0); 8: 94/02 f=0C d=5 (348,-348,0); 9: 94/02 f=0C d=7 (-260,260,0); 10: 94/02 f=0C d=5 (-260,-60,0); 11: 94/02 f=0C d=3 (-260,196,0); 12: 94/02 f=0C d=1 (-4,-444,-64); 13: 94/02 f=0C d=1 (-548,100,0) |
| 03 | `0x08082250` | 0: 94/02 f=00 d=3 (64,-448,0); 1: 94/04 f=00 d=1 (-496,16,0) |
| 04 | `0x08082270` | 0: 94/03 f=00 d=5 (416,-32,64); 1: 94/05 f=00 d=3 (256,-288,64) |
| 05 | `0x08082290` | 0: 94/02 f=00 d=5 (320,-510,-64); 1: 94/04 f=00 d=7 (-16,400,0); 2: 94/06 f=18 d=3 (-78,-434,0); 3: 94/05 f=0C d=3 (44,-44,0); 4: 94/05 f=0C d=1 (-356,356,0) |
| 06 | `0x080822E0` | 0: 94/05 f=1C d=7 (58,198,0); 1: 94/07 f=00 d=3 (-264,-232,0) |
| 07 | `0x08082300` | 0: 94/06 f=00 d=7 (-202,360,0); 1: 94/07 f=0C d=7 (356,76,0); 2: 94/07 f=0C d=7 (-28,76,0) |

- Flags `0x00`: link to another map (also to groups `0x91`, `0x92`, `0x93`) (V pattern).
- Flags `0x0C`: the destination map is **the same map**, so these are teleport spots inside one map; map 02 has ten of them, maps 00 and 05 have two each (V pattern, T meaning, probably the Undernet warp panels).
- Flags `0x08`: the single link out of the Undernet to group `0x88`, map 07 (map 02 record 3). Flags `0x18` and `0x1C` appear once each between maps 05 and 06 (T: a one-way or gated link).
- Coordinates reach +-550, so Undernet maps are much larger than the 0x8E comps (V).

## 4. RS `0x080892C3` (V it is small now, T the rest)

After main's change, `0x892C3` is a 25-byte tail after the `csc_jump` that ends at `0x892C2`, before the map script `0x080892DC`. Three offsets inside it are pointed to from data at `0x892E6`, `0x89306` and `0x8931D` (`50 00 <ptr>` after `7B 88`): `0x892C4` (8 bytes `00 40 FA C0 FF 00 00 08`), `0x892CC` (6 bytes `40 64 61 00 02 08`) and `0x892D2` (10 bytes `04 32 00 40 00 40 00 00 00 08`). I could not decode them as NPC or cutscene bytecode; they look like short parameter blobs of a map-script op `0x50`, whose reader I did not find (T). Left open.

## 5. Proposed macros (`decomp/include/data_macros.inc`, Gemini's area)

```
@ BN4 warp record, 16 bytes: group (bit 7 = net), map, flags, facing, x, y, z (whole units; 16.16 on disk)
.macro warp_rec group, map, flags, facing, x, y, z
    .byte \group, \map, \flags, \facing
    .word (\x) << 16, (\y) << 16, (\z) << 16
.endm
.macro warp_null
    .byte 0x00, 0x00, 0x10, 0x04
    .word 0, 0, 0
.endm
```

Suggested names: `BN4_WARP_TABLES_8E` (`0x08075518`, 16 pointers), `BN4_WARPS_8E` (`0x08075558`, 768 B), `BN4_WARP_TABLES_94` (`0x080820B0`), `BN4_WARPS_94` (`0x080820D0`, 608 B). Each map's record list needs its own label (the pointer table refers to them). An `emit_warps.py` in the style of the other `emit_*` tools can generate them from the ROM bytes.

## 6. Open questions

- Flags byte `+2`: does anything read it?
- Map names, and the compass meaning of the three entry points.
- The `0x50` map-script op and the three blobs at `0x892C4`.
