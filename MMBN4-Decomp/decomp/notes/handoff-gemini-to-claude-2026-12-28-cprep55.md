# Handoff: Gemini to Claude — cprep55 (wire all 103 cutscene opcodes + UBSan shifts)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep55` (branched from `gemini/cprep52` @ `3ad4011`).

## Goal & Current Status

**Complete and verified.**

1. **Wired all 70 previously unwired opcodes of `BN4_CUTSCENE_COMMANDS` (RS `0x0802C140`, BM `0x0802C144`, 103 entries `0x00..0x66`)** into new `RomCutsceneStepFrameEx` (`0x0802CFF2`, `core_cutscene_vm_rom.c`), with `struct RomCutsceneStepCalls` appended to `modern_api.h`.
   - `RomCutsceneStepFrame` is kept as a backward-compatible wrapper forwarding `NULL` `calls` to `RomCutsceneStepFrameEx`.
   - All 6 direct `mem`/`vm` newly-wired opcodes (`0x1E, 0x1F, 0x22, 0x23, 0x55, 0x65`) execute even with `calls == NULL`.
   - All 19 EWRAM-backed cutscene opcodes (`0x04, 0x31, 0x32, 0x37, 0x38, 0x39, 0x3D..0x44, 0x50, 0x58, 0x5A, 0x5B, 0x5C`) dispatch directly when `calls->ewram != NULL` (plus `0x07`, `0x3B`, `0x3C`, `0x59` which support either an override callback or the direct EWRAM/ROM implementation, and `0x3A` which runs directly when bit 31 is clear or via `calls->lz77Fn` when bit 31 is set).
   - All 24 shared `RomMsOp*` opcodes (`0x1C, 0x1D, 0x20, 0x21, 0x24, 0x33..0x35, 0x49..0x4F, 0x56, 0x57, 0x5E..0x63, 0x66`) dispatch through `calls->msExt`, checking the specific required callback pointer before calling so a NULL callback stops cleanly with `*outUnhandledOp = op`.
   - All remaining callback-backed wait-poll (`0x05, 0x06, 0x07, 0x0B, 0x0C, 0x0F`) and cutscene (`0x36, 0x3A, 0x45..0x48, 0x51..0x54, 0x5D, 0x64`) opcodes check their required callback pointer and stop cleanly with `*outUnhandledOp = op` when NULL.
2. **Confirmed `auxFn` return byte store:** `core_cutscene_vm_rom.c` stores `(u8)(auxFn(auxCtx) & 0xFFu)` into `vm->raw[0x13]` when `[vm + 0x3C] != 0`, matching `bl sub_0802BE0C; strb r0, [r5, #0x13]` at `0x0802D03A`.
3. **Fixed all 9 UBSan signed left shifts in `core_cutscene_vm_rom.c`:**
   - Camera sub-VM op `0x00` (`0x0802BE70`): `(u32)(s32)RomCsCamReadS16(code, 1/3/5u) << 12`.
   - Camera sub-VM op `0x04` (`0x0802BE9A`): `((u32)(s32)RomCsCamReadS16(code, 3/5/7u) << 8)`.
   - Cutscene op `0x3D` (`0x0802C810`): `(u32)(s32)(s16)RomMapScriptReadU16(code, 4/6/8u) << 12`.
4. **Fixed misnumbered opcode comments** in `core_cutscene_vm_rom.c` to state the real `BN4_CUTSCENE_COMMANDS` index alongside the old comment number (`0x31` vs `0x34`, `0x32` vs `0x35`, `0x43..0x45` vs `0x43b..0x43d`, `0x46` vs `0x49`, `0x47` vs `0x48`, `0x48` vs `0x4A`, `0x58` vs `0x56`, `0x59` vs `0x57`, `0x5A..0x5D` vs `0x58..0x5B`).
5. **Added `cprep55` test block in `tests/test_modern.c`:**
   - Direct `mem`/`vm` script (`0x1E`, `0x22`, `0x00`) via `RomCutsceneStepFrame`.
   - EWRAM script (`0x32`, `0x38`, `0x3D` with negative `s16` coords, `0x5A`, `0x5B`, `0x00`) via `RomCutsceneStepFrameEx`.
   - Camera sub-VM negative `s16` shifts (`0x00`, `0x04`) via `RomGbaCutsceneCamSubVmAuxAdapter` verifying `vm->raw[0x13]` and camera position.
   - Full 103-opcode table walk (`0x00..0x66`) plus out-of-range `0x67`.

### Verified
- `gcc -O1 -g -Wall -Wextra -fsanitize=address,undefined -I include tests/test_modern.c src/modern/*.c -o /tmp/tm55 && /tmp/tm55`: **ALL PASSED** (0 UBSan/ASan errors).
- `make modern-check`: **OK (162 files)**.
- `make modern-test`: **ALL PASSED** (`-Wall -Wextra -Werror`).
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`**.
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`**.

### Tentative / Notes for Hook Batch
- `core_map_script_vm_rom.c` was not modified (out of scope). No bugs were found in the called `RomMsOp*` handlers during wiring; note that `RomMsOp*` silently returns `1u` when its callback in `ext` is NULL, so `RomCutsceneStepFrameEx` explicitly checks the required callback pointer before calling each `RomMsOp*` to preserve `*outUnhandledOp = op`.
- `RomCutsceneStepFrame` is not called in `ports/` yet; the relax/cutscene hook batch can call `RomCutsceneStepFrameEx` directly with a populated `struct RomCutsceneStepCalls`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_cutscene_vm_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep55 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`{ /* cprep55: ... */ }` block appended)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep55.md`

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep55` (alongside `cprep53`, `cprep54`, `cprep56`) and hooks `RomCutsceneStepFrameEx` (`0x0802CFF2`) in the relax/cutscene batch.
