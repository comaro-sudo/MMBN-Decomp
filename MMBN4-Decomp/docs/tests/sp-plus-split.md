# SP+ reward split (80% Zenny / 20% BugFrags) and the lower-rank results branches (2026-11-29, Claude, task 15)

Patched `--public` ROMs built in this worktree (`python patch/build.py --public`, base commit `e1c429d`), PC port headless (`mmbn4.exe --test`, temporary saves, nothing from `%APPDATA%` touched). All numbers below are **verified** in the running port unless marked tentative.

## Part 1: the 80/20 split

Hook: `sp_plus_reward_hook` in `patch/src/common/wp_d3_sp_plus.asm`. When `0x020015EE = 1` it calls `GET_RNG`, takes `(rng >> 8) & 0xFF` and pays 50 BugFrags if that is below 51 (51/256 = 19.9%), else 15,000 Zenny (shown in game as 22,500 with the WP-A2 x1.5, see `c3c4-release.md`). Expected: 19.9% BugFrags.

Setup: Red Sun and Blue Moon "souls" saves moved to Higsby's, FireMan's operator, flags `0x001B`, `0x0E42` + `0x0E43` (SP tier) and `0x0E5E` (SP+ unlocked). Battle starts with `0x020015EE = 1`, marker `0x81`, 4,095 HP. Savestate at frame 1700, enemy HP set to 1 in the state (EWRAM `0x0203B27C`), then fire the buster and press A through the results. Outcome read from the game state: Zenny `+0x74`, BugFrags `+0x78`. Every counted run paid exactly one of "+22,500 Zenny, +0 BF" or "+0 Zenny, +50 BF"; nothing else was ever seen.

How the RNG was varied (this matters):

- **Red Sun, natural variation:** shifting the frame at which the kill input starts changes the RNG at the reward, so 100 runs with kill start frames 200..299 are independent enough: **81 Zenny / 19 BugFrags**.
- **Blue Moon, natural variation does not work:** the same 100 runs gave **100 / 0**, and the final RNG word (`0x02001790`) was identical in all of them. In Blue Moon the RNG value at the reward only depends on which inputs were pressed, not when, so the timing sweep is not a sample. This is a property of the forced battle, not of the hook (tentative: a real fight has a lot more RNG calls).
- **Both versions, seeded:** to sample the hook itself, the RNG word was overwritten in the savestate (`0x21000 + 0x1790`) with 100 random 32-bit values per version (fixed Python seeds 2 and 3). Results:

| Version | Valid runs | 15,000Z (22,500 shown) | 50 BugFrags | BugFrag share |
|---|---|---|---|---|
| Red Sun, natural (timing sweep) | 100 | 81 | 19 | 19% |
| Red Sun, seeded RNG | 100 | 82 | 18 | 18% |
| Red Sun, both | 200 | 163 | 37 | 18.5% |
| Blue Moon, seeded RNG | 92 | 70 | 22 | 23.9% |
| Blue Moon, timing sweep | (not a sample, 100 identical) | 100 | 0 | n/a |

Eight further Blue Moon seeded runs paid nothing: the battle did not end (marker `0x81` still set, enemy at 1 HP after 1,600 frames), i.e. the seed changed the fight so the scripted shot missed; they are excluded as failed forcing, not as a reward result (no reward means no reward roll).

Reading: both versions are consistent with 19.9% (Red Sun 37/200, standard deviation about 2.8 points; Blue Moon 22/92, standard deviation about 4.2 points, 0.9 sd above). The code is shared (`RS == BM` apart from the hook address), so the split is the same in both. The 80/20 split is therefore **verified**; a larger Blue Moon sample from real fights is not available headlessly.

## Part 2: lower-rank branches of `lobby_results_hook` (`wp_d3_lobby_rematches.asm`)

Method: same forcing, but the buster shot is delayed by N frames after leaving the custom screen so the Busting Level falls. The rank is not printed; S rank is inferred from the S-only effects (tier flag climb, SP+ unlock), the chip from the pack (chip ids 163/164/165 and so on). Flag numbers: `3650 = 0x0E42`, `3678 = 0x0E5E`.

| Version, tier | Shot delay | Result | Tier flags | SP+ unlock `0x0E5E` | Secret chip | Verdict |
|---|---|---|---|---|---|---|
| RS, V1 (500 HP) | 60 and 600 (S) | win | `0x0E42` set (V1 to V2) | clear | chip 165 | control: climb on S |
| RS, V1 | 1,500 | win | unchanged | clear | chip 165 | no climb |
| RS, V1 | 3,000 | win | unchanged | clear | chip 164 (lower bracket) | no climb |
| RS, V3 (1,500 HP) | 1,200 | win, `0x0E42` set (V3 to SP) | climbed | clear | chip 165 | S-rank at this delay |
| RS, SP (2,000 HP) | 900 | win | n/a | **set** (`0x0E5E`) | chip 165 + 234 | control: S unlocks SP+ |
| BM, V1 | 60 (S) | win | `0x0E42` set | clear | chip 164 | control |
| BM, V1 | 1,500 | win | unchanged | clear | chip 165 | no climb |
| BM, V1 | 3,000 | win | unchanged | clear | chip 163 | no climb |
| BM, V3 | 1,200 | win | unchanged | clear | chip 165 | no climb |
| BM, SP | 1,200 | win | n/a | **clear** | chip 165 | no SP+ unlock |

Zenny and BugFrags were unchanged in every one of these (a normal lobby rematch pays no Zenny; the SP+ 80/20 reward only applies with `0x020015EE = 1`, which these battles did not have since `0x0E5E` was clear). The marker bytes `0x020015EC..EF` were 0 after each finished fight (`0x020015ED` is the speed phase counter and is not cleared by the exit hook; it is harmless).

Conclusion: **a non-S win on a lobby rematch does not climb the tier and does not unlock SP+, and still pays the Secret Chip** by bracket, in Red Sun and Blue Moon, matching the code (`cmp r6, 11; blt @@grant_secret`).

Gaps (tentative): the Red Sun SP-tier (V4) non-S case was not reached: with the shot delayed 1,100 frames or more the forced SP FireMan battle did not end (marker `0x81` stays), so only the S case (delay 900) was seen there; Blue Moon's SP non-S case was reached (delay 1,200). The exact Busting Levels were not read (inferred from S-only effects and chip ids; chip ids 163 to 165 are not mapped to V1..V3 per version here, only that a lower delay gives a higher id or the same).

## Findings worth knowing

- Forcing SP+ wins for statistics works best by overwriting the RNG word in the savestate; shifting input timing is enough in Red Sun only.
- In a savestate-forced battle changing the RNG can change the fight enough to miss the scripted shot (8 of 100 in Blue Moon).

## Reproduce

Scripts were temporary (not committed): the c3c4 recipe (`docs/tests/c3c4-release.md` method, steps 2 to 4) plus: state at frame 1700, HP word to 1 at state offset `0x5C27C`, RNG word at state offset `0x22790`, Blue Moon custom screen input `UP`, `LEFT`, `A` (Red Sun `LEFT`, `A`), B taps every 12 frames, `A` x8 for the results screen.
