# Plan: a 16:9 field in the ports (R6)

Design only (2026-12-27, agent S7); nothing is built or run yet. Sources: Gemini's cprep34-37 (branches `gemini/cprep34`..`37`, not on main yet), `decomp/asm/`, the US ROMs and `ports/`. **V** = read in the asm or ROM bytes; **T** = tentative.

## 1. The design in short

- **The game stays 240×160.** mGBA draws the centre exactly as today. The port draws only the **margin ring** around it, from the game's own RAM and VRAM.
- **Map margins are drawn host-side from the decompressed map**, not by widening the game's streaming or tilemap.
- **One ROM change: the object cull's bounds**, written by the port into its loaded ROM image. No `patch/` change, no new `.bps`.
- **Battle, menus and anything unrecognised: 240×160 with borders.**

### View sizes

| Port | View | Margins (x, y) | Scale |
|---|---|---|---|
| PC, Wii U | **384×216** (exactly 16:9) | 72, 28 | ×5 = 1920×1080 |
| 3DS top screen | **400×224** (8 px bars) | 80, 32 | 1:1 |

Not 424×240 or 400×240: OBJ Y is 8 bits (mod 256), so a 240-tall view can't tell a sprite above the screen from one below it (§4). The compositor takes the size as a parameter, so this can be revisited.

## 2. Why not the other ways

| Way | Why not |
|---|---|
| Widen mGBA's renderer | 240 is built into its line buffers and windows (`GBA_VIDEO_HORIZONTAL_PIXELS`, `ext/mgba`) **V**. It would still need the game to stream more tiles |
| Widen the streaming | The game writes a 32×32 (256×256 px) wrapping shadow tilemap: at `tileX-15..+16`, `tileY-10..` (`0x080263A2`-`0x0802650C`, `code_02.s:11324` on) **V**. A wider view needs 64×64 BGs, four screenblocks per layer in VRAM the game already uses, and new C for every streamer |
| `patch/` widescreen builds | Two versions × each view size to build and ship; all the changes needed are eight halfwords the port can write itself |
| HLE hooks | The cull runs from IWRAM; `emu_hle_add` takes ROM addresses only (`emu_mgba.c`) **V**. Hooks must also stay byte-identical for `--diff` |

## 3. Per constant

| Constant | Where | Decision |
|---|---|---|
| Streaming ±15 / ±10 tiles | `0x080262B4`-`0x0802650C` (cprep35) | **Unchanged.** The host reads the map itself (§5) |
| Object cull X `[sl-64, sl+305)` | IWRAM `0x03005DC0`, from ROM `0x08212CC0` **V** | **Port ROM write** |
| Object cull Y `[-32, 193)` | same | **Port ROM write** |
| Camera clamp `w-30` / `h-20` | `FieldCamInitBoundsAndPos` `0x08025DA8` | **Unchanged.** It doesn't apply to normal maps (below) |
| Menu sprite cull `[-64, 305)×[-32, 193)` | `0x080540BC` | Unchanged: menus stay 240 wide. **T:** no field object uses this pool |
| `WorldToScreen_Ortho` / `_Iso` cull `[-32, 272)×[-32, 224)` | `0x08003578` / `0x080035E0` | Unchanged for now. **T:** check their callers if something in a margin is missing |
| Window box centre 120, 80 | `0x08002684` | Unchanged: it uses GBA windows, so margins go black while a window is on |
| Text centring 240×160 | `0x0805064C` | Unchanged: dialogue stays in the centre |

### The cull writes

Halfwords, identical in RS and BM **V**. The IWRAM address is ROM − `0x0520CF00`, so the option can also be switched mid-game by writing both.

| ROM address (sub-OAM path, single-point path) | Vanilla | 384×216 | 400×224 |
|---|---|---|---|
| `0x08212D4E`, `0x08212D8A`: `subs r0,#64` | `3840` | `subs r0,#136` | `subs r0,#144` |
| `0x08212D58`, `0x08212D94`: `adds r0,#65` (after `+240`) | `3041` | `adds r0,#137` | `adds r0,#145` |
| `0x08212D6C`, `0x08212D9A`: `movs r0,#32` (then negated) | `2020` | `movs r0,#64` | `movs r0,#64` |
| `0x08212D76`, `0x08212DA4`: `adds r0,#33` (after `160`) | `3021` | `adds r0,#32` | `adds r0,#32` |

- The Y range is `[-64, 192)`, exactly 256 wide, so `y8 >= 192` always means `y8 - 256`. It also keeps a 64 px piece from wrapping into the top of the centre picture.
- A 64 px piece more than 64 px above the screen is dropped, although its lower edge could reach the top margin. Smaller pieces are complete.
- The backend needs an `emu_poke_rom16` (it already calls `rawWrite16` in `emu_hle_add`). `emu_write16` goes over the bus, which ignores ROM writes.

**Correction to cprep36:** `sl` in the X bounds is the byte at `0x0200A3C8`, loaded at `0x08212CCA` and `0x08212CEA` **V**. It is the mirror (flip) flag the projection also uses (`ORTHO_FLIP_ADDR` in `ports/common/hle/camera_col.c`), not a camera offset: 0 or 1.

### The camera clamp

`FieldCamInitBoundsAndPos` picks the projection mode from a byte per map (`dat_0802914C` / `dat_08029164`, `code_02.s:15845`) **V**. Real-world groups use mode 0, Cyberworld groups 4, 8 or 16. All are isometric, `dat_08025EB4` sends them to the unclamped `0x08025EC8`, and only mode 12 clamps (`0x08025EF8`). Mode 12 is chosen only for group `>= 0xF0`.

So field maps have **no edge clamp**: the camera follows MegaMan and the GBA already shows the void past a map's edge. A wider view just shows more of it.

## 4. Sprites in the margins

With the wider cull, the game puts margin sprites in OAM. mGBA ignores what is outside 240×160; the compositor draws it.

- **X** (9 bits): `x9 >= 512 - (Mx + 64)` means `x9 - 512`. The range needed, `(-Mx-64, 240+Mx)`, is 448 (PC) or 464 (3DS) wide, so it fits.
- **Y** (8 bits): `y8 >= 192` means `y8 - 256` (§3).
- Unused entries are disabled (attr0 `0x0200`, `OamClearBuffer`) **V**. Objects parked just off screen by coordinates would become visible: **T**, look for them in step 5.
- Affine double-size 128 px sprites can be ambiguous at the far edges: **T**, accept.
- More OAM entries means more OBJ cycles per line and more of the 128 slots. A busy map could drop a sprite in the centre: **T**, test 4 below.

## 5. The compositor

New `ports/common/ws_compose.c`, shared by the three ports. Input: the `Emu`. Output: a W×H XBGR8888 frame with mGBA's 240×160 copied into the middle.

**Map layers.** State at `0x0200D8E0` (cprep35; `code_02.s:11317`) **V**:

- `+0` width, `+1` height (tiles); the data is at `0x02014000`, header `+4` and `+8` = the two layers' offsets, `u16` tilemap entries, `width * 2` bytes a row.
- With `camX = s16 [cam+4]`, `camY = s16 [cam+6]` (`cam = [[0x02009E70]+0xC]`), GBA screen pixel `(x, y)` is map pixel `(x + camX - 120 + 4*width, y + camY - 80 + 4*height)` **V** (from the streamers' `tile - 15 + width/2`, `tile - 10 + height/2`).
- Outside the map: transparent.
- Tiles come from VRAM (the whole tileset is decompressed there, `0x080261BA`) and palettes from PRAM, so tile animations and palette fades follow by themselves.

So **no more columns are streamed** and the 32×32 tilemap stays as it is. The wider view needs 49-51 columns and 28-29 rows, all read from the map buffer.

**Per BG** (match each BG's screenblock in `BGxCNT` with where the shadow tilemaps go; scroll modes differ by area, `dat_080260A8`):

| Layer | In the margins |
|---|---|
| Map layer | from the map buffer |
| Fixed or parallax background | repeat its 256 px tilemap |
| UI / text | nothing |

**Also copy:** backdrop colour, BG priority, BG/OBJ blending and brightness (`BLDCNT`, `BLDALPHA`, `BLDY`). Scroll and `BLDY` registers are write-only on the bus, so read the game's shadows (`[[0x02009E70]+8] + 0x10`) or add a raw IO accessor to the backend.

**When to draw margins.** All of:

1. The main mode byte `[[0x02009E70]]` is the field's (**T:** probably 4, `sub_08004B90`; 8 is battle **V**).
2. Video mode 0, no window enabled, no mosaic.
3. **Self-check:** the compositor's own render of the centre matches mGBA's frame (sample every few pixels). This catches submenus, raster effects and anything else not modelled.

Otherwise the margins are black. That is the safe default.

**Frame timing (T):** after `emu_run_frame`, OAM, VRAM and the camera may already be one frame ahead of the picture. The self-check shows it (a mismatch only while scrolling); if so, latch the previous frame's camera (`[cam+8]`, `[cam+0xA]`) or snapshot OAM before the frame.

### Where it plugs in

| Port | Today | Change |
|---|---|---|
| PC | `SDL_UpdateTexture(screen, …, emu_video(emu), …)` (`pc/src/main.c:865`), layout near line 436 | composed buffer, texture and window sized W×H; `lcd_correct` over W×H |
| 3DS | `blit_top_fb` centres 240×160 in 400×240 (`3ds/src/main.c:79`) | 400×224 |
| Wii U | `wiiu/src/main.c`, TV texture | 384×216, ×5 or ×3.33 |

Setup option **Widescreen field: off / on**, default off. `--test` and `--diff` runs leave it off.

## 6. Edges, cutscenes, battle

- **Map edges:** the void and the background, as on the GBA (§3).
- **Cutscenes:** scripted cameras only move `[cam+0x2C..0x34]` (below), so margins follow. The risk is content: actors waiting off screen, walk-ins that start in view, props that appear. These need playing through, with a per-map or per-flag "no margins" list if something looks wrong.
- **Battle:** stays 240×160 with borders. The panel field, HUD and Custom screen are built for that width; a wider battle would be new art and layout.
- **Menus, shops, title, map screens:** borders.

### Scripted cameras (cprep37)

Every direct setter Gemini found, and whether it matters here:

| Address (RS) | What | 240×160 constants | Widescreen |
|---|---|---|---|
| `0x08025DA8` | init bounds and position | `-30`, `-20` tiles; `0xF0`/`0xA0` test on the group | unchanged (§3) |
| `0x08025EF8` | ortho clamp | uses those bounds; no separate per-map lock table | mode 12 only |
| `0x08025EC8` | iso projection | none | none |
| `0x08025F5C` | follow target | none | none |
| `0x08025FD4` | `Camera_SetPos` | none | none |
| `0x0802BE70` / `BE9A` / `BF44` | cutscene camera set, linear pan, eased pan | none (world space; scripts were framed for 240×160) | check scenes |
| `0x080260BC`-`0x08026122` | BG scroll shadows | `& 0xFF` (tilemap wrap) | compositor uses `[cam+4/6]` unmasked |
| `0x08002684` | centred window box | 120, 80, 240, 160 | windows on: borders |
| `0x080A4060` | sub-scene pan (not field) | none | none |

## 7. Steps

1. **Probe** (PC, `--test`): log the mode byte, `DISPCNT`, `BGxCNT`, the scroll shadows and map size in real-world, Cyberworld, dialogue, PET menu, shop, cutscene and battle. *Test:* the log settles the **T** items about mode and layers.
2. **Compositor at 240×160** (margins 0). *Test 1:* on recorded states of those scenes, its frame equals mGBA's pixel for pixel on field frames, and the gate says no on the others. Include walking in all four directions (timing).
3. **Margins for BGs only**, at 384×216. *Test 2:* for a pixel column, the margin now equals what the centre shows after walking there (same world pixel, tile animation aside). Screenshots for the owner.
4. **ROM cull writes** plus `emu_poke_rom16`. *Test 3:* the eight original halfwords match before writing, in RS and BM, else the option stays off. *Test 4:* the same input script with and without the writes gives identical 240×160 frames and identical EWRAM except OAM and each sprite's `+3` / `+0x28`. A difference elsewhere means game logic reads visibility: find it before going on. CPU timing differs, so RNG frame counts may too.
5. **Margin sprites.** *Test 5:* an NPC walking off the side stays drawn to the margin's edge, with no pop-in or ghost in the centre; busy maps (Net areas, DenDome) for dropped sprites.
6. **PC option and Setup entry.** *Test:* smoke `-k hle` and `--diff` unchanged with it off.
7. **Playthrough check of cutscenes** with it on (owner or scripted states); add the "no margins" list.
8. **3DS and Wii U**, with a CPU benchmark: the margin ring is 1.2-1.3 GBA frames of extra pixels (44,544 at 384×216, 51,200 at 400×224), plus the self-check.

Rough size: M (steps 1-6), then testing.

## 8. Open questions

**Owner:**
- Are 384×216 (PC, Wii U) and 400×224 (3DS) acceptable instead of 424×240 / 400×240?
- Is black-bordered battle and menus acceptable?

**Technical (T), settled by steps 1-5:** the field's mode byte and which BG holds what; frame timing; whether game logic reads the sprite visibility bits; OBJ limits; objects hidden just off screen; overworld HUD sprites sliding in from off screen; whether the IWRAM OAM builder clips again after the cull (not read).
