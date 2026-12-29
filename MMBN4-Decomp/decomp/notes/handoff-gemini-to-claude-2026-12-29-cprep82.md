# Handoff: Gemini to Claude — cprep82 (`core_pet_save_ewram_rom.c`)

Date: 2026-12-29. Branch: `gemini/cprep82` (based on `c520b9b`).

## Goal & Current Status

- Implemented all 22 EWRAM/callback ROM-traced functions for wallet, chip pack, inventory, library counts, save anti-tamper checks, save block relocation, event flag log, and folder promotion/restore/backup in `decomp/src/modern/core_pet_save_ewram_rom.c`.
- Added declarations and callback structs under `/* cprep82 */ ... /* end cprep82 */` at the end of `decomp/include/modern_api.h`.
- Added unit tests (including RS/BM version-dependent checks and call-order/count checks) in `decomp/tests/test_modern.c`.
- **Verified**: `make modern-check`, `make modern-test` (`ALL PASSED`), `make -B compare VERSION=rs` (`OK`), `make -B compare VERSION=bm` (`OK`).

## Signature & Naming Fixes (Asm vs Proposed Table)

- `0x0802D478 / 0x0802D47C` `RomGbaInventorySetItemCb`: added `u32 count` (`r1` passed through to `0x0802D42C`). Returns `r0` (0/1/2).
- `0x0802D488 / 0x0802D48C` `RomGbaInventorySubItem`: returns `r0` (0=ok, 1=already 0, 2=insufficient).
- `0x0802D59A / 0x0802D59E` `RomGbaWalletAddZennyCb`: added `u32 amount` (`r0` preserved across `0x080064B0`). Returns `r0` (0=ok, 1=at cap/tampered, 2=clamped).
- `0x0802D610 / 0x0802D614` `RomGbaWalletGetZennyCb`: `const u8 *ewram`; returns `r0` (zenny or 0 if tampered).
- `0x0802D624 / 0x0802D628` `RomGbaWalletAddBugFragsCb`: added `u32 amount` (`r0` preserved across `0x080064EC`). Returns `r0` (0/1/2).
- `0x0802D698 / 0x0802D69C` `RomGbaWalletGetBugFragsCb`: `const u8 *ewram`; returns `r0` (bugfrags or 0 if tampered).
- `0x080191E2 / 0x080191E2` `RomGbaChipPackTakeCb`: fixed args to `(ewram, chipId, code, qty, calls, ctx)` (dropped unused `slAddr`, added `r1`/`r2`; `0x080192BC` returns `r0=slotAddr` and `r3=codeIdx` passed to `0x080431F0`). Returns `r0` (0=ok, 1=empty, 2=insufficient).
- `0x080373A8 / 0x080373B0` `RomGbaLibraryCountStandardCb`: dropped unused `ewram`/`slAddr` (reads only `rom` + callbacks). Returns count in `r0`.
- `0x080373F0 / 0x080373F8` `RomGbaLibraryCountMegaCb`: added `u8 isBlueMoon` for RS/BM difference at RS `0x0803741A` (`VERSION_INDEX`: 0=RS checks bit 3, 1=BM checks bit 2); dropped unused `ewram`/`slAddr`. Returns count in `r0`.
- `0x08037450 / 0x08037458` `RomGbaLibraryCountGigaCb`: added `u8 isBlueMoon` for RS/BM difference at RS `0x0803747A` (`VERSION_INDEX`); dropped unused `ewram`/`slAddr`. Returns count in `r0`.
- `0x080374F0 / 0x080374F8` `RomGbaLibraryCountPACb`: dropped unused `ewram`/`slAddr`. Returns count in `r0`.
- `0x0800642C / 0x0800642C` `RomGbaSaveCheckChipGateCodeCb`: replaced unused `ewram`/`slAddr` with `const u8 *rom, u32 romSize` (reads `chip[0..3]` from ROM). Returns `r0` = 0 (CPSR Z=1) or 1 (Z=0).
- `0x080065BE / 0x080065BE` `RomGbaSaveCheckChipOrLibGateCb`: added `u8 isBlueMoon` for RS/BM difference at RS `0x080065D4` (`SAVE_XOR_KEY_2`: `0x38` RS / `0x8E` BM). Returns 0 (CPSR Z=1; asm leaves `r0=chipId`) or 1 (Z=0).
- `0x08006498 / 0x08006498` `RomGbaSaveWriteZennyShadow` (renamed from `RomGbaSaveComputeU32Shadow` to match `WriteZennyShadow`; asm preserves `r0-r7`).
- `0x080064B0 / 0x080064B0` `RomGbaSaveCheckZennyShadow` (renamed from `RomGbaSaveCheckU32Shadow`; returns 0=ok [CPSR Z=1], 1=tampered [Z=0]; asm preserves `r0-r7`).
- `0x080064D4 / 0x080064D4` `RomGbaSaveWriteBugFragShadow` (replaced `RomGbaSub080064D4`; asm preserves `r0-r7`).
- `0x080064EC / 0x080064EC` `RomGbaSaveCheckBugFragShadow` (replaced `RomGbaSub080064EC`; returns 0=ok [CPSR Z=1], 1=tampered [Z=0]; asm preserves `r0-r7`).
- `0x08006128 / 0x08006128` `RomGbaToolkitRelocateSaveBlockCb`: indirect call to `0x03006FA9` with `(src, dst, 0x3CF0)`.
- `0x0802516E / 0x08025172` `RomGbaEventFlagSetLogged15C0Cb`: dropped unused `slAddr`; returns new count in `r0`.
- `0x0802EFB4 / 0x0802EFB8` `RomGbaFolderPromoteRegularToTopCb` & `0x0802F00C / 0x0802F010` `RomGbaFolderRestoreRegularFromTopCb`: shared `RomGbaFolderCopyHalfwordsCalls`.
- `0x08030698 / 0x0803069C` `RomGbaFolderBackupAndDeductPackCb`: added `const u8 *rom, u32 romSize` (reads `chip[0..3]` from ROM).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_pet_save_ewram_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep82 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc82_*` helpers and `{ /* cprep82 */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep82.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep82` into integration branch and hooks these EWRAM/callback functions in `ports/pc/`.
