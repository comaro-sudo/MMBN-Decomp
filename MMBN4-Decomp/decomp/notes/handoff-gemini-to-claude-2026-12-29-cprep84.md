# Handoff: Gemini to Claude — cprep84 (`core_attack_leaf_rom.c`)

Date: 2026-12-29. Branch: `gemini/cprep84` (based on `c520b9b`).

## Goal & Current Status

- Implemented all 15 EWRAM/callback ROM-traced battle-object helpers (chip attacks, HUD popups/banners, AI step dispatch, freeze, and kind-1/kind-4/region spawns) in `decomp/src/modern/core_attack_leaf_rom.c`.
- Replaced all 9 `RomGbaSub...` placeholder names with descriptive names.
- Added declarations and callback structs under `/* cprep84 */ ... /* end cprep84 */` at the end of `decomp/include/modern_api.h`.
- Added unit tests (including call-order and call-count checks) in `decomp/tests/test_modern.c`.
- **Verified**: `make modern-check`, `make modern-test` (`ALL PASSED`), `make -B compare VERSION=rs` (`OK`), `make -B compare VERSION=bm` (`OK`).

## Signature & Naming Fixes (Asm vs Proposed Table)

- `0x08015ABC` `RomGbaHudPopupAllocCb` (was `RomGbaSub08015ABCCb`): scans 3 x 0x14-byte slots at `0x0203DC90..0x0203DCCC`; calls `0x0801599C(4)`; returns `r0` = 0 (allocated) or 1 (full).
- `0x0800D406` `RomGbaChipAttackCb`: added `const u8 *rom, u32 romSize` (reads chip metadata from ROM); returns `chip[+0x0B]` in `r0`.
- `0x080E2D26 / 0x080E2D32` `RomGbaChipNaviStepCb`: fixed live inputs to `(side, stepKind, r2, r3, r4)` (dropped unused `r5`, added `r0=side`); returns spawned object addr in `r0`.
- `0x080E33D4 / 0x080E33E0` `RomGbaExplosionsSpawnCb`: shares `RomGbaKind4SpawnCalls`; returns spawned addr in `r0`.
- `0x080E69BC / 0x080E69C8` `RomGbaWindEnd`: writes `obj[+8]=8, obj[+0x60]=0`; leaves `r0=objAddr`.
- `0x08044AEC / 0x08044AF4` `RomGbaFreeTournamentIsActive` (was `RomGbaSub08044AEC`): returns `*(u8*)0x020015E1` in `r0` (and CPSR Z).
- `0x080E2140 / 0x080E214C` `RomGbaStatusFxSpawnCb` (was `RomGbaSub080E2140Cb`): shares `RomGbaKind4SpawnCalls`; returns spawned addr in `r0`.
- `0x080164B4` `RomGbaChipNameBannerOpenCb` (was `RomGbaSub080164B4Cb`): fixed args to `(chipId, dmg, bonus, sideIdx)`; returns `r0` = 0 (ok) or 1 (failed).
- `0x0801650C` `RomGbaChipNameBannerSetupCb` (was `RomGbaSub0801650CCb`): added `const u8 *rom, u32 romSize` (reads chip flags + literal pool ROM asset pointers at `0x08016660`/`0x08016670`, handling RS/BM automatically) and fixed args `(chipId, dmg, bonus, sideFlag, bannerKind, r5)`; returns `r0` = 0 (ok) or 1 (OAM full).
- `0x080167C0` `RomGbaHudCounterPopupAllocCb` (was `RomGbaSub080167C0Cb`): added `const u8 *rom, u32 romSize` (reads actor meta offsets `+8/+9`); both allocated and full paths leave `r0 = 1`.
- `0x0800E328` `RomGbaBattleAiStepDispatchCb` (was `RomGbaSub0800E328Cb`): indirect dispatch via `dat_0800E340` passing `(target, r5, r6, r7)`.
- `0x080CD81E / 0x080CD82A` `RomGbaRegionSpawnFrozenCb`: added `u32 r0`; returns spawned addr in `r0`.
- `0x080CCF34 / 0x080CCF40` `RomGbaCompanionSpawnCb`: returns spawned addr in `r0`.
- `0x080E2DCC / 0x080E2DD8` `RomGbaBattleObjFreezeAllCb` (was `RomGbaSub080E2DCCCb`): dropped unused `slAddr`.
- `0x080E5020 / 0x080E502C` `RomGbaAttackFxSpawn28Cb` (was `RomGbaSub080E5020Cb`): added `u32 r6, u32 r7` stored at `obj[+0x60]` / `obj[+0x64]`; returns spawned addr in `r0`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_attack_leaf_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep84 */` block)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc84_*` helpers and `{ /* cprep84 */ }` block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep84.md` (new)

## Open Issues / Blockers

None.

## Immediate Next Steps

- Claude merges `gemini/cprep84` into integration branch and hooks these functions in `ports/pc/`.
