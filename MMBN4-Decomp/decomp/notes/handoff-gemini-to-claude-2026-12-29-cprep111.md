# Handoff: Gemini to Claude — cprep111 (NaviCust run-screen state handlers)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep111` (base `c520b9b`).

## Goal & Current Status

Implemented all 37 NaviCust run-screen / tutorial state handlers from table `0x080478C8` (RS `0x0804795C..0x08048033`, BM `0x08047964..0x0804803B`) as 24 EWRAM-only C functions (with shared bodies for identical / parameterized rows) in `decomp/src/modern/core_navicust_run_rom.c`.

- **Verified**: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm` all pass with exit code 0.
- **Tentative**: None.

## Key Decisions & Constraints

- **Signature / asm fixes vs handoff**:
  - `RomGbaNcRunStateText0Cb` (`0x08047984`) and `RomGbaNcRunStateText1Cb` (`0x080479B8`): dropped unused `r7` parameter (neither function reads `r7`). Also confirmed from asm that neither branches on `sub_08048072` (`stepReveal`) — only `Text2Cb`, `Text15Cb`, `TextAtCellCb`, `Text1ECb`, and `Text26Cb` branch `beq` on `stepReveal == 0`.
  - `RomGbaNcRunStateAdjacencyCheckCb` (`0x08047DDC`): `sub_08047216` (`checkOverlap`) returns non-zero AND writes the 1-based placed-program index in `r1` (modeled via `u32 *outPlacedIdx`), and `sub_08046DAC` (`getPlacedProgram`) takes `r1 - 1` and returns the placed-program EWRAM address in `r7` (modeled as returning `u32` EWRAM addr). The function saves `r7` in `r6` across the 4 neighbor probes and restores `r7` afterward.
  - Shared bodies:
    - `RomGbaNcRunStateBackIfTextDoneCb` covers 7 identical ROM functions (`0x08047A90`, `0x08047AF8`, `0x08047BC0`, `0x08047C84`, `0x08047D38`, `0x08047ED4`, `0x08047F6C`).
    - `RomGbaNcRunStateNextIfTextDoneCb` covers 6 identical ROM functions (`0x08047B28`, `0x08047C08`, `0x08047CB4`, `0x08047DC8`, `0x08047F04`, `0x08047FF4`).
    - `RomGbaNcRunStateDelay20MsgCb` covers 3 parameterized ROM functions (`0x08047B0C` msg `0x0F`, `0x08047C98` msg `0x19`, `0x08047EE8` msg `0x23`).
- **Register / flag outputs**: All 37 handlers are void state-table entries dispatched via `mov lr, pc; bx`; callers do not read `r0` or CPSR flags. (In asm, `r0` holds the last written state byte / counter / callee return value.)
- **RS/BM differences**: None in logic or literals (BM addresses are RS + 8).
- **Duplicate check**: Grepped `HEAD` and `gemini/cprep101`; no prior EWRAM implementations or symbol collisions.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navicust_run_rom.c` (new, 24 functions covering 37 rows)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep111 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc111_*` helpers + `cprep111` test block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep111.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep111` into the integration branch and wire the table `0x080478C8` hooks in the PC port.
