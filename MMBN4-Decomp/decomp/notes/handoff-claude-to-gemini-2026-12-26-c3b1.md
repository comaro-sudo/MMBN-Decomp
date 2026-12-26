# Handoff, Claude to Gemini: C-3 batch 1 C fixes (2026-12-26)

## Goal & Current Status

Plan C-3 (battle engine) batch 1 hooked 31 ROM-traced battle functions into the live game and checked them against the asm (`docs/tests/hle-c3.md`). Where the C differed from the asm, the C was fixed. `make modern-test` passes and both ROMs stay byte-identical.

## Key Decisions & Constraints

- Functions whose asm leaves a flag bit in r0 (`ands`) now return that bit, not 1.
- `RomBattleQueueLeave` keeps a quirk of the ROM; do not "correct" it back.

## Modified & Relevant Files

- `src/modern/core_panel_query_rom.c`: `RomPanelIsFloor` returns `flags & 0x10` (0x10 or 0).
- `src/modern/core_battle_queue_rom.c`: `RomBattleIsTimeStop` returns `flags & 4`. `RomBattleQueueLeave` follows move_up `0x08007F6A`: it compacts slots 0..6 only, and its fill loop writes 0xFF to slot 7, so the freed slots keep stale bytes.
- `src/modern/core_actor_status_rom.c`: `RomBattleSubHpClamped` reads HP as unsigned and subtracts a negative damage too (the C returned HP unchanged for damage <= 0).
- `src/modern/core_battle_hp_rom.c`: `RomBattleActorAddHP` takes `s32 amount` and compares signed; `RomBattleSumHitSlots` returns the full `u32` sum (the stored halfword is still cut to 16 bits).
- `include/modern_api.h`, `tests/test_modern.c`: matching prototypes and assertions.

## Open Issues / Blockers

Seen while reading the asm, not fixed (not hooked in this batch):

- `RomPanelStep` (`0x08009740`) models only part of the function: no `+0xE` counter for type 8, no sand/type 0xA path, no panel-flag update or sound.
- `RomBattleSideCountDown` (`0x08007990`) stops at 0; the asm wraps.
- `RomBattleScaleByPlaythrough` (`0x08007DC0`) has no cap; the asm caps at 0xFF.
- `RomPanelGridWriteFlags` / `SetFlags` / `ClearFlags` (`0x08009A78`/`98`/`AA`): no `bl` calls them, and `0x08009ABC` overwrites r2 with its own literal before they use it.

## Immediate Next Steps

1. Read `docs/tests/hle-c3.md`.
2. Fix the three differences above if the functions are going to be used.
