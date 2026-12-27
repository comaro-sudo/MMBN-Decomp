# NaviCust program table (`BN4_NAVICUST_PROGRAMS`)

Status marks: **V** = verified in code (RS addresses, from `git show HEAD:decomp/asm/*.s` and the RS ROM bytes), **T** = tentative. Not checked in the running game (no NaviCust screen comparison done), so every "meaning" below comes from code and from the name/item text archives.

## Layout (V)

`BN4_NAVICUST_PROGRAMS` = RS `0x0804563C`, 189 records x 16 bytes. `NaviCustGetProgram` (`0x08046D9C`): `r7 = table + r0*16`.

- **Index** = inventory item id - `0xC0` (V: `sub_08036218`, `sub_08036504`, `sub_0802D6E8` all do `subs r0,#0xc0` before the call; `sub_080477EC` gives ids `0xC4 .. 0x17B`). Inventory slot (save `+0x54`, indexed by id) holds the count; "give all" adds 9 of each colour that exists.
- **Groups of 4** = one program in up to four colour variants (item id = `0xC0 + 4*group + variant`). Group number = index in `BN4_NAVICUST_NAMES` (`(id-0xC0)>>2`, 48 names, V). Group 0 is `NONE` (four dummy records) and record 188 (`0x17C`) is one extra dummy past the end.
- The **placed-program** list (`sub_08046DAC`, 8 bytes each, 25 slots, save `+0x60`) stores the table *index* in byte 0 (0 = empty). A byte in the 5x5 grid (`+0x5C`) holds placed-slot+1.

| Offset | Meaning | Mark |
|---|---|---|
| `+0` | **Exclusivity group**. 0 = none. `sub_08047380` (bug compile): if another placed program has the same non-zero `+0`, the second one adds 1 to the effect counter `[+4]` of its record. Equal values: SprArmr 1; Shield/Reflect/AntiMagc 5; FlotShoe 6; SneakRun 10; OilBody/Fish/Battery/Jungle 11; Collect 12; AirShoes 13; UnderSht 14; Rush/Beat/Tango 16; HubBatc 18. Reading: you cannot stack two of the same family without a bug. | V (code), T (name "bug") |
| `+1` | **Plus-part flag** (0/1). 1 only for groups 34-46 (Attack+1 ... HP+500). Used for the palette/icon choice when drawing the grid (`sub_08046DF0` area picks a second palette entry when set), for the "is it a plus part" branch of `sub_080473D4` / `sub_0804747x`, and as +1 on the icon index in `sub_081085B8`, `sub_0810A518`, `sub_0810D4B0`. | V flag use, T "plus part" |
| `+2` | 1 for every real program, 0 for the dummy group. No reader found. | T (unused) |
| `+3` | **Colour variant**, 0 = this variant does not exist (not obtainable). 1 White, 2 Pink, 3 Yellow, 4 Red, 5 Blue, 6 Green. Evidence: `sub_080477EC` gives one copy-set only where `+3 != 0` and passes `+3` as the colour to `InventoryAddNaviCust`; `sub_0802D6E8(base id, colour)` searches the four records of a group for `+3 == colour`; icon index = `+3 - 1` (`sub_0810A4FC`: `subs r0,#1; strb r0,[r7,#4]`); `sub_08036218` tests inventory item `0x7F + colour`, which are the six items `SpinWhit, SpinPink, SpinYllw, SpinRed, SpinBlue, SpinGrn` (`0x80`-`0x85`, names from the item archive). The order of 4/5 (Red/Blue) follows those item names; not seen on screen. | V (mechanism), T (colour names) |
| `+4` | **Bug class** 0-10 (what a misplaced program breaks; rules in [navicust-rules.md](navicust-rules.md)). `+4..+7` is the word `0xFFFFFFxx`; only the low byte is read. `sub_08047344` (`NaviCustCompileBugs`) counts placed programs per class into the 16-byte compiled table (save `+0x64`). `sub_08047694(class)` returns min(count,3). Battle start (`sub_08042A58`/`sub_08042A94`) calls, for class 1..15 with count n>0, the handler at `dat_08042B18[class*4 + n]`. Handlers (table `0x08042B18`): class 1 sets battle var `0xD`; 2 -> `0xE`; 3 -> `0xF`; 4 -> `0x1B`; 5 -> `0x15`; 6 -> `0x8`; 7 -> `0x18`; 8 -> `0xA`; 9 -> `0x19`; class 10 (HubBatc) -> `sub_0802D4D4`/`sub_08042EF4`: max HP is halved (min 1) plus the HP bonus word at save `+0x6C`; class 11 handlers are empty. | V (dispatch), T (what each var does) |
| `+5..+7` | always `0xFF`; no reader found | T (padding) |
| `+8` | pointer to the 5x5 shape (25 bytes of 0/1) used for placing (`sub_08047006(index, rotation)` copies it and rotates it via the 4 routines at `0x08047090`) | V |
| `+12` | second shape pointer, identical in content to `+8` for 45 of 46 programs; no reader found. UnderSht (group 13) points to AirShoes' second shape (index 24) instead of its own (25): harmless because it is unread | V (content), T (unused) |

## Programs by group

Columns: first item id, name (archive name), `+0` exclusivity, `+1` plus flag, `+4` class, colour variants present (variant index:colour; W White, Pk Pink, Y Yellow, R Red, B Blue, G Green), shape ids (`+8`/`+12`, index into `BN4_NAVICUST_SHAPES` at 25 bytes each, 118 shapes), number of cells of the shape.

| Item id | Name | `+0` | `+1` | `+4` | Colours | Shapes | Cells |
|---|---|---|---|---|---|---|---|
| `0x0C4` | SprArmr | 1 | 0 | 1 | 3:R | 1/2 | 4 |
| `0x0C8` | Custom1 | 0 | 0 | 3 | 3:B | 3/4 | 5 |
| `0x0CC` | Custom2 | 0 | 0 | 3 | 3:Y | 5/6 | 7 |
| `0x0D0` | MegFldr1 | 0 | 0 | 3 | 1:Pk 3:G | 7/8 | 4 |
| `0x0D4` | MegFldr2 | 0 | 0 | 3 | 3:G | 9/10 | 6 |
| `0x0D8` | GigFldr1 | 0 | 0 | 3 | 0:R | 11/12 | 9 |
| `0x0DC` | FstBarr | 0 | 0 | 1 | 3:W | 13/14 | 5 |
| `0x0E0` | Shield | 5 | 0 | 1 | 3:B | 15/16 | 3 |
| `0x0E4` | Reflect | 5 | 0 | 1 | 3:B | 17/18 | 7 |
| `0x0E8` | AntiMagc | 5 | 0 | 1 | 3:R | 19/20 | 6 |
| `0x0EC` | FlotShoe | 6 | 0 | 4 | 3:G | 21/22 | 6 |
| `0x0F0` | AirShoes | 13 | 0 | 4 | 0:B | 23/24 | 7 |
| `0x0F4` | UnderSht | 14 | 0 | 1 | 0:W | 25/24 | 2 |
| `0x0F8` | SneakRun | 10 | 0 | 5 | 2:Y | 27/28 | 5 |
| `0x0FC` | OilBody | 11 | 0 | 5 | 3:R | 29/30 | 5 |
| `0x100` | Fish | 11 | 0 | 5 | 1:B | 31/32 | 5 |
| `0x104` | Battery | 11 | 0 | 5 | 3:Y | 33/34 | 5 |
| `0x108` | Jungle | 11 | 0 | 5 | 0:G | 35/36 | 5 |
| `0x10C` | Collect | 12 | 0 | 9 | 1:W | 37/38 | 6 |
| `0x110` | Humor | 0 | 0 | 1 | 1:Pk | 39/40 | 2 |
| `0x114` | BustPack | 0 | 0 | 6 | 0:R | 41/42 | 8 |
| `0x118` | BodyPack | 0 | 0 | 1 | 0:B | 43/44 | 14 |
| `0x11C` | HubBatc | 18 | 0 | 10 | 0:W | 45/46 | 13 |
| `0x120` | BugStop | 0 | 0 | 0 | 0:W | 47/48 | 1 |
| `0x124` | SoulClen | 0 | 0 | 0 | 1:W | 49/50 | 9 |
| `0x128` | Rush | 16 | 0 | 7 | 2:Y | 51/52 | 2 |
| `0x12C` | Beat | 16 | 0 | 7 | 0:B | 53/54 | 4 |
| `0x130` | Tango | 16 | 0 | 7 | 1:G | 55/56 | 7 |
| `0x134` | HeatWepn | 0 | 0 | 0 | none | 57/58 | 4 |
| `0x138` | AquaWepn | 0 | 0 | 0 | none | 59/60 | 3 |
| `0x13C` | ElecWepn | 0 | 0 | 0 | none | 61/62 | 4 |
| `0x140` | WoodWepn | 0 | 0 | 0 | none | 63/64 | 4 |
| `0x144` | Invisibl | 0 | 0 | 0 | none | 65/66 | 2 |
| `0x148` | Attack+1 | 0 | 1 | 6 | 0:W 1:Pk 2:Y | 65/66 | 2 |
| `0x14C` | Speed+1 | 0 | 1 | 6 | 0:W 1:Pk 2:Y | 67/68 | 1 |
| `0x150` | Charge+1 | 0 | 1 | 6 | 0:W 1:Pk 2:Y | 69/70 | 1 |
| `0x154` | AttckMAX | 0 | 1 | 6 | 0:W 1:Pk 2:Y | 71/72 | 8 |
| `0x158` | SpeedMAX | 0 | 1 | 6 | 0:W 1:Pk 2:Y | 73/74 | 3 |
| `0x15C` | ChargMAX | 0 | 1 | 6 | 0:W 1:Pk 2:Y | 75/76 | 4 |
| `0x160` | WeapLV+1 | 0 | 1 | 8 | none | 77/78 | 2 |
| `0x164` | HP+50 | 0 | 1 | 2 | 0:W 1:Pk 2:Y | 79/80 | 2 |
| `0x168` | HP+100 | 0 | 1 | 2 | 0:W 1:Pk 2:Y | 81/82 | 3 |
| `0x16C` | HP+200 | 0 | 1 | 2 | 0:W 1:Pk 2:Y | 83/84 | 4 |
| `0x170` | HP+300 | 0 | 1 | 2 | 0:W 1:Pk 2:Y | 85/86 | 5 |
| `0x174` | HP+400 | 0 | 1 | 2 | 0:W 1:Pk 2:Y | 87/88 | 6 |
| `0x178` | HP+500 | 0 | 1 | 2 | 0:W 1:Pk 2:Y | 89/90 | 7 |

Observations (T unless noted):
- Weapon groups 29-33 (HeatWepn, AquaWepn, ElecWepn, WoodWepn, Invisibl) and WeapLV+1 (group 40) have no colour variant at all (all `+3 == 0`): they cannot be given by `InventoryAddNaviCust`/"give all", so they are not normal obtainable parts. Class 0 means no compile-time effect.
- Many programs exist in one colour only (the others are `0`), e.g. SprArmr is only variant 3 (Red). Plus parts exist as variants 0-2 (White, Pink, Yellow), variant 3 is empty.
- Shapes are shared: groups 33 and 34 point to the same two shapes (65/66, a 2-cell vertical bar).

## Callers checked (V)

`sub_080359F8`/`sub_08035A24` (placed program -> colour list, dedupe over 25 entries), `sub_08035B18` loop (lists inventory ids whose `+3 != 0`), `sub_08036218` (owns spinner of the colour), `sub_08036504` (`sub_0802D6DC`: colour-resolved id in inventory), `sub_08046DF0`/`sub_08046E9C` (grid palette), `sub_08047380`/`sub_080473D4`/`sub_08047458`/`sub_080474CC`/`sub_0804753C`/`sub_08047614` (bug compile), `sub_0803DD7x` (colour icon), `sub_080477EC` (give all), `sub_081085xx`/`sub_0810A4xx`/`sub_0810D4xx` (list icons), `sub_0802D6E8` (colour -> id).

## Proposed names (for `docs/re/proposed-names.txt` / macros)

- Record macro `ncp_program excl, plus, colour, class, shapeA, shapeB` with fields `excl_group` (+0), `is_plus` (+1), `flag2` (+2), `colour` (+3), `effect_class` (+4), `shape`/`shape_alt` (+8/+0xC).
- Symbols: `NaviCustColour` enum (White=1 ... Green=6), `NaviCust_EffectHandlers` = `dat_08042B18`, `NaviCustEffectCount` = `sub_08047694`, `NaviCust_GiveAll` = `sub_080477EC`, `NaviCustResolveColourId` = `sub_0802D6E8`.

## Open questions

1. Colour order 4 = Red, 5 = Blue assumed from the Spinner item order; confirm on the NaviCust screen of a save with parts.
2. What battle vars `0xD, 0xE, 0xF, 0x1B, 0x15, 0x8, 0x18, 0xA, 0x19` are (the handlers write `sub_0800D78A(var, value)`; values 0xFF/0xA/6/3/1/4/0xFF/0x1F/1).
3. Who reads `+2` and `+12`, if anyone (maybe only the Wii U / debug code).
4. Placed-program bytes 1-7 (rotation, x, y, compressed?) were not decoded here.

**Update 2026-11-29 (`docs/tests/navicust-colours.md`):** colour order confirmed in-game: 4 = Red, 5 = Blue. About 25 programs were checked on the Navi Customizer list, and all match `+3`. The colour names are now verified. Correction: the NaviCust inventory counts are at save block `+0x14B8 + item id`, not `+0x54`.
