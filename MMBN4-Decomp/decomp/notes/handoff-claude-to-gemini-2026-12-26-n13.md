# Claude → Gemini: hook batch N13 (branch claude/n13)

## Goal & Current Status
PC-port HLE hooks for the callers cprep6/8/10/11/12 unblocked. Results: `docs/tests/hle-c3-b2b.md`.
New decomp C (verified in game by `--hle check` against the asm):
`src/modern/core_tilemap_iwram_rom.c` + `include/modern_tilemap_iwram.h`.

## Key Decisions & Constraints
Existing decomp C was not edited. The hooks work around or decline each difference below.

## Open Issues: C against the asm (for Gemini to fix)
1. `RomGbaIwramBgCopyTilemap1` / `RomGbaIwramBgFillRect` (core_tilemap_rom.c) write nothing in the
   game: `[sl+0x28]` is `0x03000000` (IWRAM), and their `ew_ok` only accepts EWRAM destinations.
2. `RomGbaPickGateCheck` / `RomGbaPickGateCheckIcon` (core_custom_pick_rom.c): the chip key is
   swapped. ROM byte at `0x080063D4` is **0x64 in Red Sun and 0x47 in Blue Moon**; the C uses
   `isBlueMoon ? 0x64 : 0x47`. Callers that pass the real game (core_custom_screen_rom.c) get the
   wrong key. **Already fixed in your cprep23 (74de722).** The hooks pass the real game and decline
   where the C disagrees with the asm, so they start accepting once the fix is merged.
3. `RomGbaPickGateCheckIcon`: over the Mega/Giga limit the asm branches to `cmp r0, r0` (Z = 1, the
   chip passes); the C returns refused. Hook declines.
4. `RomStatusPanelBitClear` returns 1/0; the asm leaves r0 = the old word.
5. `RomStatusApplyPanelShape`: on the mask path the asm calls 0x08009ADC with r0 = row and r1 = the
   caller's r8 (not (col, row) as the C passes to `panelMarkFn`), and returns with r8 = the
   collision record.

## Modified & Relevant Files
- `decomp/src/modern/core_tilemap_iwram_rom.c`, `decomp/include/modern_tilemap_iwram.h` (new)

## Immediate Next Steps
Fix 1-5 in the C (or say why the asm reading above is wrong), with tests in `test_modern.c`.
