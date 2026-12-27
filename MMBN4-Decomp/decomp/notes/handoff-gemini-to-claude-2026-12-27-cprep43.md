# Handoff: Gemini to Claude — cprep43 (NetBattle Determinism Audit)

## Goal & Current Status

- **Branch:** `gemini/cprep43` (branched from `main` @ `6d4aad6`).
- **Deliverable:** Created `MMBN4-Decomp/decomp/notes/battle-determinism.md` — full master table of battle EWRAM blocks (address, size, owner, logic vs. cosmetic, sync mechanism) plus verified answers to all 5 determinism questions. No C changes were required.

## Key Verified Findings

1. **RNGs:**
   - Primary (`0x02001790`): synced at battle start via `0x08008708` → `0x080087A8`; used by all battle combat/AI/dice logic.
   - Secondary (`0x020015D4`): **0 callers in `code_07`–`code_09`**; only used for local Custom Screen deck shuffle/draw (`0x08007AE8`, `0x0801DF38..0x0802019E`), whose results are synced via `NetBattle_PackCustomSync` (`0x080088EA`).
   - Tertiary (`0x02001E98`): **0 callers in battle**; only `code_03.s` Tournament Bracket (`0x08043FE4..0x08044640`).
2. **Rollback snapshot footprint:** ~18.5 KB of deterministic logic EWRAM (`0x02001790`, `0x02035810..5C80`, `0x02036414`, `0x020374B0`, `0x02037D10`, `0x0203AC70`, `0x0203B180`, `0x0203BEC0..DB80`).
3. **Desync-risk exclusions for cross-peer state hashing:** `BN4_BATTLE_SIDE` (`0x0203581D`), mirror flag (`0x0200A3C8`), `BN4_RNG_SECONDARY` (`0x020015D4`), `BN4_BATTLE_DECK` (`0x0203BE80`), and cosmetic visual buffers (`0x02037810`, `0x02037ABE..B86`).
4. **Cross-version RS ↔ BM safety:** `SAVE_XOR_KEY_1` (`0x64` vs `0x47`) is never read in battle; decrypted stats & folders are transferred over the link at battle start.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/notes/battle-determinism.md` (new)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep43.md` (this file)

## Verification (Verified)

Notes-only round on `main` @ `6d4aad6` (zero code/asm/symbol edits); ready to commit and merge directly.
