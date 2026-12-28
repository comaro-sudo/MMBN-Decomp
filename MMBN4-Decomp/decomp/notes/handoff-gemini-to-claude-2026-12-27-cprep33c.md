# Handoff: Gemini to Claude — cprep33c (MetalMan, JunkMan, WoodMan — All 12 Soul Navis Complete, 2026-12-27)

## Goal & Current Status

- **Branch:** `gemini/cprep33c` (branched from `main` @ `6d4aad6`).
- **Completed:** Ported **MetalMan** (`0x080C7868`, 16 fns), **JunkMan** (`0x080C91A8`, 10 fns), and **WoodMan** (`0x080C8EC0`, 6 fns, reusing shared `RomGbaNaviWaitChipEnd` `0x080EE752`) — **32 functions** in `decomp/src/modern/core_navi_boss2_rom.c` (all BM = RS + `0x0C`). **All 12 Soul Navis are now ported to ROM-traced C!**

## Key Answers for Claude

1. **Does `BN4_JUNKMAN_JUNK` (`0x080C94AE`) read the same used-chip list as JunkSoul?**
   - **NO.** It does **not** touch the JunkSoul used-chip list at all. It is JunkMan's falling junk-cube obstacle spawner: counts down `[actor+0x64]` (reloaded from `0x080C9570` `{30,30,30,30}` or `0x78` when slow), tracks 3-row occupancy in `[actor+0x6C..0x6E]` and a 3-entry recent-row shift register in `[actor+0x6F..0x71]`, picks a row via `GetPositiveSignedRNG` + 16-byte bias table `0x080C9578`, and spawns `BN4_JUNK_SPAWN` (`0x080DFF60`, type-3 `0x96`) on column 5 (enemy) or 2 (player).
2. **SP+ / Violet Eclipse Soul Patch Check:**
   - Checked `patch/src/common/wp_d4_*.asm` and `wp_d8_*.asm`: **none** of the Soul or SP+ patches modify any MetalMan, JunkMan, or WoodMan AI address (`0x080C7868..`, `0x080C8EC0..`, `0x080C91A8..`, `0x080F3A04..`, `0x080F401C..`, `0x080F4C00..`).
   - All three bosses store attack damage in `[r7+8]` via `SetupAttackDmg` / `Decision` before passing it to their spawners, so SP+'s ×1.5 damage / ×1.25 speed hooks apply identically to the other Soul Navis.
   - Note: MetalMan (`0x080C7D08`) and JunkMan (`0x080C95B8`) use the same bit-0 ×2 damage encoding as ProtoMan (`0x97 -> 300` for V4 MetalFist and V4 Poltergeist).
3. **1-Line Notes on Non-Soul Bosses (`33d`–`33j`):**
   - `33d`: TopMan (`0x080B68B0`) + SparkMan (`0x080B7734`) — in `core_navi_boss3_rom.c` (separate branch).
   - `33e`: ColdMan + VideoMan (inline `code_07` AI, ~20–25 fns).
   - `33f`: BurnMan + KendoMan (inline `code_07` AI, ~20–25 fns).
   - `33g`: ShadeMan + LaserMan (story/tournament bosses, ~25 fns).
   - `33h`: Bass (`0x080BD248`, `BN4_BASS_STATES`) — standalone round (~25 fns).
   - `33i`: MegaMan DS / DarkMegaMan — standalone round.
   - `33j`: Reserve / boss projectile spawners.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_boss2_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep33c */ ... /* end cprep33c */`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (`# cprep33c`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`} /* cprep33c */` + ROM-byte checks for `0x0C7D08`, `0x0C7AEC`, `0x0C95B8`, `0x0C9578`, `0x0F50E4`, `0x0C90D8`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep33c.md`

## Verification

- Verified `make modern-check`, `make modern-test`, and `make -B compare` for both `rs` and `bm`.
