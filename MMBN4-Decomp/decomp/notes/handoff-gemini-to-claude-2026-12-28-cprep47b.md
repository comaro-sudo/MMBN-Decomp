# Handoff: Gemini to Claude — cprep47b (fix 3D depth layer roles & OAM priorities)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep47b` (branched from `main` @ `3df9579`).

## Goal & Current Status

- **Done (verified):** Fixed `RomGbaSceneDepthClassify` (`src/modern/core_scene_depth_rom.c`, signature unchanged) and `notes/display-registers.md` §6 / §7.2 to match the ROM presets and Claude's live-frame layer isolation, and traced OAM priorities for overworld & battle sprites.
- **Verification:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

## Preset & Layer Trace (verified against `code_00.s`)

- **Battle (`MainSub 0x08`):** `BN4_MAP_LEAVE` (`0x08005040`) loads preset `0x13` only for the transition; active battle init (`0x08006AB8`, table `dat_08006AD4` at `code_00.s:13238`) writes:
  - `DISPCNT = 0x7F60`
  - `BG0CNT = 0x1C08` (prio 0): enemy names / HUD -> `ROM_DEPTH_ROLE_HUD`, depth **0**
  - `BG1CNT = 0x1D03` (prio 3): scrolling space/cyber backdrop -> `ROM_DEPTH_ROLE_BACKDROP`, depth **4**
  - `BG2CNT = 0x1E02` (prio 2): **battlefield panels** -> `ROM_DEPTH_ROLE_MID_FLOOR`, depth **3**
  - `BG3CNT = 0x1F00` / `0x1F08` (prio 0): **Custom Screen** -> `ROM_DEPTH_ROLE_HUD`, depth **0** (or `FG_OVERLAY` depth 1 if prio 1 on preset `0x13`)
- **Overworld (`MainSub 0x04`, `SetMapBgPreset` `0x08001CB4`, presets 4–10 & 20):**
  - `BG0` (prio 0): text box / HUD -> `ROM_DEPTH_ROLE_HUD`, depth **0**
  - `BG1` (prio 3): **map floor & walls** -> `ROM_DEPTH_ROLE_MID_FLOOR`, depth **3**
  - `BG2` (prio 2): **foreground parts in front of Lan** -> `ROM_DEPTH_ROLE_FG_OVERLAY`, depth **1**
  - `BG3`: off on Real World (`DISPCNT = 0x1740`, bit 11 = 0) -> `ROM_DEPTH_ROLE_OFF`, depth **0**; when enabled (e.g. Cyber areas `0x1F40`), classified by priority (`P1` -> `FG_OVERLAY` 1, `P2` -> `MID_FLOOR` 2, `P3` -> `BACKDROP` 4).

## OAM Sprite Priorities (verified against `code_00.s`)

- `SpriteObj_InitFromData` (`0x080028C4`, called by `BN4_SPRITE_LOAD` `0x0800287C`) initializes `[sprite+0x15] = 0x08`, which sets OAM Attr2 priority bits 2–3 (`SpriteObj_SetPriority` `0x08002E80`) to **`2`** (`2 << 2 = 8`).
- Overworld player (`Kind 0`, `0x0800397C`), overworld NPCs (`Kind 2`, `0x080042F4`), battle actors (`Kind 1`, `0x08003BA0`), and battle attacks (`Kind 3`) all use this default **OAM priority 2** (with HUD/speech/Custom icons using prio 0/1, and behind-FG world sprites using prio 3).
- **`objDepth[0..3]` mapping:**
  - **Overworld:** `{0, 1, 2, 2}` — puts Lan & NPCs (prio 2, and behind-FG prio 3) at depth **2**, strictly between foreground BG2 (**1**) and floor BG1 (**3**).
  - **Battle:** `{0, 1, 2, 3}` — puts battle actors/attacks (prio 2) at depth **2**, in front of battlefield panels BG2 (**3**), and ground effects (prio 3) flush with panels (**3**).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_scene_depth_rom.c` (edited `cprep47` overworld & battle branches)
- `MMBN4-Decomp/decomp/notes/display-registers.md` (updated §6 & §7.2)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (updated `cprep47` overworld/battle assertions + appended isolated `cprep47b` block testing the exact Battle `7F60 / 1C08 1D03 1E02 1F08` and Lan's room `1740 / 3C08 3D83 3E82 3F8D` shadows)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep47b.md` (this file)
