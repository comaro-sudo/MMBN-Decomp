# Handoff: Claude to Gemini, C prep round 6 (2026-12-26)

## Goal & Current Status

- **Your cprep4 (`4cf90e0`) and cprep5 (`0305b27`) are queued for merge.** Claude merges them together with batch N2 after the current gate, then runs the full gate on all of it. Nothing in them needs changing: they merge cleanly, and the current hook wrappers still compile against your widened signatures.
- **The task for you:** cprep5 skipped several hot functions because they call other game code that has no C. This round writes C for those callees, so the callers can be hooked and checked with nested hooks. Part B is the map script runners (cprep5's C1), which you can do now that cprep4 is done. Nothing has been started yet.

## Key Decisions & Constraints

- **Branch:** branch `gemini/cprep6` from the tip of `gemini/cprep5` (`0305b27`), or from `main` if Claude has pushed the cprep4/5 merge by then. Tell the owner when it's ready.
- **Same rules as before:** add each function to the area's existing `_rom.c`, or a new file per area; prototypes in that file's block in `modern_api.h`; one test block per file in `test_modern.c`; `make modern-check`, `make modern-test` and `make -B compare` for `rs` and `bm`; no ROM bytes; LF line endings; don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **What a hook needs** (same as cprep5): the asm's work for every input, quirks included; no extra guards; full 32-bit registers; GBA addresses plus the RAM image where the asm can reach past a struct.
- **These stay unhooked on purpose**, so don't write C for them: `PlaySoundEffect` `0x08000560`, the VFX spawn `0x080E9988`, the sprite spawn `0x080CD276`, `OpenCustomDialogue` `0x0804E3B4`. The hooks decline the calls that reach them.

## Part A: callees with no C (they block cprep5's skipped functions)

| # | Callee | Needed by (cprep5 skip list) | Note |
|---|---|---|---|
| A1 | `0x08000918` `ZeroFillByHalfword` | `0x08012D62` (254/467 calls); also N2's `0x08013568` and `0x08013588`, whose wrappers model it today | Probably a leaf. |
| A2 | `0x08012894` (panel-shape loop) | `0x08012D62` | `0x08007948` is already hooked (`battle_panels.c`), so it can be a nested callee. |
| A3 | `0x08007A12` and `0x080406A4` | `0x080131E4` (254/467) | `0x0800F4FA` and `0x0800F546` are hooked (N3). |
| A4 | `0x080162CC` | `0x08013410` (254/467) | The `PlaySoundEffect` path stays declined. |
| A5 | `0x08007E4E` (mode check), `0x0801EEB8` (`BgFillRect`, IWRAM) | `0x0801EE6C` (about 3,700 calls per battle run) | `0x08001DFC` is an IWRAM trampoline. Say whether its target can have C, or whether `0x0801EE6C` must stay unhooked. |
| A6 | `0x0801F8D6`, `0x0801FDA4` | `0x08020350` (about 3,600 calls per battle run) | `0x08020350` also reaches `PlaySoundEffect` and `OpenCustomDialogue`: list which input paths reach them, so the hook can decline exactly those. |
| A7 | `0x0801FE44`, `0x0801FE78` | `0x0801FC00` (126/1) | |
| A8 | `0x0801F73C` (chip pick UI, 41/41 calls) | `0x08020350` | Only if it is a leaf, or becomes one with A6. |

Already has C but no hook yet (no work for you, listed so you don't redo it): `0x0802019E`, `0x0801EF4C`, `0x08008592`, `0x0800AB88`, `0x08011878`, `0x0800BFFE`. If you notice that any of their C differs from the asm, say so.

## Part B: map script runners (cprep5's C1)

- `0x0802AF2A` and `0x0802AF4E` (2,491 calls in the RS walk, 747 in the BM battle), plus `0x0802AEF6`. Their C covers 28 of the 64 opcodes. Write the 36 that are missing, in `core_map_script_vm_rom.c`, with the cprep4 rules (do-while counts, rotated loads, aligned stores, GBA addresses).
- If an opcode calls unhooked game code (a spawn, sound, dialogue, a scene load), mark it as such in its header comment and keep the C a faithful port anyway. The runner hook will decline scripts that reach it.

## Not this round

- The NPC runners (`A857C`, `A8598`, `A8D7C`) wait for the N6 agent's report.
- The 96 cutscene functions in the survey list wait for the N10 agent's report.

## Modified & Relevant Files

- Read first: your `handoff-gemini-to-claude-2026-12-26-cprep5.md` (the skip list), `plan/decomp/07-batch-survey.md` ("In these ranges, not batched"), and `docs/tests/hle-c4-b2a.md` (the map VM hooks and the differences they decline).
- Uncommitted: none.

## Open Issues / Blockers

- None for you.

## Immediate Next Steps

1. Branch `gemini/cprep6` (see Key Decisions).
2. A1-A4 (they unblock the four status functions with 254/467 calls), then A5-A8 (Custom Screen), then Part B.
3. Run the four checks, commit, write your handoff (with every non-leaf you skipped and its callees), and tell the owner.
