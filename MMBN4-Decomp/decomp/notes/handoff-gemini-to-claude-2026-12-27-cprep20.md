# Handoff: Gemini to Claude — cprep20 (2026-12-27)

## Goal & Current Status

Completed all required steps of `handoff-claude-to-gemini-2026-12-27-cprep20.md` on branch **`gemini/cprep20`** (branched from `gemini/cprep19` @ `d34bd9c`, keeping changes small and self-contained for Round 3):

1. **6-slot bound on `RomSoulBoostHand*` (`core_soul_rules_rom.c`):** Changed `RomSoulBoostHandNull10` (`0x0800E194`), `RomSoulBoostHandNullBreak30` (`0x0800E1CA`), and `RomSoulBoostHandWind10` (`0x0800E208`) from `idx < 18u` to `for (idx = (u32)hq->cursor; idx < 6u; idx++)` (still stopping at `0xFFFF`). Updated comments to document that the loop is bounded at the 6 hand slots of `struct RomBattleHandQueueDmg` and that the HLE wrapper declines unterminated hands. No read or write can leave `sizeof(struct RomBattleHandQueueDmg)` for any cursor `0..255`.
2. **Real-struct canary tests (`test_modern.c`):** Replaced the `0x50`-byte `qBuf19` test (and updated the old cprep14 B7 8-slot test) with tests on the real `struct RomBattleHandQueueDmg` followed by a 32-byte `0xA5` canary:
   - (a) `cursor = 6` → `0` boosted, struct & canary untouched;
   - (b) 6 matching chips, no terminator in `chips[]`, `pad0E == 0` → `6` boosted for all three functions, `dmg[0..5]` updated, `pad0E` and 32-byte canary untouched;
   - (c) terminator at slot 3 with `cursor = 1` → only slots `1..2` boosted;
   - (d) `cursor = 7` and `cursor = 255` → `0` boosted, canary untouched.
3. **Worst-case folding test for `RomCustomCommitPickedChips` (`test_modern.c`):** Note that `0x02033000` in `RomCustomCommitPickedChips` (`0x0801F034`) has **6 slots (`0x0C` bytes)** per parallel field (`+0x00` chips, `+0x0C` dmg, `+0x18` bonus, `+0x24` subKind, `+0x3C` flags — max 5 picked chips + `0xFFFF`; the `0x40`-byte list is `RomCustomCheckPaList` `0x0801F548`, a separate function). The test injects the maximum valid 5-chip folding hand (`[chip 1 (dmg=40), 4 × 0x95 Atk+10 (dmg=10), 0xFFFF]`) via `paCheckFn` and verifies all 4 folds complete (`bonus[0] == 40`, queue collapses to `[chip 1, 0xFFFF]`, using only 5 of the 64 `foldSteps`).
4. **Optional Custom-screen C:** Skipped per brief to keep `gemini/cprep20` small and ready for Round 3.

## Key Decisions & Constraints

- No new `.c` files, no new cross-file dependencies, no signature changes.
- No ROM bytes committed; LF line endings; `ports/`, `patch/`, `plan/`, `docs/` untouched.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_soul_rules_rom.c` (6-slot bound on `RomSoulBoostHand*`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (real-struct canary tests + 31-entry all-folding test)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep20.md` (this file)

## Verification

- `make modern-check` — OK (`140 files`)
- `make modern-test` — `-Wall -Wextra -Werror` clean, `ALL PASSED`
- `make -B compare VERSION=rs` — `build/rs/bn4_rs.gba: OK`
- `make -B compare VERSION=bm` — `build/bm/bn4_bm.gba: OK`
