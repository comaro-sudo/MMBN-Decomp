# Handoff: Gemini to Claude — cprep75 (map-script and cutscene condition / wait ops)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep75` (based on `c520b9b`).

## Goal & Current Status
Implemented all **19 functions** of `cprep75` in new file `decomp/src/modern/core_ms_wait_ops_rom.c`, declared them in `decomp/include/modern_api.h` (`/* cprep75 */ ... /* end cprep75 */`), and added unit tests in `decomp/tests/test_modern.c` covering taken/not-taken paths, `*ioPc`, return `r0`, and call-order/call-count assertions.

## Verified vs Tentative
- **Verified:** All 19 functions traced instruction-by-instruction against `decomp/asm/code_02.s` and `decomp/asm/code_00.s`. `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.
- **Verified:** None of the 19 functions exist in EWRAM/callback form on `c520b9b` or `gemini/cprep66`..`74`.

## Register / Flag Outputs & Signature Notes
All operand-reader callbacks (`readU8` `0x0802AF80`, `readU16` `0x0802AF94`, `readU32` `0x0802AFB4`) are included in each composite's `Calls` struct so hooks can intercept every `bl` in asm order; if left `NULL`, the helpers fall back to reading from `code[off]`.
Unused `ewram`/`slAddr`/`vmAddr` parameters from the automatic register scan were omitted on functions that do not access them directly:

| Function | RS | BM | Returns / Flags | Notes |
|---|---|---|---|---|
| `RomGbaMsOp08_JumpIfItemCountInRangeCb` | `0x0802AA24` | `0x0802AA28` | `r0 = 1` | Signed `blt`/`bgt` on `getItemCount` result; `*ioPc = target` or `pc + 8` |
| `RomGbaMsOp09_JumpIfChipPackCountInRangeCb` | `0x0802AA5A` | `0x0802AA5E` | `r0 = 1` | `code[3] == 0xFF` -> `0801922C(chipId)`, else `08019214(chipId, chipCode)`; `*ioPc = target` or `pc + 0x0A` |
| `RomGbaMsOp0C_JumpIfMapColEqCb` | `0x0802AAAA` | `0x0802AAAE` | `r0 = 1` | Reads `[sl+0x40]->[+0x28]+0x24`; `080276F2` returns `(r0, *outR1)` and falls back to `r1` if `r0 == 0` |
| `RomGbaMsOp0D_JumpIfMapColNeCb` | `0x0802AADA` | `0x0802AADE` | `r0 = 1` | Same as `0x0C` with inverted branch (`val != expected` jumps) |
| `RomGbaMsOp17_JumpIfFadeNotBusyCb` | `0x0802AC1A` | `0x0802AC1E` | `r0 = 1` | Reads target before `08005B7C`; jumps when `08005B7C` returns 0 (`beq`) |
| `RomGbaMsOp18_JumpIfScreenEffectActiveCb` | `0x0802AC34` | `0x0802AC38` | `r0 = 1` | Reads target before `0800266C`; jumps when nonzero (`bne`) |
| `RomGbaMsOp19_JumpIfCamWaitActiveCb` | `0x0802AC4E` | `0x0802AC52` | `r0 = 1` | Reads target before `0802DA1C(1)`; jumps when nonzero (`bne`) |
| `RomGbaMsOp1A_StartScreenFadeCb` | `0x0802AC6A` | `0x0802AC6E` | `r0 = 1` | `off != 0xFF` reads `vm[off]`, `vm[off+1]`; else reads `code[2]`, `code[3]`; calls `08005AFC(mode, spd)` |
| `RomGbaMsOp22_CallNativeCb` | `0x0802AD74` | `0x0802AD78` | `r0 = 1` | Reads `arg0` at `+5` first, `target` at `+1` second; calls `indirectFn(ctx, target, arg0)`; `pc += 9` |
| `RomGbaMsOp23_StartCutsceneCb` | `0x0802AD8E` | `0x0802AD92` | `r0 = 1` | Reads `arg1` at `+5` first, `arg0` at `+1` second; calls `0802BD10(arg0, arg1)`; `pc += 9` |
| `RomGbaCsOp04_WaitDialogueMaskCb` | `0x0802C478` | `0x0802C47C` | `r0 = 1` advance / `0` wait | Calls `08053918(mask & 0x80)`; if 0 advances (`pc += 2`); else calls `08053918(mask & 0x38)` and yields if 0 |
| `RomGbaCsOp05_WaitSubA6F4CEqCb` | `0x0802C49E` | `0x0802C4A2` | `r0 = 1` / `0` | Advances `pc += 2` when `080A6F4C() == code[1]` |
| `RomGbaCsOp06_WaitSubA6E38ZeroCb` | `0x0802C4B8` | `0x0802C4BC` | `r0 = 1` / `0` | Advances `pc += 1` when `080A6E38() == 0` |
| `RomGbaCsOp07_WaitFadeDoneCb` | `0x0802C4CC` | `0x0802C4D0` | `r0 = 1` / `0` | Advances `pc += 1` when `08005B7C() != 0` (`beq` waits) |
| `RomGbaCsOp0B_WaitScreenEffectDoneCb` | `0x0802C528` | `0x0802C52C` | `r0 = 1` / `0` | Advances `pc += 1` when `0800266C() == 0` |
| `RomGbaCsOp0C_WaitCam2DA1CCb` | `0x0802C53A` | `0x0802C53E` | `r0 = 1` / `0` | Advances `pc += 1` when `0802DA1C(1) == 0` |
| `RomGbaCsOp0F_WaitOverlayTaskDoneCb` | `0x0802C582` | `0x0802C586` | `r0 = 1` / `0` | Advances `pc += 1` when `080038C0() == 0` |
| `RomGbaScreenFxIsActive` | `0x0800266C` | `0x0800266C` | `r0 = ewram[0x200AAC0]`, Z set | Pure EWRAM leaf |
| `RomGbaOverlayTaskIsActive` | `0x080038C0` | `0x080038C0` | `r0 = ewram[0x20004D0]`, Z set | Pure EWRAM leaf |

## Modified & Relevant Files
- `MMBN4-Decomp/decomp/src/modern/core_ms_wait_ops_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep75 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc75_*` helpers + `{ /* cprep75: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep75.md` (new)

## Open Issues / Blockers
None.

## Immediate Next Steps
Merge `gemini/cprep75` into integration branch and hook the 19 functions.
