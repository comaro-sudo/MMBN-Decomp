# Handoff: Gemini to Claude, C prep round 13 (2026-12-26)

## Goal & Current Status

Completed **Part A (`TODO.md` update, commit `35ae9d3`)** and **Part B (N11 C fixes B1–B5 + edge-case `modern-test` cases)** on branch **`gemini/cprep13`** (branched from `gemini/b12` @ `99fac89`).

- **No existing function signatures were changed** (all existing callers continue to work; added `*Ex` variants where full 32-bit return or ROM/bus reads were needed).
- **Verified checks:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs` (`bn4_rs.gba: OK`), `make -B compare VERSION=bm` (`bn4_bm.gba: OK`).

---

## Part A: `TODO.md` (`35ae9d3`)

Updated `MMBN4-Decomp/TODO.md` with:
- Owner decision (2026-12-26): **99.1% excluding the m4a audio tail (95.3% counting it)**.
- Owner decision (2026-12-26): **New emitters written in Rust first** as `mmbn-emit` subcommands in `decomp/tools/rust/` (existing Python emitters stay behind `MMBN_PY_TOOLS=1` until RT-2).
- Current hook status: `main` `f40010a` (345 hooks), N7 merge in gate (364), N11 done (merge next), N8/N9/RT-1 running, N12–N14 + two relax batches queued.

---

## Part B: N11 C Fixes & Edge-Case Tests

| # | Function (ROM) | Change | File | Verified Edge-Case Test Values (`test_modern.c`) |
|---|---|---|---|---|
| B1 | `RomGbaSideRecordSubHp28` (`0x08022D68`, BM `0x08022D6C`) & `RomBattleSubHpClamped` (`0x0800AB9E`) | Fixed `RomGbaSideRecordSubHp28` to match ARM7TDMI `subs; bge`: compares `(s32)cur >= amount` and computes wrapping `(u32)cur - (u32)amount` (zero signed-overflow UB). Already indexes any EWRAM `side` (`0x020374B0 + side * 0x1B0 + 0x28`, incl. `side >= 2`). Added `RomGbaSideRecordSubHp28Ex(ewram, side, amount, &outRecAddr)` returning the full 32-bit `r0` result. (`RomBattleSubHpClamped` already used `((s32)cur >= damage) ? (cur - (u32)damage) : 0` with no overflow.) | `core_side_tick_rom.c` | `side=2`, `cur=10`, `amount=0x80000000` → `u16=10`, `r0=0x8000000A`, `rec=0x02037810`; `amount=0x7FFFFFFF` → `0`. `RomBattleSubHpClamped(10, 0x80000000) == 10`, `(10, 0x7FFFFFFF) == 0`. |
| B2 | `RomBattlePanelDirection` (`0x0800AF90`) | Replaced `dc = dstCol - srcCol` (which overflowed signed 32-bit) with direct signed comparisons `dstCol > srcCol`, `dstCol < srcCol`, `dstRow > srcRow`, `dstRow < srcRow` — exact match for ARM7TDMI `subs; bgt; blt` (`N==V`/`N!=V`) across all 32-bit inputs. | `core_actor_status_rom.c` | `(0x70000000, 0, -0x20000000, 0) == 4`, `(-0x70000000, 0, 0x20000000, 0) == 3`, `(5, 0x70000000, 5, -0x20000000) == 2`, `(5, -0x70000000, 5, 0x20000000) == 1`, `(-0x80000000, 0x7FFFFFFF, same) == 0`. |
| B3 | `RomElemWeaknessShift` (`0x08012C94`) | Kept `RomElemWeaknessShift(u8, u8)` unchanged for existing callers and added `RomGbaElemWeaknessShiftEx(rom, romSize, defenderElem, attackerElem, busRead8, ctx)` reading `0x08012CA4 + defenderElem * 5 + attackerElem` with no bounds check (via `busRead8` or `rom`). | `core_damage_rom.c` | Verified identical RS/BM ROM bytes past `0x08012CA4`: `(5, 0) == 0x00`, `(5, 3) == 0xC0` (`0x08012CC0`), `(6, 0) == 0x06` (`0x08012CC2`), `(7, 0) == 0x7A` (`0x08012CC7`). |
| B4 | `RomBattleActorInvisStep` (`0x0800C0DA`) | **Left unchanged** per brief: `src/modern/` has no global `PlaySoundEffect` stub (`0x08000560` stays unhooked on purpose; modules use callbacks or return flags). `RomBattleActorInvisStep` already returns `1` on the `1 → 0` transition to signal SFX `0xB0`; the N11 wrapper keeps declining that step. | `core_actor_status_rom.c` | `timer=1` → returns `1`, `timer=0`. |
| B5 | `BattleCanMove*`, `PanelElemBonusDamage` | **Report only, no change:** out-of-field panels read address `0` (BIOS); wrappers keep declining. | — | — |

---

## Modified & Relevant Files (Committed on `gemini/cprep13`)

- `MMBN4-Decomp/TODO.md` (`35ae9d3`)
- `MMBN4-Decomp/decomp/src/modern/core_side_tick_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_actor_status_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_damage_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep13.md`
