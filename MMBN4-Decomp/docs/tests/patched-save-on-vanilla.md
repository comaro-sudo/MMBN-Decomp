# A save made on the patched game, opened in the original ROM (2026-11-29)

Result: **loads and plays in both versions; nothing breaks in what was tested** (Red Sun and Blue Moon). The patched features simply do not exist in the original (no operators, no Tuner, original text), and the lowered shop prices stay in the save. **Verified** in the running PC port (headless `mmbn4.exe`), with the limits listed under "Not covered".

## Method

- Build: `python patch/build.py --public` (RS SHA-1 `52184af8...`). PC port from the main checkout, always `--save <temp file>`; nothing in `%APPDATA%` touched.
- Start save: the `souls` community save of each version (`ref/saves`, 11 Souls RS, 9 Souls BM) with `smoke.HIGSBYS_STATE` (Lan in Higsby's).
- **On the patched ROM, with real in-game saves (Menu, Save, Yes, "Save complete"):**
  1. Talk to the Frequency Tuner, Yes: flag `0x0E58` set (Auto to Tier 1). Saved.
  2. Lobby rematch: FireMan V1 operator, forced battle (enemy HP set to 1 in a savestate, as in `c3c4-release.md`), S rank. Flag `0x0E42` (V1 to V2) set. Saved. In Blue Moon the first attempt ended at rank 10 (no climb) because the savestate was taken too late; with the state taken at the first custom screen the win was S rank.
  3. Soul page change (R on the MegaMan screen) is only screen state: it is not stored in the save, so there is nothing to carry over.
- **On the original (vanilla US) ROM:** load that `.sav`, run 3,200 frames (boot, Continue, Menu, Save, Yes, walk), dump EWRAM, screenshot, decode the re-saved `.sav`.

## Results

| Check | Red Sun | Blue Moon |
|---|---|---|
| Patched save has the Tuner and tier flags after the actions (`0x0E58`, `0x0E42`) | yes | yes |
| Original ROM loads it (title, Continue, field) | PASS | PASS |
| Live flags in the original equal the file's (`0x0E58`, `0x0E42` still set; map Higsby's `(00,06)`; Zenny unchanged) | yes | yes |
| Lan walks and the HUD is normal (screenshot) | PASS | PASS |
| Save again in the original: "Save complete", checksum valid, right version, flags still set | PASS | PASS |
| Extra: Duo Soul flag `0x23` (plus `0x0E72`, `0x0E5A`) set by save edit, original opens the MegaMan status screen and cycles R | no crash, Soul screen normal | no crash, Soul screen normal |

What the player sees in the original: the Frequency Tuner NPC and lobby operators are gone (those are patch scripts; the original rooms are as in the stock game), so the tier flags are inert. The shop stock is part of the save, so the cheaper HP Memory / NaviCust / Unlocker / LocEnemy prices stay (`existing-saves.md`: the original does not re-sync them).

## Not covered (tentative: assumed to behave like the above, but not run)

- A save with the Duo or Grand Prix Power chip in the pack or folder (chips `0x137`, `0x138`; vanilla has no real records for them): not tested; Folder Edit or battle with them in the original may misbehave. Do not rely on it.
- A real 13th-Soul (Duo) fight in the original, the Chip Library with Duo / GP Power, the shop screen after load, battles after load, a full playthrough on the original after loading.
- The private (non-`--public`) build, mGBA, hardware.

## Suggested text for `docs/release-notes-draft.md` ("Upgrading and saves", the "untested" line)

> A save made on the patched game also loads and saves in the original ROM (checked in Red Sun and Blue Moon after Tuner changes, a lobby rematch win and Soul-flag edits): the patch's NPCs and features are just absent there and the lowered shop prices stay. Not tested with Duo or Grand Prix Power in your folder or pack, so don't take those back to the original; keep a backup.
