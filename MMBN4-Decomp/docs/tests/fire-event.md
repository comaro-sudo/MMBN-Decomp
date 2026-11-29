# Fire event: what `BN4_MAP_EVENT_POINTS` is

Claude agent (task 10), 2026-11-29. **verified** = read from the text archives of the player's ROMs (TextPet, scratch copy in the temp folder, nothing committed) or the asm at HEAD; **tentative** = inferred. No emulator run: I read the text and did not reach the story step in the PC port.

## Result

**Verified: it is a fire-fighting event in the Net.** The cutscene `dat_080971F8` (the one that runs `NetClusterEvent_Run` `0x080A4CEE`, see `docs/re/map-event-points.md`) loads its text through `csc 0x3A` with RS pointer `0x887DF838`, which is TextPet archive `0x7DF838` (RS, 7 scripts, index `mmbn4rs-us.tpi`, pointer `0x097206`). The BM copy is `0x887DF2DC`, archive `0x7DF2DC`, same 7 scripts (`mmbn4bm-us.tpi`). The scripts, in English (US ROMs):

| script | speaker | what it says (paraphrase, a few words quoted) |
|---|---|---|
| 0 | Lan | asks MegaMan if the "FireBstr" is ready |
| 1 | Lan | tells MegaMan to use the "FireBstr" to put out the fire; then: hit the B Button when the water power gauge is full |
| 2 | MegaMan | "How's that?!" (after a gulp) |
| 3 | MegaMan | "It's working great!" |
| 4 | MegaMan | "Full power!" |
| 5 | none | the roaring flames are attacking MegaMan |
| 6 | Lan | tells MegaMan to get the "FireBstr" ready |

Archive `0x7DF800` (1 script, cutscene pointer `0x097190`, another cutscene of the same family) has Lan saying he sends MegaMan his "FireBstr". The same family appears in archive `0x7DC664` (script 6, Lan asks if MegaMan still has the "FireBstr") and archive `0x766814` script 117 (Lan: use the FireBstr to put out the fire, "we must stop them").

This matches every clue in the asm:

- **Gauge (0-`0x6400`) that fills and drains**: the "water power gauge". Pressing B when it is full is the hit (sound `0x123` at 100).
- **HP cost `{1, 3, 6, 0xFF}`**: "the flames attack MegaMan" (script 5).
- **Clusters of spots, group done sets `0x98E + g`**: each cluster is a patch of fire on the net map; the player puts out every spot (`0x9A0-0x9AF` flags, one per spot).
- The four real-world map scripts that start cluster 0-3 in order are the four fires of ACDC (and the 4/5/4/4 split for Park 1-3).

## The item name: tentative

The event's tool is called **"FireBstr"** in the text. The key-item name table (archive `0x7571A0`, `mmbn4s` scripts) has `"WaterGun"` at script 105 (`0x69`) and `"FireBstr"` at script 106 (`0x6A`). The main-session note decoded the gate item `0x69` as "WaterGun". Both names exist, so the event is **not** a "Water Gun" event by its text; it is a "FireBstr" (Fire Blaster; translated text calls it a water-power tool) event. Which of the two the cutscene scripts give or take (`csc_b2 0x2F, 0x06/0x07, 0x69` in `code_06`, two spots near the cutscenes after `0x080971F8`) is **tentative**: the opcode's meaning (give/take key item?) is not confirmed and the two items may be a pair (one for each cluster set). I did not check item `0x6A`'s readers.

## Proposed names

Keep the neutral cluster names from `docs/re/map-event-points.md`, but the event is now known, so the better names are:

| current proposal | better |
|---|---|
| `BN4_NET_CLUSTER_POINTS` | `BN4_FIRE_EVENT_POINTS` |
| `NetClusters_Spawn` | `FireEvent_SpawnFires` |
| `NetClusters_CountLeft` | `FireEvent_CountLeft` |
| `NetClusterEvent_Reset` | `FireEvent_Reset` |
| `NetClusterEvent_Run` | `FireEvent_Run` |
| `BN4_NET_CLUSTER_PARAMS` | `BN4_FIRE_EVENT_PARAMS` |
| `BN4_NET_CLUSTER_STATES` | `BN4_FIRE_EVENT_STATES` |
| `BN4_NET_CLUSTER_HP_COST` | `BN4_FIRE_EVENT_HP_COST` |
| `dat_080971F8` (cutscene) | `cs_FireEvent` |

## Open questions

- Not seen in play: no screenshot of the spots, the gauge or the on-screen fire. Reach it by playing to progress `0x56`/`0x57` (or the route that sets `0x98A`), with the real-world script `0x0807760B`.
- Item `0x69` vs `0x6A` role (above).
- What the "arm" flags `0x98A/0x98B/0x9B8/0x9B9` mean in story terms is still tentative.
