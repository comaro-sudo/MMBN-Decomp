# Stereo depth, PC prototype (3DS 3D-4, 2026-12-28)

The 3DS plan ([04-3ds.md](../../plan/emulation-layer/04-3ds.md), step 3D-4) says to prototype the depth classification on PC first. This is that prototype. It uses Gemini's cprep47 classifier `RomGbaSceneDepthClassify` (`decomp/src/modern/core_scene_depth_rom.c`), which reads only EWRAM: the MainSubsystem byte at `0x0200A7E0` and the DISPCNT/BGxCNT shadows at `0x0200B150`.

## What was added

- **`ports/common/stereo_depth.{h,c}`** (shared, built into PC and 3DS):
  - `stereo_layout(ewram, slider, max_px, &out)`: the scene, each BG's role and depth (0 screen .. 4 far), the depth per OAM priority, and the shift per eye in pixels. The shift is `round(depth × slider × max_px / 4)`; the left eye draws at `-shift`, the right eye at `+shift`.
  - `stereo_track`: keeps the last layout through up to 8 frames with every BG off in the same scene (map changes blank the screen for a frame), so the picture doesn't go flat for a frame.
  - `stereo_describe` and `stereo_changed`, for logs.
- **PC test options** (`ports/pc/src/main.c`, test mode only):
  - `--depth-log FILE`: one line each time the layout changes, `frame scene=... stereo=... bg=depth:role,... obj=...`.
  - `--poke16 F:ADDR=VAL`: writes a halfword before every frame from frame F on. With the DISPCNT shadow `0x0200B150` it shows one layer alone in a `--shot`. Debug only.
- The 3DS build lists the two new files and `decomp/include`. The 3DS port is still uncompiled (no devkitARM here), so nothing draws in stereo yet.

## Results on the gate's corpus runs

Inputs as in `mmbn-qa gate` (walk RS 3300 frames, battle BM 5500, forced RS 4000, the PET input RS 6000).

| Run | Scenes found, in order (first frame) | Layout changes | Frames held |
|---|---|---|---|
| walk RS | UNKNOWN (1), BOOT (13), CONTINUE (184), OVERWORLD (757) | 9 (5 with the tracker) | 2 |
| battle BM | ..., OVERWORLD (846), BATTLE (1616) | 7 | not run |
| forced RS | ..., OVERWORLD (757), BATTLE (803) | 6 | not run |
| PET RS | ..., OVERWORLD (757), then PET_SUBMENU and OVERWORLD six times each (1387, 2537, ...) | 26 | 0 |

**Scene detection is right** in every run: boot, title, overworld, battle and the PET submenu appear when the screen shows them.

**Some layer roles are wrong.** Each layer was shown alone (`--poke16` on DISPCNT) in a battle (forced RS, frame 1600: DISPCNT `7F60`, BG0-3CNT `1C08 1D03 1E02 1F08`) and in Lan's room (RS, frame 1400: `1740`, `3C08 3D83 3E82 3F8D`):

| Scene | Layer | What it shows | Classifier | Verdict |
|---|---|---|---|---|
| Battle | BG0 (prio 0) | enemy names | HUD, 0 | right |
| Battle | BG1 (prio 3) | the space backdrop | BACKDROP, 4 | right |
| Battle | BG2 (prio 2) | **the panels** (red and blue) | MID ("battle mid-effects"), 3 | role wrong: the panels are the floor the actors stand on |
| Battle | BG3 (prio 0) | **the Custom Screen** | HUD, 0 | right; `display-registers.md` §7.2 says BG3 = panels at depth 2, which is wrong |
| Overworld | BG0 (prio 0) | text box (empty here) | HUD, 0 | right |
| Overworld | BG1 (prio 3) | **the map: the room's floor and walls** | BACKDROP, 4 | wrong: it is the floor |
| Overworld | BG2 (prio 2) | **the parts in front**: bed frame, the top of the cushion | MID, 2 | wrong: it is a foreground overlay, nearer than the floor |
| Overworld | BG3 | off | OFF | right |

The overworld has no separate backdrop layer: behind the map is only the backdrop colour. Sprites (Lan, NPCs, the PET icon) are OBJ.

**Proposed depths** (sent to Gemini as cprep47b): overworld BG1 = floor (3), BG2 = foreground (1); battle BG2 = floor (3). The OBJ depths by priority also need checking against the sprites' real OAM priorities: in the room, Lan must sit between the floor (BG1) and the bed frame (BG2).

## Open

- cprep47b (Gemini): fix the roles above in the C and in §7.2, keyed on what each preset's layers hold rather than on the priority alone.
- The OAM priorities of the overworld and battle actors, to set `objDepth`.
- 3D-4 proper: per-layer rendering on the 3DS (mGBA's layer tags), after the port first compiles (G-3DS).
- The screenshots used here are game graphics: they stay in the local scratchpad and are not committed.

## After cprep47b (2026-12-28)

Gemini's cprep47b (`262f39c`) fixed the roles. The same runs (forced RS battle to frame 1700, RS Lan's room to frame 1450) with `--depth-log` now give:

| Scene | `--depth-log` line | Matches the proposal |
|---|---|---|
| Battle | `bg=0:HUD,4:BACKDROP,3:MID,0:HUD obj=0,1,2,3` | yes: BG2 (the panels) at the floor depth 3, BG3 (the Custom Screen) HUD 0 |
| Overworld | `bg=0:HUD,3:MID,1:FG,0:OFF obj=0,1,2,2` | yes: BG1 (the floor) 3, BG2 (the foreground) 1, Lan (OAM priority 2) at 2, between them |

The role label prints `MID` for the floor depth 3 (`MID_FLOOR`). Not yet checked by eye on a 3DS; that is the next step for row 3D-4 in [`plan/emulation-layer/04-3ds.md`](../../plan/emulation-layer/04-3ds.md).
