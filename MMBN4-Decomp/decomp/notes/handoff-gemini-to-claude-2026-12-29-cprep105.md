# Handoff: Gemini to Claude — cprep105 (attack-object spawns, part 1)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep105` (from `c520b9b`).

## Goal & Current Status

Implemented all 26 rows from `handoff-claude-to-gemini-2026-12-29-cprep105.md` as 25 ROM-traced EWRAM + callback C functions in `decomp/src/modern/core_attack_spawn_low_rom.c` (`0x080D4660` and `0x080D48E2` are byte-identical and share `RomGbaSetByte10ByPhase`). Zero duplicate collisions found across `HEAD` and `gemini/cprep*`.

## Verified vs Tentative

- **Verified**: All 26 functions traced directly from `asm/code_08.s`. `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.
- **Tentative**: None.

## Signature / Description Fixes vs Handoff

1. **`0x080D3CCA` (`RomGbaShockwaveSpawnEffect3BCb`) & `0x080D3D48` (`RomGbaShockwaveSpawnEffect3DCb`)**: Asm does not touch `r5`; live inputs are `(col=r0, row=r1)`. Both return `r0 = spawnedObj`.
2. **`0x080D4002` (`RomGbaShockShotSpawnCb`)**: Literal `0x04050101` is constant (not a ROM table), so no `rom` parameter needed. Live inputs are `r0, r1, r2, timer(r3), r5`. Returns `r0 = spawnedObj`.
3. **`0x080D4660` / `0x080D48E2` (`RomGbaSetByte10ByPhase`)**: Live inputs are `(ewram, r0, r5)` (`r1` is clobbered by `[r5+5]`). Returns `r0 = r0 + 3*[r5+5]`.
4. **`0x080D68AC` (`RomGbaGustSpawnCb`) & `0x080D8B9E` (`RomGbaSpawnObj59Cb`)**: `side` is input `r2` (pushed `{r0,r1,r2,r5}` and popped into `{r1,r2,r3,r5}`), not `r3`.
5. **`0x080D77F2` (`RomGbaPanelAnyOfThreeTestsCb`)**: `r1` is overwritten with `3` and decremented `3 -> 2 -> 1` (row loop); live inputs are `(col=r0, r2, r3)`. No `ewram` needed. Returns `r0 = 1` if any passes, else `0`.
6. **`0x080D926A` (`RomGbaSpawnShotByByte6Cb`), `0x080D9C40` (`RomGbaSpawnShot21Cb`), `0x080DBB84` (`RomGbaObjTrailEvery6Cb`)**: Literals (`0x04050001`, `0x21050001`, `0xA94A`/`0xC`) are constants, so no `rom` parameter needed.
7. **RS/BM ROM table differences**: `0x080D3B6C`, `0x080D3DB6`, `0x080D4EC4` take `u8 isBlueMoon` (`+0x0C` offset for BM on all tables).
8. **Register / Flag Outputs**:
   - All `RomGbaSpawnObj*Cb` / `RomGbaGustSpawnCb` / `RomGbaBoltSpawnCb` / `RomGbaPanelShotSpawnCb` / `RomGbaSpawnEffectClearBit4Cb` / `RomGbaShockShotSpawnCb` / `RomGbaSpawnShot*Cb` return `r0 = spawnedObj` (or `0` on failure). For `0x080D8B9E` and `0x080DC006`, `obstacleAdd` (`0x0800B230`) is the final call when taken.
   - `RomGbaShockwaveSpawnAtCb` & `RomGbaPanelAnyOfThreeTestsCb`: `r0 = 1` or `0`.
   - `RomGbaPanelRowSigned2Bit`: asm leaves `r0 = 0`, `r1 = sign-extended 2-bit [r5+0x13]`; C returns `r1` as `s32`.
   - `RomGbaNudgeX`: returns `r0 = delta` (negated when `[r5+0x16] == 0`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_attack_spawn_low_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep105 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc105_*` and `{ /* cprep105 */ }`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep105.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep105` into the integration branch alongside the rest of `cprep91..113`.
