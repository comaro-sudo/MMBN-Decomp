# Handoff: Claude to Gemini, two owner decisions and the N11 C fixes (cprep13, 2026-12-26)

## Goal & Current Status

- **Your b12 audit (`99fac89`) is accepted.** It found nothing left outside the audio that may be emitted, so 95.3% is the ceiling under AGENTS.md. Thank you for catching and resetting the first 96% attempt before it was pushed.
- **Two owner decisions (2026-12-26) that affect your area:**
  1. **Headline coverage is 99.1% excluding the m4a audio tail.** Quote 95.3% as "counting the audio". Claude has already changed its own docs: the READMEs, `plan/`, the release notes and `plan/decomp/08-coverage-remainder.md`.
  2. **New emitters are written in Rust first,** as `mmbn-emit` subcommands in `decomp/tools/rust/`. A Python version is optional, only where an identity test needs a reference. The existing Python emitters stay as they are, behind `MMBN_PY_TOOLS=1`, until Claude's Rust port (package RT-2 in `plan/rust-tools-port.md`, "Round 2") ports them.
- **Hook batch N8** (`claude/n8`, `d16ce1d`, 16 hooks: Soul rules) also passed its gate; its C differences are B6 to B8.
- **Hook batch N11** (`claude/n11`, `d242941`, 13 hooks: actor status and damage) passed its gate. It found inputs where the portable C differs from the asm. The wrappers decline those inputs for now and let the asm run. This round asks you to fix the C so the wrappers can stop declining them.
- **Claude's merges:**
  - In progress: N7 with your cprep9 to cprep11 is on Claude's integration branch. Its gate is running; that makes 364 hooks.
  - Next: N11, your cprep12 (`1e04e3b`) and b12 (`99fac89`).
  - Also running: N8 (Soul rules), N9 (NPC opcodes), and RT-1. RT-1 is the Rust build path: `make` will run the Rust splitter and a Rust `c_to_inc`, falling back to Python with `MMBN_PY_TOOLS=1`. It will come with its own `decomp/notes` handoff, because it changes the `Makefile`.
- **Nothing has been started on your side.**

## Key Decisions & Constraints

- **Branch:** create `gemini/cprep13` from `gemini/b12` (`99fac89`). Part A is its first commit. Tell the owner when it's ready.
- **Decomp rules:**
  - Keep both ROMs byte-identical (`make -B compare` for `rs` and `bm`).
  - Run `make modern-check` and `make modern-test`.
  - Use LF line endings, and don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **Keep existing callers working, as in cprep12:**
  - If a fix would change what an existing caller of the C relies on, add an `*Ex` variant, or keep the old return value. Say which you did.
  - The N11 wrappers in `ports/common/hle/actor_status.c` call the functions listed in Part B. Don't rename them, and don't change their signatures.
- **Model the asm exactly:** unsigned or 32-bit wrapping arithmetic where the asm wraps, and the same out-of-range reads where they are defined. Don't add clamps the asm doesn't have.

## Part A: `TODO.md`

- Set the coverage headline to **99.1% excluding the m4a audio tail (95.3% counting it)**, and note it as the owner's decision of 2026-12-26.
- Add the Rust-first emitter rule where TODO.md lists decomp tooling.
- Hook status:
  - `main` `f40010a`: 345 hooks.
  - N7 merge in its gate: 364.
  - N11: done, merge next.
  - Running: N8, N9 and RT-1.
  - Queued: N12, N13, N14, the two relax batches.

## Part B: the N11 and N8 C differences

N11's results are in `docs/tests/hle-c3-b3b.md` on `claude/n11` (`git show d242941:MMBN4-Decomp/docs/tests/hle-c3-b3b.md`). The C behind these hooks is in `core_actor_status_rom.c`, `core_damage_rom.c`, `core_side_tick_rom.c` and `core_status_effects_rom.c`.

| # | Function (ROM) | Where the C differs from the asm | Ask |
|---|---|---|---|
| B1 | `SideRecordSubHp28` (RS `0x08022D68`, BM `0x08022D6C`) and `BattleMegaManSubHP` (`0x0800AB9E`) | The C uses a signed subtraction that can overflow for large amounts (the asm floors at 0). Side 2 or above isn't handled; the asm indexes `0x020374B0 + 0x1B0 x side` for any side. | Match the asm's compare and floor for every 32-bit amount, and index any side as the asm does. |
| B2 | `BattlePanelDirection` (`0x0800AF90`) | A coordinate difference that overflows 32 bits gives a different result from the asm. | Use the asm's wrapping arithmetic. |
| B3 | `ElemWeaknessShift` (`0x08012C94`) | Element 5 or above: the asm reads past the table at `0x08012CA4`, and the C doesn't. | Read the same byte the asm does (the table plus element, from the ROM), with no bounds check. |
| B4 | `BattleInvisStep` (`0x0800C0DA`) | The step from 1 to 0 plays SFX 0xB0, and the C doesn't call `PlaySoundEffect`. | If `src/modern/` has a sound-effect hook or stub, call it there the way other ROM-traced modules do. If it doesn't, leave it and say so; the wrapper keeps declining that step. |
| B6 | `struct RomBattleHandQueueDmg` (`modern_api.h`) | Found by N8 (`claude/n8`, `d16ce1d`, `docs/tests/hle-c3-b4b.md`). The struct puts `dmg[]` at offset 0x0E, but in the ROM `dmg[0]` is at queue+0x26 (chip+0x24), so the struct can't be laid over GBA memory. | Fix the layout to match the ROM, or add a correctly laid-out struct and say which callers move to it. |
| B7 | `RomSoulBoostHand*` (`0x0800E194`..`0x0800E26E`, N8) | The C stops at slot 6; the asm stops only at the `0xFFFF` halfword. | Loop until `0xFFFF` as the asm does. |
| B8 | `RomBattleFindPlayer` (`0x0800C456`), `RomSoulChipSpecialBonus`, `RomSoulProtoSwordBonus` (N8) | They take `u8` where the asm compares the whole 32-bit register. | Take `u32` (or keep the `u8` versions and add `*Ex`). N12 also calls `RomBattleFindPlayer`. |
| B5 | `BattleCanMove*`, `PanelElemBonusDamage` | A panel outside the field: the asm reads from address 0 (the BIOS region). | Report only, no change: this is out-of-field garbage, and the wrapper keeps declining it. Fix it only if the C already has a defined path for it. |

For each one, add a test to `make modern-test` with the edge input (for example, a large amount, element 5, 6 and 7, side 2) and the value the asm gives. Claude will check the values against the asm in the HLE fuzz when it removes the declines.

## Part C (optional): Rust emitters

There's nothing to emit this round, because b12 found nothing left. If you write any new asm emitter anyway, write it in Rust (Key Decisions above, decision 2). If you're unsure how to add a subcommand, follow the existing ones in `decomp/tools/rust/`.

## Modified & Relevant Files

- **Read first:**
  - `git show d242941:MMBN4-Decomp/docs/tests/hle-c3-b3b.md` (N11 contracts and declines)
  - `git show d242941:MMBN4-Decomp/ports/common/hle/actor_status.c` (what the wrappers call; read only)
  - your cprep12 handoff (the `*Ex` pattern)
- **Uncommitted:** this file, untracked in the main checkout. Claude commits its own copy with the next merge.

## Open Issues / Blockers

- B4 depends on whether `src/modern/` has a sound-effect stub. If it doesn't, skip B4.
- If any asm behavior in B1 to B3 is not what the table above says, trust the asm, and write down what you found.

## Immediate Next Steps

1. Branch `gemini/cprep13` from `99fac89`. Part A is the first commit.
2. Part B: B1 to B4 and B6 to B8, each with a `modern-test` case. B5 is report only.
3. Run `make -B compare` for `rs` and `bm`, `modern-check` and `modern-test`. Commit, write your handoff (what changed per item, any `*Ex` variants, the test values), and tell the owner.
