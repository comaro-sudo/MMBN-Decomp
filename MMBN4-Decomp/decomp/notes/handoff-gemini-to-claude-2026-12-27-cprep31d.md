# Handoff: Gemini to Claude — cprep31d (Boomer Rename + Real Lark & Walla, 2026-12-27)

## Goal & Current Status

- **Branch:** `gemini/cprep31d` (branched from `main` @ `6d4aad6`).
- **Part A (DONE):** Renamed all 31b `Lark` (`0x080BA7F4`) symbols, C functions, prototypes, `names.txt` entries, and `test_modern.c` tests to `Boomer` (enemy IDs `0x19..0x1E`, T1=`0x14`).
- **Part B (DONE):** Ported real **Lark** (`0x080BE34C..0x080BE884`, T1=`0x24`, enemies `0x55..0x5A`, 8 functions) and **Walla** (`0x080BE888..0x080BEB66`, T1=`0x25`, enemies `0x67..0x6C`, 6 functions) into `decomp/src/modern/core_virus_ai_rom.c` (14 new functions total, all BM = RS + `0x0C`).
- **Deferred to `31e`:** **Gaia** (`0x080BB158`, T1=`0x17`) — skipped to keep the round focused and within the ~25-function cap.

## Key Decisions & Constraints

- **Reused existing C:** `RomGbaLarkDecision` (`0x080BE47C`) calls `RomGbaVirusFindByNameRange` (`0x080B6568`, already in `core_virus_ai_rom.c`) directly to scan sibling Larks (`0x55..0x5A`).
- **Exact register width:** `RomGbaWallaState7Attack` sub 4 (`0x080BEB46`) uses `ldrh` + `subs #1` + `bge`, so timer `0 -> -1` (`0xFFFF`) exits to state 6. Preserved with `s32` arithmetic.
- **Merge conventions:** `/* cprep31d */ ... /* end cprep31d */` in `modern_api.h`, `}; /* RomGbaVirusC31dCbs */`, `} /* cprep31d */\n\n` in `test_modern.c`.

## Part A: Boomer Rename Mapping (31b `0x080BA7F4`)

| Old 31b Name | New Name | RS Addr | BM Addr |
|---|---|---|---|
| `RomGbaLarkTypeRoutine` | `RomGbaBoomerTypeRoutine` | `0x080BA7F4` | `0x080BA800` |
| `RomGbaLarkInit` | `RomGbaBoomerInit` | `0x080BA81C` | `0x080BA828` |
| `RomGbaLarkUpdate` | `RomGbaBoomerUpdate` | `0x080BA87C` | `0x080BA888` |
| `RomGbaLarkState6Decision` | `RomGbaBoomerState6Decision` | `0x080BA8B8` | `0x080BA8C4` |
| `RomGbaLarkState7Move` | `RomGbaBoomerState7Move` | `0x080BAA4C` | `0x080BAA58` |
| `RomGbaLarkState8Attack` | `RomGbaBoomerState8Attack` | `0x080BAB50` | `0x080BAB5C` |

## Part B: New Functions & Per-Level Tables

### Real Lark (T1 = `0x24`, enemies `0x55..0x5A`, RS `0x080BE34C..0x080BE884`, BM = RS + `0x0C`)

| C Function | RS Addr | BM Addr | Notes |
|---|---|---|---|
| `RomGbaLarkTypeRoutine` | `0x080BE34C` | `0x080BE358` | Increments `[actor+0x89]` toward `[actor+0x88]` |
| `RomGbaLarkUpdate` | `0x080BE3FE` | `0x080BE40A` | `BN4_PRESTEP` + `BN4_STATE_RUNNER(0x080BE414)` + post |
| `RomGbaLarkDecision` | `0x080BE47C` | `0x080BE488` | Checks cooldown, `row!=2`, held chip, sibling `0x55..0x5A` via `RomGbaVirusFindByNameRange` |
| `RomGbaLarkTryMove` | `0x080BE4D4` | `0x080BE4E0` | Panel check `(0x20, 0x0F880080)` + `0x0800F83C` fallback |
| `RomGbaLarkResetHeldChip` | `0x080BE5CE` | `0x080BE5DA` | Pure leaf |
| `RomGbaLarkCheckHeldChip` | `0x080BE650` | `0x080BE65C` | Chips `0x81`, `0x8E`, `0x7B`, `0x5F` |
| `RomGbaLarkState7Slide` | `0x080BE6D4` | `0x080BE6E0` | Smooth slide (subs `0x080BE6F0`, `0x080BE788`) |
| `RomGbaLarkState8Attack` | `0x080BE7D6` | `0x080BE7E2` | Spawns `0x080D4ADA` at frame 6, counter window `0x0A`, 15f recovery |

| Tier | Cooldown (`0x080BE3F8`) | Slide Speed (`0x080BE75C`) | Dur H (`0x080BE77C`) | Dur V (`0x080BE782`) | Damage (`0x080BE86C`) | Param (`0x080BE860`) |
|---|---|---|---|---|---|---|
| 0 (V1) | 240 (`0xF0`) | `0x00008000` | 80 (`0x50`) | 48 (`0x30`) | 20 | 0 |
| 1 (V2) | 220 (`0xDC`) | `0x0000999A` | 67 (`0x43`) | 40 (`0x28`) | 50 | 0 |
| 2 (V3) | 200 (`0xC8`) | `0x0000B333` | 57 (`0x39`) | 34 (`0x22`) | 80 | 1 |
| 3 (EX) | 180 (`0xB4`) | `0x0000CCCD` | 50 (`0x32`) | 30 (`0x1E`) | 120 | 1 |
| 4 (SP) | 160 (`0xA0`) | `0x0000E666` | 44 (`0x2C`) | 26 (`0x1A`) | 160 | 2 |
| 5 (Ω)  | 160 (`0xA0`) | `0x00010000` | 40 (`0x28`) | 24 (`0x18`) | 200 | 2 |

### Walla (T1 = `0x25`, enemies `0x67..0x6C`, RS `0x080BE888..0x080BEB66`, BM = RS + `0x0C`)

| C Function | RS Addr | BM Addr | Notes |
|---|---|---|---|
| `RomGbaWallaTypeRoutine` | `0x080BE888` | `0x080BE894` | Stationary virus type routine |
| `RomGbaWallaUpdate` | `0x080BE8FE` | `0x080BE90A` | `BN4_PRESTEP` + `BN4_STATE_RUNNER(0x080BE914)` + post |
| `RomGbaWallaDecision` | `0x080BE970` | `0x080BE97C` | Held chip check, status `& 0xA000`, same-row attack |
| `RomGbaWallaResetHeldChip` | `0x080BE9D2` | `0x080BE9DE` | Pure leaf |
| `RomGbaWallaCheckHeldChip` | `0x080BE9EE` | `0x080BE9FA` | Recovery `0x6E` (`+80`) / `0x70` (`+150`) at `HP <= 3/4 MaxHP` after 60f, plus `0x81`/`0x7B` |
| `RomGbaWallaState7Attack` | `0x080BEAB8` | `0x080BEAC4` | Spawns twin `0x080D4D06` (`r4=tier` & `tier+0x100`), dmg `{20,50,80,120,160,200}` (`0x080BEB40`), 140f (`0x8C`) recovery |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_virus_ai_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/symbols/names.txt`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep31d.md`

## Verification

- Verified `make modern-check`, `make modern-test` (including ROM-byte checks of `0x0BE3F8`, `0x0BE77C`, `0x0BE86C`, `0x0BE860`, `0x0BEB40`), and `make -B compare` for both `rs` and `bm`.

## Immediate Next Steps

- Merge `gemini/cprep31d` into `main`; update any 31b hook wrappers from `Lark` → `Boomer`.
- Gaia (`0x080BB158`) + next virus families go into `cprep31e`.
