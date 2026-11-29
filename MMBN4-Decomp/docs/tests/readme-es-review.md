# Spanish player README review (2026-11-29, Claude agent)

Compared `docs/player-readme-es-draft.md` against `docs/player-readme-draft.md` (both 80 lines, same line numbers, same section order) at commit `44449ba` (latest edit to both). Method: line by line, plus a mechanical diff of all backtick spans (identical apart from the ES note's own link) and all numbers.

## Result

**The translation is faithful: no missing or extra sentences, and every number, name, hash, file name and address-like value matches.** Checked and verified identical: both SHA-1s, patch file names, 13/12/9/3/36 counts, 180 damage, 4,095 HP, x1.5 damage and battle Zenny, x1.25 speed, 22,500 / 15,000 Zenny (80%) and 50 BugFrags (20%), 40% prices, the V1 → V2 → V3 → SP → SP+ and Duo → α → β → Ω → SP+ ladders, all map names, the table rows, the Known issues bullets and the credits (licences MIT / GPL-3.0 or later). The SP+ reward wording (22,500 final, 15,000 with the 1.5x bonus basis) is current in both and matches `docs/tests/c1-c5-release.md` (15,000Z x 1.5 = 22,500Z). Number format (4.095, 22.500, 1,5) is correct Spanish.

## Exact fixes (all minor; none are required for correctness)

1. **ES line 9** adds a claim the English does not make. EN: "A legally dumped US ROM of the game." ES: "Una ROM estadounidense (USA) del juego, obtenida legalmente de tu propio cartucho."
   Suggested: `- Una ROM estadounidense (USA) del juego, volcada legalmente. El parche la comprueba:`
   (Or keep it and add "from your own cartridge" to EN; the owner decides. Keeping "(USA)" is fine, it matches the table.)
2. **ES line 63** "Biblioteca de chips (Chip Library)" adds the English term in brackets; EN has only "Chip Library". Fine for a reader who sees the English in-game menu; leave, or write `**Chip Library (biblioteca de chips):**` so the in-game name comes first, as for the other kept-English names.
3. **ES line 33** "conéctate (jack in) al cubo de basura": EN "jack into the trash can". Equivalent. Optional consistency: "entra con jack-in en el cubo de basura".
4. **ES line 51** "la Final" / "para la Final ya no están" renders "the Final" (a match). Optional: "para la final". Lower case is the usual Spanish form.
5. **ES line 3 header note** differs from EN line 3 by design (translation notice). Nothing to fix, but when the English final wording and date change, update "borrador, 2026-11-27" too.

## Outdated checks

Nothing in either file contradicts the newer docs (`docs/tests/duo-signal-route.md`: Continue after the credits resumes the pre-Duo save; `docs/handoff-violet-eclipse.md` line 23 still says "15,000Z" as the base reward, which is consistent with the README's 15,000 with-bonus figure only if read as base; the handoff, not the README, is the loose one).

Open (not a translation issue, applies to both): `release-notes-draft.md` line 54 says "pays 22,500 Zenny (80%)" without the 15,000 base note; harmless.
