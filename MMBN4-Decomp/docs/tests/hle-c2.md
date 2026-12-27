# Plan C-2: 63 more hooked functions and synthetic calls (2026-12-25/26)

Plan step C-2 of [`decomp/notes/native-c-and-3ds-port-plan.md`](../../decomp/notes/native-c-and-3ds-port-plan.md) ("Core Engine & Object Runtime, `code_00`-`code_02`"), first batch. The harness, the per-call proof and the diff are those of C-1: [hle-c1.md](hle-c1.md).

Batch 1 (2026-12-25) is the first part of this page. Batch 2 (2026-12-26), the trig and trajectory block, batch 3 (2026-12-26), memory, BCD, lists and time, and batch 4 (2026-12-26), the sprite setters, have their own sections: [batch 2](#batch-2-trig-and-trajectories-2026-12-26), [batch 3](#batch-3-memory-bcd-lists-and-time-2026-12-26), [batch 4](#batch-4-sprite-setters-2026-12-26).

**Result of batch 1:** the hook table grows from 6 to 23 functions.
- Each new function matches the asm call for call in Red Sun and Blue Moon, in the game (the C-1 corpus) and on random inputs.
- A new mode, `--hle-fuzz N`, calls every function N times straight from the CPU after a run. It covers the 9 functions the corpus never reaches (game clear, the isometric camera, ...). On those, a deliberately broken hook is caught on its first call.

## The new functions (Red Sun addresses)

All are in `code_00` (same address in Blue Moon) except the two event-flag routines (`code_02`, Blue Moon +4). Each wrapper in `ports/common/hle_hooks.c` takes its result from the `decomp/src/modern/` function and rebuilds the asm's registers, NZCV and stack words.

| Function | Address | C (`decomp/src/modern/`) | Contract the wrapper keeps |
|---|---|---|---|
| `CountBcdDigits` | `0x08000A94` | `RomCountBcdDigits` | r0 = r1 = digit count; C = V = 0 |
| `CapIncrementGameTimeFrames` | `0x08000C2C` | `CapIncrementGameTimeFrames` | r0 = new frames, r1 = cap `0x014988F0`, r3 = progress; flags of the signed compare. Declines when frames + 1 is negative as signed (the asm compares signed, the C unsigned) |
| `GetPlaythrough` | `0x08000C44` | `GetPlaythrough` | r0 = byte +0x0D of `[sl+0x44]`, r3 = the struct; no flags |
| `GetPlaythroughTier` | `0x08000C4C` | `GetPlaythroughTier` | r0 = min(playthrough, 2) (signed); flags of `cmp r0, #2` / `movs` |
| `IncPlaythrough` | `0x08000C5A` | `IncPlaythrough` | +1 below 0x62 (signed); r0 = the byte, flags of `cmp` / `adds` |
| `CompactByteArrayFF` | `0x08000CD6` | `RomCompactByteArrayFF` | push {r5, r6, lr}; r1 = 0xFF, r2 = the last byte, r7 = end; Z = C = 1. Declines on length 0 (the asm loops over 4 GB) or a non-RAM array |
| `CompactHalfwordArrayFFFF` | `0x08000CFC` | `RomCompactHalfwordArrayFFFF` | push {r5-r7, lr}; r1 = 0, r2 = the last halfword, r3 = 0xFFFF; Z = C = 1. Declines as above |
| `IsPointInSquareRadius` | `0x080017DE` | `RomIsPointInSquareRadius` | r2 = 2 × half size; unsigned compares; r1 = dy only if the x test passed |
| `IsPointInCircleRadius` | `0x080017F8` | `RomIsPointInCircleRadius` | r1 = dy², r2 = dy, r4 = r²; flags of `cmp r4, r0` |
| `GetPositiveSignedRNG` | `0x08001B16` | `StepPositiveSignedRNG` | as `GetRNG`, then `lsls`/`lsrs #1`: N = 0, C = 0, V kept |
| `GetSecondaryRNG` | `0x08001B30` | `StepRNG` | as `GetRNG` on `0x020015D4` |
| `GetPositiveSignedSecondaryRNG` | `0x08001B46` | `StepPositiveSignedRNG` | as above on `0x020015D4` |
| `GetTertiaryRNG` | `0x08001B60` | `StepRNG` | as `GetRNG` on `0x02001E98` |
| `WorldToScreen_Iso` | `0x080035E0` | `RomWorldToScreenIso` | push {r4-r7, lr} and push {r8}; r0/r1 = screen x/y, r2 = 1/0, r3 = camera; C = V = 0 |
| `CylinderCol_Push` | `0x0800366C` | `RomCylinderColPush` | push {lr}; r1/r2 packed (16.16 → 16), **r3 = height/radius << 16**, r7 = count address; full queue: r0 = count, flags of `cmp #0x20`; else 5 words stored, r0 = count + 1, flags of `adds`. Declines on a negative count |
| `ClearEventFlag` | `0x08025068` | `EventFlagClear` | as `SetEventFlag` (`bics`) |
| `ToggleEventFlag` | `0x08025084` | `EventFlagToggle` | as `SetEventFlag` (`eors`) |

The return instructions were found by scanning each function to the next label. Every first word matches in Blue Moon. The one bug the check found while building was in `CylinderCol_Push`: the asm leaves `r3 << 16` in r3 and the first wrapper did not. It failed on every call (r3 `20040000` vs `00002004`) and passed after the fix.

## In the game (`--hle check`, the C-1 corpus)

Calls per run (vanilla US ROMs, same inputs as C-1). 0 mismatches in every run:

| Function | Red Sun walk (3,300) | Blue Moon battle (5,500) | Red Sun forced battle (4,000) |
|---|---|---|---|
| `CountBcdDigits` | 0 | 11,188 | 11,992 |
| `CapIncrementGameTimeFrames` | 3,259 | 5,469 | 3,964 |
| `GetPlaythrough` | 47 | 47 | 47 |
| `GetPositiveSignedRNG` | 0 | 96 | 93 |
| `GetSecondaryRNG` | 2,526 | 764 | 35 |
| `GetPositiveSignedSecondaryRNG` | 0 | 116 | 60 |
| `CylinderCol_Push` | 5,555 | 2,243 | 90 |
| `ClearEventFlag` | 245 | 230 | 248 |
| `CompactHalfwordArrayFFFF` | 0 | 1 (declined) | 1 (declined) |
| the other 8 | 0 | 0 | 0 |

The six C-1 functions give the same counts as in [hle-c1.md](hle-c1.md), all matching.

## Synthetic calls (`--hle-fuzz N`)

The corpus never reaches 9 of the functions: `GetPlaythroughTier`, `IncPlaythrough`, `CompactByteArrayFF`, `IsPointInSquareRadius`, `IsPointInCircleRadius`, `GetTertiaryRNG`, `WorldToScreen_Iso` and `ToggleEventFlag`, and `CompactHalfwordArrayFFFF` (only declined calls). Some, like the game-clear routines, are hard to reach with a short input script.

`--hle-fuzz N`, after the run of a `--hle check`, works in four steps:

1. For each checked function, it sets up N calls with random inputs:
   - arguments in r0-r7;
   - the RNG state;
   - a flag id below 0x4000;
   - camera and object positions near each other, so both the in-range and out-of-range paths run;
   - cylinder entries and queue counts from 0 to 33 (sometimes negative);
   - playthrough bytes around 2 and 0x62;
   - game times around the cap;
   - arrays of 1-24 bytes, half of them 0xFF;
   - points and radii, small or near the s16 limit.
2. It calls the function with the new backend call `emu_call` (`ports/common/emu_mgba.c`). That sets the registers, runs the CPU in system mode with IRQs masked, and stops when the function returns to a trap address. sp and sl come from the run's last real call.
3. The check hooks fire as in the game. The C runs on a snapshot and is undone, then the asm runs and is compared. The seed is fixed (`9E3779B9`), so a run repeats exactly.
4. The game state is spent afterwards, so `--dump` and `--state-out` are now written before the fuzz.

Red Sun, 1,300 boot frames, then 500 calls per function: **11,500 synthetic calls, 0 mismatches**, 24 s in all. The only declines are the documented cases: 94 negative game times and 36 negative cylinder counts.

Mutation on the fuzz alone: each hook in turn, with `--hle-mutate` and 50 calls. **All 11 tried were caught on call 1**: the 9 above plus `WorldToScreen_Ortho` and `CountBcdDigits`, checked by the fuzz alone.

## Mutation check in the game

Blue Moon battle run, 5,500 frames. Each of the 14 functions the game reaches is broken in turn (`--hle-mutate`), under `--hle check` and under `--diff` with only that hook:

| Mutated | `--hle check` | `--diff` |
|---|---|---|
| SeedRNG | caught on call 1 (r0) | converged: frames 11..193 differ, then the seed is overwritten |
| GetRNG | caught on call 1 (r0) | diverged at frame 6 |
| TestEventFlag | caught on call 1 (Z flag) | diverged at frame 10 |
| SetEventFlag | caught on call 1 (r0) | diverged at frame 10 |
| WorldToScreen_Ortho | caught on call 1 (r0) | diverged at frame 1,812 |
| CylinderCol_TestOverlap | caught on call 1 (r0) | diverged at frame 851 |
| CountBcdDigits | caught on call 1 (r0) | diverged at frame 724 |
| CapIncrementGameTimeFrames | caught on call 1 (r0) | diverged at frame 12 |
| GetPlaythrough | caught on call 1 (r0) | converged: frames 10..193 differ |
| GetPositiveSignedRNG | caught on call 1 (r0) | diverged at frame 1,597 |
| GetSecondaryRNG | caught on call 1 (r0) | diverged at frame 850 |
| GetPositiveSignedSecondaryRNG | caught on call 1 (r0) | diverged at frame 1,726 |
| CylinderCol_Push | caught on call 1 (the stored entry) | diverged at frame 851 |
| ClearEventFlag | caught on call 1 (r0) | diverged at frame 10 |

`ClearEventFlag` was **not** caught at first. Its mutation cleared flag id + 1 instead of id, and in all 230 calls that neighbouring flag was already clear, so nothing changed. The mutation for clear and toggle is now one that always shows: clear sets the bit, and toggle does nothing. Both are caught on call 1.

Two mutations "converge" in `--diff`: the broken seed and the broken playthrough value are overwritten when the save loads (frame 194). That is the C-1 case too: [hle-c1.md](hle-c1.md) lists the broken `SeedRNG` as "diverged at frame 11", but that run's exit code was also 3, converged. This is why `--hle check` is the proof and the diff the system check.

## Per-frame diff

Two cores, A plain and B with all 23 hooks running the C, on the corpus:

| Run | Result |
|---|---|
| Red Sun walk, 3,300 frames | converged: 6 divergent frames (10..2,184), identical from 2,185 on |
| Blue Moon battle, 5,500 frames | converged: 6 divergent frames (10..193), identical from 194 on |
| Red Sun forced battle, 4,000 frames | converged: 6 divergent frames (10..802), identical from 803 on |

With C-1's six hooks it was 1-4 frames. The new hooks' cycle charges are estimates, so timing differs a little more (see [hle-c1.md](hle-c1.md), "Why not 0 every frame"). The last divergent frames are single boot or load loops that end a frame earlier or later on one core, and game state is identical afterwards.

In these runs `CompactHalfwordArrayFFFF` ran as C once per battle run (hits = 1). In check mode those calls were declined: the 64-byte write log overflowed, so the check could not record the call.

## Smoke check

The `hle` smoke check (`smoke.py` and `mmbn-qa`) now:
- passes `--hle-fuzz 200` to both runs (Blue Moon battle, Red Sun forced battle);
- requires every call to match;
- requires the 14 functions the game calls there to be reached by the game itself (calls > 200);
- requires every function to get its synthetic calls;
- still requires the mutated `GetRNG` to be caught.

Result: `PASS hle: 108427 calls of 23 functions match the asm (RS, BM; 15 reached by the game, 200 random calls each per run); a broken GetRNG is caught`. The count of 15 includes `CompactHalfwordArrayFFFF`, whose one in-game call is declined. The full suite passes 10/10.

**A/B** (rule: Rust-first): `smoke --list` and `-k hle` print the same text in Python (`MMBN_PY_TOOLS=1`) and Rust, with CR stripped.

| | Runs (s, alternating) | Median |
|---|---|---|
| Python | 92.81, 92.95, 93.48 | 92.95 s |
| Rust | 92.76, 93.37, 93.45 | 93.37 s |

The ranges overlap, so this is within noise. Rust stays the default and Python the reference. The time is the three `mmbn4.exe` runs (about 10 s more than C-1, from the 2 × 4,600 synthetic calls).

## Batch 2: trig and trajectories (2026-12-26)

**Result:** 8 more functions, 31 in all. They are the trig and trajectory block `0x08001760..0x080019A6` (`decomp/src/modern/core_physics_rom.c`). All 8 match the asm on random inputs, after fixes to the C. The game corpus does not reach them: their callers are battle objects (`code_08`, 20 calls).

| Function | Address | Calls | What the wrapper keeps |
|---|---|---|---|
| `Atan2_8Bit` | `0x08001760` | BIOS ArcTan2 | push {lr}; r1 = the BIOS polynomial's a (or y on an axis), r2 = dy >> 16, r3 = 0x170; C = bit 7 of the 16-bit angle |
| `VecToCardinalDir4` | `0x0800176E` | Atan2_8Bit | as Atan2_8Bit, plus its push and lr = `0x0800177B` |
| `PolarToCartesian` | `0x080017A8` | (none) | r2 = radius × sin, r3 = radius × cos (the ROM tables); C = bit 7 of r2. Declines an angle above 255 |
| `CardinalDirToVec` | `0x080017C8` | PolarToCartesian | lr = `0x080017D7`. Declines a direction above 4 |
| `CalcParabolaVzAndFrames` | `0x08001834` | Div, Sqrt | three paths, see below |
| `CalcParabolaVelFromVz` | `0x080018AE` | Div ×3 | r3 = \|vx\|, r7 = start y, lr = `0x080018E7`. Declines a zero divisor |
| `CalcArcVelocityByApex` | `0x080018EC` | Atan2, Sqrt, Div, Polar, Div | r3 = gravity, r4 = dir 0-7, r6 = 0xE0, r7 = r8. Declines half-frames ≤ 0 |
| `CalcArcVelocityByFrames` | `0x08001956` | Atan2, Sqrt, Div, Polar, Div | r3 = \|vz\|, lr = `0x0800198D`. Declines frames ≤ 0 |

### What the harness needed

- **Nested checks.** Four of these call hooked functions. Check mode now keeps one RAM snapshot per nesting level (up to 4), so an inner check no longer overwrites the outer one. The write log per call grew from 64 to 1,024 bytes.
- **The BIOS.** The port loads no BIOS file, so Div, Sqrt and ArcTan2 are mGBA's HLE versions (`ext/mgba/src/gba/bios.c`). The wrappers rebuild the registers those leave (Div: r1 = remainder, r3 = \|quotient\|; ArcTan2: r1, r3).

  For a long enough stall, mGBA runs the call through its BIOS code (`hle-bios.s`). That code pushes {r2, lr} on the caller's stack and four words on the SVC stack. These are emulator scratch, not part of the function. **For functions that call the BIOS, check mode allows writes it did not predict in the 128 bytes of dead stack below the entry sp and on the SVC stack.** Predicted writes must still be there. Registers, NZCV and all other RAM stay strict, and functions without BIOS calls keep the full check.
- **`--hle-log FILE`** writes every mismatch, with the entry and return sp of each failing call.
- **The fuzz context** comes from real calls only. Nested calls during the fuzz used to replace it, so sp drifted down by 10 KB over a run.

### What the check found in the C

Before the fixes, 5 of the 8 failed on random inputs. Four bugs, all fixed in `core_physics_rom.c`:

1. **The cos table.** The ROM's table (`0x08005E18`, 320 entries) is exactly `trunc(256 × cos(i × π/128))`. The C's hand-typed quarter table had 5 wrong entries (13, 14, 17, 34, 41), which broke `PolarToCartesian` and the vy of both arc functions. Regenerated from the formula.
2. **`CalcParabolaVzAndFrames`, no speed and a falling target.** The asm takes the BIOS Sqrt of the raw quotient. A negative quotient reads as a large u32, giving 0x100 frames where the C's `abs` gave 1.
3. **`CalcParabolaVzAndFrames`, 0 frames.** A speed whose distance rounds to 0 frames makes the asm fall into the no-speed path with its pointer already past x and y (`ldm r0!`). So it reads z from word 4 (`+0x10`) and uses half the speed. The C's prototype is now `const s32 *startPos` with that documented.
4. **`CalcParabolaVelFromVz` rounding.** The asm compares the remainder with \|quotient\| / 2, not vz / 2: the BIOS Div has already replaced r3 (vz) with \|quotient\|. Frames came out 0x7F where the asm gives 0x80.

The divisions now go through one `bios_div` helper (INT32_MIN / -1 cannot trap the host). `make modern-test` passes unchanged, and both ROMs are still byte-identical (`make -B compare`, RS and BM).

### Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function (Red Sun) | **0 mismatches**. Nested calls included, `Atan2_8Bit` has 1,157 calls and `PolarToCartesian` 1,126. Declined: VelFromVz 70, Apex 48, ByFrames 52 (the zero-divisor and ≤ 0 inputs the fuzz aims at) |
| Mutation, each of the 8, 50 fuzz calls | all caught on call 1 |
| Game corpus, all 31 hooks | the 23 earlier functions still 0 mismatches; the 8 new ones not reached |
| `--diff`, all 31 hooks | converged in all three runs, the same 6 boot and load frames as batch 1 |
| Smoke `hle` | `PASS hle: 113893 calls of 31 functions match the asm`; Python and Rust identical |

A/B on the `hle` smoke check, 3 alternating pairs: Python 112.44, 122.17, 115.15 s (median 115.15 s); Rust 115.98, 111.72, 110.71 s (median 111.72 s). The ranges overlap, so Rust stays the default.

## Batch 3: memory, BCD, lists and time (2026-12-26)

**Result:** 13 more functions, 44 in all: the utility leaves `0x08000938..0x08000CD4` of `code_00` (same addresses in Blue Moon). All 13 match the asm on random inputs and in the game, after one fix to the C. Seven are reached by the game corpus, six of them in every run.

| Function | Address | C (`decomp/src/modern/`) | Contract the wrapper keeps |
|---|---|---|---|
| `ZeroFillByWord` | `0x08000938` | `ZeroFillByWord` (`core_input.c`) | BIOS CpuSet fill: push {r0-r3, lr} and the zero word at sp-24; only lr and NZCV change. Declines VRAM/OAM/PRAM, an unaligned dst and a length ≥ 4 MB (CpuSet's 20-bit count) |
| `CopyBytes` | `0x08000978` | `CopyBytes` | copies from the end down; r2 = 0, r3 = src[0]; Z = C = 1. ROM sources through a buffer, RAM in place (overlap as in the asm). Declines length 0 and non-RAM dst |
| `CopyWords` | `0x08000994` | `CopyWords` | BIOS CpuSet copy: push {r0-r3, lr}; C = bit 1 of the length, V kept. Declines unaligned, non-RAM dst (the per-frame copy to the BG registers at `0x04000008`) |
| `BcdConvert` | `0x08000A38` | `RomBcdConvert` | push {r4, r7, lr}; overflow: r1 = 99999999 and flags of the compare; else r1 = 1, r2 = result, r3 = 0 |
| `ShuffleByteList_{Primary,Secondary}RNG` | `0x08000AAA`, `0x08000ADE` | `RomShuffleByteList` | 8 stack words (length, the last first index, list, 1, r4-r6, lr); r3 = the last first index; Z = C = 1. Declines length ≤ 0 or 0 swaps |
| `ShuffleHalfwordList_{Primary,Secondary}RNG` | `0x08000B12`, `0x08000B4A` | `RomShuffleHalfwordList` | as above, r3 = index × 2 |
| `PickRandomByte_PrimaryRNG` | `0x08000B82` | `RomPickRandomByte` | the RNG call's stack and NZCV, then the BIOS Div: r1 = remainder, r3 = \|quotient\| |
| `SortByteArrayAscending` | `0x08000B96` | `RomSortByteArrayAscending` | push {r4, r6, lr}; r2 = list[length - 1], r3 = length |
| `BcdTime` | `0x08000BBC` | `RomBcdTime` | 7 stack words incl. the nested BcdConvert frame; r2 = hms << 8. Declines the overflow path: its `pop {pc}` pops the saved r4 (the asm would crash) |
| `FramesToHoursMinutesSeconds` | `0x08000C6A` | `RomFramesToHms` | r0 = r3 = seconds, r1 = hours, r2 = minutes; NZ of the leftover frames |
| `WeightedRandomIndex` | `0x08000CA0` | `RomWeightedRandomIndex` | r0 = r2 = index, r1 = roll + 1, r3 = the weight; weights may be in ROM. Declines a zero weight sum |

### What the check found

- **BCD compares, fixed in the C.** The asm's `cmp; bmi` tests the sign of a - b, and the C used a signed `a >= b`. They differ when a - b overflows, so for large negative values the asm returns 0x99999999 and the C converted. `RomBcdConvert` and `RomBcdTime` now test the sign of the difference (`core_util_rom.c`, Gemini's file: noted in `decomp/notes/handoff-claude-to-gemini-2026-12-26-c2b3.md`). `make modern-test` passes and both ROMs stay byte-identical.
- **A loop through the entry.** `CopyBytes` branches back to its first instruction (`subs r2, #1`), so the entry BKPT fires on every byte. In HLE mode that is harmless: a later hit copies the bytes left. Check mode now ignores a re-entry with the same sp and lr while its call is pending, so these no longer count as declined calls.
- **Cycle charges.** With all 44 hooks the RS forced battle diverged for good. Each copy hook alone converged; together, their low charges moved interrupts far enough. `CopyBytes` now charges 15 cycles a byte (`--hle probe`), and the two CpuSet wrappers 110 cycles plus 10 (fill) or 16 (copy) a word, from the BIOS loop. With those the run converges at frame 803 again, as with 31 hooks.

### Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function (Red Sun) | **0 mismatches**, 0 declined except `CopyWords` to I/O in the game part |
| Mutation, each of the 13, 20 fuzz calls | all caught on call 1 |
| Game corpus, all 44 hooks | 0 mismatches. Reached: `ZeroFillByWord` (2,560 / 864 / 136 calls in the three runs), `CopyBytes` (48 / 32 / 48), `CopyWords` (13 / 7,790 / 6,416 checked), `WeightedRandomIndex` (97 each), `BcdConvert` (about 12,000 in each battle), the two halfword shuffles (1-2 per battle) |
| `--diff`, all 44 hooks | converged in all three runs: RS walk 6..2184, BM battle 6..848 (193 with 31 hooks: the extra hooks move timing in the load frames), RS forced 6..802 |
| Smoke `hle` | `PASS hle: 196030 calls of 44 functions match the asm`; Python and Rust identical |

The smoke check's required list grows from 14 to 20 functions: the six new ones the game reaches and no other fuzzed hook calls. `BcdConvert` stays out, as the `BcdTime` fuzz calls it.

## Batch 4: sprite setters (2026-12-26)

**Result:** 25 more functions, 69 in all. They are `SpriteObj_InitFromData` (`0x080028C4`) and the accessors `0x08002DEC..0x0800309C` of `code_00` (same addresses in Blue Moon), with the C in `decomp/src/modern/core_oam_rom.c`. All 25 match the asm on random inputs and in the game, after two fixes to the C. Ten are reached by the game corpus, the busiest thousands of times per run.

Every accessor finds its SpriteObj at `obj + ((obj[2] >> 4) << 4)`. It leaves r3 = that address and the NZCV of the `adds`, except where a later instruction sets flags. Most take the object in r5, the getters in r0. `struct RomSpriteObj` matches the 0x38-byte layout up to `+0x17`. From `+0x18` it holds host pointers, so the wrappers copy the fields between GBA RAM and a host struct.

| Function | Address | Contract the wrapper keeps |
|---|---|---|
| `SpriteObj_InitFromData` | `0x080028C4` | r5 is the SpriteObj itself (no offset); r0 = 8; C and V of `adds r0, #4`. Declines a null archive |
| `SetPaletteIndex`, `SetAnimIndex`, `SetAnimIndex_Alt`, `SetFlashColor` | `0x08002DEC`, `0x08002E04`, `0x08002E10`, `0x08002F22` | the byte or halfword store |
| `GetPaletteIndex`, `GetFlashColor` | `0x08002DF8`, `0x08002F2E` | r0 = the field |
| `SetPaletteBankMax` → `SetPaletteBank` | `0x08002E1C` → `0x08002E20` | r1 = bank << 4 (0xF0 for Max), r0 = new attr2Hi, r2 = 0xF0. Declines r1 with bits outside 0xF0 (the asm ORs it in unmasked) |
| `GetPaletteBank`, `ClearPaletteBank` | `0x08002E34`, `0x08002E44` | r0 = attr2Hi, r1 = bank bits / 0xF0 |
| `GetAnimFrameStatus` | `0x08002E56` | r0 = status (bits 6-7 cleared while a delay runs), r1 = r2 = anim index; flags of `cmp delay, #0` |
| `SetPriority`, `SetPaletteBankIdx`, `SetFlip` | `0x08002E80`, `0x0800309C`, `0x08002FAE` | the shifted argument, the new byte, the mask; C = 0. Decline values above 3 / 15 / 3 (unmasked in the asm) |
| `PauseAnim`, `ResumeAnim` | `0x08002E96`, `0x08002EAC` | r0 = new flags, r1 = 4 |
| `ClearFlashColor` | `0x08002F3A` | r0 = 0, Z = 1 |
| `SetMosaicHV`, `EnableMosaic` | `0x08002F48`, `0x08002F54` | size 0 or attr bits 0: DisableMosaic's result. Else attr0Hi \|= attr bits and the size goes into the high byte of the mosaic shadow (`[sl+8]+2`); r1 = the new halfword, r3 = `[sl+8]` |
| `DisableMosaic`, `GetMosaic` | `0x08002F7E`, `0x08002F90` | r1 = attr0Hi, r0 = 0x10 / r0 = size, r2 = attr0Hi & 0x10 |
| `GetFlip` | `0x08002FD0` | r0 = flip, r1 = 0x30 |
| `SetSubOamBit`, `ClearSubOamBit` | `0x08003010`, `0x08003026` | r0 = new mask, r1 = bit. Decline an index ≥ 32 |

### What the check found

- **Two fixes to the C** (`core_oam_rom.c`, Gemini's file: `decomp/notes/handoff-claude-to-gemini-2026-12-26-c2b4.md`):
  1. `RomSpriteObjInit` cleared the whole struct with `memset`. The asm stores only some fields. It keeps bytes +1 and +2 (anim delay and status; +2's high nibble is the sub-struct offset), the tile number, the screen position, `curFrameTiles` and `frameMeta[0]`. The C now clears exactly what the asm stores.
  2. Mosaic had only the attribute bit. `RomSpriteObjEnableMosaic` (the size in the mosaic register shadow, attribute bits from the caller, and 0 meaning disable) and `RomSpriteObjGetMosaic` are new.
  `make modern-test` passes unchanged, and both ROMs stay byte-identical.
- **Shared exits.** `SetPaletteBankMax` tail-calls `SetPaletteBank`, and both mosaic entry points can end in `DisableMosaic`, so two calls end at one `mov pc, lr`. Check mode and the probe now put one hook on each return address. It closes every pending call that ends there, innermost first. All three install paths now locate every function before patching any: before, the BKPT over a shared exit failed the next function's return check.
- **Not hooked:** the object list (`0x0800312C..0x080033D4`) and the sprite cache (`0x08002A18..0x08002BA6`). Their C uses host-pointer structs (`struct RomObjectNode *`, `const void *ptrs[8]`), not the ROM's fixed RAM addresses (the list head at `0x02009E40`, the tail at `0x0200A4C0`, the current object at `0x0200B48C`). The runner `0x0800314C` dispatches through ROM tables into game code, so it is not a leaf. Proving these needs a GBA-address version of the C (noted in the handoff).

### Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function (Red Sun) | **0 mismatches**. Declined: the out-of-range arguments the fuzz aims at (about 10% for the unmasked setters) and the null archive |
| Mutation, each of the 25, 20 fuzz calls | all caught, on call 1 (call 2 where call 1 was a declined input) |
| Game corpus, all 69 hooks | 0 mismatches. Reached: `SetPaletteIndex` (2,498 / 834 / 175 calls in the three runs), `SetPriority` (3,068 / 1,494 / 76), `SetFlip` (575 / 750 / 58), `ClearFlashColor`, `SetFlashColor`, `SetMosaicHV`, `DisableMosaic`, `PauseAnim`, `InitFromData` (14 / 4 / 9) and `SetAnimIndex_Alt` |
| `--diff`, all 69 hooks | converged in all three runs, at the same frames as with 44 (RS walk 6..2184, BM 6..848, RS forced 6..802) |
| Smoke `hle` | `PASS hle: 211662 calls of 69 functions match the asm`; Python and Rust identical |

The smoke check's required list grows from 20 to 28: the 8 sprite functions both smoke runs reach. `DisableMosaic` and `SetPaletteBank` stay out, as the fuzz of `EnableMosaic` and `SetPaletteBankMax` calls them nested.

## Merge of batches 5, 6, C-3 and C-4 batch 1 (2026-12-26)

Four worktree agents ran in parallel (plan [06-agent-batches.md](../../plan/decomp/06-agent-batches.md)). The main session merged their branches into `claude/step0` together with Gemini's ROM-traced C prep (`gemini/cprep`), then ran the full gate on the merged build.

| Batch | Results page | Hooks | Branch commit |
|---|---|---|---|
| C-2 batch 5: save checksum, LZ77 BIOS wrappers | [hle-c2-b5.md](hle-c2-b5.md) | 4 | `000ae34` |
| C-2 batch 6: object list, spawns, sprite cache | [hle-c2-b6.md](hle-c2-b6.md) | 17 | `97d76e4` |
| C-3 batch 1: battle panels, state, actor HP | [hle-c3.md](hle-c3.md) | 31 | `00de45b` |
| C-4 batch 1: camera shake, appear bits, BG tiles and scroll | [hle-c4.md](hle-c4.md) | 20 | `be142dc` |

**Result: 141 hooked functions.**

### What the merge needed

- **Hook ids past 192.** A Thumb BKPT has an 8-bit immediate, and mGBA keeps `0x00..0x3F`. Check mode with 141 functions installs about 300 hooks: entries plus exits.
  - Hook id now uses immediate `0x40 + id % 192`, and the handler steps the id by 192 until the hook's address matches the BKPT's, up to 1,024 hooks.
  - Ids below 192 behave as before.
- **The name list** (`hle_list`, shown in "unknown hook" messages) grew from 1,024 to 8,192 bytes.
- **LZ77 out of the run-mode `all`** (fixed 2026-12-26: the hooks now charge mGBA's exact per-access cost and are back in `all`, see [hle-c2-lz77.md](hle-c2-lz77.md)).
  - The cause: with `LZ77UnCompWram` on, `--diff` on the RS walk diverged for good, from frame 6 (1,142 frames). It is the only hook that does this. A bisect over the seven new hooks the walk reaches cleared the other six. It diverges in batch 5's own 48-hook setup too.
  - Why: its cycle charge is a fit. mGBA charges an LZ77 per access, with the wait states of every load and store (`ext/mgba/src/gba/bios.c`, `_unLz77`), and then spends the stall in its BIOS loop.
  - So both LZ77 hooks stay in `--hle check all` and the fuzz, which prove their output, but `--hle all` doesn't run them. They can still be run by name.
- **Blocks:** C-3 batch 1 and C-2 batch 5 branched before batch 4. Their table rows, wrappers and fuzz blocks were moved into the current file as whole blocks. A check confirmed that every line each agent added is in the merged file.

### Results

| Check | Result |
|---|---|
| Fuzz, all 141, Red Sun and Blue Moon (300 calls each) | 0 mismatches. Declines are the deliberate out-of-range inputs, the CopyWords write-log overflow and PanelGetPtr calls nested past depth 4 |
| Game corpus, all 141 (RS walk, BM battle, RS forced battle) | 0 mismatches in all three |
| `--diff --hle all` | all three converge, at the frames of the 69-hook build: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| `make modern-check`, `modern-test`, `compare` RS and BM | OK (133 files), ALL PASSED, both ROMs byte-identical |
| GCC `-Wall -Wextra` syntax check, Wii U build | clean, builds. The 3DS build was not run: devkitARM is not installed in WSL |
| Smoke `hle` | 64 required hooks (`mmbn4 --hle-required`): the 28 earlier ones and 36 of the merged batches that the battle runs reach |

## Merge of gemini/cprep2 (2026-12-26)

The branch fixes the C behind several declines (`decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep2.md`). Its new files (NG+, loaders, camera scroll, status, custom screen, AI) are not hooked yet. The hook count stays 141.

| Hook | Wrapper change | Declined of fuzz calls, before → after (RS and BM alike) |
|---|---|---|
| `SpriteObj_SetPaletteBank` (and `...BankMax`) | any `r1`, through `RomSpriteObjSetPaletteBankRaw`; `r0` is the 32-bit OR | 73 of 600 → 0 (`Max`: 0 → 0) |
| `SpriteObj_SetPriority` | any `r0`; `r0`, `r1` and C from the 32-bit shift | 43 → 0 |
| `SpriteObj_SetPaletteBankIdx` | any `r0`; same | 32 of 300 → 0 |
| `WriteBgTileRowWrap` | `count <= 0` writes one entry; `r4 = count - 1` and its flags | 48 of 300 → 21 |
| `WriteBgTileColWrap` | same | 39 of 300 → 17 |
| `SpriteObj_SetFlip` | none: `r0 > 3` still declined | 32 of 300 → 61, only because the fuzz now sends twice as many such values |

- **`SetFlip` is still not exact.** The asm masks the value to `0x30` before it ORs it into `flags16`; the C does not. With the decline removed the fuzz mismatches. Handoff: `decomp/notes/handoff-claude-to-gemini-2026-12-26-cp2merge.md`.
- **Fuzz:** one call in four of the sprite setters is out of range, half of those any 32-bit value.
- `INT32_MIN` as a tile count is declined: `subs` wraps it and the asm keeps looping.

| Check | Result |
|---|---|
| Fuzz, 141 hooks, RS and BM, 300 calls | 0 bad |
| Game corpus, three runs, `--hle check` | 0 bad |
| `--diff --hle all` | converged: RS walk 6..2185, BM battle 6..848, RS forced 6..802 (as before the merge) |
| Mutation, the 7 hooks above | all caught |
| `make modern-check`, `modern-test`, `compare` RS and BM | OK (139 files), all passed, both OK |
| GCC `-Wall -Wextra`, the 12 `ports/common/hle/*.c` | no warnings |
| Smoke `hle`, Python and Rust | PASS in both, identical output: 670,908 calls of 141 functions |

## Merge of N5, N6, N10 and gemini/cprep7-8 (2026-12-26)

- **What:** batches N5 (Custom Screen, 28 hooks, [hle-c3-b2.md](hle-c3-b2.md)), N6 (NPC VM opcodes `0x00..0x20`, 38, [hle-c4-b2b.md](hle-c4-b2b.md)) and N10 (cutscene VM, 22, [hle-c4-b2d.md](hle-c4-b2d.md)), cherry-picked onto `7ae20ea`, then Gemini's cprep7 (`365533f`) and cprep8 (`8a78ca4`) merged. 345 rows.
- **Conflicts:** only the `HLE_AREAS` list, the CMake source list and `docs/README.md`; each kept both sides. A dry run had shown the same.
- **cprep7 and the wrappers:** cprep7 changed one signature (`RomCutsceneAuxFn` now returns `u32`), which no wrapper uses (N10 left the frame stepper unhooked). Its other fixes changed functions in place where the wrappers already decline the inputs the old C got wrong, so the wrappers stay correct but decline more than they need to. The relax batch for N5/N6/N10 drops those declines.
- **Gate:**

| Check | Result |
|---|---|
| Fuzz RS and BM, 300 calls per function; corpus RS walk, BM battle, RS forced | 345 rows each, 0 bad |
| `--diff --hle all` | converged: 6..2185, 6..848, 6..802 (as the reference) |
| GCC `-Wall -Wextra` | clean |
| `modern-check`, `modern-test`, `compare` RS and BM | OK (140 files), all passed, OK, OK |
| Smoke `-k hle`, Python (`MMBN_PY_TOOLS=1`) and Rust | identical: 2,111,925 calls of 345 functions match the asm, the 117 required reached, a broken `GetRNG` caught |
| PET menu check and `--diff`, RS and BM | check 0 bad in both; `--diff` converged: RS 29 frames 6..5064 (was 6..4942), BM 38 frames 6..5852 |

## Merge of N7 and gemini/cprep9-11 (2026-12-26)

- **What:** batch N7 (sprite loaders, camera scroll writers, the DMA and sound queues, 19 hooks, [hle-c2-b8.md](hle-c2-b8.md)), cherry-picked onto `f40010a`, then Gemini's cprep11 (`d79775a`, which brings cprep9 `c8c76ac` and cprep10 `8d40f1a`) merged. 364 rows.
- **Conflicts:** `hle_util.h` (main's `HLE_MAX_EXITS` line next to N7's LZ77 helpers, moved there from `save_lz77.c`), the `HLE_AREAS` list and the CMake source list; each kept both sides. A dry run had shown the same, and GCC was clean on it.
- **Harness change (`d038fa0`):** the sprite cache loaders (`SpriteCache_LoadList`, `LoadEnemyTemp`, `Preload`) get the LZ77 write-log size (0x40000) in check mode, so a real in-game load is checked instead of counted as declined. N7 had shown 0 bad and 0 declined loader calls with that size.
- **cprep9-11:** no existing signature changed. They add the camera sub-VM, `BN4_CHIP_POWER`, the IWRAM trampolines (EWRAM only), the Mettaur move state machine and more Custom Screen, cutscene and NPC C. No wrapper calls those yet: batches N12-N14 and the relax batch do.
- **Gate:**

| Check | Result |
|---|---|
| Fuzz RS and BM, 300 calls per function; corpus RS walk, BM battle, RS forced | 364 rows, 0 bad in all five runs |
| `--diff --hle all` | converged: RS walk 6..2185, **BM battle 6..1727** (was 6..848: `SpriteCache_Preload` moves load timing; N7 saw the same), RS forced 6..802. These are the new reference ranges |
| GCC `-Wall -Wextra` | clean |
| `modern-check`, `modern-test`, `compare` RS and BM | modern-check OK (140 files), modern-test passed, both ROMs OK |
| Smoke `-k hle`, Python (`MMBN_PY_TOOLS=1`) and Rust | identical: PASS, 2,178,530 calls of 364 functions, 127 required, broken `GetRNG` caught |
| PET menu check and `--diff`, RS and BM | check exit 0 in both; `--diff` converged: **RS 34 frames 6..5853** (was 29 frames 6..5064; same cause as the BM battle), BM 36 frames 6..5852. `emu_mgba.c` unchanged, so no Wii U build |

## Merge of N11, N8, N9 and gemini/cprep12-15 (2026-12-27): gate PASS on the rerun, after a wrapper fix; merged

- **What:** batches N11 (actor status and damage, 13 hooks, [hle-c3-b3b.md](hle-c3-b3b.md)), N8 (Soul rules and bonuses, 16, [hle-c3-b4b.md](hle-c3-b4b.md)) and N9 (NPC opcodes and dispatchers, 28, [hle-c4-b2c.md](hle-c4-b2c.md)), cherry-picked onto `e036d70` in that order; then `claude/n13-base` (Gemini's cprep12 `1e04e3b`, merged onto `d038fa0`) and Gemini's cprep15 `9ad6696` (with cprep14, cprep13 and b12). 421 rows.
- **Conflicts:** only the lists both sides add to: the `HLE_AREAS` rows, the CMake source list and the docs index; each kept both sides. No duplicate CMake entries.
- **Gemini's C fixes in this merge** (cprep13, cprep14) change no signature a wrapper uses: the fixed functions keep their names, the 32-bit variants are new `*Ex` functions, and `struct RomBattleHandQueueDmg` gets its ROM layout (N8's wrapper fills it by field name, so it is unaffected). The wrappers still decline the inputs those fixes cover; dropping the declines is a later relax batch.
- **Gate:**

| Check | Result |
|---|---|
| Fuzz RS and BM, 300 calls per function; corpus RS walk, BM battle, RS forced | Corpus: 421 rows each in RS walk, BM battle and RS forced, 0 bad. **First run:** the fuzz output files were empty, the run crashed (see the smoke row). **Rerun after the fix:** fuzz RS and BM 421 rows each, 0 bad. (The first gate summary showed 364 rows because the script counted the previous round's folder; fixed) |
| `--diff --hle all` | Converged, the same ranges as before: RS walk 6..2185, BM battle 6..1727, RS forced 6..802 |
| GCC `-Wall -Wextra` | Clean |
| `modern-check`, `modern-test`, `compare` RS and BM | `modern-check` OK (140 files), `modern-test` ALL PASSED, RS and BM compare OK |
| Smoke `-k hle`, Python (`MMBN_PY_TOOLS=1`) and Rust | **First run FAIL:** `--hle check --hle-fuzz 200` exited with an access violation (`0xC0000005`). `MMBN_HLE_FUZZ_TRACE=1` (new: prints each function's name before its fuzz) put it in `SoulBoostHandWind10`, the 417th of 421: the `hand_boost` wrapper (`soul_rules.c`) left no `0xFFFF` terminator for a full 6-chip hand, and the C walks to the terminator with no slot limit, off the struct into the host stack. **Fix:** the wrapper writes the ROM's sentinel at `+0x0E` for a full hand (Gemini's cprep20 also bounds the C to 6 slots; that comes with round 3). **Rerun PASS**, Python and Rust the same line: 2,233,810 calls of 421 functions match the asm, the 134 required reached, a broken GetRNG caught |
| PET menu check and `--diff`, RS and BM | Check OK in RS and BM; diff converged (RS 6..5853, BM 6..5852) |

## Round 3: RT-1, gemini/cprep16-20, `HLE_MAX_DEFS` 1024 (2026-12-27)

2026-12-27, branch `claude-agent/s2-r3prep` (from `claude/step0` `09aff2c`, so round 2 is in). Not on `main` or `claude/step0`.

- **What:** `claude/rt1` (`c9cd774`, `make` uses `mmbn-split`), then `gemini/cprep18` (`9e0af53`) and `gemini/cprep20` (`0a65a75`, which brings cprep19). All three merged without conflicts.
- **Port changes:** `HLE_MAX_DEFS` 512 → 1024. `hand_boost` (`soul_rules.c`) puts the `0xFFFF` sentinel at `+0x0E` on a full hand, the main session's fix for the round-2 `--hle-fuzz` crash at `SoulBoostHandWind10`. No CMake entry was needed: the PC build links as it is.
- **Checks:**

| Check | Result |
|---|---|
| `make modern-check`, `make modern-test` | OK (140 files), ALL PASSED |
| `make -B compare`, RS and BM | both OK |
| `python ports/pc/build_pc.py` (ARM64) | built |

`--hle check` on the vanilla US ROMs, 421 rows in every run:

| Run | Frames | Rows reached | Calls | ok | bad | declined |
|---|---|---|---|---|---|---|
| RS "souls" save, ACDC Town walk | 3,300 | 67 | 278,465 | 271,617 | 0 | 6,848 |
| BM "souls" save, net walk into a random battle | 5,500 | 138 | 400,507 | 385,347 | 0 | 15,160 |
| RS forced battle | 4,000 | 133 | 286,128 | 275,009 | 0 | 11,119 |
| BM battle again, with `--hle-fuzz 200` | 5,500 | 421 | 1,174,067 | 616,359 | 0 | 557,708 |

Every run exits 0. In the fuzz run every row has at least one checked call (no `ok=0`); about half of all calls are declined, so not checked.

Not run here: the RS fuzz pass, `--diff`, the mutation check, the smoke test, the PET menu runs and the GCC syntax check. They are part of the full gate when this branch is merged.

**Full gate on the merge with round 2 (`d1662da`, 2026-12-27):**

| Check | Result |
|---|---|
| Corpus RS walk, BM battle, RS forced; fuzz RS and BM (300 per function) | 421 rows in each, 0 bad |
| `--diff --hle all` | Converged, the reference ranges: RS walk 6..2185, BM battle 6..1727, RS forced 6..802 |
| GCC `-Wall -Wextra` | Clean |
| `modern-check`, `modern-test`, `compare` RS and BM (now through RT-1's `mmbn-split`) | OK (140 files), ALL PASSED, both ROMs OK |
| Smoke `-k hle`, Rust | PASS |
| Smoke `-k hle`, Python | First run: "timed out after -21262 s", a negative timeout: the machine slept for about six hours during the run, so its deadline passed. Not a test failure. Rerun alone: **PASS**, the same line as Rust: 2,233,810 calls of 421 functions match the asm, the 134 required reached, a broken GetRNG caught |
| PET menu check and `--diff`, RS and BM | Check OK; diff converged (RS 6..5853, BM 6..5852) |
| Wii U | Not needed: `emu_mgba.c` unchanged |

## Merge of N14 and N12 (2026-12-27, one gate, owner's choice)

- **What:** `claude/n14` (`74e3abd`, 30 hooks, [hle-c3-b4c.md](hle-c3-b4c.md)) then `claude/n12` (`c318861`, 21 hooks, [hle-c4-b3a.md](hle-c4-b3a.md)) merged onto round 3 (`f8fe237`). 472 rows.
- **Conflicts:** only lists (the `HLE_AREAS` rows, CMake, the docs index); both sides kept. Two duplicate CMake entries removed (`core_enemy_ai_rom.c`, `core_soul_bonus_rom.c`).
- **Harness change:** `BIOS_SCRATCH_DEAD` 0x80 → 0x100 (`hle_core.c`): under `MettaurIdleDispatch`, the spawn's BIOS `CpuSet` frames reach `sp-0x84`, and check mode flagged those unpredicted dead-stack writes. N12's fuzz shaping for that dispatcher (Mettaur held unable to move) is removed, so the spawn path is now fuzzed through it too.
- **Gate:**

| Check | Result |
|---|---|
| Corpus RS walk, BM battle, RS forced; fuzz RS and BM | 472 rows in each, 0 bad |
| `--diff --hle all` | Converged: RS walk 6..2185, BM battle 6..1727 (12 divergent frames, was 11), RS forced 6..802 |
| GCC `-Wall -Wextra` | Clean |
| `modern-check`, `modern-test`, `compare` RS and BM | OK (141 files), ALL PASSED, both ROMs OK |
| Smoke `-k hle`, Python and Rust | The same PASS line: 2,353,498 calls of 472 functions match the asm, the 147 required reached, a broken GetRNG caught |
| PET menu check and `--diff`, RS and BM | Check OK; diff converged (RS 6..5853, BM 6..5852) |
| Wii U | Not needed: `emu_mgba.c` unchanged |

## Merge of N13 (2026-12-27): gate PASS on the rerun, after raising `HLE_MAX`

`claude/n13` `c12fbee` (status steps and Custom Screen, 49 hooks) merged as `4ffabea`. The conflicts in `docs/README.md` and the CMake source list were resolved keeping both sides; no hook is in two areas.

- **First gate: FAIL.** Every `--hle check` run exited 2 with "hle: checking -1 function(s)". With about 521 rows, entry plus exit hooks passed `HLE_MAX` (1,024) in `emu_mgba.c`, so check mode's install failed. `--hle all` has no exit hooks, so it still ran.
- **Fix `0867a21`:** `HLE_MAX` 4096. The harness limits row below says so.
- **Rerun: PASS** (`gate-r5b`):
  - corpus and fuzz: 521 rows each in all five files, 0 bad;
  - `--diff --hle all` converged on the reference ranges: RS walk 6..2185, BM battle 6..1727, RS forced 6..802;
  - GCC clean;
  - decomp: `modern-check` OK (142 files), `modern-test` ALL PASSED, both ROMs OK;
  - smoke `-k hle`: **2,680,570 calls of 521 functions** match the asm. The Python and Rust lines are the same;
  - PET: check exit 0 on both; diff RS 6..5853, BM 6..5852, as the reference;
  - Wii U: built, because `emu_mgba.c` changed (see the commit after this one).

## Merge of Gemini's cprep21-44 stack (2026-12-27): gate PASS on the rerun, after two wrapper fixes

Merged tips: `gemini/cprep32b`, `cprep38`, `cprep41`, `cprep42`, `cprep44`, `cprep31b` and `cprep33`, which bring in cprep21-31, 31b, 32, 32b, 33, 34-37, 37b, 38 and 39-44. No new hooks: this is Gemini's C that later batches (N15-N32) will hook.

- **Shared files conflicted, as expected** (`modern_api.h`, `names.txt`, `test_modern.c`, `sio-driver.md`); both sides were kept. In `test_modern.c` each conflict shared the closing `}` of a test block, so keeping both dropped one per conflict; the merges copy it back (`0e57314`, then a brace-aware resolver). `sio-driver.md`'s second §6 became §7; `0x08025FD4` keeps one name (`FieldCamSetTargetPos`). Gemini's handoff: `decomp/notes/handoff-claude-to-gemini-2026-12-27-stack-merge.md`.
- **First gate: FAIL** on 4 hooks, all wrapper code that hadn't followed Gemini's cprep23 fixes:
  - `WriteChipKey`, `PaUnlock`, `PaCheck`: N14's wrapper passed `isBlueMoon = (key == 0x64)` to undo the old swapped keys in `RomGbaWriteChipKey`; cprep23 A1 fixed the C, so the key was swapped again (asm `0x15`, C `0x36`: they differ by `0x64 ^ 0x47`);
  - `StatusPanelBitClear`: `RomStatusPanelBitClear` now returns the old word, as the asm does; the wrapper read it as the was-set flag.
- **Fix `668fe5f`:** pass `key == 0x47`; take the flag from `RomStatusPanelBitClearEx`.
- **Rerun: PASS** (`gate-r6b`, 16:39-17:05):
  - corpus and fuzz: 521 rows each, 0 bad;
  - `--diff --hle all` converged on the reference ranges (18, 16, 42 divergent frames);
  - decomp: `modern-check` OK (151 files), `modern-test` ALL PASSED, both ROMs OK;
  - smoke `-k hle`: 2,680,570 calls of 521 functions, Python and Rust the same;
  - PET: both checks exit 0, diffs RS 6..5853, BM 6..5852;
  - Wii U: not needed (`emu_mgba.c` unchanged).
- **For the relax batch:** the custom-screen gate wrappers still decline calls where the C and asm disagree because of the old key swap (`custom_screen.c`, "core_custom_pick_rom.c ... has the two games' chip keys swapped"). With cprep23 those declines can go.

## Open

- **More of C-2.** Still to come: New Game+ backup (`0x08000EC0..0x080016F0`), the object runner (`0x0800314C`) and the sprite loaders (`0x08002A4A`, `0x08002AEC`, `0x08002BA6`). None has ROM-traced C yet (Gemini's handoff `decomp/notes/handoff-claude-to-gemini-2026-12-26-cprep2.md`).
- ~~**LZ77 cycle charge.**~~ Done 2026-12-26 ([hle-c2-lz77.md](hle-c2-lz77.md)).
- **The RS scripted save** of batch 5 diverges in `--diff` because of batch 3's `CopyBytes`, which batch 5 saw with all of the earlier hooks too. Not part of the corpus yet.
- **The physics block in the game.** No corpus run reaches it. A scripted battle with a thrown chip or a bomb would give in-game calls.
- **Cycle charges** for the new hooks are estimates from instruction counts, not `--hle probe` modes (the probe's counts were wrong until the 2026-12-26 clock fix, [hle-c4.md](hle-c4.md); it can now be used to check them). That only moves interrupts, as in C-1.
- **The two in-game `CompactHalfwordArrayFFFF` calls** were not checked in batch 1: they wrote more than check mode's 64-byte log held. They ran as C in `--diff` and the run converged, and the fuzz covers the function with short arrays. With the 1,024-byte log of batch 2 they are checked: the Blue Moon battle's call now runs the check and matches (ok 1, declined 0).

## Harness limits to know (2026-12-26)

| Limit | Where | What happens at it |
|---|---|---|
| 8 return instructions per hooked function (`HLE_MAX_EXITS`; 4 before 2026-12-26) | `HleDef.exits[HLE_MAX_EXITS]` (`ports/common/hle/hle_util.h`) and its loops in `hle_core.c` | A function with more returns can't be hooked. `BN4_DIRECTION` (`0x0800AF90`) has 5, so batch N11 can hook it now. |
| 1,024 written bytes logged per checked call | `CHECK_MAX_WRITES` (`hle_core.c`) | A call that writes more counts as declined, not checked. New Game+ copies reach 4,954 bytes: N1's fuzz keeps them under the limit, and a one-off run at 0x4000 found 0 mismatches ([hle-c2-b7.md](hle-c2-b7.md)). |
| 1,024 table rows (512 before the round 3 prep) | `HLE_MAX_DEFS` (`hle_util.h`); `defs_init` exits(2) above it | 421 rows with rounds 2 and 3 merged; `emu_mgba.c`'s `HLE_MAX` is also 1,024 and counts exit hooks too. |
| 4,096 hooks per core (1,024 until 2026-12-27) | `HLE_MAX` (`emu_mgba.c`), 192 BKPT ids reused by address | Exit hooks count too. At 1,024 the N13 merge (about 521 rows) failed: check mode's install returned -1 and every `--hle check` run exited 2 with no report, while `--hle all` (no exit hooks) still ran. |
| 900 s per `mmbn4.exe` run in the smoke test | `RUN_TIMEOUT` (`patch/test/smoke/smoke.py`), `RUN_TIMEOUT_S` (`mmbn-qa`) | Raised from 300 s on 2026-12-26: the `hle` check with 230 hooks and its fuzz passed 300 s while four agents loaded the machine. |
| `smoke.py` runs the Rust tool when it is built | `MMBN_PY_TOOLS` (`smoke.py`) | For a real Python run, set `MMBN_PY_TOOLS=1`. Without it, a "Python and Rust identical" check compares Rust with Rust. |
