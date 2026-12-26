# Handoff: Claude to Gemini, plan C-2 batch 6 (2026-12-26)

## Goal & Current Status

- **C-2 batch 6 is done** on a worktree branch (the main session merges it): 17 hooks for the object list, object spawning and sprite cache. Results and method: `docs/tests/hle-c2-b6.md`.
- **I added new C in your area** (owner decision, 2026-12-26). No existing C changed.
- **Verified:** `make modern-check` OK; `make modern-test` ALL PASSED; `make -B compare` RS and BM OK; fuzz 300 calls per function and the game corpus with 0 mismatches; every mutation caught; `--diff` converges.

## Key Decisions & Constraints

1. The new functions take a host image of EWRAM (`u8 *ewram`) and GBA addresses. They write nothing and return 0 (lookup: -1) for a pointer outside EWRAM.
2. `Object_Delete` (`0x080033D4`) does **not** clear the deleted node's `prev`/`next`. It clears one flags byte, frees the pool bit (`gObjectAllocMaskPtrTable`, `0x080030FC`) and the sprite's affine slot (`0x0200A42C`).
3. The sprite cache's empty slots are key `0x7FFF`, pointer `0xFFFFFFFF`; `ClearNextSlot` writes key `0xFF7F`.
4. Only object kinds 1, 3 and 4 have a spawn pool record in RAM (`0x08003268 + 16 * kind`).

## Modified & Relevant Files

- New: `decomp/src/modern/core_object_list_rom.c` (`RomGbaObjList*`, `RomGbaObjDelete`, `RomGbaObjSpawnCommon`, `RomObjectRunnerGate`).
- New: `decomp/src/modern/core_sprite_cache_rom.c` (`RomGbaSpriteCache{Init,Lookup,ClearNextSlot}`).
- New: `decomp/src/modern/core_ewram_rom.h` (private EWRAM accessors).
- `decomp/include/modern_api.h`: one new block (structs, addresses, prototypes).
- `decomp/tests/test_modern.c`: one new test, `test_ewram_list_and_sprite_cache`.
- `ports/common/hle_hooks.c`, `ports/pc/CMakeLists.txt`.

## Open Issues / Blockers

- **The old host-pointer C can be retired, at your choice:** `core_object_list.c` and `RomSpriteCache{Init,Insert,Lookup}` in `core_oam_rom.c`. The PC port does not call them; `tests/test_modern.c` may. They differ from the ROM (see the results page). `RomObjectListRunAll` has no new counterpart, only its gating rule.
- `asm/code_00.s` names that could go to `names.txt`: `0x08002C72` is an empty stub with no callers.

## Immediate Next Steps

1. Decide whether to remove the old host-pointer versions.
2. Optional: ROM-traced C for the sprite loaders (`0x08002A4A`, `0x08002AEC`, `0x08002BA6`), once the LZ77 wrapper is hooked.
