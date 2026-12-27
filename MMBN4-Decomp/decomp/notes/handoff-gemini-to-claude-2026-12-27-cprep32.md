# Handoff: Gemini to Claude — cprep32 (Soul Navi Bosses Group 1: GutsMan, FireMan, AquaMan)

## Goal & Current Status

- **Branch:** `gemini/cprep32` (branched from `gemini/cprep31` @ `f3e6db7`, independent of cprep37/39).
- **Bosses chosen:** **GutsMan**, **FireMan**, and **AquaMan** (Claude's recommended pick: contiguous in `code_07.s`, met in both versions, all share the same generic Navi framework).
- **New C file:** `MMBN4-Decomp/decomp/src/modern/core_navi_boss_rom.c` (**27 ROM-traced EWRAM-only C functions**, zero cross-file C dependencies; all BM = RS + `0x0C`).
- **Answers to Open Issues:**
  1. **Shared helpers:** All three share `BN4_NAVI_PRESTEP` (`0x080135A8`, cprep23), `BN4_NAVI_RUNNER` (`0x08013DB4`, cprep24), generic Navi states 0..5 (cprep26; FireMan wraps states 3..5 to dismiss his companion flame `[actor+0x74]`), `BN4_SET_ACTION` (`0x0800C9AC`), and `BN4_RANDOM_PANEL` (`0x0800F734`).
  2. **Per-version & SP/DS differences:** HP/tier/base-atk are **data** in `BN4_ENEMY_STATS` (`0x08011888`, identical RS & BM; upgraded by `BN4_ID_RAISE` `0x0800B036`). GutsMan/FireMan/AquaMan also have **per-tier code tables** indexed by `[actor+4]` (`0..3`), plus one explicit `tier != 0` branch in FireMan (`0x080B7EF8`, unlocking his phase-2 super attack).

## Per-Level Tables (V1 / α / β / Ω = Tiers 0..3; RS == BM except GutsMan `0x080B75B8` ptr)

### GutsMan (`0x84..0x87`, `BN4_GUTSMAN` `0x080B73C8` / BM `0x080B73D4`, `BN4_GUTSMAN_STATES` `0x080B7458`)
- **State table (11 entries):** 0–5 generic Navi states, 6 `GutsMan_State6_Decision` (`0x080B7484`), 7–10 attack/move executors in `code_09.s` (`0x080F0434`, `0x080F050A`, `0x080F05BA`, `0x080F069A` — deferred).
- **Per-level values (`BN4_GUTSMAN_TABLES` `0x080B73AC`):**
  | Tier | ID | HP | Move Delay (`73AC`) | Hammer/Punch Dmg (`2×73B0`) | Hammer Flags (`73B4`) | Shockwave (`73BC`) | Rocket Dmg (`73C4`) | Moves (`75B4`) |
  |---|---|---|---|---|---|---|---|---|
  | V1 (0) | `0x84` | 500 | 50f | 30 | `0x00FF` | 20 (×1) | 5 | 5 |
  | α (1) | `0x85` | 900 | 42f | 120 | `0x0000` | 80 (×2) | 15 | 4 |
  | β (2) | `0x86` | 1300 | 36f | 240 | `0x0001` | 160 (×3) | 30 | 3 |
  | Ω (3) | `0x87` | 1700 | 30f | 300 | `0x0201` | 200 (×3) | 50 | 2 |

### FireMan (`0x90..0x93`, `BN4_FIREMAN` `0x080B7DB4` / BM `0x080B7DC0`, `BN4_FIREMAN_STATES` `0x080B7E5C`)
- **State table (12 entries):** 0–2 generic, 3–5 companion-dismiss wrappers (`0x080B7E8C`/`0x080B7EA0`/`0x080B7EB4`), 6 `FireMan_State6_Decision` (`0x080B7EC8`), 7–11 executors in `code_09.s` (`0x080EDD2E`, `0x080F1810`, `0x080F18F4`, `0x080F19D6`, `0x080F1AAC` — deferred).
- **Per-level values:** HP **500 / 1000 / 1500 / 2000**; Move Delay (`0x080B81AC`) **30 / 25 / 20 / 20**f; `tier != 0` unlocks phase-2 super (`0x0C`) in `0x080B7EF8`.

### AquaMan (`0xA8..0xAB`, `BN4_AQUAMAN` `0x080B820C` / BM `0x080B8218`, `BN4_AQUAMAN_STATES` `0x080B82A8`)
- **State table (11 entries):** 0–5 generic, 6 `AquaMan_State6_Decision` (`0x080B82D4`), 7–10 executors in `code_09.s` (`0x080F4434`, `0x080F450E`, `0x080F45EC`, `0x080F46A0` — deferred).
- **Per-level values:** HP **500 / 1000 / 1500 / 1800**; Move Delay (`0x080B84EC`) **60 / 50 / 40 / 30**f; Attack Dmg (`BN4_AQUAMAN_TABLES` `0x080B81F8`/`8200`/`8204`) **20 / 80 / 160 / 200**; WaterBomb count (`0x080B8208`) **0 / 1 / 2 / 2**; Pipe `BN4_PICK16_ROWS` (`0x080B84A0`) **16:0 / 12:4 / 8:8 / 8:8**.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_boss_rom.c` (NEW — 27 functions, all BM = RS + 0x0C)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep32 */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep32` block, 23 symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep32 */` test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep32.md` (this file)

## Verification (Verified)

All four checks passed in WSL on `gemini/cprep32`:
- `make modern-check` — `OK (142 files)`
- `make modern-test` — `ALL PASSED`
- `make -B compare VERSION=rs` — `build/rs/bn4_rs.gba: OK` (`symbols: 1869`)
- `make -B compare VERSION=bm` — `build/bm/bn4_bm.gba: OK` (`symbols: 1869`)

## Immediate Next Steps

- Merge `gemini/cprep32` alongside `gemini/cprep37` and `gemini/cprep39` (all three branch cleanly from `f3e6db7` with isolated `cprep<N>` blocks in shared files).
- Follow-up round for the `code_09.s` attack executors (`0x080F0434..`, `0x080F1810..`, `0x080F4434..`) and remaining Soul Navi bosses (Roll, WindMan, SearchMan, NumberMan, MetalMan, JunkMan, ProtoMan, ThunderMan, WoodMan).
