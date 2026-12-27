# Handoff: Gemini to Claude — cprep37 (Scripted Cameras, Follow Modes, Locks & 240×160 Direct-Setter Table)

## Goal & Current Status

- **Branch:** `gemini/cprep37` (branched from `gemini/cprep31` @ `f3e6db7`, independent of cprep32/39).
- **Widescreen Chain Complete (cprep34 + 35 + 36 + 37):** Audited every camera follow mode, cutscene camera sub-VM opcode, map-script camera op, and direct camera/BG-scroll writer across `code_00.s`..`code_06.s`.

## Table of All Direct Camera Setters & 240×160 Constants (Widescreen Port Reference)

| Address (RS / BM) | Mechanism | What It Writes | 240×160 Constants? | C Status |
|---|---|---|---|---|
| `0x08025DA8` / `0x08025DAC` | `FieldCamInitBoundsAndPos` | `[cam+0x14..0x20]` bounds & `[cam+0x2C..0x40]` pos | **YES:** `widthTiles - 30` (`0x1E` = 240 px), `heightTiles - 20` (`0x14` = 160 px), `0xF0`/`0xA0` check | C (cprep34) |
| `0x08025EF8` / `0x08025EFC` | `FieldCamProjectOrthoClamp` (`dat_08025EB4[3]`) | Clamps `[cam+0x38/+0x3C/+0x40]` to `[cam+0x14..0x20]`, writes `[cam+4/+6]` | Uses bounds from `0x08025DA8` (no separate per-map lock table!) | C (cprep34) |
| `0x08025EC8` / `0x08025ECC` | `FieldCamProjectIso` (`dat_08025EB4[0,1,2,4]`) | Isometric `[cam+0x38..0x40]` → `[cam+4/+6]` | None (unclamped world-centered) | C (cprep34) |
| `0x08025F5C` / `0x08025F60` | `FieldCamFollowTarget` (`dat_08025E80[1]`) | Copies `[target+0..8]` → `[cam+0x2C..0x34]` | None (world space) | C (cprep34) |
| `0x08025FD4` / `0x08025FD8` | `Camera_SetPos` | Direct write `[cam+0x2C/+0x30/+0x34]` | None (world space) | **C (cprep37)** |
| `0x0802BE70` / `0x0802BE74` | Cutscene Cam Sub-VM op `0x00` (`cam_set`) | Direct write `(s16<<12)` to `[cam+0x2C/+0x30/+0x34]` (used by `BN4_CAM_SET_SCRIPTS` `0x0808D268` via Cutscene op `0x50`) | None (world space; scripts place camera centered on 240×160 view) | C (cprep9) |
| `0x0802BE9A` / `0x0802BE9E` | Cutscene Cam Sub-VM op `0x04` (linear pan) | Adds `(s16<<8)`/frame to `[cam+0x2C/+0x30/+0x34]` | None (world delta) | C (cprep9) |
| `0x0802BF44` / `0x0802BF48` | Cutscene Cam Sub-VM op `0x14` (smooth pan) | Eases `[cam+0x2C/+0x30/+0x34]` toward target via `0x0802BFA2` | None (world space) | C (cprep9) |
| `0x080260BC..0x08026122` / `+4` | `RomCameraApplyScroll*` | Writes `[render+0x10..0x1A]` BG0/1/2 scroll shadows from `[cam+4/+6]` | Masks `& 0xFF` (32×32 GBA tilemap wrap) | C (cprep2) |
| `0x08002684` / same | `SetupCenteredWindowBox_A` | Writes `[render+0x14..0x1A]` BG scroll & GBA WIN0H/WIN0V directly | **YES:** `0x78` (120), `0x50` (80), `0xF0` (240), `0xA0` (160) | C (`core_hblank_rom.c`) |
| `0x080A4060` / `0x080A40C8` | Sub-scene pan helper (`code_06.s`, non-field) | Linearly interpolates object `[r5+0xC/+0x10]` via `svc #6` (`Div`) | None | Surveyed |

## Answers to Open Issues & Steps

1. **7 External Opcodes of `RomGbaCutsceneCamSubVmStep` (`0x0802BE0C`, BM +4):**
   - `0x20` (`0x0802C00E` `TileAnim_Start`), `0x24` (`0x0802C024` `TileAnim_Stop`), and `0x2C` (`0x0802C05A` `ScreenFade_IsFinished`): **folded into direct EWRAM fallbacks** in `RomGbaCutsceneCamSubVmStep`!
   - `0x40` (`0x0802C0D6` `CameraSetFollow`): already direct EWRAM in cprep9.
   - `0x28` (`0x0802C03A` `ScreenFade_Start`): keeps callback (needs ROM fade descriptor table).
   - `0x18` (`0x0802BFD6` `OpenCustomDialogue`), `0x38` (`0x0802C0A0` `SoundQueue_MPlayFadeOut`), `0x3C` (`0x0802C0C0` `BN4_PLAY_MUSIC`): stay callbacks (dialogue/sound).
2. **Follow Modes (`dat_08025E80`):** Only 2 modes exist — Mode 0 (`FieldCamFollowNoop`) and Mode 1 (`FieldCamFollowTarget`), both already in C; dispatcher `RomGbaCameraFollowDispatch` added.
3. **Map-Script Camera Ops & `BN4_CAM_SET_SCRIPTS`:** Map-script VM (`0x0802A8D0..0x0802B100`) has **no** direct camera ops; scripted cameras are driven by Cutscene VM op `0x50` (`0x0802CDB8`) launching `0x0802BE0C` (including `BN4_CAM_SET_SCRIPTS` `0x0808D268`, called at `code_05.s:35142`).
4. **Edge Locks:** No separate per-map lock table exists; all map-edge clamping goes through `FieldCamInitBoundsAndPos` (`0x08025DA8`) + `FieldCamProjectOrthoClamp` (`0x08025EF8`, projection mode 3).

## Ported Functions (8 New Functions + 3 Folded Cam Sub-VM Opcodes)

- `core_camera_scroll_rom.c`: `RomGbaCameraSetPos` (`0x08025FD4` / BM `0x08025FD8`), `RomGbaCameraFollowDispatch` (`0x08025E40` part), `RomGbaCameraProjectAndClampDispatch` (`0x08025EA0` / BM `0x08025EA4`).
- `core_cutscene_vm_rom.c`: `RomGbaTileAnimClearAll` (`0x08002028`), `RomGbaTileAnimStart` (`0x08002048`), `RomGbaTileAnimStop` (`0x08002098`), `RomGbaTileAnimIsActive` (`0x080020B0`), `RomGbaScreenFadeIsBusyCh0` (`0x08005B7C`), plus direct EWRAM fallbacks for ops `0x20`/`0x24`/`0x2C` in `RomGbaCutsceneCamSubVmStep`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_camera_scroll_rom.c` (+3 functions)
- `MMBN4-Decomp/decomp/src/modern/core_cutscene_vm_rom.c` (+5 functions + 3 folded opcodes)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep37 */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep37` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep37 */` test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep37.md` (this file)

## Verification (Verified)

All four required checks passed on WSL (`Ubuntu-24.04`):
- `make modern-check`: **OK (141 files)**
- `make modern-test`: **ALL PASSED** (zero warnings with `-O2 -Wall -Wextra -Werror`)
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1847 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1847 symbols)
