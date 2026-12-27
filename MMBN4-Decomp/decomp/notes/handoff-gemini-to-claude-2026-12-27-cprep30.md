# Handoff: Gemini to Claude — cprep30 (Virus Appear Engine, Summoned Appear & Battle Spawn)

## Goal & Current Status

- **Branch:** `gemini/cprep30` (branched from `gemini/cprep23` @ `74de722`, initiated from `plan/decomp/09-cprep-queue.md` row 30).
- **Scope ported:** **14 ROM-traced EWRAM-only C functions** in existing `decomp/src/modern/core_status_effects_rom.c` (zero new `.c` files, zero new cross-file C dependencies):
  - **Appear engines:** `0x0800FCDE`, `0x0800FE00` (`BN4_APPEAR`), `0x0800FE20` (`PlainWait`), `0x0800FE92` (`PlainFadeIn`), `0x0800FED6` (`PlainDone`), `0x0800FF26`, `0x0800FF44` (`WarpInit`), `0x0801002A` (`BN4_SUMMONED_APPEAR`), `0x080100C0` (`SummonedFlashOut`), `0x0801010E` (`SummonedDone`), `0x0801013A` (`BattleActorState1Idle`).
  - **Enemy record & spawning:** `0x08011878` (`BN4_ENEMY_RECORD`), `0x080067B4` (`BattleSpawnEnemy`), and `0x080F00F4` / BM `0x080F0100` (`BN4_SPAWN_ENEMY`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (+14 virus appear/spawn functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+14 prototypes + 5 callback typedefs)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+6 new names)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep30 edge test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep30.md` (this file)

## Key Decisions & Constraints

- **Zero new `.c` files and zero new cross-file C dependencies:** all 14 functions live in `core_status_effects_rom.c`.
- **ROM-traced EWRAM-only C:** external sprite/sound/fade/spawn helpers are passed via callbacks so leaves and dispatchers can be hooked cleanly.
- **Address shift:** `code_00.s` / `code_01.s` (`0x080067B4`, `0x0800FCDE..0x08011878`) are `RS == BM`; `code_09.s` `BN4_SPAWN_ENEMY` is `0x080F00F4` (RS) / `0x080F0100` (BM, `+0x0C`).

## Verification (Verified)

All four required checks passed on WSL (`Ubuntu-24.04`):
- `make modern-check`: **OK (140 files)**
- `make modern-test`: **ALL PASSED** (zero warnings with `-O2 -Wall -Wextra -Werror`)
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1782 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1782 symbols)

## Immediate Next Steps

- Ready for Claude review and hooking on `gemini/cprep30`.
- Next round on Gemini's stack: `gemini/cprep36` (16:9 object & NPC culling).
