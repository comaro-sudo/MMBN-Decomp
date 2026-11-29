# BN4_COLL_MASKS (`code_01` 0x08012660, 512 B)

Task 3 of `docs/tasks-claude-agent-2026-11-29.md`. Read from `git show HEAD:...code_01.s` and the US ROMs (RS and BM tables are byte-identical, checked on `bn4_rs_us.gba` and `bn4_bm_us.gba`). No ROM bytes are copied here, only structure and bit meanings.

## Readers (verified)

Only one reader of the table: `sub_08012EF6` (0x08012EF6), its literal `_08012F40` = `dat_08012660`:

```
r0 = side (the object's byte +0x16), r1 = region number
return [BN4_COLL_MASKS + region*8 + side*4]
```

So the table is **regions x 2 sides x one word** (8 bytes a region), indexed `region*8 + side*4`. Side 0 and side 1 are the two teams.

Callers of `sub_08012EF6`:
- `sub_080129AC` (0x080129AC, sets up a collision record r7 for object r5; r1 = what it is, r2 = what it strikes, r3 = the set-up's arg stored at +0xC): `[r7+0x58] = mask(side, r1)`, and if `BN4_TIME_STOP` (0x08007948) is nonzero it ORs `0x00010000` into +0x58; `[r7+0x5C] = mask(side, r2)`. Used by about 100 call sites in code_07 and code_08 (counted by `bl sub_080129AC`).
- `BN4_COLL_REGION_SET` (`sub_08012ED0`, 0x08012ED0): same two lookups, but the second result is stored to `[r4+0x5C]` where r4 is the region number (r2), not the record. Verified from the code (`adds r4,r2,#0` ... `str r0,[r4,#0x5c]`): a quirk or bug of the original (it writes to a tiny address). The record's +0x5C therefore keeps what the earlier set-up stored. The 24 call sites use pairs (1,2) x8, (0x10,2) x9 (+1 with 3), (0x35,2) x6, (4,5) x2, (0x3a,2) x1.

Consumers of the two words (verified): `sub_08012AE0(a, b)` (0x08012AE0) tests `a.+0x5C & b.+0x58`; if nonzero a hit happens (`sub_08012AFC` filters it, `sub_08012D1E` applies it), and it is called both ways for a pair. So **+0x58 = "what I am" (can be hit as), +0x5C = "what I strike"**. `sub_08012AFC` also compares +0x58 against flag constants (`0x01000000`, `0x00010000` time-stop, `0x202`, `0x1008`, `0x0C003000`, `0x3000`, `0x1002`, `0x0C004000`, `0x00100000` vs `0x8000`), which is where the low bits get their meaning.

## Layout (verified)

- Rows 0 to 60 (0x3D rows, 488 B) are masks. Row 0 is all zero (region 0 = nothing). The highest region number any caller passes is 0x3b (59); row 60 equals row 45.
- Rows 61 to 63 (0x12848 to 0x1285F, 24 B) are **not masks**: they are a byte table with values 0 to 9 and nothing points at it (no word 0x08012848..58 in the ROM, none in `datarefs_rs.txt`). Tentative: an unrelated small byte table that follows the masks. Suggest splitting it off as its own 24-byte block (`dat_08012848`).

## Bit meaning

Verified by the code and by the pairs of rows:
- Bits 24-31: **team classes**, four per side. Side 0's classes use the odd bits (25, 27, 29, 31), side 1's the even bits (24, 26, 28, 30). An "I am" word has its own side's bit; a "strike" word has the bits of the *other* side's classes (side 0's strike rows use `0x55` in the top byte, side 1's `0xAA`), so an attack hits the enemy. Examples: region 1 "is" = class 1 (bit 27 for side 0, 26 for side 1; the ordinary hurtable object); region 4 "is" = only class 3 (0x80000000 / 0x40000000; no other bit); region 2 "strikes" = all four classes (0x55/0xAA); region 5 = classes 0-2 (0x15/0x2A, so it misses region 4 objects); regions 3 and 24 = subsets; regions 42 (0x3D/0x3E) and 56 (0x0F) are the same on both sides: they hit both teams (friendly fire).
- `0x10000` (bit 16): the time-stop marker, set by `sub_080129AC` while time is stopped and tested by `sub_08012AFC`.
- Bit 23 (`0x00800000`): set in most strike rows and a few "is" rows (tentative: "can be hit" or the ordinary-attack bit).
- Bits 20-22 (`0x100000`, `0x200000`, `0x400000`): per-side bits, side 0 has `0x400000` where side 1 has `0x200000` (regions 1, 16, 53, 57, 58, 59...); `0x100000` and `0x8000` exclude each other in `sub_08012AFC` (tentative: two opposed panel or element kinds).
- Low 16 bits: kind flags that regions combine: `0x2, 0x4, 0x8, 0x10, 0x20, 0x100..0x800, 0x1000, 0x2000, 0x4000`. Single-bit "is" rows are regions 6, 7, 8, 9, 10, 11, 18, 37, 50...; rows 21 (0xA), 22 (6), 23 (0xE), 25 (0xC), 26 (0x1E), 29 (0x1C) are unions of them. Their meaning (which flag word bit they match) is **tentative** and was not traced further.
- Regions come in (is, strikes) pairs in the callers: (1,2) 42 uses, (4,5) 33, (0xC,0xD) 18, (0x10,2) 22, (0xE,0xF) 8, (0x13,0x14) 6, (0xA,5) 7, then one-offs up to (0x3B,0xD). These counts come from a regex over the `movs r1`/`movs r2` before each call (rough; 12 calls had no visible constants).

The existing note in `names.txt` ("BN6_COLL_MASKS' words but for its bit 0x80, region for region") was not rechecked: no BN6 asm is in this worktree.

## Proposed name and macro

Keep `BN4_COLL_MASKS`, with the length cut to `0x1E8` (61 rows) and the tail named `BN4_COLL_TAIL_BYTES` (0x12848, 24 B, tentative). Macro (in the style of other data macros):

```
.macro coll_region side0, side1   @ one region: its mask for team 0 and for team 1
    .word \side0, \side1
.endm
```

It would be a table of 61 `coll_region` lines indexed by region number. Names for the bits (e.g. `COLL_TIMESTOP = 0x10000`, `COLL_CLASS0..3_S0/S1`) can follow once the low bits are traced. The `incrom` can stay for now (the table lies in code_01's ROM and is data from the player's ROM, so the macro lines would carry ROM values: don't commit them; keep `incrom` or generate at build time).

## Open questions
- What each low-16-bit kind means (trace `sub_08012AFC`'s `0x202`, `0x1008`, `0x3000`, `0x1002`, `0x4000` against the flag word at +0x64).
- Names for the regions (field object, MegaMan, enemy, projectile, ...) by an in-game probe of `[obj+0x58]`.
- Whether the +0x5C store in `BN4_COLL_REGION_SET` is harmless: it targets address (region + 0x5C), the BIOS area, so it is ignored (tentative).
