# Frequency Tuner, the "No" answer, in-game check (2026-11-29)

Result: **PASS in Red Sun and Blue Moon.** **Verified** in the running game (PC port, headless). Companion to `docs/tests/tuner-bm.md` (Yes path).

## Method

- Build: `python patch/build.py --public` in the worktree; PC port from the main checkout, always `--save <temp file>`.
- Save: `souls` save of each version with `smoke.HIGSBYS_STATE` (Lan in Higsby's), the smoke walk to the Tuner, flags `0x0E58`/`0x0E59` preset to each of the 4 states (00 Auto, 0x0E58 only = Tier 1, 0x0E59 only = Tier 2, both = Tier 3).
- Input: A at frame 1750 (prompt "Tune Tier? Yes No"), RIGHT held 1900-1912 (cursor to No), A at 1960. Final frame 2200.
- Box closed: bottom strip (x 0-240, y 100-160) of the final frame equals that of a run that never talked. Flags read from RAM.
- Soft-lock: after "No", A again (new talk), and UP/RIGHT/LEFT walks.

## Results (both RS and BM, all 4 starting states)

| Check | Result |
|---|---|
| Flags after "No" equal the preset flags (00, 01, 10, 11) | yes, 8 of 8 |
| Cursor on "No" before the answer (screenshot) | yes; flags still unchanged with the prompt open |
| Text box closed after "No" | yes, 8 of 8 |
| A again re-opens the prompt, flags still unchanged | yes, 8 of 8 |
| Lan walks away after "No" (UP, RIGHT, LEFT change the frame) | yes, both versions (DOWN is blocked by the room, same as standing) |

No soft-lock.

## Notes

- Test-method gotcha: the choice ignores the D-pad for a while after the prompt appears. RIGHT at 30 frames after the first A (the gap the Yes test uses) did NOT move the cursor, and B does not cancel; RIGHT at 150 frames after it did. A "No" test with a short gap ends up answering Yes by mistake (A at +60 frames set the flag). Tentative cause: the text is still printing; not investigated in the code.
- Not tested: B as "No" (it does nothing here, in either version).

## Suggested text for `patch/README.md`

- `wp_b2_frequency_tuner.asm` row: append "the \"No\" answer also checked in RS and BM in-game (flags unchanged in all 4 states, box closes, Lan can walk; `docs/tests/tuner-no.md`)".
