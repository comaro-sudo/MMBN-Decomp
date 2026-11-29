# Miscellaneous opaque tables (task misc-tables, batch 6)

Four opaque `incrom` blocks of the decomp asm, read from `HEAD` (`git show HEAD:MMBN4-Decomp/decomp/asm/<file>`) and,
for the bytes only, from the player's Red Sun US ROM (nothing from the ROM is committed here beyond a few small
values quoted to explain the layout). Addresses are Red Sun US; the Blue Moon US address is given where it moves
(the content is byte-identical there, checked by searching the BM ROM for the RS bytes).

**Verified** = seen in code (address given) or computed from the bytes. **Tentative** = inferred.

| Block | RS | BM | Size | What it is | Status |
|---|---|---|---|---|---|
| A | `0x0801EB58` (`code_01`) | `0x0801EB58` | 472 | 3 colour sets, a tile strip, and six 64-byte weighted-pick tables for a chip dropped when an enemy is deleted | layout verified, drop meaning tentative |
| B | `0x0800C240` (`code_00`) | `0x0800C240` | 429 | 3 x 13 x 11 byte table: a wait time of a Soul Navi's AI by Navi and level | layout verified, meaning tentative |
| C | `0x0810379C` (`code_09`) | `0x081037A8` | 340 | walking paths between nodes of a map screen (game mode 8) | layout verified, which screen tentative |
| D | `0x08049B08` (`code_03`) | `0x08049B10` | 360 | 5 rows of an 18 x 2 BG tile map for the shop's item list | layout verified, meaning tentative |

---

## A. `code_01` `0x0801EB58`, 472 bytes (`0x1D8`)

### Layout (verified from the bytes)

| Offset | Size | Content |
|---|---|---|
| `+0x00` | 3 x 8 | three colour sets of 4 BGR555 colours: `0000 7FFF 14A5 0000` (white), `0000 43F0 14A5 0000` (green: r 0x10, g 0x1F, b 0x10), `0000 421F 14A5 0000` (red: r 0x1F, g 0x10, b 0x10). Colour 2 is the grey `14A5` in all three |
| `+0x18` | 4 | the word `0x0801EB74`, a pointer to the next field (no reader found: the asm has no label at `+0x18`; **tentative**: left over from a record header) |
| `+0x1C` | 30 x 2 | tile-map halfwords, palette 9: `9047 9048 9049 9448 904A 904B 904C 904C 904C 904D` then `904B 904C 904C 904C 904D` repeated, `904E 904F 9050 944F 9051`... (`0x9448` and `0x944F` have the horizontal-flip bit `0x400`). Looks like a 3-part frame strip (left cap, repeated middle, right cap). No reader found: **tentative** |
| `+0x58` | 6 x 64 | six weighted-pick tables of 64 bytes each, at `0x0801EBB0, EBF0, EC30, EC70, ECB0, ECF0` (the asm already has labels `dat_0801EBB0`... for them, and the table of 6 pointers `dat_0801DF9C`) |

The sizes add up: `0x58` + 6 x `0x40` = `0x1D8`.

### Readers (verified)

**The colour sets**: `sub_0801E670` (`0x0801E670`, r0 = set 0 to 2) queues `DmaQueue_PushMode2` of 8 bytes
from `0x0801EB58 + r0*8` to `0x03002B90` (4 colours of the palette staging buffer). Callers: `sub_0801E640`
(set 0, then state byte 4) and `sub_0801E656` (`0x0801E656`), which takes the object's `+0x40` word: if
`(word & 3) == 0` the set is `(word >> 4) & 3` with 3 mapped to 1, i.e. **three states: 0 white, 1 green, 2 red**
(or 3 = green).  `sub_0801E656` is called from three sites in `code_01` (asm lines 19501, 19620, 19652 of `code_01.s`).
What the object is (a flashing marker or gauge) is **tentative**.

**The six pick tables**: `sub_0801DF38` (`0x0801DF38`), called from `sub_0801DE90` (`0x0801DE90`, a test that
decides whether to drop):

1. `sub_0801DE90` decides a category `r4` (0, 1, 2; 3 in a special case) from event flag `(0x00,0x74)`, the object's byte `+0x1D`
   (below `0x46`?), the battle mode flags (`BattleGetModeFlags` bit 8), the mode number (`0xB4..0xB6`, `0xE0..0xE3`,
   `>= 0xF0` ranges) and event flag `(0x04,0x16)`; if it decides to drop it calls `sub_0801DF38` with `r0 = r4*2`.
2. `sub_0801DF38` with `r4 == 3`: the chip is fixed, `0xBC`.
3. Otherwise `r0 += 1` if `2 * HP <= max HP` (the player's HP halves at `+0x24`/`+0x26` of the record at `[sl+0x18]+0x44`),
   so the table is `dat_0801DF9C[2*category + (low HP ? 1 : 0)]`.
4. A random number (`GetSecondaryRNG`) `& 0x3F` picks a byte `b` of that table (a weighted pick: 64 slots). Where the
   drop count byte at `0x0203F6D0` is below 10, it retries once while `b` equals the previous one.
5. The result is `0x3600 | b` (`0x1B << 9 | b`) stored at `[r5+6]` and a second one at `[r5+8]`. That is the
   `id | code_index << 9` chip word of `docs/re/chip-keys.md`: **code index 3** with the flag bits `0b110`.

The chip ids `0xBB..0xC2` (187..194) have the codes `00 01 02 1A` (A, B, C, `*`) in `BN4_CHIP_RECORDS`
(`0x080197EC + 0x2C * id`), so code index 3 is the `*` code: all of them are `*`-code chips (verified in the
records; which chips they are by name is not read: **tentative** that they are the post-battle recovery/bonus
chips the player sees).

### The pick tables (verified, counted from the bytes)

| Table | Slots (value: count of 64) |
|---|---|
| 0, 2, 4 (HP above half; identical) | `BC:12 BD:12 BE:12 BF:12 C0:8 C1:8` |
| 1, 3, 5 (HP at or below half; identical) | `BB:24 BC:3 BD:3 BE:3 BF:3 C0:2 C1:2 C2:24` |

So the three categories use the same data today (probably a leftover of a design with different rates per
category). At half HP or less 75 percent of the picks (48 of 64) are the two ends `BB` and `C2`.

### Proposed macros

```asm
@ include/data_macros.inc
.macro pick_slots id, count      @ `count` consecutive bytes of the chip id
    .rept \count
    .byte \id
    .endr
.endm
.macro bgr555 r, g, b
    .hword (\r) | ((\g) << 5) | ((\b) << 10)
.endm
@ use: bgr555 0,0,0 ; bgr555 31,31,31 ; bgr555 5,5,5 ; bgr555 0,0,0 ...
@ use: pick_slots 0xBC, 12 ; pick_slots 0xBD, 12 ; ...
```

Suggested symbol names: `BN4_ENEMY_DROP_PALETTES`-style names are **not** proposed for the colour sets (the object is not
identified); for the pick tables `BN4_DROP_PICK_TABLES` (`0x0801EBB0`, 6 x 0x40) fits and the pointer table
`dat_0801DF9C` could be `BN4_DROP_PICK_TABLE_PTRS`. Both are tentative on "drop".

---

## B. `code_00` `0x0800C240`, 429 bytes (`0x1AD` = 3 x 143, 143 = 13 x 11)

### Reader (verified)

`sub_0800C208` (`0x0800C208`), called 9 times in `code_00`, about 50 times in `code_02`, and from `code_08`:

```
r4 = NaviStats byte +0x23            (BN4_NAVI_BYTE, 0..12: the Navi / Soul index)
if event flag (0x11, 0x87) is set (sub_080406A4):  return dat_0800C3ED[r4]   (a separate 13-byte table, all 4)
r0 = byte [object+4] * 0x8F
r1 = NaviStats byte +0x25            (0..10)
return dat_0800C240[ byte[obj+4]*143 + r4*11 + r1 ]
```

(`+0x23` as the Navi index is confirmed by `BN4_PROPBOM_STATE`, `0x080EE532`, which reads the same byte and indexes the 13-byte
`BN4_PROPBOM_SPEEDS` table with it.) The callers (e.g. `0x080231BC`, `0x080231E0`) do `BN4_RANDOM_PANEL` (`0x0800F734`),
then `sub_0800C208`, then `sub_0800C9BA(x, y, value)`, which stores x, y and the value (as a halfword) in the AI data
at `+0x86..+0x88` (AI data `+0x70` plus `0x16..0x18`) and starts the AI request 7. So the result is a number given
with a random target panel to a Navi's AI move: **tentative: a wait/delay in frames** (60 frames = 1 s; the values
run 4 to 90, i.e. 0.07 to 1.5 s).

### Layout (verified, computed)

Three tables of 13 rows (Navi 0..12) x 11 columns (`+0x25` 0..10). The three tables are selected by the
object's byte `+4` (0, 1, 2; **tentative**: a difficulty/rank or version of the Navi object). Values in
decimal (the ROM has them as bytes):

Values in decimal (computed from the ROM bytes; the ROM has them as bytes). Row = Navi 0..12, columns = `+0x25` 0..10:

```
Navi  0: 4 x 11                               (table 2: 12 12 12 12 10 10 10 8 8 8 8)
Navi  1: 10 x 11
Navi  2: 50 50 50 50 42 42 42 36 36 36 36
Navi  3: 70 70 70 70 45 45 45 30 30 30 30
Navi  4: 26 26 26 26 24 24 24 20 20 20 20
Navi  5: 30 30 30 30 25 25 25 20 20 20 20
Navi  6: 50 x 11
Navi  7: 20 20 20 20 14 14 14 10 10 10 10
Navi  8: 30 30 30 30 26 26 26 22 22 22 22
Navi  9: 70 70 70 70 64 64 46 54 54 54 54
Navi 10: 90 90 90 90 80 80 80 70 70 70 70
Navi 11: 60 60 60 60 50 50 50 40 40 40 40
Navi 12: 20 x 11
```

Navi 9's `46` in column 6 sits between 64 and 54: probably an oddity of the game's data (tentative).

Facts: tables 0 and 1 are identical (all 143 bytes); table 2 differs from table 1 only in Navi 0 (12 12 12 12 10 10 10 8 8 8 8 instead of 4 x 11; a larger value, so slower if it is a delay). Columns 0-3, 4-6 and 7-10 come in three bands: a higher
`+0x25` always gives a shorter or equal value, so `+0x25` behaves as a level/aggression (verified from the data;
what it is called, tentative). Same bytes in Blue Moon.

The second table, `dat_0800C3ED` (13 bytes, all `04`), is the value used when flag `(0x11, 0x87)` is set (the asm
names it `thunderman_derived`: the function `sub_080406A4` tests that flag; the flag's meaning is **not** read).

### Proposed macro

```asm
.macro ai_wait_row a, b, c      @ 4 + 3 + 4 columns of the band
    .rept 4
    .byte \a
    .endr
    .rept 3
    .byte \b
    .endr
    .rept 4
    .byte \c
    .endr
.endm
```

Navi 9 does not fit it (`64 64 46 54`): write that row with `.byte`. Names: `BN4_NAVI_WAIT` (`0x0800C240`, 3 x 13 x 11)
and `BN4_NAVI_WAIT_FLAT` (`0x0800C3ED`, 13). Tentative.

---

## C. `code_09` `0x0810379C`, 340 bytes (`0x154`)

### What it is (verified)

The paths that a marker object walks between the nodes of a small map. Reader: `sub_081034A0`/`sub_081034F4`/
`sub_081035E4` (`0x081034A0..0x08103630`), the object states of the routine at `dat_08103494`; the state struct is
at `0x0200D908` (the same address that the game-mode routine `sub_08043330` (index 8 of the main jump table
`0x0800032C`, `code_03`) uses as its mode byte, so **this is the screen of game mode 8**; which screen that is,
I did not identify: it sits in the ROM between the art of the bracket (`BN4_BRACKET_TILES` `0x086C4984`) and other
screen art, and the tournament bracket is mode 9 right after it: **tentative: a screen with 5 or 6 spots**).

State bytes (of `0x0200D908`): `+2` the variant (0 or 4, used as a byte offset into a table of 2 words, so
**two variants**), `+5` the destination node (`0x80` none, `0xFF` arrived), `+6` the current node.

Lookup (verified, `0x081034A0`):

```
table  = [0x08103648 + variant]                       ; 2 words: 0x08103650 (variant 0), 0x081036DC (variant 1)
row    = [ [table + current*4] ]                      ; each entry points to a second pointer (+4)
path   = [row + dest*4]                               ; pointer into this block
path[0] = current node, then the nodes to walk, then 0xFF
```

The object moves along straight lines to each node's pixel position at 1 pixel a frame (`[obj+0xC] = 0x10000` in 16.16), using
`Sqrt` and a division; when the length is 0 it takes the next node of the path, and at `0xFF` it sets `+5 = 0xFF` and its state to 8.
The animation is `8 + octant` of the direction (`Atan2_8Bit`), for variant 0; for the other variant it maps through the 8-byte
`dat_08103638` (`0x08103638`).

Node positions: `_081038F0` -> `0x081038F4` (2 words): variant 0 at `0x081038FC` (19 nodes x (x, y) as two s16, `0x4C` bytes) and variant 1 at
`0x08103948` (6 nodes, `0x18` bytes):

```
variant 0 (19 nodes): 0 (219,31)  1 (37,35)  2 (43,66)  3 (197,66)  4 (204,91)   endpoints
                      5 (152,31)  6 (138,44) 7 (126,26) 8 (98,26)   9 (86,44)   10 (122,60) 11 (104,91)
                      12 (80,26)  13 (72,66) 14 (134,66) 15 (148,66) 16 (158,62) 17 (100,60) 18 (92,70)
variant 1 (6 nodes):  0 (130,68) 1 (171,29) 2 (72,54) 3 (45,83) 4 (91,19) 5 (219,53)
```

The screen is 240 x 160, so these are screen positions.

### Layout of the block (verified)

| Offset (from `0x0810379C`) | Content |
|---|---|
| `+0x00` | `FF 00 00 00`: the empty path (current == destination), shared by every diagonal entry (referenced 10 times) |
| `+0x04` to `+0xDB` | the 20 variant-0 paths, one for each ordered pair of different endpoints 0-4, each ends `FF` and is padded with zero bytes to 4: e.g. `00 05 06 07 08 0C 01 FF` = from 0 to 1 through 5, 6, 7, 8, 12 |
| `+0xDC` to `+0x153` | the 30 variant-1 paths, `{from, to, FF, 00}`, 4 bytes each, one for each ordered pair of the endpoints 0-5: the marker goes straight from one to the other |

Paths (variant 0) are the shortest ways along the node graph: the nodes 0-4 are reached through the waypoints
5-18 (an outer lane at y = 26 and y = 66). All paths are symmetric in the node set but listed in each direction.

### Proposed macros

```asm
.macro route_path, from, nodes:vararg
    .byte \from, \nodes, 0xFF
    .balign 4
.endm
.macro route_direct, from, to
    .byte \from, \to, 0xFF, 0x00
.endm
@ use: route_path 0, 5, 6, 7, 8, 12, 1
@ use: route_direct 0, 1
.macro node_xy, x, y
    .hword \x, \y
.endm
```

Names: `BN4_MARKER_PATHS` (`0x0810379C`), `BN4_MARKER_NODES` (`0x081038FC`, 19 + 6 nodes), `BN4_MARKER_PATH_TABLES` (`0x08103648`,
the pointer tree before the block). Tentative until the screen is named.

---

## D. `code_03` `0x08049B08`, 360 bytes (`0x168`)

### Layout (verified from the bytes)

5 records of `0x48` bytes = 36 halfwords = **2 lines of 18 BG tile-map entries** (a 18 x 2 tile map, 8 x 16 glyph pairs: each
column is a tile pair `n` (upper) and `n + 1` (lower)):

- Record `i` uses tiles `0x20*(i+1) .. 0x20*(i+1)+0x1F` (record 0: `0x20..0x3F`, record 1: `0x40..0x5F`, ... record 4: `0xA0..0xBF`).
- Line 1 holds the even tiles, line 2 the odd ones: line 1 `20 22 24 26 28 2A 2C 2E`, then blank, `30`, blank, `32`, then `34 36 38 3A 3C 3E`.
  Columns 8 and 10 of each line are `0` (blank); so 16 pairs of tiles are drawn on 18 columns.
- Palette bits: even records `0x7000` (palette 7), odd records `0x9000` (palette 9); entries are `0x7020`, `0x9040`, ...

### Readers (verified)

- `sub_0804AD04` (`0x0804AD04`): `CopyWords(dat_08049B08 -> 0x0202DE00, 0x168 bytes)`, called at shop-screen set-up
  (two callers in `code_03.s`, lines 38436 and 38942, near `ShopStateOpen` `0x08049E40`; the table sits right
  below `BN4_SHOP_RECORDS` `0x08049CA4`, so it belongs to the shop code).
- `sub_0804AD14` (`0x0804AD14`, r0 = row 0..4, r1/r2 = the item's id and code, r6 = kind): for a row, if a count test is false
  (`sub_08019214` = how many of that chip and code the pack holds, for r6 = 0; `sub_0802D6DC` for r6 != 0), it rewrites the palette
  bits of the first 10 entries of each of the 2 lines of that row at `0x0202DE00 + row*0x48` (offsets `0` and `0x24`): `(entry & 0x0FFF) | 0xA000`
  for even rows, `| 0xB000` for odd rows, i.e. **palette 10 (even rows) or 11 (odd rows)** instead of 7 / 9.
  It is called from the shop's per-row draw (around `0x0804A69E`, with `sub_0804A744`/`sub_0804A7E8`/`sub_0804A870`).

### Meaning (tentative)

The shop's item list shows 5 rows at a time, each a 16-glyph name strip pre-laid-out as a BG tile map (the glyph tiles are
drawn into VRAM by the shop's text routines, `sub_0804A870`); `AD14` recolours the name part (the first 10 entries) of a
row when the item is one the player holds none of (or, for the second kind, the other test): an "already owned / not owned"
colour. I did not confirm which of the two (owned or not owned) gets the new palette in the running game.

### Blue Moon

Same bytes at `0x08049B10`.

### Proposed macro

```asm
.macro shop_row_map, pal, base          @ one record: 2 lines x 18 entries
    .irp line, 0, 1
    .irp k, 0,2,4,6,8,10,12,14
    .hword ((\pal) << 12) | ((ase) + \k + \line)
    .endr
    .hword 0, ((\pal) << 12) | ((ase) + 16 + \line), 0, ((\pal) << 12) | ((ase) + 18 + \line)
    .irp k, 20,22,24,26,28,30
    .hword ((\pal) << 12) | ((ase) + \k + \line)
    .endr
    .endr
.endm
@ use: shop_row_map 7, 0x20 ; shop_row_map 9, 0x40 ; ...
```

The record is a pure function of its index `i` (palette `7 + 2*(i & 1)`, base tile `0x20*(i+1)`), so five macro calls
reproduce it (not assembled here: untested). Name suggestion: `BN4_SHOP_ROW_MAPS` (`0x08049B08`, 5 x 0x48).

---

## Open questions

1. Block A: which object uses colour sets 0-2 and the strip at `+0x1C`; what the six pick tables drop (chip names of ids `0xBB..0xC2`, and the 4 callers of
   `sub_0801DE90`). Needs a RAM probe in a battle that drops.
2. Block B: whether the value is a frame delay, and what object byte `+4` and NaviStats `+0x25` are; flag `(0x11,0x87)`.
3. Block C: which screen is game mode 8 (set the node positions against a screenshot).
4. Block D: whether palettes 10/11 mean "owned" or "not owned".
5. The asm names to propose (not written to `proposed-names.txt`, since this task's output is this one file):
   `BN4_DROP_PICK_TABLES 0801EBB0`, `BN4_NAVI_WAIT 0800C240`, `BN4_MARKER_PATHS 0810379C`, `BN4_MARKER_NODES 081038FC`, `BN4_SHOP_ROW_MAPS 08049B08`.
