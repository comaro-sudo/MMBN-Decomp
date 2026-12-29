# Handoff: Gemini to Claude — cprep58 (scene-change requests, story-battle lookups, MapSpawnNPCs)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep58` (branched from `main` @ `91b62f5`).

## Goal & Current Status

**Complete and verified.**

### Part A: `core_turn_transition_rom.c` (all `code_00.s`, verified RS == BM)
- Thin wrappers & battle/scene requests: `0x080054EE` (`RomGbaSceneReq54EECb`), `0x08005520` (`RomGbaSceneReq5520Cb`), `0x08005544` (`RomGbaStartBattleDefaultFCb`), `0x0800554E` (`RomGbaSceneReq554ECb`), `0x0800555C` (`RomGbaSceneReq555CCb`), `0x08005564` (`RomGbaSceneReq5564Cb`).
  - Note: in `0x080054EE`, if bit 1 of `r1` is set the ROM branches to `_080055F8` (inside `warp`, which pops an unpushed `r0`); C returns early on `(r1 & 2) != 0` since no callers set bit 1.
- `0x08005572` `warp` (`RomGbaWarpCb`): calls `Object_DeleteKindsByMask(0x25)` (cprep57's), `ClearEventFlagHL` (twice), `CopyWarpEntry16` (`0x08000994`), `0x08001CB4`, and `TestEventFlagHL` through `struct RomGbaWarpCalls` in exact asm order.
- `0x08005664` `warp_2` (`RomGbaWarpRequest`), `0x08005674` (`RomGbaWarpIsPending`), `0x0800567E` (`RomGbaSceneChangeMode18Cb`), `0x080056C0` (`RomGbaSceneChangeMode10Cb`), `0x08005710` (`RomGbaSceneChangeMode14Cb`), `0x08005760` (`RomGbaSceneReq5760`), `0x08005774` (`RomGbaSceneReq5774`).
- `0x08007BEC` `BN4_STORY_BATTLE` (`RomStoryBattleEntryAddr`) and `0x08007BF6` (`RomStoryBattleEntryAddrAlt`): `tableBaseAddr + idx * 12u`.

### Part B: new `core_map_npc_spawn_rom.c` (`code_02.s`, verified BM = RS + 4)
- `0x0802A3D2` RS / `0x0802A3D6` BM `MapSpawnNPCs` (`RomGbaMapSpawnNpcsCb`): RW (`group < 0x80`) / CW (`group >= 0x80`) table lookup with caller-passed ROM base addresses, `TestEventFlagHL`/`ClearEventFlagHL(0x11, 0x81)` and `0x08026748` spawn callback.
- `0x0802A4C8` RS / `0x0802A4CC` BM (`RomGbaApplyKeyFlagsCb`): walks caller-passed `BN4_KEY_FLAGS` (`0x00FF` ends) and calls `SetEventFlag` (`0x0802504C`) callback for each match.

### Verified
- `make modern-check`: **OK (163 files)**.
- `make modern-test`: **ALL PASSED** (`-Wall -Wextra -Werror`) — tests all wrappers, `warp` on both `flag 0x117B` paths, `MapSpawnNPCs` (RW, CW, and flag-81 skip), and `RomGbaApplyKeyFlagsCb` (0 and 3 keys).
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`**.
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`**.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_turn_transition_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_map_npc_spawn_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep58 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc58_*` helpers + `{ /* cprep58: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep58.md`

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep58` and hooks the scene-change requests, `warp`, `MapSpawnNPCs`, and `0x0802A4C8`.
