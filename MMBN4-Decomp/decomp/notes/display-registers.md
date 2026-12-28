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

## 6. Per-Scene BG Layers (cprep45 — 3DS Stereo Depth Reference)

All scenes configure `BG0CNT..BG3CNT` (`0x0200B154..0x0200B15B`) via `SetBgPreset` (`0x08001BE8`, reading `gBgPresets` at `0x08001C04`, 22 presets) or `SetMapBgPreset` (`0x08001CB4`), then write `DISPCNT` (`0x0200B150`) and initial scroll (`+0x0C..+0x1A`).

| Scene | Entry / Setup (RS) | Preset | DISPCNT | BG0 (Prio / Role) | BG1 (Prio / Role) | BG2 (Prio / Role) | BG3 (Prio / Role) | Scroll Source |
|---|---|---:|---|---|---|---|---|---|
| **Overworld (Real & Cyber)** | `0x08004BE0` (`SetMapBgPreset`) | 4–10 | `0x1F40` | `0x3C08` (P0: Dialogue / HUD) | `0x3D03`/`3D83` (P3: Map overlay/fg) | `0x3E02`/`3E82` (P2: Map floor) | `0x3F05`/`3F09`/`3F8D` (P1–3: Backdrop) | `core_camera_scroll_rom.c` |
| **Battle** | `0x08005040` (`BN4_MAP_LEAVE`) | `0x13` (19) | `0x0040`→`0x1F40` | `0x3C08` (P0: Battle HUD / Custom) | `0x3D0B` (P3: Field panels) | `0x3E0A` (P2: Battle effects/overlays) | `0x3F09` (P1: Scrolling battle BG) | `BN4_BATTLE_BG_SCROLL` (`0x08085488`) |
| **Battle Return** | `0x08004F34` | `0x14` (20) | `0x1F40` | `0x3C08` (P0: HUD) | `0x3D83` (P3: Map overlay) | `0x3E82` (P2: Map floor) | `0x3F8D` (P1: Backdrop) | Camera scroll |
| **PET Main** | `0x0802996C` | `0x0B` (11) | table | `0x3C08` (P0: Text/Cursor) | `0x3D03` (P3: Menu frame) | `0x3E06` (P2: Sub-panel) | `0x0000` (Off) | Static (0, 0) |
| **PET Submenus** | `0x0802E2F8`..`0x0804C2FC` | `0x12` (18) | `0x1F40` | `0x3C08` (P0: Text/Icons) | `0x3D03` (P3: Frame) | `0x3E02` (P2: Grid/List) | `0x3F09` (P1: Scrolling PET BG) | Menu BG ticker |
| **Jack-In** | `0x0802D0C8` | `0x0F` (15) | `0x1F40` | `0x3C08` (P0: Overlay) | `0x3D03` (P3: Tunnel) | `0x3E87` (P2: Effects) | `0x3F8B` (P1: Backdrop) | + HBlank BLDY (`0x0802D2B8`) |
| **Continue / Intro** | `0x0802535C` / `0x08025424` | `0x0D` / `0x0C` | `0x1140` | `0x3C08` (P0: Text) | `0x3D03`/`3D83` (P3) | `0x5E02`/`3E02` (P2: 64×32) | `0x3F81` (P1: Backdrop) | Zeroed (`0, 0`) |
| **Boot / Capcom** | `0x0802D7B0` | `0x10` (16) | `0x0040`/`0x00C0` | `0x3C08` (P0) | `0x3D03` (P3) | `0x3E02` (P2) | `0x3F05` (P1) | `HOFS=-0x40`, `VOFS=0` |
| **Tournament Bracket** | `0x0804395C` | (prev) | `0x1F40` | P0: Text/Names | P3: Bracket lines | P2: Cards | P1: Backdrop | Zeroed + HBlank BLDALPHA (`0x08043A3A`) |
| **Title Screen** | `0x08048B18` | `0x11` (17) | `0x1F40` | `0x3C08` (P0: Press Start) | `0x3D03` (P3: Wave logo) | `0x3E02` (P2: Banner) | `0x3F05` (P1: Sky/BG) | BG1 HBlank wave (`0x08048BA4`) |
