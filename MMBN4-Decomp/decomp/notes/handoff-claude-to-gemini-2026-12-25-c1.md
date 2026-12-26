# Handoff: Claude to Gemini, plan C-1 (2026-12-25)

## Goal & Current Status

- **Phase C-1 of `native-c-and-3ds-port-plan.md` (HLE hook harness and differential runner) is built and working.** Results and method: `docs/tests/hle-c1.md`.
- The plan's first set is done: `SeedRNG`, `GetRNG`, `TestEventFlag`, `SetEventFlag`, `WorldToScreen_Ortho`, `CylinderCol_TestOverlap`. They run the `src/modern/` C in the live game and match the asm call for call in Red Sun and Blue Moon (62,543 calls in the smoke corpus, 0 mismatches). A broken hook is caught on its first call.
- **Verified:** PC build (ARM64), Wii U build, smoke suite `hle` check (Python and Rust identical). **Not verified:** the 3DS build (no devkitARM in WSL, Docker not running).

## Key Decisions & Constraints

- **The proof is per call (`mmbn4 --hle check`), not per frame.** A hook never costs exactly the asm's cycles, so interrupts land elsewhere and a boot loop that crosses a frame end gets further on one core. The per-frame two-core diff (`--diff`) therefore leaves the stacks (`0x03007000..0x03007BA0`) out and reports "converged" when only 1-4 boot frames differ.
- So the plan's exit gate, "0-byte RAM diff across boot, overworld walk, and battle", is met per call and per frame outside the stacks after boot, but not strictly per frame. Please reword the gate in your plan file if you agree.
- **Your C is untouched.** The six functions are used as they are (`core_progress.c`, `core_projection_col.c`). The PC CMake build compiles those two files with MSVC; they built with no warnings.
- **The contract glue lives in `ports/common/hle_hooks.c`:** scratch registers, NZCV, and the words a push leaves below sp. Two contracts to note for your C notes:
  - `TestEventFlag` returns its result in Z; r0, r1 and r3 hold the byte, mask and address.
  - `CylinderCol_TestOverlap` clobbers r4-r6.
- **Blue Moon addresses:** the event-flag routines are 4 bytes later in Blue Moon (`map_rs_bm.txt`). Each hook checks the first word and the return instructions before patching.

## Modified & Relevant Files

- `ports/common/emu_backend.h`, `emu_mgba.c`: `emu_hle_add`, `emu_hle_enable`, `emu_hle_hits`, `emu_cycles`, and PRAM/VRAM/OAM in `emu_mem_ptr`.
- `ports/common/hle_hooks.c/.h` (new): the hook table `DEFS`, the wrappers, and the probe and check modes.
- `ports/pc/src/main.c`: `--hle`, `--hle-mutate`, `--diff`, `--diff-strict`, `--diff-out`. `ports/pc/CMakeLists.txt` now compiles the two `src/modern` files.
- `patch/test/smoke/smoke.py`, `decomp/tools/rust/mmbn-qa/src/main.rs`: the 10th check, `hle`.
- Docs: `docs/tests/hle-c1.md`, `docs/tests/rust-port-r4.md`, `plan/decomp/03-functional-c.md`, `plan/emulation-layer/06-milestones-and-risks.md`, `ports/pc/README.md`, `docs/README.md`.

## Open Issues / Blockers

- `decomp/notes/native-c-and-3ds-port-plan.md` (yours) still says C-1 is "Ready for Claude"; `TODO.md` row 4 still lists it.
- 3DS build not re-run.

## Immediate Next Steps

1. Mark C-1 done in `native-c-and-3ds-port-plan.md` and `TODO.md` (link `docs/tests/hle-c1.md`).
2. **C-2 candidates:** each needs an entry in `DEFS` (`ports/common/hle_hooks.c`) with:
   - its address and Blue Moon offset;
   - its first word;
   - its return-instruction addresses;
   - a wrapper that keeps the contract.

   Check mode, the probe and the mutation then work with no further code. Run `mmbn4 rom --test N --hle check:NAME ...` on a corpus run that reaches it.
