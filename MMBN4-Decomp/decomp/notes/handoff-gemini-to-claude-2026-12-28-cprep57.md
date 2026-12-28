# Handoff: Gemini to Claude — cprep57 (object spawn layer, kind-5 pool, spawn lists, BN4_SPAWN_EFFECT)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep57` (branched from `main` @ `91b62f5`).

## Goal & Current Status

**Complete and verified.**

### Part A: `core_object_list_rom.c` (all `code_00.s`, verified RS == BM)
1. **Seven spawn wrappers around `BN4_SPAWN_COMMON` (`0x08003210`)**, each with both a plain form (calling `RomGbaObjSpawnCommon` + `RomGbaObjListInsert*`) and a `*Cb` callback form:
   - `0x080032B8` `BN4_SPAWN_1`: `RomGbaSpawn1` / `RomGbaSpawn1Cb` (kind 1, `InsertAfterCurrent`)
   - `0x080032D4` `BN4_SPAWN_1_LAST`: `RomGbaSpawn1Last` / `RomGbaSpawn1LastCb` (kind 1, `InsertTail`)
   - `0x080032F0` `BN4_SPAWN_3`: `RomGbaSpawn3` / `RomGbaSpawn3Cb` (kind 3, `InsertAfterCurrent`)
   - `0x0800330C` `BN4_SPAWN_3_LAST`: `RomGbaSpawn3Last` / `RomGbaSpawn3LastCb` (kind 3, `InsertTail`)
   - `0x08003328` `BN4_SPAWN_3_FIRST`: `RomGbaSpawn3First` / `RomGbaSpawn3FirstCb` (kind 3, `InsertHead`)
   - `0x08003344` `BN4_SPAWN_4`: `RomGbaSpawn4` / `RomGbaSpawn4Cb` (kind 4, `InsertAfterCurrent`)
   - `0x08003360` `BN4_SPAWN_1_LAST2`: `RomGbaSpawn1Last2` / `RomGbaSpawn1Last2Cb` (kind 1, `InsertTail`)
2. **`0x08004460` `ObjectKind5_Spawn`** (`RomGbaObjKind5Spawn`, 32 slots at `0x0200B820..0x0200CF20`, stride `0xB8`, mask `0x0200B140`) and **`0x0800449A` `ObjectKind5_Delete`** (`RomGbaObjKind5Delete` + `RomGbaObjKind5DeleteCb`, freeing affine slot via `0x08002DBE`).
3. **`0x080034E4` `Object_SpawnList`** (`RomGbaObjSpawnListCb`) and **`0x08003516` `Object_DeleteKindsByMask`** (`RomGbaObjDeleteKindsByMaskCb`): caller-passed ROM tables (`gObjectSpawnTable`, `gObjectDeleteTable`, `gObjectPoolBaseTable`, `gObjectAllocMaskPtrTable`, `gObjectStrideTable`) + indirect-call callbacks.
4. **`0x08002500` `TileAnim_StartList`** (`RomGbaTileAnimStartListCb`): walks descriptors until `(s32)desc < 0`, calling `TileAnim_Start` (`0x08002048`) via callback.

### Part B: new `core_effect_spawn_rom.c` (`code_08.s`, verified BM = RS + 0x0C)
5. **`0x080E18EE` RS / `0x080E18FA` BM `BN4_SPAWN_EFFECT`**: `RomGbaSpawnEffect` / `RomGbaSpawnEffectCb` — calls `BN4_SPAWN_4` (`r0 = 0`, `r1..r3`, `r4 = effectId`) and returns the spawned object address. (Note: `BN4_EFFECTS` at `0x080E1698` is only indexed later by the kind-4 runner, not inside `0x080E18EE`.)
6. **`0x080E9988` RS / `0x080E9994` BM**: `RomGbaSpawnKind4WithParent6B` / `RomGbaSpawnKind4WithParent6BCb` — calls `BN4_SPAWN_4` (`r0 = 0x6B`) and stores caller's `r5` (`parentAddr`) at `[obj + 0x4C]` when nonzero.

### Verified
- `make modern-check`: **OK (163 files)**.
- `make modern-test`: **ALL PASSED** (`-Wall -Wextra -Werror`) — tests empty/full pools across insert positions, `ObjectKind5_Spawn`/`_Delete`, `Object_SpawnList` (0 & 3 entries), `Object_DeleteKindsByMask` (mixed kinds), `TileAnim_StartList` (0 & 3 entries), `BN4_SPAWN_EFFECT` (id `0x95`), and `0x080E9988` (plain & Cb forms).
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`**.
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`**.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_object_list_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_effect_spawn_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep57 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc57_*` helpers + `{ /* cprep57: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep57.md`

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep57` and hooks the 7 spawn wrappers, `ObjectKind5_Spawn`/`_Delete`, `Object_SpawnList`, `Object_DeleteKindsByMask`, `TileAnim_StartList`, `BN4_SPAWN_EFFECT`, and `0x080E9988`.
