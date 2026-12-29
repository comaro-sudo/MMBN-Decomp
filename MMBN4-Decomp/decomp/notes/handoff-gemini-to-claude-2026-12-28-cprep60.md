# Handoff: Gemini to Claude — cprep60 (BN4_START_TOURNAMENT and its 5 missing callees)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep60` (branched from `main` @ `91b62f5`).

## Goal & Current Status

**Complete and verified.**

Extended `MMBN4-Decomp/decomp/src/modern/core_tournament_rom.c` with ROM-traced C for all 6 requested functions (all BM addresses = RS + 8, verified against `build/bm/bn4_bm.map`):
1. `0x08043EEC` RS / `0x08043EF4` BM `BN4_ENTRANT_IN` (`RomGbaTourneyEntrantIn`): added symbol name to `symbols/names.txt`.
2. `0x08044618` RS / `0x08044620` BM `IsNaviTraded` (`RomGbaTourneyIsNaviTraded`): scans the 7 traded-Navi pairs at `0x02006F40`.
3. `0x08044058` RS / `0x08044060` BM `TournamentFillEntrants` (`RomGbaTourneyFillEntrants`): filters Soul Navis (`< 0x0C`) via `IsNaviTraded`, shuffles via `getTertiaryRng`, partitions unmet/met via `testEventFlag(id+1)`, selects `pool[2]` & remaining slots, and sets event flag `pool[2]+1`.
4. `0x0804422C` RS / `0x08044234` BM `TournamentFillGenericPoolA` (`RomGbaTourneyFillGenericPoolA`) and `0x0804428C` RS / `0x08044294` BM `TournamentFillGenericPoolB` (`RomGbaTourneyFillGenericPoolB`), with caller-passed tables.
5. `0x080442EC` RS / `0x080442F4` BM `BN4_DRAW_BRACKET` (`RomGbaTourneyDrawBracket`): full 1:1 translation of the half-deal, candidate pick, 5-pass shuffle, pair flips, half swaps, and rank-table write to `0x02001460 + tid*0x20`.
6. `0x080448C0` RS / `0x080448C8` BM `FreeTournamentSetup` (`RomGbaFreeTourneySetup`): zeroes `0x020015E0`, builds & Fisher-Yates shuffles entrants from `0x020014F0`, pads with `0x14`/`0x15`, and writes slots `0,2,4,6,1,3,5,7` into `0x020014C0`.
7. `0x08043FA0` RS / `0x08043FA8` BM `BN4_START_TOURNAMENT`: both `RomGbaStartTournamentCb` (callback form in exact asm call order) and `RomGbaStartTournament` (plain form calling `RomTourneyPickSoulPair`, the new C, and `RomTourneyNextOpponent`).

### Verified
- `make modern-check`: **OK (162 files)**.
- `make modern-test`: **ALL PASSED** (`-Wall -Wextra -Werror`) — tests RS & BM tournaments, traded-Navi filtering, Free Tournament (`tourneyId == 3`), seeded RNG, and `RomGbaStartTournamentCb` call order (7 calls for normal, 2 calls for Free Tournament).
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`**.
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`**.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_tournament_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep60 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc60_*` helpers + `{ /* cprep60: ... */ }` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (added `08043EEC 08043EF4 BN4_ENTRANT_IN`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep60.md`

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep60` and hooks `BN4_START_TOURNAMENT` (`0x08043FA0` RS / `0x08043FA8` BM) and its callees.
