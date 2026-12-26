# Plan C-2, batch 1: 17 more hooked functions and synthetic calls (2026-12-25)

Plan step C-2 of [`decomp/notes/native-c-and-3ds-port-plan.md`](../../decomp/notes/native-c-and-3ds-port-plan.md) ("Core Engine & Object Runtime, `code_00`-`code_02`"), first batch. The harness, the per-call proof and the diff are those of C-1: [hle-c1.md](hle-c1.md).

**Result:** the hook table grows from 6 to 23 functions.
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

## Open

- **More of C-2.** Still to come: `memcpy`/fill, LZ77, trig/parabola (`0x08001760..0x08001956`), save checksum and New Game+ backup (`0x08000EC0..0x080016F0`), the object runner (`0x0800312C..0x08003516`) and the sprite cache / `SpriteObj_*` setters (`0x080028C4..0x0800309C`). The bigger ones write more than the 64 bytes check mode records per call. The limit has to grow, or the check has to compare whole regions.
- **Cycle charges** for the new hooks are estimates from instruction counts, not `--hle probe` modes. That only moves interrupts, as in C-1.
- **The two in-game `CompactHalfwordArrayFFFF` calls** were not checked: they wrote more than check mode's 64-byte log holds. They ran as C in `--diff` and the run converged, and the fuzz covers the function with short arrays. Raising the limit (next item) checks them too.
