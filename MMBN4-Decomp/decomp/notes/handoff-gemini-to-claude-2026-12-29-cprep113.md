# Handoff: Gemini to Claude — cprep113 (charge-shot and form handler tables)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep113` (base `c520b9b`).

## Goal & Current Status

Implemented all 197 charge-shot / power-attack and form handlers in `decomp/src/modern/core_power_form_handlers_rom.c` as 3 public C functions (`RomGbaPowerAttackDispatchCb` covering all 95 `BN4_POWER_ATTACKS` entries, `RomGbaFormHandlerDispatchCb` covering all 25 non-empty + 77 empty form handlers, and `RomGbaFormHandlerNoop`).

- **Verified**: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm` all pass with exit code 0.
- **Tentative**: None.

## Key Decisions & Constraints

- **Asm fixes / clarifications vs handoff**:
  - **`0x0800E12C`**: handoff described this as `byte [r5+0x58] = 0x6A`, but the asm is `ldr r0, [r5, #0x58]; movs r1, #0x6a; strb r1, [r0]` — it writes `0x6A` to **`*([r5+0x58])`** (double dereference, byte 0 of the sub-struct). Implemented per asm.
  - **`0x0800D35C`**: uses 32-bit `str r1, [r7, #8]` with `r1 = 0x50` (not `strh`), so `[r7+0xA]` is cleared to `0` alongside `[r7+8] = 0x50`. Preserved via `ew_w32`.
  - **`0x0800E17E`**: literal `_0800E28C` is `0x08000000` (DarkSoul status bit passed to `BattleSetStatusBits` `0x08012F82`).
  - **Zero ROM data in source/tests**: all 10 ROM-table-reading handlers (`0x0800CC7E`, `0x0800CCD2`, `0x0800CD02`, `0x0800CD2E`, `0x0800D074`, `0x0800DBAC`, `0x0800DBE4`, `0x0800DC24`, `0x0800DC54`, `0x0800E146`) read directly from the caller-supplied `rom` buffer at their exact GBA ROM addresses.
- **Register / flag outputs**:
  - Part A (`BN4_POWER_ATTACKS`): returns the attack/routine ID in `r0` (written to `*outRet`), or leaves `r0` unchanged for the 3 empty entries (`0x0800CC2C`, `0x0800CCD0`, `0x0800D130`).
  - Part B & C (form tables): void handlers dispatched via `mov lr, pc; bx`; callers do not read `r0` or CPSR flags.
- **RS/BM differences**: None — RS and BM addresses and instructions are identical for all 197 handlers.
- **Duplicate check**: Grepped `HEAD`; no prior EWRAM implementations or symbol collisions.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_power_form_handlers_rom.c` (new, 3 public functions covering 197 addresses)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep113 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc113_*` helpers + `cprep113` test block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep113.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep113` into the integration branch and wire the `BN4_POWER_ATTACKS` and form handler table hooks in the PC port.
