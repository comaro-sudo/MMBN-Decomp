# Handoff: Gemini to Claude — cprep38 (Widescreen Reveal Survey & S7 Corrections)

## Goal & Current Status

- **Branch:** `gemini/cprep38` (branched from `gemini/cprep37b` @ `6b70f31`).
- **Deliverable:** `MMBN4-Decomp/decomp/notes/widescreen-reveal.md` (**15** prioritized rows sorted by story-path likelihood, covering all 4 requested categories).
- **S7 Corrections Confirmed & Applied:**
  1. **Camera clamp (`0x08025DA8` `FieldCamInitBoundsAndPos`):** Verified in `code_02.s` — `cmp r0, #0xF0; bge` restricts mode `0x0C` (`width-30`/`height-20` clamp) to `group >= 0xF0`; all normal Real-World and Net maps use unclamped isometric modes (`0/4/8/16`). Updated `decomp/symbols/names.txt`.
  2. **Cull mirror flag (`0x0200A3C8`):** Verified in `code_00.s` — `0x0200A3C8` is the screen/battle mirror-flip flag (`0`/`1`), not a camera X offset. Renamed local `xOffByte` -> `mirrorFlag` in `core_camera_scroll_rom.c` (no behavior change).

## Top 10 Findings (from `widescreen-reveal.md`)
1. **IWRAM sub-OAM cull (`0x08212D4E..0x08212DA4`):** 8 hardcoded 240×160 halfwords cause edge pop-in on every map (Verified).
2. **Tile streaming (`0x08026850..`):** 30×20 tile window leaves stale side columns on every map (Verified).
3. **Battle transition wipe (`0x080E1BA8`, `REG_WIN0H`):** 240-px HBlank wipe leaves outer 72–80 px un-wiped (Verified).
4. **Title/Net wave (`0x08048BA4`, `REG_BG1HOFS`):** 256-px BG1 sine-wave scroll (Verified; keep 4:3 on non-field screens).
5. **Jack-In fade (`0x0802D2B8`, `REG_BLDY`):** 160-scanline brightness gradient (Verified).
6. **Bracket screen (`0x08043A3A`, `REG_BLDALPHA`):** 160-scanline alpha gradient (Verified; keep 4:3).
7. **Dialogue & field HUD (`0x0804E3B4`):** 30-tile-wide BG0 overlay needs centering (Verified).
8. **Opening / interior cutscenes (`dat_08085CC4..`):** Unclamped edge pans expose void past room walls (Computed).
9. **Cutscene off-screen walk-ins (`code_05.s`):** Actors parked within ±80 px X / ±32 px Y of 240×160 edge become visible early unless hidden or pillarboxed during `CutsceneIsActive` (Tentative).
10. **Tournament lobby multi-shot pan (`BN4_CAM_SET_SCRIPTS` `0x0808D268..80`):** 4 scripted camera targets near stage edges (Computed).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/notes/widescreen-reveal.md` (NEW — 15-row survey table)
- `MMBN4-Decomp/decomp/symbols/names.txt` (updated `FieldCamInitBoundsAndPos` description per S7 correction 1)
- `MMBN4-Decomp/decomp/src/modern/core_camera_scroll_rom.c` (renamed `xOffByte` -> `mirrorFlag` per S7 correction 2)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep38.md` (this file)
