# Frequency Tuner in Blue Moon, in-game check (2026-11-29)

Result: **PASS in Blue Moon** (and re-confirmed in Red Sun). **Verified** in the running game (PC port headless).

## Method

- Build: `python patch/build.py --public`; ROMs `build/bn4_{rs,bm}_overhaul.gba`.
- PC port: main checkout `build/pc-arm64/Release/mmbn4.exe`, always with `--save <temp file>`.
- Save: `souls` save of each version (`ref/saves/...22565` RS, `...4891` BM) with `smoke.HIGSBYS_STATE` (Lan placed in Higsby's), then the smoke walk to the Tuner (`BOOT + ",1200=LEFT,1500=DOWN,1700="`).
- Because one headless run reads RAM only at its end, each step of the cycle was a separate run that starts with the flags of that step preset in the save (`0x0E58`/`0x0E59` = 00, 01, 10, 11) and then talks once: A presses at frames 1750, 1780, 1810 (gap 30: talk, Yes, close).
- "Text box closed": the bottom screen strip (x 0-240, y 100-160) of the final frame equals the same strip of a run without talking. With only the first A (prompt open) the strip differs (the "Tune Tier? Yes No" box shows).

## Results (flags `0x0E58`/`0x0E59`, before -> after one "Yes")

| Version | Auto -> | T1 -> | T2 -> | T3 -> |
|---|---|---|---|---|
| Blue Moon | 00 -> 01 (Tier 1) | 01 -> 10 (Tier 2) | 10 -> 11 (Tier 3) | 11 -> 00 (Auto) |
| Red Sun | 00 -> 01 | 01 -> 10 | 10 -> 11 | 11 -> 00 |

All 8 steps: flags changed as above, the flags are unchanged while the prompt is still open, and the text box is closed after the answer (no soft-lock). The existing smoke check `python patch/test/smoke/smoke.py -k tuner` also passes (RS and BM Auto -> Tier 1).

## Notes

- The earlier "Blue Moon loads an empty room" caveat is obsolete: `HIGSBYS_STATE` sets Lan's position as well, and the room loads normally in BM.
- Timing: with a 30-frame gap, 3 A presses are enough (talk, Yes, close message); a 4th A starts a new conversation and re-opens the prompt (don't read "box open" after 4 A presses as a bug). With a 20-frame gap and 4 presses (the smoke check) the flag is also set.
- Only the "Yes" path was cycled; the "No" answer (jump to entry `0x0F`) was not re-tested here.

## Suggested text for `patch/README.md` (main session applies)

- Status table row `tuner` (line ~55): replace "Red Sun only: the Blue Moon save edit that moves Lan into Higsby's loads an empty room" with "RS and BM (the save edit moves Lan into Higsby's in both)".
- `wp_b2_frequency_tuner.asm` row (line ~108): replace "**PASS in-game** (RS, PC port): ..." tail "Blue Moon not yet checked in-game (the smoke-test save edit loads an empty room there)" with "**PASS in-game in Blue Moon too** (full cycle Auto, Tier 1, 2, 3, Auto, flags 00/01/10/11/00, box closes each time; `docs/tests/tuner-bm.md`)", and start the result with "**PASS in-game** (RS and BM, PC port)".
