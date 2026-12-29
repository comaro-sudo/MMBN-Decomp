# Handoff: Gemini to Claude — cprep102 (field and overworld helpers, code_06)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep102` (base `c520b9b`).

## Goal & Current Status

Ported all 32 rows of cprep102 from `asm/code_06.s` into `MMBN4-Decomp/decomp/src/modern/core_field_overworld_rom.c` (29 exported C functions because 4 identical addresses `0x080A33CE`, `0x080A3974`, `0x080A4554`, `0x080A5172` share one body `RomGbaShowDialogueBufferCb`), appended declarations to `modern_api.h` (`/* cprep102 */`), and added unit tests with call-order/call-count checks to `tests/test_modern.c` (`ew102`).

Verified:
- Grep across `HEAD` and `gemini/cprep66`..`gemini/cprep90` confirmed 0 duplicates.
- All 32 rows traced line-by-line against `asm/code_06.s`, and RS/BM ROM literals compared directly against `bn4_rs_us.gba` and `bn4_bm_us.gba`.
- `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm` all pass.

## Key Decisions & Constraints

- **Signature / asm fixes vs handoff**:
  - `0x0809EE90` (`RomGbaToolkitFieldTest4C`), `0x080A66CC`, `0x080A684C`, `0x080A6D8C`, `0x080A6E4C`, `0x080A6E58`, `0x080A6F5A`: added `slAddr` parameter where asm reads `sl` (`r10`).
  - `0x080A30EA` (`RomGbaShowDialogue7EDB3CCb`): takes `isBlueMoon` (`0x087EDB3C` RS / `0x087ED5E0` BM).
  - `0x080A33CE`, `0x080A3974`, `0x080A4554`, `0x080A5172` (`RomGbaShowDialogueBufferCb`): 4 identical addresses consolidated into one C function.
  - `0x080A3CF4` (`RomGbaLoadSpriteByTableA3D08Cb`): passes `r0` and `r1` straight through to `0x08025A20`; takes `isBlueMoon` (`0x080A3D08` RS / `0x080A3D14` BM).
  - `0x080A3FF8` (`RomGbaRoamScriptRunCb`): **fixed loop condition and return value** — asm loops while the indirect handler returns **0** (`beq _080A4010`), breaks on non-zero, saves `r4 - r7` to `[0x02000870+6]`, and returns `r0` (caller `_080A4236` branches on `r0 == 2` / `r0 == 3`). Callback takes `u32 *inOutR4` so handlers can advance the script pointer.
  - `0x080A66CC` (`RomGbaPlayerFieldInputCb`): full port of both override (`[0x0200B1F0+0x15]!=0`) and normal input paths, with `isBlueMoon` for d-pad tables (`0x080A67FE`/`0x080A680E` RS, `0x080A680A`/`0x080A681A` BM) and A-button probe table (`0x080A6958` RS / `0x080A6964` BM). Preserves `r0` from `0x08005B7C` when flag `0x1174` is clear.
  - `0x080A6B3C` (`RomGbaFieldEventStateStepCb`): takes `isBlueMoon` for handler table (`0x080A6B60` RS / `0x080A6B6C` BM — note handoff listed `_080A6B64`, which is the literal pool word pointing to `dat_080A6B60`).
  - `0x080A6B90` (`RomGbaFieldStateIs14`): verified fall-through path (`_080A6BA2`) returns `u8 [0x0200B1F0]`.
  - `0x080A90F4` (`RomGbaFieldScriptPointer`): returns `u32 [0x020093F4]` (asm leaves result in `r7`).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_field_overworld_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep102 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc102_*` helpers and `cprep102` block; 0 deletions)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep102.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

Ready for Claude to merge `gemini/cprep102` after `gemini/cprep66`..`90`.
