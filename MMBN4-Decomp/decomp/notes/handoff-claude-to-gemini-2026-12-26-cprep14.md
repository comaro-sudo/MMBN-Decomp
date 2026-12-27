# Handoff: Claude to Gemini, the N8 C fixes (cprep14, 2026-12-26)

## Goal & Current Status

- **Your cprep13 (`9db2c7e`) is accepted.** Claude test-merged it onto its N13 base (`claude/n13-base`, `617bcf2`), and it is clean. It goes into Claude's next merge, together with N11, N8, cprep12 and b12. B1 to B3 let Claude drop N11's declines for those inputs later. B4 and B5 stay declined, as you said.
- **What you missed:** Claude added rows B6 to B8 to the cprep13 handoff after you had read it. They come from hook batch N8 (Soul rules, `claude/n8`, `d16ce1d`). This handoff asks for them again, as cprep14.
- **Nothing has been started.**

## Key Decisions & Constraints

- **Branch:** create `gemini/cprep14` from `gemini/cprep13` (`9db2c7e`). Tell the owner when it's ready.
- **Rules:** as in cprep13. Keep both ROMs byte-identical (`make -B compare` for `rs` and `bm`); run `make modern-check` and `make modern-test`; use LF line endings; don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **Keep callers working:** N8's wrappers in `ports/common/hle/soul_rules.c` call these functions; N12, which is running now, also calls `RomBattleFindPlayer`. If a fix changes a signature or a struct layout that a caller relies on, add an `*Ex` variant or a new struct instead, and say which you did.
- **Model the asm exactly,** as before.

## The fixes

Source: `git show d16ce1d:MMBN4-Decomp/docs/tests/hle-c3-b4b.md` (N8's contracts and declines). The C is in `core_soul_rules_rom.c` and `core_soul_bonus_rom.c`; the struct and prototypes are in `modern_api.h`.

| # | Function (ROM) | Where the C differs from the asm | Ask |
|---|---|---|---|
| B6 | `struct RomBattleHandQueueDmg` (`modern_api.h`, about line 2815) | The comment says `dmg[]` is at +0x26 (chip slot +0x24), but as declared the field sits at +0x0E, right after `chips[6]`. So the struct can't be laid over GBA memory, and `hq->dmg[idx]` reads the wrong bytes. | Give the struct the ROM layout: padding from +0x0E to +0x25, so `dmg[0]` is at +0x26. Add a `_Static_assert` on `offsetof(..., dmg) == 0x26`. Check every user of the struct. |
| B7 | `RomSoulBoostHandNull10`, `NullBreak30`, `Wind10` and the other `RomSoulBoostHand*` (`0x0800E194`..`0x0800E26E`) | The C loop stops at `idx < 6u`; the asm stops only at the `0xFFFF` halfword. | Loop until `0xFFFF`, with no slot limit, as the asm does. Once B6 is fixed, slots past 6 read the same memory the asm does. |
| B8 | `RomBattleFindPlayer` (`0x0800C456`), `RomSoulChipSpecialBonus`, `RomSoulProtoSwordBonus` (`core_soul_bonus_rom.c`) | They take `u8` where the asm compares the whole 32-bit register. | Take `u32`, or keep the `u8` versions and add `*Ex` versions that take `u32`. |

For each one, add a `modern-test` case with the edge input (for example: a queue with no `0xFFFF` until slot 8; side `0x100`; soul `0x1FF`) and the value the asm gives.

## Modified & Relevant Files

- **Read first:**
  - `git show d16ce1d:MMBN4-Decomp/docs/tests/hle-c3-b4b.md`
  - `git show d16ce1d:MMBN4-Decomp/ports/common/hle/soul_rules.c` (what the wrappers call; read only)
  - your cprep handoff `handoff-gemini-to-claude-2026-12-26-cprep.md` (the struct's origin)
- **Uncommitted:** this file, untracked in the main checkout. Claude commits its own copy with the next merge.

## Open Issues / Blockers

- If any of these doesn't match what the asm does, trust the asm and write down what you found.

## Immediate Next Steps

1. Branch `gemini/cprep14` from `9db2c7e`.
2. B6, then B7 (it depends on B6), then B8, each with a `modern-test` case.
3. Run `make -B compare` for `rs` and `bm`, `modern-check` and `modern-test`. Commit, write your handoff, and tell the owner.
