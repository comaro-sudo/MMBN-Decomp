# Handoff: Gemini to Claude — cprep112 (chip-routine kind-4 spawn wrappers)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep112` (base `c520b9b`).

## Goal & Current Status

Implemented all 71 chip-routine kind-4 spawn wrappers from `BN4_CHIP_ROUTINES` (`0x080220E0`) in `decomp/src/modern/core_chip_routine_spawn_rom.c` as 5 C functions (a 69-entry address/type table + lookup + common spawn + address dispatcher + 2 variant functions).

- **Verified**: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm` all pass with exit code 0.
- **Tentative**: None.

## Key Decisions & Constraints

- **Signature / asm fixes vs handoff**:
  - **Common body (`RomGbaChipRoutineSpawnCb`)**: the asm does `push {r0, r1, r2, r5}` before `bl sub_08003344` and `pop {r1, r2, r3, r5}` afterward. Therefore the live inputs are **`r0, r1, r2`** (stored to `[obj+0x12]`, `[obj+0x13]`, `[obj+0x17]`), NOT `r1, r2, r3` as proposed in the handoff. Fixed signature to `(ewram, type, r0, r1, r2, r5, r6, r7, calls, ctx) -> r0`.
  - **`RomGbaChipRoutineSpawnNoPanelCb` (`0x080E57D8`)**: same `push {r0, r1, r2, r5}` / `pop {r1, r2, r3, r5}` sequence; the live input stored to `[obj+0x17]` is **`r2`**, NOT `r3`. Fixed signature to `(ewram, r2, r5, r6, r7, calls, ctx) -> r0`.
  - **`RomGbaChipRoutineSpawnDarkCheckCb` (`0x080E5516`)**: live inputs are **`r0, r1, r2, r5, r6, r7`**. On the dark-alt path (`!isTimeStop && getSideChip(side^1) == 0x93`), `r0` and `r1` are preserved across `0x0800815C` and `0x08022FFA`, `r2` is set to `0`, `r6` becomes `(r6 >> 1) * 3`, and `r7` becomes `0x93` before calling `0x080E5436` (note: in asm `r6` and `r7` are clobbered on this path).
- **Register / flag outputs**:
  - All 71 wrappers return the spawned object EWRAM address in `r0` (`0` if `BN4_SPAWN_4` failed). On the common path, `adds r0, r5, #0` sets CPSR Z=1 iff `r0 == 0` (preserved across `pop {r1, r2, r3, r5}` and `str*` instructions).
- **RS/BM differences**: BM address = RS + `0x0C` for all 71 wrappers; instructions and type immediates are identical. Verified all 69 common wrappers against `asm/code_08.s`.
- **Duplicate check**: Grepped `HEAD`; no prior EWRAM implementations or symbol collisions.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_chip_routine_spawn_rom.c` (new, 5 functions covering 71 addresses)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep112 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc112_*` helpers + `cprep112` test block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep112.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep112` into the integration branch and wire the 71 `BN4_CHIP_ROUTINES` spawn wrappers in the PC port.
