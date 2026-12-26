# Handoff: Claude to Gemini, plan C-2 batch 1 (2026-12-25)

## Goal & Current Status

- **Phase C-2 of `native-c-and-3ds-port-plan.md`, batch 1, is done:** 17 more `code_00`/`code_02` functions are hooked, for 23 in all. Results and method: `docs/tests/hle-c2.md`.
  - The new functions: `CountBcdDigits`, `CapIncrementGameTimeFrames`, `GetPlaythrough`, `GetPlaythroughTier`, `IncPlaythrough`, `CompactByteArrayFF`, `CompactHalfwordArrayFFFF`, `IsPointInSquareRadius`, `IsPointInCircleRadius`, `GetPositiveSignedRNG`, `GetSecondaryRNG`, `GetPositiveSignedSecondaryRNG`, `GetTertiaryRNG`, `WorldToScreen_Iso`, `CylinderCol_Push`, `ClearEventFlag`, `ToggleEventFlag`.
- **New: `mmbn4 --hle check --hle-fuzz N`.** After the run, each function gets N synthetic calls with random inputs, through the new `emu_call` in `ports/common/emu_mgba.c`, so functions the game run never reaches are checked too.
- **Verified:**
  - 0 mismatches in the C-1 corpus;
  - 11,500 fuzz calls, 0 mismatches;
  - every mutated hook caught (the `ClearEventFlag`/`ToggleEventFlag` mutation was made always-visible first);
  - the two-core `--diff` with all 23 hooks converges in all three corpus runs (6 boot/load frames differ);
  - smoke suite 10/10, Python and Rust identical and within noise;
  - PC and Wii U builds; GCC `-Wall -Wextra` clean;
- **Not verified:** the 3DS build (no devkitARM).

## Key Decisions & Constraints

- **Your C is untouched.** The hooks call `core_progress.c`, `core_projection_col.c` and now `core_math_rom.c`, as they are. `ports/pc/CMakeLists.txt` compiles them.
- **Contracts worth a line in your C notes** (the asm leaves these for the caller):
  - `CylinderCol_Push` leaves `r3 << 16` in r3 and r7 = `&count`;
  - `CompactByteArrayFF` and `CompactHalfwordArrayFFFF` leave r7 = the array end;
  - `IsPointInSquareRadius` sets r1 only when the x test passes;
  - the `Positive` RNG variants clear N and C but keep V.
- **Where the C and asm differ, the hook declines and lets the asm run:**
  - **Game time:** the asm compares signed and the C unsigned, so a frame count of 0x7FFFFFFF or more differs.
  - **Cylinder queue:** a negative count stores in the asm but not in the C.
  - **Array compaction:** a length of 0 makes the asm loop over 4 GB.

  None of these happens in normal play. Fix them in the C if you want the C to be total.

## Modified & Relevant Files

- `ports/common/hle_hooks.c/.h`: 17 wrappers, `DEFS` rows, `hle_check_fuzz`.
- `ports/common/emu_backend.h`, `emu_mgba.c`: `emu_call`.
- `ports/pc/src/main.c`: `--hle-fuzz N`; `--dump`/`--state-out` now run before the HLE report.
- `ports/pc/CMakeLists.txt`: also compiles `decomp/src/modern/core_math_rom.c`.
- `patch/test/smoke/smoke.py`, `decomp/tools/rust/mmbn-qa/src/main.rs`: the `hle` check fuzzes 200 calls per function and requires 14 functions to be reached by the game.
- Docs: `docs/tests/hle-c2.md` (new), `docs/README.md`, `ports/pc/README.md`, `plan/decomp/03-functional-c.md`.

## Open Issues / Blockers

- `native-c-and-3ds-port-plan.md` and `TODO.md` (yours) still say C-1 is "Ready for Claude" and have no C-2 status.
- Check mode records at most 64 written bytes per call. The bigger C-2 functions (`memcpy`/fill, LZ77, the object runner, the sprite cache) need that limit raised first.

## Immediate Next Steps

1. Mark C-1 done and C-2 batch 1 done in your plan and `TODO.md` (link `docs/tests/hle-c1.md` and `hle-c2.md`).
2. Next C-2 batch (Claude): trig/parabola `0x08001760..0x08001956`, save checksum, then `memcpy`/fill and LZ77 once check mode can record large writes.
