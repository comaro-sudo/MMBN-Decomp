# Handoff: Gemini to Claude — cprep93 (battle HUD, navi attack records)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep93`, based on `c520b9b`.

## Goal & Current Status

Implemented all 22 functions of cprep93 (battle HUD, navi attack records, map state) in `MMBN4-Decomp/decomp/src/modern/core_battle_hud_navi_rom.c`, declared them in `modern_api.h` (`/* cprep93 */`..`/* end cprep93 */`), and added unit tests with call-order/call-count assertions in `tests/test_modern.c`.

All 4 checks (`make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`) are run and verified before commit.

## Key Decisions & Constraints

- **No duplicates skipped**: Grepped all 22 addresses across `HEAD` and `gemini/cprep66`..`gemini/cprep102`; none were implemented yet (only referenced as a callback comment in `gemini/cprep92`).
- **Signature / name / behavior fixes from full asm**:
  - `0x08015B6E` (`RomGbaHudStartNumberChangeCb`): Reads `sl` (`[[slAddr+0x18]+0x44]+0x24`), so `slAddr` was added as a parameter.
  - `0x08016454` (`RomGbaHudCloseMessage100Cb`): Preserves and forwards caller's `r0, r1, r2` (with `r3=0, r4=0, r5=0x02037CE0`) into `sub_0801650C`; added `r0, r1, r2` parameters.
  - `0x080164A4` (`RomGbaHudFlag8000Active`, renamed from proposed `RomGbaHudFlag200Active`): Literal `_08016500` is `0x00008000`, not `0x200`.
  - `0x08016916` (`RomGbaHudDrawDigitByTableCb`): Live inputs are `r0, r1, r2, r3, r4` (`r0` indexes `[0x020363F0+0x2C+r0]`, `r2`/`r3` pass through to `sub_0805397C`); RS/BM ROM pointers `textArcAddr` (`dat_0874A780`), `fontGfxAddr` (`dat_0868DF5C`) and table pointers are parameters.
  - `0x0801695C` (`RomGbaHudCopyDigitTilesCb`): Reads `sl` (`[slAddr+0x44]+0x70+set*4`) and does not read ROM directly (`fontGfxAddr = dat_0868DF5C` is passed as a parameter and added to `tileIdx*0x40`); `r3` is the VRAM destination passed to `DmaQueue_PushMode2`.
  - `0x08020F42` (`RomGbaMapShowActorDialogueCb`): Reads `sl` (`[[slAddr+0x18]+0xD]`) and passes `textArcAddr` (`dat_08749294`, differs RS/BM) as parameter.
  - `0x080222B4` (`RomGbaNaviSetupAttackRecordCb`): Takes `fnTableAddr`, `dmgTableAddr`, `elemTableAddr` (RS `0x08022324/34/44`, BM `+4`) as parameters.
  - `0x08022BA6` (`RomGbaNaviChargeTimeValueCb`): Does not read ROM (`0xFFFF` and `0x1000` are literal constants).
  - `0x08022FCC` (`RomGbaNaviAttackRowRead`): `_080230D0` holds EWRAM address `0x02037A70`, NOT a ROM table; reads `ewram`, returns `r0 = u16[+0]`, outputs `r1 = u32[+4]`, `r2 = u16[+2]`, `r3 = u32[+8]`.
  - `0x080230F0` (`RomGbaActorFlagsNotTestCb`): Takes `actorAddr` (`r0`) and callback `sub_08012F96`; does not need `ewram` or `rom`.
- **Register / flag outputs**:
  - `0x08015AF4`: `r0` = 0 if deactivated, 1 if not found.
  - `0x08016148`: `r0` = 0, 1, or 2.
  - `0x0801617E`: `r0` = 0 on success, 1 on refusal.
  - `0x0801627C`: `r3` (returned as `u32`) = `[0x020363F0+0x48] & 0x320` (and Z flag).
  - `0x08016440`, `0x080164A4`: `r0` = 0 or 1.
  - `0x08016454`: `r0` = 0 on success, 1 on busy/failure.
  - `0x080222B4`: `r0` = return value of indirect handler.
  - `0x08022BA6`: `r0` = `0xFFFF` or u16 `[sub_0800BFEA(side)+2]`.
  - `0x08022FCC`: `r0` = u16[+0], `r1` = u32[+4], `r2` = u16[+2], `r3` = u32[+8].
  - `0x080230F0`, `0x08023106`: `r0` = 0 or 1.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_battle_hud_navi_rom.c` (new, 22 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep93 */`..`/* end cprep93 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc93_*` helpers and `{ /* cprep93 */ }` block, 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep93.md` (this file)

## Open Issues / Blockers

None.

## Immediate Next Steps

- Merge `gemini/cprep93` into the integration branch and wire PC port hooks for the 22 functions.
