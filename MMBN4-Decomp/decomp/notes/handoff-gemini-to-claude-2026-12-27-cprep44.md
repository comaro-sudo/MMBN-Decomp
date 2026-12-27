# Handoff: Gemini to Claude — cprep44 (Display Register Shadows, Commit & VBlank/HBlank)

## Goal & Current Status

- **Branch:** `gemini/cprep44` (branched from `gemini/cprep31` @ `f3e6db7`, independent of cprep32b/40).
- **New C file:** `MMBN4-Decomp/decomp/src/modern/core_render_regs_rom.c` (**18 ROM-traced EWRAM/IWRAM C functions**, zero cross-file C dependencies; all hardware I/O via `struct RomGbaDispIoCbs`).
- **RE Reference:** `MMBN4-Decomp/decomp/notes/display-registers.md` (complete shadow block map, commit order, IWRAM VBlank/HBlank handlers, all 4 HBlank DMA effects, and cprep45 writers list).

## Answers to Open Issues & Hook Clash Check

1. **One shadow block or several?** **One global shadow block** (`sl = 0x02009E70` initialized by `InitToolkit` `0x080060CC`), never swapped per scene, with **zero dirty flags**:
   - `[sl+0x08]` = **`0x0200B150`** (`0x3C` B): `+0x00` `DISPCNT`, `+0x02` `MOSAIC`, `+0x04..+0x0B` `BG0..3CNT`, `+0x0C..+0x1B` `BG0..3HOFS/VOFS`, `+0x1C..+0x3B` `BG2PA..BG3Y`
   - `[sl+0x1C]` = **`0x02010BC0`** (`0x0C` B): `WIN0H..WINOUT`
   - `[sl+0x20]` = **`0x0200A220`** (`0x08` B): `BLDCNT`, `BLDALPHA`, `BLDY`
   - `[sl+0x28]` = **`0x03000000`** (`0x2000` B in IWRAM): BG0..BG3 tilemap shadows
   - `Render_CommitRegisters` (`0x08001CD8`) commits unconditionally in `MainLoop` (`code_00.s:65`) in order: `MOSAIC` -> `BG0..3CNT/OFS/Affine` -> `WIN0..OUT` -> `BLD` -> `DISPCNT` (last), via CPU copies (no DMA).
2. **Which scenes use HBlank effects?** Only **4** call sites in the entire ROM call `BN4_HBLANK_DMA_SET` (`0x080060A4`):
   - `0x0802D2B8` (`REG_BLDY` gradient), `0x08043A3A` (`BN4_BRACKET_SCREEN`, `REG_BLDALPHA` gradient), `0x08048BA4` (`REG_BG1HOFS` wave), `0x080E1BA8` (battle transition `REG_WIN0H` wipe).
   - **Zero overworld maps or normal battle frames change a BG layer mid-frame.** All 12 area setup tables install the empty HBlank handler `0x0300593D` (`bx lr`, ROM `0x0821283C`).
3. **PC port HLE hook clash check (Verified in `ports/common/hle/camera_bg.c`):**
   - **ALREADY HOOKED (do NOT hook again in N32):** `ClearBlendRegs` (`0x08001D80`), `SetBgTileEntry` (`0x08001DE8`), `WriteBgTileRowWrap` (`0x08001E34`), `WriteBgTileColWrap` (`0x08001E58`), and `BgScroll_*` (`0x08001ED2..0x08001F88`).
   - **NOT HOOKED (safe for N32):** `0x0800025C`, `0x08000284`, `0x08001CD8`, `0x08001D24`, `0x08001D58`, `0x08001D64`, `0x08001D8E`, `0x08001DA8`, `0x08001E7C`, `0x08001E94`, `0x08001EB4`, `0x08001EC0`, `0x080060A4`, `0x080060BC`, `0x080060CC`, plus IWRAM `0x0300593E` / `0x03005968`.
   - Note: `IwramBgCopyTilemap1`/`2` (`0x08001DFC`/`0x08001E06`) already have ROM-traced C in `core_tilemap_rom.c` (cprep11).
4. **Overlap with cprep40:** The IWRAM VBlank handler (`0x0300593E`, ROM `0x0821283E`) calls `0x080482B6` (`Comm_VBlankKick` -> `MultiSio_VBlankSyncKick` `0x08111118`) via a callback parameter in `RomGbaIwramVBlankHandler`, leaving `0x08111118` entirely to cprep40.

## Function Table (All `code_00.s` RS == BM)

| RS / IWRAM | ROM Source | C Name | Hooked in PC Port? |
|---|---|---|---|
| `0x0800025C` | `code_00.s` | `RomGbaInitInterruptVectorTable` | No |
| `0x08000284` | `code_00.s` | `RomGbaSetInterruptCallback` | No |
| `0x08001CD8` | `code_00.s` | `RomGbaRenderCommitRegisters` | No |
| `0x08001D24` | `code_00.s` | `RomGbaClearBgCharBlocks` | No |
| `0x08001D58` | `code_00.s` | `RomGbaClearPaletteStaging` | No |
| `0x08001D64` | `code_00.s` | `RomGbaClearPaletteStagingAndHw` | No |
| `0x08001D80` | `code_00.s` | `RomGbaClearBlendRegs` | **YES (`camera_bg.c`)** |
| `0x08001D8E` | `code_00.s` | `RomGbaFlushFadePaletteToHw` | No |
| `0x08001DA8` | `code_00.s` | `RomGbaClearBgTileIdBlocks` | No |
| `0x08001E7C` | `code_00.s` | `RomGbaSetHBlankAndVBlankCbs` | No |
| `0x08001E94` | `code_00.s` | `RomGbaResetHBlankAndVBlankCbs` | No |
| `0x08001EB4` | `code_00.s` | `RomGbaRunHBlankPrepCb` | No |
| `0x08001EC0` | `code_00.s` | `RomGbaRunScreenFadeCb` | No |
| `0x080060A4` | `code_00.s` | `RomGbaHBlankDmaSet` | No |
| `0x080060BC` | `code_00.s` | `RomGbaHBlankDmaStop` | No |
| `0x080060CC` | `code_00.s` | `RomGbaInitToolkit` | No |
| `0x03005968` | `0x08212868` | `RomGbaIwramVBlankHBlankDmaArm` | No |
| `0x0300593E` | `0x0821283E` | `RomGbaIwramVBlankHandler` | No |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_render_regs_rom.c` (NEW — 18 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep44 */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep44` block, 1 symbol `BN4_HBLANK_DMA_STOP`; all other `code_00.s` symbols already existed)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep44 */` mock-IO & VBlank/HBlank tests)
- `MMBN4-Decomp/decomp/notes/display-registers.md` (NEW — RE reference for cprep45–47)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep44.md` (this file)

## Verification (Verified)

All four checks passed in WSL on `gemini/cprep44`:
- `make modern-check` — `OK (142 files)`
- `make modern-test` — `ALL PASSED`
- `make -B compare VERSION=rs` — `build/rs/bn4_rs.gba: OK` (`symbols: 1847`)
- `make -B compare VERSION=bm` — `build/bm/bn4_bm.gba: OK` (`symbols: 1847`)

## Immediate Next Steps

- Hook batch N32 can hook the unhooked `code_00.s` display functions (skipping `0x08001D80` `ClearBlendRegs`, already in `camera_bg.c`).
- cprep45 can proceed with per-scene setup using `display-registers.md` (Section 5 writers list).
