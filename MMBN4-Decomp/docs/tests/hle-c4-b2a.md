# Plan C-4, batch 2a: map script VM operands and opcodes, flag ranges (2026-12-26)

Batch N4 of the [hook batch survey](../../plan/decomp/07-batch-survey.md). The harness, the per-call proof, the fuzz and the diff are those of [hle-c4.md](hle-c4.md) and [hle-c3.md](hle-c3.md).

**Result:** 36 more functions, 177 hooks in all. All 36 match the asm on random inputs, and the 9 that the three corpus runs reach match in the game. No change to the decomp C; the places where the C and the asm differ are declined (below).

The area file is `ports/common/hle/map_script.c`. The C is `decomp/src/modern/core_map_script_vm_rom.c` (added to `ports/pc/CMakeLists.txt`) and `core_number_trader_rom.c`. Blue Moon is 4 bytes later for all 36.

## Functions

| Hook | Address | Contract the wrapper keeps |
|---|---|---|
| `MsReadU8`, `S8`, `U16`, `S16`, `U32` | `0x0802AF80`, `AF88`, `AF94`, `AFA2`, `AFB4` | push {r7, lr}; r4 = the operand at r7 + r6; the wide ones leave r6 = the low byte; flags of `adds`, then of the shifts and `orrs` |
| `SetEventFlagRange`, `ClearEventFlagRange` | `0x080250BA`, `50E4` | push {r4, r5, lr}; r0 = last byte, r1 = last mask, r2 = 0, r3 = last address; Z = C = 1 |
| `TestEventFlagRangeAll` | `0x08025138` | push {r4-r7, lr}; r0 = 1 if all set; Z = not all set, C = all set |
| `MsOp00_End` | `0x0802A8D0` | r0 = 0, Z |
| `MsOp01_Jump` | `0x0802A8D4` | r7 = the target |
| `MsOp02_IfProgressInRange`, `MsOp16_IfPlaythroughInRange` | `A8E2`, `ABEA` | game state +6 / progress +0x0D against two bytes |
| `MsOp03_IfFlagSet`, `MsOp05_IfFlagClear` | `A912`, `A96E` | flag id immediate or from the VM; calls `TestEventFlag` |
| `MsOp04_IfFlagRangeSet`, `MsOp06_IfFlagRangeNotSet` | `A942`, `A99E` | calls `TestEventFlagRangeAll` |
| `MsOp07_IfMemEq` | `A9CA` | u8, u16 or u32 at an address; r4 = the value or the instruction length |
| `MsOp0E`, `0F_IfBattleResult*` | `AB0A`, `AB2E` | game state +0x0E |
| `MsOp12`, `13_IfPlayerZ*` | `AB52`, `AB7A` | `[[gs+0x28]+0x2C] >> 16` |
| `MsOp14`, `15_IfGs58*` | `ABA2`, `ABC6` | game state +0x58 |
| `MsOp1B_SetGs12_13` | `AC98` | two bytes to game state +0x12, +0x13; r1 = game state |
| `MsOp1C_SetFlag`, `1D_ClearFlag` | `ACB4`, `ACD6` | calls `SetEventFlag` / `ClearEventFlag` |
| `MsOp1E_SetFlagRange`, `1F_ClearFlagRange` | `ACF8`, `AD16` | calls the range helpers |
| `MsOp20_SetFlagList`, `21_ClearFlagList` | `AD34`, `AD54` | s16 list up to the first negative; r1 = 0, r4 = the terminator |
| `MsOp24`, `25`, `26_WriteMem*` | `ADAA`, `ADC2`, `ADDA` | u8/u16/u32 store |
| `MsOp27_WriteGsU8`, `28_WriteProgressU8` | `ADF2`, `AE0E` | byte into game state / progress |
| `MsOp36_SetSecondaryScript` | `AEA2` | VM +0x10 = 0 or the operand |

The opcodes push {lr} and each operand reader pushes {r7, lr} below it; the wrappers rebuild those words and `lr`. Every opcode but End returns r0 = 1 with N = Z = C = V = 0. All callees are in this batch or were hooked before, so each opcode is checked as one call with its callees nested.

## Where the C and the asm differ (declined, for Gemini)

| C | asm | The wrapper declines |
|---|---|---|
| `RomEventFlagSetRange`, `ClearRange` do nothing for count 0 | `subs r2, #1; bgt` is a do-while: one flag is written for a count of 0 or less (signed) | count <= 0 (ops `1E`, `1F` too) |
| `RomEventFlagTestRangeAll` returns 1 for count 0 | tests one flag, then compares the number set (0 or 1) with 0 | count 0 (ops `04`, `06` too) |
| `RomEventFlag*` ignore ids from 0x1F00 up | write or read past the 0x3E0 flag bytes | ids and ranges past 0x1F00 |
| `MsVmReadRegU16` returns 0 past the 0x34-byte VM and reads the two bytes at an odd offset | `ldrh r4, [r5, r4]` reads past the VM, and rotates at an odd address | those offsets |
| Op `07` reads bytes at an unaligned address; 0 outside ROM/RAM | `ldrh`/`ldr` rotate | unaligned, or not ROM/RAM |
| Ops `25`, `26` write bytes at an unaligned address; ops `24`-`26` drop a target outside RAM | `strh`/`str` align; the store happens anywhere | unaligned, or not RAM |

Also declined, as inputs no script has: operands or targets on the dead stack below sp, an opcode that would overwrite its own operands, a jump target equal to the instruction length (the C runs with pc = 0 to tell taken from not taken), and flag lists at an odd address, longer than 64 or inside the flag bytes.

## Results

| Check | Result |
|---|---|
| Fuzz of all 177 hooks, 300 calls each, RS and BM | **0 mismatches**, every new function called. 234 of the new functions' calls declined (the inputs above, which the fuzz aims at) |
| Mutation, each of the 36 (`--hle-mutate`, 20 fuzz calls) | all 36 caught |
| Game corpus, `--hle check` | 0 mismatches in all three runs (table below) |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| Smoke `-k hle` | ok, 713,252 calls of 177 functions, 71 required reached; Python and Rust output identical |
| GCC `-Wall` | clean |

| Function (`--hle check` calls) | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `MsReadU8` | 14,970 | 4 | 90 |
| `MsReadU16` | 0 | 4 | 18 |
| `MsReadU32` | 3,067 | 0 | 92 |
| `SetEventFlagRange` | 8 | 8 | 8 |
| `MsOp00_End` | 2,494 | 748 | 19 |
| `MsOp01_Jump` | 2,494 | 0 | 0 |
| `MsOp02_IfProgressInRange` | 7,485 | 0 | 36 |
| `MsOp03_IfFlagSet` | 0 | 0 | 18 |
| `MsOp1C_SetFlag` | 0 | 4 | 0 |

The other 27 are proven by the fuzz only. `required` is set on `MsReadU8`, `U16`, `U32`, `SetEventFlagRange`, `MsOp00_End`, `MsOp02` and `MsOp03`, which the smoke test's two runs (BM battle, RS forced) reach.

Cycle charges are `--hle probe` medians where a run reaches the function (End 2, U8 13, U16 26, U32 52, Jump 78, op `02` 94 not taken and 160 taken, op `1C` 138, op `03` 210), and estimates from those elsewhere.

## Not hooked

The dispatchers `0x0802AEF6`, `AF2A`, `AF4E` and the opcodes that call game code with no hook (`08`-`0D`, `10`, `11`, `17`-`1A`, `22`, `23`, `29`-`35`, `37`-`3F`) are outside this batch.

## Fuzz scratch

`0x02022C00..0x02022FFF`: script, VM, memory targets, flag list, and a stand-in toolkit (`sl`) with its own game state and progress structs, so the fuzz changes no real pointer. It writes the game's event flag bytes, as the earlier flag fuzz does.

## Later: relax batch (2026-12-28)

Some of the declines listed here were dropped once the C took any input; see [hle-relax.md](hle-relax.md).
