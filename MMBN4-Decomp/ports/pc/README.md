# MMBN4 Overhaul — PC port

A native Windows app (ARM64 first; x64 builds and passes the same smoke test, see [docs/tests/pc-x64-build.md](../../docs/tests/pc-x64-build.md)). It runs BN4's own code from **your own ROM** on an embedded [mGBA](https://mgba.io) core (0.10.5, MPL-2.0), presented with SDL3, plus a second **PET window** that prototypes the DS/3DS bottom screen and Wii U GamePad. This is "option E" in [plan/05](../../plan/05-phase3-decompilation.md). The plan is [plan/10-pc-port.md](../../plan/10-pc-port.md).

No Capcom data is in this folder or in the build output. The ROM is read at runtime.

## Build

```
python ports/pc/build_pc.py              # ARM64 -> build/pc-arm64/Release/mmbn4.exe
python ports/pc/build_pc.py --arch x64   # x64 build
python ports/pc/build_pc.py --run        # build + launch from MMBN4-Decomp/
```

Needs VS 2022 Build Tools (ARM64 target), CMake, `ext/mgba` (tag 0.10.5) and `tools/sdl3` (SDL3 VC package). See [docs/reference/toolchain.md](../../docs/reference/toolchain.md). The first build also compiles a static libmgba (GBA core only) into `build/mgba-<arch>`.

## Run

```
build\pc-arm64\Release\mmbn4.exe [rom.gba]
```

Without an argument, run from `MMBN4-Decomp/`: it uses `build/bn4_rs_overhaul.gba`, then `roms/bn4_rs_us.gba`. (Blue Moon needs an explicit path, e.g. `build/bn4_bm_overhaul.gba`.) To make a release zip without ROMs, run `python ports/pc/package_pc.py [--arch x64]` after building: it writes `build/mmbn4-pc-<arch>.zip`, which also holds `NOTICE.txt` and a `LICENSES/` folder (the GPL-3.0 text from `ports/LICENSE`, mGBA MPL-2.0, inih, blip-buf, SDL3 zlib), read from the gitignored `ext/` and `tools/` at package time.

| Keyboard | Gamepad | GBA |
|---|---|---|
| Arrows | D-pad / left stick (4-way) | D-pad |
| X / Z | East / South | A / B |
| A / S | LB / RB | L / R |
| Enter / Backspace | Start / Back | Start / Select |
| Tab (hold) | Right trigger | Fast forward (4x) |
| F5 / F7 | | Save / load state |
| F3 | | Saves menu (backup / restore / open folder) |
| F1 / F2 / F11 / Esc | | PET window / Off-TV single-window mode / fullscreen / quit |

The keys can be remapped in PET > Setup > Controls or in `mmbn4.ini` (same folder as the saves; written with the defaults on first run; keys are SDL scancode names, plus `off_tv=0/1`). The PET window has four touch/mouse tabs: Status, Folder, NetMap and Custom (the last has a live Tuner write).

Saves: `%APPDATA%\MMBN4Overhaul\PC\<code>.sav`, 32 KB SRAM in the same format as mGBA's `.sav` (copy them back and forth; the 3DS and Wii U ports use the same file). Patched and original builds of one version share a save.

### Save manager (E-1)

- **Automatic backup.** At every start the app copies each save to `%APPDATA%\MMBN4Overhaul\PCackups\<code>_<date>-<time>.sav` (UTC), skipping it if nothing changed since the newest backup, and keeps the last 10 per game.
- **Saves menu in the PET.** Click **Saves** (top right of the PET) or press **F3**: *Back up now*, *Restore a backup...* (pick one from the list; it is applied the next time the game starts, because the running game rewrites the save on exit; the current save is backed up first) and *Open saves folder*. It also works in the Off-TV single window.
- **Import and export** with the `mmbn-save` tool (`decomp/tools/rust`, `cargo build --release -p mmbn-save`): `mmbn-save import FILE` takes a raw `.sav` (mGBA, VBA), a SharkPort `.sps`, or a 3DS / Wii U save; `mmbn-save export B4WE out.sps` (or `out.sav`) writes one. Other commands: `list`, `info`, `backup`, `restore BACKUP`. Every import is checked (BN4 magic and checksum, the same test the game runs on load) and a damaged file is refused. Every write first backs up the current save. The Switch / PS4 / Steam Legacy Collection format is not supported (no public documentation, see `docs/re/legacy-collection-saves.md`).
- The `.sps` trailer checksum is unknown; exported files carry a CRC-32 there (the importers we know ignore it).

Tests use a separate folder: set `MMBN4_DATA_DIR=<dir>` to point the app at it, or `mmbn4.exe --savemgr <dir> list|backup|restore NAME|import FILE|export CODE DST|info FILE`.

### First run, Setup and updates (E-2)

- **First run.** With no ROM on the command line and no cached ROM, a setup window asks for your clean US **Red Sun or Blue Moon** ROM: click *Choose ROM file...* or drop the `.gba` on the window. The app checks its SHA-1, applies the Violet Eclipse patch (`bn4_rs_overhaul.bps` / `bn4_bm_overhaul.bps`, shipped in `patches/` next to the exe, with `RELEASE-SHA1.txt`) and keeps the patched ROM as `violet-eclipse-rs.gba` / `-bm.gba` in the data folder. Your ROM is only read. Later starts go straight to the game. The app also records which patch built the cache (`violet-eclipse-<rs|bm>.patch`, the CRC-32 of the `.bps`) and the path of your clean ROM (`clean_rs` / `clean_bm` in `mmbn4.ini`). When a new release brings a different `.bps`, the next start rebuilds the cache from that clean ROM (SHA-1 checked again) without asking; if the clean ROM has moved or changed, the setup window opens with a message and asks for it. The old cached ROM is kept until the new one is verified and written, and still runs if you cancel or the rebuild fails. A cache from before this check is accepted as current when it is exactly the ROM the installed `.bps` produces. Saves are not touched.
- **Setup menu.** Click **Setup** in the PET header (next to Saves; also in the Off-TV window). *Settings*: window scale (auto or 1-8x), sharp or smooth filter, integer scale, GBA LCD colour correction, volume, frame pacing (audio-synced or strict timer), fast-forward speed, remember window size and position. *Controls*: click an input, press the new key (Esc cancels; a key in use swaps); the Gamepad tab remaps the pad buttons (fast-forward stays on the right trigger). *Game version and saves*: switch Red Sun / Blue Moon (applies at the next start; you are asked for the other ROM if it is not set up yet) and see each save's NG+, play time, Souls, Library and zenny. *Check for updates* only opens the GitHub releases page in your browser; nothing is downloaded or sent.
- Everything is stored in `mmbn4.ini` (same folder as the saves). Test hooks: `mmbn4.exe --setup DIR ROM`, `--refresh DIR [ROM]` (prints CURRENT / REFRESHED / NEED_ROM / FAILED), `--pick-rom`, `--launcher-shot`, `--pet-script`; see [docs/tests/pc-e2-launcher-settings.md](../../docs/tests/pc-e2-launcher-settings.md). Dev runs from `MMBN4-Decomp/` still find `build/bn4_*_overhaul.gba` and `roms/bn4_*_us.gba`.

## Dev / test modes

```
mmbn4.exe rom.gba --test 1500 --input "700=START,706=,900=A,906=" --shot out.bmp [--save f.sav]
mmbn4.exe rom.gba --quit-after 420 --pet-shot pet.bmp [--pet-tab N]
mmbn4.exe rom.gba --bench STATE.ss 600 [--save f.sav]
mmbn4.exe rom.gba --test 5500 --hle check [--hle-mutate NAME] --input "..." --save f.sav
mmbn4.exe rom.gba --diff 5500 --hle all [--diff-strict] [--diff-out PREFIX] --input "..." --save f.sav
```

- `--dump FILE`, `--state-in FILE`, `--state-out FILE` (with `--test`): write EWRAM (`0x02000000`, 256 KB) raw at the end of the run; start from a save state; save the final state. These chain long scripted runs for reverse engineering ([docs/re/](../../docs/re/save-and-flags.md)).
- `--test`: headless and unthrottled. It runs N frames with a scripted input (`frame=KEYS`, keys joined by `+`, empty releases all), saves the last frame as a BMP, and prints the game code, CRC32, audio sample count and RAM values.
- `--bench STATE FRAMES`: headless benchmark (`ports/common/bench.c`); loads the save state, runs FRAMES unthrottled frames and prints `mean_ms / p90_ms / p99_ms / max_ms / fps`.
- `--hle LIST` (plans C-1 to C-4, [docs/tests/hle-c1.md](../../docs/tests/hle-c1.md), [docs/tests/hle-c2.md](../../docs/tests/hle-c2.md), [hle-c3.md](../../docs/tests/hle-c3.md), [hle-c4.md](../../docs/tests/hle-c4.md); the per-batch files are listed in [docs/README.md](../../docs/README.md)): ROM-traced C from `decomp/src/modern/` runs in place of 198 ROM functions (`all`, or names joined with `,`; the table is the areas' rows in `ports/common/hle/`, joined by `registry.c`). `--hle-required` prints the hooks the smoke test's game runs must reach. A Thumb `BKPT` goes over each function's first instruction in the core's ROM copy (`ports/common/emu_mgba.c`, `emu_hle_add`). `--hle check` is the proof: per call, the C runs on a snapshot, is undone, then the asm runs, and registers, NZCV and all of EWRAM/IWRAM are compared at the asm's return (exit 1 on any mismatch). `--hle probe` measures each function's cycles. `--hle-mutate NAME` breaks one hook on purpose, to show it gets caught. `--hle-fuzz N` (with `--hle check`) ends the run with N synthetic calls per function on random inputs, so functions the run never reached are checked too (the game state is spent afterwards). `--hle-log FILE` writes one line per mismatch.
- `--diff FRAMES` (with `--hle`): two cores side by side on the same input, A plain, B with the hooks. EWRAM, IWRAM, PRAM, VRAM and OAM are compared every frame. The stacks (`0x03007000..0x03007BA0`) are left out unless `--diff-strict`, because hook timing moves interrupts. Exit 0 = identical, 3 = converged (differences only while a boot loop crosses a frame end), 1 = diverged. `--diff-out PREFIX` writes the first divergent frame as MBD1 for `mmbn-diff stream`.
- `--quit-after`: the normal windowed path that quits by itself. It logs window geometry and FPS, and optionally saves the PET window's own pixels.

## Layout

| File | Role |
|---|---|
| `../common/emu_mgba.c`, `emu_backend.h` | mGBA core wrapper shared by all ports: load ROM + SRAM, run a frame, video, audio, keys, bus reads, save states, BKPT hooks (`emu_hle_add`) |
| `../common/hle_hooks.h`, `../common/hle/` | Plans C-1 to C-4: the hook API (`hle_hooks.h`); in `hle/`, the harness (`hle_core.c`: install, probe, check, fuzz), the shared helpers (`hle_util.h`), one file per area with its wrappers around `decomp/src/modern/` C, table rows and fuzz inputs, and the list of areas (`registry.c`) |
| `../common/game.c/.h` | Identifies the version by game code. RAM addresses for both Red Sun and Blue Moon (US), plus map names |
| `../common/pet_model.c`, `pet_ui.c`, `ui_draw.h`, `bench.c` | PET data model (live RAM, ROM chip ATK/element), the 4-tab PET UI, the draw interface and the benchmark, shared with the Wii U and 3DS ports |
| `src/ui_draw_sdl3.c` | SDL3 implementation of `ui_draw.h` |
| `src/pet.c/.h` | The PET window (SDL3 window around the shared PET UI) |
| `src/config.c/.h` | `mmbn4.ini`: keys, gamepad, display, audio, pacing, window state, version |
| `src/romsetup.c/.h`, `src/launcher.c/.h` | E-2a: SHA-1, BPS apply, patched-ROM cache and its patch record (refresh on a new `.bps`), first-run / update window |
| `src/pet_setup.c` | E-2b/c/d: Setup menus (settings, controls, version and saves, update link) |
| `src/savemgr.c/.h` | E-1 save manager: validation, backup/prune, restore, import/export (.sav, .sps) |
| `src/main.c` | SDL3 app: windows sized to the display, input, 59.7275 fps pacing nudged by the audio queue, test and bench modes |

## Licences

- mGBA is MPL-2.0. It is linked unmodified from `ext/mgba`. Binary releases must ship its licence and point to its source.
- SDL3 is zlib.
- The release zip ships `NOTICE.txt` and `LICENSES/`: the GPL-3.0 text of the port itself (`ports/LICENSE`), mGBA's licence with its source pointer, the licences of the mGBA bundled libraries that are linked (inih BSD-3-Clause, blip-buf LGPL-2.1) and SDL3's zlib licence. `package_pc.py` stops if one of them is missing.
