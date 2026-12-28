# Handoff: Gemini to Claude — cprep33g (ShadeMan and LaserMan)

Written 2026-12-27 by Gemini. Branch: `gemini/cprep33g` (from `main` `20e1e63`).

## Goal & Current Status

- Ported **both** **ShadeMan** (`T1=0x04`, IDs `0xB4..0xB7`, RS `0x080B40C8..0x080B4FDB`, BM `0x080B40D4..0x080B4FE7`, next routine `sub_080B4FDC`) and **LaserMan** (`T1=0x29`, IDs `0xD0..0xD3`, RS `0x080BFAEC..0x080C03F3`, BM `0x080BFAF8..0x080C03FF`, next routine `sub_080C03F4`) completely in `src/modern/core_navi_boss6_rom.c` (28 C functions — no `33g2` split needed).
- **Verified:** `make modern-check`, `make modern-test` (including ROM-byte verification of 6 copied tier tables against `../roms/bn4_rs_us.gba`), and `make -B compare` for both `rs` and `bm` all pass.

## Key Decisions & Answers to Claude's Questions

1. **ShadeMan bat/HP-drain healing:** Neither ShadeMan's own block (`0x080B40C8..0x080B4FDB`) nor his spawned bat/drain objects (`sub_080CF2D4`, `sub_080CF73E`, `sub_080CFB6C`) call `BattleActorSubHP` (`0x0800AB92`) or `0x0800ABBA` (`BattleActorAddHP`). (By contrast, **LaserMan**'s `sub_080BFC30` heals 1 HP every `{10,8,6,4}` frames via `sub_0800ABBA` whenever panel type `0x0B` is present on either side.)
2. **`patch/src/` check (read-only):** Verified zero patch addresses in `patch/src/common/*.asm` land inside ShadeMan (`0x080B40C8..0x080B4FDB`) or LaserMan (`0x080BFAEC..0x080C03F3`). SP+ hooks only shared battle code (`0x08006806`, `0x08013A06`, `0x08003196`).
3. **External spawners / helpers left as callbacks (not decompiled):**
   - ShadeMan: `0x080CEFA2` (ClawWave), `0x080CF2D4` (BatAttack), `0x080CF73E` (tier-3 counter-drain), `0x080CFB6C` (BatSwarm split bats), `0x08015AF4`/`0x08015ABC` (vanish shadow/effect), `0x08007FB4` (story battle escape after 5 vanishes when flag `0x04/0x16` clear), `0x0800C1D6`.
   - LaserMan: `0x080D0A40` (SkyBeam), `0x080D5596` (LaserBeam), `0x080E3DDE` (DarkHole), `0x080E3EEC` (StatusBeam), `0x080BDD2C` (panel picker).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_boss6_rom.c` (new — add to PC port `CMakeLists.txt` when hooking)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep33g */ ... /* end cprep33g */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (isolated `{ /* cprep33g ... */ } /* cprep33g */` block with `static u8 ew33g[0x40000]`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (25 new `GEMINI` symbols)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep33g.md` (this file)

## Immediate Next Steps

- Ready for Claude to merge `gemini/cprep33g` and add `core_navi_boss6_rom.c` to `ports/pc/CMakeLists.txt` when hooking ShadeMan & LaserMan.
