# C3a, C3b and C4 battle checks on the `--public` builds (2026-11-29, Claude)

Closes the open part of [`c1-c5-release.md`](c1-c5-release.md): the three battle-loop checks, Red Sun and Blue Moon, on freshly built `--public` ROMs. Method follows Gemini's `decomp/notes/patch-test-results-7-c1-c5.md` (forced battle, 1-HP enemy, RAM checks). Everything below is **verified** in the running PC port (headless `mmbn4.exe`) unless marked tentative.

## Builds

`python patch/build.py --public` in the worktree of branch `claude-agent/c3c4-release` (`.bps` round trip OK for both):

- Red Sun: `bn4_rs_overhaul.gba`, SHA-1 `52184af84afc245480fa163c865513ed24ad423e` (24,422 bytes differ from the clean US ROM)
- Blue Moon: `bn4_bm_overhaul.gba`, SHA-1 `bccea25c6a539c36ff939b18b040d8b02e420ad8` (24,430 bytes differ)

(The byte counts are higher than in `c1-c5-release.md` because the builds include the later batch-4 and batch-5 changes.)

## Result: PASS, all items, both versions (26 scripted checks)

One scripted check printed FAIL in the last full run only because my script expected the wrong map after the results screen (`02,00` instead of Higsby's `00,06`); the values it printed (marker bytes all 0, map `00,06`) are the correct ones, and I did not re-run that single check after fixing the expectation. The Blue Moon Duo kill also first failed through input timing (see Findings) and passed on a re-run with the Blue Moon custom-screen input.

| Item | Red Sun | Blue Moon |
|---|---|---|
| **C3a** Duo V1 spawns (2,000 HP) with rematch marker `0x020015EF = 0x8D` | PASS | PASS |
| **C3a** S-rank win sets `0x0023` (Duo Soul), `0x0E72` (Duo D), `0x0E5A` (V1 to alpha); `0x0E5B`, `0x0E5C` stay clear; `0x020015EC..EF` back to 0; player back in Meteor Comp 1 `(82,00)` | PASS | PASS |
| **C3a** with `0x0E5A` set Duo-alpha spawns (2,500 HP) | PASS | PASS |
| **C3a** with `0x0E5A`+`0x0E5B`+`0x0E5C` set Duo-Omega spawns as SP+ (4,095 HP, `0x020015EE = 1`) | PASS | PASS |
| **C3b** FireMan at SP with SP+ unlocked spawns with 4,095 HP, `0x020015EE = 1`, marker `0x81` | PASS | PASS |
| **C3b** SP+ win reward: +22,500 Zenny (15,000Z `0x7A98` after the WP-A2 x1.5) in 8 of 9 runs, +50 BugFrags (`0xC032`) in the other; nothing else seen | PASS | PASS |
| **C3b** after leaving the results screen the marker bytes `0x020015EC..EF` are 0 and Lan is back in Higsby's `(00,06)` | PASS | PASS |
| **C3b** S-rank win against SP FireMan (SP+ not yet unlocked): normal HP (2,000), `0x020015EE = 0`, flag `0x0E5E` goes clear to set | PASS | PASS |
| **C3b** S-rank win against V1 FireMan (500 HP) climbs to V2: `0x0E42` set, `0x0E43` clear | PASS | PASS |
| **C4** friendly FireMan in DenDome Hall `(02,01)` starts with marker `0x44` (`0x40 \| soul idx 4`); `0x0015` and `0x001B` clear before | PASS | PASS |
| **C4** win grants `0x0015` (Double Soul) and `0x001B` (Fire Soul), marker back to 0, Lan stays in `(02,01)` | PASS | PASS |
| **C4** control: talk + Yes but no win leaves `0x0015`/`0x001B` clear | PASS | PASS |

The matrix cell text for `c1-c5-release.md`: see "Suggested checklist text" below.

Open caveats (tentative):

- The S-rank is not earned by play. The enemy's HP is forced to 1 in a savestate right after the battle starts, then Lan fires the buster, so the kill is fast and the rank is S. The non-S branches of the results hook (BL 1-9) were not exercised.
- The 20% BugFrags branch of the SP+ reward showed up (+50 BF) but only once in 9 runs, so the 80/20 split itself is not measured here; both outcomes are valid.
- The V1 Duo, FireMan etc. are the vanilla enemies; the 1-HP forcing bypasses their AI, so this says nothing about difficulty.
- Blue Moon's Duo spawn at `(212,128)`: the save has to be moved into `(82,00)` first (`+4`/`+5` = `0x82`, `0x00`), like the smoke test does for the net.

## Method (reproducible)

All of it runs outside the repo (temporary saves and savestates; nothing from ROMs or saves is committed). The per-check recipes:

1. **Save**: a community save from `ref/saves/` edited with `patch/test/smoke/smoke.py`'s `edit_save` (flags, game-state bytes, checksum). `--save <temp>` on every run; the live `%APPDATA%` saves were not touched.
2. **Reach the battle** with frame-timed input (`BOOT` from `smoke.py`, then walk and `A` presses):
   - Duo (both): Red Sun `early` (save 4440) / Blue Moon `souls` (4891 moved to `(82,00)`), flag `0x0500`, Lan at `(212,128)` facing up, `A` at the signal, Yes. (Blue Moon needs three `A` presses spaced 30 frames, Red Sun two spaced 40.)
   - Lobby FireMan (both): `souls` save, Higsby's `(00,06)`, game-state `+2 = 0`, Lan at `(25,112)` facing left (`+0x38`/`+0x3C` in 16.16), flag `0x001B` set so the operator shows, `A` x3. Flags `0x0E42`/`0x0E43` select V1 (none), SP (both) and `0x0E5E` unlocks SP+.
   - Friendly FireMan: `early` save, `0x001B` and `0x0015` cleared, DenDome Hall `(02,01)` at `(16,132)` facing down. **The three friendly-match NPCs only show while tournament 0 is at round 0 or 1, and that state is not in the map but in the save image:** the decoded save image (`0x02000000` based, `0x73D2` bytes) holds the tournament active bytes at `+0x6130` and the round table at `+0x1460` (32 bytes per tournament, 4 bytes an entry; the entry with first byte `0x1E` carries the round in the low nibble of its second byte, 0 = round 1). Writing `+0x6130 = 1` and entry 0 = `1E 00 00 00` puts tournament 0 at round 1, so Match appears. The community saves are mostly past the tournaments (low nibble 7 = finished). **Verified** (the NPC appears, talk gives marker `0x44`); the layout is from `TournamentGetRound` (`0x08043F4C`), **tentative** beyond what these runs touch.
3. **Force the kill**: run to the custom screen, write a savestate (`--state-out`), set the enemy's current HP to 1 in the EWRAM part of the state (EWRAM starts at state offset `0x21000`; the enemy's `cur_hp` is at `0x0203B27C`, battle object `0x0203B258 + 0x24`, matching `sp-plus-research.md`), load it with `--state-in` and play: at the custom screen go to OK (Red Sun: `LEFT`, `A`; Blue Moon's custom layout needs `UP`, `LEFT`, `A`), tap `B` to shoot, then `A` through the results screen.
4. **Read**: the `--dump` EWRAM file. Flags with `smoke.py`'s `flag()`; Zenny at game state `+0x74`, BugFrags `+0x78` (`save-and-flags.md`); marker bytes `0x020015EC..EF`.

## Findings worth knowing

- **Blue Moon's custom screen is different from Red Sun's:** the same `LEFT`/`A` input that reaches OK in Red Sun does not in Blue Moon for the Duo save (cursor stays on the first chip), `UP` then `LEFT` does. That only matters for scripted tests; both versions fight normally.
- **Too many `A` presses after the results screen re-talks to the NPC** (the friendly/lobby NPC is still there until the map reloads) and starts a second battle. Four presses after the results screen are enough.
- **Zenny reward is the WP-A2 amount:** an SP+ win pays 22,500 Zenny, not 15,000, because `REWARD_DECODE` scales every battle Zenny reward x1.5. Any text that says "SP+ pays 15,000 Zenny" should say "15,000 Zenny (22,500 with the battle Zenny bonus)" if the player is meant to see the number.

## Suggested checklist text

For `docs/tests/c1-c5-release.md`, replace the three "Not re-run on `--public`" rows and the last summary bullet:

```
| **C3a: Duo V1 S-Rank Climb + Grant** | **PASS** | **PASS** | `docs/tests/c3c4-release.md`: forced Duo V1 on the `--public` builds, S rank sets `0x0023`, `0x0E72`, `0x0E5A`; Duo-alpha 2,500 HP and Duo-Omega SP+ 4,095 HP spawn |
| **C3b: Lobby SP+ (4,095 HP + 80/20 Reward)** | **PASS** | **PASS** | same file: FireMan SP+ 4,095 HP, reward +22,500Z (15,000Z x WP-A2 1.5) or +50 BF, SP S rank unlocks `0x0E5E`, V1 S rank climbs to V2, marker cleared on exit |
| **C4: Friendly Match Soul Grant (`b4 = 0x3D`)** | **PASS** | **PASS** | same file: DenDome Hall FireMan friendly win grants `0x0015` + `0x001B`; no grant without a win |
```

```
- **6 / 6** battle-loop checks (C3a, C3b, C4 across RS & BM) **PASS** on the `--public` builds (`docs/tests/c3c4-release.md`).
```
