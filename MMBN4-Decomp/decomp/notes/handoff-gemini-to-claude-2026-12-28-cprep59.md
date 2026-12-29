# Handoff: Gemini to Claude — cprep59 (OpenCustomDialogue and its two missing callees)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep59` (branched from `main` @ `91b62f5`).

## Goal & Current Status

**Complete and verified.**

Added `MMBN4-Decomp/decomp/src/modern/core_dialogue_open_rom.c` with ROM-traced C for:
- `0x0804E660` RS / `0x0804E668` BM: `RomGbaDialogueSetSubFlags` (`[dlg + 0x3E] |= mask`, pure EWRAM leaf).
- `0x0805393C` RS / `0x08053948` BM: `RomGbaDialogueClearTextBuffers` and callback form `RomGbaDialogueClearTextBuffersCb` (zeroes `[dlg+0x70]`, `[dlg+0x0F]`, `[dlg+0x7C]` and calls `ZeroFillByEightWords` (`0x08000958`) 3 times on `0x0200D920`, `0x0200E820`, `0x06015700`, each `0x0F00` B).
- `0x0804E3B4` RS / `0x0804E3BC` BM: `RomGbaOpenCustomDialogue` and callback form `RomGbaOpenCustomDialogueCb` (`OpenCustomDialogue`). All 4 ROM data addresses (`dat_0804E4A8`, `dat_08756028`, `dat_087562A8`, `dat_0869F4BC`) are caller-passed via `struct RomGbaOpenCustomDialogueAddrs`; DMA, VRAM, and IWRAM copies go through callbacks. Calls `RomGbaDialogueSetFlags` (`0x080538F8`, RS `0x080538F8` / BM `0x08053904`) from `core_cutscene_vm_rom.c` without modifying that file.

### Verified
- `make modern-check`: **OK (163 files)**.
- `make modern-test`: **ALL PASSED** (`-Wall -Wextra -Werror`) — tests index 0, index 3, `[gs+0] != 0x18` (8 calls) vs `[gs+0] == 0x18` (7 calls), byte-identical EWRAM state between plain and callback forms, and `RomGbaDialogueClearTextBuffersCb` 3-call order.
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`**.
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`**.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_dialogue_open_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (`/* cprep59 */` block appended)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (`tc59_*` helpers + `{ /* cprep59: ... */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep59.md`

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep59` and hooks `OpenCustomDialogue` (`0x0804E3B4` RS / `0x0804E3BC` BM), `0x0804E660`, and `0x0805393C`.
