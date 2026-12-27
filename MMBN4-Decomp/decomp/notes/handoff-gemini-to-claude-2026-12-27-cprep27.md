# Handoff: Gemini to Claude — cprep27 (Duo 1: Frame, Decision & Movement)

## Goal & Current Status

- **Branch:** `gemini/cprep27` (branched from `gemini/cprep26` @ `fba6680`, initiated from `plan/decomp/09-cprep-queue.md` row 27).
- **Scope ported:** **15 ROM-traced EWRAM-only C functions** covering Duo's idle/stun overrides, state-6 AI decision engine (`0x080C0568..0x080C06A4`), state-7 wait timer (`0x080C092C`), and the complete 5-stage state-8 vertical jump/slide movement machine (`0x080C0986..0x080C0ABC`) in `decomp/src/modern/core_status_effects_rom.c` (no new `.c` files, no new cross-file C dependencies).
- **Full Duo state table mapped (`dat_080C04F8`, 16 entries, BM = RS + `0x0C`):**
  - Entries `0, 2, 3, 5` → already ported in `cprep26` (`0x08010D30`, `0x08010DF8` `DuoDeletionState` [WP-D2], `0x08010E88`, `0x08010FAE`).
  - Entries `1, 4, 6, 7, 8` → ported here in `cprep27` (`0x080C0538`, `0x080C0548`, `0x080C0568`, `0x080C092C`, `0x080C0986`).
  - Entries `9..15` → Duo attacks & recovery (`0x080C1106`, `0x080C0AE4`, `0x080C0DAC`, `0x080C0FF6`, `0x080C0F34`, `0x080C0C1C`, `0x080C0940`) for `cprep28` (and `0x080C06B8` phase-2 pattern shuffle for `cprep29`).
- **Deferred (`BN4_NAVI_PRESTEP_DUO` `0x0801374A`):** Shares the same missing-C callees as `BN4_NAVI_PRESTEP` (`0x080129FC`, `0x08013288`, `0x0800B0F6`, `0x08022258`); stays deferred until those callees are ported.

## Patch Interactions

- **WP-D2 (`DuoDeletionState` `0x08010DF8`):** Table entry 2 of `dat_080C04F8` (`0x080C0500` RS / `0x080C050C` BM) is hooked by WP-D2.
- **WP-D6 (StatMAX / HP thresholds):** `0x080C05A0` (`RomGbaDuoDecisionChooseAction`) reads `[actor+0x24]` (curHP) and `[actor+0x26]` (maxHP) to check `curHP <= (maxHP >> 1)` for Duo's phase-2 threshold (safe up to 32,767 HP since both are `u16` compared as `s32`).

## Ported Function Table (15 functions — Verified against RS/BM asm, BM = RS + 0x0C)

| RS Addr | BM Addr | Name (`names.txt`) | C Function (`core_status_effects_rom.c`) | Test |
|---|---|---|---|---|
| `0x080C0538` | `0x080C0544` | `DuoState1Idle` | `RomGbaDuoState1Idle` | cprep27 block |
| `0x080C0548` | `0x080C0554` | `DuoState4StunHold` | `RomGbaDuoState4StunHold` | cprep27 block |
| `0x080C0568` | `0x080C0574` | `DuoState6DecisionDispatch` | `RomGbaDuoState6DecisionDispatch` | cprep27 block |
| `0x080C0584` | `0x080C0590` | `DuoDecisionPhaseDispatch` | `RomGbaDuoDecisionPhaseDispatch` | cprep27 block |
| `0x080C06A4` | `0x080C06B0` | `DuoRoll6In16` | `RomGbaDuoRoll6In16` | cprep27 block |
| `0x080C05A0` | `0x080C05AC` | `DuoDecisionChooseAction` | `RomGbaDuoDecisionChooseAction` | cprep27 block |
| `0x080C0640` | `0x080C064C` | `DuoDecisionFollowUp` | `RomGbaDuoDecisionFollowUp` | cprep27 block |
| `0x080C0658` | `0x080C0664` | `DuoStartMove` | `RomGbaDuoStartMove` | cprep27 block |
| `0x080C092C` | `0x080C0938` | `DuoState7WaitTimer` | `RomGbaDuoState7WaitTimer` | cprep27 block |
| `0x080C0986` | `0x080C0992` | `DuoState8MoveDispatch` | `RomGbaDuoState8MoveDispatch` | cprep27 block |
| `0x080C09AC` | `0x080C09B8` | `DuoMoveInit` | `RomGbaDuoMoveInit` | cprep27 block |
| `0x080C09F0` | `0x080C09FC` | `DuoMoveRise` | `RomGbaDuoMoveRise` | cprep27 block |
| `0x080C0A38` | `0x080C0A44` | `DuoMoveSlide` | `RomGbaDuoMoveSlide` | cprep27 block |
| `0x080C0A70` | `0x080C0A7C` | `DuoMoveDrop` | `RomGbaDuoMoveDrop` | cprep27 block |
| `0x080C0ABC` | `0x080C0AC8` | `DuoMoveLandWait` | `RomGbaDuoMoveLandWait` | cprep27 block |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (+15 Duo functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+15 prototypes + 3 callback typedefs)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+16 names including `DuoFrameTick` `0x080C04E2`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep27 edge test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep27.md` (this file)

## Verification (All 4 Checks Passed — Verified)

- `make modern-check`: **OK (140 files)** (`-Wall -Wextra -Werror`)
- `make modern-test`: **ALL PASSED**
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1717 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1717 symbols)
