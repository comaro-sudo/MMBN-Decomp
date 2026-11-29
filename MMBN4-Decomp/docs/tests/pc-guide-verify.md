# PC port guide check (ports-player-guide.md §9, PC items)

2026-11-29. Task 17. Checked `docs/ports-player-guide.md` against `ports/pc/src/main.c`, `ports/pc/src/config.c`, `ports/common/game.c`, `ports/common/emu_mgba.c`, and headless runs of the main checkout's `build/pc-arm64/Release/mmbn4.exe` (always `--test N --save <temp file>`; no windowed run, so `%APPDATA%\MMBN4Overhaul` was never touched). Key names were checked by calling `SDL_GetScancodeName` / `SDL_GetScancodeFromName` in the shipped `SDL3.dll` (3.4.20) through Python ctypes.

Marks: **verified** = code read or run; **tentative** = not seen in a window.

## Results

| Item | Result |
|---|---|
| Drag a `.gba` onto `mmbn4.exe` | **Verified from code, not by dropping a file.** The port has no drop-event handler. It relies on Windows starting the exe with the file path as `argv[1]`, which is what `find_rom` uses. Headless: `mmbn4.exe "<dir with spaces>\x.gba" --test 3` ran the Blue Moon ROM fine (path with spaces). Dragging a ROM onto an exe makes Windows pass its path as argv[1], so it works. Caveat: dragging onto a *shortcut* or running from a different working folder is the same; dropping a file *onto the open window* does nothing. |
| ROM-not-found message | **Verified in code.** Only when no argument is given and neither `build/bn4_rs_overhaul.gba` nor `roms/bn4_rs_us.gba` exists (relative to the working folder). A message box titled "MMBN4" (and stderr) says: `No ROM found.` / `Usage: mmbn4.exe path\to\rom.gba` / `or run from the repo root with build/bn4_rs_overhaul.gba or roms/bn4_rs_us.gba present.` Exit code 1. |
| "Could not load the ROM." | **Verified in code.** Shown when a path was given but mGBA refuses it. Run: a nonexistent path and the `.bps` patch file both give `emu: <path> is not a ROM mGBA recognises` and exit 2 headless (windowed: that message box). A file with a `.gba` name but wrong contents was not tried. A truncated copy of a ROM still loads (mGBA only needs a GBA header). So "wrong ROM" such as a JP ROM is not rejected here; see the `game_identify` note below. |
| Wrong-region ROM | **Verified in code.** `game_identify` knows only `B4WE` and `B4BE`. Any other code returns the `UNKNOWN` entry ("Unknown game", no RAM addresses), not an error (`common/game.c` lines 57-63): the game would run but the PET shows no data. I did not run a JP ROM, so the runtime effect is from code only. |
| Save name for Blue Moon | **Verified.** The windowed port reads 4 bytes at ROM offset 0xAC. Header bytes: Red Sun `B4WE` (both original and patched), Blue Moon `B4BE` (patched `build/bn4_bm_overhaul.gba` and original `roms/bn4_bm_us.gba`). So the file is `B4BE.sav` (state file `B4BE.state1`). `--test` reports `AGB-B4BE (... Blue Moon (USA))`. |
| Folder | **Verified in code only.** `SDL_GetPrefPath("MMBN4Overhaul","PC")` gives `%APPDATA%\MMBN4Overhaul\PC\`. Not called, because it creates the folder. |
| Default keys | **Verified** against `pc_config_defaults` and `keyboard_keys`: D-pad arrows, A=X, B=Z, L=A, R=S, Start=Return, Select=Backspace, fast forward=Tab. Gamepad: East=A, South=B, Start, Back, shoulders L/R, left stick 4-way (deadzone 16000), right trigger fast forward. F1 PET toggle (ignored in Off-TV), F2 Off-TV, F5 save state, F7 load state, F11 fullscreen, Esc quit. All match the guide. |
| Spelling SDL writes in `mmbn4.ini` | **Verified** with SDL3.dll: X, Z, Return, Backspace, Right, Left, Up, Down, S, A, Tab, then `off_tv=0`. Exactly the guide's list. The file has **two** comment lines (the second is `# Edit key names (SDL scancode names, e.g. X, Z, Return, Space, Tab)`); the guide's block shows one. |
| Names the config accepts | **Verified** with SDL3.dll: case-insensitive (`x`, `return` work). Accepted: `Return`, `Backspace`, `Space`, `Tab`, `Left Shift` (225), `Keypad 1` (89), `Escape`, arrow names. **Not accepted** (silently ignored, default stays): `Enter`, `LShift`. Keypad Enter is `Keypad Enter` (not run). |
| Parsing quirks | **Verified in code.** Spaces around `=` break a line (`key_a = X` is ignored: the key name `key_a ` and value ` X` do not match). Only trailing spaces/CR are trimmed. Lines longer than 127 characters are split. `off_tv` is read with `atoi`, so any non-zero number is on. |
| Non-remappable keys | **Verified in code.** F1, F2, F5, F7, F11, Esc are hard-coded (`SDLK_*`); gamepad buttons are hard-coded; `config.c` has no entries for them. |
| `--save` in a normal run | **Verified in code.** `--save`, `--input`, `--test` etc. are parsed in a normal run, but the windowed save path ignores `--save` and always uses the folder above. So never launch the windowed port for tests. |
| `off_tv` persistence | **Verified in code.** F2 rewrites `mmbn4.ini` at once (all keys + `off_tv`), so a hand edit made while the game runs is overwritten the next time F2 is pressed. |

Not verified (needs a window or hardware): actual drop of a file on the exe icon, the message-box look, F-key behaviour, gamepad behaviour, window placement.

## Exact fixes for `docs/ports-player-guide.md`

1. Section 7, PC, drag-and-drop line. Replace `(you can also drag the .gba onto mmbn4.exe; unverified)` with `(you can also drag the .gba onto mmbn4.exe: Windows passes the path to the program, and the port reads it as the first argument. Dropping onto the open window does nothing)`.
2. Section 7, last paragraph. Replace the PC part with: `Missing ROM: with no path and no ROM in the working folder the PC port shows a box "No ROM found." with a usage line. A file mGBA cannot read (for example the .bps patch itself, or a file that is not a GBA ROM) gives "Could not load the ROM."`. (Wii U / 3DS wording stays unverified.)
3. Section 6, last paragraph. Replace `(unverified for Blue Moon: expected B4BE)` with `(Blue Moon US reads B4BE, so its save is B4BE.sav; patched and original share it)`.
4. Section 5. In the ini block add the second comment line after the first: `# Edit key names (SDL scancode names, e.g. X, Z, Return, Space, Tab)`. Replace the paragraph `(The values written ...)` with: `The names written are exactly the ones above; SDL accepts them in any letter case.`
5. Section 5, key-name bullet. After the list of names add: `Write the Enter key as Return (the name Enter is not recognised; the numeric-pad one is Keypad Enter). Write Left Shift in full, not LShift. Write each line as key=Name with no spaces around the equals sign. Pressing F2 in the game rewrites the whole file, so edit it only while the game is closed.`
6. Section 5, "Only the keyboard is remappable" bullet. Drop `(unverified: none of these appear in the config code)` and write `(checked in the code: they are fixed)`.
7. Section 9 item 4. Replace with: `PC: nothing left except seeing a drag-and-drop and the message boxes in a window (checked in code and in headless runs only).`
8. Section 7, second PC bullet: it is accurate (default files `build\bn4_rs_overhaul.gba`, then `roms\bn4_rs_us.gba`, relative to the working folder). Optionally add: `and the folder you start from matters, not the folder of the exe`.
