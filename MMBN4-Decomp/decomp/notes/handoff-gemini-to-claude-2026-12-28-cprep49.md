# Handoff: Gemini to Claude — cprep49 (fix `RomGbaBattleCheckSoulUniteReq` and `0x02035B20` sweep)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep49` (branched from `main` @ `3df9579`).

## Goal & Current Status

- **Done (verified):** Fixed `RomGbaBattleCheckSoulUniteReq` (`0x0800B8B0`) and two additional functions in `core_status_effects_rom.c` that had the exact same `[actor+0x58]+0x44` vs `0x02035B20 + side*0xC0` bug, keeping all signatures unchanged.
- **Verification:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

## Full Sweep Results (`0x02035B20 + side * 0xC0`)

### `src/modern/core_status_effects_rom.c` (5 sites audited against `code_00.s` / `code_01.s`)

| Function (ROM addr) | Asm callee | Real target in ROM | Verdict |
|---|---|---|---|
| `RomGbaBattleAddSideDamageTaken` (`0x0800C75C`) | `sub_0800BFF4` (`BN4_AI_OF_SIDE`) | AI record `[0x02035B20 + side*0xC0 + 6]` | **Correct** (no change) |
| `RomGbaBattleCheckSoulUniteReq` (`0x0800B8B0`) | `sub_0800BFD0` (`AiGetRequestBits2`) | `[[actor+0x58] + 0x44] & 0x1000` | **Fixed** |
| `RomGbaBattleAccumOppHits3A` (`0x08013288`) | `sub_0800BFF4` (`BN4_AI_OF_SIDE`) | AI record `[0x02035B20 + (side^1)*0xC0 + 0x13]` | **Correct** (no change) |
| `RomGbaBattleMegaManTimeStopStep` (`0x08010C38`) | `sub_0800BFD0` + `sub_0800BFC0` (`BN4_AI_REQUESTS_CLEAR`) | `[[actor+0x58] + 0x44]` bit `0x800` (read & clear) | **Fixed** |
| `RomGbaBattleMegaManApplyHit` (`0x08013A48`) | `sub_0800BFB6` | `[[actor+0x58] + 0x44] |= 0x1000` (DarkSoul auto-save) | **Fixed** |

### `src/modern/core_karma_rom.c` (read-only audit)
- **Zero** occurrences of `0x02035B20`. No issues found.

## Tests & Note on `test_modern.c`

- **Updated 3 lines in the existing `cprep23` test block** (`tests/test_modern.c` lines 6892, 6899, 6911): the old test for `RomGbaBattleMegaManTimeStopStep` and `RomGbaBattleMegaManApplyHit` had asserted against `0x02035B20 + 1` instead of `aux23 + 0x45`; updated to `aux23 + 0x45`.
- **Appended isolated `{ /* cprep49: ... */ } /* cprep49 */` block** at the end of `tests/test_modern.c` with `static u8 ew49[0x40000]`, testing disagreement between `0x02035B20` and `[[actor+0x58]+0x44]` for all three fixed functions (`RomGbaBattleCheckSoulUniteReq`, `RomGbaBattleMegaManTimeStopStep`, `RomGbaBattleMegaManApplyHit`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep49.md`
