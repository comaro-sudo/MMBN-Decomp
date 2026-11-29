# `code_06` opaque blocks: what they are

Claude agent (task 6, batch 6), 2026-11-29. **V** = verified in the code or ROM (addresses given; RS US ROM `bn4_rs_us.gba`, asm read from HEAD). **T** = tentative.
RS addresses throughout; BM is +0xC in this segment (`SEG_BM_DELTA`). I did not run the emulator; everything is from the asm and the ROM bytes. No ROM bytes are committed here.

| Block | Size | What it is | Status |
|---|---|---|---|
| `0x080AFE34` | 826 B | 23 follower-sprite "paths", 59 records of 14 bytes, indexed by the pointer table `dat_080AFDC8` | layout V, meaning T |
| `0x080A45B6` | 534 B | records 0-16 of the net-cluster parameter table `dat_080A45AC` (17 x 32 B) minus its first 10 bytes | layout V, meaning T |
| `0x080A2564` | 504 B | random spawn-position sets: 32 `(x,y)` s16 pairs per set, 4 sets | layout and reader V, meaning T |
| `0x080A3DCC` | 400 B | 8 movement-bytecode scripts of a roaming screen sprite | opcode set V, meaning T |

Decoder mistakes found on the way (HEAD asm):
- The `anim_frame` lines at `0x080A2538` are `{key, ptr}`; at `0x080A3DA8` and the other lists of `dat_080A3D68` they are `{ptr, weight}` (fields swapped vs. the macro's `val, src`).
- The `csc_*` "scripts" at `0x080A255C` and `0x080A45AC` are data (the first bytes of the tables below), not cutscene bytecode.
- `dat_080A3D68` has 4 entries, not 5 (the decoder counted the first pointer of the list after it).

---

## 1. `0x080AFE34`, 826 B: follower-sprite path table (entries 0-22 of `dat_080AFDC8`)

**Reader (V).** `sub_080B0350` (`code_07`): `r7 = dat_080AFDC8[r4]`, spawns an ObjectKind5 of kind `0x0C`, stores the path pointer in `[obj+0x64]`; `[obj+0x68]` = the parent object (word at `0x0200AA88`); the new object goes to `0x0200AA84` and `0x0200AAB4`. Called from `sub_0809F2FC` (`code_06`, next to `sub_080AFD8A`, `sub_080B070C`, `sub_080B0AFC`). `r4` is the caller's register (path number 0-26); I did not trace where it is set.

`dat_080AFDC8` has 27 entries (`0x080AFDC8..0x080AFE34`). The 826 B block holds entries 0-22 and ends exactly at `0x080B016E`, the start of entry 23 (entries 23-26 are `0x080B016E`, `0x080B017C`, `0x080B018A`, `0x080B01C2`, in the following blocks, same format).

**Layout (V).** A path is a list of **14-byte records (7 x s16)**; its length is the gap to the next pointer (every gap is a multiple of 14; 59 records in the block). The follower object's code (`code_07` `0x080B026C`-`0x080B0334`) reads:

| Offset | Field | Used by |
|---|---|---|
| +0, +2 | `dx`, `dy` (added `<<16` to the follower's x, y) | `sub_080B02A4`: when the parent's state is `0x10`, `[obj+0x64]` first advances by 14, then this move is applied |
| +4, +6 | `dx`, `dy` | `sub_080B02FA`: parent state 4 |
| +8 | turn (s16, added to facing `[obj+0x10]`, `& 7`) | both of the above |
| +0xA, +0xC | `ox`, `oy` (s16) | `sub_080B026C`: follower position = parent `[+0x34/0x38]` + (`ox`,`oy`) `<<16`; z `[+0x3C]` and facing copied from the parent |

Fields +0..+8 over the 59 records (V, counted from the ROM): `0,0,0,0,1` x18, `0,0,0,0,0` x16, and 25 records with small moves such as `-3,-3,-4,-3,1` x3, `2,4,3,4,1` x3, `3,3,3,2,-1` x3, `2,-3,3,-3,-1` x2, `-2,-4,-3,-3,-1` x2 (turn is -1, 0 or 1).

`(ox, oy)` per record, always one of `(0,12) (0,-12) (12,0) (-12,0)`, i.e. one 12-unit step:

| # | addr | steps |
|---|---|---|
| 0 | `AFE34` | (0,12) (-12,0) |
| 1 | `AFE50` | (-12,0) |
| 2 | `AFE5E` | (-12,0) |
| 3 | `AFE6C` | (-12,0) (0,-12) (0,-12) (0,-12) |
| 4 | `AFEA4` | (0,12) |
| 5 | `AFEB2` | (0,12) (-12,0) (0,12) |
| 6 | `AFEDC` | (0,12) |
| 7 | `AFEEA` | (0,12) (12,0) (0,-12) x3 |
| 8 | `AFF30` | (0,-12) x3 |
| 9 | `AFF5A` | (0,-12) (12,0) (0,12) |
| 10 | `AFF84` | (0,-12) (12,0) (0,12) |
| 11 | `AFFAE` | (0,12) (-12,0) |
| 12 | `AFFCA` | (-12,0) (0,12) (-12,0) |
| 13 | `AFFF4` | (0,12) (-12,0) |
| 14 | `B0010` | (-12,0) (0,-12) x3 |
| 15 | `B0048` | (0,12) (-12,0) (0,12) |
| 16 | `B0072` | (-12,0) (0,12) |
| 17 | `B008E` | (0,12) |
| 18 | `B009C` | (0,12) |
| 19 | `B00AA` | (0,12) (12,0) (0,-12) (12,0) (0,12) |
| 20 | `B00F0` | (0,-12) (12,0) (0,12) |
| 21 | `B011A` | (0,12) (-12,0) (0,-12) (12,0) (0,12) |
| 22 | `B0160` | (0,12) |

**Meaning (T).** A small sprite that trails a parent object (the object in `0x0200AA88`), one grid step at a time along a short route, moving when the parent changes state (states 4 and `0x10`). It is a follower/shadow attached to a story object spawned by the cutscene native `sub_0809F2FC` (which starts with `ClearEventFlagHL(1,0x40)`; `sub_080B0336` tests the same flag). The scene is not identified.

**Proposed macro (`data_macros.inc`):**
```
@ one follower step record, 14 bytes
.macro follower_step dx0, dy0, dx4, dy6, turn, ox, oy
    .2byte \dx0, \dy0, \dx4, \dy6, \turn, \ox, \oy
.endm
```
Symbols: `BN4_FOLLOWER_PATHS` (`dat_080AFDC8`, 27 pointers), `BN4_FOLLOWER_PATH_00..26`.

---

## 2. `0x080A45B6`, 534 B: net-cluster event parameter table

Already described in `docs/re/map-event-points.md` ("`dat_080A45AC` + `0x20 * group`, 17 records"). The decoder cut the first 10 bytes off as a fake `csc_ptr2 0x2E,0x01071D74,0x00FFFF00` at `0x080A45AC..0x080A45B6`; those are bytes +0..+9 of record 0. So the table is 17 x 0x20 = **0x220 = 544 B from `0x080A45AC`** (to `0x080A47CC`, the speeds table). Correction to `map-event-points.md`: it says `0x216`; that is only the incrom after the 10-byte stub.

**Reader (V).** `sub_080A4CEE`: `r7 = 0x080A45AC + 0x20 * [r5+4]` (group 0-16), then the 14-state machine `dat_080A4D10`.

**Record layout (V for use, T for names):**

| Offset | Size | Use |
|---|---|---|
| +0 | u8 | `0x2E`, or `0x2D` in records 4, 5, 8, 10, 16. **Not read** by any code I traced (T: padding) |
| +1 | u8 | `sub_080A4D50` calls `sub_080A6D7C([r7+1])` at start (stores it at byte `+2` of a state struct and sets flag pair `0x11/0x7A`); `sub_080A5082` calls `sub_080A6D8C([r7+1])`. Values `0x74` / `0x73` (T: a player pose or animation id) |
| +2 | u8 | `sub_080A4F96` calls `sub_080A6D8C([r7+2])` (values `0x1D`, `0x1A`) |
| +3 | u8 | `sub_080A50A0` calls `sub_080A6D7C([r7+3])` and `sub_080A6ED2([r7+3])` (values `0x07`, `0x01`) |
| +4 | u8 | 3rd argument of `BN4_MENU_SPRITE_SPAWN(0x3E, 0, r2)` at start (0 or 1) |
| +5 | u8 | row of `dat_080A47CC` for the gauge speed: `halfword[row*8 + 2*(RNG&3)]` into `[r5+0xA]` (0 or 1) |
| +6, +7 | `FF FF` | unused (T) |
| +8, +0xC, +0x10 | s32 x3 | 16.16 triple to `sub_08025FD4`: stored at `[[sl+0xC]+0x2C..0x34]` (T: camera position) |
| +0x14, +0x18, +0x1C | s32 x3 | 16.16 triple to `sub_080A6DB4`: the player object's new position (the old one is saved to `+0x30..0x38`) (T) |

Pattern (V, from the ROM): z is `4.0` for all records except groups 9-11 (`z = 68` for the camera, `64` for the player, matching the `z = 64` clusters of Park Area 2). The player y is always camera y + 14; the player x equals the camera x in the `0x2E` records and is camera x - 14 in the `0x2D` records (4, 5, 8, 10, 16).

Camera (x, y) per group, in map units: g0 (156,228) g1 (156,32) g2 (-128,-76) g3 (-128,-212) g4 (-200,308) g5 (40,212) g6 (-132,128) g7 (-132,-64) g8 (-56,-270) g9 (-68,-120) g10 (40,-270) g11 (-98,160) g12 (350,-136) g13 (-320,64) g14 (294,120) g15 (390,24) g16 (344,-244). They sit beside the point clusters of the same group number in `dat_080A48B8..4AF0` (V arithmetic; "camera" is T).

**Proposed macro:**
```
.macro net_cluster_param tag, pose0, pose_ok, pose_end, sprite_arg, speed_row, cam_x, cam_y, cam_z, pl_x, pl_y, pl_z
    .byte \tag, \pose0, \pose_ok, \pose_end, \sprite_arg, \speed_row, 0xFF, 0xFF
    .4byte (\cam_x)<<16, (\cam_y)<<16, (\cam_z)<<16, (\pl_x)<<16, (\pl_y)<<16, (\pl_z)<<16
.endm
```
17 lines, symbol `BN4_NET_CLUSTER_PARAMS` (already proposed). The shift must be written as `(x)<<16` with signed numbers; check it assembles identically for the negative values (the ROM holds e.g. `-8388608 = -128<<16`).

---

## 3. `0x080A2564`, 504 B: random spawn-position sets

**Reader (V).** `sub_080A2B04` (`0x080A2B04`), called at the end of `sub_080A2A6E`'s state code (`code_06` line 17758):
1. Only if bit `0x10` of the halfword `[[sl+0x24]] & 0x1F` is set.
2. `sub_080A2B4E` looks up `key = ldrh [[sl+0x40]+4]` (byte 4 = map group, byte 5 = map number, so key = group | number<<8) in `dat_080A2538`: entries `{u32 key, u32 ptr}`, ended by a zero key; returns the ptr, or 0 (no spawn).
3. Fills a `0x20`-byte buffer with `0x20` (`sub_080009BC`, called ByteFill) and calls `WeightedRandomIndex(buf, 0x20)` (`sub_08000CA0`): a uniform pick among 32 (T: assumes ByteFill(dst, count, value)).
4. `entry = ptr + 4*index`; `ObjectKind5_Spawn(0x30, x<<16, y<<16, 0, 0)` with `x = s16[entry]`, `y = s16[entry+2]`.

**Layout (V).** `dat_080A2538` keys `0x0082`, `0x0182`, `0x0282`, `0x0382` (group `0x82`, numbers 0-3) point to `0x080A255C`, `0x080A25DC`, `0x080A265C`, `0x080A26DC`. Each is **32 pairs `(x s16, y s16)` = 0x80 B**; four sets = `0x080A255C..0x080A275C`. The first 8 bytes of set 0 were mis-decoded as `csc_b2_ptr 0x48,0,0x7A,0x68000E01; csc_end_alt`: they are the pairs `(0x48,0x17A)` and `(0x0E,0x168)`. The opaque block is the remaining 0x78 B of set 0 plus sets 1-3 (0x78 + 3 x 0x80 = 0x1F8).

All values are even; x about -0x176..+0x1D4, y about -0x180..+0x17A (world units, T). Meaning (T): candidate spots for a random object (kind `0x30`) on four maps of group `0x82`; which place that is, and what object `0x30` is, are open (see below).

**Proposed macros:**
```
.macro spawn_spot x, y
    .2byte \x, \y
.endm
.macro spawn_spot_map key, ptr
    .4byte \key, \ptr
.endm
```
Symbols `BN4_SPAWN_SPOT_MAPS` (`dat_080A2538`) and `BN4_SPAWN_SPOTS_82_00..03`.

---

## 4. `0x080A3DCC`, 400 B: roaming-sprite movement scripts

**Reader (V)**, `code_06` `0x080A3F5C-0x080A41C8`:
- `dat_080A3D68` (4 entries) = four **script sets**, each a list of `{ptr, weight}` ended by `{0,0}`: set 0 `0x080A3D78` -> `{3DD8, 0x20}`; set 1 `0x080A3D88` -> `{3E10, 0x20}`; set 2 `0x080A3D98` -> `{3E3C, 0x20}`; set 3 `0x080A3DA8` -> five scripts `3E4A, 3E82, 3EB2, 3EF2, 3F1A`, all weight `0x20`.
- `sub_080A3FA8` picks set 3 (`[state+8] = 3`) and a script by weight (`WeightedRandomIndex`, stored in `[state+9]`); `sub_080A3FE8(n)` picks set `n`, script 0. State struct: `0x02000870`.
- `sub_080A3FF8` is the **interpreter**: `r4 = script ptr + [state+6]`; loops `handler = dat_080A402C[u16 [r4]]` (the opcode is a byte offset into a 7-entry table). A handler returns 0 = next command, 1 = stay (waiting), 2 = yield, 3 = script finished.

**Opcodes (V, `0x080A4048-0x080A41A0`):**

| Op | Size | Args | Effect |
|---|---|---|---|
| `0x00` | 6 | x, y (s16) | set position `(x,y)` as 16.16 in `[state+0xC]`, `[state+0x10]` |
| `0x04` | 8 | x, y, frames | linear glide to `(x,y)` in `frames` (per-frame step by `svc 6`, divide) |
| `0x08` | 6 | n, frames | glide to entity `n`: `0x02006140 + 0xD8*n + 0xA0` (x halfword `+0xC`, y byte `+0xE` minus 14) |
| `0x0C` | 2 | | end: `[state+0xB] = 0`, `[state+2] = 1`, returns 3 |
| `0x10` | 2 | | `[state+0xB] = 1`; once, `[state+2] = RNG & 1`; yields 2 (stays here) |
| `0x14` | 4 | frames | wait |
| `0x18` | 2 | | `[state+2] = 2`, advance, yield |

**The 400 B block (V).** It begins with the last 4 bytes of the `{3F1A, 0x20}` entry's weight, the 8-byte `{0,0}` terminator and 4 bytes of the first script's lead-in, then eight scripts. Fully decoded (each parses cleanly and ends at the next script's address):

| addr | script |
|---|---|
| `3DD8` | set (0,0); glide (16,16)/16, (224,16)/32, (16,48)/8, (120,144)/48, (224,96)/16, (120,72)/8; end |
| `3E10` | set (240,16); chase 5/4, wait 8, chase 3/4, wait 8, chase 2/4, wait 8, chase 4/4; end |
| `3E3C` | set (240,16); chase 1/16; idle |
| `3E4A` | set (-32,-32); glide (16,16)/16, (224,16)/32, (224,144)/16, (16,144)/32, (16,32)/16, (120,72)/8; idle |
| `3E82` | set (240,144); glide (16,144)/24, (120,16)/24, (208,128)/24, (32,128)/24, (120,72)/8; idle |
| `3EB2` | set (240,-32); glide (120,192)/16, (32,-32)/16, (272,32)/16, (272,192)/16, (-32,192)/16, (-32,72)/16, (120,72)/8; idle |
| `3EF2` | set (-32,160); glide (208,144)/16, (16,72)/16, (192,32)/16, (120,72)/8; idle |
| `3F1A` | set (144,-32); glide (144,192)/16, (-32,192)/16, (-32,32)/16, (272,32)/16, (272,104)/16, (88,104)/16, (88,-32)/16; face2; end |

(Block ends at `0x080A3F5C`.)

**Meaning (T).** Coordinates span the GBA screen (0..240 x 0..160, with -32/272/192 just off-screen), and the sprite is `BN4_MENU_SPRITE_SPAWN(0x38, 0, 0)`: a screen-space sprite that flies around, with off-screen entries and exits, and "chase entity n" targets (sets 0-2 fixed, set 3 a random pick of 5 routes). Its update `sub_080A41C8` runs while event flags `0x0B/0x84` is set and `0x0B/0x85` clear (`sub_080A4270`) and starts cutscene `dat_0809C058` after a yield 2 (`sub_080A42F6`). The scene is not identified.

**Proposed macros:**
```
.macro rm_set x, y
    .2byte 0x00, \x, \y
.endm
.macro rm_glide x, y, frames
    .2byte 0x04, \x, \y, \frames
.endm
.macro rm_chase n, frames
    .2byte 0x08, \n, \frames
.endm
.macro rm_end
    .2byte 0x0C
.endm
.macro rm_idle
    .2byte 0x10
.endm
.macro rm_wait frames
    .2byte 0x14, \frames
.endm
.macro rm_face2
    .2byte 0x18
.endm
.macro rm_pick ptr, weight
    .4byte \ptr, \weight
.endm
```
Symbols: `BN4_ROAM_SETS` (`dat_080A3D68`), `BN4_ROAM_SET_0..3`, `BN4_ROAM_SCRIPT_0..7`, `RoamScript_Run` (`sub_080A3FF8`), `BN4_ROAM_OPS` (`dat_080A402C`).

---

## Open questions

1. Block 1: which cutscene runs `sub_0809F2FC` and where `r4` (the path number) is set; what the parent object in `0x0200AA88` is.
2. Block 3: which maps are group `0x82`, numbers 0-3 (read `place=` on the PC port), and what object kind `0x30` is.
3. Block 4: which scene shows menu sprite `0x38` (flags `0x0B/0x84`, `0x0B/0x85`; cutscene `dat_0809C058`).
4. Block 2: meaning of record bytes +0, +2, +3 (names guessed from the call sites).
5. Splitting the opaque `incrom`s into these macros needs a decoder change in `decomp/` (Gemini's area); the tables above give the exact boundaries.
