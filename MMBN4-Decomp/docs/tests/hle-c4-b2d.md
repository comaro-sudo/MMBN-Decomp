# Plan C-4, batch 2d: cutscene VM lifecycle, wait bits and opcodes 0x00..0x1B (2026-12-26)

Batch N10 of the [hook batch survey](../../plan/decomp/07-batch-survey.md). The harness, the per-call proof, the fuzz and the diff are those of [hle-c4.md](hle-c4.md) and [hle-c3.md](hle-c3.md).

**Result:** 22 more functions, 220 hooks in all. All 22 match the asm on random inputs in both versions, and the 4 lifecycle functions that the three corpus runs reach match in the game. No change to the decomp C; the places where the C and the asm differ are declined or left out (below).

The area file is `ports/common/hle/cutscene.c`. The C is `decomp/src/modern/core_cutscene_vm_rom.c` (added to `ports/pc/CMakeLists.txt`). Blue Moon is 4 bytes later for all 22; the idle script (`0x0802C2DC` / `E0`) and the init block (`0x0802BD44` / `48`) stored by Start, End and op `12` follow the running ROM.

## Functions

| Hook | Address | Contract the wrapper keeps |
|---|---|---|
| `CsStart` | `0x0802BD10` | push {r5, lr}, push {r0, r1} and the zero fill's frame; VM zeroed and set; r0 = the init block; lr = `0x0800094F`; Z |
| `CsEndAndClearProgress`, `CsEnd` | `BD54`, `BD74` | r0 = 0, r1 = progress or VM |
| `CsFinishIfEnded`, `CsIsActive` | `BD90`, `BDA2` | flags of `cmp` / `tst` |
| `CsOp00_End`, `CsOp01_EndClearProgress` | `C3C8`, `C3D2` | push {lr}; r0 = 0 |
| `CsOp02_WaitFramesU8`, `CsOp03_WaitFramesU16` | `C3DC`, `C428` | countdown in the VM, per-thread wait bit; reader and wait-bit stack words |
| `CsOp08_WaitCamBusy` | `C4DE` | waits while VM +0x13 |
| `CsOp09_WaitRegEq`, `CsOp1B_JumpIfRegEq` | `C4F0`, `C5EC` | VM byte against an operand |
| `CsOp0A_WaitThreadIdle` | `C50E` | the thread's pc points at a yield |
| `CsOp0D_WaitFlagSet`, `CsOp0E_WaitFlagClear` | `C54E`, `C568` | calls `TestEventFlag`; C = V = 0 |
| `CsOp10_Yield` | `C594` | r0 = 0 |
| `CsOp11_SpawnThread`, `CsOp12_KillThread` | `C598`, `C5C4` | writes a thread slot |
| `CsOp13_SetSkipTarget` | `C5DC` | VM +0x38 |
| `CsSetWaitBit`, `CsClearWaitBit`, `CsTestWaitBit` | `D064`, `D074`, `D084` | r5 = VM, r0 = bit (low byte, as the register shift); push {r1} |

## Where the C and the asm differ (declined or not hooked, for Gemini)

| C | asm | Here |
|---|---|---|
| `RomCutsceneStepFrame` drops the sub-VM's result (`RomCutsceneAuxFn` returns void) | `bl sub_0802BE0C; strb r0, [r5, #0x13]` | the stepper `0x0802CFF2` is not hooked |
| `RomCsOp02`, `03` read the counter from the VM before setting the wait bit | read after `SetWaitBit` | a counter at VM +0x2C..+0x2F is declined |
| `RomCsOp02`, `03`, `09`, `1B` index `vm->raw[0x84]` with a u8 offset up to 0xFF | read past the VM | offsets past 0x84 declined |
| `RomCsOp03` reads two bytes at an odd offset | `ldrh` rotates | declined |
| `RomCsOp0A` reads only ROM and the idle script | reads any address (a RAM pc, or 1 for an ended thread 0) | a thread pc outside ROM is declined |
| `RomCsOp11`: a thread slot below 0x1C gives a huge bit number, which `bit < 32` ignores | the shift takes its low byte (slot 0x0C clears bit 0) | declined |
| `RomCsOp11`, `12` write at an unaligned slot | `str` aligns | declined |
| `RomCsOp0D`, `0E` ignore flag ids from 0x1F00 up | read past the flag bytes | declined |

Also declined, as inputs no script has: a thread number above 3 in ops `02`/`03`, a VM or script on the dead stack below sp, a script inside the VM, and a jump target of 7 in op `1B` (the C runs with pc = 0 to tell taken from not taken).

## Results

| Check | Result |
|---|---|
| Fuzz of all 220 hooks, 300 calls each, RS and BM | **0 mismatches**, every new function called. 364 of the new functions' calls declined in each version (the inputs above, which the fuzz aims at) |
| Mutation, each of the 22 (`--hle-mutate`, 20 fuzz calls) | all 22 caught |
| Game corpus, `--hle check` | 0 mismatches in all three runs (table below) |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| Smoke `-k hle` | ok: 804,880 calls of 220 functions, 88 required reached; the Python and Rust `hle` lines are identical (817 s and 626 s, with other agents running) |
| GCC `-Wall -Wextra` | clean |

| Function (`--hle check` calls) | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `CsEndAndClearProgress` | 1 | 1 | 1 |
| `CsEnd` | 3 | 1 | 1 |
| `CsFinishIfEnded` | 2,495 | 749 | 20 |
| `CsIsActive` | 39,886 | 12,754 | 67 |

The other 18 are proven by the fuzz only. `required` is set on these four.

Cycle charges are `--hle probe` medians for the four (52, 39, 18, 10), and estimates from the instruction counts elsewhere.

## Not hooked

The frame stepper `0x0802CFF2` (32 of 103 opcodes in C, and the difference above), the sub-VM `0x0802BE0C`, and the other opcodes.

## Fuzz scratch

`0x02023C00..0x02023FFF`: script, VM, progress struct and a stand-in toolkit (`sl`), so the fuzz changes no real pointer. It writes the game's event flag bytes (read by ops `0D`/`0E`), as the earlier flag fuzz does.

## Later: relax batch (2026-12-28)

Some of the declines listed here were dropped once the C took any input; see [hle-relax.md](hle-relax.md).
