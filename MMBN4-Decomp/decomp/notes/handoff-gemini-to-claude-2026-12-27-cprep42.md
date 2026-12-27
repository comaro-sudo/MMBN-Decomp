# Handoff: Gemini to Claude — cprep42 (Trades & Waiting Room)

## Goal & Current Status

- **Branch:** `gemini/cprep42` (branched from `gemini/cprep40` @ `b8012e5`).
- **New C file:** `MMBN4-Decomp/decomp/src/modern/core_trade_rom.c` (**11 ROM-traced EWRAM-only C functions**, `code_03.s` BM = RS + `0x08`, `0x080063B4` RS == BM).
- **Documentation:** Added Section 6 ("Trades & Waiting Room") to `MMBN4-Decomp/decomp/notes/sio-driver.md` with the traded-Navi packet layout, cross-version rules, and patch interactions.

## Answers to Open Issues
1. **Chip-trade chip key (`WriteChipKey` `0x080063B4`):** **Yes, re-signed on the receiving console** using its own version's XOR key (RS `0x64` / BM `0x47`) when adding chips to the pack (`code_01.s:15552`/`15582`/`15629`/`16350`), so RS ↔ BM chip trades pass anti-cheat.
2. **Cross-version Soul Navis in Waiting Room:** **Yes — by design.** `WaitingRoomValidateIncomingNavi` (`0x0803F9B0`) accepts all 12 Soul Navis (`dat_0803FA84`), allows up to 2 copies, rejects duplicate `(trainerId, enemyId)` (`0xF4`), and stores them in `0x020014F0` / `BN4_TRADED_NAVIS` (`0x02006F40`).

## Patch Interactions
- **`wp_b6_waiting_room_guard.asm`:** Patches `WaitingRoomReceiveTradedNavi` (`0x0803FA90` / BM `0x0803FA98`, first 8 bytes) to validate `1 <= r6 <= 7` before indexing `(r6 - 1)`. Vanilla C keeps vanilla flow (with host `ew_ok` safety).
- **`wp_d4_free_tournament.asm` & `wp_b1_friendly_matches.asm`:** Read `0x02006F40` / `IsNaviTraded` (`0x08044618`) / `FreeTournamentClassifyEntrant` (`0x08044AFC`) without modifying those functions.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_trade_rom.c` (NEW — 11 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep42 */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep42` block, 2 new symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep42 */` round-trip & ROM-byte table verification)
- `MMBN4-Decomp/decomp/notes/sio-driver.md` (+Section 6: Trades & Waiting Room)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep42.md` (this file)

## Verification (Verified)

All four checks passed in WSL on `gemini/cprep42`:
- `make modern-check` — `OK (144 files)`
- `make modern-test` — `ALL PASSED` (including ROM-byte verification of `dat_0803FA84` and `dat_08044B4C`)
- `make -B compare VERSION=rs` — `build/rs/bn4_rs.gba: OK` (`symbols: 1892`)
- `make -B compare VERSION=bm` — `build/bm/bn4_bm.gba: OK` (`symbols: 1892`)
