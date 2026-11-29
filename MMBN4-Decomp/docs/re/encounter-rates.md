# BN4 encounter rates (`BN4_ENCOUNTER_RATES`, `0x080189E8`) and the table it indexes (`0x08018960`)

Task 2 of `docs/tasks-claude-agent-2026-11-29.md`. Written 2026-11-29 by a parallel Claude agent. Sources: the US Red Sun and US Blue Moon ROMs, and `git show HEAD:MMBN4-Decomp/decomp/asm/code_09.s` / `code_03.s`. Marks: **V** = verified in code or data, **T** = tentative. Nothing was run in the emulator.

## 1. Summary

- `BN4_ENCOUNTER_RATES` is 22 groups x 16 bytes (group `0x80`..`0x95`, one byte per map). Each byte is a **rate class** 0..7. Class 7 means no random encounters. **V**
- The class picks a **column** of a second table, `dat_08018960` (17 rows x 8 bytes, `0x88` B, right before the rates). The row is how long the player has walked since the last battle. The byte read is a threshold out of 32. **V**
- Both tables are byte-identical in US Red Sun and US Blue Moon. **V**
- Lower class number = more encounters. Class 0 is the highest rate, class 6 the lowest, class 7 none. **V** (data, section 3)

## 2. Readers

Only one function reads either table: `sub_080F5370` = `BN4_ENCOUNTER_CHECK` (`code_09`, `0x080F5370`..`0x080F5440`), called by the map loop every frame (`0x080053E6`). Its literal pools: `_080F5764` = `dat_080189E8` (the rates) and `_080F5768` = `dat_08018960` (the chance table, read at `0x080F53BE`). A second pool word for `dat_080189E8` sits at `0x080F5444` with no `ldr` aiming at it (**T**: a leftover duplicate). No C code or other asm refers to either table. **V** (grep over `decomp/asm` at HEAD)

### The check, step by step (**V** unless noted)

r7 = `[sl+0x40]` (the map object: `+4` group, `+5` map), r6 = `[sl+0x44]` (the walking state).

1. `group = r7[4]`. If `group < 0x80` (not the net) return 0 (no battle).
2. `r1 = r6.h[0x26] - r6.h[0x28]`. If `r1 < 0x40` return 0. Else `r6.h[0x28] = r6.h[0x26]`. So a check happens once every 0x40 units of the counter at `+0x26`. The notes call them steps (**T**: the writer of `+0x26` was not traced).
3. `class = BN4_ENCOUNTER_RATES[(group - 0x80) * 16 + r7[5]]`. If `class == 7` return 0.
4. If battle var `0x15` is nonzero (`sub_0800D792(0x15)`), `class = 0`. Var `0x15` is set to 1 by every NaviCust effect-class 5 handler (`dat_08042B18[5*4+1..3]` = `0x08042D3C`, `0x08042D58`, `0x08042D74`; see `docs/re/navicust-programs.md`). Effect class 5 (record byte `+4` at `0x0804563C`) is SneakRun, OilBody, Fish, Battery and Jungle. **V** for the code path. **T / odd**: class 0 is the highest rate, so these programs would raise the rate, which looks backwards for SneakRun. Check in-game.
5. `row = min(r6.h[0x26] >> 6, 16)`. `threshold = dat_08018960[row * 8 + class]`.
6. `rng = GetRNG() & 0x1F`. If `rng >= threshold` return 0. So the chance is `threshold / 32`.
7. If `[r6+0x44] != 0`, a second RNG (`GetPositiveSignedRNG`, bit 0) passes, and `[r6+0x48]` is nonzero with its top byte `== 8` (a ROM pointer), that value is stored as the battle record (`[r7+0x2c]`) and the check ends (**T**: a fixed or scripted battle record).
8. Otherwise the record is rolled by `BN4_ROLL` (`0x080F5448`) with the element mask from battle var `0x17`; an empty result retries with mask `0x1F`. Var `0x17` is set by `dat_08041A50[15..18]` (`sub_08041BF0/C00/C10/C20`) to the masks 2, 4, 8, 0x10 (**T**: the elemental programs).
9. If `[r6+0x40] != 0` or battle var `0x16` is nonzero (set by `sub_08041BE4`), the counters at `+0x26` and `+0x28` are zeroed when `(r6.h[0x16] + 4) / 5 > BattleGetBackgroundOrMode(record)`. In every case the record is returned and the battle starts. (**T** on the meaning: looks like a level-versus-enemy check that resets the step counter.)

## 3. What a class means

`dat_08018960`: 17 rows (row = counter >> 6, capped at 16) x 8 columns (class). Value = encounters out of 32 per check, shown with its percentage.

| Row | Class 0 | Class 1 | Class 2 | Class 3 | Class 4 | Class 5 | Class 6 | Class 7 |
|---|---|---|---|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 2 | 6 (18.8%) | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 3 | 7 (21.9%) | 1 (3.1%) | 0 | 0 | 0 | 0 | 0 | 0 |
| 4 | 8 (25.0%) | 2 (6.2%) | 1 (3.1%) | 0 | 0 | 0 | 0 | 0 |
| 5 | 9 (28.1%) | 3 (9.4%) | 2 (6.2%) | 1 (3.1%) | 0 | 0 | 0 | 0 |
| 6 | 10 (31.2%) | 4 (12.5%) | 3 (9.4%) | 2 (6.2%) | 1 (3.1%) | 0 | 0 | 0 |
| 7 | 11 (34.4%) | 5 (15.6%) | 4 (12.5%) | 3 (9.4%) | 2 (6.2%) | 0 | 0 | 0 |
| 8 | 12 (37.5%) | 6 (18.8%) | 5 (15.6%) | 4 (12.5%) | 3 (9.4%) | 1 (3.1%) | 0 | 0 |
| 9 | 13 (40.6%) | 8 (25.0%) | 6 (18.8%) | 5 (15.6%) | 4 (12.5%) | 2 (6.2%) | 0 | 0 |
| 10 | 14 (43.8%) | 10 (31.2%) | 8 (25.0%) | 6 (18.8%) | 5 (15.6%) | 3 (9.4%) | 0 | 0 |
| 11 | 15 (46.9%) | 12 (37.5%) | 10 (31.2%) | 8 (25.0%) | 6 (18.8%) | 4 (12.5%) | 0 | 0 |
| 12 | 16 (50.0%) | 14 (43.8%) | 12 (37.5%) | 10 (31.2%) | 8 (25.0%) | 5 (15.6%) | 0 | 0 |
| 13 | 18 (56.2%) | 16 (50.0%) | 14 (43.8%) | 12 (37.5%) | 10 (31.2%) | 6 (18.8%) | 0 | 0 |
| 14 | 20 (62.5%) | 18 (56.2%) | 16 (50.0%) | 14 (43.8%) | 12 (37.5%) | 8 (25.0%) | 2 (6.2%) | 0 |
| 15 | 26 (81.2%) | 20 (62.5%) | 18 (56.2%) | 16 (50.0%) | 14 (43.8%) | 10 (31.2%) | 6 (18.8%) | 0 |
| 16 | 28 (87.5%) | 26 (81.2%) | 20 (62.5%) | 18 (56.2%) | 16 (50.0%) | 12 (37.5%) | 12 (37.5%) | 0 |

Reading it (**V** from the data):

- Rows 0 and 1 are all zero: no encounter until the counter is past 2 x 0x40 = 128 units after the last battle or reset.
- Class 0 starts at row 2 (6/32), class 1 at row 3, class 2 at row 4, class 3 at row 5 (1/32), class 4 at row 6, class 5 at row 8, class 6 at row 14 (2/32). Column 7 is always 0, and the code never reads it for class 7 (it returns at step 3).
- Each class is the one before it shifted about one row later with a lower peak. At row 16 the chances are 87.5, 81.3, 62.5, 56.3, 50, 37.5 and 37.5% for classes 0..6.
- If the counter is steps (**T**), a class-3 map has no encounter before about 320 steps, then the chance per check (every 64 steps) climbs from 3% to 56%.

## 4. Rate class per map (same in RS and BM)

Group = `r7[4] - 0x80`, map = `r7[5]`. Maps past a group's real maps still have a byte (padding with 3, 5 or 6). Group names are from `decomp/notes/re06-encounters.md` and given only for `0x90`..`0x94` (**T**; the names for the lower groups there look shuffled, so they are left out).

| Group | Name (T) | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | A | B | C | D | E | F |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `0x80` |  | 6 | 6 | 5 | 5 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x81` |  | 6 | 6 | 6 | 6 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x82` |  | 6 | 6 | 6 | 6 | 6 | 5 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x83` |  | 6 | 6 | 6 | 6 | 4 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x84` |  | 6 | 6 | 6 | 6 | 6 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x85` |  | 6 | 6 | 6 | 6 | 6 | 6 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x86` |  | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x87` |  | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x88` |  | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 |
| `0x89` |  | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x8A` |  | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x8B` |  | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x8C` |  | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 3 | 3 | 3 |
| `0x8D` |  | 5 | 5 | 5 | 5 | 5 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x8E` |  | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x8F` |  | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| `0x90` | ACDC | 5 | 5 | 5 | 7 | 7 | 7 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 |
| `0x91` | Town | 6 | 6 | 6 | 6 | 7 | 7 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 |
| `0x92` | Park | 6 | 6 | 6 | 7 | 7 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 |
| `0x93` | Netopia / NetFrica / Sharo / YumLand | 6 | 6 | 6 | 6 | 7 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 |
| `0x94` | Undernet / BlackEarth | 6 | 6 | 6 | 6 | 6 | 6 | 6 | 6 | 7 | 7 | 7 | 7 | 7 | 5 | 5 | 5 |
| `0x95` | (no table in re06) | 6 | 6 | 6 | 7 | 7 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 5 |

Groups that stand out (**V**):

- `0x88` is class 7 on all 16 maps: no random encounters.
- `0x86`, `0x87`, `0x89`, `0x8B`, `0x8E` and `0x8F` are class 3 everywhere.
- `0x80`..`0x85` start with class 6 (and some 5 or 4) on the first maps, then 3.
- `0x8A` is class 5 on maps 0..8, `0x8C` on maps 0..12, `0x8D` on maps 0..4; the rest is 3.
- The net areas `0x90`..`0x95` use only classes 5, 6 and 7 (7 on a few maps, for example `0x90` maps 3..5 and `0x94` maps 8..12), so the overworld nets have a low rate.
- Group `0x95` has rates, but `re06-encounters.md` lists encounter tables only for `0x80`..`0x94` (**T**: unused or empty).

## 5. Proposed data macro

The 352 bytes are 22 rows of 16, so a row macro keeps the byte values and makes the table readable:

```
@ BN4_ENCOUNTER_RATES: one row per net group (0x80 + n), one rate class per map (7 = none)
.macro enc_rates c0, c1, c2, c3, c4, c5, c6, c7, c8, c9, cA, cB, cC, cD, cE, cF
    .byte \c0, \c1, \c2, \c3, \c4, \c5, \c6, \c7, \c8, \c9, \cA, \cB, \cC, \cD, \cE, \cF
.endm

dat_080189E8:   @ BN4_ENCOUNTER_RATES
    enc_rates 6, 6, 5, 5, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x80
    enc_rates 6, 6, 6, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x81
    enc_rates 6, 6, 6, 6, 6, 5, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x82
    enc_rates 6, 6, 6, 6, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x83
    enc_rates 6, 6, 6, 6, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x84
    enc_rates 6, 6, 6, 6, 6, 6, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x85
    enc_rates 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x86
    enc_rates 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x87
    enc_rates 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7    @ group 0x88
    enc_rates 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x89
    enc_rates 5, 5, 5, 5, 5, 5, 5, 5, 5, 3, 3, 3, 3, 3, 3, 3    @ group 0x8A
    enc_rates 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x8B
    enc_rates 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 3, 3, 3    @ group 0x8C
    enc_rates 5, 5, 5, 5, 5, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x8D
    enc_rates 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x8E
    enc_rates 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3    @ group 0x8F
    enc_rates 5, 5, 5, 7, 7, 7, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5    @ group 0x90
    enc_rates 6, 6, 6, 6, 7, 7, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5    @ group 0x91
    enc_rates 6, 6, 6, 7, 7, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5    @ group 0x92
    enc_rates 6, 6, 6, 6, 7, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5    @ group 0x93
    enc_rates 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 5, 5, 5    @ group 0x94
    enc_rates 6, 6, 6, 7, 7, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5    @ group 0x95
```

Optional names: `.equ ENC_RATE_HIGHEST, 0`, `.equ ENC_RATE_LOWEST, 6`, `.equ ENC_RATE_NONE, 7` (**T** names).

The companion table (now an opaque `incrom 0x18960, 0x88` in `code_01`) in the same style:

```
.macro enc_chance a, b, c, d, e, f, g, h
    .byte \a, \b, \c, \d, \e, \f, \g, \h
.endm

dat_08018960:   @ BN4_ENCOUNTER_CHANCE (row = counter >> 6, column = rate class; value / 32)
    enc_chance 0, 0, 0, 0, 0, 0, 0, 0    @ row 0
    enc_chance 0, 0, 0, 0, 0, 0, 0, 0    @ row 1
    enc_chance 6, 0, 0, 0, 0, 0, 0, 0    @ row 2
    enc_chance 7, 1, 0, 0, 0, 0, 0, 0    @ row 3
    enc_chance 8, 2, 1, 0, 0, 0, 0, 0    @ row 4
    enc_chance 9, 3, 2, 1, 0, 0, 0, 0    @ row 5
    enc_chance 10, 4, 3, 2, 1, 0, 0, 0    @ row 6
    enc_chance 11, 5, 4, 3, 2, 0, 0, 0    @ row 7
    enc_chance 12, 6, 5, 4, 3, 1, 0, 0    @ row 8
    enc_chance 13, 8, 6, 5, 4, 2, 0, 0    @ row 9
    enc_chance 14, 10, 8, 6, 5, 3, 0, 0    @ row 10
    enc_chance 15, 12, 10, 8, 6, 4, 0, 0    @ row 11
    enc_chance 16, 14, 12, 10, 8, 5, 0, 0    @ row 12
    enc_chance 18, 16, 14, 12, 10, 6, 0, 0    @ row 13
    enc_chance 20, 18, 16, 14, 12, 8, 2, 0    @ row 14
    enc_chance 26, 20, 18, 16, 14, 10, 6, 0    @ row 15
    enc_chance 28, 26, 20, 18, 16, 12, 12, 0    @ row 16
```

Suggested `names.txt` lines (for Gemini to merge; not edited here):

```
08018960 08018960 rom    CLAUDE       BN4_ENCOUNTER_CHANCE             17 rows x 8 bytes: row = counter >> 6 since the last battle (cap 16), column = rate class; value / 32 = chance per check
080189E8 080189E8 rom    CE           BN4_ENCOUNTER_RATES              16 bytes per net group (group - 0x80), one per map: its rate class 0..6 (0 most frequent), 7 none
```

## 6. Open questions

1. Unit of `[r6+0x26]` (steps or frames): find its writers. The 64-unit check spacing depends on it.
2. Does a class-5 NaviCust program really force the highest rate? Test in-game on a class-6 map with SneakRun placed.
3. The `0x080F5444` duplicate pool word.
4. Meaning of `[r6+0x40]`, `[r6+0x44]`, `[r6+0x48]` and `[r6+0x16]` (steps 7 and 9).
