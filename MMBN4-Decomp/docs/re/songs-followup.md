# BN4 songs, follow-up: the unplaced songs and the story fights of 0x15, 0x16, 0x21

Follow-up to [`songs.md`](songs.md) (task `songs-followup`, 2026-11-29). Red Sun US, addresses as in `songs.md`.
Nobody heard anything: names are roles, not track titles. Nothing from ROMs is committed.

Marks: **verified-code** = read in the asm at `HEAD` of `main` or in the ROM tables; **verified-run** = seen in the headless
PC port (vanilla ROM, a community save with game-state bytes edited, `--save` on a temp copy; song read from
`0x02011AA0`, matched against the song table); **tentative** = inferred.

## 1. The new mechanism: cutscene command 0x4A plays a song

`songs.md` looked for `FD 01` text commands and found nothing. The real route is the **cutscene command table**
`BN4_CUTSCENE_COMMANDS` (`0x0802C140`, `code_02`), entry `0x4A` = `sub_0802CD16` (**verified-code**): 3 bytes
`4A lo hi`, the argument read as a signed 16-bit number; `>= 0` calls `BN4_PLAY_MUSIC` (`0x08000568`) with it, `< 0`
(`FFFF`) replays the map's own song (`0x0802BCCC`, `0x0802BD00`). In the decomp asm it is `csc_b2 0x4A, lo, hi`.
The map-script command that does the same (`ms_u16 0x2D`) appears once, with `0xFFFF`, so map scripts never pick a
song of their own. Cutscene command `0x51` (`sub_0802CDEE`, `csc_b2 0x51, record, 1`) starts **story battle record
`record`** (`BN4_STORY_BATTLE`, `0x08007BEC`), so a cutscene script can be matched to a fight.

Scan of every `csc_b2 0x4A` and `csc_b2 0x51` in `code_05.s` and `code_06.s` (`HEAD`), plus every
`movs r0,#n; bl PLAY_MUSIC` immediate in all code files (**verified-code**):

- The only direct immediate songs in code are `0x00`, `0x09`, `0x0E`, `0x19`, `0x1A`, `0x1C`, `0x1D`, `0x1E`, `0x1F`.
- Cutscene songs seen: `01, 03, 05, 07, 08, 09, 0B, 0C, 0D, 0F, 12, 1B, 1F` (plus `FFFF`/`00FF` = map song).
- `0x20` appears in no cutscene script, no direct call, no battle record, no map-music list.

## 2. The songs left open

"Group" for a script = the map group whose data region (between its song list and the next group's) contains the map
script that starts it. The region order is solid but I did not decode the map descriptors, so the group is **tentative**.

| Song | Result | Evidence |
|---|---|---|
| **0x0A** | **Real-world Netopia, group 3 map 5, "VampirManor"** (maps 0-4: Entrance, CenterSquare, WaitingRoom, AirStadium, MelSquar play `0x06`). In every stage list that has group 3 (stages 18, 20, 32, 34, 69-78, 101-114 ...), list `0x0805D864` byte 5. | **verified-code** (table) and **verified-run**: Red Sun save 4440 with game state `(+2,0) (+4,3) (+5,5) (+7,18 or 32)`: player 31 header `0x0811B54C` = song `0x0A`; the PET said `place=03,05 VampirManor`. |
| **0x06** (correction) | Group 3 is **Netopia**: `0x06` is the Netopia theme (not "Overseas city A"). Maps 6 and 7 (also Netopia) play `0x0B`. | **verified-run** (place names of group 3 maps 0-7 from the PC port) |
| **0x01** | Cutscene theme in two long dialogue scenes: script `0x080869C8` (`4A 01 00` after the first lines; map script `0x080719C0`, group `0x8C`) and `0x0808B94C` (`4A 01 00` late in a long scene; map script `0x08067EC6`, group 5 = NAXA / space centre). No battle follows in either. | **verified-code** (scripts); group and scene tentative (text pointers `0x887B1930`/`0x887B13C0` and `0x887C0838`/`0x887C02D4`) |
| **0x0C** | One script, `0x0808CDF8`, a long NAXA scene (group 5, map script `0x08067F42`): `4A 08 00` first, `4A 0C 00` later. No battle. | **verified-code**; scene tentative |
| **0x0D** | Four scripts: `0x0808B790` (group `0x92`, Park, map script `0x0807CDAB`), `0x080921BC` (real-world group 0, ACDC, map script `0x08054E71`), `0x0808CCB8` (`code_05`, beside the `0x0C` scene), `0x0809CA5C` (group `0x94`, Undernet; also plays `0x1B`). A mid-story cutscene theme. | **verified-code**; places tentative |
| **0x1B** | **Boss-introduction cutscene theme.** Every script that starts a Navi boss fight first plays `0x1B`: ShadeMan (record 6, script `0x08086F58`, group `0x80`), LaserMan (91 `0x0808BE08` and 92 `0x0808C118`, group `0x82`), Duo (93 `0x0808C2F4`, 94 `0x0808C480`, group `0x82`), Bass (175 `0x0809C830`, 176 `0x0809C57C`, group `0x94`); also in scripts `0x08086A8C` (group `0x90`), `0x08086E2C` (`0x80`), `0x0809B560` (`0x94`). | **verified-code**: each script has `csc_b2 0x4A, 0x1B, 0x00` and (for the fights) `csc_b2 0x51, record, 1` |
| **0x20** | **No site found.** Not an immediate, not in any cutscene script, not in a story record's song byte (`0x14` x163, `0x15` x52, `0x17` x24, `0x21` x4, `0x16` x2), not in the 26 map-music lists. Probably unused. | **verified-code** (negative result; `FD 01 20` text candidates stay unchecked) |

## 3. Which fights use 0x15, 0x16, 0x21

Record = story record, `BN4_STORY_BATTLES` `0x080FA900`, 12 bytes: `+3` song, `+4` battle mode, `+5` backdrop. Enemy ids
named from `decomp/notes/re06-encounters.md`. All **verified-code** unless marked.

| Song | Records | Fight |
|---|---|---|
| **0x21** | 0, 1, 2, 7 (modes `0x40`-`0x43`) | **Tutorial battles**: Mettaur x2/x3 (records 0-2, started by scripts `0x08085F54`/`0x08086056`, `0x08086097`/`0x0808610E`, `0x0808614F`/`0x080861CE`, group `0x8C`) and 3 MettEX (7). |
| **0x16** | 93, 94 | **The Duo final battle** (93 Duo, 94 DuoOmega; scripts `0x0808C2F4`, `0x0808C480`, group `0x82` Meteor Comp). So `0x16` is the final-boss theme, also used by the rematch. |
| **0x15** | 6, 57 | **ShadeMan** (two fights). |
| | 91 (and 92) | **LaserMan** (91); 92 is in the same script group, mode `0x3B`, its first enemy slot is id `0x01` (role tentative). |
| | 176 (and 175) | **Bass** (176); 175 is started from the Bass script, first slot id `0x01` (role tentative). |
| | 58, 59, 169-174 | first enemy slot id `0x01` (shown as Mettaur in the table); **no cutscene starts them** (probably started through the object path `0x0809D648`, index at `+4`): tentative. |
| | 207-244 | **Tournament opponents**: enemy ids are Soul Navi tiers (207 RollAlpha, 208 RollBeta, 233 ColdManAlpha, 244 ProtoManBeta ...), mode `0x19`, backdrop `0xFF`; fits `docs/re/tournaments.md` (exact order tentative). |
| | modes `0x48`, `0x49` | via `BN4_MODE_SONGS` (`0x08007510`: `14 14 15 15 17 17 17`). |

## 4. Suggested edits for `songs.md`

Replace these table rows:

```
| 0x01 | 6 | Cutscene theme in two long story scenes (cutscene command 0x4A: scripts 0x080869C8 and 0x0808B94C) | verified-code | Cutscene theme A |
| 0x06 | 6 | Real world group 3 = Netopia, maps 0-4 (Entrance ... MelSquar) | verified-run | Netopia |
| 0x0A | 7 | Real world group 3 map 5, Vampire Manor (Netopia), every stage list with group 3 | verified-run | Vampire Manor |
| 0x0C | 8 | One NAXA cutscene (script 0x0808CDF8) | verified-code | Cutscene theme B |
| 0x0D | 7 | Cutscene theme in 4 scripts (0x0808B790, 0x080921BC, 0x0808CCB8, 0x0809CA5C) | verified-code | Cutscene theme C |
| 0x16 | 7 | The Duo final battle (story records 93, 94) | verified-code | Final boss battle |
| 0x1B | 7 | Boss-introduction cutscenes (ShadeMan, LaserMan, Duo, Bass scripts) | verified-code | Boss showdown (pre-battle) |
| 0x21 | 8 | Tutorial battles (records 0, 1, 2, 7; modes 0x40-0x43; Mettaur / MettEX) | verified-code | Tutorial battle |
```

and replace the "Songs still open" bullet in section 4 with: "Still open: `0x20` (no site in code, scripts, battle
records or music lists) and the exact scenes of `0x01`, `0x0C`, `0x0D`. The cutscene command `0x4A` is where to look
(see `songs-followup.md`), not `FD 01`."

## 5. Not done

- No cutscene was played: scripts and map-script regions were read statically. A savestate before each story step
  would settle the scenes of `0x01`, `0x0C`, `0x0D` and the role of the `0x01`-slot records (58, 59, 92, 169-175).
- Only one runtime probe (Vampire Manor, plus the place names of group 3); Blue Moon not re-run (music data is shared).
