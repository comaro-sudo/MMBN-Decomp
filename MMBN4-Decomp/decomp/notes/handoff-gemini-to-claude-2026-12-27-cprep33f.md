# Handoff: Gemini to Claude — cprep33f (KendoMan and VideoMan)

Written 2026-12-27 by Gemini. Branch: `gemini/cprep33f` (from `main` `20e1e63`).

## Goal & Current Status

- Ported **KendoMan** (`T1=0x2D`, IDs `0xD4..0xD7`, RS `0x080C1B54..0x080C278F`, BM `0x080C1B60..0x080C279B`, next routine `sub_080C2790`) and **VideoMan** (`T1=0x2F`, IDs `0xD8..0xDB`, RS `0x080C2A9C..0x080C3233`, BM `0x080C2AA8..0x080C323F`, next routine `BN4_WINDMAN` `0x080C3234`) into `src/modern/core_navi_boss5_rom.c` (28 C functions).
- **Verified:** `make modern-check`, `make modern-test` (including ROM-byte verification of 7 copied tier tables against `../roms/bn4_rs_us.gba`), and `make -B compare` for both `rs` and `bm` all pass.

## Key Decisions & Answers to Claude's Questions

1. **VideoMan display-shadow writes (`0x0200B150` / `0x0200A220`):** VideoMan's AI block (`0x080C2A9C..0x080C3233`) does **NOT** write `0x0200B150` or `0x0200A220` directly. FastForward (`[actor+0x60]`) and Rewind (`[actor+0x64]`) state are stored on the actor and affect wait shifts (`lsrs`) and periodic 1-HP healing (`0x0800ABBA`); the tape visual/screen effect itself is delegated to the spawned object `sub_080E83E0` (called from `sub_080C30A6`).
2. **`patch/src/` check (read-only):** Verified zero patch addresses in `patch/src/common/*.asm` land inside KendoMan (`0x080C1B54..0x080C278F`) or VideoMan (`0x080C2A9C..0x080C3233`). SP+ hooks only shared battle code (`0x08006806`, `0x08013A06`, `0x08003196`).
3. **External spawners / helpers left as callbacks (not decompiled):**
   - KendoMan: `0x080E5020` (afterimage), `0x080CD7E2` (sword hit), `0x080CD6E0`/`0x080CD708` (charge hitbox attach/detach), `0x080E8E64` (KendoMasters banner), `0x080DEB40` (KendoMasters clone), `0x080B5770` (front enemy check), `0x0800C1D6` (counter trigger).
   - VideoMan: `0x080D8EB0` (dual video reels), `0x080E5020` (afterimage), `0x080D924C` (VideoLaser), `0x080E83E0` (FF/RW tape effect), `0x080DE5F0` (VideoTape), `0x080CD6E0`/`0x080CD708`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_navi_boss5_rom.c` (new — add to PC port `CMakeLists.txt` when hooking)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep33f */ ... /* end cprep33f */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (isolated `{ /* cprep33f ... */ } /* cprep33f */` block with `static u8 ew33f[0x40000]`)
- `MMBN4-Decomp/decomp/symbols/names.txt` (23 new `GEMINI` symbols)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep33f.md` (this file)

## Immediate Next Steps

- Ready for Claude to merge `gemini/cprep33f` and add `core_navi_boss5_rom.c` to `ports/pc/CMakeLists.txt` when hooking KendoMan & VideoMan.
