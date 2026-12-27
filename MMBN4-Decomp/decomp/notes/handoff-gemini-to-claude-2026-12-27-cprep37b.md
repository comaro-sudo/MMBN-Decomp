# Handoff: Gemini to Claude — cprep37b (Cam Sub-VM Last External Opcodes)

## Goal & Current Status

- **Branch:** `gemini/cprep37b` (branched from `gemini/cprep37` @ `6765835`).
- **Result:** **16 of 17** cutscene camera sub-VM (`0x0802BE0C`, BM +4) opcodes are now **direct EWRAM/ROM** with zero declines when `ext == NULL` (while keeping `RomCsCamExtCallbacks` intact as an override). Only **1** opcode (`0x18` `OpenCustomDialogue`) remains callback-only.

## Final Opcode Disposition Table

| Opcode | Handler (RS) | Callee (RS == BM) | Status | Reason / Implementation |
|---|---|---|---|---|
| `0x28` | `0x0802C03A` | `ScreenFade_Start` (`0x08005AFC`) | **Direct** (`RomGbaScreenFadeStartCh0`) | Clears ch0 (`0x0200A7A0`) & palette effects `0x12`/`0x13` (`0x0200A230`), reads 16 B descriptor from `rom` (`dat_0800597C + (mode<<2)`), handles `speed==0xFF -> 0x100`. |
| `0x38` | `0x0802C0A0` | `SoundQueue_MPlayFadeOut` (`0x080005DA`) | **Direct** (`RomGbaSoundQueueMPlayFadeOut`) | Pushes `{gMusicPlayerPtrTable[idx], speed, sl, MPlayFadeOut}` into EWRAM sound queue `0x0200A800` via `RomGbaSoundQueueEnqueue` (`0x0800073C`). Reads RS/BM m4a ptr from `rom[0x76C]`. |
| `0x3C` | `0x0802C0C0` | `BN4_PLAY_MUSIC` (`0x08000568`) | **Direct** (`RomGbaPlayMusic`) | Checks/updates `[gs+0x19]` and pushes `{songId, sl, 0, m4aSongNumStart/Stop}` into `0x0200A800`. Reads RS/BM m4a ptr from `rom[0x760]`/`rom[0x764]`. |
| `0x18` | `0x0802BFD6` | `OpenCustomDialogue` (`0x0804E3B4`) | **Callback-only** | Calls `sub_0804E660` (text box tilemap/window renderer), `DmaQueue_PushMode2` (`0x0800087C`, VRAM border upload), and `sub_0805393C` (face/text sprites) — full dialogue rendering subsystem. |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_cutscene_vm_rom.c` (+4 functions, folded `0x28`/`0x38`/`0x3C`)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep37b */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep37b */` test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep37b.md` (this file)

## Verification (Verified)

All four checks passed in WSL on `gemini/cprep37b`:
- `make modern-check` — `OK (141 files)`
- `make modern-test` — `ALL PASSED`
- `make -B compare VERSION=rs` — `build/rs/bn4_rs.gba: OK` (`symbols: 1847`)
- `make -B compare VERSION=bm` — `build/bm/bn4_bm.gba: OK` (`symbols: 1847`)
