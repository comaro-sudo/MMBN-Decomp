# Plan C-4, batch 2b: NPC script VM helpers and opcodes 0x00..0x20 (2026-12-26)

Batch N6 of the [hook batch survey](../../plan/decomp/07-batch-survey.md). The harness, the per-call proof, the fuzz and the diff are those of [hle-c4.md](hle-c4.md) and [hle-c3.md](hle-c3.md).

**Result:** 38 more functions, 236 hooks in all. All 38 match the asm on random inputs, and the 12 that the corpus reaches match in the game. No change to the decomp C; the places where the C and the asm differ are declined (below).

The area file is `ports/common/hle/npc_vm.c`. The C is `decomp/src/modern/core_npc_vm_rom.c` (added to `ports/pc/CMakeLists.txt`). Blue Moon is 0x0C bytes later for all 38.

## Functions

| Hook | Address | Contract the wrapper keeps |
|---|---|---|
| `NpcWaitTimerStep` | `0x080A85BC` | push {lr}; `u16[r5+0x22]` minus 1; at 0, `[r5+0x1F] = 0`; r0 = old value - 1; flags of `subs` |
| `NpcOp00_End` | `0x080A8700` | calls the yield routine: `[r5+0x19] = 1`, r0 = 1 |
| `NpcOp02_Jump` | `0x080A8708` | r6 = the u32 at r6+1; r0-r3 as `NpcReadU32` leaves them |
| `NpcOp04_IfFlagSet`, `05_IfFlagClear` | `0x080A8732`, `8750` | flag id at +1, target at +3, else r6+7; calls `TestEventFlag` |
| `NpcOp06_SetFlag`, `07_ClearFlag` | `0x080A876E`, `8780` | calls `SetEventFlag` / `ClearEventFlag`; r6+3 |
| `NpcOp08`..`0F` | `0x080A8792`..`87E2` | show, hide, collision radius, height and offset, `+0x60` bit 0, palette |
| `NpcOp10_Wait`, `11_MoveState8`, `15_WalkState4` | `0x080A87EC`, `8802`, `885A` | set the state bytes, call the yield routine |
| `NpcOp12`, `13`, `1F`, `20` | `0x080A881C`, `882A`, `891A`, `8926` | `+0x60` bits 1 and 2 |
| `NpcOp14_SetPos` | `0x080A8836` | three u16 to `+0x24/28/2C` as Q16.16 |
| `NpcOp16`, `18`, `19`..`1B` | `0x080A8878`, `88C0`, `88C8`..`88D8` | facing, talk index, interact mode 0 / 2 / 3 |
| `NpcOp1C`, `1D`, `1E` | `0x080A88E0`, `88EE`, `8902` | `+0x68` word, set bit, clear bit |
| `NpcInitScript`, `ResumeScript`, `YieldScript` | `0x080A8D5C`, `8D6C`, `8D74` | script pointer and the yield byte `+0x19` |
| `NpcSaveActionForTalk` | `0x080A8E08` | saves `+9`, `+0xA`; enters state 8 |
| `NpcCheckInteractHit` | `0x080A8E44` | r0 = 0 or 1; r1, r2 = the two operands of the `tst` |
| `NpcReadU16`, `ReadU32` | `0x080A8E64`, `8E6E` | unaligned readers of r0, leaves |

The opcodes take r5 = NPC object and r6 = script pc. All their callees are in this batch or were hooked before, so each is checked as one call with its callees nested. The wrappers rebuild the pushed words and `lr`.

## Where the C and the asm differ (declined, for Gemini)

| C | asm | The wrapper declines |
|---|---|---|
| `RomEventFlagTest`, `Set`, `Clear` ignore ids from 0x1F00 up (ops `04`..`07`) | read or write past the 0x3E0 flag bytes | ids from 0x1F00 |
| The C reads and writes the object by bytes | `ldr` rotates and `str`/`strh` align at an unaligned r5 | r5 not word aligned |

Also declined, as inputs no script has: an object or operands on the dead stack below sp, operands inside the object the opcode writes, an object outside EWRAM/IWRAM, and a jump of op `04`/`05` whose target is 7 (the C runs with pc = 0 to tell taken from not taken).

## Results

| Check | Result |
|---|---|
| Fuzz of all 236 hooks, 300 calls each, RS and BM | **0 mismatches**, every new function called (0 to 38 declined per function: the inputs above, which the fuzz aims at) |
| Mutation, each of the 38 (`--hle-mutate`, `--hle check:GetRNG,NAME`, 20 fuzz calls) | all 38 caught |
| Game corpus, `--hle check` | 0 mismatches in all three runs (table below) |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| Smoke `-k hle` | Rust runner (`mmbn-qa`): ok, 798,838 calls of 236 functions, 89 required reached (796 s). Python runner (`MMBN_PY_TOOLS=1`): **not done**, its RS forced-battle run hit the 300 s per-run limit (538 s in all, with other batches running), so the two lines are not compared yet |
| GCC `-Wall -Wextra` | clean |

| Function (`--hle check` calls) | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `NpcOp02_Jump` | 569 | 747 | 0 |
| `NpcOp10_Wait` | 570 | 747 | 0 |
| `NpcResumeScript` | 570 | 747 | 0 |
| `NpcYieldScript` | 575 | 747 | 0 |
| `NpcReadU32` | 573 | 747 | 0 |
| `NpcInitScript` | 6 | 0 | 0 |
| `NpcReadU16` | 5 | 0 | 0 |
| `NpcOp08_Show` | 4 | 0 | 0 |
| `NpcOp04_IfFlagSet` | 2 | 0 | 0 |
| `NpcOp14_SetPos`, `16_SetFacing`, `18_SetTalkIdx` | 1 each | 0 | 0 |

The other 26 are proven by the fuzz only. `required` is set on `NpcOp02_Jump`, `NpcOp10_Wait`, `NpcResumeScript`, `NpcYieldScript` and `NpcReadU32`, which the smoke test's BM run reaches.

Cycle charges are `--hle probe` medians where a run reaches the function (op `02` 72, `04` 157 when taken, `08` 6, `10` 47, `14` 142, `16` and `18` 13, InitScript 14, Resume and Yield 6, ReadU16 22, ReadU32 48), and estimates from those elsewhere.

## Not hooked

The dispatchers `0x080A857C` and `8598`, and opcodes `0x03`, `0x17` and `0x21`..`0x23`, which call sprite or object code with no hook, are outside this batch. Opcodes `0x24`..`0x4B` are batch N9.

## Fuzz scratch

`0x02023400..0x020237FF`: the NPC object and the script. The flag opcodes use the real toolkit, so they write the game's event flag bytes, as the earlier flag fuzz does.

## Later: relax batch (2026-12-28)

Some of the declines listed here were dropped once the C took any input; see [hle-relax.md](hle-relax.md).
