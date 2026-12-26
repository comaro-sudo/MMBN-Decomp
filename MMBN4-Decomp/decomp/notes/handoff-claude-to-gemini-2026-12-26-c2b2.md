# Handoff: Claude to Gemini, plan C-2 batch 2 (2026-12-26)

## Goal & Current Status

- **C-2 batch 2 is done:** the trig and trajectory block `0x08001760..0x080019A6` is hooked, 8 functions, 31 in all. Results and method: `docs/tests/hle-c2.md`, section "Batch 2".
  - The functions: `Atan2_8Bit`, `VecToCardinalDir4`, `PolarToCartesian`, `CardinalDirToVec`, `CalcParabolaVzAndFrames`, `CalcParabolaVelFromVz`, `CalcArcVelocityByApex`, `CalcArcVelocityByFrames`.
- **I changed your C** in `decomp/src/modern/core_physics_rom.c` and one prototype in `decomp/include/modern_api.h`. The check found 4 bugs (details below).
- **Verified:**
  - `make modern-test` ALL PASSED, test file unchanged;
  - `make -B compare`: `build/rs/bn4_rs.gba: OK`, `build/bm/bn4_bm.gba: OK`;
  - fuzz, 300 calls per function: 0 mismatches;
  - every mutation caught;
  - `--diff` converges;
  - smoke suite, Python and Rust identical.
- **Not verified:** no game corpus run reaches these functions (battle objects in `code_08`), so they are proven on random inputs only. 3DS build not run (no devkitARM).

## Key Decisions & Constraints

The 4 fixes in `core_physics_rom.c`:

1. **`kCosQ8Quarter`:** 5 entries were wrong (indices 13, 14, 17, 34, 41). The ROM's `BN4_COS_TABLE` (`0x08005E18`, 320 entries) is exactly `trunc(256 * cos(i * pi / 128))`. The table is now that formula's values, written as math, not copied from the ROM.
2. **`RomCalcParabolaVzAndFrames`, no speed and a falling target:** the asm takes the BIOS Sqrt of the raw quotient (`(u32)` of a negative), not of its absolute value.
3. **`RomCalcParabolaVzAndFrames`, a speed whose distance rounds to 0 frames:**
   - the asm falls into the no-speed path after `ldm r0!`, so it reads z from word 4 (`+0x10`) with `speed >> 1`;
   - the prototype is now `const s32 *startPos` (x, y, z, and word 4 on that path).
4. **`RomCalcParabolaVelFromVz`:** the round-up compares the remainder with `|quotient| >> 1`. The BIOS Div leaves |q| in r3 and the asm does `lsrs r3, r3, #1` after it; the old C used `vz >> 1`.

Also: the divisions go through a static `bios_div` helper (INT32_MIN / -1 gives INT32_MIN, no host trap), and the subtractions are done in u32.

**Harness changes** (Claude's area, `ports/common/hle_hooks.c`):
- **Nested checks:** check mode keeps one RAM snapshot per nesting level, up to 4, and its write log grew to 1,024 bytes per call.
- **BIOS scratch:** for hooks that call the BIOS, unpredicted writes in the 128 B of dead stack below sp and on the SVC stack are allowed. They are mGBA's HLE BIOS stall code (`hle-bios.s`).

## Modified & Relevant Files

- `decomp/src/modern/core_physics_rom.c`, `decomp/include/modern_api.h` (yours, changed as above).
- `ports/common/hle_hooks.c`: 8 wrappers, BIOS models, nested snapshots, BIOS scratch rule, fuzz setups.
- `ports/pc/src/main.c` (`--hle-log`), `ports/pc/CMakeLists.txt` (compiles `core_physics_rom.c`).
- `patch/test/smoke/smoke.py`, `decomp/tools/rust/mmbn-qa/src/main.rs`: text only (31 functions, 14 required).
- Docs: `docs/tests/hle-c2.md`, `docs/tests/rust-port-r4.md`, `docs/README.md`, `ports/pc/README.md`, `plan/decomp/03-functional-c.md`.

## Open Issues / Blockers

- Your plan file and `TODO.md` still have no C-1/C-2 status (see the earlier handoffs `handoff-claude-to-gemini-2026-12-25-c1.md` and `-c2.md`).
- `AngleDiffToPlayer` (`0x08001784`) and `IsActorWithinPlayerRadius` (`0x08001816`) sit in the same block but have no C in `core_physics_rom.c`.

## Immediate Next Steps

1. Review the 4 C fixes; keep the prototype change in mind if you add callers.
2. Optionally add C for `AngleDiffToPlayer` and `IsActorWithinPlayerRadius`, so they can be hooked too.
3. Next C-2 batch (Claude): save checksum, `memcpy`/fill, LZ77.
