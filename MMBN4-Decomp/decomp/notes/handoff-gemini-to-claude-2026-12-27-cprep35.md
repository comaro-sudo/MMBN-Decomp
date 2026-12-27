# Handoff: Gemini to Claude — cprep35 (Map Tile Streaming & Metatile Layer Writers)

## Goal & Current Status

- **Branch:** `gemini/cprep35` (branched from `gemini/cprep34` @ `285e639`, initiated from `plan/decomp/09-cprep-queue.md` row 35).
- **RE + C complete:** Ported all **11 map tile streaming & shadow-tilemap writer functions** (`0x080261B0`, `0x080262B4`, `0x08026318..0x0802650C`, `code_02.s`, all `BM = RS + 4`) into existing `decomp/src/modern/core_camera_scroll_rom.c` (no new `.c` files, no new cross-file C dependencies).

## 16:9 Widescreen Findings (Verified — V)

- **Map Streaming State (`0x0200D8E0`):**
  - `+0x00`/`+0x01` (`u8`): `widthTiles`, `heightTiles` (default `32x32` via `0x080261B0`).
  - `+0x04`/`+0x06` (`s16`): `prevTileX`, `prevTileY` (`screenX >> 3`, `screenY >> 3`).
  - `+0x0C` (`u32`): pointer to decompressed 2-layer map data (`0x02014000`; header `+4` = BG1 layer offset, `+8` = BG2 layer offset; each tile is `u16` in row-major order `widthTiles * 2` bytes/row).
  - `+0x18` (`u32`): tile-pair writer callback (`0x0802635C` BG1+BG2, `0x0802637A` BG2, `0x0802638E` BG1).
  - `+0x20` (`u32`): full redraw callback (`0x0802650C`), triggered whenever `delta >= 5` tiles in one frame.
- **Exact GBA Streaming Geometry:**
  - Every directional streamer (`0x080263A2` Left, `0x080263FC` Right, `0x08026456` Up, `0x080264B0` Down) and full redraw (`0x0802650C`) writes into a **32×32 wrapping shadow tilemap** (`[sl+0x28] + layer*0x800`, masked with `& 0x1F`).
  - Viewport half-extents: `±15` tiles horizontally (`0x0F` = 120 px) and `±10` tiles vertically (`0x0A` = 80 px); Right scroll writes at `tileX + 0x1E` (`+30` tiles = 240 px, leaving only 2 tiles / 16 px of margin past 240 px); Down scroll writes at `tileY + 0x14` (`+20` tiles = 160 px).
  - For 16:9 widescreen (400–424 px = 50–53 tiles), the native port can either expand the shadow tilemap to 64 tiles wide or render directly from the full decompressed map buffer at `[0x0200D8EC]` via `RomMapTileReadPair` (`0x08026318`).

## Ported Function Table (11 functions — Verified, all BM = RS + 4)

| RS Addr | BM Addr | Name (`names.txt`) | C Function (`core_camera_scroll_rom.c`) | Test |
|---|---|---|---|---|
| `0x080261B0` | `0x080261B4` | `MapTileSetDefaultDims` | `RomMapTileSetDefaultDims` | cprep35 block |
| `0x080262B4` | `0x080262B8` | `MapTileStreamStep` | `RomMapTileStreamStep` | cprep35 block |
| `0x08026318` | `0x0802631C` | `MapTileReadPair` | `RomMapTileReadPair` | cprep35 block |
| `0x0802635C` | `0x08026360` | `MapTileWriteBg12` | `RomMapTileWriteBg12` | cprep35 block |
| `0x0802637A` | `0x0802637E` | `MapTileWriteBg2` | `RomMapTileWriteBg2` | cprep35 block |
| `0x0802638E` | `0x08026392` | `MapTileWriteBg1` | `RomMapTileWriteBg1` | cprep35 block |
| `0x080263A2` | `0x080263A6` | `MapTileStreamLeft` | `RomMapTileStreamLeft` | cprep35 block |
| `0x080263FC` | `0x08026400` | `MapTileStreamRight` | `RomMapTileStreamRight` | cprep35 block |
| `0x08026456` | `0x0802645A` | `MapTileStreamUp` | `RomMapTileStreamUp` | cprep35 block |
| `0x080264B0` | `0x080264B4` | `MapTileStreamDown` | `RomMapTileStreamDown` | cprep35 block |
| `0x0802650C` | `0x08026510` | `MapTileStreamFullRedraw` | `RomMapTileStreamFullRedraw` | cprep35 block |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_camera_scroll_rom.c` (+11 map tile streaming functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+11 prototypes + `RomMapTileWriteFn`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+11 names)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep35 edge test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep35.md` (this file)

## Verification (All 4 Checks Passed — Verified)

- `make modern-check`: **OK (140 files)** (`-Wall -Wextra -Werror`)
- `make modern-test`: **ALL PASSED**
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1743 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1743 symbols)
