# Chip Trader in game, check of `docs/re/chip-code-lists.md` (Claude, 2026-11-29)

Result: **partial.** The machine, its name, its cost and its UI are **verified** in the running game (Elec Town2, Blue Moon, PC port headless). That a trader stands on each of the other three maps (Higsby's, ColosseumAve, BlackEarth2) was **not** confirmed in play (see "Not confirmed").

## Method

- PC port: main checkout `build/pc-arm64/Release/mmbn4.exe`, vanilla ROMs from `roms/`, always `--save <temp file>` (copies made with `smoke.py`'s `Smoke.save`, never the live saves), `--test N --input ... --shot`.
- Save: the community Blue Moon save `mega-man-battle-network-4.5779` (see `docs/tests/existing-saves.md`: it was saved inside the Chip Trader screen). It loads straight into the trader screen, game state map `(01,01)` = Elec Town2 (**V**, read from the save block).
- Everything below was seen on screenshots of the final frame of a run; each step is its own run with the keys up to that point.

## Verified (Elec Town2, Blue Moon, vanilla ROM)

- **Name**: the screen title is "CHIP TRADER". The in-game machine is a red vending-style machine on the pavement outside the shop, with Lan facing it after you leave the screen (B closes it). So `ScriptCmd_startBugFragTrader`'s chip branch is the Chip Trader. **V**
- **Cost**: no Zenny and no BugFrags are asked. You pay **10 chips** from your pack. **V**
- **UI**:
  1. Left list: your pack ("Pack", chip name, code, MB, quantity); right list: the chips you offered. Counter "n/10" at the top.
  2. A moves one copy of the highlighted chip to the right list (a chip with quantity 2 can be added twice); UP/DOWN move; B takes the last offer back; RIGHT shows the chip card; R/L change page (R went to the Cannon list); START opens a "SORT" menu (ID, ABCDE, Code, Attack, Element, No., MB).
  3. At 10/10 a Navigator box asks "Add these 10?  Yes No". A on Yes: "OK! Click-k-k-k...THUNK!", then a card and "Lan got: Thunder1" (one chip), then "Try again? Yes No". Yes returns to the pack screen with the 10 chips gone (the pack list showed the remaining chips, 0/10).
  4. The right list on the next round shows the offered chips again; the prize in my run was Thunder1 code B.
- One use: I offered 10 chips taken from the top of the pack list (two copies each of five low chips such as Sword and the Recov chips; the exact list was not recorded) and got **one** Thunder1 (B). This matches the doc: one prize per use, rolled by `sub_0804DAF0`; the offered number gates the screen only.

## Not confirmed

- **Higsby's (00,06)**: I walked the room (RS "souls" save with `smoke.HIGSBYS_STATE`). Only a blue machine answered (text "Do you want to enter a lotto number? Yes No", which is the **Number Trader**) and a green dome object next to it did not answer from the places I reached. No second machine seen. The Chip Trader is not proven here. **T**: the pool for this map exists in the descriptor table, but the trader may need a story flag or stand somewhere I did not reach.
- **ColosseumAve (04,01)** and **BlackEarth2 (94,07)**: setting the save's map to these loads the map, but I did not find the machine on it (big maps, blind walking). Not confirmed. BlackEarth2 (94,07) loads as a net map, so the trader there would be a program/machine in the net (T).
- Forcing the trader state with another map in the save (changing map bytes in the Elec Town2 save) does not open the trader screen; the map just loads. So the per-map pool could not be seen by that shortcut.

## Suggestions for `docs/re/chip-code-lists.md` (main session applies)

- Replace the open question "Open the machine in game on each of the four maps and confirm its UI and cost" with: "Seen in Elec Town2 (BM): the screen is titled CHIP TRADER, you give 10 chips and get 1 (no Zenny/BugFrags). Higsby's, ColosseumAve and BlackEarth2 not yet seen (`docs/tests/chip-trader.md`)."
- In the table row "Machine name in game": "Chip Trader (**V**, screen title in Elec Town2); the chip branch of `startBugFragTrader` is it".

## Open

- Find the machines in Higsby's, ColosseumAve and BlackEarth2 (an NPC-pool dump per map, comparing the script pointers with Elec Town2's trader slot, would be quicker than walking; I could not identify its slot: Elec Town2 NPC slots 10-12 are the non-talkable objects, T).
