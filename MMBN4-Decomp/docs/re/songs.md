# BN4 songs: number, where the game plays it, a descriptive name

Red Sun (US) addresses; Blue Moon has the same song numbers (the music data is shared, only the code is shifted).

Confidence marks:
- **verified-code**: seen in the asm at that address.
- **verified-run**: the PC port (`mmbn4.exe`, vanilla ROM, community save with game-state bytes edited) was run, and the
  MusicPlayerInfo of m4a player 31 (`BN4_MUSIC_PLAYER`, `0x02011AA0`, `+0` = the song header pointer, matched against the
  song table) and the save block's "last song" byte (`+0x19`) were read.
- **tentative**: inferred.

**Nobody heard anything**: no audio was played, so every name below is a role ("where it plays"), not an official track title.

## 1. The song table (verified-code, read from the ROM)

- `XRomLayout.song_table` at RS `0x08155FF8`, 8 bytes a song: `{song header ptr, u16 player, u16 player}`.
  Songs `0x00`-`0x21` (34 songs) are real music: all on m4a player 31, headers in `0x0811xxxx`-`0x0812xxxx`.
- Songs `0x22`-`0x63` (so also `0x30`) are **empty**: they all point at one dummy header (`0x08156E40`, 0 tracks).
  The sound effects start at `0x64`. So "0x00-0x30" is really 0x00-0x21 plus 15 unused numbers.
- Everything that plays music goes through `BN4_PLAY_MUSIC` (`0x08000568`: r0 = song, `0xFF` stops; it remembers the song
  in the save block `+0x19` and skips it if already playing) or `PlaySoundEffect` (`0x08000560`, the same queue).
  `0x08000586` is the "again" variant (no check).

## 2. How the game picks the song

1. **Map music** (verified-code `0x0802BCCC`, verified-run): the game reads `BN4_MAP_MUSIC` (`0x0802AFD0`) at index
   **save block `+7`**, the story-stage byte (18 early in the game, 37 after the credits in the saves tried). It is not
   4 lists but a table of about 123 pointers (only 26 distinct lists; most slots are 0) of 8-byte entries
   `{map group, ptr}`; the ptr leads to one song byte per map id of that group (the group's map data follows the bytes).
   A group missing from the list leaves the song alone (byte `0xFF`): the map script or the previous song carries on.
2. **Battles** (verified-code `0x08007498`-`0x080074C0`): song = byte `+3` of the battle record, except in battle modes
   `0x46` and up where `BN4_MODE_SONGS` (`0x08007510`: `14 14 15 15 17 17 17`) gives it; `0xFF` keeps the map song.
3. **Win / loss** jingles: `0x080071F6` (win) and `battle_lost` `0x08007252`.
4. **Screens** (`MainSubsystemJumpTable`, `0x0800032C`) start their own song.
5. **Scripts and dialogue**: text command `FD 01 lo hi` (`ScriptCmd_soundStopBGM`, really "play song", handler
   `0x08050084`), `FD 0A` (`soundPlayAreaBGM`: replays the map song), `FD 0B` (`soundFadeInBGM`), `FD 05` (fade out).

## 3. Table

Trk = number of m4a tracks in the header (verified-code).

| Song | Trk | Where it plays | Evidence | Descriptive name |
|---|---|---|---|---|
| 0x00 | 7 | Title screen (from the Capcom logo until START) | verified-run (frames 400-760: player 31 = song 0) | Title theme |
| 0x01 | 6 | no code or map site; only candidate `FD 01 01 00` text commands (15 byte matches in the script region) | tentative | Cutscene / story theme A |
| 0x02 | 8 | Real world group 0 map 0 (ACDC Town outside), early-game stage lists | verified-run (save 4429, stage 18) | ACDC Town |
| 0x03 | 8 | Real world group 0 maps 1-6 (Lan's house, rooms, Higsby's); also what plays right after Continue | verified-run | ACDC Town, homes |
| 0x04 | 8 | Real world group 1 (Elec Town 1/2, Square) | verified-run | Electopia |
| 0x05 | 8 | Real world group 2 (Den Dome area), stage lists 3 and up | verified-run (group 2 map 0) | Den City / Dome |
| 0x06 | 6 | Real world group 3 in the lists of stage 32 and up | verified-code (table), not run | Overseas city A (tentative) |
| 0x07 | 8 | Real world group 4 (Colosseum, Yum Land, NetFrica, Sharo ... in the name table) | verified-code (table), not run | Overseas city B (tentative) |
| 0x08 | 6 | Real world group 5 (NAXA / space centre), stage lists 0, 2, 32, 34, 35 | verified-code (table); in a run with an early save groups 5/0-3 played nothing new | NAXA / space centre |
| 0x09 | 7 | Tournament bracket screen (`BN4_BRACKET_SONG_SITE` `0x08043A50`) and main subsystem 15 (`0x080406B0`) start | verified-code | Tournament bracket |
| 0x0A | 7 | no site found; one `FD 01 0A 00` candidate | tentative | Cutscene theme (unknown) |
| 0x0B | 6 | **Every real-world map after the story ends** (stage 37: groups 0-5 all 0x0B) and many middle-stage lists | verified-run (Red Sun save 4462: groups 0, 1, 2, 5, every map) | Peaceful real-world / post-game theme |
| 0x0C | 8 | no site; 2 `FD 01 0C 00` candidates | tentative | Cutscene theme (unknown) |
| 0x0D | 7 | no site; 1 `FD 01 0D 00` candidate | tentative | Cutscene theme (unknown) |
| 0x0E | 2 | Main subsystem 3 (`0x0802989C`), first state `0x080298E0`; only 2 tracks, so a short jingle | verified-code; screen unidentified | Short jingle for a menu screen |
| 0x0F | 7 | Net group 0x80 (Elec Tower comps) | verified-run | Elec Tower comp |
| 0x10 | 8 | Net group 0x81 (ToyRobo comps) | verified-run | ToyRobo comp |
| 0x11 | 8 | Net group 0x82 (Meteor comps) | verified-run | Meteor comp |
| 0x12 | 8 | Net groups 0x88, 0x8C, 0x8D, 0x8E, 0x90-0x93 (ordinary cyberworld: comps, ACDC, Town, Park, Yum Land / Netopia / NetFrica / Sharo areas) | verified-run for all of those groups | Cyberworld (main net theme) |
| 0x13 | 8 | Net group 0x94 (Undernet 1-6) | verified-run | Undernet |
| 0x14 | 8 | **Normal battle**: 163 story battle records, all 3693 random-encounter records, battle modes 0x46/0x47 | verified-code | Battle (normal) |
| 0x15 | 8 | Battle: 52 story records (6, 57-59, 91, 92, 169-176, 207-244) and battle modes 0x48/0x49 | verified-code; which fights: tentative (207-244 look like a tournament series) | Battle (tough / special) |
| 0x16 | 7 | Battle: story records 93 and 94 | verified-code; which fight: tentative | Battle (special boss A) |
| 0x17 | 7 | Boss battle: 24 story records (13, 14, 22, 30, 31, 36, 46, 47, 63-71, 76, 97, 103, 104, 120, 132, 137, 161, 168) and battle modes 0x4A-0x4C (the tournament's carry song) | verified-code | Boss / Navi battle |
| 0x18 | 6 | Battle won, normal result (`0x080071F6`: `movs r2,#0x18`) | verified-code | Victory jingle |
| 0x19 | 7 | Battle lost (`battle_lost` `0x08007252`) when the battle mode is 0x46 or more | verified-code | Defeat jingle (tournament modes) |
| 0x1A | 6 | Main subsystem 6 (`0x08048AF0`), second state at counter 0xAF (`0x08048B58`) | verified-code; screen not identified | Mid-screen fanfare (unidentified screen) |
| 0x1B | 7 | no site; 2 `FD 01 1B 00` candidates | tentative | Cutscene theme (unknown) |
| 0x1C | 8 | Main subsystem 14 (`0x0811012C`, code_10) start `0x08110150`, right after it reads the Library counts | verified-code; "Library" is tentative | Library / data screen |
| 0x1D | 8 | NaviCust opening (`navicust_opening` `0x08047828`) and the screen of `0x0804158C` | verified-code | NaviCust |
| 0x1E | 6 | Alternative win jingle (`0x080071F6` when a flag bit is clear: `movs r2,#0x1e`) and a loss in mode 0x44 (`0x08007290`) | verified-code | Alternative victory / loss jingle |
| 0x1F | 8 | Free Tournament won (`0x08045310`, after a countdown; `free_tournament_won`) | verified-code | Tournament won fanfare |
| 0x20 | 8 | no site found | tentative (`FD 01 20 00` byte matches are all in the code region: false positives) | Unused or script-only |
| 0x21 | 8 | Battle: story records 0, 1, 2, 7 (the first fights, enemy ids 0x40-0x43) | verified-code; which fight: tentative (tutorial-like) | Special first battles |
| 0x22-0x63 | 0 | none (empty header `0x08156E40`; includes 0x30) | verified-code | Unused |

## 4. Notes and open questions

- The `BN4_MAP_MUSIC` comment in `names.txt` ("four lists by the game state's +7") should read: the index is the stage
  byte `+7` of the save block, the table has about 123 slots and 26 distinct lists (verified-code and verified-run: with
  stage 18 the real world played 2/3/4/5, with stage 37 it played 0x0B everywhere).
- Net groups 0x83-0x87, 0x89-0x8B and 0x8F (boss rooms, cutscene maps, HP areas) are in no list: their song comes from
  scripts. Verified-run: entering them changed nothing (`+0x19` stayed 0xFF).
- The `FD 01` byte matches are weak (the pattern also appears inside code and compressed data); they only say "a script
  may play this song", never where.
- Songs still open: 0x01, 0x0A, 0x0C, 0x0D, 0x1B, 0x20 (script-played, no route found), and which fights use 0x15, 0x16,
  0x21. A RAM probe on `0x02011AA0` during the real cutscenes or forced battles would settle them.
- Recipe: with `patch/test/smoke/smoke.py`, `s.save(ver, kind, state=((4, group), (5, map)))`, run 1700 frames with `BOOT`,
  read `ram[0x11AA0:0x11AA4]` and look it up in the song table. A map that does not exist for the save's mode (real vs
  net) hangs the port: use a 20 s timeout.

**Follow-up 2026-11-29 (`docs/re/songs-followup.md`):** scripts play songs with **cutscene command `0x4A`** (`csc_b2 0x4A, lo, hi`; `FFFF` = the map's own song), not `FD 01`.
- **Now placed:**
  - `0x0A`: VampirManor.
  - `0x06`: group 3, which is Netopia (maps 0-4).
  - `0x1B`: boss-introduction cutscenes.
  - `0x16`: the Duo final battle.
  - `0x21`: tutorial battles.
  - `0x15`: ShadeMan, LaserMan, Bass and the tournament opponents.
  - `0x01`, `0x0C` and `0x0D` are cutscene themes; the scripts are known, the scenes aren't.
- **Probably unused:** `0x20` (no site found).

The follow-up doc has replacement rows for this table.
