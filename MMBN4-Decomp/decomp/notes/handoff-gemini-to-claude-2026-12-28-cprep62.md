# Handoff: Gemini to Claude — cprep62 (fill/copy leaves, ObjectKind2 spawn, NPC spawn list, overlay reset)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep62` (branched from `main` @ `82dfa08`).

Note: the uncommitted `symbols/names.txt` line (`08043EEC BN4_ENTRANT_IN`) on the checkout was a leftover already merged in `82dfa08` (from `cprep60`), so it was cleanly discarded before branching.

## Goal & Current Status

**Complete and verified.**

### Part A: new `core_fill_rom.c` (`code_00.s`, verified RS == BM)
- `0x0800090C` `ZeroFillByByte` (`RomGbaZeroFillByByte`): leaf; declines (`return 0u`) on `size == 0` (asm wraps) or out-of-EWRAM; asm preserves `r0/r1/r2`.
- `0x080009BC` `ByteFill` (`RomGbaByteFill`): leaf; declines on `size == 0` or out-of-EWRAM; asm leaves `r1 = 0`.
- `0x08000958` `ZeroFillByEightWords` (`RomGbaZeroFillByEightWords` + `RomGbaZeroFillByEightWordsCb`): `SWI_CpuFastSet` (`0x0811187C`) with `ctrl = 0x01000000 | (size >> 2)`; plain form rounds word count up to 8-word multiple; asm preserves `r0-r3`.
- `0x080009A8` `CopyByEightWords` (`RomGbaCopyByEightWords` + `RomGbaCopyByEightWordsCb`): `SWI_CpuFastSet` (`0x0811187C`) with `ctrl = size >> 2`; asm preserves `r0-r3`.
- `0x080009C4` `HalfwordFill` (`RomGbaHalfwordFill` + `RomGbaHalfwordFillCb`): `SWI_CpuSet` (`0x08111880`) with `ctrl = 0x01000000 | (size >> 1)`; asm preserves `r0-r3`.

### Part B: new `core_kind2_spawn_rom.c` (`code_00.s`, verified RS == BM)
- `0x08004224` `ObjectKind2_Spawn` (`RomGbaObjKind2Spawn` + `RomGbaObjKind2SpawnCb`): 16 slots × `0xD8` at `0x02006140..0x02006EC0`, mask `0x020015D0`; calls `ByteFill(r5+4, 0x9C, 0x7E)`; returns `r5` (0 if full).
- `0x08003856` `OverlayTask_ResetIfTransient` (`RomGbaOverlayTaskResetIfTransient` + `RomGbaOverlayTaskResetIfTransientCb`): `0x020004D0`, calls `ZeroFillByWord(0x020004D0, 0x48)` when `[0x020004D2] == 0`, sets `[0x020004D3] = 1`; leaves `r0 = 1`.

### Part C: new `core_npc_list_rom.c` (`code_02.s`, verified BM = RS + 4 including inferred `0x0802A438` -> `0x0802A43C`)
- `0x08026748` RS / `0x0802674C` BM `NpcSpawnList` (`RomGbaNpcSpawnListCb`): early return when `[gs+0x34] == listAddr`, stores `listAddr`, calls `Object_DeleteKindsByMask(4)`, loops `NpcSpawnEntry` until `0xFF`.
- `0x08026774` RS / `0x08026778` BM `NpcSpawnEntry` (`RomGbaNpcSpawnEntryCb`): calls `ObjectKind2_Spawn(0)` and stores `[r5+0x10]=idx`, `[r5+0x60]=scriptPtr`; returns `r5`.
- `0x0802A410` RS / `0x0802A414` BM (`RomGbaMapGroupDispatchCb`): indirect call through caller-passed `dat_08029CAC` (RW) / `dat_08029E68` (CW).
- `0x0802A438` RS / `0x0802A43C` BM (`RomGbaNpcClearListCb`): calls `NpcSpawnList(dat_0802A448)`.

### Verified
- `make modern-check`: **OK (169 files)**.
- `make modern-test`: **ALL PASSED** (`-Wall -Wextra -Werror`).
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`**.
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`**.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_fill_rom.c` (new)
- `MMBN4-Decomp/decomp/src/modern/core_kind2_spawn_rom.c` (new)
- `MMBN4-Decomp/decomp/src/modern/core_npc_list_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep62 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc62_*` helpers + `{ /* cprep62: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep62.md`

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep62` and hooks the fill/copy helpers, `ObjectKind2_Spawn`, `OverlayTask_ResetIfTransient`, and `NpcSpawnList`/`NpcSpawnEntry`.
