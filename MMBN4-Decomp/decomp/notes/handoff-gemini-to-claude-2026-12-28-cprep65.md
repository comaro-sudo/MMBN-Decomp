# Handoff: Gemini to Claude — cprep65 (all 169 Mod Card effect handlers)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep65` (branched from `main` @ `82dfa08`).

## Goal & Current Status

**Complete and verified.**

Added `MMBN4-Decomp/decomp/src/modern/core_modcard_rom.c` covering every handler in both Mod Card tables (`code_03.s`), with BM = RS + 8 verified against `build/bm/bn4_bm.map` for **125/125** `dat_08041E8C` handlers and **44/44** `dat_08042B18` handlers:

1. **`RomGbaModCardApply`** (`dat_08041E8C`, 134 words, **125 distinct handlers** `0x08041D38..0x08042A04`, including HP+ `0x08041DE0..0x08041E38`, all 6 combo cards `0x0804249C/4C8/4F4/51C/758/780`, and helpers `0x08042A18`/`0x08042A38`).
2. **`RomGbaModCardBugApply`** (`dat_08042B18`, 48 words, **44 distinct handlers** `0x08042BD8..0x08042F5A`), passing `naviSlot` (`r1`) and `isNaviMode` (`r2`) through so `r2 != 0` calls `BN4_NAVI_BYTE_SET` (`0x0800D756`) and `r2 == 0` calls `NaviCustVarSet8` (`0x0800D78A`), plus the 3 HP-shift bug handlers (`0x08042EF4`, `0x08042F12`, `0x08042F30`).
3. Both dispatchers accept either RS or BM (`isBlueMoon = 1`, `-8`) addresses (masking Thumb bit 0), use shared `struct RomGbaModCardCalls`, and return `1u` on hit / `0u` on unknown address.

### Verified
- `make modern-check`: **OK (166 files)**.
- `make modern-test`: **ALL PASSED** (`-Wall -Wextra -Werror`) — walks all 125 `dat_08041E8C` + 44 `dat_08042B18` addresses in both RS and BM, plus spot checks for HP bonus, clamps, combo card call order, and `r2 == 0` vs `r2 != 0` (`BN4_NAVI_BYTE_SET`).
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`**.
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`**.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_modcard_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep65 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc65_*` helpers + `{ /* cprep65: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep65.md`

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep65` alongside `cprep64` and hooks the Mod Card tables through `RomGbaModCardApply` and `RomGbaModCardBugApply`.
