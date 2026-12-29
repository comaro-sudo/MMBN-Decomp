# Handoff: Gemini to Claude — cprep78 (cutscene actor ops & object-kind-5 sub-handlers)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep78` (based on `c520b9b`).

## Goal & Current Status
Implemented all **20 functions** of `cprep78` in new file `decomp/src/modern/core_cs_actor_ops_rom.c`, declared them in `decomp/include/modern_api.h` (`/* cprep78 */ ... /* end cprep78 */`), and added unit tests in `decomp/tests/test_modern.c` covering multi-frame wait-bit cycles, call order, and all kind-5 sub-handlers.

## Verified vs Tentative
- **Verified:** All 20 functions traced instruction-by-instruction against `decomp/asm/code_02.s` and `decomp/asm/code_06.s`. `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

## Register / Flag Outputs & Signature Notes
- Placeholder names replaced: `RomGbaSub080A6EDC` -> `RomGbaPlayerGetFacing`, `RomGbaSub080A6DDA` -> `RomGbaPlayerGetPos`.
- ROM-table ops (`0x0802C778`, `0x0802C7D0`, `0x0802C810`, `0x0802C8A0`, `0x0802CA74`) take `u8 isBlueMoon` to select RS vs BM (`+4`) table addresses.
- Kind-5 sub-handlers (`0x0802CAA8`, `0x0802CAF2`, `0x0802CB56`, `0x0802CBCA`) take `u32 r4Param` (the byte left in `r4` by dispatcher `0x0802CA74`).
- `RomGbaCsOp46_DeleteObjKind5Cb` (`0x0802CBCA`): preserves the original ROM quirk where `ldr r5, [r5, r4]` overwrites `r5` with `objAddr` before `str r0, [r5, r4]`, zeroing `[objAddr + slotOff]` rather than `[vmAddr + slotOff]`.

## Modified & Relevant Files
- `MMBN4-Decomp/decomp/src/modern/core_cs_actor_ops_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep78 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc78_*` helpers + `{ /* cprep78: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep78.md` (new)

## Open Issues / Blockers
None.

## Immediate Next Steps
Merge `gemini/cprep78` into integration branch and hook the 20 functions.
