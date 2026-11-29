# `BN4_MAP_EVENT_POINTS` (RS `0x080A481C`)

Claude, 2026-11-29. **verified** = seen in the asm/ROM (addresses given) or in the running PC port; **tentative** = inferred.

## What it is

A table of **17 clusters of spots in the Internet (net) maps ACDC Area 1 and Park Area 1-3**, used by a repeatable net "cluster" event. Each spot is a small object (ObjectKind5, kind `0x1F`) the init code spawns on the map; the spots of one cluster sit within about 30 units of each other and share a *group* number (`0x00`-`0x10`). When a group is finished, flags `0x98E + group` and `0x110F + group` are set. (**verified** structure; **tentative** what the player does there, see "Open".)

## The data (verified, `code_06`)

Map record, 20 bytes, ended by a zero map word: `{map u32, point list ptr, flag_a, flag_b, flag_c}`.
`map` = group in the low byte, map id in the next byte (the PET's `place=` confirms the names, seen in the PC port):

| map | place | list | flag_a / flag_b | flag_c | groups |
|---|---|---|---|---|---|
| `0x0090` | ACDC Area 1 (`90,00`) | `0x080A48B8` | `0x98A` / `0x98B` | `0x9B4` | 0-3 (3, 3, 3, 5 points) |
| `0x0092` | Park Area 1 (`92,00`) | `0x080A4930` | `0x98C` / `0x98D` | `0x9B5` | 4-8 (4, 2, 6, 6, 8 points) |
| `0x0192` | Park Area 2 (`92,01`) | `0x080A4A08` | `0x98C` / `0x98D` | `0x9B6` | 9-0xC (6, 6, 6, 10; z = 64 for 9-0xB) |
| `0x0292` | Park Area 3 (`92,02`) | `0x080A4AF0` | `0x98C` / `0x98D` | `0x9B7` | 0xD-0x10 (8, 3, 6, 10) |
| `0x0088`, `0x0188`, `0x0588` | Lan's HP, Mayl's HP, Castillo HP (`88,00/01/05`) | `0x080A4BD0` (empty) | `0x98A`/`0x98B` and `0x98C`/`0x98D` | 0 | none |

The three HP maps have an empty list: with flag_a set and flag_b clear they just run the "arm" path with no spawns. (Their role is **tentative**.)
Point record, 8 bytes: `{x s16, y s16, z s16, group u8, index u8}`; group `0xFF` ends the list. Coordinates are net-map world units, spawned as 16.16 (`<<16`). `index` is the point's number inside its group (0-9).

## Readers (verified)

- **`MapEventPoints_Init` `0x080A4BD8`**: called from the map scripts of those net maps (op `ms_set_ptr_pair dat_080A4BD9`: `0x080701E8` ACDC Area 1; `0x0807030C`, `0x08070454` and the Park ones `0x080774D4`, `0x0807CD54`, `0x0807D078`, `0x0807D33C`). It clears flags `0x9A0-0x9AF`, finds the map, requires flag_a set and flag_b clear (else sets `0x110F`-`0x111F`), and per point: if flag_c is clear and flag `0x98E + group` is set (group already done) it sets `0x110F + group` and spawns nothing; otherwise it clears `0x98E + group` and spawns `ObjectKind5_Spawn(0x1F, x, y, z, group<<8 | index)`. At the end it clears flag_c and starts two tile animations (`0x080A4564`, `0x080A457C`). So **flag_c = "reset: respawn every cluster"**, and `0x98E + group` = "cluster done".
- **`MapEventPoints_CountGroup` `0x080A5184`**: counts the points of group `[r5+2]` whose flag `0x9A0 + index` is still clear into `[r5+3]` (the spots left to deal with in the cluster).
- Group-done flags in the real-world map scripts (`code_05`): `0x98E-0x991` (ACDC groups 0-3, script `0x0807760B`), `0x992-0x996` (Park 1, `0x0807D069` area), `0x997-0x99A`, `0x99B-0x99E`: each script starts cutscene `dat_080971F8` with the group number as its argument, unless that group's flag is set. (**verified** the flag/cutscene pairing; the 4/5/4/4 split matches the group counts above.)
- Entry flags: map scripts `0x0807025A` (ACDC) and `0x080704E4`-area (Park) write a net jack-in descriptor (`0x0200B6D8 = 0x18018401` / `0x18058401`) only when flag `0x985` and `0x09B8`/`0x09B9` are clear and `0x98A`/`0x98B` (ACDC) or `0x98C`/`0x98D` (Park) are clear. So `0x98A/0x98C` ("event on") are set by the story, `0x98B/0x98D` ("event finished"), `0x9B8/0x9B9` ("event skipped"). **tentative** on the exact meaning of each.

## The event's own code (verified, `code_06` `0x080A4CEE`-`0x080A5270`)

Cutscene `0x080971F8+` calls two native routines: `0x080A4CCC` (clear `0x9A0-0x9AF`) and `0x080A4CEE` (the event loop, a 14-state machine, table `0x080A4D10`). Its parameter record is `dat_080A45AC` + `0x20 * group` (17 records, `0x216` bytes): a camera/player position pair, a sprite id and a sound. Seen in the loop:

- a gauge (`[r5+8]`, 0-`0x6400`) fills at a random speed from `dat_080A47CC` (4 speeds per record, `[r7+5]` picks the row) and drains again (`0x080A5108` / `0x080A5130`); reaching 100 plays sound `0x123`;
- hits take Lan's/MegaMan's HP (`state+0x20`) down by `dat_080A5064` = `{1, 3, 6, 0xFF}` by the playthrough tier, never below 1 (`0x080A5018`);
- each spot found sets the first clear flag in `0x9A0-0x9AF` and decrements the count; when all are found `0x080A4FD6` sets `0x98E + g` and `0x110F + g`;
- text boxes come from `OpenCustomDialogue` (`0x0804E3B4`) with the codes in `dat_080A47EC`.

## Open (tentative)

The mechanic reads like a "scan the area, find the hidden spots" side event, one cluster per story step (the real-world map scripts start cluster 0-3 in order at consecutive story values, `ms_jump_if_u8 0x0F, 0x1F..0x22`), but I could not name it from the code. Attempt in the PC port: with `0x98A` set (and with `0x985` too) and Lan at (150, 200) in ACDC Area 1, no spot objects appeared; the event is armed from the real-world side (jack-in descriptor above), so a test needs the story route. Screenshots not kept.
Needs: play the real-world map that carries script `0x0807760B` (progress `0x56`/`0x57` dispatch) and watch the first cutscene, or read its text (`csc 0x3A` pointers `0x887DF838`/`0x887DF2DC`).

## Proposed names

`BN4_MAP_EVENT_POINTS` -> `BN4_NET_CLUSTER_POINTS`; `MapEventPoints_Init` -> `NetClusters_Spawn`; `MapEventPoints_CountGroup` -> `NetClusters_CountLeft`; `sub_080A4CCC` -> `NetClusterEvent_Reset`; `sub_080A4CEE` -> `NetClusterEvent_Run`; `dat_080A45AC` -> `BN4_NET_CLUSTER_PARAMS`; `dat_080A4D10` -> `BN4_NET_CLUSTER_STATES`; `dat_080A5064` -> `BN4_NET_CLUSTER_HP_COST`.

## Main-session note (2026-11-29, tentative)

The clues fit a "put out the fires in the net with the Water Gun" event:
- the gate item `0x69` decodes like "WaterGun";
- each point costs HP (`{1, 3, 6}` by tier);
- it has a timing gauge;
- the spots come in clusters, one cluster per story step, on ACDC and Park Areas.

To confirm, play the story step at progress `0x56`/`0x57` or read the cutscene text. The symbols keep their neutral names until then.

**Update 2026-11-29: a FireBstr fire event, verified from text** (`docs/tests/fire-event.md`).
- Cutscene `dat_080971F8` shows Lan telling MegaMan to put the fire out with the "FireBstr" and to press B when the water-power gauge is full.
- So the item is FireBstr (`0x6A`), not the Water Gun (`0x69`).
- The points are fires, and each cluster is one fire site.
- Still not seen on screen.
- Proposed names (for `names.txt` once the regeneration is merged): `BN4_FIRE_EVENT_POINTS`, `FireEvent_SpawnFires`, `FireEvent_CountLeft`, `FireEvent_Reset`, `FireEvent_Run`, `cs_FireEvent`.

**Correction (2026-11-29, `docs/re/code06-tables.md`):** the fire-event parameter table `dat_080A45AC` is 17 records × `0x20` = `0x220` bytes, starting at `0x080A45AC`. The `0x216`-byte `incrom` at `0x080A45B6` is the same table minus its first 10 bytes, which the cutscene decoder mis-read as a `csc_ptr2`.
