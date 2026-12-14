# Violet Eclipse ports: player guide (draft, 2026-11-27; PC section refreshed 2026-12-14)

For players of the PC, Wii U and 3DS ports. The ports run the game from **your own patched ROM**; none ships any Capcom data. Built from `ports/README.md`, the three port READMEs, `ports/*/src/main.c`, `ports/pc/src/config.c` and `ports/common/pet_ui.c`. The PC items added on 2026-12-14 (first-run setup, Setup and Saves menus, backups, import/export, ROM refresh, x64) come from `ports/pc/README.md` and `docs/tests/pc-e1-save-manager.md`, `pc-e2-launcher-settings.md`, `pc-cache-refresh.md` and `pc-x64-build.md`. Where those say a thing was not tried by hand, it is marked here too.

**Marks.** *(unverified)* means taken from the source code or README only, not seen running by the author of this guide. The README status lines say: PC done and release zips verified; Wii U verified in Cemu (not on a real console); 3DS **never compiled and never run**, so everything in the 3DS column is unverified.

## 1. Ports at a glance

| | PC (Windows) | Wii U | New 3DS / New 2DS XL |
|---|---|---|---|
| Status | Done; release zips verified | Verified in Cemu; real console pending | Source only, never compiled |
| Game screen | Window (integer-scaled) | TV, 6x centred | Top screen, 240x160 centred 1:1 |
| PET screen | Second window, or inside one window (Off-TV mode) | GamePad touch screen | Bottom screen, touch |
| Run file | `mmbn4.exe` (ARM64 or x64 zip) | `mmbn4.wuhb` (Aroma) | `mmbn4.3dsx` |

An original 3DS or 2DS is not a target: the port needs the New 3DS 804 MHz mode.

## 2. Controls

GBA button on the left, then what you press.

| GBA | PC keyboard (default) | PC gamepad | Wii U GamePad | Wii U Pro Controller | New 3DS |
|---|---|---|---|---|---|
| D-pad | Arrow keys | D-pad, left stick (4-way) | D-pad, left stick | D-pad, left stick | D-pad |
| A | X | East button | A | A | A |
| B | Z | South button | B | B | B |
| L | A | LB | L | L | L |
| R | S | RB | R | R | R |
| Start | Enter | Start | + | + | Start |
| Select | Backspace | Back | - | - | Select |

Other keys:

| Action | PC | Wii U | 3DS |
|---|---|---|---|
| Fast forward (4x) | Hold Tab; gamepad right trigger | none found in the code (unverified) | none found in the code (unverified) |
| Save state / load state | F5 / F7 | none found in the code (unverified) | none found in the code (unverified) |
| Fullscreen | F11 | n/a | n/a |
| Saves menu (back up, restore, open folder) | F3 | n/a | n/a |
| Show/hide the PET window | F1 | n/a (the GamePad always shows the PET) | n/a (bottom screen is always the PET) |
| Off-TV / single-window mode | F2 | ZR (GamePad or Pro Controller) | no such mode |
| Quit | Esc | Home menu / system (unverified) | Start + Select together |

Notes:
- The "Start + Select quits" rule on 3DS means those two buttons cannot be held together for any in-game purpose.
- The Wii U and 3DS "Fast forward / save state" gaps are what the source shows; they may have been left out on purpose. Treat as unverified.
- 3DS controls were never tested on hardware. The Wii U controls were checked in Cemu per the README (GamePad, Pro Controller, ZR). Wii U Wiimote and other controllers are not handled (unverified).

## 3. The PET tabs

The PET is the second screen: a panel with four tabs along the top, drawn by shared code (`ports/common/pet_ui.c`), so it looks the same on all ports. It reads the game's live memory; it does not change the game except for the Tuner and the Custom pad.

| Tab | What it shows |
|---|---|
| **Status** | Game code and version, CRC32 and frame rate (`>>` when fast-forwarding); HP bar and current area; Zenny and BugFrags; Souls owned (x / 12); the current Frequency Tuner setting; battle HP and the game's random-number state; a clickable **Tuner** bar (Auto / T1 / T2 / T3); a short key reminder for the platform. Before a save is loaded it shows only the live RAM values. |
| **Folder** | Your Folder 1 chips, 15 at a time: a button switches between chips 1-15 and 16-30. Shows chip names/attack/element read from the ROM. |
| **NetMap** | The current zone, playthrough number and Tuner setting, a small map of nodes with your position marked, and the Tuner bar again. |
| **Custom** | A "touch pad" for the Custom screen: a 5x2 grid of chip slots plus OK, A, B, L and R buttons. Touching a slot or button injects that input into the game (OK is Start). |

Using it:
- Click / touch a tab name to switch. The Tuner buttons write the same setting as the Frequency Tuner NPC in Higsby's shop, live, so it works anywhere a save is loaded.
- The PET does nothing useful with no save loaded (title screen): it says so.
- A patched ROM is expected. On an unmodified ROM the Tuner setting does not exist in the game (unverified how the PET behaves).

## 4. Off-TV and single-window modes

**PC (F2).** Normal mode is two windows: the game and a separate PET window (F1 shows or hides it). F2 switches to **Off-TV / single-window**: one window holding the game and the PET side by side, letterboxed to fit; the separate PET window is hidden and F1 does nothing. In this mode you click the PET inside the same window. F2 again goes back. The choice is saved in `mmbn4.ini` (`off_tv=1`), so the port starts in that mode next time.

**Wii U (ZR).** Normal: the game on the TV, the PET on the GamePad. ZR switches to **Off-TV**: the TV goes black and the GamePad shows the game full-size, so you can play without the TV. While Off-TV the GamePad touch does not drive the PET. ZR again goes back. The choice is not saved between runs (it starts off) (unverified: from the code, no setting is written).

**3DS.** No Off-TV mode: the top screen is always the game, the bottom screen always the PET.

## 5. Remapping keys (PC only)

The easy way: in the PET window click **Setup**, then **Controls**. Click an input, then press the new key (Esc cancels; if the key is already used, the two inputs swap). A second tab remaps the gamepad buttons (fast-forward stays on the right trigger). Changes apply at once and are saved. The fixed keys F1, F2, F3, F5, F7, F11 and Esc cannot be remapped. The rest of this section is for editing the file by hand.

The PC port writes `mmbn4.ini` with the defaults on first run, in the same folder as the saves (section 6). Edit it with a text editor while the game is closed.

```
# MMBN4 Violet Eclipse - PC configuration
key_a=X
key_b=Z
key_select=Backspace
key_start=Return
key_right=Right
key_left=Left
key_up=Up
key_down=Down
key_r=S
key_l=A
key_ff=Tab
off_tv=0
```

The names written are exactly the ones above (checked 2026-11-29, `docs/tests/pc-guide-verify.md`); SDL accepts them in any letter case.

- Each `key_*` line takes an **SDL key name**: `X`, `Z`, `Space`, `Return`, `Tab`, `Left Shift`, `Keypad 1`, ... Names that SDL does not recognise are ignored and the default stays.
- Write the Enter key as `Return` (the name `Enter` is not recognised), and Left Shift in full as `Left Shift`, not `LShift`.
- Write each line as `key=Name`, with no spaces around the `=`.
- The game rewrites the whole file when you change a setting or press F2, so edit it only while the game is closed.
- Blank lines and lines starting with `#` or `;` are ignored.
- `off_tv` is 0 or 1.
- The Setup menu remaps both keyboard and gamepad; the `key_*` lines above are the keyboard ones. The fixed keys F1, F2, F3, F5, F7, F11 and Esc cannot be remapped.
- Delete `mmbn4.ini` to get the defaults back.
- Wii U and 3DS have no remapping.

## 6. Where saves go, backups and moving saves

All ports use the same save format: a 32 KB `.sav` named after the game's code (for example `B4WE.sav` for Red Sun US), the same as an mGBA `.sav`. A patched game and the original of the same version **share** one save file, and you can copy a `.sav` between the ports and an emulator.

| Port | Save folder |
|---|---|
| PC | `%APPDATA%\MMBN4Overhaul\PC\<code>.sav` (also holds `mmbn4.ini`, the F5/F7 state file and the patched ROM the app makes for you) |
| Wii U | `sd:/wiiu/apps/mmbn4/saves/<code>.sav` |
| 3DS | `sdmc:/3ds/mmbn4/saves/<code>.sav` |

The `<code>` example above (`B4WE`) is the usual US Red Sun game code; the actual name is read from your ROM's header, so check the folder for the file name. Blue Moon US reads `B4BE`, so its save is `B4BE.sav`; the patched and original ROMs share it.

### PC: automatic backups

Every time the PC app starts, it copies each save to `%APPDATA%\MMBN4Overhaul\PCackups\` (a name like `B4WE_<date>-<time>.sav`). It skips the copy if nothing changed since the last backup, and keeps the newest 10 per game.

### PC: the Saves menu (F3)

Click **Saves** at the top right of the PET window, or press **F3**. It also works in the single-window (Off-TV) mode.

- **Back up now** makes a backup straight away.
- **Restore a backup...** shows the list; pick one. The restore is applied **the next time you start the game**, because the running game writes its save when it closes. Your current save is backed up first, and a damaged backup is refused.
- **Open saves folder** opens the folder in Explorer.

### PC: import and export

Moving a save in or out uses the small `mmbn-save` command-line tool (built from the repo with `cargo build --release -p mmbn-save` in `decomp/tools/rust`; it is not in the PC zip). It takes:

- a raw `.sav` from mGBA or VisualBoyAdvance;
- a SharkPort `.sps` file;
- a save from the 3DS or Wii U port (the same `.sav`).

It can also write a `.sav` or `.sps` back out. Every import is checked first (BN4 magic and checksum, the same test the game runs), a damaged file is refused, and the current save is backed up before anything is overwritten. **Not supported:** saves from the Mega Man Battle Network Legacy Collection (Switch, PS4, Steam): there is no public documentation of that format. Exported `.sps` files carry a placeholder checksum that the importers we know ignore. Tried here on 15 community saves plus round trips; clicking the menu buttons by hand and a restore across a real restart in the window were not tried.

Back up the save folder before the first run with a patched ROM. If you want a fresh game, move the `.sav` away.

## 7. Getting a patched ROM into the port

You need your own clean **US** Red Sun or Blue Moon ROM. The port does not ship any game data.

**PC: first run (the easy way).** The PC zip includes the two patches (in a `patches/` folder next to `mmbn4.exe`). Start `mmbn4.exe` with no arguments. If it has no ROM yet, a setup window asks for one:

1. Click **Choose ROM file...**, or drag your `.gba` onto the window.
2. The app checks that the ROM is a clean US Red Sun or Blue Moon. A Japanese ROM, an already patched ROM or some other file is refused with a message.
3. It applies the Violet Eclipse patch itself and keeps the result as `violet-eclipse-rs.gba` or `violet-eclipse-bm.gba` in the data folder (`%APPDATA%\MMBN4Overhaul\PC`). Your own ROM is only read, never changed.

Later starts go straight to the game. The choice of Red Sun or Blue Moon is in **Setup > Game version and saves** (applied at the next start; if that version has no ROM set up yet, the app asks for it then).

**When you install a new release:** the next start notices the new patch and rebuilds the patched ROM from your clean ROM without asking. If it can no longer find that ROM, or the file changed, the setup window opens and asks for it again. The old patched ROM is kept until the new one is ready, and still runs if you cancel or the rebuild fails. Saves are never touched. (Checked in headless runs; the file dialog was not tried by hand.)

**PC: other ways.** You can still pass a patched `.gba` yourself: `mmbn4.exe C:\path\to\bn4_rs_overhaul.gba` (or drag the `.gba` onto `mmbn4.exe`). That ROM is used as given and the first-run setup is skipped. Making one by hand is described in `docs/player-readme-draft.md` (apply `bn4_rs_overhaul.bps` or `bn4_bm_overhaul.bps` to your own US ROM; the port needs the `.gba`, not the `.bps`). Running from the repo folder, it also finds `build\bn4_rs_overhaul.gba` and `roms\bn4_rs_us.gba`.

**PC: other settings in the Setup menu.** Click **Setup** in the PET header (next to Saves; it also works in the single-window mode):

- **Settings:** window scale (auto or 1-8x), sharp or smooth picture, integer scaling, GBA-style screen colours, volume, frame pacing (audio-synced or strict timer), fast-forward speed (2x, 4x or 8x), remember window size and position.
- **Controls:** see section 5.
- **Game version and saves:** the version choice above, plus an overview of each save (new-game-plus count, play time, Souls, Library and Zenny).
- **Check for updates:** only opens the GitHub releases page in your browser. Nothing is downloaded or sent.

Everything is stored in `mmbn4.ini`. (The file dialog, the update link and capturing a gamepad button were not tried by hand by the author of these notes; they are single calls into SDL3.)

**PC: builds.** There is an ARM64 zip and an x64 zip. The x64 one passed the same smoke test, but only under Windows-on-ARM emulation, not on a real x64 PC.

**Wii U.** Copy the `.gba` into `sd:/wiiu/apps/mmbn4/` next to `mmbn4.wuhb`. The app uses the first file it finds, in this order: `bn4_rs_overhaul.gba`, `bn4_bm_overhaul.gba`, `bn4_rs_us.gba`, `bn4_bm_us.gba`, `rom.gba`. So to play Blue Moon patched, **do not** leave a Red Sun file in that folder, or name the one you want `rom.gba` and remove the others (a name earlier in the list wins).

**3DS.** The same, in `sdmc:/3ds/mmbn4/`, with the same file order and the same `rom.gba` fallback.

Wrong or missing ROM, PC: with no ROM set up, the setup window opens (see above). Passing a file mGBA can't read (for example the `.bps` patch itself) gives "Could not load the ROM." Wii U and 3DS: they report a missing ROM on screen or in the log (wording unverified).

## 8. Things to know

- **Audio on 3DS** needs the DSP firmware dump `sdmc:/3ds/dspfirm.cdc` (made with DSP1). Without it the port plays silent. Untested on hardware.
- **Frame rate target** is the GBA's 59.73 fps. If the PC port stutters, the Status tab's FPS line shows it. On the 3DS the target needs the New 3DS speed mode.
- **Benchmark mode** (Wii U / 3DS): holding L + R at launch, or an empty `bench.txt` in the app folder, runs a 600-frame speed test and writes `bench.log` instead of starting the game. Remove `bench.txt` to play normally.
- **Real hardware:** Wii U real-console speed and the whole 3DS port are not yet checked.
- The game inside is the same patched ROM: for what the patch adds and where, see the player README.

## 9. Unverified items, in one list

1. Everything for the 3DS port (never compiled or run).
2. Wii U: Home-button / quit behaviour; whether Off-TV is remembered; other controllers; error wording for a missing ROM.
3. Wii U and 3DS: no fast-forward and no save states were found in the code (could be intentional).
4. PC: not tried by hand: the native file dialog, the update link, gamepad button capture in Setup, clicking the Saves menu buttons, a restore across a real restart, and the x64 build on a real x64 PC (the rest was checked in code and headless runs: `docs/tests/pc-guide-verify.md`, `pc-e1-save-manager.md`, `pc-e2-launcher-settings.md`, `pc-cache-refresh.md`, `pc-x64-build.md`).
5. PET behaviour on an unpatched ROM.
