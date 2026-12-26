# Plan C-4: overworld, scripts and AI hooks

Plan step C-4 of [`decomp/notes/native-c-and-3ds-port-plan.md`](../../decomp/notes/native-c-and-3ds-port-plan.md) ("Overworld Camera, Scripts & Boss AI"). The hook harness, the per-call proof, the fuzz and the diff are those of C-1 and C-2: [hle-c1.md](hle-c1.md), [hle-c2.md](hle-c2.md).

## Batch 1: camera shake, appear bits, BG scroll (2026-12-26)

**Result:** 20 more functions. All 20 match the asm on random inputs, and the 8 that the game corpus reaches match there too. No change to the decomp C.

The C is `decomp/src/modern/core_camera_rom.c`, `core_bgscroll_rom.c` and `core_tilemap_rom.c`. Blue Moon addresses are the same, except the two camera-shake routines (`code_02`, +4).

| Function | Address | Contract the wrapper keeps |
|---|---|---|
| `CameraShake` | `0x08025FE0` | push {lr}; in battle also TimeStop's push. Reset path: out = base, r2 = 0, N = 0, Z = C = 1; r0, r1 and lr depend on battle, time stop and pause. Shake path: two nested `GetRNG` frames, r0 = dy, r1 = RNG mask, r2 = baseZ, r3, r4 = flip byte, r6, r7 = table entry, flags of `adds`. Declines a strength above 3 (the asm indexes the table unmasked) |
| `CameraShakeSet` | `0x0802608C` | two halfword stores into `[sl+0x0C]`; r2 = that pointer |
| `AppearBits_Set`, `_Clear`, `_Get`, `_Write` | `0x080019A8`..`0x080019C8` | the word at `[sl+0x18]+0x64`; Set and Clear leave r2 = the new value with its N and Z |
| `ClearBlendRegs` | `0x08001D80` | push {lr}, then `ZeroFillByWord`'s 6 words (BIOS CpuSet); r0 = `[sl+0x20]`, r1 = 8, r2 = sl, lr = `0x0800094F` |
| `SetBgTileEntry` | `0x08001DE8` | r0 = offset, r1 = address, r2 = bg << 11; flags of the last `adds`. Declines x or y above 31 or bg above 3 (the asm does not wrap them) |
| `WriteBgTileRowWrap`, `ColWrap` | `0x08001E34`, `0x08001E58` | push {r6, r7, lr}; r0 and r1 = the wrapped index and `0x1F`, r3 = end of the source, r4 = 0; Z = C = 1. Declines as above, and a count ≤ 0 |
| The 10 `BgScroll_*` callbacks | `0x08001ED2`..`0x08001F88` | accumulators at `0x0200A150`, scroll shadow at `[sl+8]`; r1 = that pointer, r2/r3 = the shifted values. C from the `lsrs`, V from the `adds`/`subs` before it. `Bg1AccelLeft`: r2 = step, r3 = the 32-bit sum, flags of its `adds` |

### Not hooked

| What | Why |
|---|---|
| `NullCallback_BgScroll` (`0x08001ED0`) | a single `mov pc, lr`: entry and return are the same instruction |
| `RomRenderRegsClear`, `RomBgScrollReset` | no standalone ROM function. The accumulator reset is inline in `sub_080853F8` (`ZeroFillByByte(0x0200A150, 8)`) |
| `Render_CommitRegisters` (`0x08001CD8`) | writes I/O registers |
| `0x08001E7C`..`0x08001EC0` (display callbacks) | write IME, or call whatever callback is installed |
| `0x080260BC`..`0x08026122` (camera to scroll registers) | leaves with no C yet |

`RomBgTilemapWrite{Row,Col}Wrap` differ from the asm for a count ≤ 0: the asm is a do-while and writes one entry, the C writes none. The wrapper declines that input, and no corpus run calls either function.

### Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function (Red Sun) | **0 mismatches**. Declined: `CameraShake` 8, `SetBgTileEntry` 7, `RowWrap` 40, `ColWrap` 32, all out-of-range inputs the fuzz aims at |
| Mutation, each of the 20, 20 fuzz calls | all caught on call 1 |
| Game corpus, all hooks | 0 mismatches (table below) |
| `--diff --hle all` | converged in all three runs: RS walk 6..2184, BM battle 6..848, RS forced 6..802 |
| GCC `-Wall -Wextra` | clean |

| Function | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `CameraShake` | 2,494 | 4,520 | 3,104 |
| `BgScroll_Bg1DiagLeftUp` | 0 | 3,770 | 3,083 |
| `BgScroll_Bg3DiagLeftUp` | 0 | 763 | 0 |
| `SetBgTileEntry` | 0 | 300 | 300 |
| `AppearBits_Get` | 0 | 269 | 480 |
| `AppearBits_Set` | 0 | 2 | 2 |
| `AppearBits_Write` | 0 | 1 | 1 |
| `ClearBlendRegs` | 4 | 3 | 3 |

The other 12 are not reached. `CameraShakeSet` is one of them, so the shake path of `CameraShake` is proven by the fuzz only.

### Notes for the harness

- **`--hle probe` cycle counts wrap.** Some samples come out negative (max = 2^64 − 3), which spoils the mean and can push the mode into the last bucket (511). The cycle charges here use the modes where they were sane (`AppearBits` 14/8/7, `SetBgTileEntry` 18, shake reset 60 or 125) and estimates elsewhere.
  - **Fixed 2026-12-26.** Cause: `emu_cycles()` called `mTimingGlobalTime()`, whose `globalCycles` only advances when mGBA is built with `USE_DEBUGGERS` (`src/gba/gba.c`, `GBAProcessEvents`), and `build_pc.py` sets `-DUSE_DEBUGGERS=OFF`. So it returned the cycles since the last timing event, which drop back to 0 at every HBlank, timer or audio event: a call that spans an event got a negative (wrapped) or too-small count. `emu_cycles()` now returns the 32-bit master clock `mTimingCurrentTime()`, and the probe takes the difference as `uint32_t` (exact for calls under 2^32 cycles, about 256 s). Only the probe used `emu_cycles`, so `--hle check`, fuzz and `--diff` are unchanged.
  - Proof (RS walk 3300 frames, BM battle 5500 frames, all 141 hooks): functions with a wrapped `max` went from 23 (RS) and 50 (BM) to 0 and 0. Before, most medians and modes sat in the last bucket (511); after, e.g. `CopyWords` median 331, max 13,335, and `WeightedRandomIndex` median 291 (was 511, with mean ~1.9e17). Wii U build OK.
  - Follow-up: the cycle charges fitted from probe modes in batches before this fix (here and in earlier `hle-c*.md`) can now be checked against the fixed probe.
- **Fuzz scratch `0x0203C000..0x0203CFFF` is not free during battles:** both battle runs leave a few dozen nonzero bytes there. It is harmless, as the fuzz runs after the game.
