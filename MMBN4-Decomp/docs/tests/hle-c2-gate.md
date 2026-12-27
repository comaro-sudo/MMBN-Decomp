# Plan C-2 exit gate: `--diff` over the corpus plus a PET menu run (2026-12-26)

The gate is row C2-gate of [plan/decomp/06-agent-batches.md](../../plan/decomp/06-agent-batches.md): "`--diff` over all corpus runs plus a new PET menu run, passing 100%". The two proofs are described in [hle-c1.md](hle-c1.md): `--hle check` compares every call of a hook's C with the asm, and `--diff` runs a plain core and a hooked core side by side and compares memory every frame.

## Result

| Run | `--hle check` (141 hooks) | `--diff --hle all` (139 hooks) |
|---|---|---|
| Red Sun walk, 3,300 frames | 0 bad | converged: 12 divergent frames (6..2185), identical from 2186 on |
| Blue Moon battle, 5,500 frames | 0 bad | converged: 10 divergent frames (6..848), identical from 849 on |
| Red Sun forced battle, 4,000 frames | 0 bad | converged: 36 divergent frames (6..802), identical from 803 on |
| Red Sun PET menu, 6,000 frames | 0 bad | converged: 27 divergent frames (6..4586), identical from 4587 on |
| Blue Moon PET menu, 6,000 frames | 0 bad | converged: 37 divergent frames (6..5852), identical from 5853 on |

With the run-mode set `all`, the gate passes. `all` installs 139 hooks: it leaves out `LZ77UnCompVram` and `LZ77UnCompWram`, which run in `--diff` only by name ([hle-c2.md](hle-c2.md)). `--hle check` covers all 141.

**With all 141 named, the Red Sun PET run does not converge.**

| Run, `--diff` | Hooks | Result |
|---|---|---|
| Red Sun PET | all 141 by name | **diverged** from frame 6 (3,577 divergent frames) |
| Red Sun PET | `LZ77UnCompWram` alone (114 calls) | **diverged** from frame 184 (3,573 divergent frames) |
| Red Sun PET | the other 139 (`all`) | converged |
| Blue Moon PET | all 141 by name | converged: 68 divergent frames (6..5852) |
| Blue Moon PET | `LZ77UnCompWram` alone | converged: 54 divergent frames (184..5852) |

So the one hook responsible is `LZ77UnCompWram`. This is the known limit: its cycle charge is a fit, not mGBA's per-access cost. `LZ77UnCompVram` is not called in these runs. All 141 names were not tried on the other three runs.

## What `--hle check` did not compare

"0 bad" covers the compared calls only. Declined calls run the asm alone:

| Run | Functions reached | Calls | Compared and matching | Declined |
|---|---|---|---|---|
| Red Sun walk | 26 | 127,506 | 124,243 | 3,263 |
| Blue Moon battle | 68 | 290,873 | 285,398 | 5,475 |
| Red Sun forced battle | 66 | 222,487 | 218,517 | 3,970 |
| Red Sun PET | 33 | 88,357 | 78,883 | 9,474 |
| Blue Moon PET | 35 | 89,638 | 80,171 | 9,467 |

In the PET runs almost all declined calls are `CopyWords` (5,975 of 5,982 in Red Sun) and, in Blue Moon, `CopyBytes` (5,677 of 5,813).

## Hooks only the PET runs reach

The first three runs reach 68 functions. The PET runs add three, with the same counts in Red Sun and Blue Moon, all matching:

| Function | Calls per PET run |
|---|---|
| `BcdTime` | 21 |
| `SpriteObj_EnableMosaic` | 458 |
| `SpriteObj_GetMosaic` | 458 |

That makes 71 of 141 functions reached by the game across the five runs.

## The PET run

Red Sun and Blue Moon take the same input. It opens these screens (frame numbers are approximate):

| Frames | Screen |
|---|---|
| 1,300 | PET menu (START) |
| 1,370..2,500 | Chip folder: scroll, second folder, "Edit folder", the pack, scroll, swap two chips in the pack |
| 2,500..2,640 | SubChip: scroll |
| 2,700..3,300 | Library: scroll, then the MegaChip, GigaChip and Secret tabs |
| 3,350..3,650 | MegaMan status: both panels, then the delete-time records |
| 3,700..4,630 | Navi Customizer: program list, one program on the grid, quit |
| 4,650..5,450 | E-Mail: read the newest mail, scroll the list |
| 5,500..5,720 | Key Item: scroll |
| 5,750..5,900 | Comm. (left at "Want to save your progress?", nothing saved) |
| 5,980 | back in the overworld |

The Red Sun run ends in Lan's Room and the Blue Moon run in WaterComp (net), under `--hle check` too. Each screen was confirmed once with `--shot` in a run without hooks.

## Inputs, saves and frame counts

Saves and the forced-battle ROM are local test files, referred to by name and not committed. Each run uses a fresh copy of its save.

### Red Sun walk (ACDC Town)

ROM `bn4_rs_us.gba`, save `rs_souls.sav`, 3,300 frames.

```
600=START,606=,700=A,706=,800=A,806=,900=A,906=,1000=A,1006=,1300=DOWN,1500=LEFT,1800=UP,2100=RIGHT,2400=DOWN+LEFT,2700=UP+RIGHT,3000=
```

### Blue Moon battle (net walk, random battle)

ROM `bn4_bm_us.gba`, save `bm_souls.sav`, 5,500 frames.

```
600=START,606=,700=A,706=,800=A,806=,900=A,906=,1000=A,1006=,1300=RIGHT,1500=LEFT,1700=RIGHT,1900=LEFT,2100=RIGHT,2300=LEFT,2500=,3000=A,3006=,3060=A,3066=,3120=A,3126=,3180=A,3186=,3240=A,3246=,3300=A,3306=,3360=A,3366=,3420=A,3426=,3480=A,3486=,3540=A,3546=,3600=A,3606=,3660=A,3666=,3720=A,3726=,3780=A,3786=,3840=A,3846=,3900=A,3906=,3960=A,3966=,4020=A,4026=,4080=A,4086=,4140=A,4146=,4200=A,4206=,4260=A,4266=,4320=A,4326=,4380=A,4386=,4440=A,4446=,4500=A,4506=,4560=A,4566=,4620=A,4626=,4680=A,4686=,4740=A,4746=,4800=A,4806=,4860=A,4866=,4920=A,4926=,4980=A,4986=,5040=A,5046=,5100=A,5106=,5160=A,5166=,5220=A,5226=,5280=A,5286=,5340=A,5346=,5400=A,5406=
```

### Red Sun forced battle

ROM `rs_forced.gba (patched Red Sun)`, save `rs_early.sav`, 4,000 frames.

```
600=START,606=,700=A,706=,800=A,806=,900=A,906=,1000=A,1006=,1500=A,1506=,1560=A,1566=,1620=A,1626=,1680=A,1686=,1740=A,1746=,1800=A,1806=,1860=A,1866=,1920=A,1926=,1980=A,1986=,2040=A,2046=,2100=A,2106=,2160=A,2166=,2220=A,2226=,2280=A,2286=,2340=A,2346=,2400=A,2406=,2460=A,2466=,2520=A,2526=,2580=A,2586=,2640=A,2646=,2700=A,2706=,2760=A,2766=,2820=A,2826=,2880=A,2886=,2940=A,2946=,3000=A,3006=,3060=A,3066=,3120=A,3126=,3180=A,3186=,3240=A,3246=,3300=A,3306=,3360=A,3366=,3420=A,3426=,3480=A,3486=,3540=A,3546=,3600=A,3606=,3660=A,3666=,3720=A,3726=,3780=A,3786=,3840=A,3846=,3900=A,3906=
```

### Red Sun PET menu

ROM `bn4_rs_us.gba`, save `rs_souls.sav`, 6,000 frames.

```
600=START,606=,700=A,706=,800=A,806=,900=A,906=,1000=A,1006=,1300=START,1306=,1370=A,1376=,1450=DOWN,1456=,1470=DOWN,1476=,1490=DOWN,1496=,1510=DOWN,1516=,1530=DOWN,1536=,1550=DOWN,1556=,1570=RIGHT,1576=,1640=DOWN,1646=,1660=DOWN,1666=,1680=DOWN,1686=,1700=LEFT,1706=,1770=A,1776=,1830=A,1836=,1910=DOWN,1916=,1930=DOWN,1936=,1950=DOWN,1956=,1970=RIGHT,1976=,2040=DOWN,2046=,2060=DOWN,2066=,2080=DOWN,2086=,2100=DOWN,2106=,2120=DOWN,2126=,2140=A,2146=,2220=DOWN,2226=,2240=DOWN,2246=,2260=A,2266=,2340=B,2346=,2420=B,2426=,2500=DOWN,2506=,2520=A,2526=,2600=DOWN,2606=,2620=DOWN,2626=,2640=B,2646=,2720=DOWN,2726=,2740=A,2746=,2820=DOWN,2826=,2840=DOWN,2846=,2860=DOWN,2866=,2880=DOWN,2886=,2900=RIGHT,2906=,2970=DOWN,2976=,2990=DOWN,2996=,3010=RIGHT,3016=,3080=RIGHT,3086=,3150=LEFT,3156=,3220=B,3226=,3300=DOWN,3306=,3320=A,3326=,3400=RIGHT,3406=,3460=LEFT,3466=,3520=DOWN,3526=,3540=A,3546=,3620=B,3626=,3700=A,3706=,3880=DOWN,3886=,3900=A,3906=,3980=DOWN,3986=,4000=A,4006=,4080=B,4086=,4160=B,4166=,4250=A,4256=,4310=A,4316=,4370=LEFT,4376=,4400=A,4406=,4560=B,4566=,4640=DOWN,4646=,4660=A,4666=,4740=A,4746=,4820=B,4826=,4880=B,4886=,4940=B,4946=,5000=B,5006=,5060=B,5066=,5120=B,5126=,5180=B,5186=,5240=B,5246=,5300=DOWN,5306=,5320=DOWN,5326=,5340=DOWN,5346=,5360=DOWN,5366=,5380=B,5386=,5460=DOWN,5466=,5480=A,5486=,5560=DOWN,5566=,5580=DOWN,5586=,5600=DOWN,5606=,5620=DOWN,5626=,5640=B,5646=,5720=DOWN,5726=,5740=A,5746=,5820=B,5826=,5900=B,5906=
```

### Blue Moon PET menu

ROM `bn4_bm_us.gba`, save `bm_souls.sav`, 6,000 frames.

```
600=START,606=,700=A,706=,800=A,806=,900=A,906=,1000=A,1006=,1300=START,1306=,1370=A,1376=,1450=DOWN,1456=,1470=DOWN,1476=,1490=DOWN,1496=,1510=DOWN,1516=,1530=DOWN,1536=,1550=DOWN,1556=,1570=RIGHT,1576=,1640=DOWN,1646=,1660=DOWN,1666=,1680=DOWN,1686=,1700=LEFT,1706=,1770=A,1776=,1830=A,1836=,1910=DOWN,1916=,1930=DOWN,1936=,1950=DOWN,1956=,1970=RIGHT,1976=,2040=DOWN,2046=,2060=DOWN,2066=,2080=DOWN,2086=,2100=DOWN,2106=,2120=DOWN,2126=,2140=A,2146=,2220=DOWN,2226=,2240=DOWN,2246=,2260=A,2266=,2340=B,2346=,2420=B,2426=,2500=DOWN,2506=,2520=A,2526=,2600=DOWN,2606=,2620=DOWN,2626=,2640=B,2646=,2720=DOWN,2726=,2740=A,2746=,2820=DOWN,2826=,2840=DOWN,2846=,2860=DOWN,2866=,2880=DOWN,2886=,2900=RIGHT,2906=,2970=DOWN,2976=,2990=DOWN,2996=,3010=RIGHT,3016=,3080=RIGHT,3086=,3150=LEFT,3156=,3220=B,3226=,3300=DOWN,3306=,3320=A,3326=,3400=RIGHT,3406=,3460=LEFT,3466=,3520=DOWN,3526=,3540=A,3546=,3620=B,3626=,3700=A,3706=,3880=DOWN,3886=,3900=A,3906=,3980=DOWN,3986=,4000=A,4006=,4080=B,4086=,4160=B,4166=,4250=A,4256=,4310=A,4316=,4370=LEFT,4376=,4400=A,4406=,4560=B,4566=,4640=DOWN,4646=,4660=A,4666=,4740=A,4746=,4820=B,4826=,4880=B,4886=,4940=B,4946=,5000=B,5006=,5060=B,5066=,5120=B,5126=,5180=B,5186=,5240=B,5246=,5300=DOWN,5306=,5320=DOWN,5326=,5340=DOWN,5346=,5360=DOWN,5366=,5380=B,5386=,5460=DOWN,5466=,5480=A,5486=,5560=DOWN,5566=,5580=DOWN,5586=,5600=DOWN,5606=,5620=DOWN,5626=,5640=B,5646=,5720=DOWN,5726=,5740=A,5746=,5820=B,5826=,5900=B,5906=
```

Commands, with a run's values filled in:

```
mmbn4.exe <rom> --test <frames> --hle check --save <copy of save> --input "<input>"
mmbn4.exe <rom> --diff <frames> --hle all --save <copy of save> --input "<input>"
```

## Rerun with all 141 hooks after the LZ77 fix (2026-12-26)

On `main` at `54c4499` (exact LZ77 cost, [hle-c2-lz77.md](hle-c2-lz77.md), so `--hle all` now includes both LZ77 wrappers, plus the cprep2, b11 and cprep3 merges):

| Run | `--hle check` | `--diff --hle all` (141 hooks) |
|---|---|---|
| Red Sun PET menu, 6,000 frames | 0 bad | converged: 27 divergent frames (6..4586) |
| Blue Moon PET menu, 6,000 frames | 0 bad | converged: 37 divergent frames (6..5852) |

The Red Sun divergence from frame 6 seen above is gone. With the three runs of the main gate also converged on that build, **the C-2 exit gate is met with every hook included**.

## Rerun with all 141 hooks after the LZ77 fix (2026-12-26)

On `main` at `54c4499` (exact LZ77 cost, [hle-c2-lz77.md](hle-c2-lz77.md), so `--hle all` now includes both LZ77 wrappers, plus the cprep2, b11 and cprep3 merges):

| Run | `--hle check` | `--diff --hle all` (141 hooks) |
|---|---|---|
| Red Sun PET menu, 6,000 frames | 0 bad | converged: 27 divergent frames (6..4586) |
| Blue Moon PET menu, 6,000 frames | 0 bad | converged: 37 divergent frames (6..5852) |

The Red Sun divergence from frame 6 seen above is gone. With the three runs of the main gate also converged on that build, **the C-2 exit gate is met with every hook included**.
