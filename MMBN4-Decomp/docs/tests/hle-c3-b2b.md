# Plan C-3 batch 2b (N13): the callers cprep6-12 unblocked

The hook harness, the per-call proof, the fuzz and the diff are those of [hle-c1.md](hle-c1.md) and [hle-c2.md](hle-c2.md). Base: N7 + cprep9-12 (`617bcf2`).

## 2026-12-27, part 1: status rows and the Custom Screen draw path

**Result:** 45 functions hooked (409 rows on this branch). Red Sun and Blue Moon addresses are the same except `BattleIsDemoOrLockedFlag` (`+8`).

| Area file | Functions |
|---|---|
| `status_effects.c` (11) | `ZeroFillByHalfword` `0x08000918`, `StatusPanelBitOr`/`Clear` `0x08012968`/`2980`, `BattleIsBlockedByState` `0x08007A12`, `BattleIsDemoOrLockedFlag` `0x080406A4`, `BattleCanShowAddButton` `0x08007E4E`, `StatusApplyPanelShape` `0x08012894`, `StatusBeginStep` `0x08012D62`, `StatusApplyMoodDamage` `0x080131E4`, `StatusSpawnAilmentVfx` `0x080133CE`, `StatusCheckCounterHit` `0x08013410` |
| `custom_screen.c` (34) | the draw queue `0x080078A8`; the tilemap copy and fill `0x08001DFC`/`1E18`; the hand, slot-frame, cursor, gauge, button, icon and preview redraws (`0x0801ED74`..`0x0801FE78`); the chip pick gates `0x08008592`, `0x080085F4`, `0x080202D6`, `0x08020306`; `0x08007ECA`, `0x08020340`, `0x0801E89C`, `0x0801EA9A`, `0x0801EB06`, `0x0801F8BC` |

Composite wrappers are written call by call (`HleNest` in `hle_util.h`): pushes, pops and flags as the asm's, callees run through their own hooks. Rows whose cost does not vary are charged their `--hle probe` median (`HLE_FIXED`); the rest are own estimate + callees.

New decomp C: `core_tilemap_iwram_rom.c` (the shadow map is in IWRAM, which `core_tilemap_rom.c` does not write).

### Declined inputs (the asm runs)

| Function | Declined |
|---|---|
| any composite | sp outside IWRAM `0x03000200`..`0x03008000`; a callee declines (RAM is restored for the rows that write before calling) |
| `BattleCheckChipIcon` and the rows that call it | Mega/Giga limit exceeded (the C refuses the chip, the asm passes it) |
| `BattleCheckChipIcon`, `BattleCheckChipPickWithCode` and the rows that call them | the C's verdict differs from the asm's: on this base the C has the two games' chip keys swapped (0x64 is Red Sun, 0x47 Blue Moon; fixed in Gemini's cprep23), so **most real calls run the asm** until that C is merged. Part 1's commit passed the key the other way round; part 2 removes that |
| `ZeroFillByHalfword` | inputs outside the C's range (2 calls per run) |
| `StatusSpawnAilmentVfx`, `StatusCheckCounterHit` | the paths through optional callbacks |
| `IwramBgCopyTilemap1`, `BgFillRect` | width or height outside 1..64, layer above 3, position outside -64..127, map outside IWRAM, odd source |

`--hle check` logs up to 8 KB per call for the two tilemap routines (`hle_core.c`): a whole-screen copy is over the usual 1,024 bytes.

### Gate

| Check | Result |
|---|---|
| `--hle check` fuzz (300 per function), Red Sun walk and Blue Moon battle | 409 functions, 0 bad |
| One mutation per new function | 45/45 caught |
| Corpus check: RS walk, BM battle, RS forced | 409 functions, 0 bad in each |
| `--diff --hle all` | converged in all three: 6..2185, 6..1727, 6..802 (the base's own ranges) |
| `gcc -Wall -Wextra` syntax, `ports/common/hle/*.c` | no warnings |
| `make modern-check`, `modern-test`, `compare` RS and BM | OK (141 files), ALL PASSED, both OK |
| Smoke `-k hle`, Python and Rust | PASS, identical line: 2,476,787 calls of 409 functions, the 159 required reached |

Rows marked `required` are those both battle runs reach; the walk reaches only the tilemap copy and `ZeroFillByHalfword`.

### Not done (follow-up)

`0x0805397C` (glyph renderer) and `0x0801FC40`, so `0x0801FC00`'s chip path; `0x0801EA1E`, `F034`, `F226`, `F242`, `F29A`, `F674`, `F73C`, `F8D6`; `0x0801F548` (calls the unhooked `F390`); `0x0800AB88`, `0x0800BFFE`; `0x0801E96C` (blocked). N2's `0x08013568`/`3588` wrappers still zero their frame inline (same result as the `ZeroFillByHalfword` hook).

## 2026-12-27, part 2: the Custom Screen's input paths

**Result:** 4 more functions (413 rows on this branch), all in `custom_screen.c`.

| Function | Address | Hooked |
|---|---|---|
| `CustomHandleInput` | `0x08020350` | no key, SELECT, Up/Down that find no slot; `--hle probe` median 144 cycles, about 3,500 calls per battle |
| `CustomRedrawChipWindow` | `0x0801FC00` | the OK, ADD and frame previews |
| `CustomCursorNameBank` | `0x0801FDA4` | all (`0x080205C6`'s helper) |
| `CustomOpenSubmenuState` | `0x080205B8` | all |

### Declined inputs

| Function | Declined | Why |
|---|---|---|
| `CustomHandleInput` | A, B, R, L, START; a D-pad move that lands on a slot; Left/Right | these reach `PlaySoundEffect`, `OpenCustomDialogue` or the shuffle |
| `CustomRedrawChipWindow` | the chip preview (phase 4 with no Unite) | `0x0801FC40` and the glyph renderer `0x0805397C` have no hook |

### Gate

| Check | Result |
|---|---|
| `--hle check` fuzz (300 per function), Red Sun walk and Blue Moon battle | 413 functions, 0 bad (the whole branch, part 1 included) |
| One mutation per new function | 4/4 caught; the 7 pick-gate rows of part 1 again after the key change, all caught |
| Corpus check: RS walk, BM battle, RS forced | 413 functions, 0 bad in each |
| `--diff --hle all` | converged in all three: 6..2185, 6..1727, 6..802 (the base's own ranges) |
| `gcc -Wall -Wextra` syntax, `ports/common/hle/*.c` | no warnings |
| Smoke `-k hle`, Python and Rust | PASS, identical line: 2,501,424 calls of 413 functions, the 161 required reached |

No decomp C changed in part 2.
