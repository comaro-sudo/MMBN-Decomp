# Handoff: Gemini to Claude — cprep97 (Mod Card screen and chip detail panels)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep97` (base `c520b9b`).

## Goal & Current Status

Implemented all 14 rows of cprep97 in `MMBN4-Decomp/decomp/src/modern/core_modcard_chipinfo_rom.c`, appended declarations to `modern_api.h` (`/* cprep97 */`..`/* end cprep97 */`), and added unit + call-order tests in `tests/test_modern.c` (0 deletions).

All 14 rows were checked against `HEAD` and `gemini/cprep66`..`gemini/cprep90`; none were duplicates.

## Verified vs Tentative

- **Verified**: All 14 functions traced directly against `asm/code_03.s`; `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.
- **Tentative**: PC port hook wiring for these functions (out of scope for this round).

## Signature Fixes & Register Notes

1. **`0x08035A94` / BM `0x08035A9C` — `RomGbaModCardScreenDrawFrameCb`**: Takes `bgTilemapAddr` (RS `0x086EDC48`) and `panelTableAddr` (RS `0x08035AD0`) as parameters to handle RS/BM literal differences.
2. **`0x08035B00` / BM `0x08035B08` — `RomGbaModCardBuildPartListCb`**: Added `const u8 *rom, u32 romSize` because `sub_08046D9C` returns a ROM pointer (`r7`) whose byte `+3` is checked. `sub_08046DAC` returns `r7` (placed slot pointer) and `sub_0802D4A8` returns `r0` (owned count).
3. **`0x08035B98` / BM `0x08035BA0` — `RomGbaModCardListEntry`**: Leaf returning `0x0201A000 + (index << 2)` in `r0`.
4. **`0x08035D28` / BM `0x08035D30` — `RomGbaModCardScrollOnKeyCb`**: Fixed signature from handoff. `r7` is NOT an input; it is the return value of `sub_08036370`. `r3` (`scrollDir`) IS an input stored at `[r5+0xE]` when `[r5+0x22]` changes. Returns `1` (`r1=1`, Z=0) when `(keys & keyMask) != 0`, else `0` (`r1=0`, Z=1).
5. **`0x08036448` / BM `0x08036450` — `RomGbaModCardCursorSeed`**: Leaf taking `tableAddr` (RS `0x08036460`) for RS/BM portability.
6. **`0x08036A18` / BM `0x08036A20` — `RomGbaBattleHudGaugeSubtractCb`**: Added `slAddr` (reads `[sl+8]` and `[sl+0x24]`). Preserves the asm's `do { ... } while (i < limit)` loop (executes at least once even if `[r5+2] >> 2 == 0`).
7. **`0x08036A50` / BM `0x08036A58` — `RomGbaBattleHudBarDrawCb`**: Added `slAddr` and `barTilemapAddr` (RS `0x086F2D84`); does not dereference `rom` directly.
8. **`0x08037B50`, `0x08037BE4`, `0x08037D94`, `0x08037E74`, `0x08037EE4` — `RomGbaChipDetailDrawSlotA..ECb`**: Share `struct RomGbaChipDetailDrawCalls` (9 callbacks in asm order; `sub_08037BC4` returns `r4` passed to `sub_08037FEC`). Slots A/B/C take `romDataAddr` (RS `0x08036D64`/`0x08036D9C`/`0x08036E0C`) for RS/BM portability; Slots D/E do not need `rom`.
9. **`0x0803863C` / BM `0x08038644` (and second entry `0x08038640` / BM `0x08038648`) — `RomGbaOamBlinkListPushCb`**: Added `slAddr` and `tableAddr` (RS `0x0803867C` or `0x080386BC`) to cover both entries and RS/BM.
10. **`0x080389B8` / BM `0x080389C0` — `RomGbaScreenBeginFadeStateCb`**: Stores `nextState` at `[r5+1]`, plays SFX `0x7F`, starts fade `(0xC, 0x10)`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_modcard_chipinfo_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `cprep97` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc97_*` helpers and `cprep97` test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep97.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep97` alongside cprep91-113 and wire PC port hooks as needed.
