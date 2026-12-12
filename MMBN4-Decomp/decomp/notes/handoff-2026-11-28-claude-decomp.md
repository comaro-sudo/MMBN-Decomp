# Claude decomp handoff (2026-11-28)

Follows `handoff-2026-11-27-claude-decomp.md` (read its "Regeneration pipeline" section first).

## Goal & Current Status

- **m4a sound data at the end of `code_10`** (verified: `make -B compare` OK for RS and BM):
  - **What it is:** RS `0x08113CB8`–`0x08120000` (BM `+0x14`). This is the first part of the sound data, which continues into the incbin'd data region. It holds:
    - the build-date string (RS `Apr 16 2004 14:40:18`, BM `14:36:29`);
    - waveform samples;
    - the track sequences and headers of 18 songs (`0x01`–`0x1B`).
  - **Before:** one opaque `incrom` per version, under `.if VERSION_BM`.
  - **Now:** one shared source.
    - The 18 headers are labelled `song_NNN`, from the song table at RS `0x08155FF8`, and their tracks `song_NNN_K`.
    - The 1,365 internal pointers (GOTO/PATT targets, header track lists) are `.4byte <label>`.
    - The 18 voicegroup pointers are `.4byte 0x0815XXXX + SEG_BM_DELTA * VERSION_BM`.
    - Waveform headers that the data region points to are labelled `wave_XXXXXXXX`; other targets `dat_XXXXXXXX`.
  - **What stays `incrom`:** every other byte (samples and sequences are game audio data).
  - **Tool:** `tools/emit_m4a_song_ptrs.py`. `code_10` is hand-maintained, so the tool is a no-op once it has run (a marker comment). It isn't in `regen.sh`: if `code_10` is ever regenerated, run it after.
- **Coverage:** 86.5% → **87.0%** (`code_10` 40.3% → 46.5%). The rest of that block is audio bytes and stays `incrom` by rule.

- **NaviCust program-part shapes** (`code_03`, RS `0x0804620C`, BM `+8`, 2,952 B; verified both compares):
  - 118 shapes of 5×5 cells, emitted as `ncp_shape 0b00100, …` (one 5-bit row each, so the source shows the outline), plus 2 B of padding.
  - Read through `BN4_NAVICUST_PROGRAMS` (RS `0x0804563C`, 189 × 16 B records; words `+8`/`+0xC` point at shapes) and `NaviCustGetProgram` (`0x08046D9C`).
  - The 90 referenced shapes now have real labels; they were linker externs before.
  - Tool: `tools/emit_ncp_shapes.py` (in `regen.sh`); macros in `include/data_macros.inc`; 3 new `names.txt` lines.
- **Battle-field panel layouts** (`code_00`, RS = BM `0x0800A424`, 1,776 B; verified both compares):
  - 148 layouts of 3 rows × 6 panels (4 bits each), emitted as `field_layout 0x222222, 0x223232, 0x232322` (digits in column order).
  - `BattleLoadFieldLayout` (`sub_080091BC`) copies one into the panel array at `0x0203AD90`.
  - Panel values 0 and 2–10 aren't named yet (2, the most common, is the normal panel).
  - Tool: `tools/emit_field_layouts.py` (in `regen.sh`).
- **`u16` row tables** (`code_01`, RS = BM; verified both compares; tool `tools/emit_u16_rows.py`, in `regen.sh`):
  - `BN4_CHARGE_TIMES` (`0x080180B8`): 108 rows of 5.
  - `BN4_DS_POWERS` (`0x08018B48`): **44** rows of 11, not 20 as the CE description says.
  - The 448 B after `BN4_DS_POWERS` are another structure: record-like, ending `0x01234567 0x89ABCDEF`. They stay `incrom` as `dat_08018F10`, not decoded.
- **Sine table** (`code_00`, RS = BM `0x08005D98`–`0x08006098`; verified both compares):
  - 384 `s16` = `int(256·sin(2πi/256))`, with three labels into it: `BN4_SIN_TABLE`, `BN4_COS_TABLE` (+64 entries), `BN4_NEG_SIN_TABLE` (+128).
  - `tools/emit_sine_table.py` computes the values and asserts they equal both ROMs (in `regen.sh`).
- **`BN4_MAP_EVENT_POINTS`** (`code_06`, RS `0x080A481C`, BM `+0xC`, 956 B; verified both compares):
  - 7 per-map records `{map, point list, 3 flags}` plus a terminator, then 5 lists of `{x, y, z, group, index}` points.
  - Readers: `MapEventPoints_Init` (`0x080A4BD8`) and `MapEventPoints_CountGroup` (`0x080A5184`). Probably a collect-the-items net event; not traced further.
  - Tool: `tools/emit_map_event_points.py`, with macros.
- **`BN4_PROP_SPRITES`** (`code_06`, RS `0x080AE050`, BM `+0xC`, 888 B; verified both compares, 2026-11-29):
  - 74 static overworld props, emitted as `prop_sprite`: sprite, animation, priority, OAM mask, palettes, and the flag that shows them.
  - Read by `PropSprite_Update` (`0x080AE3C8`, object kind 5, type 0).
  - Tool: `tools/emit_prop_sprites.py` (in `regen.sh`).
- **Full `regen.sh` run with every new emitter** reproduces the committed tree; both compares OK (`1dc3586`).
- **Batch-5 research merged** (`docs/re/`): chip keys, the Chip Trader pools (`BN4_CHIP_CODE_LISTS`), NaviCust program records, panel types, map event points. These are inputs for the next tables and names.
- **`BN4_NAVICUST_PROGRAMS` as `ncp_program` records** (189; fields from `docs/re/navicust-programs.md`; verified both compares, 2026-11-29). Tool: `tools/emit_ncp_programs.py`.
  - **Exception to the incrom-only rule:** `disasm.py` emits this table as 756 plain `.word` lines.
  - The tool finds them by label, checks every word against both ROMs, and rewrites them. A second run is a no-op.
- `names.txt`: the Chip Trader routines (`docs/re/chip-code-lists.md`).
- **Map scripts with version-specific flags** (`63454bd`, full `regen.sh`, both compares OK, 87.9%). `emit_map_scripts.py` writes a flag that differs per version as `0xRS+0xD*VERSION_BM`.
  - That decodes the post-game group-04 scripts (flags `0x0520`–`0x0523`, BM +5) and others in `code_05`.
  - Through them it decodes the `0x0808C888` cutscene block. Small `incrom` gaps remain.
- **Names** (2026-11-29):
  - `BN4_MAP_MUSIC` re-described: indexed by the story stage, 26 lists (`docs/re/songs.md`).
  - The map event points are the **FireBstr fire event**, verified from its cutscene text: `BN4_FIRE_EVENT_POINTS`, `FireEvent_SpawnFires`, `FireEvent_CountLeft`, `cs_FireEvent`.
- **Warp tables of 16 map groups** (`tools/emit_warps.py`, in `regen.sh`; both compares OK, 2026-11-29). There are 230 `warp` records in per-map lists, found from the 18 group-setup routines that store `table[map]` at `[[sl+0x14]+0x14]`.
  - The tool takes over the bogus one-byte `ms_end` decodes the map-script emitter makes at each list start.
  - Left alone: root `0x0805CF5C` (`code_04b`), which differs between versions, and the homepages (`emit_hp_links.py`).
  - Record layout: `docs/re/code05-tables.md`.
- **More tables from the batch-6 research** (each tool is in `regen.sh`; both compares OK, 2026-11-29):
  - `BN4_ENCOUNTER_CHANCE` / `BN4_ENCOUNTER_RATES` (`emit_encounters.py`);
  - `BN4_COLL_MASKS` (`emit_coll_masks.py`, `coll_region`);
  - `BN4_NAVI_WAIT` (`emit_navi_wait.py`);
  - the drop-pick block (`emit_drop_picks.py`);
  - `BN4_SPAWN_SPOTS` (`emit_spawn_spots.py`). It replaces a bogus cutscene decode; it is a no-op if that decode changes.
- **Also done (2026-11-29):**
  - `BN4_FIRE_EVENT_PARAMS`;
  - `BN4_SHOP_ROW_MAPS` (built from their formula);
  - the battle-folder templates;
  - follower paths 0-22;
  - the 8 roam scripts (parsed and boundary-checked);
  - `BN4_MARKER_PATHS`;
  - in `code_10`: `BN4_DRIFT_SPEED_*` (run-length `.fill`) and `BN4_SLIDE_SCRIPT` (`slide_*` macros), with `tools/emit_code10_tables.py`. `code_10` is hand-maintained: the tool ran once and is a no-op afterwards; it is not in `regen.sh`.

  Each has its own `emit_*.py` in `regen.sh`. A full `regen.sh` reproduced the tree after the first 11 of these emitters (`8ef65a5`); coverage is now 88.7%.
- **Still to do from `docs/re/`:**
  - follower paths 23-26 and the `{ptr, weight}` pick lists of `dat_080A3D68`, which the generic decoders read as cutscene/anim lines.
- **Batch 7 (2026-12-12): 12 agents decoded opaque tables. Coverage 89.0% → 91.0%** (1,073,522 / 1,179,456 B).
  - Tools: `tools/emit_b7_01.py` … `emit_b7_12.py`, macros in `include/b7_NN.inc` (included at the end of `data_macros.inc`), names in `names.txt`. Task sheet: `docs/tasks-claude-agent-2026-11-29b.md`.
  - **Run order in `regen.sh` matters:** b7-10 runs before b7-09. b7-09 skips its `dir_rec` span when b7-10 has decoded it as `mv_step`.
  - **A full `regen.sh` reproduces 91.0%:** both compares OK; the only diff is name comments (`540102a`). It needed one fix: b7-08 now accepts its label with the name comment `disasm.py` adds once `names.txt` names it. Other exact-text emitters can break the same way when a new name is added: re-run `regen.sh` after adding names.
  - **Left `incrom` on purpose** (agents' reports list each): graphics (tilemaps, palettes, OAM frames, tiles), text, audio, and blobs with no established structure.
- `tools/emit_script_gaps.py` (strict gap-filler, 68 unreferenced scripts): `fd9e231`.

## Key Decisions & Constraints

- **The delta is set in both builds.** `SEG_BM_DELTA` is set in both builds (`incrom` only applies it under `VERSION_BM`). Any constant that should shift in BM only must be written `X + SEG_BM_DELTA * VERSION_BM`. The first build missed this: RS failed at the 18 voicegroup words.
- **How pointers were found.** An RS word that points into the block, whose BM copy points 0x14 further, is a pointer. The tool asserts there are no overlaps, and that every header track pointer is among them.

## Modified & Relevant Files

- `decomp/asm/code_10.s` (end of file); new `decomp/tools/emit_m4a_song_ptrs.py`.

## Open Issues / Blockers

- The song labels are named by number only. The game's own song ids (`BN4_PLAY_MUSIC`, `BN4_MAP_MUSIC`) could give them names later.
- The voicegroups and the rest of the songs are in the data region (`rom.s` `.incbin 0x120000`), outside the decomp.

## Immediate Next Steps

1. Remaining single tables (from the 2026-11-27 handoff):
   - `code_05` `0x0808C71A` (1,374 B);
   - `code_01` `dat_08018F10` (448 B after `BN4_DS_POWERS`).
2. Several other mid-size blocks are BG tilemaps (`0x08022660`, `0x0802E810`, `0x08048CAC`): graphics, they stay `incrom`.
3. `code_05` `0x0808C71A` (1,374 B): cutscene bytecode with no seed label. It needs a seed for `emit_cutscene_scripts.py`, not a table emitter.
4. ~~`BN4_CHIP_CODE_LISTS`~~: the Chip Trader's prize pools (`docs/re/chip-code-lists.md`); add the remaining proposed names from that doc to `names.txt`.

## Remaining opaque blocks, ranked (survey of HEAD, 2026-11-29)

1. **Pointer-rich bytecode the script emitters missed:**
   - `code_05` `0x0808C71A` (1,374 B) and `0x080892C3` (865 B);
   - `code_04d` `0x0806A645` (491 B) and `0x0806CE2C` (405 B);
   - `code_05` `0x08072E50` (388 B);
   - `code_06` `0x0809E47F` (337 B).

   **Status:** the first is reached from two post-game map scripts that differ per version only in their flags (RS `0x0520`/`0x0522`, BM `0x0525`/`0x0527`). `emit_map_scripts.py` now writes such flags as `0xRS+0xD*VERSION_BM`. A full `regen.sh` with that change was running at the time of writing: check its result and which of these blocks it decoded.
2. **Known tables with a clear shape:**
   - `code_01` `BN4_ENCOUNTER_RATES` (`0x080189E8`, 352 B = 22 net groups × 16, one byte per map);
   - `BN4_COLL_MASKS` (`0x08012660`, 512 B);
   - `dat_08018F10` (448 B, after `BN4_DS_POWERS`).
3. **Probably tilemaps** (graphics, they stay `incrom`): `0x08039004`, `0x08038B54`, `0x08022660`, `0x0802E810`, `0x08048CAC`, `0x080E1698`, `0x08017DDC`.
4. **Unclassified** (`other`, 400–830 B):
   - `code_06` `0x080AFE34`, `0x080A45B6`, `0x080A2564`, `0x080A3DCC`;
   - `code_05` `0x08075559`, `0x080820D0`;
   - `code_10` `0x081105C4`, `0x0810FA34` (504 B each, near the m4a code: possibly m4a tables);
   - `code_01` `0x0801EB58`;
   - `code_00` `0x0800C240`.
