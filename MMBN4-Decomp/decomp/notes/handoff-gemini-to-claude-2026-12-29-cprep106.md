# Handoff: Gemini to Claude — cprep106 (attack-object spawns, part 2)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep106` (from `c520b9b`).

## Goal & Current Status

Implemented all 21 rows from `handoff-claude-to-gemini-2026-12-29-cprep106.md` as 21 ROM-traced EWRAM + callback C functions in `decomp/src/modern/core_attack_spawn_high_rom.c`. Zero duplicate collisions found across `HEAD` and `gemini/cprep*`.

## Verified vs Tentative

- **Verified**: All 21 functions traced directly from `asm/code_08.s` and `asm/code_09.s`. `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.
- **Tentative**: None.

## Signature / Description Fixes vs Handoff

1. **`0x080DD73C` (`RomGbaSoundAndMoodOnHitCb`)**: Reads `sl` (`[sl+0x18]+0xD`), so `slAddr` is added to the signature.
2. **`0x080DF332` (`RomGbaSideKeyMaskTest`)**: Asm leaves `r0 = [[r5+0x54]+0x54]` and sets Z flag from `tst r0, r1` (`0x0A800000` if side != 0 else `0x05800000`). C returns `(val & mask)` so non-zero corresponds to Z=0.
3. **`0x080E2622` (`RomGbaSpawnEffect07LinkedCb`)**: `r0` is overwritten with `7`; live inputs are `(r4, r5, r7)`. Returns `r0 = spawnedObj`.
4. **`0x080E2D56` (`RomGbaAttackObjTeardownCb`)**: Asm uses `lsrs r6, r6, #1; bhs` — each bit `0..5` in `r1` is a **skip** bit (the teardown step runs when the bit is **0**, skipped when **1**).
5. **`0x080E4A9C` (`RomGbaBlastsSpawnCb`)**: Asm uses `lsls r0, r0, #0x19; blo` — builds the panel list when bit 7 of `r0` is **1** (skips when bit 7 is **0**), indexing `0x08012618` by `(r0 & 0x7F) << 3`. `r5` is not read; returns spawned object (`r7` in asm).
6. **`0x080E69F8` (`RomGbaBattleSlotsRelease`) & `0x080E89BA` (`RomGbaFindActorOnPanelRowCb`)**: Both read `[sl+0x18]`, so `slAddr` is added. In `0x080E89BA`, `lsls r4, r4, #2` is dead code and `r2` is the byte offset into `0x080E89F8`.
7. **`0x080E7BC8` (`RomGbaPanelTestBySideCb`)**: Live inputs include `col (r0), row (r1), r5, isBlueMoon`.
8. **`0x080E936A` (`RomGbaFirstPassingColumnCb`)**: Does not touch EWRAM, so `ewram` is omitted.
9. **RS/BM ROM table differences**: `0x080E7BC8`, `0x080E89BA`, `0x080E936A`, `0x080F17E4` take `u8 isBlueMoon` (`+0x0C` BM offset).
10. **Register / Flag Outputs**:
    - `RomGbaActorRecordMaskAll` (`0x080E6D18`) and `RomGbaNaviIdMatchByte1C` (`0x080F1262`): return `1` when asm sets Z=1, else `0`.
    - `RomGbaSpawnEffect*Cb`, `RomGbaBlastsSpawnCb`, `RomGbaWindSpawnCb`, `RomGbaSpawnEffectWithOffsetCb`: return spawned object address (or `0`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_attack_spawn_high_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep106 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc106_*` and `{ /* cprep106 */ }`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep106.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep106` into the integration branch alongside the rest of `cprep91..113`.
