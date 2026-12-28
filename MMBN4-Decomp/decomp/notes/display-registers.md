# MMBN4 Display Register Shadows, Commit & HBlank Effects (cprep44)

Reference for cprep45–47 (New 3DS Stereo 3D depth pipeline). All `code_00.s` addresses are RS == BM.

## 1. Single Shadow Block Architecture (Open Issue 1)
- **One global shadow block, never swapped per scene.** `InitToolkit` (`0x080060CC`) initializes `sl = 0x02009E70` from `dat_080060E8`.
- **Zero dirty flags:** `Render_CommitRegisters` (`0x08001CD8`) runs unconditionally every frame in `MainLoop` (`code_00.s:65`) right after `main_awaitFrame` (`0x0800036C`) + `ScreenFade_Update` (`0x08001EC0`), copying the entire shadow block to hardware I/O.

### Shadow Block Map
| Toolkit Slot | EWRAM / IWRAM Base | Size | Offset | Hardware Reg | Notes |
|---|---|---|---|---|---|
| `[sl+0x08]` | `0x0200B150` | `0x3C` B | `+0x00` (2 B) | `REG_DISPCNT` (`0x04000000`) | Committed **LAST** |
| | | | `+0x02` (2 B) | `REG_MOSAIC` (`0x0400004C`) | Committed **FIRST** |
| | | | `+0x04..+0x0B` (8 B) | `REG_BG0CNT..BG3CNT` (`0x04000008..0F`) | BG priorities & tilemap bases |
| | | | `+0x0C..+0x1B` (16 B) | `REG_BG0HOFS/VOFS..BG3VOFS` (`0x04000010..1F`) | Matches cprep34/37 (`+0x10..+0x16` = BG1/BG2) |
| | | | `+0x1C..+0x3B` (32 B) | `REG_BG2PA..BG3Y` (`0x04000020..3F`) | Affine BG2/BG3 matrix & ref points |
| `[sl+0x1C]` | `0x02010BC0` | `0x0C` B | `+0x00..+0x0B` (12 B) | `REG_WIN0H..WINOUT` (`0x04000040..4B`) | Window bounds & enables |
| `[sl+0x20]` | `0x0200A220` | `0x08` B | `+0x00` (2 B) | `REG_BLDCNT` (`0x04000050`) | Zeroed by `ClearBlendRegs` (`0x08001D80`) |
| | | | `+0x02` (2 B) | `REG_BLDALPHA` (`0x04000052`) | |
| | | | `+0x04` (2 B) | `REG_BLDY` (`0x04000054`) | |
| `[sl+0x28]` | `0x03000000` (IWRAM) | `0x2000` B | `4 × 0x800` B | BG0..BG3 tilemap shadows | Written by `SetBgTileEntry` / tile streaming |

## 2. Commit Order (`Render_CommitRegisters`, `0x08001CD8`)
No DMA is used; CPU copies run in `MainLoop` (during VBlank right after `main_awaitFrame`):
1. `REG_MOSAIC` (`0x0400004C`, 16-bit) <- `[0x0200B152]`
2. `REG_BG0CNT..REG_BG3Y` (`0x04000008..0x0400003F`, `0x38` B via `sub_08000994`) <- `[0x0200B154..0x0200B18B]`
3. `REG_WIN0H..REG_WINOUT` (`0x04000040..0x0400004B`, `0x0C` B via `sub_08000982`) <- `[0x02010BC0..0x02010BCB]`
4. `REG_BLDCNT..REG_BLDY` (`0x04000050..0x04000055`, 32-bit + 16-bit) <- `[0x0200A220..0x0200A225]`
5. `REG_DISPCNT` (`0x04000000`, 16-bit) <- `[0x0200B150]`

## 3. IWRAM VBlank / HBlank Handlers (Copied by `crt0.s` `0x080001C4`)
- **ROM source:** `dat_08212700` (`0x08212700`, `0x17D0` B) -> IWRAM `0x03005800..0x03006FCF`.
- **Empty HBlank/IRQ (`0x0300593D`, ROM `0x0821283C`):** `bx lr`. Installed in all 12 overworld/net area setup tables (`code_04d.s`, `code_05.s`).
- **VBlank IRQ (`0x0300593F`, ROM `0x0821283E`, `intr_table.s` IRQ 0):**
  1. Calls `Comm_VBlankKick` (`0x080482B6` -> `MultiSio_VBlankSyncKick` `0x08111118` if `[0x0200A714] != 0`; callback in cprep44, owned by cprep40).
  2. Calls `0x03005968` (ROM `0x08212868`): checks HBlank DMA control `[0x02008920]`; stops DMA0 (`REG_DMA0CNT &= 0x22000000`); if `0x80` clears flag; else arms DMA0 from staging buffer `0x02009940` -> `[+8]` and copies `0x500` B from `[+4]` -> `0x02009940`.
  3. Increments VBlank counter `[0x0200ACB0]++`.
- **VCount IRQ (`0x030059C5`, ROM `0x082128C4`, installed at VCount=`0x50` by `0x08000504`):** `m4aSoundVSync` / sound driver pacing.

## 4. HBlank Effects (Open Issue 2 — Complete ROM List)
Only **4** call sites in the entire ROM call `BN4_HBLANK_DMA_SET` (`0x080060A4`). Zero overworld maps or normal battle frames change a BG layer mid-frame:

| Caller (RS) | Scene | Target I/O Reg | DMA0 Control | Per-Line Effect |
|---|---|---|---|---|
| `0x0802D2B8` (`code_02.s:23109`) | Jack-In / screen transition | `0x04000054` (`REG_BLDY`) | `0xA2400000` | 16-bit brightness gradient |
| `0x08043A3A` (`code_03.s:28979`) | `BN4_BRACKET_SCREEN` (`0x0804395C`) | `0x04000052` (`REG_BLDALPHA`) | `0xA2600000` | 16-bit alpha blend gradient |
| `0x08048BA4` (`code_03.s:37475`) | Title / Net wave screen (`MainSub 6`) | `0x04000014` (`REG_BG1HOFS`) | `0xA2400000` | Horizontal sine-wave BG1 scroll |
| `0x080E1BA8` (`code_08.s:37508`) | Battle transition / wipe | `0x04000040` (`REG_WIN0H`) | `0xA6400000` | Scanline window horizontal wipe |

## 5. Main Shadow Block Writers Outside `code_00.s` (cprep45 Entry Points)
- **Overworld / Net camera & BG scroll:** `0x08025F6C..0x08026142` (`code_02.s`, already in C in `core_camera_scroll_rom.c`).
- **Scene/mode setup (`MainSubsystemJumpTable` `dat_0800032C`):** Overworld (`0x08025324`), Battle (`0x08006B14`), PET/Menu (`0x0802989C`, `0x0802DFBC`), Bracket (`0x0804395C`), Title/Boot (`0x0802D782`, `0x08048AF0`).
- **Fades:** `0x08005B70..0x08005D40` (`code_00.s`, `core_fade_rom.c`).

---

## 6. Per-Scene BG Layers (cprep45, corrected in cprep47 — 3DS Stereo Depth Reference)

All scenes configure `BG0CNT..BG3CNT` (`0x0200B154..0x0200B15B`) via `SetBgPreset` (`0x08001BE8`, reading `gBgPresets` at `0x08001C04`, 22 presets) or `SetMapBgPreset` (`0x08001CB4`), then write `DISPCNT` (`0x0200B150`) and initial scroll (`+0x0C..+0x1A`).

**Priority rule (GBA hardware):** `BGnCNT` bits 0–1 set priority (`P0` = frontmost, `P3` = furthest back; ties break by BG index `BG0 > BG1 > BG2 > BG3`). Earlier cprep45 notes swapped BG1/BG3 roles; corrected below directly from `gBgPresets` (`0x08001C04`):

| Scene | MainSub (`0x0200A7E0`) | Entry / Setup (RS) | Preset | DISPCNT | BG0 (`BG0CNT` & 3 / Role) | BG1 (`BG1CNT` & 3 / Role) | BG2 (`BG2CNT` & 3 / Role) | BG3 (`BG3CNT` & 3 / Role) | Scroll Source |
|---|---:|---|---:|---|---|---|---|---|---|
| **Overworld (Real & Cyber)** | `0x04` (1) | `0x08004BE0` (`SetMapBgPreset`) | 4–10 | `0x1740`/`0x1F40` | `0x3C08` (**P0**: Text box / HUD) | `0x3D03`/`3D83`/`3D0B` (**P3**: Map floor & walls) | `0x3E02`/`3E82`/`3E06` (**P2**: Foreground parts in front of Lan) | `0x3F05`/`3F09`/`3F8D` (Off on Real World; Cyber overlay/backdrop) | `core_camera_scroll_rom.c` |
| **Battle** | `0x08` (2) | `0x08006AB8` (`dat_08006AD4`; leave=`0x13`) | `dat_08006AD4` | `0x7F60` | `0x1C08` (**P0**: Enemy names / HUD) | `0x1D03` (**P3**: Scrolling space/cyber backdrop) | `0x1E02` (**P2**: Battlefield panels) | `0x1F00`/`0x1F08` (**P0**: Custom Screen; P1 on preset `0x13`) | `BN4_BATTLE_BG_SCROLL` (`0x08085488`) |
| **Battle Return** | `0x04` (1) | `0x08004F34` | `0x14` (20) | `0x1F40` | `0x3C08` (**P0**: HUD) | `0x3D83` (**P3**: Backdrop) | `0x3E82` (**P2**: Map floor) | `0x3F8D` (**P1**: Map fg/overlay) | Camera scroll |
| **PET Main** | `0x0C` (3) | `0x0802996C` | `0x0B` (11) | table | `0x3C08` (**P0**: Text/Cursor) | `0x3D03` (**P3**: Menu backdrop) | `0x3E06` (**P2**: Menu cards/panel) | `0x0000` (Off) | Static (0, 0) |
| **PET Submenus** | `0x1C`/`0x20` (7/8) | `0x0802E2F8`..`0x0804C2FC` | `0x12` (18) | `0x1F40` | `0x3C08` (**P0**: Text/Icons) | `0x3D03` (**P3**: Scrolling PET backdrop) | `0x3E02` (**P2**: Grid/List) | `0x3F09` (**P1**: Foreground UI frame) | Menu BG ticker |
| **Jack-In** | `0x10` (4) | `0x0802D0C8` | `0x0F` (15) | `0x1F40` | `0x3C08` (**P0**: Overlay/Flash) | `0x3D03` (**P3**: Tunnel fg — tie-broken front) | `0x3E87` (**P3**: Tunnel mid) | `0x3F8B` (**P3**: Tunnel backdrop) | + HBlank BLDY (`0x0802D2B8`) |
| **Continue / Intro** | `0x00` (0) | `0x0802535C` / `0x08025424` | `0x0D` / `0x0C` | `0x1140` | `0x3C08` (**P0**: Text) | `0x3D03`/`3D83` (**P3**: Backdrop) | `0x5E02`/`3E02` (**P2**: Midground 64×32) | `0x3F81` (**P1**: Foreground art) | Zeroed (`0, 0`) |
| **Boot / Capcom** | `0x14` (5) | `0x0802D7B0` | `0x10` (16) | `0x0040`/`0x00C0` | `0x3C08` (**P0**) | `0x3D03` (**P3**) | `0x3E02` (**P2**) | `0x3F05` (**P1**) | `HOFS=-0x40`, `VOFS=0` (flat) |
| **Tournament Bracket** | `0x24` (9) | `0x0804395C` | (prev) | `0x1F40` | **P0**: Text/Names | **P3**: Backdrop | **P2**: Bracket lines | **P1**: Cards/fg | Zeroed + HBlank BLDALPHA (`0x08043A3A`) |
| **Title Screen** | `0x18` (6) | `0x08048B18` | `0x11` (17) | `0x1F40` | `0x3C08` (**P0**: Press Start) | `0x3D03` (**P3**: HBlank wave sky) | `0x3E02` (**P2**: Mid banner) | `0x3F05` (**P1**: Logo/fg) | BG1 HBlank wave (`0x08048BA4`) |

---

## 7. Runtime Scene Detection & Depth Table (cprep47)

### 7.1 Runtime Scene Detection (Zero Hooks Required)
- `SetBgPreset` (`0x08001BE8`) and `SetMapBgPreset` (`0x08001CB4`) do **not** store the preset index in EWRAM; they write only `BG0CNT..BG3CNT` to `0x0200B154..0x0200B15B`.
- The 3DS port calls `RomGbaSceneDepthClassify(ewram, &out)` (`core_scene_depth_rom.c`), which reads **only EWRAM**:
  - `0x0200A7E0` (`[[sl+0]]`, verified from `dat_080060E8`): `MainSubsystem` byte offset (`0x00, 0x04, ..., 0x38`).
  - `0x0200B150..0x0200B15B`: `DISPCNT` and `BG0CNT..BG3CNT` shadows.

### 7.2 Relative Depth Table (`0` = screen plane, `1..4` = further back)

| Scene (`RomGbaSceneId`) | `MainSub` | `BG0` | `BG1` | `BG2` | `BG3` | `OBJ P0..P3` |
|---|---:|---:|---:|---:|---:|---|
| `OVERWORLD` (1) | `0x04` | `0` (HUD) | `3` (Map floor & walls) | `1` (Foreground in front of Lan) | `0` (Off) / `1`/`2`/`4` when on | `0, 1, 2, 2` |
| `BATTLE` (2) | `0x08` | `0` (HUD / enemy names) | `4` (Backdrop) | `3` (Battlefield panels) | `0` (Custom Screen) / `1` on preset `0x13` | `0, 1, 2, 3` |
| `PET_MAIN` (3) | `0x0C` | `0` (HUD) | `2` (Backdrop) | `1` (Cards) | `0` (Off) | `0, 0, 1, 2` |
| `JACK_IN` (4) | `0x10` | `0` (HUD) | `1` (Tunnel fg) | `2` (Mid) | `4` (Backdrop) | `0, 1, 2, 3` |
| `CONTINUE` (5) | `0x00` | `0` (HUD) | `3` (Backdrop) | `2` (Mid) | `1` (Fg art) | `0, 1, 2, 3` |
| `BOOT` (6) | `0x14` | `0` (Flat) | `0` (Flat) | `0` (Flat) | `0` (Flat) | `0, 0, 0, 0` |
| `TITLE` (7) | `0x18` | `0` (HUD) | `4` (Wave sky) | `2` (Banner) | `1` (Logo) | `0, 1, 2, 3` |
| `PET_SUBMENU` (8) | `0x1C`/`0x20` | `0` (HUD) | `3` (Backdrop) | `1` (Grid) | `0` (UI frame) | `0, 0, 1, 2` |
| `BRACKET` (9) | `0x24` | `0` (HUD) | `3` (Backdrop) | `2` (Lines) | `1` (Cards) | `0, 1, 2, 3` |
| `UNKNOWN` (0) | any other / zero BG | `0` | `0` | `0` | `0` | `0, 0, 0, 0` |

### 7.3 Sprite Object Lists (HUD vs. World)
- **World object lists (depth by OAM priority `0..3` via `objDepth[prio]`):**
  - Kind 0 (`0x0200A610`, 1 slot, stride `0xA8`): Overworld player
  - Kind 1 (`0x0203B180`, 8 slots, stride `0xD8`): Battle actors
  - Kind 2 (`0x02006140`, 16 slots, stride `0xD8`): Overworld NPCs
  - Kind 3 (`0x0203C080`, 32 slots, stride `0xD8`): Battle attacks / projectiles / obstacles
  - Kind 4 (`0x02037D10`, 32 slots, stride `0xC8`): Battle VFX
  - Kind 5 (`0x0200B820`, 32 slots, stride `0xB8`): Overworld props / map objects
- **HUD / UI sprites (screen plane `0`):** OAM priority `0` entries (in front of BG0) and menu/HUD sprites submitted in `PET_MAIN`/`PET_SUBMENU`/`BRACKET`.
