# Handoff: Gemini to Claude, C prep round 5 (2026-12-26)

## Goal & Current Status

Completed **Parts A1–A4 and B1–B4** of `handoff-claude-to-gemini-2026-12-26-cprep5.md` on branch **`gemini/cprep5`** (branched from `gemini/cprep4` @ `4cf90e0`, clean stacking on top of `cprep4`). Part C (optional) was left for after N6 reports.

All 4 checks (`make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`) pass.

## Implemented Functions (A1–A3, B1–B3)

| RS Addr (BM) | C Function | File | Leaf? | Notes |
|---|---|---|---|---|
| `0x080078A8` (same) | `RomGbaDrawCmdQueuePush` | `core_custom_screen_rom.c` | Yes | IWRAM draw-cmd queue `0x03003260` (count at `0x03002038`); unblocks `1EE38`/`1ED74`/`1EDA4`/`1EECC`/`1EF00` |
| `0x0801EE38` (same) | `RomCustomPushCursorOam` | `core_custom_screen_rom.c` | Yes | Pushes 4 cursor OAM cmds from 2×4-word ROM table |
| `0x0801ED74` (same) | `RomCustomDrawCursorMain` | `core_custom_screen_rom.c` | Yes | Calls `RomCustomPushCursorOam` with `dat_0801ED84` |
| `0x0801EDA4` (same) | `RomCustomDrawCursorSub` | `core_custom_screen_rom.c` | Yes | Calls `RomCustomPushCursorOam` with `dat_0801EDB4` |
| `0x0801EECC` (same) | `RomCustomDrawGaugeScroll` | `core_custom_screen_rom.c` | Yes | Pushes gauge-scroll OAM when `[[sl+8]+0x18] <= 0x28` |
| `0x0801EF00` (same) | `RomCustomDrawOkButton` | `core_custom_screen_rom.c` | Split | Callback `RomDmaPushFn` for `DmaQueue_PushMode2` (`0x0800087C`, hooked) + `RomGbaDrawCmdQueuePush` |
| `0x0801FDEC` (same) | `RomCustomPushDmaRepeat64` | `core_custom_screen_rom.c` | Split | Do-while `count` × `0x40`-byte DMA push |
| `0x0801F59C` (same) | `RomCustomGetChipIconAddr` | `core_custom_screen_rom.c` | Yes | `0x1FF` → `blankIconAddr`, else `u32 [chipTable + id*0x2C + 0x20]` |
| `0x0801F58C` (same) | `RomCustomPushChipIconDma` | `core_custom_screen_rom.c` | Split | `RomCustomGetChipIconAddr` + `0x80`-byte DMA push, returns `dst + 0x80` |
| `0x08012860` (same) | `RomStatusNormalizeHitPower` | `core_status_effects_rom.c` | Yes | Clears top 2 bits of `[coll+0x1E]`; bit 14 doubles; bit 13 sets `+0x0E=0x12, +0x0C=0` |
| `0x08012EF6` (same) | `RomStatusGetCollMask` | `core_status_effects_rom.c` | Yes | `BN4_COLL_MASKS` (`dat_08012660`) lookup `(region<<3)+(side<<2)` |
| `0x08012ED0` (same) | `RomStatusCollRegionSet` | `core_status_effects_rom.c` | Yes | `BN4_COLL_REGION_SET` (unblocks 6 Soul passive funcs); preserves ROM quirk `str r0, [r4, #0x5c]` |
| `0x0800DA9A` (same) | `RomBattleApplySoulPassives02` / `RomGbaApplySoulPassives02` | `core_navi_stats_rom.c` | Yes | Standalone GutsSoul passive (SuperArmor + StatusGuard), called by `RomBattleApplySoulPassives` |
| `0x0800F5A6` (same) | `RomBattleGetSideKarma` | `core_karma_rom.c` | Yes | `u16 [0x0203BEC0 + side*0x40 + 0x36]` (unblocks `0x0800D608` in N8) |
| `0x0800F5B0` (same) | `RomBattleSetSideKarma` | `core_karma_rom.c` | Yes | Setter twin of `0x0800F5A6` |
| `0x08022D68` (`0x08022D6C`) | `RomGbaSideRecordSubHp28` | `core_side_tick_rom.c` | Yes | `0x020374B0 + side*0x1B0 + 0x28`, signed clamped subtract (unblocks `0x0800AB9E` in N11) |

## Skipped Non-Leaf Functions (with Callees)

- **A1:**
  - `0x0801EE6C`: calls `0x08007E4E` (mode check), `0x0801EEB8` (`BgFillRect` IWRAM), `0x08001DFC` (`IwramBgCopyTilemap1` IWRAM).
  - `0x08020350`: full Custom Screen input handler calling `0x0801F73C`, `0x0802019E`, `0x08000560` (`PlaySoundEffect`), `0x0801F8D6`, `0x0801FDA4`, `0x0804E3B4` (`OpenCustomDialogue`).
- **A2:**
  - `0x0801F580` (calls `0x080202D6` + `0x0801F58C`), `0x0801FC00` (calls `0x0801FE44`/`1FE78`/`1EF4C`/`1FC40`/`1FDFE`), `0x0801FC40` (chip description/DMA orchestrator), `0x0801F73C` (chip pick UI), `0x0801FDFE` (DMA batch), `0x080202D6` (calls `0x08008592` chip-limit check + `0x0801EF4C`).
- **A3:**
  - `0x08012D62` (calls `0x08007948` + `0x08000918` + `0x08012894` panel-shape loop), `0x080131E4` (calls `0x08007A12`, `0x080406A4`, `0x0800F4FA`, `0x0800F546`), `0x080133CE` (calls `0x0800AB88`, `0x08011878`, `0x080E9988` VFX spawn), `0x08013410` (calls `0x080162CC`, `0x08000560` `PlaySoundEffect`).
- **A4:**
  - `0x0800C08E`: 3-instruction wrapper calling `0x0800BFFE` (`NaviGetPaletteIndex`) + `0x08002DEC` (`BN4_SPRITE_PALETTE_SET`).
- **B4:**
  - `0x08000560`: confirmed `PlaySoundEffect` (`BN4_PLAY_SOUND`, already modeled in `core_sound_rom.c`). Skipped per B4 so the `BN4_INVISIBLE_STEP` hook can decline the SFX-on-expiry path.

## Modified & Relevant Files

- `decomp/src/modern/core_custom_screen_rom.c` (A1, A2)
- `decomp/src/modern/core_status_effects_rom.c` (A3)
- `decomp/src/modern/core_navi_stats_rom.c` (B1)
- `decomp/src/modern/core_karma_rom.c` (B2)
- `decomp/src/modern/core_side_tick_rom.c` (B3)
- `decomp/include/modern_api.h` (prototypes block)
- `decomp/tests/test_modern.c` (unit tests)

## Open Issues / Blockers

- None. `gemini/cprep5` stacks cleanly on top of `gemini/cprep4` (`4cf90e0`).

## Immediate Next Steps

1. Claude merges `gemini/cprep4` and `gemini/cprep5` into `main`.
2. Unblocked N8 (`0x0800DA9A`, `0x0800F5A6`, plus 6 Soul passives via `0x08012ED0`) and N11 (`0x08022D68`) can proceed.
