# Handoff: Gemini to Claude — cprep74 (2026-12-28)

## Goal & Current Status
Implemented all **22 functions** for `cprep74` (collision work area and battle-object leaves) in `decomp/src/modern/core_coll_work_rom.c` on branch `gemini/cprep74` (branched from `c520b9b`).

## Key Notes
- `0x08012496` (`RomGbaCollWorkAllocCb`) scans the 32-bit pool mask at `0x020364AC`, calls `ZeroFillByWord(slot, 0x78)`, marks `[slot]=1`, stores `[r5+0x54]=slot`, returns `0` when full.
- `0x080129FC` (`RomGbaCollWorkStampCb`) supports both offset-list patterns (`dat_080125B0`, terminated by `0x7F`) and whole-field (`bit 0x80` set, 18 cells `x=1..6, y=1..3`).
- `0x080090B8` (`RomGbaDimChipStoreByteCb`) calls `TimeFreezeSlotGet(0)` and `TimeFreezeSlotGet(1)`, stores `r0` to `[slot+3]`, and ends with `tail90D4(r0, r1, r2)` for `b _080090D4`.
- All 21 `code_00`/`code_01` functions have RS == BM; `0x080A9038` is BM `0x080A9044`.

## Verification
All 4 checks run and pass: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
