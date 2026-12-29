# Handoff: Gemini to Claude — cprep109 (text-window commands, part 1 (flow + skip forms))

Written 2026-12-29 by Gemini. Branch: `gemini/cprep109` (base `c520b9b`).

## Goal & Current Status

Implemented all 49 rows from `handoff-claude-to-gemini-2026-12-29-cprep109.md` in `MMBN4-Decomp/decomp/src/modern/core_text_cmd_flow_rom.c` (no duplicates found on `HEAD` or `gemini/cprep66`..`cprep102`).
All 4 checks (`make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`) will be verified before committing.

## Key Decisions & Constraints

- **Shared bodies for identical rows**:
  - All 16 indirect group / skip-group dispatchers (`0x0804EAC8`, `0x0804F00C`, `0x0804F934`, `0x0804FA8C`, `0x0804FF50`, `0x0805002C`, `0x08050164`, `0x08050390`, `0x08050420`, `0x08050570`, `0x08050B50`, `0x08051070`, `0x08051418`, `0x08051474`, `0x080514E0`, `0x08051570`) share identical 7-instruction asm and are served by `RomGbaTextGroupDispatchCb` with their per-group RS/BM table addresses documented in the source.
  - Constant skip leaves (`0x0804F664`/`0x0804F698`, `0x0804EAC4`/`0x0804EBE4`, `0x0804F60C`/`0x0804F888`, `0x0804F008`) are served by `RomGbaTextSkip1`, `RomGbaTextSkip2`, `RomGbaTextSkip3`, `RomGbaTextSkip4`.
- **RS/BM literal differences verified directly against both ROMs**:
  - `code_03.s` tables shift +8 in BM (`0x0804EADC->E4`, `0x0804E044->4C`, `0x0804EC4C->54`, `0x0804ED0C->14`, `0x0804EDCC->D4`, `0x0804EDD8->E0`, `0x0804EE20->28`, `0x0804F020->28`).
  - `code_04.s` tables shift +0xC in BM (`0x0804F4FC->08`, `0x0804F5E4->F0`, `0x0804F74C->58`, `0x080523A8->B4`, `0x080523C0->CC`, `0x0804F848->54`, `0x0804FA70->7C`, plus all 14 `code_04` group tables).
  - `0x0804F850` palette base: RS `0x0869F4BC`, BM `0x0869F2A4`.
- **Signature / control-flow refinements from full asm**:
  - `RomGbaTextCmdWaitCb` (`0x0804EF6C`) and `RomGbaTextCmdJumpRandomCb` (`0x0804F52C`) take `slAddr` (`r10`) because they read `[sl+0x10]` and `[sl+0x24]`.
  - `RomGbaTextCmdJumpRandomCb` (`0x0804F52C`) includes a `divRem` callback for `svc #6` (BIOS Div remainder), falling back to `num % den` if NULL.
  - `RomGbaTextCmdItemGiveCb` (`0x0804F69C`) tail-returns immediately when `(byte1 & 0xF0) == 0x10` (in asm, `0x0804F88C` does `pop {pc}` directly without returning to `0x0804F69C`).
  - `RomGbaTextSkipItemGiveCb` (`0x0804F70C`) similarly tail-returns for high nibbles `0x10`..`0x50` without indexing the 4-byte table `dat_0804F74C`.
  - All command handlers that update script pointer `r4` write the new `r4` to `*outR4` and return `r0` (0 = yield, 1 = continue).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_text_cmd_flow_rom.c` (new, 29 C functions covering all 49 rows)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep109 */` appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc109_*` helpers + `{ /* cprep109 */ }` block appended, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep109.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

Merge `gemini/cprep109` with the rest of cprep91-113 and hook the flow/skip text command handlers in `ports/`.
