# PC port E-2: launcher and settings (2026-12-13)

Package E-2 of `plan/pc-extras.md`, built on branch `claude-agent/pc-e2`. All tests used temp folders
(`MMBN4_DATA_DIR`, `MMBN4_PATCH_DIR`) and copies; the live `%APPDATA%\MMBN4Overhaul\PC` saves and config were never touched.
No images or ROMs are committed.

## What was built

| Step | Where | What |
|---|---|---|
| E-2a | `ports/pc/src/romsetup.c`, `launcher.c` | SHA-1 of the picked ROM against the two clean US hashes (the ones in `patch/build.py`), a BPS applier in C (4 actions, CRC-32 of patch, source and target checked; SHA-1 and CRC from SDL3, no new library), then the result is checked against `RELEASE-SHA1.txt` when it sits next to the `.bps`, and cached as `violet-eclipse-<rs\|bm>.gba` in the data folder. First-run window: SDL3 file dialog (`SDL_ShowOpenFileDialog`) or drag and drop. |
| E-2b | `ports/pc/src/pet_setup.c`, `config.c`, `main.c` | PET > **Setup**: scale (auto, 1-8), filter (sharp/smooth), integer scale, LCD colour correction, volume, frame pacing (audio-synced / strict timer), fast-forward speed (2/4/8x), window-state memory; **Controls** page remaps all 11 keyboard inputs and the 10 gamepad buttons (a key already in use swaps). All stored in `mmbn4.ini`, applied at once, saved on change. |
| E-2c | `pet_setup.c` | **Game version and saves**: Red Sun / Blue Moon choice (applies next start; asks for the ROM then if that version has no cached ROM) and a save overview from the same validator as E-1 (NG+, play time, Souls, Library, zenny). |
| E-2d | `pet_setup.c` | **Check for updates**: only `SDL_OpenURL("https://github.com/comaro-sudo/MMBN-Decomp/releases")` (URL from `git remote get-url origin`, hardcoded). Nothing is downloaded or sent. |

ROM lookup order at start: command-line path, cached ROM of the chosen version, dev fallback (`build/bn4_*_overhaul.gba`, `roms/bn4_*_us.gba`
when run from `MMBN4-Decomp/`), then the first-run screen. Patches are searched in `MMBN4_PATCH_DIR`, next to the exe, `patches/`, the data
folder, `build/release/`, `build/`. `package_pc.py` now adds `patches/` (the two `.bps` and `RELEASE-SHA1.txt`) from `build/release/` when a release was built.

Test hooks added: `--setup DIR ROM` (headless identify + patch + cache), `--pick-rom PATH` and `--launcher-shot FILE` (first-run screen),
`--force-setup`, `--pet-script "FRAME:click:X,Y;FRAME:key:Name"` (drives Setup menus in PET coordinates), `--pet-menu 3..6`.

## Results (ARM64 build, `python ports/pc/build_pc.py`)

- `--setup` with the clean RS and BM ROMs: OK, `verified=1`; the cached ROMs have the same SHA-1 as `flips` + `patch/build.py` output
  (RS 52184af8..., BM bccea25c...). Refused: JP ROM (SHA-1 shown), an already patched ROM, a non-ROM file. Failed with a clear message:
  corrupted `.bps` (patch CRC), a wrong SHA-1 list entry (result not saved), no `.bps` found. Without a list: OK, `verified=0` (BPS CRC only).
- First-run flow in a temp data dir, cwd with no ROMs: a scripted bad pick exits with the message; a scripted good pick (BM) caches the ROM,
  writes `version=1` and starts the game; the next start used the cache directly.
- Settings via `--pet-script`, then a restart: `scale=2 smooth=1 lcd=1 volume=90 pacing=1 ff_speed=8 remember_window=0` were in `mmbn4.ini` and
  the second run came up with the 480x320 window (scale 2). Window rectangles of both windows are written at exit and restored when on screen.
- Controls: remapping A to Q then B to Q swapped (A=Z, B=Q); Up to E; persisted. Gamepad capture is wired to `SDL_EVENT_GAMEPAD_BUTTON_DOWN`
  but could not be exercised without a pad (names round-trip through `SDL_GetGamepadStringForButton`).
- Version page: the imported BN4 save (`ref/saves/...4569.sps` via `--savemgr import` into the temp dir) showed `NG+ 2 36h37m, 6/12 Souls
  190/512 Lib 47940Z`, matching `--savemgr info`. Screenshots were checked by eye and deleted.
- `python patch/test/smoke/smoke.py` (with `MMBN_PY_TOOLS=1`): all PASS. A plain `--test 300` run of the RS ROM still works.

## Notes and open items

- The running game keeps its `.sav` locked, so the overview of the running version is the snapshot taken before the core opened it.
- ~~The cached ROM is not rebuilt when a newer app brings a new `.bps`.~~ Fixed 2026-12-14: see [pc-cache-refresh.md](pc-cache-refresh.md).
- The LCD correction is the common gamma 4.0 -> 2.2 model with a 32-weight channel mix (an approximation, not mGBA's exact table).
- Not tested: the native file dialog and the update link by hand (no UI automation here); they are single SDL3 calls.
