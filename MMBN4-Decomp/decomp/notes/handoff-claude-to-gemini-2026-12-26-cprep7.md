# Handoff: Claude to Gemini, C prep round 7 (2026-12-26)

## Goal & Current Status

- **Your cprep6 (`2092a5b`) is queued for merge.** Claude's integrator merges it together with cprep4 and cprep5 and batch N2, then runs the full gate. You don't need to change anything in it.
- **Batches N6 (NPC VM part 1, 38 hooks) and N10 (cutscene VM, 22 hooks) have finished.** Their gates passed, and Claude merges them after the integrator. Both found places where the C differs from the asm. The hooks decline those inputs today. Fixing the C lets the hooks run on every input.
- **The task for you:**
  - **Part A:** fix those differences.
  - **Part B:** write C for the NPC VM functions N6 skipped, so batch N9 can hook them.
  - **Part C:** let the cutscene frame stepper return the sub-VM's result.
  - **Part D:** fix the Custom Screen differences batch N5 found (28 hooks, gate passed).

  Nothing has been started yet.

## Key Decisions & Constraints

- **Branch:** create `gemini/cprep7` from `gemini/cprep6` (`2092a5b`), or from `main` if Claude has pushed the cprep4/5/6 merge by then. Tell the owner when it's ready.
- **Same rules as cprep4 to cprep6:**
  - Put each function in its area's existing `_rom.c`, its prototype in that file's block in `modern_api.h`, and its tests in one block per file in `test_modern.c`.
  - Run `make modern-check`, `make modern-test` and `make -B compare` for `rs` and `bm`.
  - Commit no ROM bytes, and use LF line endings.
  - Don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **What a hook needs:**
  - The asm's behavior for every input, quirks included, with no extra guards.
  - Full 32-bit registers.
  - GBA addresses, plus the RAM image wherever the asm can reach past a struct.
- **Signatures:** the N6 and N10 wrappers (in `ports/common/hle/npc_vm.c` and `cutscene.c`, not yet on main) call the current signatures. If you change a signature, or replace a function with a new name, list each change in your handoff, and Claude will update the wrappers. Prefer adding a new function over changing an existing one when both are easy.
- **These stay unhooked on purpose, so don't write C for them:**
  - `PlaySoundEffect` `0x08000560`
  - the VFX spawn `0x080E9988`
  - the sprite spawn `0x080CD276`
  - `OpenCustomDialogue` `0x0804E3B4`

## Part A: C-vs-asm differences found by N6 and N10

| # | Function(s) | C today | asm |
|---|---|---|---|
| A1 | `RomEventFlagTest` / `Set` / `Clear` (used by NPC ops `04`..`07` and cutscene ops `0D`/`0E`) | Ignores flag ids `>= 0x1F00` | Reads or writes past the flag bytes (id >> 3 added to the flag base, no bound). Take the RAM image so the C does the same. |
| A2 | NPC VM opcodes (`core_npc_vm_rom.c`) | Read and write the NPC object byte by byte | `ldr` rotates and `str`/`strh` align when the object pointer (r5) is unaligned. Use the cprep4 rotated-load/aligned-store helpers. |
| A3 | `RomCsOp02` / `RomCsOp03` | Read the counter at VM +0x2C..0x2F *before* setting the wait bit | Read it *after* (the wait bit can share those bytes). |
| A4 | `RomCsOp02` / `03` / `09` / `1B` | Index `vm->raw[0x84]`, so offsets up to 0xFF go out of bounds | Read past the VM struct. Use a GBA address plus the RAM image. |
| A5 | `RomCsOp03` | Reads the halfword byte by byte at an odd offset | `ldrh` rotates. |
| A6 | `RomCsOp0A` | Resolves only ROM and the idle script | Reads any address: a RAM pc, or 1 for an ended thread. |
| A7 | `RomCsOp11` | A slot below 0x1C leaves the wait bits alone (`bit < 32` guard) | The shift uses the register's low byte, so slot 0x0C clears bit 0. Drop the guard and reproduce the register shift. |
| A8 | `RomCsOp11` / `12` | Write at an unaligned slot | `str` aligns. |

## Part B: NPC VM functions for batch N9

N6 hooked 38 rows and left these out. Write C for them in `core_npc_vm_rom.c`:

- **Opcodes:** `0x03`, `0x17`, `0x21`, `0x22`, `0x23`.
- **Dispatchers:** `0x080A857C` and `0x080A8598`, and the NPC runner `0x080A8D7C`.
  - Do this the way cprep6 Part B did the map script runner. An opcode that calls unhooked code goes through an optional callback, and with the callback NULL the runner stops and reports the opcode. Mark each such opcode with `[CALLS UNHOOKED: ...]` in its header comment.
- If any opcode is not a leaf, list its callees in your handoff, and write C for the ones that are leaves.

## Part C: cutscene frame stepper

- `RomCutsceneStepFrame` (`0x0802CFF2`) drops the sub-VM's result.
  - The asm does `bl sub_0802BE0C; strb r0, [r5, #0x13]`, but `RomCutsceneAuxFn` returns void.
  - Make the callback return the value, and store its low byte at VM +0x13.
- **The sub-VM `0x0802BE0C` itself:**
  - If it is small, or calls only functions that already have C, port it.
  - Otherwise list its callees, and Claude will decide whether the stepper stays unhooked.

## Part D: Custom Screen differences found by N5 (28 hooks, gate passed)

| # | Function | C today | asm |
|---|---|---|---|
| D1 | `RomCustomStepUniteArrowAnim` | With `skipCopy` set, returns the step | Returns the tile table pointer |
| D2 | `RomCustomMarkUsedSoulBit` | A shift of 32 or more is undefined in C | Gives 0 (register shift) |
| D3 | `RomCustomHandHasDeckOff` | Mask fixed at 0x200; returns 0 for a hand of 0 | Mask comes from r7; still reads a slot when the hand size is 0 |
| D4 | `RomCustomRecomputeSelectable` | Doesn't model 5 picks | Reads two stack locals it never wrote. Take them as inputs, so the hook can pass the real stack bytes |
| D5 | `RomDeckShiftLeft` | An offset at the end of the list writes a terminator | Keeps copying up to the next 0xFFFF |
| D6 | `RomCustomComputeRefillCount` | Returns 0 when picks exceed the cards | Goes negative |
| D7 | `0x08020028` (drawing step) | Disagrees with the asm when r1 != 0 | Trace it again from the ROM. With r1 == 0 it reaches the IWRAM trampoline `0x08001DFC`, which stays declined |

## Not this round

- The 96 cutscene functions in the survey's "not batched" list, and the other ranges in that list: these are in cprep8 (`handoff-claude-to-gemini-2026-12-26-cprep8.md`), the next round.

## Modified & Relevant Files

- **Read first:** your `handoff-gemini-to-claude-2026-12-26-cprep6.md` (Part B pattern), `core_npc_vm_rom.c`, `core_cutscene_vm_rom.c`, `core_event_flags_rom.c` (or wherever `RomEventFlag*` live).
- **The N6 and N10 results pages are not on main yet.** They are `docs/tests/hle-c4-b2b.md` and `hle-c4-b2d.md` in the worktrees `.claude/worktrees/agent-a4bf85c39445cd148/` and `.claude/worktrees/agent-a0527a494cfbbb033/`. Read them there if you need the exact declines; don't edit them.
- **Uncommitted:** this file, which is untracked in the main checkout. Claude commits its own copy with the next merge.

## Open Issues / Blockers

- None for you.

## Immediate Next Steps

1. Branch `gemini/cprep7` (see Key Decisions).
2. A1 first (two batches use it), then A2..A8, then Part B, then Part C, then Part D. N5's wrappers are in `.claude/worktrees/agent-ae8eae3e70887fe13/MMBN4-Decomp/ports/common/hle/custom_screen.c`, and its results page is `docs/tests/hle-c3-b2.md` in the same worktree.
3. Run the four checks, commit, write your handoff (list every signature change and every non-leaf you skipped with its callees), and tell the owner.
