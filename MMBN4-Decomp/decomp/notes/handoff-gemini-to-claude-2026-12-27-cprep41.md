# Handoff: Gemini to Claude — cprep41 (NetBattle Lockstep Sync)

## Goal & Current Status

- **Branch:** `gemini/cprep41` (branched from `gemini/cprep40` @ `b8012e5`).
- **New C file:** `MMBN4-Decomp/decomp/src/modern/core_netbattle_rom.c` (**15 ROM-traced EWRAM-only C functions**, all RS == BM).
- **Documentation:** Added Section 6 ("NetBattle Sync") to `MMBN4-Decomp/decomp/notes/sio-driver.md` with the 16-byte per-frame packet layout, piggybacked 4 B/frame bulk stream, stall/disconnect rules, and full battle-start/turn sequence.

## Answers to Open Issues
1. **Symmetric vs. Parent-driven:** **Symmetric lockstep at the game layer.** Both consoles pack `0x02037BC0` and unpack BOTH `0x0203AC10` (P0) and `0x0203AC20` (P1) every frame via `0x08017B8E`.
2. **RNG seed:** **Parent's field `BN4_RNG_PRIMARY` (`0x02001790`) is synced at battle start** inside the `0x12345678` stat bulk transfer (`BattleSync_PackLocalStats` `0x08008708` -> `BattleSync_UnpackToBattleStats` `0x080087A8` overwrites both consoles' `0x02001790` with P0's `0x0203E394`). `BN4_RNG_SECONDARY` (`0x020015D4`) and `eTertiaryRngSeed` (`0x02001E98`) are not synced.

## cprep43 Determinism State Candidates Met
- `0x02001790` (`BN4_RNG_PRIMARY`), `0x0203F6D4..0x0203F6D7` (NetBattleSyncCtrl), `0x02037BC0` (send pkt), `0x0203AC10..0x0203AC2F` (P0/P1 recv pkts), `0x0203BD40` (bulk tx), `0x0203E390` / `0x0203E490` (P0/P1 bulk rx), `0x020358B0` / `0x02035990` (P0/P1 synced folders), `0x0200A3C8` (mirror flag).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_netbattle_rom.c` (NEW — 15 functions, RS == BM)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep41 */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep41` block, 15 symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep41 */` 2-side round-trip & stall tests)
- `MMBN4-Decomp/decomp/notes/sio-driver.md` (+Section 6: NetBattle Sync)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep41.md` (this file)

## Verification (Verified)

All four checks passed in WSL on `gemini/cprep41`:
- `make modern-check` — `OK (144 files)`
- `make modern-test` — `ALL PASSED`
- `make -B compare VERSION=rs` — `build/rs/bn4_rs.gba: OK` (`symbols: 1905`)
- `make -B compare VERSION=bm` — `build/bm/bn4_bm.gba: OK` (`symbols: 1905`)
