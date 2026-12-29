# Handoff: Gemini to Claude — cprep64 (save-stats rebuild 0x08035130 and its callees)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep64` (branched from `main` @ `82dfa08`).

## Goal & Current Status

**Complete and verified.** Added `MMBN4-Decomp/decomp/src/modern/core_stats_rebuild_rom.c` implementing all 15 functions with BM addresses verified against `build/bm/bn4_bm.map`:

- `code_00.s` (verified RS == BM):
  - `0x0800D67E` `RomGbaSaveNaviStatsInitCb`
  - `0x0800D6BE` `RomGbaNaviStatsInitDefaultsCb` (`ZeroFillByWord` via callback + all 22 default stores)
  - `0x0800D79A` `RomGbaNaviStatSet16` (`[[sl+0x78] + off] = (u16)val`)
- `code_03.s` (verified BM = RS + 8):
  - `0x08035130` / `0x08035138` `RomGbaSaveStatsRebuildCb` (full 11-callee sequence + 7-slot Mod Card loop at `[sl+0x70]`)
  - `0x08036CC0` / `0x08036CC8` `RomGbaSaveStatsResetPreserve4Cb` (saves/restores vars `0`, `0x36`, `0x20`, `0x29`)
  - `0x08041974` / `0x0804197C` `RomGbaNaviCustApplyInstalledCb` (3-pass callback form with command-line group dedup at `0x0200780C`)
  - `0x08041E50` / `0x08041E58` `RomGbaModCardClearActive`
  - `0x08041E5C` / `0x08041E64` `RomGbaModCardApplyActiveCb`
  - `0x08041E6A` / `0x08041E72` `RomGbaModCardSetAndApplyCb`
  - `0x08042A58` / `0x08042A60` `RomGbaModCardApplyPostBugsCb` (flag `0x1183`)
  - `0x08042A94` / `0x08042A9C` `RomGbaModCardApplyPreBugsCb` (flag `0x1180`, `var 0x1D == 1` -> `0x080477DC`)
  - `0x08042FC4` / `0x08042FCC` `RomGbaHpBonusClear`
  - `0x08046D9C` / `0x08046DA4` `RomGbaNaviCustGetProgramAddr` (returns `r7`)
  - `0x08046DAC` / `0x08046DB4` `RomGbaNaviCustGetPlacedProgramAddr` (returns `r7`)
  - `0x080477DC` / `0x080477E4` `RomGbaNaviCustClearBugTableCb`

### Verified
- `make modern-check`: **OK (166 files)**.
- `make modern-test`: **ALL PASSED** (`-Wall -Wextra -Werror`).
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`**.
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`**.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_stats_rebuild_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep64 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc64_*` helpers + `{ /* cprep64: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep64.md`

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep64` and hooks `0x08035130` and its callees to unblock the three scene teardowns.
