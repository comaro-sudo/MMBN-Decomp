# How the player reaches Duo's signal after the ending (2026-11-28, Claude)

Closes the last open "Where to find" check (batch 4, task 7). **Result: there is no Space Center jack-in to the Meteor Comp.** After the credits the player chooses Continue and is back at their last pre-Duo save, normally inside the Meteor Comp, with the Duo signal now present. Both player READMEs are corrected.

## Evidence

- **The clear save does not move the player.** `sub_08000DC2` (`SaveGameClear`, `code_00.s`) loads the last save, sets flags `0x500` and `0x6E`, stores the clear time and saves again. The map, position and story progress stay as they were in that save.
- **New Game+ is a separate title-screen choice** (`code_02.s` ~`0x08025692`: menu index 0 New Game, 1 Continue, 2 `StartNewGamePlus`). So Continue really does resume the pre-Duo save.
- **Story progress is game-state byte `+6`** (community saves, `ref/saves/index.md`). Save 4440 ("On Meteor Comp1, End of Game"): `(82,00)`, progress `0x29`. Save 4462 (playthrough 2, in the Meteor Comp before Duo α): `(82,00)`, `0x29`. The cleared saves roaming elsewhere are at `0x2A`. Meteor Comp 1's map-init scripts (`0x0806DAAF`) dispatch on `0x20`–`0x2F`, with a cutscene at `0x29`.
- **Space Center `(04,09)` has no jack-in.** Its map-init scripts (`0x08063A64`, `0x08063B4D`) only run story cutscenes in progress `0x60`–`0x7F` and never write a jack-in descriptor (`0x0200B6D0 + slot × 4`, the table `MapCheckJackIn` reads). The PC port confirms it: in `(04,09)` the descriptor table is empty, both with an early save (4429) and with a cleared one (22565).
- **R does not jack out** in Meteor Comp 1 at progress `0x29` (saves 4440 and 4462, headless PC port). The final arc keeps the player in the Meteor Comp.

## In-game check (PC port, headless, Red Sun patched ROM)

Save 4440 with MegaMan moved to `(200,150)` in Meteor Comp 1:

| Flag `0x500` (game clear) | Patched ROM | Vanilla ROM |
|---|---|---|
| clear | no signal | no signal |
| set (what the clear save does) | **signal shown** (green cube with pink X marks, up and left of MegaMan) | no signal |

Screenshots stay outside the repo. Blue Moon was not re-run (same `wp_d3_duo_rematch.asm` code, and Gemini's round-12 test showed the signal in both versions).

## Not checked

- A player whose last pre-Duo save is *outside* the Meteor Comp would reach it again through the story route of progress `0x29`. That route wasn't traced.
- The "white swirl" arrival marker from the task-7 report wasn't on screen at `(200,150)`, so the READMEs now say "near the spot where you first arrive".
- **Side finding (ports, cosmetic), fixed 2026-11-28:** the PET panel now reads the area name from the ROM's own `BN4_MAP_NAMES` (as the game's PLACE box does), so it matches the game in both versions. Before that, `ports/common/game.c` named the CW groups wrongly. It has `0x82` "Park Area" and `0x94` "Meteor Comp", but `0x82` is the Meteor Comp (`MeteorComp1–4`, `ControlArea`) and `0x94` holds Undernet / Black Earth (`decomp/notes/junkman-trash-can.md`, `bass-rematch.md`).
