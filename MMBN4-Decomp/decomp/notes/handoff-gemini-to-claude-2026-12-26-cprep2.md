# Handoff: Gemini to Claude, C prep round 2 (2026-12-26)

## Goal & Current Status

Completed **all items (A1–A7 and B1–B6)** of `handoff-claude-to-gemini-2026-12-26-cprep2.md` on branch **`gemini/cprep2`** (branched from `main` @ `63c8f70`):

- **Part A (Fixes A1–A7):** Committed at `9b2c736`.
- **Part B (New ROM-traced C, 6 new `*_rom.c` files, 90 new functions):**
  - **B1** `core_ngplus_rom.c` — 30 pure leaves (`62a0b56`)
  - **B2** `core_sprite_loader_rom.c` — 3 callback-split loaders (`b43afdc`)
  - **B3** `core_camera_scroll_rom.c` — 4 pure leaves (`b43afdc`)
  - **B4** `core_status_effects_rom.c` — 27 GBA-EWRAM leaves/splits (`80bb94d`)
  - **B5** `core_custom_screen_rom.c` — 11 GBA-EWRAM leaves/splits (`9593117`)
  - **B6** `core_enemy_ai_rom.c` — 12 shared AI helpers + 3 Mettaur AI leaves (`e4d9366`)
- **Provenance updated:** `decomp/notes/modern-c-provenance.md` (85 / 139 ROM-traced).
- **Verification:** `make modern-check` (139 files), `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm` all pass (verified before final commit).

## Key Decisions & Constraints

- **A5 decision (legacy host-pointer C):** Kept `core_object_list.c` and the legacy `RomSpriteCache*` helpers in `core_oam_rom.c` untouched so existing `test_modern.c` coverage stays intact; the port uses `core_object_list_rom.c` and `core_sprite_cache_rom.c` (GBA-EWRAM).
- **A6 sprite setters changed to unmasked OR (`core_oam_rom.c`):**
  - `RomSpriteObjSetPaletteBank` (`0x0800309C`) — removed `& 0x0Fu` mask; shifts `bank << 4` unmasked.
  - `RomSpriteObjSetPaletteBankRaw` (`0x08002E20`, new) — ORs raw `r1` unmasked into `attr2Hi`.
  - `RomSpriteObjSetPriority` (`0x08002E80`) — removed `& 3u` mask; shifts `prio << 2` unmasked.
  - `RomSpriteObjSetFlip` (`0x08002FAE` / `0x08002FD0`) — removed `& 3u` mask; shifts `flip << 4` unmasked.
  - Hook wrappers in `ports/` can now drop range declines for these functions.
- **A7 `names.txt` LZ77 swap:** `0x08111890` (BM `0x081118A4`) is now `SWI_LZ77UnCompVram` (SWI `0x12`, 16-bit VRAM) and `0x08111894` (BM `0x081118A8`) is now `SWI_LZ77UnCompWram` (SWI `0x11`, 8-bit WRAM).
- **B4 naming:** Prefixed with `RomStatus*` (instead of `RomBattle*`) so it coexists cleanly with `core_battle_col_rom.c`'s host-struct API while giving C3-B3 a uniform GBA-EWRAM API.
- **Scratch RAM:** All new tests in `test_modern.c` stay out of `0x0203C000..0x0203DB6F` (battle kind-3 object pool).

## Modified & Relevant Files

All edits are strictly inside `MMBN4-Decomp/decomp/` on branch `gemini/cprep2`:

- `decomp/src/modern/core_battle_queue_rom.c` (A1 `RomBattleSideCountDown` wrap, A2 `RomBattleScaleByPlaythrough` 0xFF cap)
- `decomp/src/modern/core_panel_rom.c` (A3 pure leaf `RomPanelStepCell` w/ type 8 `+0xE`, type `0xA` sand bit-15 gate, split flag/SFX outputs)
- `decomp/src/modern/core_tilemap_rom.c` (A4 `do-while` for `RomBgTilemapWriteRowWrap` / `ColWrap`)
- `decomp/src/modern/core_oam_rom.c` (A6 unmasked OR sprite setters + `RomSpriteObjSetPaletteBankRaw`)
- `decomp/symbols/names.txt` (A7 swapped `SWI_LZ77UnCompVram` / `SWI_LZ77UnCompWram`)
- `decomp/src/modern/core_ngplus_rom.c` (B1, new)
- `decomp/src/modern/core_sprite_loader_rom.c` (B2, new)
- `decomp/src/modern/core_camera_scroll_rom.c` (B3, new)
- `decomp/src/modern/core_status_effects_rom.c` (B4, new)
- `decomp/src/modern/core_custom_screen_rom.c` (B5, new)
- `decomp/src/modern/core_enemy_ai_rom.c` (B6, new)
- `decomp/include/modern_api.h` (appended one prototype block per new file at the end)
- `decomp/tests/test_modern.c` (appended unit test blocks for A1–A6 and B1–B6)
- `decomp/notes/modern-c-provenance.md` (updated ROM-traced module table)

## Function & Address Table (B1–B6)

### B1: `core_ngplus_rom.c` (C2-B5, RS == BM; `isBlueMoon` selects `NGPLUS_POOL_SOUL_FLAG` `0x18` vs `0x21`)

| RS/BM Addr | C Function | Leaf? | Notes |
|---|---|---|---|
| `0x08000EC0` / `0x08000F0C` | `RomNgPlusBackupEventFlags` / `RestoreEventFlags` | Yes | 15 pairs, GBA EWRAM (`slAddr`, `r7`); matches `core_ngplus_rom.c` header |
| `0x08000F68` / `0x08000FB0` | `RomNgPlusBackupTournamentFlags` / `RestoreTournamentFlags` | Yes | |
| `0x08000FEE` / `0x08001028` | `RomNgPlusBackupLibraryBits` / `RestoreLibraryBits` | Yes | |
| `0x0800107C` / `0x08001092` | `RomNgPlusBackupPaLibraryBits` / `RestorePaLibraryBits` | Yes | |
| `0x080010B0` / `0x0800111A` | `RomNgPlusBackupNaviCustAndRecords` / `RestoreNaviCustAndRecords` | Yes | |
| `0x080011BC` / `0x080011E4` | `RomNgPlusBackupLinkAndVsData` / `RestoreLinkAndVsData` | Yes | |
| `0x08001224` / `0x08001288` | `RomNgPlusBackupShopAndMailData` / `RestoreShopAndMailData` | Yes | |
| `0x08001308` / `0x08001324` | `RomNgPlusBackupSoulIcons` / `RestoreSoulIcons` | Yes | |
| `0x08001350` / `0x0800136A` | `RomNgPlusBackupSoulPool` / `RestoreSoulPool` | Yes | Takes `isBlueMoon` |
| `0x0800138C` / `0x0800139E` | `RomNgPlusBackupMysteryData` / `RestoreMysteryData` | Yes | |
| `0x080013B4` / `0x080013EC` | `RomNgPlusBackupFoldersAndPack` / `RestoreFoldersAndPack` | Yes | |
| `0x0800143C` / `0x08001460` | `RomNgPlusBackupItemsAndSubChips` / `RestoreItemsAndSubChips` | Yes | |
| `0x08001490` / `0x080014A6` | `RomNgPlusBackupKeyItems` / `RestoreKeyItems` | Yes | |
| `0x080014C4` / `0x0800158C` | `RomNgPlusBackupExtraSaveSlots` / `RestoreExtraSaveSlots` | Yes | |
| `0x08001680` / `0x080016F0` | `RomNgPlusBackupCoreStats` / `RestoreCoreStats` | Yes | |

### B2: `core_sprite_loader_rom.c` (RS == BM)

| RS/BM Addr | C Function | Leaf? | Notes |
|---|---|---|---|
| `0x08002A4A` | `RomGbaSpriteCacheLoadList` | Split | Callback `RomLz77DecompFn` for `0x08111894`; budget `< 0x02040000` |
| `0x08002AEC` | `RomGbaSpriteCachePreload` | Split | Callbacks for `BN4_ENEMY_RECORD` (`0x08011878`) + LZ77; budget `< 0x02033000` |
| `0x08002BA6` | `RomGbaSpriteCacheLoadEnemyTemp` | Split | Calls `RomGbaSpriteCacheClearNextSlot`; does not advance count or `+0x34` |

### B3: `core_camera_scroll_rom.c` (C4-B1 neighbor, RS == BM)

| RS/BM Addr | C Function | Leaf? | Notes |
|---|---|---|---|
| `0x080260BC` | `RomCameraApplyScrollAll3` | Yes | BG0/1/2 HOFS/VOFS from camera `[sl+0x1C]` |
| `0x080260DA` | `RomCameraApplyScrollBg01` | Yes | BG0/1 HOFS/VOFS |
| `0x080260FA` | `RomCameraApplyScrollBg1Only` | Yes | BG1 HOFS/VOFS |
| `0x08026122` | `RomCameraApplyScrollBg0Only` | Yes | BG0 HOFS/VOFS |

### B4: `core_status_effects_rom.c` (C3-B3 prep, RS == BM)

| RS/BM Addr | C Function | Leaf? | Notes |
|---|---|---|---|
| `0x0800AE58` | `RomStatusStepAllTimed` | Split | All 5 timers (`+0x10..+0x16, +0x1C`); returns `sub_080E23B2` VFX spawn mask |
| `0x08012DB2` | `RomStatusCollSyncPanel` | Yes | `[coll+8..9] = [actor+0x12..0x13]` |
| `0x08012DC0` | `RomStatusCollDeactivate` | Yes | `[coll+1] = 0` |
| `0x08012DC8` | `RomStatusCollSetActive` | Yes | `[coll+1] = val` |
| `0x08012DCE` | `RomStatusBarrierSet` | Yes | `BN4_BARRIER_SET` via `dat_080185E0` |
| `0x08012DEC` | `RomStatusBarrierClear` | Yes | `[actor+0x50] = 0`, `[coll+4] = 0` |
| `0x08012F82` | `RomStatusSetBits` | Yes | `[coll+0x64] |= mask` |
| `0x08012F8C` | `RomStatusClearBits` | Yes | `[coll+0x64] &= ~mask` |
| `0x08012F96` | `RomStatusGetBits` | Yes | returns `[coll+0x64]` |
| `0x08012F9C` | `RomStatusSetAilmentBits` | Yes | `[coll+0x68] |= mask` |
| `0x08012FA6` | `RomStatusClearAilmentBits` | Yes | `[coll+0x68] &= ~mask` |
| `0x08012FB0` | `RomStatusGetAilmentBits` | Yes | returns `[coll+0x68]` |
| `0x08013212` | `RomStatusSetGiven` | Yes | `[coll+0x0E] = val` |
| `0x08013218` | `RomStatusClearAllAilments` | Yes | clears `0xE800`/`0x8068` + `+0x10..+0x16` |
| `0x08013234` | `RomStatusClearStunAilment` | Yes | clears `0x0800`/`0x08` + `+0x10` |
| `0x0801324A` | `RomStatusCheckHitStop` | Yes | if `[coll+0x54]&0x10` -> `[actor+0x2A]=0xFFFF` |
| `0x080133C0` | `RomStatusDecFlinchTimer` | Yes | decrements `[coll+0x0B]` if nonzero |
| `0x08013444` | `RomStatusSetParam` | Yes | `[coll+0x74] = (hi<<8)+lo` |
| `0x08013470` | `RomStatusApplyPendingAilment` | Yes | applies `[coll+0x0F]` via `dat_08018550` |
| `0x08013498` | `RomStatusApplyPendingAilmentGroup1` | Yes | same, only if `(code>>4)==1` |
| `0x080134C4` | `RomStatusApplyAilmentCode` | Yes | explicit `code` via `dat_08018550` |
| `0x080134EC` | `RomStatusClearScratch` | Yes | zeroes `[coll+0x6C]` and `[coll+0x70]` |
| `0x080134F6` | `RomStatusStepShadowTimer` | Split | timer `+0x18`; returns 1 if SFX `0xB0` needed |
| `0x08013548` | `RomStatusCancelShadowOnHit` | Yes | clears `+0x18` if `[coll+0x54]&4` |
| `0x08013560` | `RomStatusClearShadowTimer` | Yes | `[coll+0x18] = 0` |
| `0x08013568` | `RomStatusResetHitFrameState` | Yes | zeroes `+0x0D,+0x0F,+0x48,+0x28..0x3B`, clears `0x106` |
| `0x08013588` | `RomStatusZeroHitDamageSlots` | Yes | zeroes `+0x28..0x3B` |

**Remaining uncovered damage/status functions in `code_01.s` (non-leaf / orchestrators):**
- `0x08012D1E`, `0x08012D62`, `0x08012D9A`, `0x08012ED0` (`BN4_COLL_REGION_SET`), `0x08012EF6`, `0x08012F44` (`BN4_HIT_EFFECT`), `0x08012FB6` (WoodSoul grass heal orchestrator), `0x08012FF2` (Poison/Grass panel step), `0x08013058` (Fire/Aqua panel extinguish), `0x080131E4` (karma/emotion hit update), `0x0801325A` (hit-stop + AI queue clear), `0x08013288`/`0x080132A2` (AI drain/heal), `0x080132E6`/`0x08013318` (Holy/Dark panel karma revert), `0x0801335A` (Ice panel slide), `0x080133CE` (weakness hit VFX), `0x08013410` (counter-hit SFX), `0x080135A8` (`BN4_NAVI_PRESTEP`).

### B5: `core_custom_screen_rom.c` (C3-B2 prep, RS == BM)

| RS/BM Addr | C Function | Leaf? | Notes |
|---|---|---|---|
| `0x0801ED30` | `RomCustomTilemapFillRect` | Yes | WxH rect in `0x02036170` (stride `0x1E`) |
| `0x0801F1FE` | `RomCustomMarkUsedSoulBit` | Yes | ORs `(1<<soulId)>>1` into `[0x0203BF88]` |
| `0x0801F210` | `RomCustomConsumeRegChipFlag` | Yes | clears `[[sl+0x18]+0x17]`, sets `[queue+0x3C]=1` |
| `0x0801F5CC` | `RomCustomCodeTileAddr` | Yes | code -> tile addr (table bases passed as args for RS/BM) |
| `0x0801F5EC` | `RomCustomDealHandFromDeck` | Yes | deals `0x0203BE80` -> `0x02036440` |
| `0x0801F63C` | `RomCustomHandHasDeckOff` | Yes | duplicate deck-offset check |
| `0x0801FAF8` | `RomCustomUpdateHandTilePalettes` | Yes | 10× 2×2 tile palettes at `0x020362F8` |
| `0x0801FD80` | `RomCustomChipNameBank` | Yes | 9-bit chipId -> bank0/bank1 + 8-bit index |
| `0x080200F4` | `RomCustomShuffleUnpickedDeck` | Split | callback `RomShuffleU16Fn` for `0x08000B4A` |
| `0x0802019E` | `RomCustomPrepareShuffleScratch` | Split | callback `RomShuffleU16Fn`; uses `0x0203AC30` + `dat_08020294` |
| `0x08020232` | `RomCustomWriteBackShuffledDeck` | Yes | writes `0x0203AC30` back to `0x0203BE80` |

**Skipped Custom Screen functions (DMA/UI/OAM orchestrators):** `0x0801E884..0x0801EB06` (main Custom Screen state machine/UI), `0x0801ED74..0x0801EF00` (OAM cursor/DMA push), `0x0801F034` (queue commit), `0x0801F226..0x0801F29A` (attack-plus fold), `0x0801F548..0x0801F5BC` (chip/code DMA), `0x0801F674..0x0801F8D6` (icon/window draw), `0x0801FB6E..0x0801FEE0` (tilemap/DMA preview), `0x080202D6` (`sub_08008592` chip-limit wrapper).

### B6: `core_enemy_ai_rom.c` (C4-B3 prep)

| RS Addr (BM) | C Function | Leaf? | Notes |
|---|---|---|---|
| `0x0800A17A` (same) | `RomAiTargetRowOrSelf` | Split | Pure leaf of `BN4_ENEMY_PLAYER_ROW` |
| `0x0800A192` (same) | `RomAiTargetColRowOrSelf` | Split | Pure leaf of opponent `(col, row)` or self |
| `0x0800AE10` (same) | `RomAiInRangeExclusiveLow` | Yes | `min(a,b) < v <= max(a,b)` |
| `0x0800AE30` (same) | `RomAiInRangeInclusive` | Yes | Preserves asm `blt`/`ble` asymmetry |
| `0x0800BFB6` (same) | `RomAiSetRequestBits` | Yes | `[ai+0x44] |= mask` |
| `0x0800BFC0` (same) | `RomAiClearRequestBits` | Yes | `BN4_AI_REQUESTS_CLEAR` |
| `0x0800BFCA`/`BFD0` (same) | `RomAiGetRequestBits` | Yes | returns `[ai+0x44]` |
| `0x0800BFD6` (same) | `RomAiGetCurrentQueuedChip` | Yes | reads current chip from `0x02035CB0 + side*0x50` |
| `0x0800BFEA` (same) | `RomAiQueueSlotAddr` | Yes | `0x02035CB0 + side*0x50` |
| `0x0800BFF4` (same) | `RomAiOfSideAddr` | Yes | `BN4_AI_OF_SIDE` (`0x02035B20 + side*0xC0`) |
| `0x0800C052` (same) | `RomAiKarmaPaletteTier` | Yes | karma -> 4 / 0 / 3 / 2 |
| `0x0800C09A` (same) | `RomAiTakeSideData` | Yes | `BN4_AI_TAKE` |
| `0x080B36E8` (`0x080B36F4`) | `RomMettaurDecideState` | Split | Queue-head/guard/wait/blind/confuse/chase/attack |
| `0x080B37C0` (`0x080B37CC`) | `RomMettaurConfusedWaitStep` | Split | Confused RNG attack roll & 50f wait timer |
| `0x080B37F8` (`0x080B3804`) | `RomMettaurNextChaseRow` | Yes | Row-step toward `targetRow` |

**Remaining AI work for C4-B3:** All other viruses (`code_07.s`), Soul Navis (Roll, GutsMan, WindMan, SearchMan, FireMan, ThunderMan, ProtoMan, NumberMan, MetalMan, JunkMan, AquaMan, WoodMan), non-Soul bosses (TopMan, ShadeMan, BurnMan, ColdMan, SparkMan, LaserMan, KendoMan, VideoMan), and final bosses (Bass, Duo) in `code_07.s`/`code_08.s`. Note that `code_07.s` addresses shift by `+0x0C` in BM.

## Open Issues / Blockers

- None. All 4 checks (`modern-check`, `modern-test`, `make -B compare` RS & BM) pass on `gemini/cprep2`.

## Immediate Next Steps

1. Claude merges `gemini/cprep2` into `main`.
2. Claude updates hook wrappers for A1–A4 and drops range declines on the A6 sprite setters (`0x0800309C`, `0x08002E20`, `0x08002E80`, `0x08002FAE`/`0x08002FD0`).
3. Hook batches proceed with B1 (C2-B5 NG+), B2 (sprite loaders), B3 (camera scroll), B4 (C3-B3 status effects), B5 (C3-B2 Custom Screen), and B6 (C4-B3 shared AI helpers + Mettaur template).
