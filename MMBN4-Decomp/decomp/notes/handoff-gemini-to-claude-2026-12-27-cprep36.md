# Handoff: Gemini to Claude — cprep36 (16:9 Object, NPC & Menu-Sprite Culling)

## Goal & Current Status

- **Branch:** `gemini/cprep36` (branched from `gemini/cprep30` @ `27de4d0`, initiated from `plan/decomp/09-cprep-queue.md` row 36).
- **RE Findings — Where 240×160 Object & NPC Culling Lives:**
  1. **Primary Overworld, NPC & Battle Culling (`0x03005DC0`, copied from ROM `0x08212CC0`, identical in RS & BM except ground-height ptr `0x080272FA`/`0x080272FE`):**
     - Called for **every** overworld object, NPC (`ObjectKind2`), and battle actor via `ObjectKind{0..5}_RenderAll` (`0x0800397C`, `0x08003BA0`, `0x080042F4`, `0x08003ED4`, `0x08004180`, `0x08004518`) and `IwramSpriteCall_5DC0` (`0x08002D72`).
     - Projects via `0x03005EEC` (Iso: `+0x78` X = `240/2`, `+0x52` Y = `82`) or `0x03005F5C` (Ortho: `+0x78` X, `+0x50` Y = `80`).
     - Culls each 5-byte sub-OAM (or single point if `obj[0] & 8`) against **`X ∈ [xOff - 64, xOff + 240 + 65)`** (`[-0x40, 0x131)`) and **`Y ∈ [-32, 160 + 33)`** (`[-0x20, 0xC1)`), writing the 32-bit visibility mask to `sprite[+0x28]` and updating `sprite[+3]` bits 1 (`0x02`) and 3 (`0x08`).
     - **16:9 Widescreen implication:** widening the X cull range (and `+0x78` center if camera-centered) in `RomIwramSpriteProjectAndCull` + `RomIwramProjectWorldIso` un-culls all overworld objects and NPCs in the extra 16:9 side columns.
  2. **Menu Sprite Sub-OAM Culling (`0x080540BC` / BM `0x080540C8`):**
     - Same 5-byte sub-OAM cull loop for the 24-slot `BN4_MENU_SPRITES` pool (`0x02008BB0`), with `X ∈ [-64, 240 + 65)` and `Y ∈ [-32, 160 + 33)`.
  3. **ROM-side Projection Helpers (already in `core_projection_col.c`):**
     - `WorldToScreen_Ortho` (`0x08003578`) and `WorldToScreen_Iso` (`0x080035E0`) both center on `+0x78` / `+0x50` (`+0x52`) and cull to `X ∈ [-32, 240 + 32)` and `Y ∈ [-32, 160 + 64)`.
  4. **Text Centering (`0x0805064C` / BM `0x08050658`):** `ScriptCmd_positionTextCenter` centers dialogue boxes on `0xF0 × 0xA0`.

## Ported Functions (17 ROM-Traced EWRAM-Only C Functions in `core_camera_scroll_rom.c`)

| RS Addr | BM Addr | C Function | Leaf? | Notes |
|---|---|---|---|---|
| `0x03005EEC` (ROM `0x08212DEC`) | same (`0x080272FE` cb) | `RomIwramProjectWorldIso` | Leaf w/ 1 cb | Overworld/NPC iso projection (`+120`, `+82`) |
| `0x03005F5C` (ROM `0x08212E5C`) | same | `RomIwramProjectWorldOrtho` | Pure leaf | Battle ortho projection (`+120`, `+80`, flip) |
| `0x03005DC0` (ROM `0x08212CC0`) | same | `RomIwramSpriteProjectAndCull` | Leaf w/ 2 cbs | Primary 240×160 object/NPC sub-OAM cull |
| `0x080540BC` | `0x080540C8` | `RomMenuSpriteCullSubOams` | Leaf w/ 1 cb | Menu sprite 240×160 sub-OAM cull |
| `0x08053F68` | `0x08053F74` | `RomMenuSpriteInitAll` | Pure leaf | Zeroes `0x02008BB0` (`0x840` B), sets 24 slots |
| `0x08054056` | `0x08054062` | `RomMenuSpriteSpawn` | Pure leaf | `BN4_MENU_SPRITE_SPAWN` |
| `0x08053F8C` | `0x08053F98` | `RomMenuSpriteSpawnList` | Leaf w/ 1 cb | 4-byte `0xFF`-terminated spawn list (cap 64) |
| `0x08053FA8` | `0x08053FB4` | `RomMenuSpriteUpdateAll` | Dispatcher | Per-slot type callback across 24 slots |
| `0x08053FE4` | `0x08053FF0` | `RomMenuSpriteRenderAll` | Dispatcher | `CullSubOams` + draw callback across 24 slots |
| `0x08054070` | `0x0805407C` | `RomMenuSpriteFree` | Leaf w/ 1 cb | Clears slot active byte + `freeAffineCb` |
| `0x0805407C` | `0x08054088` | `RomMenuSpriteFreeByIndex` | Leaf w/ 1 cb | Frees slot by index `0..23` |
| `0x08054090` | `0x0805409C` | `RomMenuSpriteFreeAll` | Leaf w/ 1 cb | Frees all active slots in `0x02008BB0` |
| `0x0805404A` | `0x08054056` | `RomMenuSpriteResetAll` | Leaf w/ 1 cb | `FreeAll` + `InitAll` |
| `0x080540AA` | `0x080540B6` | `RomMenuSpriteIsActive` | Pure leaf | Returns `ewram[0x02008BB0 + idx * 0x58]` |
| `0x0805064C` | `0x08050658` | `RomScriptCmdPositionTextCenter` | Leaf w/ 1 cb | `ScriptCmd_positionTextCenter` (`240×160`) |
| `0x08026774` | `0x08026778` | `RomNpcSpawnEntry` | Leaf w/ 1 cb | Spawns one `ObjectKind2` NPC |
| `0x08026748` | `0x0802674C` | `RomNpcSpawnList` | Leaf w/ 3 cbs | `NpcSpawnList` (replaces active map NPCs, cap 64) |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_camera_scroll_rom.c` (+17 culling/projection/NPC/menu-sprite functions; zero new `.c` files, zero new cross-file C deps)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+17 prototypes + 7 callback typedefs)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+11 new symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep36 edge test block verifying exact `304` vs `305` right-edge cull boundary)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep36.md` (this file)

## Verification (Verified)

All four required checks passed on WSL (`Ubuntu-24.04`):
- `make modern-check`: **OK (140 files)**
- `make modern-test`: **ALL PASSED** (zero warnings with `-O2 -Wall -Wextra -Werror`)
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1793 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1793 symbols)

## Immediate Next Steps

- Ready for Claude review and hooking on `gemini/cprep36` (stacked on `gemini/cprep30` @ `27de4d0`).
- Candidate next rounds from `plan/decomp/09-cprep-queue.md`: `cprep29` (Duo 3: forms & deletion), `cprep31` (common virus families), `cprep32` (Soul Navi bosses), or `cprep37` (camera locks & scripted cameras).
