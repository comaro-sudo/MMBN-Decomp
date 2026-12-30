# Handoff: Gemini to Claude — cprep103 (virus and object helpers, part 1 (code_07))

Written 2026-12-29 by Gemini. Branch: `gemini/cprep103`, based on `c520b9b`.

## Goal & Current Status

Implemented all 25 rows (23 C functions, 2 shared pairs) of cprep103 in `MMBN4-Decomp/decomp/src/modern/core_virus_obj_low_rom.c`, declared them in `modern_api.h` (`/* cprep103 */`..`/* end cprep103 */`), and added unit tests with call-order/call-count assertions in `tests/test_modern.c`.

All 4 checks (`make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`) are run and verified before commit.

## Key Decisions & Constraints

- **No duplicates skipped**: Grepped all 25 addresses across `HEAD` and `gemini/cprep66`..`gemini/cprep102`; none were implemented yet.
- **Shared bodies**:
  - `RomGbaNaviActionBeginCb`: shared by RS `0x080B550E` / BM `0x080B551A` (callee `0x080B5794`) and RS `0x080B6AB4` / BM `0x080B6AC0` (callee `0x080B6D46`).
  - `RomGbaHeldChipUseSpawnCb`: shared by RS `0x080B9704` / BM `0x080B9710` (callee `0x080E514E`) and RS `0x080BE634` / BM `0x080BE640` (callee `0x080E49DC`).
- **Signature / detail fixes from full asm**:
  - `0x080B2890` (`RomGbaBossShieldSparkCb`): takes `tableAddr` (RS `0x080B28C0`, BM `0x080B28CC`).
  - `0x080B2E32` (`RomGbaParticleListRunCb`): takes `handlerTableAddr` (RS `0x080B2E60`, BM `0x080B2E6C`).
  - `0x080B3016` (`RomGbaObjShadowSpriteDrawCb`): does not read ROM (`0x200` is a constant).
  - `0x080B6B46` (`RomGbaPanelListQueryCb`): takes `row` (`r0`) and `bufAddr` (`sp+4` in asm); does not read EWRAM or ROM directly.
  - `0x080B7952` (`RomGbaPanelMatchOwnColumnCb`): takes `bufAddr` (`sp+8` in asm) and writes `col | (row << 4)` there on match.
  - `0x080B7B96` (`RomGbaObjSpawnImpactCb`): does not read ROM literals (only subtracts `dx` from X and adds `dz` to Z).
  - `0x080BD966` (`RomGbaObjSpawnRowWaveCb`): does not read ROM (`0x2D00FF00` is a constant).
- **Register / flag outputs**:
  - `0x080B1B26`: `r0` = 0 if `((z - vel) >> 16) < u16[+0x20]`, else 1.
  - `0x080B2AD6`: `r0` = 0 if `[[+0x4C]+5] == 0`, else 1.
  - `0x080B2E32`: `r0` = active particle count.
  - `0x080B6B46`: `r0` = count returned by `0x0800A10E`.
  - `0x080B7952`: `r0` = count from `0x0800A0D8` (if nonzero), else 1 if own panel matched and written to `[bufAddr]`, else 0.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_virus_obj_low_rom.c` (new, 23 functions / 25 rows)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep103 */`..`/* end cprep103 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc103_*` helpers and `{ /* cprep103 */ }` block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep103.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

- Merge `gemini/cprep103` into the integration branch and wire PC port hooks.
