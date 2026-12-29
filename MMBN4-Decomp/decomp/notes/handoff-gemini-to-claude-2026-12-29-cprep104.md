# Handoff: Gemini to Claude — cprep104 (virus and object helpers, part 2 (code_07))

Written 2026-12-29 by Gemini. Branch: `gemini/cprep104`, based on `c520b9b`.

## Goal & Current Status

Implemented all 23 rows (21 C functions, 2 shared pairs) of cprep104 in `MMBN4-Decomp/decomp/src/modern/core_virus_obj_high_rom.c`, declared them in `modern_api.h` (`/* cprep104 */`..`/* end cprep104 */`), and added unit tests with call-order/call-count assertions in `tests/test_modern.c`.

All 4 checks (`make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`) are run and verified before commit.

## Key Decisions & Constraints

- **No duplicates skipped**: Grepped all 23 addresses across `HEAD` and `gemini/cprep66`..`gemini/cprep103`; none were implemented yet (only callback references in `gemini/cprep92`).
- **Shared bodies**:
  - `RomGbaObjPanelEffectBCCb`: shared by RS `0x080C1E2E` / BM `0x080C1E3A` and RS `0x080C1EAA` / BM `0x080C1EB6` (identical asm).
  - `RomGbaObjSetState8`: shared by RS `0x080CC614` / BM `0x080CC620` and RS `0x080CCF54` / BM `0x080CCF60` (`str r1, [r0, #8]` with `r1=8`).
- **Signature / detail fixes from full asm**:
  - `0x080C1AF0` (`RomGbaObjSpawnShot31Cb`): passes caller's `r0, r1` through to `0x080CD81E`; does not read ROM (`0x04050001` is a constant).
  - `0x080C1D8A` (`RomGbaObjPanelEffectACb`) and `0x080C1E2E`/`0x080C1EAA` (`RomGbaObjPanelEffectBCCb`): take `offsetListAddr` (`r4`) and return `(r0, *outR1)` from `0x0800F83C`.
  - `0x080C3C88` (`RomGbaObjHomeVelocitySetCb`): takes `speedTableAddr` (RS `0x080C3D74`, BM `0x080C3D80`); passes `targetObj = [r7]` as `r5` to `0x080C3D38`.
  - `0x080C3D38` (`RomGbaObjPatternPanel`): takes `tableAddr` (RS `0x080C3D58`, BM `0x080C3D64`), returns `col` (`r0`) and writes `row` (`r1`) to `*outRow`.
  - `0x080C5F58` (`RomGbaNaviTargetRearPanelCb`): takes `sideTableAddr` (RS `0x080C6048`, BM `0x080C6054`), returns non-zero iff Z clear (`0x080143A8` succeeded).
  - `0x080C934C` (`RomGbaNaviPickRetreatPanelCb`): takes `sideTableAddr` (RS `0x080C95D8`, BM `0x080C95E4`); alternates `s8 [actorAddr+0x72]` (`0x60 + 0x12`), negating first when `[actorAddr+0x13]` is odd (`lsrs #1; bhs`).
  - `0x080CA2BA` (`RomGbaPanelSparkIfMatchCb`): takes `(col, row)` and callbacks; does not read EWRAM or ROM directly.
  - `0x080CFD2A` (`RomGbaSpawnObj16Cb`): `r2` is unused (only `r0, r1, r5, r6` are used).
- **Register / flag outputs**:
  - `0x080C1D8A`, `0x080C1E2E`, `0x080C1EAA`: `r0` (return) and `r1` (`*outR1`) from `0x0800F83C`.
  - `0x080C1DC8`: `r0` from `0x08009EAC`.
  - `0x080C3D38`: `r0` = col, `r1` (`*outRow`) = row.
  - `0x080C5F58`: Z flag (non-zero return = Z clear / reserved; 0 = Z set / failed).
  - `0x080C934C`: `r0` = 1 if moved/reserved, 0 if `canMove` returned 0.
  - `0x080CD45A`, `0x080CFD2A`: `r0` = spawned object address (or 0).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_virus_obj_high_rom.c` (new, 21 functions / 23 rows)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep104 */`..`/* end cprep104 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc104_*` helpers and `{ /* cprep104 */ }` block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep104.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

- Merge `gemini/cprep104` into the integration branch and wire PC port hooks.
