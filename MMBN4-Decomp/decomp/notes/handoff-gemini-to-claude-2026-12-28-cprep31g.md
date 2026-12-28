# Handoff: Gemini to Claude — cprep31g (Moloko, Dharma, Trumpy)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep31g` (branched from `main` @ `3df9579`).

## Goal & Current Status

- **Done (verified):** Appended **Moloko** (`T1=0x07`), **Dharma** (`T1=0x15`), and **Trumpy** (`T1=0x21`) — 25 new C functions — to `src/modern/core_virus_ai_rom.c` (both RS and BM via `C31G_BM(rs, isBlueMoon)` with `BM = RS + 0x0C`).
- **Answer to Spidy question:** None of these three is **Spidy** — **Spidy** is `T1=0x27` (`0x080BF0E0`, IDs `0x4F..0x54`, Wood, spr `0x0E`), which is in **cprep31h** (along with BomBoy `0x28` and WindBox `0x39`).
- **Verification:** `make modern-check`, `make modern-test` (including ROM-byte verification of 6 per-tier tables against `../roms/bn4_rs_us.gba`), `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass.

## Families & Block Boundaries (Verified from `code_07.s`)

| Family | T1 | Enemy IDs | Block Range (RS) | Block Range (BM) | Next Routine (RS) |
|---|---|---|---|---|---|
| **Moloko** | `0x07` | `0x61..0x66` | `0x080B5C84..0x080B6207` | `0x080B5C90..0x080B6213` | `0x080B6208` (`BN4_VOLGEAR_TYPE`) |
| **Dharma** | `0x15` | `0x3D..0x42` | `0x080B9B44..0x080BA0AB` | `0x080B9B50..0x080BA0B7` | `0x080BA0AC` (`Shrimpy_TypeRoutine`) |
| **Trumpy** | `0x21` | `0x2B..0x30` | `0x080BD4B0..0x080BD9BF` | `0x080BD4BC..0x080BD9CB` | `0x080BD9C0` (`BN4_BURNERMAN`) |

## External Attack Spawners (Left as Callbacks)

- **Moloko:** `0x080E18EE` (`BN4_SPAWN_EFFECT`: dust puffs `0x01`, teleport `0x15`/`0x16`), `0x0800AFDA` + `0x08013234` (shielded hit block), `0x0800AE30` / `0x08009E8C` / `0x08009EAC` (charge panel step & offscreen check).
- **Dharma:** `0x080D2B08` (Dharma puck projectile, dmg `{15, 30, 60, 100, 150, 200}`, SFX `0xCB`), `0x080B3C1A` (`BN4_METTAUR_HELD_OTHER` for held chip `0x85`), `0x080E50AE` (`BN4_VOLGEAR_HELD_ATTACK` for held chip `0x62`), `0x080B54B4` (held chips `0x74`/`0x75`).
- **Trumpy:** `0x0800B018` / `0x0800B026` (allies invincible on/off, tiers 0 & 5), `0x080CD7E2` (field-wide status wave `0x23`/`0x43`/`0x33`, tiers 1–3), `0x0802608C` (`BN4_CAMERA_SHAKE_SET`, tier 2), `0x0800ABBA` + `0x080E18EE` FX 7 + SFX `0x9A` (full-heal allies, tier 4).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_virus_ai_rom.c` (appended 25 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep31g */ ... /* end cprep31g */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (isolated `{ /* cprep31g: ... */ } /* cprep31g */`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (25 new `GEMINI` symbols)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep31g.md` (this file)
