# Plan C-1: ROM-traced C in the live game (2026-12-25)

Plan step C-1 of [`decomp/notes/native-c-and-3ds-port-plan.md`](../../decomp/notes/native-c-and-3ds-port-plan.md): hook ROM-traced C into the running game and prove it against the assembly. Design background: [`plan/decomp/03-functional-c.md`](../../plan/decomp/03-functional-c.md) (C1, C4).

**Result:** the hook harness, the per-call proof, the two-core per-frame diff and the mutation check all work. All six functions in the plan's first set match the asm call for call, in Red Sun and Blue Moon: **62,543 calls in the smoke corpus, 0 mismatches**. A deliberately broken hook is caught on its first call. The per-frame diff is identical outside the stacks, except for 1-4 frames of a boot loop, and converges.

## What was built

| Piece | Where | What it does |
|---|---|---|
| Hook API | `ports/common/emu_backend.h`, `emu_mgba.c` | `emu_hle_add(emu, addr, fn, user)` patches a Thumb `BKPT #0x40+id` over the function's first instruction in mGBA's ROM copy (`rawWrite16`, copy-on-write). It also takes over `cpu->irqh.bkpt16`; immediates below 0x40 still go to mGBA. On a hit, `fn` gets r0-r15 and CPSR. If it returns cycles, r0-r14 and NZCV are written back, PC is set to the return address, the pipeline is refilled (`ThumbWritePC`) and the cycles are charged. If it returns -1, the replaced instruction runs (`ARMRunFake`), so the asm continues as if unhooked. Also `emu_hle_enable`, `emu_hle_hits`, `emu_cycles`, and PRAM/VRAM/OAM in `emu_mem_ptr` |
| Hooks | `ports/common/hle_hooks.c` | Six wrappers. Each takes its result from the `decomp/src/modern/` function (`SeedRNG`, `StepRNG`, `EventFlagTest`, `EventFlagSet`, `RomWorldToScreenOrtho`, `RomCylinderColTestOverlap`) and rebuilds what the asm leaves for the caller: scratch registers, NZCV, the words a `push` writes below sp |
| Modes | `ports/pc/src/main.c` | `--hle all\|NAMES` (run the C), `--hle check` (per-call proof), `--hle probe` (measure the asm's cycles), `--hle-mutate NAME`, `--diff FRAMES` (two cores), `--diff-strict`, `--diff-out PREFIX` (MBD1 for `mmbn-diff stream`) |
| Smoke check | `patch/test/smoke/smoke.py` and `decomp/tools/rust/mmbn-qa` | `hle`: the check below, in Python and Rust |

The six functions (Red Sun addresses):

| Function | Address | Blue Moon | Contract the wrapper keeps |
|---|---|---|---|
| `SeedRNG` | `0x08001AF8` | same | r0 = seed, r1 = `0x02001790` |
| `GetRNG` | `0x08001B00` | same | push {r7, lr} below sp; r0 = new value, r1 = mask, r2 = old << 1, r3 = old >> 31; C and V from `adds r0, #1`, N and Z from `eors` |
| `TestEventFlag` | `0x080250A0` | `0x080250A4` | **result in Z**; r0 = flag byte, r1 = mask, r3 = byte address; C = 0, V from the address add |
| `SetEventFlag` | `0x0802504C` | `0x08025050` | as above, r0 = the new byte; Z = 0 |
| `WorldToScreen_Ortho` | `0x08003578` | same | push {r4-r7, lr}; r0/r1 = screen x/y or 0xA0/0x50, r2 = 1/0, r3 = camera; C and V from the compare that failed |
| `CylinderCol_TestOverlap` | `0x08003728` | same | push {lr}; **clobbers r2-r6** (r6 = 2 or 4 by path); C and V from the last compare |

Blue Moon's `code_02` is 4 bytes later (`decomp/symbols/map_rs_bm.txt`). The first version hooked Red Sun's addresses in both games. In Blue Moon that patched the middle of the neighbouring flag routine. The check found it (22,721 entries, no return ever reached). Every hook now checks the function's first word and that each listed return is a `pop {.., pc}` or `mov pc, lr` before it patches anything.

## The per-call proof (`--hle check`)

At each call, a single core does five steps:

1. Snapshot the registers and all of EWRAM and IWRAM.
2. Run the wrapper and record its registers, NZCV and every byte it wrote.
3. Undo those writes.
4. Let the original asm run.
5. At the asm's return instruction, compare r0-r14, the return pc, NZCV and all of EWRAM and IWRAM with the prediction.

Registers a `pop` will restore are read from the stack. Probes in the asm run the original code, so the game runs exactly as unhooked: a `--diff --diff-strict` with probes on core B is identical every frame.

If an interrupt runs between the entry and the return, its frame appears on the IRQ stack (below `0x03007BA0`). Such calls are marked "irq-split". Their registers and NZCV are still compared, and every byte the C wrote must be present, but RAM the handler wrote is not counted against the C. That happened once or twice per run.

Corpus (vanilla US ROMs; the inputs are those of the `wildcard-pa` smoke check, plus 41 A presses in battle):

| Run | SeedRNG | GetRNG | TestEventFlag | SetEventFlag | Ortho | Overlap | Mismatches |
|---|---|---|---|---|---|---|---|
| Red Sun, boot only (1,800 frames, no save) | 2 | 5,176 | 16,312 | 72 | 0 | 1,235 | 0 |
| Red Sun "souls" save, ACDC Town walk (3,300) | 1 | 4,882 | 89,353 | 43 | 0 | 3,637 | 0 |
| Blue Moon "souls" net save, walk into a random battle (5,500) | 1 | 3,215 | 32,618 | 44 | 7,376 | 2,247 | 0 |
| Red Sun forced battle, Billy ×2 and a Mettaur (4,000) | 1 | 2,390 | 5,503 | 61 | 8,907 | 180 | 0 |

## The per-frame diff (`--diff`)

Two cores run side by side on the same input: A with no hooks, B with all six. Each gets its own copy of the save. After each frame, EWRAM, IWRAM, PRAM, VRAM and OAM are compared.

| Run | Result |
|---|---|
| Red Sun walk, 3,300 frames | converged: 1 divergent frame (10), identical from 11 on |
| Blue Moon battle, 5,500 frames | converged: 4 divergent frames (10..193), identical from 194 on |
| Red Sun forced battle, 4,000 frames | converged: 1 divergent frame (10), identical from 11 on |

Why not 0 every frame:

- **A hook never costs exactly the asm's cycles.** The charges are the measured modes (`--hle probe`: `GetRNG` 38 cycles, `TestEventFlag` 21, `SetEventFlag` 23, `CylinderCol_TestOverlap` 74), but mGBA times multiplies by operand size, so the real cost varies per call.
- **The stacks.** With timing off by a few cycles, interrupts land on other instructions, so the IRQ frames and the dead stack words differ every frame. The diff leaves `0x03007000..0x03007BA0` out, which `crt0` sets up as the main stack below `0x03007700` and the IRQ stack below `0x03007BA0`. `--diff-strict` includes them again.
- **Boot loops.** A boot loop that is still running when a frame ends gets further on the faster core. With the first guesses at cycle charges this cost up to 166 B at frame 10; with the measured ones, 2-15 B. It is gone a frame later, so game state is not affected.

So the per-frame diff is a system check ("nothing drifts"), and `--hle check` is the proof.

## Mutation check

`--hle-mutate NAME` flips one bit of the C result (or sets flag id+1). Blue Moon battle run, 5,500 frames, each hook in turn:

| Mutated | `--hle check` | `--diff` |
|---|---|---|
| SeedRNG | caught on call 1 (r0) | converged (exit 3): frames 11..193 differ, then the save load overwrites the seed (corrected in [hle-c2.md](hle-c2.md)) |
| GetRNG | caught on call 1 (r0) | diverged at frame 6 |
| TestEventFlag | caught on call 1 (Z flag) | diverged at frame 10 |
| SetEventFlag | caught on call 1 (r0; 2 of 44 calls hit a flag that was already set) | diverged at frame 10 |
| WorldToScreen_Ortho | caught on call 1 (r0) | diverged at frame 1,812 (first battle frame) |
| CylinderCol_TestOverlap | caught on call 1 (r0) | diverged at frame 851 |

## Smoke check and A/B

A tenth smoke check, `hle`, runs the Blue Moon battle and the Red Sun forced battle with `--hle check`, then the Blue Moon run with `GetRNG` mutated. It requires that every function is reached, that every call matches, and that the mutation is caught. It is written in both `smoke.py` and `mmbn-qa`.

- **Identity:** `smoke --list` and `-k hle` print the same text in both.
- **Timing:** 3 alternating pairs, wall time, Windows 11 ARM64:
  - Python: 63.78, 72.06, 70.29 s (median 70.29 s)
  - Rust: 72.18, 63.55, 68.55 s (median 68.55 s)

  The ranges overlap, so this is within noise. Rust stays the default and Python the reference. The time is the three `mmbn4.exe` runs.

## Builds

| Target | Result |
|---|---|
| PC (ARM64, MSVC) | Built, no warnings |
| Wii U (devkitPPC in WSL) | `build/wiiu/mmbn4.wuhb` built with the new `emu_mgba.c` |
| `emu_mgba.c`, `hle_hooks.c` with host GCC (`-Wall -Wextra`, the Wii U and 3DS mGBA flags) | No warnings |
| 3DS | **Not built:** devkitARM is not installed in WSL and the Docker daemon was not running |

The hooks are only installed on the PC port's command line. The Wii U and 3DS ports compile the new code but never call it.

## Open

- **The plan's exit gate.** It says "0-byte RAM diff across boot, overworld walk, and battle". Per call, that is met. Per frame it is met outside the stacks once the boot loop has settled (the first 1-4 divergent frames). A strict per-frame 0 would need cycle-exact hooks. Recorded here, not changed in the plan (Gemini's file).
- **The next functions.** Any function added to `DEFS` in `hle_hooks.c` gets the check, the probe and the mutation for free. It needs its first word, its return instructions and its contract.
- `WorldToScreen_Ortho` runs only in battle. The boot run doesn't reach it, but both battle runs do.
