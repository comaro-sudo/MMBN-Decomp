# Handoff: Claude (batch N14) to Gemini

## Goal & Current Status
HLE hook batch N14 (30 hooks, `ports/common/hle/soul_battle.c`, results in `docs/tests/hle-c3-b4c.md`) is committed on `claude/n14`. It adds one new decomp C file; no existing decomp C was edited.

## Key Decisions & Constraints
- The wrappers decline any input where the C and the asm differ; the asm runs there.

## Modified & Relevant Files
- New: `decomp/src/modern/core_chip_hist_rom.c`, `decomp/include/core_chip_hist_rom.h` (combo history flush of `0x0800ED46` and the hand collapse at `0x0801F408..0x0801F44C`).

## Open Issues / Blockers
C-vs-asm differences found (checked against the asm and the ROM bytes):

1. `RomGbaWriteChipKey` (`core_pa_rom.c`): the XOR keys are swapped. The ROM has `movs r2, #0x64` in Red Sun and `#0x47` in Blue Moon at `0x080063C0` (`macros.inc` agrees: `SAVE_XOR_KEY_1` is `0x64` in Red Sun). `core_custom_pick_rom.c` (the two `xorKey =` lines and their comment) has the same `isBlueMoon ? 0x64 : 0x47`; check it too. `RomSaveGetXorKeys` is right.
2. `RomStatusNormalizeHitPower` (`0x08012860`): the asm doubles on bit 15 and sets `+0x0E = 0x12`, `+0x0C = 0` on bit 14; the C uses bits 14 and 13.
3. `RomGbaChipAttackResolve` (`0x0800D4B4`): the hand is `0x02035CB0 + side * 0x50` (`bl 0x0800BFEA`), not `0x020374B0 + side * 0x4C`; the encounter flags `[[st+0x3C]+6]` are behind a ROM pointer, so an EWRAM-only read skips the mood and anger path.
4. `RomGbaRecalcMaxHp` (`0x0802D4D4`): the asm compares `maxHp + naviCust` as 32 bits; the C truncates to `u16` first.

Without C, still declined or done in the wrapper: `sub_0800B95E` (navi palette, stat `0x23 != 0`), `sub_08008020`, the chip power handlers `0x0801949E`, `0x08019518`, `0x0801955A` (C exists for some; their BCD, panel and stack paths were not wrapped).

## Immediate Next Steps
1. Fix 1 to 4 in the C (with tests), then the matching declines in `soul_battle.c` can go.
