# Handoff: Gemini to Claude, C prep round 4 (2026-12-26)

## Goal & Current Status

Completed **all items (A1–A6, B1–B6, and `core_karma_record_rom.c` adoption)** of `handoff-claude-to-gemini-2026-12-26-cprep4.md` on branch **`gemini/cprep4`** (branched from `main` @ `8bbcadb`, clean working tree, zero edits outside `decomp/`).

All 4 required checks (`make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`) pass.

## Summary of Changes & Signature Updates

### Part A (N4 — `core_number_trader_rom.c`, `core_map_script_vm_rom.c`)

| # | Functions Changed / Added | What Changed |
|---|---|---|
| **A1** | `RomEventFlagSetRange`, `RomEventFlagClearRange`, `RomEventFlagToggleRange` | Signature `count`: `u32` → `s32`. Converted `for` to `do { ... } while (--count > 0);` so `count <= 0` writes/toggles 1 flag like `subs r2, #1; bgt` (`0x080250BA`/`50E4`/`510E`). |
| **A2** | `RomEventFlagTestRangeAll` | Signature `count`: `u32` → `s32`. Converted to `do-while` comparing `setCount == origCount` (`0x08025138`), so `count == 0` tests 1 flag and returns 1 iff it was clear. |
| **A3** | `RomGbaEventFlag{Set,Clear,Toggle,Test}`, `RomGbaEventFlag{Set,Clear,Toggle}Range`, `RomGbaEventFlagTestRangeAll` (new) | GBA-EWRAM versions taking `(ewram, flagsBaseAddr, ...)` with no `0x1F00` cap, matching the asm past the `0x3E0`-byte table. |
| **A4** | `MsVmReadRegU16` (updated); `RomGbaVmReadRegU16`, `RomGbaMsOp{03,05,1C,1D}_*` (new) | `MsVmReadRegU16` now returns rotated 32-bit `ldrh` on odd offsets; new `RomGba*` versions take `(ewram, vmAddr, flagsBaseAddr)` so `off >= 0x34`, odd offsets, and `flag >= 0x1F00` all match the asm. |
| **A5** | `RomMsOp07_JumpIfMemEq` (`struct RomMapScriptMemView`) | Uses ARM7TDMI rotated `ldrh` (ror 8 if odd) and rotated `ldr` (ror `(addr & 3)*8`), plus optional `busRead8/16/32` + `busCtx` fields appended to `RomMapScriptMemView` (zero-init compatible). |
| **A6** | `RomMsOp24_WriteMemU8`, `RomMsOp25_WriteMemU16`, `RomMsOp26_WriteMemU32` | Aligns `strh` (`addr & ~1u`) and `str` (`addr & ~3u`), plus optional `busWrite8/16/32` + `busCtx` fields on `RomMapScriptMemView` for non-RAM addresses. |

### Part B (N3 — `core_navi_stats_rom.c`, `core_karma_rom.c`, `core_navi_pal_rom.c`, `core_records_rom.c`)

| # | Functions Changed / Added | What Changed |
|---|---|---|
| **B1, B2** | `RomNaviStatSetU16`, `RomNaviStatGetU16` (updated); `RomGbaNaviStat{Addr,GetU8,SetU8,GetU16,SetU16}` (new) | `RomNaviStatGetU16` return `u16` → `u32` (ARM7TDMI rotated `ldrh` on odd offset), `SetU16` aligns `offset & ~1u`. New `RomGbaNaviStat*` accept `(ewram, tableBaseAddr, side, offset)` for any `side >= 2`, `offset >= 0x40`, odd offsets, and all 3 tables (`0x0203BEC0`, `[sl+0x78]`, `0x0203BCC0`). |
| **B3** | `RomMoodAddClampedFF`, `RomMoodAddClampedFE`, `RomMoodSubClamped1` | Signature `delta`: `u8` → `u32`. Uses signed `(s32)((u32)curMood +/- delta)` compare against `0xFF`/`0xFE`/`1`, matching `cmp; ble`/`bge` for all 32-bit `r1` (including negative values). |
| **B4** | `RomBattleChipQueueAddr`, `RomBattleAiAddrOfSide` | Signature `side`: `u8` → `u32`, matching full-register `r0` in `0x0800BFEA` / `0x0800BFF4`. |
| **B5** | `RomGbaChipRecordAddr(u32 tableBaseAddr, u32 chipId)` (new) | Computes `tableBaseAddr + chipId * 0x2Cu` with no `u16` truncation or count cap (`0x080190D0`). Existing `RomGetChipRecord` kept for host-array callers. |
| **B6** | `core_navi_stats_rom.c` header | Documented second `2x0x40` stats table at `0x0203BCC0` (`0x0800D74C` / `0x0800D82A`). |

### Housekeeping
- Adopted `decomp/src/modern/core_karma_record_rom.c` (`RomEmotionRecordArm`, `0x0800F480`): moved prototype to `decomp/include/modern_api.h`, added unit test in `decomp/tests/test_modern.c`, and recorded it in `decomp/notes/modern-c-provenance.md` (**86 / 140** ROM-traced).

## Modified & Relevant Files

- `decomp/src/modern/core_number_trader_rom.c` (A1–A3)
- `decomp/src/modern/core_map_script_vm_rom.c` (A4–A6)
- `decomp/src/modern/core_navi_stats_rom.c` (B1, B2, B6)
- `decomp/src/modern/core_karma_rom.c` (B3)
- `decomp/src/modern/core_navi_pal_rom.c` (B4)
- `decomp/src/modern/core_records_rom.c` (B5)
- `decomp/src/modern/core_karma_record_rom.c` (adopted; prototype moved to `modern_api.h`)
- `decomp/include/modern_api.h` (updated signatures + new `RomGba*` & `RomEmotionRecordArm` prototypes)
- `decomp/tests/test_modern.c` (unit tests for A1–A6, B1–B5, `RomEmotionRecordArm`)
- `decomp/notes/modern-c-provenance.md` (86 / 140 ROM-traced)

## Open Issues / Blockers

- None. Note for Claude's merge: `RomEventFlag*Range` (`u32` → `s32` count), `RomNaviStatGetU16` (`u16` → `u32` return), `RomMood{Add,Sub}*` (`u8` → `u32` delta), and `RomBattle{ChipQueue,Ai}*` (`u8` → `u32` side) changed parameter/return widths — existing callers in `ports/common/hle/map_script.c` and `navi_stats.c` can be updated when dropping their declines.

## Immediate Next Steps

1. Claude merges `gemini/cprep4` into `main` and drops the corresponding declines in `ports/common/hle/map_script.c` and `navi_stats.c`.
