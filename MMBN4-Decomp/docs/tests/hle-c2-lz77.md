# Plan C-2: exact timing for the LZ77 hooks (2026-12-26)

Follow-up to [batch 5](hle-c2-b5.md). `LZ77UnCompVram` and `LZ77UnCompWram` gave the right bytes, but their cycle charge was a fit, so they were left out of the run-mode `all`: with them on, `--diff` on the Red Sun walk diverged for good from frame 6 (1,142 divergent frames).

**Result:** the charge is no longer fitted. It is mGBA's own count, spent in mGBA's own BIOS code. Both hooks are back in `all`.

## What the `svc` path does

`ext/mgba/src/gba/bios.c` (`GBASwi16`, `_unLz77`):

1. At the `svc`, `_unLz77` does the whole unpack at once. It counts 20, plus 14 per step, 18 per literal or match, 10 per matched byte (4 more for VRAM), plus every bus access through `cpu->memory.load*/store*`. Those add the region's wait states and the cartridge prefetch effect.
2. That count (`biosStall`), less 18, is burnt in a loop in the HLE BIOS (`hle-bios.s`, `StallCall`), in system mode, where IRQs are taken at any instruction.

A fit cannot match step 1, and a charge added by the hook (at once, or in 64-cycle slices) puts IRQs in other places than step 2.

## What the hook does now

- `save_lz77.c`, `lz77_unpack`: the same bus accesses in the same order as `_unLz77`, with the same fixed costs. The bytes written are the C's (`Lz77Decompress`), so the proof of the C is unchanged.
- `emu_backend.h`, `emu_timed_load` / `emu_timed_store`: one access by the running CPU, adding its cost.
- `emu_backend.h`, `emu_hle_bios_stall`: the hook hands the count over. `emu_mgba.c` then does what `GBASwi16` does after `_unLz77` (`ARMRaiseSWI` with `biosStall` set), so the BIOS's own loop runs and returns to the `bx lr`, which runs as asm.
- Also fixed: a replaced `svc` that runs as asm (a declined call) now charges the `svc`'s own fetch (1 + sequential wait states). mGBA adds it for `SWI` and not for `BKPT`, so those calls were a few cycles short.

The four `HLE_CYCLES_LZ77_*` constants and the exclusion (`run_selected` in `hle_core.c`) are gone. The sliced charge of long calls stays for the other hooks.

The decompression is still not faster under emulation: the BIOS loop burns the same emulated cycles. That is the point of an exact charge.

## Diff results

PC build, ARM64. "Divergent" counts frames whose EWRAM, IWRAM without stacks, PRAM, VRAM or OAM differ from the unhooked run.

| Run | LZ77 calls (VRAM / WRAM) | Only the 2 LZ77 hooks | All 141 hooks | 139 hooks, without LZ77 |
|---|---|---|---|---|
| RS walk, 3,300 frames | 0 / 32 | **IDENTICAL** | converged, 12 divergent, 6..2185 | converged, 12 divergent, 6..2185 |
| BM battle, 5,500 frames | 1 / 20 | **IDENTICAL** | converged, 10 divergent, 6..848 | converged, 10 divergent, 6..848 |
| RS forced battle, 4,000 frames | 1 / 22 | **IDENTICAL** | converged, 36 divergent, 6..802 | converged, 36 divergent, 6..802 |

## Limits

- The match is with **mGBA's HLE BIOS**, which the ports use, not with a real GBA BIOS.
- `lz77_unpack` mirrors `_unLz77` of mGBA 0.10.5. An mGBA update that changes the BIOS's costs must be mirrored; `--diff --hle LZ77UnCompVram,LZ77UnCompWram` reporting IDENTICAL is the check.
- The VRAM calls reached in the corpus are two, so the VRAM path has little in-game coverage. Display mode 2's VRAM stall goes through the same mGBA access functions, but no run reached it with an unpack as far as known.

## Gate

- `--hle check` (the three corpus runs) and `--hle-fuzz` 300 calls (RS, BM): 0 bad. The printed output is byte-identical to the one from before this change.
- Mutation (`--hle check:GetRNG,<hook> --hle-mutate <hook> --hle-fuzz 20`): `LZ77UnCompWram` 36 of 36 calls bad, `LZ77UnCompVram` 20 of 20.
- Smoke `hle`, Python and `mmbn-qa`: same PASS line (670,908 calls of 141 functions).
- GCC `-Wall -Wextra -fsyntax-only` on `ports/common/hle/*.c`: no warnings. The Wii U port builds. The 3DS port was not built (no devkitARM here).
- The builds were run, not played: nothing was tried on a Wii U console or emulator.

## Merge (2026-12-26)

Cherry-picked onto `main` with the probe clock fix and merged together with `claude/merge-cprep2` (`981f943`). Gate on the combined build, 141 hooks: fuzz RS and BM and the three corpus runs, 0 bad (outputs byte-identical to the pre-merge reference); `--diff --hle all` (LZ77 now included) converged on all three runs at the reference frames (RS walk 6..2185, BM battle 6..848, RS forced 6..802); GCC clean; `make modern-check` OK (139 files), `modern-test` ALL PASSED, `make -B compare` RS and BM OK; smoke `hle` Python and Rust identical (670,908 calls of 141, 64 required); Wii U build OK.
