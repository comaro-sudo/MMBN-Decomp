# Handoff: Gemini to Claude — cprep25 (N12 & N13 C-vs-asm Fixes + Part B Survey)

## Goal & Current Status

- **Branch:** `gemini/cprep25` (branched from `gemini/cprep29` @ `aad68c2`, per `decomp/notes/handoff-claude-to-gemini-2026-12-27-cprep25.md`).
- **Part A (A1–A9):** All 9 C-vs-asm differences confirmed against the ROM asm and fixed (preserving existing signatures via `*Ex` where callers depended on old signatures). Zero new `.c` files, zero new cross-file C dependencies.
- **Part B:** Ported the pure 6-instruction leaf `RomCustomHidePreview` (`0x080205B8`) and completed the asm survey for `PlaySoundEffect`, `OpenCustomDialogue` (`0x0804E3B4`), the shuffle path under `0x08020350`, and the 10 unported callees blocking `0x0801E96C`.

## Part A: Summary of Fixes (All Confirmed Against ASM)

| # | Function(s) | File | Old Behaviour | New Behaviour (Verified Against ASM) | Test |
|---|---|---|---|---|---|
| A1 | `RomGbaPanelReserve` (`0x080143A8`), `RomGbaPanelUnreserve` (`0x080143CA`) | `core_enemy_ai_rom.c` | Used wrong panel address `0x02037A10 + (row-1)*0xA8 + (col-1)*0x1C` | Fixed `AiPanelAddr` to `0x0203AC70 + ((row*8 + col) * 0x20)` (`BN4_PANEL_PTR`), reserver `+0x14`, flags `+0x04`. Grep confirmed no other file uses `0x02037A10` as a panel table. | `test_modern.c` cprep25 A1 |
| A2 | `RomGbaActorSnapPosToPanel` (`0x0800AB64`) | `core_enemy_ai_rom.c` | Computed `(col*40 - 20)<<16`, `(row*24 + 54)<<16` (unsigned) | Fixed to sign-extended `(s8)col * 40 - 140 << 16` (`+0xFF740000`) and `(s8)row * 24 - 20 << 16` (`+0xFFEC0000`), matching `0x0800AB3E`. | `test_modern.c` cprep25 A2 |
| A3 | `RomEnemyMettaurPanelFlagsEx` (`0x080B3878`) | `core_enemy_ai_rom.c` | `RomEnemyMettaurPanelFlags` masked `side & 1` | Added `*Ex` indexing `tableAddr + (side << 3)` in `rom` without masking (bounds-checked against `romSize`). | `test_modern.c` cprep25 A3 |
| A4 | `RomGbaBattleCurrentQueuedChipEx` (`0x0800BFD6`) | `core_navi_pal_rom.c` | `RomBattleCurrentQueuedChip` returned `0xFFFF` past `0x50` | Added `*Ex` reading `[qAddr + 2 + 2*idx]` bounded only by EWRAM size (`0x02000000..0x02040000`). | `test_modern.c` cprep25 A4 |
| A5 | `RomAiTargetRowOrSelfEx` (`0x0800A17A`) | `core_enemy_ai_rom.c` | Fell back to `actorAddr` for non-EWRAM `targetActorAddr` | Added `*Ex` taking `RomGbaReadMem8Fn` so non-EWRAM targets read `[target+0x13]` via bus callback. | `test_modern.c` cprep25 A5 |
| A6 | `RomGbaPickGateCheckIcon` (`0x08008592`) | `core_custom_pick_rom.c` | Set `passed = 0` on `used > limit` | Fixed to match `0x080085EE: cmp r0, r0; pop {r0}`: returns `r6` with `*outGatePassed = 1` (`Z = 1`, pass!). Convention: `*outGatePassed` carries the ARM Z flag (`1` = Z set / pass, `0` = Z clear / refuse). `0x080085F4` (`RomGbaPickGateCheck`) verified to branch directly to `pop {r0}` without `cmp r0, r0`, so it keeps `passed = 0`. | `test_modern.c` cprep25 A6 |
| A7 | `RomStatusPanelBitClear` / `Ex` (`0x08012980`) | `core_status_effects_rom.c` | Returned `1`/`0` | Returns `oldVal` (exact `r0` left by asm); added `*Ex` with `u32 *outWasSet` for Z flag (`(oldVal & mask) != 0`). Zero other C callers depended on `1`/`0`. | `test_modern.c` cprep25 A7 |
| A8 | `RomStatusApplyPanelShapeEx` (`0x08012894`) | `core_status_effects_rom.c` | Mask path passed `(c, r)` and ignored `r8` | Added `*Ex(..., u32 *ioR8)`: mask path calls `panelMarkFn(row, callerR8, ctx)` and both paths set `*ioR8 = collAddr` on return (matching asm `push {r0}; ...; pop {r0}; mov r8, r0`). | `test_modern.c` cprep25 A8 |
| A9 | `RomGbaIwramBgCopyTilemap1` (`0x08001DFC`), `RomGbaIwramBgFillRect` (`0x08001E18`) | `core_tilemap_rom.c` | EWRAM-only | Marked superseded by N13's `core_tilemap_iwram_rom.c` (`include/modern_tilemap_iwram.h`); no duplicate copy created. | Existing EWRAM tests kept |

## Part B: Survey & New Leaf

1. **New Leaf Ported:**
   - `0x080205B8` (RS == BM): `RomCustomHidePreview` (`CustomHidePreview` in `names.txt`) — pure 6-instruction leaf called by `0x08020350` on Select press (`[r5+0x18]=[r5+2]; [r5+1]=0x0C; [r5+2]=0`).
2. **`PlaySoundEffect` (`0x08000560`) Callback Candidates:**
   - Passing `PlaySoundEffect` as a callback (`RomStatusPlaySfxFn`) completes: `RomStatusInvisStep` (`0x080123A8`), `RomCustomInputStep` (`0x08020350`, along with `OpenCustomDialogue` + shuffle), `RomCustomPickChip` (`0x0801F73C`), and `RomCustomUnpickChip` (`0x0801F8D6`).
3. **`OpenCustomDialogue` (`0x0804E3B4`, BM `0x0804E3C0`) — NOT a leaf:**
   - Calls `ZeroFillByWord` (`0x08000938`), `CopyHalfwords` (`0x08000982`), `DmaQueue_PushMode2` (`0x0800087C`), `CopyByEightWords` (`0x080009A8`), plus **3 unported callees**: `0x080538F8`, `0x0805393C`, `0x0804E660`. Also copies ROM palettes to IWRAM (`0x03002C30`, `0x03002800`) and queues VRAM upload to `0x0600D580`.
4. **Shuffle Path Under `0x08020350`:**
   - `0x080205B8` (Select): pure leaf, ported above (`RomCustomHidePreview`).
   - `0x080205C6` (R/L Run confirm): calls `BattleGetModeFlags` (`0x08007EEC`, has C) + `OpenCustomDialogue` (`0x0804E3B4`, unported) for normal battles, or writes tutorial state `[r5+0x60..+0x65]` for modes `0x40..0x43`.
   - `0x0802019E` (Shuffle hand when `[r5+0x14] != 0` & `[r5+0x1A] != 0`): calls `ZeroFillByWord` (`0x08000938`), `0x080202A4` (count unpicked hand chips, unported), `CopyHalfwords` (`0x08000982`), and writes shuffled deck buffer `0x020364B0..0x02036510`.
5. **What Blocks `0x0801E96C` (14 callees total):**
   - **Already have C (4):** `0x0801EB06`, `0x0801EA1E`, `0x080159A6`, `0x08015B9E`.
   - **Still lack C (10):** `0x0801E1B4`, `0x080088EA`, `0x08007ED6`, `0x080166F0`, `0x08008A0C`, `0x08008A00`, `0x08008916`, `0x0800B9C0`, `0x08015B24`, `0x08015B54`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_enemy_ai_rom.c` (A1, A2, A3, A5)
- `MMBN4-Decomp/decomp/src/modern/core_navi_pal_rom.c` (A4)
- `MMBN4-Decomp/decomp/src/modern/core_custom_pick_rom.c` (A6)
- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (A7, A8)
- `MMBN4-Decomp/decomp/src/modern/core_tilemap_rom.c` (A9 superseded note)
- `MMBN4-Decomp/decomp/src/modern/core_custom_screen_rom.c` (Part B `RomCustomHidePreview`)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+6 prototypes)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+1 symbol `CustomHidePreview`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (A1–A8 + Part B regression tests)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep25.md` (this file)

## Verification (Verified)

All four required checks passed on WSL (`Ubuntu-24.04`):
- `make modern-check`: **OK (140 files)**
- `make modern-test`: **ALL PASSED** (zero warnings with `-O2 -Wall -Wextra -Werror`)
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1817 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1817 symbols)

## Immediate Next Steps

- Ready for Claude review and N12/N13 wrapper decline cleanup on `gemini/cprep25`.
