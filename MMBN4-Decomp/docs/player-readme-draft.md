# Mega Man Battle Network 4: Violet Eclipse

*Draft player README (2026-11-27). Final wording and credits are still open: see `docs/release-checklist.md`.*

Violet Eclipse is a fan patch for **Mega Man Battle Network 4**. It lets you finish the game, with every Double Soul, every chip and every boss, in **one save**: no second cartridge, no link cable, no e-Reader cards. There is one patch for **Red Sun** and one for **Blue Moon**. Each is a complete game.

## What you need

- A legally dumped US ROM of the game. The patch checks it:

  | Patch | ROM | SHA-1 |
  |---|---|---|
  | `bn4_rs_overhaul.bps` | Mega Man Battle Network 4: Red Sun (USA) | `a97e96a7da03abd70f7953328e511b9fa29179f1` |
  | `bn4_bm_overhaul.bps` | Mega Man Battle Network 4: Blue Moon (USA) | `5e017c803ddc768efb8010314b46bc17e9757f71` |

- A BPS patcher, such as Flips: open the `.bps`, choose your ROM, save the patched copy. Keep your original ROM.

## What changes

**All 13 Double Souls in one game**
- All 12 Souls can be earned in either version. Nine **friendly matches** at the tournaments (3 per tournament, in the rounds before the final) give the Soul of the Navi you fight: Guts, Fire, Number, Wind, Metal, Wood, Search, Thunder and Junk. A Navi stops appearing once you own its Soul. You can retry if you lose. The other three (Aqua, Roll, Proto) are the fixed Navi of each tournament, the same in both versions.
- A new 13th Soul, the **Duo Soul**, is granted when you beat Duo (the story fight or any rematch), together with the Duo chip (D, once). It has its own colours, a 180-damage fist charge shot, AirShoes + FloatShoes, and a Reflect shield.
- The status screen shows every Soul (R / L switches pages), and the Souls completion star needs all 12.

**Every chip**
- Drops that differ between versions now come from either version's table, 50/50.
- Bass gives both versions' Bass chips (the results screen names only one; the other is added silently).
- The Free Tournament fields all 12 Soul Navis without link trades, so all 36 secret chips can be won. Its prizes never come in code `*`: `*` copies come only from the Wildcard Order.
- **A `*` copy of every chip.** Every chip, from Cannon to the Giga chips, now also exists in code `*`, which goes with any code in the Custom Screen. Buy them from Higsby's new **Wildcard Order**:
  - Ask Higsby for a chip order. He now asks "A normal order, or a `*` Wildcard order?"; choose **Wildcard order**.
  - It lists only chips you already own in some code (chips in your Chip Library). Chips you have only seen aren't listed.
  - Prices: standard chips 10 times their normal order price, at least 50,000 Zenny (up to 300,000); secret chips 100,000–200,000; Mega chips 100,000–300,000; Giga chips 500,000.
  - Each chip can be bought **3 times** (standard and secret chips), **twice** (Mega) or **once** (Giga) per save. A sold-out chip shows `------`. The count is kept in your save.
  - Folder rules don't change: the copies-per-chip, Mega and Giga limits still apply.
- **Program Advances with `*`:** a row PA, such as GigaCan1 (Cannon A, B, C), now forms with any number of `*` chips in it, e.g. Cannon `*` `*` `*`. The other codes must still be in a row (Cannon `*` A B still fails, as before).
- **Duo** and **Grand Prix Power**, once event-only chips, are now in the game with names and descriptions. The public patch gives them original placeholder pictures, see "Known issues".
- **Z-Saver** and **Grand Prix Power** each wait in a Blue Mystery Data in an out-of-the-way corner.

**Every boss, as often as you like**
- **Rematches in Higsby's shop:** the operators of all 12 Soul Navis wait in and outside Higsby's. Each one appears once you own that Navi's Soul. JunkMan has no operator: jack into the trash can on the ACDC street.
  - Each Navi climbs V1 → V2 → V3 → SP → **SP+** as you beat it with an S rank.
- **Duo rematches:** after the ending, choose Continue on the title screen and go to Meteor Comp 1, where Duo's signal now stands. It climbs Duo → α → β → Ω → SP+ with S ranks.
- **SP+**, the new top difficulty, after an S rank on the SP (or Duo Ω) fight: 4,095 HP, damage to you ×1.5, speed ×1.25. It also covers the roaming SP bosses. Winning pays 22,500 Zenny (80%; 15,000 with the 1.5× battle-Zenny bonus) or 50 BugFrags (20%).

**Two new Navi Customizer programs**
- **StatMAX** (White, one block): Attack, Speed and Charge at level 5 and max HP +400, all in one. It is a plus part, so keep it off the Command Line or you get a bug. **How to get it:** beat Duo. You receive it once, in the story's final battle; on a save already past the ending, your first Duo rematch gives it.
- **Custom3** (Yellow, 2×2 solid program): +5 chips on the Custom Screen, so you are dealt **10** instead of 5. You still pick at most 5 per turn. Use it **instead of** Custom1 and Custom2: placing it together with either of them causes a bug. In SearchSoul and JunkSoul, or when DarkChips appear, the screen shows at most 8. **How to get it:** complete the Standard and Mega Libraries, then open the Navi Customizer. You receive it once.

**Quality of life**
- A **Frequency Tuner** in Higsby's sets the virus tier (Auto / V1 / V2 / V3). Green Mystery Data follow the same setting, so every reward is reachable on any playthrough.
- Battle Zenny ×1.5.
- HP Memory, the Zenny NaviCust programs, Unlocker and LocEnemy cost about 40% of their old price (rounded per item).
- The WoodMan scenario fix (by Prof. 9) is included.
- The Waiting Room rejects a link transfer with an out-of-range Navi slot instead of writing it into your save.

## Where to find the new content

| What | Where |
|---|---|
| Rematch operators (9) and the Frequency Tuner | Inside Higsby's shop, ACDC Town |
| 2 more operators (Raika, Raoul) and the trash can (JunkMan) | ACDC Town, on the street just outside Higsby's: the two operators stand on the path to the right of the shop front, and the trash can (a small purple bin) is next to them, at the corner of the plaza with the pink statue |
| Friendly matches (9: three per tournament) | DenDome Hall (Den Battle), the Castillo waiting room (Eagle/Hawk), and the open-air stone courtyard with sphinx statues where the Red Sun/Blue Moon tournament waits (the patch notes call it the Colosseum lobby). They are there from the start of a tournament until you have won your second match there (they are gone for the Final), and each disappears once you own that Navi's Soul. Two have a tighter window: Dex (Den Battle) appears only after you win your first match, and Raika (Red Sun/Blue Moon) only before it |
| Duo's signal, a green cube with pink X marks (rematches) | Meteor Comp 1, near the spot where you first arrive. After the credits, choose Continue (not New Game+): you are back at the last save you made before the final battle, normally inside the Meteor Comp, and the signal is there from then on. It is there again at the end of every later playthrough |
| Wildcard Order (`*` chips) | Higsby, in his shop in ACDC Town: ask for a chip order, then choose "Wildcard order" |
| Z-Saver | A Blue Mystery Data (a pale-blue diamond) on a small round pad at the west end of the long yellow bridge, in the western part of Undernet 1 |
| Grand Prix Power | A Blue Mystery Data (a pale-blue diamond) on a narrow white side path in the south of ACDC Area 2, right beside a green Mystery Data on a small round pad |

## Saves

Existing saves from the same version work. Shop prices update when you load one, and the Wildcard Order is open at once with nothing bought yet. Make a backup of your save first.

Don't take a save that holds `*` copies bought from the Wildcard Order back to the original ROM: most of those chips have no `*` code there, so it shows them blank in your folder, hides them in the pack and won't let you use them in battle. It keeps them in your save, though: back in Violet Eclipse they are there again. Don't move them around in the original's Folder Edit.

## Known issues

- **Public builds:** the Duo and Grand Prix Power chips use original placeholder pictures (an emblem each), not the official art.
- **Chip Library:** Duo and Grand Prix Power can be obtained and used in battle, but they do not appear in the Chip Library (they are not required for any completion star).
- **Bass drops:** beating Bass awards both versions' Bass chips, though the results screen only names one (the other is added silently).

Full list (including port issues): `docs/known-issues.md`.

## Credits

- **Prof. 9**: the WoodMan scenario fix ("WoodMan Glitch Fix v2.0", free to use), and **TextPet** (MIT), the text tool the patch is built with.
- **Kingcom**: **armips** (MIT), the assembler.
- **Alcaro**: **Flips** (GPL-3.0 or later), which creates and applies `.bps` patches.
- **StraDaMa**: the community Mega Man Battle Network chip tables, used as a build-time check.
- **Sascha Becker** (*Cyberworld Endless*, MIT), the **nettai** project and the **dism-exe** disassembly community: the symbol names and engine notes that made finding addresses possible.
- The uploaders of the community GameShark saves on GameFAQs, used for testing.
- **Jeffrey Pfau** and the mGBA contributors, whose emulator the test builds run on.

*Mega Man Battle Network* is a trademark of **Capcom**. Violet Eclipse is an unofficial fan patch, not affiliated with or endorsed by Capcom. It contains no Capcom data: you supply your own ROM. The patch sources, the `.bps` and these docs are under GPL-3.0-or-later (copyright comaro-sudo and contributors); version v1.0.0.

Full list with licences: `docs/credits.md`.
