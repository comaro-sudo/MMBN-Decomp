# Tasks for parallel Claude agents, batch 6 (written by the main Claude session, 2026-11-29)

The main session is regenerating `MMBN4-Decomp/decomp/asm/` right now: **don't edit anything in `decomp/`, and read its asm only with `git show HEAD:MMBN4-Decomp/decomp/asm/<file>`** (also `decomp/symbols/names.txt`, `decomp/include/*.inc`).

## Rules for you

- You work in your own git worktree (`C:\proyectos\MMBN-wt\<task>`) on branch `claude-agent/<task>`. Commit there, one commit per task, staged by explicit path. Don't push and don't merge.
- **Edit only the one output file your task names.** Everything else is read-only. If another file needs a change, write the exact suggested text in your report.
- Read first: `AGENTS.md`, `HANDOFF.md`, `MMBN4-Decomp/docs/README.md`, and the docs your task names.
- **Never commit ROM bytes**, saves, savestates, screenshots, audio, game text dumps or build outputs. Keep temporary files in your system temp folder.
- **Never touch the live PC saves** in `%APPDATA%\MMBN4Overhaul\`. Use `--save <temp file>` with every `mmbn4.exe` run.
- Use the main checkout's PC port: `C:\proyectos\MMBN-Decomp\MMBN4-Decomp\build\pc-arm64\Release\mmbn4.exe`.
  - Headless use: `--test N --input "frame=KEY,..." --save f.sav --dump ram.bin --shot out.bmp --state-in/--state-out`. It prints `place=` with the PET's area name.
  - Build patched ROMs in your own worktree with `python patch/build.py --public` (from `MMBN4-Decomp/`).
  - `patch/test/smoke/smoke.py` has helpers for editing saves (`edit_save`, with `flags`, `clear` and `state`), driving menus and reading RAM.
  - `docs/re/chip-keys.md` explains how to put a chip into a folder.
  - `docs/tests/c3c4-release.md` explains how to force battles with savestates.
- Many agents run at once: keep each emulator run short (`--test` frames as low as works) and don't run more than one at a time yourself.
- Web research: cite every source with its URL and read date, note its licence, and mark what you couldn't confirm. Never send personal information to any site.
- Mark facts as **verified** (code with addresses, or seen in the running game) or **tentative**.
- Your final message: what you did, the commit id, results, open questions, and any text the main session should paste elsewhere.

## The tasks

| # | Name | Output file | Task |
|---|---|---|---|
| 1 | `songs-followup` | `docs/re/songs-followup.md` | `docs/re/songs.md` left songs `0x01`, `0x0A`, `0x0C`, `0x0D`, `0x1B`, `0x20` unplaced, and didn't say which story fights use `0x15`, `0x16`, `0x21`. Find them with the RAM-probe recipe in that doc (song player header `0x02011AA0`): forced battles, cutscenes, menus |
| 2 | `encounter-rates` | `docs/re/encounter-rates.md` | `BN4_ENCOUNTER_RATES` (`code_01` `0x080189E8`, 352 B: 16 bytes per net group, one per map, "its rate's class, 7 none"). Readers, what each class means in steps or chance, a table per map, and a proposed data macro |
| 3 | `coll-masks` | `docs/re/coll-masks.md` | `BN4_COLL_MASKS` (`code_01` `0x08012660`, 512 B). Readers, layout, meaning, proposed macro |
| 4 | `ds-tail` | `docs/re/ds-tail.md` | `dat_08018F10` (`code_01`, 448 B right after `BN4_DS_POWERS`; record-like, ends `0x01234567 0x89ABCDEF`). Readers, layout, meaning |
| 5 | `m4a-tables` | `docs/re/m4a-tables.md` | `code_10` `0x0810FA34` and `0x081105C4` (504 B each, near the m4a C code in `decomp/src/m4a_*.c`). Are they m4a tables (frequency or scale tables, as in other decomps)? Readers, layout, and whether pokeemerald-style names fit |
| 6 | `code06-tables` | `docs/re/code06-tables.md` | `code_06` opaque blocks `0x080AFE34` (826 B), `0x080A45B6` (534 B), `0x080A2564` (504 B), `0x080A3DCC` (400 B). For each: readers, layout, meaning, a proposed macro |
| 7 | `code05-tables` | `docs/re/code05-tables.md` | `code_05` opaque blocks `0x08075559` (767 B) and `0x080820D0` (616 B), plus `0x080892C3` (865 B, pointer-rich: script bytecode?). Readers, layout, meaning |
| 8 | `misc-tables` | `docs/re/misc-tables.md` | `code_01` `0x0801EB58` (472 B), `code_00` `0x0800C240` (429 B), `code_09` `0x0810379C` (340 B), `code_03` `0x08049B08` (360 B). Readers, layout, meaning |
| 9 | `panel-types-ingame` | `docs/tests/panel-types-ingame.md` | `docs/re/panel-types.md`: confirm panel types 5–10 in-game. Force story records 178 (layout 32), 191 (layout 128) and 89 (layout 80), plus layouts 48, 96, 112 and 145 if you can. Screenshot each battle and name the panels |
| 10 | `fire-event` | `docs/tests/fire-event.md` | `docs/re/map-event-points.md`: is it a Water Gun fire event? Reach the story step at progress `0x56`/`0x57` (or set its flags), see the spots on screen, read the cutscene text (`docs/re/map-event-points.md` has pointers) |
| 11 | `navicust-colours` | `docs/tests/navicust-colours.md` | `docs/re/navicust-programs.md`: confirm the colour order (especially Red vs Blue) on the NaviCust screen of a save with parts, and which program each of a few groups is |
| 12 | `chip-trader` | `docs/tests/chip-trader.md` | `docs/re/chip-code-lists.md`: confirm a Chip Trader stands on each of the 4 maps (Higsby's, ColosseumAve, Elec Town2, BlackEarth2). Use it once on the PC port and record its name, cost and UI |
| 13 | `tuner-no` | `docs/tests/tuner-no.md` | The Frequency Tuner's "No" answer in both versions: flags unchanged, box closes, no soft-lock (`docs/tests/tuner-bm.md` tested Yes only) |
| 14 | `patched-save-on-vanilla` | `docs/tests/patched-save-on-vanilla.md` | The release notes say "untested". Make a save on the patched ROM (after a few patched actions: a Soul page change, a Tuner change, a lobby rematch win), then load it in the original ROM. Does it load, and what breaks? Both versions |
| 15 | `sp-plus-split` | `docs/tests/sp-plus-split.md` | Measure the SP+ reward split (80% Zenny / 20% BugFrags) over at least 50 forced SP+ wins per version, and check the lower-rank branches of the results hook (a non-S win on a lobby rematch: no tier climb) |
| 16 | `readme-es-review` | `docs/tests/readme-es-review.md` | Compare `docs/player-readme-es-draft.md` with the English `docs/player-readme-draft.md` line by line: missing or outdated sentences, numbers, names. List exact fixes (don't edit the READMEs) |
| 17 | `pc-guide-verify` | `docs/tests/pc-guide-verify.md` | `docs/ports-player-guide.md` §9 lists unverified items. Verify the PC ones you can headlessly (or from the source in `ports/pc`, `ports/common`): drag-and-drop, the ROM-not-found message, the save folder name for Blue Moon, the keys. Give exact fixes for the guide |
| 18 | `bn6f-survey` | `MMBN6-Decomp/plan/bn6f-survey.md` | B6-0 prior art (`MMBN6-Decomp/plan/README.md` §3). Read github.com/dism-exe/bn6f: what it builds (Falzar only, or Gregar too), its build method, size, how many symbols are named, its licence status, recent activity, contributors to contact. Facts only |
| 19 | `bn5-resources` | `MMBN5-Decomp/plan/resources.md` | Public resources for a BN5 (Team ProtoMan / Team Colonel) decomp: disassemblies, RAM maps, text and script formats, chip and enemy tables, save format, tools. Same format as `MMBN1-Decomp/plan/resources.md` |
| 20 | `bn3-resources` | `MMBN3-Decomp/plan/resources.md` | The same for BN3 (White / Blue) |
