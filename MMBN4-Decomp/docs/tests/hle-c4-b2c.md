# Plan C-4, batch 2c: NPC script VM dispatchers and opcodes 0x17, 0x22..0x4B (2026-12-26)

Batch N9 of the [hook batch survey](../../plan/decomp/07-batch-survey.md), plus part of what cprep7 added. The harness, the per-call proof, the fuzz and the diff are those of [hle-c4.md](hle-c4.md); the first half of the NPC VM is [hle-c4-b2b.md](hle-c4-b2b.md).

**Result:** 28 more functions, 373 hooks in all. All 28 match the asm on random inputs in both versions, and the 6 that the corpus reaches match in the game. No change to the decomp C.

The rows are in `ports/common/hle/npc_vm.c` (the N6 area). The C is `decomp/src/modern/core_npc_vm_rom.c`: the `RomGbaNpc*` functions. Blue Moon is 0x0C bytes later for all 28.

## Functions

| Hook | Address | Contract the wrapper keeps |
|---|---|---|
| `NpcRunPrimary`, `NpcRunSecondary` | `0x080A857C`, `8598` | the whole run of opcodes as one call: the handlers' registers and pushed words, the wait timer (`NpcWaitTimerStep`) |
| `NpcOp17_SetCharSprite` | `0x080A8880` | scans the character table; r2, r3 = last byte read and its offset |
| `NpcOp22_SpritePause`, `23_SpriteResume` | `0x080A8946`, `8958` | `+0x60` bits 7 and 8, then the hooked sprite C (`PauseAnim`, `ResumeAnim`) |
| `NpcOp24_Nop` | `0x080A897C` | does not advance the pc |
| `NpcOp25`..`27` | `0x080A8980`, `8994`, `89A0` | prop sprite, `+0x60` bit 3 toggle, bit 4 set |
| `NpcOp32`..`34` | `0x080A8AD8`..`8AF8` | second script: set, wait, stop |
| `NpcOp35`..`3A` | `0x080A8B02`..`8BD4` | call, call with walk or arguments, relative walk, return |
| `NpcOp3B`..`3D` | `0x080A8BDA`..`8C0C` | story phase range; cutscene byte write and compare |
| `NpcOp3E`, `45` | `0x080A8C2A`, `8CD4` | states 0x14 and 0x18, then yield |
| `NpcOp3F_Switch` | `0x080A8C48` | jump table indexed by `[[sl+0x44]+0xC]` |
| `NpcOp40`, `41` | `0x080A8C60`, `8C70` | `+0x60` bit 9 |
| `NpcOp4B_IfFacingNe` | `0x080A8D42` | jump if the facing differs |
| `NpcPushCollision` | `0x080A8D7C` | `[+0]` bit 0: calls `CylinderCol_Push`; then `+0x54` = 0; r6, r7, r8 are not saved |

The single opcodes use `RomGbaNpcStepOpcode`, so an unaligned r5 is checked too, not declined.

The dispatchers run their opcodes through the N6 and N9 wrappers to rebuild the registers. When every script is in ROM, the RAM result is then taken from the C's own loop (`RomGbaNpcRunPrimary` / `Secondary`), so the check compares that C with the asm. No corpus run has a second script (every `NpcRunSecondary` call exits at once), so its opcode loop is proven by the fuzz only.

## Declined

| Input | Why |
|---|---|
| Op `23` at an unaligned r5 | **C differs from asm:** the asm loads `+0x60` twice, so it rotates the word twice; `RomGbaNpcStepOpcode` rotates it once |
| Dispatchers: an opcode with no C or hook (`01`, `03`, `21`, `28`..`31`, `42`..`44`, `46`..`4A`, `4C` up) | the RAM is put back and the asm runs the whole call |
| Dispatchers: an unaligned r5, more than 64 opcodes, event flags outside EWRAM, any step an opcode wrapper declines | not something a script does |
| An object not wholly in EWRAM; operands on the dead stack or inside the object; a toolkit pointer that is not RAM | inputs no script has |
| `NpcPushCollision` with a "negative" collision queue count | `CylinderCol_Push` declines it |

## Not hooked

Opcodes `0x03` and `0x21` have C (cprep7), but it needs callbacks into code with no hook (`0x0800287C`, `283C`, `427A`; `SetFlag3Bit2` `0x08002FE2`). A hook on them would decline every call.

## Results

| Check | Result |
|---|---|
| Fuzz of all 373 hooks, 300 calls each, RS and BM | **0 mismatches**, every new function called, every call returned |
| Mutation, each of the 28 (`--hle-mutate`, 20 fuzz calls) | all 28 caught |
| Game corpus, `--hle check` | 0 mismatches in all three runs (table below) |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| Smoke `-k hle` | ok: 2,135,070 calls of 373 functions, 120 required reached; the Python and Rust `hle` lines are identical |
| GCC `-Wall -Wextra` | clean |

| Function (`--hle check` calls) | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `NpcRunPrimary` (declined) | 575 (5) | 747 (0) | 54 (0) |
| `NpcRunSecondary` | 575 | 747 | 54 |
| `NpcPushCollision` | 575 | 747 | 54 |
| `NpcOp3B_IfStoryPhase` | 6 | 0 | 0 |
| `NpcOp17_SetCharSprite` | 4 | 0 | 0 |
| `NpcOp36_Call` | 1 | 0 | 0 |

The other 22 are proven by the fuzz only. `required` is set on the two dispatchers and `NpcPushCollision`.

**Declined share of the dispatcher:** 5 of 1,376 `NpcRunPrimary` calls in the three runs (0.4%), all in the RS walk, all at opcode `0x03`.

With `--hle all` live, a dispatcher runs its opcodes itself, so the opcode hooks under it only see the calls it declines.

Cycle charges are `--hle probe` medians where a run reaches the function (`NpcRunPrimary` 271 for its usual two opcodes, `NpcRunSecondary` 20, `NpcPushCollision` 205, op `36` 78, op `3B` 29 when it does not jump), and estimates from those elsewhere.

## Fuzz scratch

`0x02023400..0x020237FF`: the NPC object, a toolkit image (sl points at it; its event flag pointer is the game's), the script, the cutscene RAM, the game state and progress blocks. For the dispatchers, half the objects point at cartridge bytes that parse as a script.
