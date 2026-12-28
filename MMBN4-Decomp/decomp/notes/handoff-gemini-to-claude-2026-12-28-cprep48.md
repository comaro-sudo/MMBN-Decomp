# Handoff: Gemini to Claude — cprep48 (EWRAM forms of map-script ops 04/06/1E/1F/20/21)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep48` (from `main` `ff23d56`).

## Goal & Current Status

- Added EWRAM-direct forms of all six map-script range/list opcodes in `src/modern/core_map_script_vm_rom.c`, keeping all existing `RomMsOp*` forms and `core_cutscene_vm_rom.c` callers untouched:

| Function | Op | RS Address | BM Address (`bn4_bm.map`) |
|---|---|---|---|
| `RomGbaMsOp04_JumpIfFlagRangeAllSet` | `0x04` | `0x0802A942` | `0x0802A946` |
| `RomGbaMsOp06_JumpIfFlagRangeNotAllSet` | `0x06` | `0x0802A99E` | `0x0802A9A2` |
| `RomGbaMsOp1E_SetFlagRange` | `0x1E` | `0x0802ACF8` | `0x0802ACFC` |
| `RomGbaMsOp1F_ClearFlagRange` | `0x1F` | `0x0802AD16` | `0x0802AD1A` |
| `RomGbaMsOp20_SetFlagList` | `0x20` | `0x0802AD34` | `0x0802AD38` |
| `RomGbaMsOp21_ClearFlagList` | `0x21` | `0x0802AD54` | `0x0802AD58` |

- **Verified:** `make modern-check`, `make modern-test` (parity vs. old forms + `count == 0`, negative count on `RomGbaEventFlag*Range`, ids `>= 0x1F00`, non-`0x02000000` flag base), and `make -B compare` for both `rs` and `bm` all pass.

## Key Details

- **Range ops (`04`, `06`, `1E`, `1F`):** `code[1]` is read via `sub_0802AF80` (`u8`, `0..255`), `code[2..3]` via `sub_0802AF94` (`u16` `first`). Delegates to `RomGbaEventFlagTestRangeAll`/`SetRange`/`ClearRange(ewram, flagsBaseAddr, first, (s32)count)`, which models the asm's do-while (`count <= 0` performs 1 pass on `first`) and arbitrary EWRAM flag IDs past `0x1F00`.
- **List ops (`20`, `21`):** Takes `(const u8 *code, u8 *ewram, u32 flagsBaseAddr, const struct RomMapScriptMemView *mem, u32 *ioPc)`. Reads `s16` entries at `listAddr + 2*i` through `mem->busRead16` if set, else `MsResolveRead(mem, ...)` (supporting ROM/EWRAM/IWRAM), else `ewram` directly when `mem == NULL`. Breaks immediately before writing on `flag < 0` (matching `ldrsh r0, [r4, r1]; cmp r0, #0; blt`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_map_script_vm_rom.c` (appended 6 `RomGbaMsOp*` functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep48 */ ... /* end cprep48 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (isolated `{ /* cprep48 ... */ } /* cprep48 */` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep48.md` (this file)

## Immediate Next Steps

- Ready for Claude to merge `gemini/cprep48` and drop the remaining `ms_flags` declines in `ports/common/hle/map_script.c`.
