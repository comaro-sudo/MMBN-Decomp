# Survey for the next hook batches (2026-12-26)

Scope lists for the next Stage C batches ([06-agent-batches.md](06-agent-batches.md), rule 4). Surveyed at `8cee485` (141 hooks, split hook layout). The C of `gemini/cprep2` was read at commit `350b886`; that branch is **not merged** here.

**288 functions in 12 batches.** With the 141 existing rows that makes 429, under `HLE_MAX_DEFS` (512).

## How the numbers were made

| Column | Source |
|---|---|
| RS address, returns, SWI, leaf | Walked from the entry in the US Red Sun ROM, following every branch; tail calls and fall-throughs add the target's returns. Not run |
| BM + | The segment's `SEG_BM_DELTA`. **Checked in the Blue Moon ROM** for every row: the first word and each return instruction match |
| `first` | Read from the ROM |
| C | Matched from the comments of the `*_rom.c` files. The C was **not** compared with the asm line by line |
| Contract | Read from the asm, in a few words. NZCV, stack words and cycle charges are left to the batch |
| walk / battle / forced | **Measured**: entries per corpus run (RS walk 3,300 frames, BM battle 5,500, RS forced battle 4,000), with the plain asm running |

- **Returns** and **Leaf** use short addresses (`2AF80` = `0x0802AF80`). "Leaf: yes" means the function calls nothing that is not hooked today (BIOS SWI wrappers aside).
- **SWI** lists the BIOS calls reached, nested ones included: `06` Div, `08` Sqrt, `0A` ArcTan2, `0B` CpuSet, `11`/`12` LZ77. Set the row's `bios` flag as the existing areas do.
- **To measure reach again:** a declined call does not count in `hits=` (`emu_mgba.c` counts only handled calls). The survey used a temporary `++h->hits` on the decline path, a temporary area of declining rows and a temporary `HLE_MAX_DEFS` of 1024. None of it is committed.

## Proposed batches

Each batch is one new area file in `ports/common/hle/`. Four can run at once, in three waves: **N1-N4**, then **N5-N8**, then **N9-N12**.

| ID | Plan id (proposed) | Scope | Rows (leaves) | C files (`decomp/src/modern/`) | After | Parallel with | Reach (functions per corpus run) | Fuzz scratch |
|---|---|---|---|---|---|---|---|---|
| N1 | C2-B7 | New Game+ backup/restore `0x08000EC0..0x080016F0`, the two flag-pair helpers | 32 (28) | `core_ngplus_rom.c` | cprep2 merge | N2, N3, N4 | walk 2, battle 2, forced 2; 30 by no run (fuzz only) | `0x02020800..0x02021FFF` |
| N2 | C3-B3a | Status bits, ailment timers, barrier, shadow timer `0x08012DB2..0x08013588`, and `0x0800AE58` | 27 (18) | `core_status_effects_rom.c` | cprep2 merge | N1, N3, N4 | walk 0, battle 7, forced 7; 20 by no run (fuzz only) | `0x02022400..0x020227FF` |
| N3 | C3-B4a | Navi stat accessors `0x0800D742..`, emotion/mood/karma `0x0800F480..`, `0x0800BFEA/BFF4`, `BN4_GET_CHIP` | 22 (8) | `core_navi_stats_rom.c`, `core_karma_rom.c`, `core_navi_pal_rom.c`, `core_records_rom.c` | - | N1, N2, N4 | walk 2, battle 13, forced 13; 9 by no run (fuzz only) | `0x02022800..0x02022BFF` |
| N4 | C4-B2a | Map script operand readers and opcodes `0x0802A8D0..0x0802AFB4`, flag range helpers | 36 (9) | `core_map_script_vm_rom.c`, `core_number_trader_rom.c` | - | N1, N2, N3 | walk 6, battle 5, forced 7; 27 by no run (fuzz only) | `0x02022C00..0x02022FFF` |
| N5 | C3-B2 | Custom Screen hand, deck, selection leaves `0x0801ED30..0x08020306`, side countdown | 28 (19) | `core_custom_screen_rom.c`, `core_custom_pick_rom.c`, `core_custom_unite_rom.c`, `core_battle_queue_rom.c`, `core_pa_rom.c` | cprep2 merge, N3 | N6, N7, N8 | walk 1, battle 15, forced 15; 13 by no run (fuzz only) | `0x02023000..0x020233FF` |
| N6 | C4-B2b | NPC helpers and opcodes `0x00..0x20` | 38 (27) | `core_npc_vm_rom.c` | - | N5, N7, N8 | walk 12, battle 5, forced 0; 26 by no run (fuzz only) | `0x02023400..0x020237FF` |
| N7 | C2-B8 | Sprite loaders, camera scroll writers, GFX transfer queue `0x08000702..0x080008F4` | 19 (12) | `core_sprite_loader_rom.c`, `core_camera_scroll_rom.c`, `core_queues_rom.c` | cprep2 merge | N5, N6, N8 | walk 8, battle 12, forced 12; 5 by no run (fuzz only) | `0x0202B400..0x0202DBFF` |
| N8 | C3-B4b | Soul rules and bonuses `0x0800C43C..0x0800E26E` | 15 (4) | `core_soul_rules_rom.c`, `core_soul_bonus_rom.c` | N2, N3 | N5, N6, N7 | walk 0, battle 2, forced 2; 13 by no run (fuzz only) | `0x02023800..0x02023BFF` |
| N9 | C4-B2c | NPC opcodes `0x24..0x4B` | 22 (10) | `core_npc_vm_rom.c` | N6 (same C file) | N10, N11, N12 | walk 2, battle 0, forced 0; 20 by no run (fuzz only) | as N6 |
| N10 | C4-B2d | Cutscene lifecycle, wait bits, opcodes `0x00..0x1B` with C | 22 (10) | `core_cutscene_vm_rom.c` | N4 (operand readers) | N9, N11, N12 | walk 4, battle 4, forced 4; 18 by no run (fuzz only) | `0x02023C00..0x02023FFF` |
| N11 | C3-B3b | Actor status leaves and damage lookups | 12 (4) | `core_actor_status_rom.c`, `core_damage_rom.c` | N2, N3 | N9, N10, N12 | walk 0, battle 1, forced 1; 11 by no run (fuzz only) | `0x02024400..0x020247FF` |
| N12 | C4-B3a | Shared AI helpers `0x0800A17A..0x0800C09A`, Mettaur decisions | 15 (8) | `core_enemy_ai_rom.c`, `core_navi_pal_rom.c` | cprep2 merge, N2, N3, N8 | N9, N10, N11 | walk 0, battle 3, forced 3; 12 by no run (fuzz only) | `0x02024800..0x02024BFF` |

- **Checked across batches:** no two batches share a return instruction. `0x08025048` and `0x0802509C` (N1) fall into the hooked `SetEventFlag` and `TestEventFlag`, so they share those returns with existing hooks.
- **Size:** N4 (36) and N6 (38) are over the 15-30 rule; their rows are uniform opcode handlers. N1 has 32.
- **Scratch ranges** were zero in 21 EWRAM dumps (the three runs, stopped at several frames) and no literal in `decomp/asm` names an address in them. Some may still belong to the sprite decompression heap (limits `0x02033000` / `0x02040000`). **N7's loader fuzz must set the cache end pointer itself.**
- **cprep2 first.** N1, N2, N5, N7 and N12 need its C. Its A1-A4 and A6 fixes also change C that existing wrappers call, so the merge needs those wrappers updated (integrator).

## Fix or decide before handing out

1. **N10, Blue Moon constants.** `core_cutscene_vm_rom.c` hard-codes `0x0802C2DC` (idle script) and `0x0802BD44`. The Blue Moon ROM holds `0x0802C2E0` and `0x0802BD48`. `RomCutsceneStart`, `End` and KillThread would write Red Sun addresses in Blue Moon.
2. **N10, inline opcodes.** 14 of its handlers (`2C3C8`, `2C3D2`, `2C4DE..2C5EC` except the two waits) exist only as `case` bodies inside `RomCutsceneStepFrame`. They need their own functions before a wrapper can call them.
3. **N2, `0x080134C4`.** It takes the actor for the timer in **r0**, then calls `0x08012F9C`, which ORs the mask into **r5**'s actor. `RomStatusApplyAilmentCode` applies both to one actor. Its one caller seen (`code_01.s`, chip ids `0xBB..0xC2`) passes the opponent in r0.
4. **Unusual inputs.** `0x0801F1FE` takes the Soul id in **r7**. `0x0801F63C` takes its mask in r7, where the C has `0x200` fixed: decline other values.
5. **C guards the asm lacks** (decline these inputs): barrier kind 8 or more, an ailment code outside the table, a `0x0801ED30` width or height of 0, a hand count of 0 in `0x0801F63C`.
6. **Two C versions of one function.** `core_status_effects_rom.c` and `core_battle_col_rom.c` (barrier and status bits); `core_enemy_ai_rom.c` and `core_navi_pal_rom.c` (`BFD6`, `BFEA`, `BFF4`, `C052`). The wrappers should use one of each; Gemini could retire the other.
7. **The cprep2 handoff's New Game+ addresses are wrong** in several rows (it gives `0x08000EE0` as the event-flag restore; it is `0x08000F0C`). The C file's header matches the asm and this survey.
8. **N12, Mettaur.** `core_enemy_ai_rom.c` assumes r6 = actor + 0x80. Not verified, and no corpus run has a Mettaur decision call.
9. **N5 helpers without their own C:** `0x0801FACC` is inline in another function, and `0x08000982` (`CopyHalfwords`, a CpuSet wrapper) has no C: write the wrapper as the existing `CopyBytes`/`CopyWords` rows do. Its `8111880` in Leaf is the BIOS stub. `0x0801FAB8` (called by `0x0801F9E0`), `0x08001DFC` (by `0x08020028`) and `0x080085F4` (by `0x08020306`) are unhooked callees: decline those paths or add the callee.
10. **`names.txt` on main** still has the two LZ77 wrapper names swapped; cprep2 fixes it.

## Functions per C file

Rows are under the file the wrapper should call.

### `core_ngplus_rom.c` (30)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `NgPlus_BackupEventFlags` | `08000EC0` | +0 | `0x4825B570` | 00F0A | - | yes | RomNgPlusBackupEventFlags | r7 in/out; copy [sl+0x54]+0xA0/B0/80 (6 each), +0xC0 (0xBD) -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreEventFlags` | `08000F0C` | +0 | `0x1C38B570` | 00F56 | - | yes | RomNgPlusRestoreEventFlags | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupTournamentFlags` | `08000F68` | +0 | `0x2400B570` | 00FAA | - | calls 2509C | RomNgPlusBackupTournamentFlags | r7 in/out; writes 14 bytes of 0/1 flag tests | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreTournamentFlags` | `08000FB0` | +0 | `0x2400B570` | 00FEC | - | calls 25048 | RomNgPlusRestoreTournamentFlags | r7 in/out; reads 14 bytes, sets flags 0x75..0x82 | 0 / 0 / 0 | N1 |
| `NgPlus_BackupLibraryBits` | `08000FEE` | +0 | `0x481CB570` | 01026 | - | yes | RomNgPlusBackupLibraryBits | r7 in/out; copy [sl+0x48]+0x2D8/318/358, 0x40 each -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreLibraryBits` | `08001028` | +0 | `0x1C38B570` | 01060 | - | yes | RomNgPlusRestoreLibraryBits | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupPaLibraryBits` | `0800107C` | +0 | `0x480AB570` | 01090 | - | yes | RomNgPlusBackupPaLibraryBits | r7 in/out; copy [sl+0x48]+0x3D8, 8 -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestorePaLibraryBits` | `08001092` | +0 | `0x1C38B570` | 010A6 | - | yes | RomNgPlusRestorePaLibraryBits | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupNaviCustAndRecords` | `080010B0` | +0 | `0x4650B570` | 01118 | - | yes | RomNgPlusBackupNaviCustAndRecords | r7 in/out; copy [sl+0x78], [sl+0x7C], 6 fixed EWRAM blocks -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreNaviCustAndRecords` | `0800111A` | +0 | `0x1C38B570` | 01182 | - | yes | RomNgPlusRestoreNaviCustAndRecords | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupLinkAndVsData` | `080011BC` | +0 | `0x4813B570` | 011E2 | - | yes | RomNgPlusBackupLinkAndVsData | r7 in/out; copy 3 fixed blocks 020008A0/02000520/02001770 -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreLinkAndVsData` | `080011E4` | +0 | `0x1C38B570` | 0120A | - | yes | RomNgPlusRestoreLinkAndVsData | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupShopAndMailData` | `08001224` | +0 | `0x4650B570` | 01286 | - | yes | RomNgPlusBackupShopAndMailData | r7 in/out; copy [sl+0x5C..0x70], one fixed block -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreShopAndMailData` | `08001288` | +0 | `0x1C38B570` | 012EA | - | yes | RomNgPlusRestoreShopAndMailData | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupSoulIcons` | `08001308` | +0 | `0x480DB570` | 01322 | - | yes | RomNgPlusBackupSoulIcons | r7 in/out; copy 02006F40, 020014F0, 0xE each -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreSoulIcons` | `08001324` | +0 | `0x1C38B570` | 0133E | - | yes | RomNgPlusRestoreSoulIcons | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupSoulPool` | `08001350` | +0 | `0x2000B570` | 01368 | - | calls 2509C | RomNgPlusBackupSoulPool | r7 in/out; if pool Soul flag (RS 0x18, BM 0x21): copy 0x30 from 020073A0 | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreSoulPool` | `0800136A` | +0 | `0x2000B570` | 01382 | - | calls 2509C | RomNgPlusRestoreSoulPool | r7 in/out; the reverse | 0 / 0 / 0 | N1 |
| `NgPlus_BackupMysteryData` | `0800138C` | +0 | `0x4650B570` | 0139C | - | yes | RomNgPlusBackupMysteryData | r7 in/out; copy [sl+0x58], 0xDC0 -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreMysteryData` | `0800139E` | +0 | `0x1C38B570` | 013AE | - | yes | RomNgPlusRestoreMysteryData | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupFoldersAndPack` | `080013B4` | +0 | `0x4650B570` | 013EA | - | yes | RomNgPlusBackupFoldersAndPack | r7 in/out; copy [sl+0x4C], [sl+0x50], 020073D0, 02001E9C -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreFoldersAndPack` | `080013EC` | +0 | `0x1C38B570` | 01422 | - | yes | RomNgPlusRestoreFoldersAndPack | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupItemsAndSubChips` | `0800143C` | +0 | `0x4811B570` | 0145E | - | yes | RomNgPlusBackupItemsAndSubChips | r7 in/out; copy [sl+0x48]+0x1A0 (0x80), [sl+0x74] (0x800) -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreItemsAndSubChips` | `08001460` | +0 | `0x1C38B570` | 01482 | - | yes | RomNgPlusRestoreItemsAndSubChips | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupKeyItems` | `08001490` | +0 | `0x480AB570` | 014A4 | - | yes | RomNgPlusBackupKeyItems | r7 in/out; copy [sl+0x48], 0x20 -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreKeyItems` | `080014A6` | +0 | `0x1C38B570` | 014BA | - | yes | RomNgPlusRestoreKeyItems | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupExtraSaveSlots` | `080014C4` | +0 | `0x4863B570` | 0158A | - | yes | RomNgPlusBackupExtraSaveSlots | r7 in/out; copy 14 blocks: fixed shadow/key words and [sl+0x80..0x98] -> buffer | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreExtraSaveSlots` | `0800158C` | +0 | `0x1C38B570` | 01652 | - | yes | RomNgPlusRestoreExtraSaveSlots | r7 in/out; buffer -> the same blocks | 0 / 0 / 0 | N1 |
| `NgPlus_BackupCoreStats` | `08001680` | +0 | `0x4654B570` | 016EE | - | yes | RomNgPlusBackupCoreStats | r7 in/out; fields of [sl+0x40] and [sl+0x44], widened to words, + 0x20 bytes | 0 / 0 / 0 | N1 |
| `NgPlus_RestoreCoreStats` | `080016F0` | +0 | `0x4654B570` | 0175E | - | yes | RomNgPlusRestoreCoreStats | r7 in/out; buffer -> the same fields | 0 / 0 / 0 | N1 |

### `core_sprite_loader_rom.c` (3)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `SpriteCache_LoadList` | `08002A4A` | +0 | `0x4641B5F0` | 02ABE 02AC8 | 11 | yes | RomGbaSpriteCacheLoadList | r0 = ROM list; r0 = 1 done / 0 over budget or full; cache 0200F720, LZ77 output | 3 / 1 / 1 | N7 |
| `BN4_SPRITE_PRELOAD` | `08002AEC` | +0 | `0x4641B5F0` | 02B98 02BA4 | 11 | calls 11878 | RomGbaSpriteCachePreload | r0 = formation; r0 = 1/0; as above, budget 02033000 | 0 / 1 / 1 | N7 |
| `SpriteCache_LoadEnemyTemp` | `08002BA6` | +0 | `0x4641B5F0` | 02C38 02C44 | 11 | calls 11878 | RomGbaSpriteCacheLoadEnemyTemp | r0 = enemy id; r0 = 1/0; loads next slot, count and end kept | 0 / 0 / 0 | N7 |

### `core_camera_scroll_rom.c` (4)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_080260BC` | `080260BC` | +4 | `0x68FD4657` | 260D8 | - | yes | RomCameraApplyScrollAll3 | reads [sl+0x0C]+4/6, writes [sl+8]+0x10..0x1A: BG0-2 = camera x,y; clobbers r1-r5, r7 | 3 / 0 / 0 | N7 |
| `sub_080260DA` | `080260DA` | +4 | `0x68FD4657` | 260F8 | - | yes | RomCameraApplyScrollBg01 | reads [sl+0x0C]+4/6, writes [sl+8]+0x10..0x1A: BG0/1 = x,y, BG2 = 0; clobbers r1-r5, r7 | 0 / 1 / 0 | N7 |
| `sub_080260FA` | `080260FA` | +4 | `0x68FD4657` | 26120 | - | yes | RomCameraApplyScrollBg1Only | reads [sl+0x0C]+4/6, writes [sl+8]+0x10..0x1A: BG1 = x,y, BG0/2 = 0; clobbers r1-r5, r7 | 0 / 1 / 1 | N7 |
| `sub_08026122` | `08026122` | +4 | `0x68FD4657` | 26140 | - | yes | RomCameraApplyScrollBg0Only | reads [sl+0x0C]+4/6, writes [sl+8]+0x10..0x1A: BG0 = x,y, BG1/2 = 0; clobbers r1-r5, r7 | 0 / 0 / 1 | N7 |

### `core_status_effects_rom.c` (27)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_0800AE58` | `0800AE58` | +0 | `0xB081B5D0` | 0AF8E | 0B | calls 12F82 12F8C 12F96 12FA6 12FB0 E23B2 | RomStatusStepAllTimed | r5; 5 timers coll+0x10..0x1C, coll+0x64/68, actor+8/9/0xA/0x5C; calls E23B2 (VFX) | 0 / 254 / 467 | N2 |
| `sub_08012DB2` | `08012DB2` | +0 | `0x6D6AB510` | 12DBE | - | yes | RomStatusCollSyncPanel | r5; coll+8..9 = actor+0x12..13 | 0 / 0 / 0 | N2 |
| `sub_08012DC0` | `08012DC0` | +0 | `0x21006D68` | 12DC6 | - | yes | RomStatusCollDeactivate | r5; coll+1 = 0 | 0 / 0 / 0 | N2 |
| `sub_08012DC8` | `08012DC8` | +0 | `0x70486D69` | 12DCC | - | yes | RomStatusCollSetActive | r5, r0; coll+1 = r0 | 0 / 0 / 0 | N2 |
| `BN4_BARRIER_SET` | `08012DCE` | +0 | `0x71186D6B` | 12DE6 | - | yes | RomStatusBarrierSet | r5, r0 = kind; coll+4, +0x20..0x25 from table 080185E0; r0, r1 clobbered | 0 / 0 / 0 | N2 |
| `sub_08012DEC` | `08012DEC` | +0 | `0x65282000` | 12DF6 | - | yes | RomStatusBarrierClear | r5; actor+0x50 = 0, coll+4 = 0 | 0 / 0 / 0 | N2 |
| `BN4_SET_FLAG` | `08012F82` | +0 | `0x6E4A6D69` | 12F8A | - | yes | RomStatusSetBits | r5, r0 = mask; coll+0x64 \|= r0 | 0 / 7 / 7 | N2 |
| `BattleClearStatusBits` | `08012F8C` | +0 | `0x6E4A6D69` | 12F94 | - | yes | RomStatusClearBits | r5, r0; coll+0x64 &= ~r0 | 0 / 1618 / 2928 | N2 |
| `sub_08012F96` | `08012F96` | +0 | `0x6E486D69` | 12F9A | - | yes | RomStatusGetBits | r5; r0 = coll+0x64 | 0 / 2287 / 4088 | N2 |
| `sub_08012F9C` | `08012F9C` | +0 | `0x6E8A6D69` | 12FA4 | - | yes | RomStatusSetAilmentBits | r5, r0; coll+0x68 \|= r0 | 0 / 0 / 0 | N2 |
| `sub_08012FA6` | `08012FA6` | +0 | `0x6E8A6D69` | 12FAE | - | yes | RomStatusClearAilmentBits | r5, r0; coll+0x68 &= ~r0 | 0 / 846 / 1517 | N2 |
| `sub_08012FB0` | `08012FB0` | +0 | `0x6E886D69` | 12FB4 | - | yes | RomStatusGetAilmentBits | r5; r0 = coll+0x68 | 0 / 1438 / 2567 | N2 |
| `BN4_SET_STATUS_GIVEN` | `08013212` | +0 | `0x73986D6B` | 13216 | - | yes | RomStatusSetGiven | r5, r0; coll+0xE = r0 | 0 / 0 / 0 | N2 |
| `sub_08013218` | `08013218` | +0 | `0x488FB500` | 13232 | - | calls 12F8C 12FA6 | RomStatusClearAllAilments | r5; clears bits and timers coll+0x10..0x17 | 0 / 0 / 0 | N2 |
| `sub_08013234` | `08013234` | +0 | `0x488AB500` | 13248 | - | calls 12F8C 12FA6 | RomStatusClearStunAilment | r5; clears stun bits, coll+0x10 | 0 / 0 / 0 | N2 |
| `sub_0801324A` | `0801324A` | +0 | `0x6D586D6B` | 13258 | - | yes | RomStatusCheckHitStop | r5; if coll+0x54 & 0x10: actor+0x2A = 0xFFFF | 0 / 0 / 0 | N2 |
| `sub_080133C0` | `080133C0` | +0 | `0x7AD86D6B` | 133CC | - | yes | RomStatusDecFlinchTimer | r5; coll+0xB counts down to 0 | 0 / 0 / 0 | N2 |
| `sub_08013444` | `08013444` | +0 | `0x02096D6B` | 1344E | - | yes | RomStatusSetParam | r5, r0, r1; coll+0x74 = (r1<<8)+r0 | 0 / 0 / 0 | N2 |
| `sub_08013470` | `08013470` | +0 | `0x6D6BB500` | 13496 | - | calls 12F9C | RomStatusApplyPendingAilment | r5; applies coll+0xF via table 08018550 (timer, coll+0x68) | 0 / 0 / 0 | N2 |
| `sub_08013498` | `08013498` | +0 | `0x6D6BB500` | 134C2 | - | calls 12F9C | RomStatusApplyPendingAilmentGroup1 | as 13470, group 1 only | 0 / 0 / 0 | N2 |
| `sub_080134C4` | `080134C4` | +0 | `0x6D43B500` | 134EA | - | calls 12F9C | RomStatusApplyAilmentCode | **r0** = actor for the timer, r1 = code; the mask goes to **r5**'s coll | 0 / 0 / 0 | N2 |
| `sub_080134EC` | `080134EC` | +0 | `0x21006D68` | 134F4 | - | yes | RomStatusClearScratch | r5; coll+0x6C = coll+0x70 = 0 | 0 / 0 / 0 | N2 |
| `sub_080134F6` | `080134F6` | +0 | `0x6D6EB540` | 13540 | - | calls 00560 12F82 12F8C 12F96 12FA6 12FB0 | RomStatusStepShadowTimer | r5; shadow timer coll+0x18, coll+0x64/68; calls PlaySoundEffect | 0 / 84 / 116 | N2 |
| `sub_08013548` | `08013548` | +0 | `0x6D6BB500` | 1355E | - | yes | RomStatusCancelShadowOnHit | r5; clears coll+0x18 if coll+0x54 & 4 | 0 / 0 / 0 | N2 |
| `sub_08013560` | `08013560` | +0 | `0x20006D6B` | 13566 | - | yes | RomStatusClearShadowTimer | r5; coll+0x18 = 0 | 0 / 0 / 0 | N2 |
| `sub_08013568` | `08013568` | +0 | `0x6D6CB510` | 13586 | 0B | calls 00918 12FA6 | RomStatusResetHitFrameState | r5; coll+0xD, +0xF, +0x48, +0x28..0x3B = 0; coll+0x68 bits | 0 / 0 / 0 | N2 |
| `sub_08013588` | `08013588` | +0 | `0x6D68B510` | 13594 | 0B | calls 00918 | RomStatusZeroHitDamageSlots | r5; coll+0x28..0x3B = 0 | 0 / 0 / 0 | N2 |

### `core_custom_screen_rom.c` (11)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_0801ED30` | `0801ED30` | +0 | `0x2601B5FB` | 1ED6E | - | yes | RomCustomTilemapFillRect | r0 col, r1 row, r2 tile, r3 w, r4 h, r5 column-major; writes 02036170 rect; regs restored | 0 / 25 / 25 | N5 |
| `sub_0801F1FE` | `0801F1FE` | +0 | `0x4960B507` | 1F20E | - | yes | RomCustomMarkUsedSoulBit | **r7** = soul id; 0203BF88 \|= (1<<r7)>>1; regs kept | 0 / 0 / 0 | N5 |
| `sub_0801F210` | `0801F210` | +0 | `0x4653B50F` | 1F224 | - | yes | RomCustomConsumeRegChipFlag | r4 = queue; consumes [[sl+0x18]+0x17], sets r4+0x3C | 0 / 0 / 0 | N5 |
| `sub_0801F5CC` | `0801F5CC` | +0 | `0x281BB504` | 1F5DC 1F5E0 | - | yes | RomCustomCodeTileAddr | r0 = code; r0 = tile address (ROM bases differ RS/BM); r2 kept | 0 / 8 / 8 | N5 |
| `sub_0801F5EC` | `0801F5EC` | +0 | `0x4D1DB5F0` | 1F63A | - | calls 1F63C | RomCustomDealHandFromDeck | deals deck 0203BE80 into 02036440 hand | 0 / 1 / 1 | N5 |
| `sub_0801F63C` | `0801F63C` | +0 | `0x4D09B52C` | 1F65C | - | yes | RomCustomHandHasDeckOff | r1 = deck offset, **r7** = mask (C hardcodes 0x200); r0 = 0/1 | 0 / 8 / 5 | N5 |
| `sub_0801FAF8` | `0801FAF8` | +0 | `0x4C17B530` | 1FB54 | - | yes | RomCustomUpdateHandTilePalettes | r5; palettes of 10 hand tiles at 020362F8 | 0 / 2 / 2 | N5 |
| `sub_0801FD80` | `0801FD80` | +0 | `0x05C91C01` | 1FD94 | - | yes | RomCustomChipNameBank | r0 = chip; r0 = name bank ptr, r1 = index | 0 / 106 / 1 | N5 |
| `sub_080200F4` | `080200F4` | +0 | `0x4653B5D0` | 2019C | 06 | yes | RomCustomShuffleUnpickedDeck | r5; shuffles unpicked deck (secondary RNG) | 0 / 0 / 0 | N5 |
| `sub_0802019E` | `0802019E` | +0 | `0xB082B5D0` | 20230 | 06 0B | calls 00982 202A4 | RomCustomPrepareShuffleScratch | r5; builds shuffle scratch 0203AC30 | 0 / 0 / 0 | N5 |
| `sub_08020232` | `08020232` | +0 | `0xB081B5D0` | 20288 | 0B | calls 00982 202A4 | RomCustomWriteBackShuffledDeck | r5; writes scratch back to deck | 0 / 0 / 0 | N5 |

### `core_enemy_ai_rom.c` (14)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `BN4_ENEMY_PLAYER_ROW` | `0800A17A` | +0 | `0x7DA8B500` | 0A18C 0A190 | - | calls 0C456 | RomAiTargetRowOrSelf | r5; r0 = opponent row or own | 0 / 0 / 0 | N12 |
| `sub_0800A192` | `0800A192` | +0 | `0x7DA8B500` | 0A1A6 0A1AC | - | calls 0C456 | RomAiTargetColRowOrSelf | r5; r0, r1 = opponent col, row or own | 0 / 0 / 0 | N12 |
| `sub_0800AE10` | `0800AE10` | +0 | `0x42882300` | 0AE2E | - | yes | RomAiInRangeExclusiveLow | r0, r1, r2; r0 = min < r2 <= max; r3 | 0 / 0 / 0 | N12 |
| `sub_0800AE30` | `0800AE30` | +0 | `0x42902300` | 0AE56 | - | yes | RomAiInRangeInclusive | inclusive range test (asymmetric); r3 | 0 / 0 / 0 | N12 |
| `sub_0800BFB6` | `0800BFB6` | +0 | `0x6C596DAB` | 0BFBE | - | yes | RomAiSetRequestBits | r5, r0; [r5+0x58]+0x44 \|= r0 | 0 / 0 / 0 | N12 |
| `BN4_AI_REQUESTS_CLEAR` | `0800BFC0` | +0 | `0x6C596DAB` | 0BFC8 | - | yes | RomAiClearRequestBits | ... &= ~r0 | 0 / 0 / 0 | N12 |
| `sub_0800BFCA` | `0800BFCA` | +0 | `0x6C586DAB` | 0BFCE | - | yes | RomAiGetRequestBits | r0 = [r5+0x58]+0x44 | 0 / 0 / 0 | N12 |
| `sub_0800BFD0` | `0800BFD0` | +0 | `0x6C586DAB` | 0BFD4 | - | yes | RomAiGetRequestBits | same as BFCA | 0 / 84 / 116 | N12 |
| `sub_0800BFD6` | `0800BFD6` | +0 | `0x7DA8B500` | 0BFE8 | - | calls 0BFEA | RomAiGetCurrentQueuedChip | r5; r0 = queued chip of own side | 0 / 0 / 0 | N12 |
| `sub_0800C052` | `0800C052` | +0 | `0x2404B510` | 0C076 | - | yes | RomAiKarmaPaletteTier | r0 = karma; r0 = 4/0/3/2 | 0 / 85 / 117 | N12 |
| `BN4_AI_TAKE` | `0800C09A` | +0 | `0x7DA8B500` | 0C0A4 | - | calls 0BFF4 | RomAiTakeSideData | r5; [r5+0x58] = AI of side | 0 / 0 / 0 | N12 |
| `sub_080B36E8` | `080B36E8` | +C | `0xF754B500` | B3750 | - | calls 0A17A 12F96 | RomMettaurDecideState | r5 actor, r6 AI state; Mettaur decision | 0 / 0 / 0 | N12 |
| `sub_080B37C0` | `080B37C0` | +C | `0x78F0B500` | B37F6 | - | yes | RomMettaurConfusedWaitStep | r5, r6; confused wait, RNG | 0 / 0 / 0 | N12 |
| `sub_080B37F8` | `080B37F8` | +C | `0xF756B550` | B3822 | - | calls 0A17A B3878 | RomMettaurNextChaseRow | r5; r0, r1 = next chase panel | 0 / 0 / 0 | N12 |

### `core_map_script_vm_rom.c` (33)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_0802A8D0` | `0802A8D0` | +4 | `0x46F72000` | 2A8D2 | - | yes | RomMsOp00_End | r0 = 0 | 2494 / 748 / 19 | N4 |
| `sub_0802A8D4` | `0802A8D4` | +4 | `0x2601B500` | 2A8E0 | - | calls 2AFB4 | RomMsOp01_Jump | r7 pc (r5 vm): r7 = u32[1]; r0 = 1 | 2494 / 0 / 0 | N4 |
| `sub_0802A8E2` | `0802A8E2` | +4 | `0x4650B500` | 2A90A 2A910 | - | calls 2AF80 2AFB4 | RomMsOp02_JumpIfProgressInRange | r7 pc (r5 vm): jump if [[sl+0x40]+6] in range; r0 = 1 | 7485 / 0 / 36 | N4 |
| `sub_0802A912` | `0802A912` | +4 | `0x2601B500` | 2A93A 2A940 | - | calls 2AF80 2AF94 2AFB4 | RomMsOp03_JumpIfFlagSet | r7 pc (r5 vm): jump if flag set (imm or vm[reg]); r0 = 1 | 0 / 0 / 18 | N4 |
| `sub_0802A942` | `0802A942` | +4 | `0x2601B500` | 2A966 2A96C | - | calls 25138 2AF80 2AF94 2AFB4 | RomMsOp04_JumpIfFlagRangeAllSet | r7 pc (r5 vm): jump if flag range all set; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802A96E` | `0802A96E` | +4 | `0x2601B500` | 2A996 2A99C | - | calls 2AF80 2AF94 2AFB4 | RomMsOp05_JumpIfFlagClear | r7 pc (r5 vm): jump if flag clear; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802A99E` | `0802A99E` | +4 | `0x2601B500` | 2A9C2 2A9C8 | - | calls 25138 2AF80 2AF94 2AFB4 | RomMsOp06_JumpIfFlagRangeNotAllSet | r7 pc (r5 vm): jump if range not all set; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802A9CA` | `0802A9CA` | +4 | `0x2602B500` | 2AA1C 2AA22 | - | calls 2AF80 2AF94 2AFB4 | RomMsOp07_JumpIfMemEq | r7 pc (r5 vm): jump if u8/u16/u32 at address == imm; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AB0A` | `0802AB0A` | +4 | `0x4650B500` | 2AB26 2AB2C | - | calls 2AF80 2AFB4 | RomMsOp0E_JumpIfBattleResultEq | r7 pc (r5 vm): jump if game state +0xE ==; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AB2E` | `0802AB2E` | +4 | `0x4650B500` | 2AB4A 2AB50 | - | calls 2AF80 2AFB4 | RomMsOp0F_JumpIfBattleResultNe | r7 pc (r5 vm): ... !=; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AB52` | `0802AB52` | +4 | `0x4650B500` | 2AB72 2AB78 | - | calls 2AFA2 2AFB4 | RomMsOp12_JumpIfPlayerZEq | r7 pc (r5 vm): jump if player Z ==; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AB7A` | `0802AB7A` | +4 | `0x4650B500` | 2AB9A 2ABA0 | - | calls 2AFA2 2AFB4 | RomMsOp13_JumpIfPlayerZNe | r7 pc (r5 vm): ... !=; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802ABA2` | `0802ABA2` | +4 | `0x4650B500` | 2ABBE 2ABC4 | - | calls 2AF94 2AFB4 | RomMsOp14_JumpIfGs58Eq | r7 pc (r5 vm): jump if game state +0x58 ==; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802ABC6` | `0802ABC6` | +4 | `0x4650B500` | 2ABE2 2ABE8 | - | calls 2AF94 2AFB4 | RomMsOp15_JumpIfGs58Ne | r7 pc (r5 vm): ... !=; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802ABEA` | `0802ABEA` | +4 | `0x4650B500` | 2AC12 2AC18 | - | calls 2AF80 2AFB4 | RomMsOp16_JumpIfPlaythroughInRange | r7 pc (r5 vm): jump if playthrough in range; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AC98` | `0802AC98` | +4 | `0x4651B500` | 2ACB2 | - | calls 2AF80 | RomMsOp1B_SetGs12_13 | r7 pc (r5 vm): game state +0x12, +0x13 = bytes; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802ACB4` | `0802ACB4` | +4 | `0x2601B500` | 2ACD4 | - | calls 2AF80 2AF94 | RomMsOp1C_SetFlag | r7 pc (r5 vm): set flag; r0 = 1 | 0 / 4 / 0 | N4 |
| `sub_0802ACD6` | `0802ACD6` | +4 | `0x2601B500` | 2ACF6 | - | calls 2AF80 2AF94 | RomMsOp1D_ClearFlag | r7 pc (r5 vm): clear flag; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802ACF8` | `0802ACF8` | +4 | `0x2601B500` | 2AD14 | - | calls 250BA 2AF80 2AF94 | RomMsOp1E_SetFlagRange | r7 pc (r5 vm): set flag range; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AD16` | `0802AD16` | +4 | `0x2601B500` | 2AD32 | - | calls 250E4 2AF80 2AF94 | RomMsOp1F_ClearFlagRange | r7 pc (r5 vm): clear flag range; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AD34` | `0802AD34` | +4 | `0x2601B500` | 2AD52 | - | calls 2AFB4 | RomMsOp20_SetFlagList | r7 pc (r5 vm): set flags from a ROM list; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AD54` | `0802AD54` | +4 | `0x2601B500` | 2AD72 | - | calls 2AFB4 | RomMsOp21_ClearFlagList | r7 pc (r5 vm): clear flags from a list; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802ADAA` | `0802ADAA` | +4 | `0x2601B500` | 2ADC0 | - | calls 2AF80 2AFB4 | RomMsOp24_WriteMemU8 | r7 pc (r5 vm): write u8 at address; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802ADC2` | `0802ADC2` | +4 | `0x2601B500` | 2ADD8 | - | calls 2AF94 2AFB4 | RomMsOp25_WriteMemU16 | r7 pc (r5 vm): write u16; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802ADDA` | `0802ADDA` | +4 | `0x2601B500` | 2ADF0 | - | calls 2AFB4 | RomMsOp26_WriteMemU32 | r7 pc (r5 vm): write u32; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802ADF2` | `0802ADF2` | +4 | `0x4650B500` | 2AE0C | - | calls 2AF80 | RomMsOp27_WriteGsU8 | r7 pc (r5 vm): game state byte; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AE0E` | `0802AE0E` | +4 | `0x4650B500` | 2AE28 | - | calls 2AF80 | RomMsOp28_WriteProgressU8 | r7 pc (r5 vm): progress byte; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AEA2` | `0802AEA2` | +4 | `0x2601B500` | 2AEBA 2AEC4 | - | calls 2AF80 2AFB4 | RomMsOp36_SetSecondaryScript | r7 pc (r5 vm): vm+0x10 = secondary script or 0; r0 = 1 | 0 / 0 / 0 | N4 |
| `sub_0802AF80` | `0802AF80` | +4 | `0x19BFB580` | 2AF86 | - | yes | RomMapScriptReadU8 | r7 + r6 -> r4 = u8 | 14970 / 4 / 90 | N4 |
| `sub_0802AF88` | `0802AF88` | +4 | `0x19BFB580` | 2AF92 | - | yes | RomMapScriptReadS8 | r4 = s8 | 0 / 0 / 0 | N4 |
| `sub_0802AF94` | `0802AF94` | +4 | `0x19BFB580` | 2AFA0 | - | yes | RomMapScriptReadU16 | r4 = u16; r6 clobbered | 0 / 4 / 18 | N4 |
| `sub_0802AFA2` | `0802AFA2` | +4 | `0x19BFB580` | 2AFB2 | - | yes | RomMapScriptReadS16 | r4 = s16; r6 | 0 / 0 / 0 | N4 |
| `CutsceneReadU32` | `0802AFB4` | +4 | `0x19BFB580` | 2AFCC | - | yes | RomMapScriptReadU32 | r4 = u32; r6 | 3067 / 0 / 92 | N4 |

### `core_npc_vm_rom.c` (60)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_080A85BC` | `080A85BC` | +C | `0x8C68B500` | A85CA | - | yes | RomNpcWaitTimerStep | --u16 [r5+0x22]; 0: [r5+0x1F] = 0 | 0 / 0 / 0 | N6 |
| `sub_080A8700` | `080A8700` | +C | `0xF000B500` | A8706 | - | calls A8D74 | RomNpcStepOpcode op 00 | r5 npc, r6 pc: yield | 0 / 0 / 0 | N6 |
| `sub_080A8708` | `080A8708` | +C | `0x1C70B500` | A8712 | - | calls A8E6E | RomNpcStepOpcode op 02 | r5 npc, r6 pc: jump | 569 / 747 / 0 | N6 |
| `NpcCmd_JumpIfFlagSet` | `080A8732` | +C | `0x1C70B500` | A874A A874E | - | calls A8E64 A8E6E | RomNpcStepOpcode op 04 | r5 npc, r6 pc: jump if flag set | 2 / 0 / 0 | N6 |
| `NpcCmd_JumpIfFlagClear` | `080A8750` | +C | `0x1C70B500` | A8768 A876C | - | calls A8E64 A8E6E | RomNpcStepOpcode op 05 | r5 npc, r6 pc: jump if flag clear | 0 / 0 / 0 | N6 |
| `sub_080A876E` | `080A876E` | +C | `0x1C70B500` | A877E | - | calls A8E64 | RomNpcStepOpcode op 06 | r5 npc, r6 pc: set flag | 0 / 0 / 0 | N6 |
| `sub_080A8780` | `080A8780` | +C | `0x1C70B500` | A8790 | - | calls A8E64 | RomNpcStepOpcode op 07 | r5 npc, r6 pc: clear flag | 0 / 0 / 0 | N6 |
| `sub_080A8792` | `080A8792` | +C | `0x70282003` | A8798 | - | yes | RomNpcStepOpcode op 08 | r5 npc, r6 pc: +0 = 3 | 4 / 0 / 0 | N6 |
| `sub_080A879A` | `080A879A` | +C | `0x70282001` | A87A0 | - | yes | RomNpcStepOpcode op 09 | r5 npc, r6 pc: +0 = 1 | 0 / 0 / 0 | N6 |
| `sub_080A87A2` | `080A87A2` | +C | `0x73287870` | A87A8 | - | yes | RomNpcStepOpcode op 0A | r5 npc, r6 pc: +0xC | 0 / 0 / 0 | N6 |
| `sub_080A87AA` | `080A87AA` | +C | `0x73687870` | A87B0 | - | yes | RomNpcStepOpcode op 0B | r5 npc, r6 pc: +0xD | 0 / 0 / 0 | N6 |
| `sub_080A87B2` | `080A87B2` | +C | `0x56702101` | A87C6 | - | yes | RomNpcStepOpcode op 0C | r5 npc, r6 pc: +0x11..13 | 0 / 0 / 0 | N6 |
| `sub_080A87C8` | `080A87C8` | +C | `0x43C02001` | A87D4 | - | yes | RomNpcStepOpcode op 0D | r5 npc, r6 pc: +0x60 &= ~1 | 0 / 0 / 0 | N6 |
| `sub_080A87D6` | `080A87D6` | +C | `0x6E292001` | A87E0 | - | yes | RomNpcStepOpcode op 0E | r5 npc, r6 pc: +0x60 \|= 1 | 0 / 0 / 0 | N6 |
| `sub_080A87E2` | `080A87E2` | +C | `0x7870B500` | A87EA | - | yes | RomNpcStepOpcode op 0F | r5 npc, r6 pc: +0x16 | 0 / 0 / 0 | N6 |
| `sub_080A87EC` | `080A87EC` | +C | `0x2000B500` | A8800 | - | calls A8D74 | RomNpcStepOpcode op 10 | r5 npc, r6 pc: state 0, +0x20 wait, yield | 570 / 747 / 0 | N6 |
| `sub_080A8802` | `080A8802` | +C | `0x7870B500` | A881A | - | calls A8D74 | RomNpcStepOpcode op 11 | r5 npc, r6 pc: state 8, +4, +5, yield | 0 / 0 / 0 | N6 |
| `sub_080A881C` | `080A881C` | +C | `0x43C02002` | A8828 | - | yes | RomNpcStepOpcode op 12 | r5 npc, r6 pc: +0x60 &= ~2 | 0 / 0 / 0 | N6 |
| `sub_080A882A` | `080A882A` | +C | `0x6E292002` | A8834 | - | yes | RomNpcStepOpcode op 13 | r5 npc, r6 pc: +0x60 \|= 2 | 0 / 0 / 0 | N6 |
| `sub_080A8836` | `080A8836` | +C | `0x1C70B500` | A8858 | - | calls A8E64 | RomNpcStepOpcode op 14 | r5 npc, r6 pc: position +0x24..0x2C | 1 / 0 / 0 | N6 |
| `sub_080A885A` | `080A885A` | +C | `0x7872B500` | A8876 | - | calls A8D74 | RomNpcStepOpcode op 15 | r5 npc, r6 pc: walk state 4, yield | 0 / 0 / 0 | N6 |
| `sub_080A8878` | `080A8878` | +C | `0x75287870` | A887E | - | yes | RomNpcStepOpcode op 16 | r5 npc, r6 pc: +0x14 | 1 / 0 / 0 | N6 |
| `sub_080A88C0` | `080A88C0` | +C | `0x77287870` | A88C6 | - | yes | RomNpcStepOpcode op 18 | r5 npc, r6 pc: +0x1C | 1 / 0 / 0 | N6 |
| `sub_080A88C8` | `080A88C8` | +C | `0x66682000` | A88CE | - | yes | RomNpcStepOpcode op 19 | r5 npc, r6 pc: +0x64 = 0 | 0 / 0 / 0 | N6 |
| `sub_080A88D0` | `080A88D0` | +C | `0x66682002` | A88D6 | - | yes | RomNpcStepOpcode op 1A | r5 npc, r6 pc: +0x64 = 2 | 0 / 0 / 0 | N6 |
| `sub_080A88D8` | `080A88D8` | +C | `0x66682003` | A88DE | - | yes | RomNpcStepOpcode op 1B | r5 npc, r6 pc: +0x64 = 3 | 0 / 0 / 0 | N6 |
| `sub_080A88E0` | `080A88E0` | +C | `0x1C70B500` | A88EC | - | calls A8E6E | RomNpcStepOpcode op 1C | r5 npc, r6 pc: +0x68 = u32 | 0 / 0 / 0 | N6 |
| `sub_080A88EE` | `080A88EE` | +C | `0x7870B500` | A8900 | - | yes | RomNpcStepOpcode op 1D | r5 npc, r6 pc: +0x68 set bit | 0 / 0 / 0 | N6 |
| `sub_080A8902` | `080A8902` | +C | `0x7870B500` | A8918 | - | yes | RomNpcStepOpcode op 1E | r5 npc, r6 pc: +0x68 clear bit | 0 / 0 / 0 | N6 |
| `sub_080A891A` | `080A891A` | +C | `0x6E292004` | A8924 | - | yes | RomNpcStepOpcode op 1F | r5 npc, r6 pc: +0x60 \|= 4 | 0 / 0 / 0 | N6 |
| `sub_080A8926` | `080A8926` | +C | `0x43C02004` | A8932 | - | yes | RomNpcStepOpcode op 20 | r5 npc, r6 pc: +0x60 &= ~4 | 0 / 0 / 0 | N6 |
| `sub_080A897C` | `080A897C` | +C | `0xBD00B500` | A897E | - | yes | RomNpcStepOpcode op 24 | r5 npc, r6 pc: nothing, pc not advanced | 0 / 0 / 0 | N9 |
| `NpcCmd_SetPropSprite` | `080A8980` | +C | `0x87A87870` | A8992 | - | yes | RomNpcStepOpcode op 25 | r5 npc, r6 pc: +0x3C, +0x78, +0x60 &= ~0x80 | 0 / 0 / 0 | N9 |
| `sub_080A8994` | `080A8994` | +C | `0x6E292008` | A899E | - | yes | RomNpcStepOpcode op 26 | r5 npc, r6 pc: +0x60 ^= 8 | 0 / 0 / 0 | N9 |
| `sub_080A89A0` | `080A89A0` | +C | `0x6E292010` | A89AA | - | yes | RomNpcStepOpcode op 27 | r5 npc, r6 pc: +0x60 \|= 0x10 | 0 / 0 / 0 | N9 |
| `sub_080A8AD8` | `080A8AD8` | +C | `0x1C70B500` | A8AE4 | - | calls A8E6E | RomNpcStepOpcode op 32 | r5 npc, r6 pc: +0x5C = u32 | 0 / 0 / 0 | N9 |
| `sub_080A8AE6` | `080A8AE6` | +C | `0x2000B500` | A8AF6 | - | yes | RomNpcStepOpcode op 33 | r5 npc, r6 pc: aux wait +0x22, +0x1F | 0 / 0 / 0 | N9 |
| `sub_080A8AF8` | `080A8AF8` | +C | `0x65E82000` | A8B00 | - | yes | RomNpcStepOpcode op 34 | r5 npc, r6 pc: aux stop, pc = 0 | 0 / 0 / 0 | N9 |
| `sub_080A8B02` | `080A8B02` | +C | `0x248CB500` | A8B2E | - | calls A8D74 A8E6E | RomNpcStepOpcode op 35 | r5 npc, r6 pc: call state 0x10 (+0x7C; +0x80..0x8C zeroed) | 0 / 0 / 0 | N9 |
| `sub_080A8B30` | `080A8B30` | +C | `0x248CB500` | A8B40 | - | calls A8E6E | RomNpcStepOpcode op 36 | r5 npc, r6 pc: call: +0x8C = return | 1 / 0 / 0 | N9 |
| `sub_080A8B42` | `080A8B42` | +C | `0x248CB500` | A8B80 | - | calls A8D74 A8E6E | RomNpcStepOpcode op 37 | r5 npc, r6 pc: call walk state 0x10 | 0 / 0 / 0 | N9 |
| `sub_080A8B82` | `080A8B82` | +C | `0x248CB500` | A8BA6 | - | calls A8E6E | RomNpcStepOpcode op 38 | r5 npc, r6 pc: call with 3 bytes at +0x81 | 0 / 0 / 0 | N9 |
| `sub_080A8BA8` | `080A8BA8` | +C | `0x7870B500` | A8BD2 | - | calls A8D74 | RomNpcStepOpcode op 39 | r5 npc, r6 pc: relative walk, yield | 0 / 0 / 0 | N9 |
| `sub_080A8BD4` | `080A8BD4` | +C | `0x592E248C` | A8BD8 | - | yes | RomNpcStepOpcode op 3A | r5 npc, r6 pc: return to +0x8C | 0 / 0 / 0 | N9 |
| `NpcCmd_JumpIfStoryPhaseInRange` | `080A8BDA` | +C | `0x4650B500` | A8BFA | - | calls A8E6E | RomNpcStepOpcode op 3B | r5 npc, r6 pc: jump if story phase in range | 6 / 0 / 0 | N9 |
| `sub_080A8BFC` | `080A8BFC` | +C | `0x4654B500` | A8C0A | - | yes | RomNpcStepOpcode op 3C | r5 npc, r6 pc: byte to [sl+0x10]+idx | 0 / 0 / 0 | N9 |
| `sub_080A8C0C` | `080A8C0C` | +C | `0x4654B500` | A8C24 A8C28 | - | calls A8E6E | RomNpcStepOpcode op 3D | r5 npc, r6 pc: jump if that byte == | 0 / 0 / 0 | N9 |
| `sub_080A8C2A` | `080A8C2A` | +C | `0x2014B580` | A8C46 | - | calls A8D74 | RomNpcStepOpcode op 3E | r5 npc, r6 pc: state 0x14, yield | 0 / 0 / 0 | N9 |
| `sub_080A8C48` | `080A8C48` | +C | `0x3601B500` | A8C5E | - | calls A8E6E | RomNpcStepOpcode op 3F | r5 npc, r6 pc: switch on [[sl+0x44]+0xC] | 0 / 0 / 0 | N9 |
| `sub_080A8C60` | `080A8C60` | +C | `0x2020B500` | A8C6E | - | yes | RomNpcStepOpcode op 40 | r5 npc, r6 pc: +0x60 &= ~0x200 | 0 / 0 / 0 | N9 |
| `sub_080A8C70` | `080A8C70` | +C | `0x2020B500` | A8C7E | - | yes | RomNpcStepOpcode op 41 | r5 npc, r6 pc: +0x60 \|= 0x200 | 0 / 0 / 0 | N9 |
| `sub_080A8CD4` | `080A8CD4` | +C | `0x2018B580` | A8CEE | - | calls A8D74 A8E64 | RomNpcStepOpcode op 45 | r5 npc, r6 pc: state 0x18, yield | 0 / 0 / 0 | N9 |
| `sub_080A8D42` | `080A8D42` | +C | `0x7870B500` | A8D4E A8D5A | - | calls A8E6E | RomNpcStepOpcode op 4B | r5 npc, r6 pc: jump if facing != | 0 / 0 / 0 | N9 |
| `sub_080A8D5C` | `080A8D5C` | +C | `0x6528B500` | A8D6A | - | yes | RomNpcInitScript | r0 = script: +0x50 = r0, +0x18/19/1F, +0x5C = 0 | 6 / 0 / 0 | N6 |
| `sub_080A8D6C` | `080A8D6C` | +C | `0x2000B500` | A8D72 | - | yes | RomNpcResumeScript | +0x19 = 0 | 570 / 747 / 0 | N6 |
| `sub_080A8D74` | `080A8D74` | +C | `0x2001B500` | A8D7A | - | yes | RomNpcYieldScript | +0x19 = 1 | 575 / 747 / 0 | N6 |
| `sub_080A8E08` | `080A8E08` | +C | `0x7A68B500` | A8E1C | - | yes | RomNpcSaveActionForTalk | saves +9/+0xA, state 8 | 0 / 0 / 0 | N6 |
| `sub_080A8E44` | `080A8E44` | +C | `0x2000B500` | A8E5C | - | yes | RomNpcCheckInteractHit | r0 = hit word +0x58 & mask of +0x4C | 0 / 0 / 0 | N6 |
| `sub_080A8E64` | `080A8E64` | +C | `0x78407801` | A8E6C | - | yes | RomNpcReadU16 | r0 = ptr; r0 = u16; r1 | 5 / 0 / 0 | N6 |
| `sub_080A8E6E` | `080A8E6E` | +C | `0x78427801` | A8E82 | - | yes | RomNpcReadU32 | r0 = ptr; r0 = u32; r1-r3 | 573 / 747 / 0 | N6 |

### `core_cutscene_vm_rom.c` (22)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `BN4_START_CUTSCENE` | `0802BD10` | +4 | `0x4655B520` | 2BD38 | 0B | yes | RomCutsceneStart | r0 = script, r1 = arg; zeroes 0x84 at [sl+0x10], arms thread 0; r5 kept | 0 / 0 / 0 | N10 |
| `sub_0802BD54` | `0802BD54` | +4 | `0x69094651` | 2BD72 | - | yes | RomCutsceneEndAndClearProgress | end cutscene; [[sl+0x44]+0x26/0x28] = 0 | 1 / 1 / 1 | N10 |
| `sub_0802BD74` | `0802BD74` | +4 | `0x69094651` | 2BD88 | - | yes | RomCutsceneEnd | thread 0 = 1, others idle, +0x38 = 0 | 3 / 1 / 1 | N10 |
| `sub_0802BD90` | `0802BD90` | +4 | `0x69094651` | 2BDA0 | - | yes | RomCutsceneFinishIfEnded | if +0x1C == 1: clear +0x1C, +0x40 | 2495 / 749 / 20 | N10 |
| `sub_0802BDA2` | `0802BDA2` | +4 | `0x69004650` | 2BDAA | - | yes | RomCutsceneIsActive | r0 = +0x1C, Z flag | 39886 / 12754 / 67 | N10 |
| `sub_0802C3C8` | `0802C3C8` | +4 | `0xF7FFB500` | 2C3D0 | - | calls 2BD74 | inline in RomCutsceneStepFrame, case 00 | r0 = 0 after end | 0 / 0 / 0 | N10 |
| `sub_0802C3D2` | `0802C3D2` | +4 | `0xF7FFB500` | 2C3DA | - | calls 2BD54 | inline in RomCutsceneStepFrame, case 01 | r0 = 0 after end+clear | 0 / 0 / 0 | N10 |
| `sub_0802C3DC` | `0802C3DC` | +4 | `0x7CA8B500` | 2C422 2C426 | - | calls 2AF80 2D064 2D074 2D084 | RomCsOp02_WaitFramesU8 | r5, r7 pc; u8 wait, per thread +0xC | 0 / 0 / 0 | N10 |
| `sub_0802C428` | `0802C428` | +4 | `0x7CA8B500` | 2C472 2C476 | - | calls 2AF80 2AF94 2D064 2D074 2D084 | RomCsOp03_WaitFramesU16 | u16 wait, +0x14 | 0 / 0 / 0 | N10 |
| `sub_0802C4DE` | `0802C4DE` | +4 | `0x7CE8B500` | 2C4EA 2C4EE | - | yes | inline in RomCutsceneStepFrame, case 08 | wait while +0x13 | 0 / 0 / 0 | N10 |
| `sub_0802C4F0` | `0802C4F0` | +4 | `0x2601B500` | 2C508 2C50C | - | calls 2AF80 | inline in RomCutsceneStepFrame, case 09 | wait vm[b1] == b2 | 0 / 0 / 0 | N10 |
| `sub_0802C50E` | `0802C50E` | +4 | `0x2601B500` | 2C522 2C526 | - | calls 2AF80 | inline in RomCutsceneStepFrame, case 0A | wait thread idle | 0 / 0 / 0 | N10 |
| `sub_0802C54E` | `0802C54E` | +4 | `0x2601B500` | 2C562 2C566 | - | calls 2AF94 | inline in RomCutsceneStepFrame, case 0D | wait flag set | 0 / 0 / 0 | N10 |
| `sub_0802C568` | `0802C568` | +4 | `0x2601B500` | 2C57C 2C580 | - | calls 2AF94 | inline in RomCutsceneStepFrame, case 0E | wait flag clear | 0 / 0 / 0 | N10 |
| `sub_0802C594` | `0802C594` | +4 | `0x46F72000` | 2C596 | - | yes | inline in RomCutsceneStepFrame, case 10 | yield (r0 = 0) | 0 / 0 / 0 | N10 |
| `sub_0802C598` | `0802C598` | +4 | `0x2602B500` | 2C5C2 | - | calls 2AF80 2AFB4 2D074 | inline in RomCutsceneStepFrame, case 11 | spawn thread | 0 / 0 / 0 | N10 |
| `sub_0802C5C4` | `0802C5C4` | +4 | `0x4804B500` | 2C5D4 | - | calls 2AF80 | inline in RomCutsceneStepFrame, case 12 | kill thread | 0 / 0 / 0 | N10 |
| `sub_0802C5DC` | `0802C5DC` | +4 | `0x2601B500` | 2C5EA | - | calls 2AFB4 | inline in RomCutsceneStepFrame, case 13 | +0x38 = skip target | 0 / 0 / 0 | N10 |
| `sub_0802C5EC` | `0802C5EC` | +4 | `0x2601B500` | 2C60A 2C610 | - | calls 2AF80 2AFB4 | inline in RomCutsceneStepFrame, case 1B | jump if vm[b1] == b2 | 0 / 0 / 0 | N10 |
| `sub_0802D064` | `0802D064` | +4 | `0x2101B402` | 2D072 | - | yes | RomCutsceneSetWaitBit | r0 = bit; +0x2C \|= 1<<r0; r1 kept | 0 / 0 / 0 | N10 |
| `sub_0802D074` | `0802D074` | +4 | `0x2101B402` | 2D082 | - | yes | RomCutsceneClearWaitBit | clear bit | 0 / 0 / 0 | N10 |
| `sub_0802D084` | `0802D084` | +4 | `0x2101B402` | 2D090 | - | yes | RomCutsceneTestWaitBit | Z = bit clear | 0 / 0 / 0 | N10 |

### `core_soul_rules_rom.c` (8)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `BN4_CHIP_HELD_TEST` | `0800D608` | +0 | `0xF00BB510` | 0D632 0D636 | - | calls 0F5A6 190D0 | RomChipCheckKarmaHeld480 | r0 = chip, r5; r0 = 1 usable (karma gate 480) | 0 / 0 / 0 | N8 |
| `sub_0800D98A` | `0800D98A` | +0 | `0x2123B500` | 0D9E6 | 0B | calls 0D7AA 0D7CA 0F49C 12F82 CD276 | RomEmotionCheckSynchroAura | r5; FullSynchro aura and Undershirt; spawns via CD276 | 0 / 84 / 116 | N8 |
| `BattleBoostHandNull10` | `0800E194` | +0 | `0xF7FDB550` | 0E1C8 | - | calls 0BFEA 190D0 | RomSoulBoostHandNull10 | r0 = side; +10 to Null chips in the hand queue | 0 / 0 / 0 | N8 |
| `BattleBoostHandNullBreak30` | `0800E1CA` | +0 | `0xF7FDB550` | 0E206 | - | calls 0BFEA 190D0 | RomSoulBoostHandNullBreak30 | r0 = side; +30 to Null and Break chips | 0 / 0 / 0 | N8 |
| `BattleBoostHandWind10` | `0800E208` | +0 | `0xF7FDB550` | 0E23E | - | calls 0BFEA 190D0 | RomSoulBoostHandWind10 | r0 = side; +10 to Wind chips | 0 / 0 / 0 | N8 |
| `sub_0800E244` | `0800E244` | +0 | `0x79586DAB` | 0E24E 0E252 | - | yes | RomSoulIsChargeCountReady | r5; r0 = [r5+0x58]+5 >= 5 | 0 / 0 / 0 | N8 |
| `sub_0800E256` | `0800E256` | +0 | `0x2124B500` | 0E26C | - | calls 0D7CA | RomSoulArmTimer1 | r5; if form not 0/0xF: AI+0x2C = 1 | 0 / 0 / 0 | N8 |
| `sub_0800E26E` | `0800E26E` | +0 | `0x2124B500` | 0E28A | - | calls 0D7CA | RomSoulIncChargeCount | r5; if form not 0/0xF and AI+5 < 5: ++ | 0 / 0 / 0 | N8 |

### `core_soul_bonus_rom.c` (6)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_0800C43C` | `0800C43C` | +0 | `0x2124B500` | 0C454 | - | calls 0D7CA 12F82 | RomBattleApplyAutoBarrier3 | r5; if form 0x0F: coll+0x18 = 3, status bit 2 | 0 / 0 / 0 | N8 |
| `BN4_FIND_PLAYER` | `0800C456` | +0 | `0x4653B510` | 0C464 0C478 | - | yes | RomBattleFindPlayer | r0 = side; r0 = actor from [sl+0x18] (player or first opponent) | 0 / 170 / 351 | N8 |
| `sub_0800C47A` | `0800C47A` | +0 | `0x2400B510` | 0C4B8 | - | calls 190D0 | RomSoulChipSpecialBonus | r0 = chip, r1 = soul; r0 = 0x8000 or r4 | 0 / 0 / 0 | N8 |
| `sub_0800C4C4` | `0800C4C4` | +0 | `0x2400B510` | 0C4F4 | - | calls 190D0 | RomSoulProtoSwordBonus | r0 = chip, r1 = soul; r0 = 0x4000 or 0 | 0 / 0 / 0 | N8 |
| `sub_0800C500` | `0800C500` | +0 | `0x6D416DA8` | 0C508 | - | yes | RomBattleIncSoulCounter | r5; [r5+0x58]+0x54 += 1 | 0 / 0 / 0 | N8 |
| `sub_0800C50A` | `0800C50A` | +0 | `0x21006DA8` | 0C510 | - | yes | RomBattleResetSoulCounter | r5; [r5+0x58]+0x54 = 0 | 0 / 0 / 0 | N8 |

### `core_navi_stats_rom.c` (13)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_0800D742` | `0800D742` | +0 | `0x43482140` | 0D74A | - | yes | (address arithmetic inside RomNaviStat*) | r0 = side; r0 = stats base + 0x40*side | 0 / 9165 / 8633 | N3 |
| `sub_0800D756` | `0800D756` | +0 | `0x1C0EB5C0` | 0D762 | - | calls 0D742 | RomNaviStatSetU8 | r0 = side, r1 = off, r2 = byte; store | 0 / 0 / 0 | N3 |
| `sub_0800D764` | `0800D764` | +0 | `0x1C0EB5C0` | 0D770 | - | calls 0D742 | RomNaviStatSetU16 | as D756, halfword | 0 / 0 / 0 | N3 |
| `BN4_NAVI_BYTE_SIDE` | `0800D772` | +0 | `0x1C0EB540` | 0D77C | - | calls 0D742 | RomNaviStatGetU8 | r0 = side, r1 = off; r0 = byte | 0 / 3845 / 3307 | N3 |
| `sub_0800D77E` | `0800D77E` | +0 | `0x1C0EB540` | 0D788 | - | calls 0D742 | RomNaviStatGetU16 | as D772, halfword | 0 / 1 / 1 | N3 |
| `GetNaviStat16` | `0800D7A2` | +0 | `0x6F9B4653` | 0D7A8 | - | yes | none found (comment names it) | r0 = off; r0 = u16 [[sl+0x78]+r0] | 4 / 4 / 4 | N3 |
| `BN4_NAVI_BYTE_SET` | `0800D7AA` | +0 | `0x7DA8B5C0` | 0D7B8 | - | calls 0D742 | RomNaviStatSetU8 | r5 (side = +0x16), r1 = off, r2 = byte; store | 0 / 86 / 118 | N3 |
| `sub_0800D7BA` | `0800D7BA` | +0 | `0x7DA8B5C0` | 0D7C8 | - | calls 0D742 | RomNaviStatSetU16 | as D7AA, halfword | 0 / 0 / 0 | N3 |
| `BN4_NAVI_BYTE` | `0800D7CA` | +0 | `0x7DA8B540` | 0D7D6 | - | calls 0D742 | RomNaviStatGetU8 | r5, r1 = off; r0 = byte | 0 / 949 / 1301 | N3 |
| `sub_0800D7D8` | `0800D7D8` | +0 | `0x7DA8B540` | 0D7E4 | - | calls 0D742 | RomNaviStatGetU16 | r5, r1 = off; r0 = halfword | 0 / 3 / 3 | N3 |
| `sub_0800D82A` | `0800D82A` | +0 | `0x1C0CB510` | 0D834 | - | calls 0D74C | (comment range only) | r0, r1 = off; r0 = halfword via D74C | 0 / 0 / 0 | N3 |
| `sub_0800DA7C` | `0800DA7C` | +0 | `0xB50046F7` | 0DA7C | - | yes | default case of RomBattleApplySoulPassives | nothing (mov pc, lr) | 0 / 0 / 0 | N3 |
| `sub_0800DA9A` | `0800DA9A` | +0 | `0x481FB500` | 0DAB2 | - | calls 0D7AA 12F82 | case of RomBattleApplySoulPassives | r5; coll bits, navi bytes 1 and 4 = 1 | 0 / 0 / 0 | N8 |

### `core_navi_pal_rom.c` (3)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_0800BFEA` | `0800BFEA` | +0 | `0x43482150` | 0BFF2 | - | yes | RomBattleChipQueueAddr | r0 = side; r0 = 02035CB0 + side*0x50; r1 | 0 / 1 / 1 | N3 |
| `BN4_AI_OF_SIDE` | `0800BFF4` | +0 | `0x434821C0` | 0BFFC | - | yes | RomBattleAiAddrOfSide | r0 = side; r0 = 02035B20 + side*0xC0; r1 | 0 / 3942 / 3319 | N3 |
| `sub_0800BFFE` | `0800BFFE` | +0 | `0x2123B510` | 0C04C 0C050 | - | calls 0B95E 0C052 0D7CA 0F5A6 | RomNaviGetBasePaletteIndex | r5; r0 = palette index from stats | 0 / 85 / 117 | N12 |

### `core_karma_rom.c` (7)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_0800F480` | `0800F480` | +0 | `0x23107DAA` | 0F494 | - | yes | (range comment only) | r5 (side), r0, r1; writes record 0203C030+side*16; returns r0 = 0 | 0 / 0 / 0 | N3 |
| `BN4_EMOTION` | `0800F49C` | +0 | `0x1C04B550` | 0F4DC | - | calls 0BFF4 0D742 | RomBattleGetEmotion | r0 = side; r0 = emotion 0..5 from stats and AI data | 0 / 3940 / 3317 | N3 |
| `BN4_MOOD_SET` | `0800F4DE` | +0 | `0x1C0CB510` | 0F4F8 | - | calls 0D742 406A4 | RomMoodSet | r0 = side, r1 = mood; store unless Thunder check or mood 0 | 0 / 0 / 0 | N3 |
| `sub_0800F4FA` | `0800F4FA` | +0 | `0xB403B510` | 0F51C | - | calls 0D742 406A4 | RomMoodAddClampedFF | as F4DE, add, cap 0xFF | 0 / 0 / 0 | N3 |
| `sub_0800F51E` | `0800F51E` | +0 | `0xB403B510` | 0F544 | - | calls 0D742 406A4 | RomMoodAddClampedFE | as F4DE, add, cap 0xFE, keeps 0xFF | 0 / 0 / 0 | N3 |
| `sub_0800F546` | `0800F546` | +0 | `0xB403B510` | 0F568 | - | calls 0D742 406A4 | RomMoodSubClamped1 | as F4DE, subtract, floor 1 | 0 / 254 / 467 | N3 |
| `sub_0800F56A` | `0800F56A` | +0 | `0x1C0BB500` | 0F59A | 06 | yes | RomKarmaToInitialMood | r0 = karma, r1 = mode; r0 = byte; BIOS Div | 0 / 1 / 1 | N3 |

### `core_custom_pick_rom.c` (4)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_0801F9E0` | `0801F9E0` | +0 | `0xB084B5D0` | 1FAB6 | - | calls 1EF4C 1FAB8 1FACC | RomCustomRecomputeSelectable | r5 = custom state; sets the pickable bit of each slot | 0 / 1 / 1 | N5 |
| `sub_0801FACC` | `0801FACC` | +0 | `0x1C08B507` | 1FAD8 | - | calls 190D0 | (inline in RomCustomRecomputeSelectable) | r1 = chip; Z = record byte 7 == 0x0F | 0 / 1 / 1 | N5 |
| `sub_080202A4` | `080202A4` | +0 | `0x7C68B500` | 202D4 | - | yes | RomCustomComputeRefillCount | r5; r0 = refill count, may set bit 15 of r5+0x20 | 0 / 0 / 0 | N5 |
| `BN4_PICK_GATE` | `08020306` | +0 | `0x1C04B5FE` | 20330 20334 | - | calls 085F4 1EF4C | RomCustomPickGate | r0 = chip, r5; r0 = chip or 0x3784 if refused | 0 / 147 / 42 | N5 |

### `core_custom_unite_rom.c` (8)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_0801EF4C` | `0801EF4C` | +0 | `0x5C29B526` | 1EF66 | - | yes | RomCustomSlotReadChip | r0 = slot off, r5; r0 = chip halfword (hand, folder or 02036440), flags; r1, r2, r5 kept | 0 / 176 / 65 | N5 |
| `sub_0801EF7C` | `0801EF7C` | +0 | `0x1C87B5DE` | 1EFB8 | - | calls 1EFC2 | RomCustomSlotConsume | r0, r5; removes a picked entry, shifts list | 0 / 0 / 0 | N5 |
| `sub_0801EFC2` | `0801EFC2` | +0 | `0x24001C8A` | 1EFDA 1EFDE | - | yes | RomDeckShiftLeft | r3 base, r1 off, r6 end; shifts halfwords down to 0xFFFF | 0 / 0 / 0 | N5 |
| `sub_0801EFE8` | `0801EFE8` | +0 | `0x2600B5D0` | 1F028 | - | yes | RomDarkPoolCompact | compacts list 0203DB70, fixes 020364A8 | 0 / 0 / 0 | N5 |
| `sub_0801FEE4` | `0801FEE4` | +0 | `0x78182101` | 1FF00 1FF12 | - | yes | RomCustomScanActiveSlot | r3 = list, r5; r0 = first enabled index (bank in bit 8) or -1 | 0 / 126 / 1 | N5 |
| `sub_0801FF14` | `0801FF14` | +0 | `0x7B282202` | 1FF4A | - | yes | RomCustomSelectButtonState | r5; 6 halfwords from a ROM table to 02036384.. | 0 / 2 / 2 | N5 |
| `BN4_UNITE_CHECK` | `0801FF84` | +0 | `0x7B28B510` | 1FFFC | - | calls 0BFF4 190D0 1EF4C | RomCustomCheckSoulUnite | r5; unite check, result r5+0xD | 0 / 1 / 1 | N5 |
| `sub_08020028` | `08020028` | +0 | `0x1C06B570` | 2006A | - | calls 01DFC | RomCustomStepUniteArrowAnim | r0 = idx, r1; 6 halfwords to 02036188, may call IwramBgCopyTilemap1; r0 = next | 0 / 19 / 19 | N5 |

### `core_battle_queue_rom.c` (2)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `BN4_SIDE_COUNT_DOWN` | `08007990` | +0 | `0x30047DA8` | 0799E | - | yes | RomBattleSideCountDown | r5; --[[sl+0x18]+4+side] | 0 / 0 / 0 | N5 |
| `BattleGetBackgroundOrMode` | `08007DC0` | +0 | `0x7883B500` | 07DE6 | - | yes | RomBattleScaleByPlaythrough | r0 = record; r0 = value scaled by playthrough, cap 0xFF | 0 / 0 / 0 | N5 |

### `core_pa_rom.c` (2)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `BN4_PA_CHECK_ROW` | `0801F46A` | +0 | `0x2200B5C0` | 1F4AC 1F4B0 | - | yes | RomPaCheckRow | r3 = PA entry, r4 = hand; r0 = 1 if consecutive-code match | 0 / 0 / 0 | N5 |
| `BN4_PA_CHECK_LISTED` | `0801F4B2` | +0 | `0x781EB548` | 1F4CC 1F4D0 | - | yes | RomPaCheckListed | r3, r4; r0 = 1 if exact sequence | 0 / 0 / 0 | N5 |

### `core_queues_rom.c` (11)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `SoundQueue_Clear` | `08000702` | +0 | `0x4814B500` | 0070C | 0B | yes | RomSoundQueueClear | zero-fill the GFX queue | 1 / 1 / 1 | N7 |
| `SoundQueue_Process` | `0800070E` | +0 | `0x4D11B5F0` | 00734 | - | indirect call | RomSoundQueueProcess | runs the callback queued at 0200A800 (indirect bx) | 3259 / 5469 / 3964 | N7 |
| `SoundQueue_Enqueue` | `0800073C` | +0 | `0x4D06B5F0` | 00754 | - | yes | RomSoundQueueEnqueue | r0-r3 appended to queue 0200A800 (max 32) | 6 / 179 / 54 | N7 |
| `DmaQueue_Clear` | `08000800` | +0 | `0x2100482E` | 00806 | - | yes | RomDmaQueueClear | GFX queue count = 0 | 3260 / 5470 / 3965 | N7 |
| `DmaQueue_Process` | `08000808` | +0 | `0x4640B500` | 00870 | 0B 0C | calls 00790 007C0 00800 009A8 | RomDmaQueueProcess | processes the GFX transfer queue (calls 790, 7C0, 9A8) | 3259 / 5469 / 3964 | N7 |
| `DmaQueue_PushDma3` | `08000874` | +0 | `0xE0022300` | 008AA | - | yes | RomDmaQueuePush, mode 0 | r0-r2 = src, dst, len: queue kind 0 | 0 / 0 / 0 | N7 |
| `DmaQueue_PushMode1` | `08000878` | +0 | `0xE0002301` | 008AA | - | yes | RomDmaQueuePush, mode 1 | kind 1 | 0 / 0 / 0 | N7 |
| `DmaQueue_PushMode2` | `0800087C` | +0 | `0xB4F02302` | 008AA | - | yes | RomDmaQueuePush, mode 2 | kind 2 | 566 / 13690 / 9646 | N7 |
| `DmaQueue_PushListDma3` | `080008C4` | +0 | `0x1C07B5F0` | 008DA | - | calls 00874 | RomDmaQueuePushList, mode 0 | r0 = table of triples, kind 0 each | 0 / 0 / 0 | N7 |
| `DmaQueue_PushListMode1` | `080008DC` | +0 | `0x1C07B5F0` | 008F2 | - | calls 00878 | RomDmaQueuePushList, mode 1 | kind 1 | 0 / 0 / 0 | N7 |
| `DmaQueue_PushListMode2` | `080008F4` | +0 | `0x1C07B5F0` | 0090A | - | calls 0087C | RomDmaQueuePushList, mode 2 | kind 2 | 0 / 3 / 3 | N7 |

### `core_actor_status_rom.c` (9)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `BattleMegaManSubHP` | `0800AB9E` | +0 | `0xB401B500` | 0ABB8 | - | calls 22D68 | RomBattleSubHpClamped (second entry) | r0 = amount, r1; HP r5+0x24 -= value, floor 0 | 0 / 0 / 0 | N11 |
| `BN4_CAN_MOVE` | `0800AD2A` | +0 | `0xF008B510` | 0AD4E 0AD52 | - | calls 12F96 | RomBattleCanMove | r5; r0 = 1 if can act on this panel | 0 / 0 / 0 | N11 |
| `BN4_CAN_MOVE_KIN` | `0800AD54` | +0 | `0xF008B510` | 0AD78 0AD7C | - | calls 12F96 | RomBattleCanMove (mask variant) | as AD2A, other mask | 0 / 0 / 0 | N11 |
| `BN4_CAN_MOVE_THIRD` | `0800AD7E` | +0 | `0xF008B510` | 0ADA2 0ADA6 | - | calls 12F96 | RomBattleCanMove (mask variant) | as AD2A, third mask | 0 / 0 / 0 | N11 |
| `BN4_DIRECTION` | `0800AF90` | +0 | `0xDC0B1A80` | 0AF9E 0AFA2 0AFA6 0AFAA 0AFAE | - | yes | RomBattlePanelDirection | r0-r3 = two points; r0 = direction 0..4 | 0 / 0 / 0 | N11 |
| `BN4_INVISIBLE_STEP` | `0800C0DA` | +0 | `0x6D6CB510` | 0C10E | - | calls 00560 12F82 12F8C 12F96 | RomBattleActorInvisStep | r5; invis timer coll+0x1A, status bit 2, SFX | 0 / 84 / 116 | N11 |
| `BN4_INVISIBLE_HIT` | `0800C110` | +0 | `0x6D6BB500` | 0C124 | - | yes | RomBattleActorInvisOnHit | r5; clears coll+0x1A if hit | 0 / 0 / 0 | N11 |
| `BN4_HIDE` | `0800C126` | +0 | `0x6D69B500` | 0C13A | - | calls 12F82 | RomBattleActorHide | r5, r0 = frames: set timer and bit | 0 / 0 / 0 | N11 |
| `BN4_SHOW` | `0800C13C` | +0 | `0x6D69B500` | 0C14A | - | calls 12F8C | RomBattleActorShow | r5; clear timer and bit | 0 / 0 / 0 | N11 |

### `core_damage_rom.c` (3)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `sub_08012C94` | `08012C94` | +0 | `0x43502205` | 12C9E | - | yes | RomElemWeaknessShift | r0, r1; r0 = table byte [r0*5+r1] | 0 / 0 / 0 | N11 |
| `sub_08012CC0` | `08012CC0` | +0 | `0x1C06B5C0` | 12CE0 12CE4 | - | calls 0F49C | RomEmotionDamageScaleQ4 | r0, r1 = records; r0 = byte by emotion or 0x10 | 0 / 0 / 0 | N11 |
| `sub_08012CF2` | `08012CF2` | +0 | `0x1C0CB510` | 12D0C 12D18 12D1C | - | yes | RomPanelElemBonusDamage | r0, r1 = records; r0 = bonus by panel type | 0 / 0 / 0 | N11 |

### `core_number_trader_rom.c` (5)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `SetEventFlagHL` | `08025048` | +4 | `0x43080200` | 25062 | - | yes | (RomEventFlagSet, pair form; no own function) | r0 (hi), r1: SetEventFlag of the pair id | 13 / 10 / 10 | N1 |
| `TestEventFlagHL` | `0802509C` | +4 | `0x43080200` | 250B4 | - | yes | (RomEventFlagTest, pair form; no own function) | as 25048, test (Z) | 58948 / 22721 / 4203 | N1 |
| `SetEventFlagRange` | `080250BA` | +4 | `0x4654B530` | 250DE | - | yes | RomEventFlagSetRange | r0 = first flag, r2 = count: set range | 8 / 8 / 8 | N4 |
| `ClearEventFlagRange` | `080250E4` | +4 | `0x4654B530` | 25108 | - | yes | RomEventFlagClearRange | clear range | 0 / 0 / 0 | N4 |
| `TestEventFlagRangeAll` | `08025138` | +4 | `0x1C17B5F0` | 2516C | - | yes | RomEventFlagTestRangeAll | r0 = first, r2 = count: Z = not all set | 0 / 0 / 0 | N4 |

### `core_records_rom.c` (2)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `BN4_ENEMY_RECORD` | `08011878` | +0 | `0x4341210C` | 11880 | - | yes | (pointer into the enemy table; RomEnemyRecordGet*) | r0 = enemy id; r0 = 12-byte record pointer | 0 / 5 / 12 | N7 |
| `BN4_GET_CHIP` | `080190D0` | +0 | `0x222C4902` | 190D8 | - | yes | (pointer into the chip table; comment only) | r0 = chip id; r0 = 0x2C-byte record pointer | 861 / 1267 / 322 | N3 |

### No C file (1)

| Name | RS | BM + | `first` | Returns | SWI | Leaf | C | Contract | walk / battle / forced | Batch |
|---|---|---|---|---|---|---|---|---|---|---|
| `CopyHalfwords` | `08000982` | +0 | `0x4B02B50F` | 0098E | 0B | calls 8111880 | none: CpuSet wrapper, as `CopyBytes`/`CopyWords` | r0 src, r1 dst, r2 bytes: CpuSet halfword copy (BIOS) | 3260 / 5472 / 3966 | N5 |

## In these ranges, not batched

Red Sun short addresses, with the calls in walk / battle / forced where any. These have **no C, partial C, or C that needs unhooked callees first**:

- **Partial dispatchers:** the map script runners `2AEF6`, `2AF2A`, `2AF4E` (28 of 64 opcodes in C), the NPC runners `A857C`, `A8598`, the cutscene stepper `2CFF2` (32 of 103). `2CFF2`'s C also leaves out the call to `2BE0C`, and skips threads with PC 0 or 1, which the asm does not test.
- **C fragments inside a bigger function:** `0x0800D554..0x0800D600` (inside `BN4_CHIP_ATTACK`, `0x0800D4B4`) and `0x0801FFC6` (inside `0x0801FF84`, batched whole in N5 as `RomCustomCheckSoulUnite`).
- **C exists, callees unhooked:** `D8C2`, `D906`, `DA26`, `DA7E`, `DAB4`, `DAD8` (soul passives, need `0x08012ED0`), `F5BC`, `F6C4` (karma), `1F390`, `1F4E4` (program advance), `12DF8`, `12FB6`, `12FF2`, `1309E`, `13128` (only the older `core_battle_col_rom.c` / `core_damage_rom.c`), `7F6A` (part of the hooked `BattleQueueLeave`).

The rest, for Gemini:

- **battle_queue range** (1): `07F6A` (0/2/3)
- **enemy_ai range** (6): `0C078`, `0C08E` (0/84/116), `B3758`, `B3786`, `B37A0`, `B3824`
- **soul_rules range** (2): `0D4B4`, `0E240`
- **navi_stats range** (6): `0D8C2` (0/1/1), `0D906`, `0DA26`, `0DA7E`, `0DAB4`, `0DAD8`
- **karma range** (2): `0F5BC`, `0F6C4`
- **status_effects range** (24): `12D1E`, `12D62` (0/254/467), `12D9A`, `12DF8`, `12ED0` (0/2/2), `12EF6` (0/10/12), `12F44`, `12F74`, `12F7A`, `12FB6`, `12FF2`, `13058`, `1309E`, `13128`, `131E4` (0/254/467), `1325A`, `13288`, `132A2`, `132E6`, `13318`, `1335A`, `133CE` (0/254/467), `13410` (0/254/467), `135A8`
- **custom_screen range** (46): `1E884`, `1E89C`, `1E8BC`, `1E96C`, `1EA1E`, `1EA9A`, `1EB06`, `1ED74` (0/3574/2955), `1EDA4` (0/100/0), `1EDD4`, `1EE08`, `1EE38` (0/3674/2955), `1EE6C` (0/3674/2955), `1EEB8`, `1EECC` (0/3584/2965), `1EF00` (0/3674/0), `1F034`, `1F226`, `1F242`, `1F29A`, `1F390`, `1F4E4`, `1F548`, `1F580` (0/15/15), `1F58C` (0/15/15), `1F59C` (0/15/15), `1F5BC` (0/8/8), `1F674` (0/1/1), `1F728` (0/6/6), `1F73C` (0/41/41), `1F898` (0/1/1), `1F8BC`, `1F8D6`, `1FAB8` (0/1/1), `1FAE0` (0/1/1), `1FB6E` (0/6/6), `1FC00` (0/126/1), `1FC40` (0/106/1), `1FDA4`, `1FDEC` (0/148/3), `1FDFE` (0/20/0), `1FE44`, `1FE78`, `202D6` (0/15/15), `20340` (0/1/1), `20350` (0/3573/2954)
- **map_script_vm range** (18): `2AA24`, `2AA5A`, `2AAAA`, `2AADA`, `2AC1A`, `2AC34`, `2AC4E`, `2AC6A`, `2AD74` (0/0/19), `2AD8E`, `2AE2A`, `2AE3E`, `2AE52`, `2AE80`, `2AEC6`, `2AEF6` (3/1/1), `2AF2A` (2491/747/18), `2AF4E` (2491/747/18)
- **cutscene_vm range** (96): `2BDAC`, `2BDC4`, `2BDDC`, `2BDE8`, `2BDFA`, `2BE0C`, `2BE70`, `2BE9A`, `2BEF4`, `2BEF8`, `2BF24`, `2BF44`, `2BFA2`, `2BFD6`, `2BFF6`, `2C00E`, `2C024`, `2C03A`, `2C05A`, `2C070`, `2C088`, `2C0A0`, `2C0C0`, `2C0D6`, `2C0F0`, `2C0F8`, `2C104`, `2C112`, `2C124`, `2C478`, `2C49E`, `2C4B8`, `2C4CC`, `2C528`, `2C53A`, `2C582`, `2C612`, `2C636`, `2C65A`, `2C67E`, `2C6A2`, `2C6C6`, `2C6DE`, `2C70C`, `2C718`, `2C73C`, `2C752`, `2C778`, `2C7D0`, `2C810`, `2C8A0`, `2C920`, `2C940`, `2C954`, `2C9DC`, `2CA08`, `2CA3C`, `2CA74`, `2CAA8`, `2CAF2`, `2CB56`, `2CBCA`, `2CBEC`, `2CC14`, `2CC84`, `2CC9C`, `2CD02`, `2CD16`, `2CD38`, `2CD5C`, `2CD80`, `2CD8C`, `2CDB8`, `2CDEE`, `2CE1E`, `2CE32`, `2CE4A`, `2CE6E`, `2CEB0`, `2CED4`, `2CEE0`, `2CEFC`, `2CF10`, `2CF1C`, `2CF28`, `2CF34`, `2CF40`, `2CF54`, `2CF60`, `2CF6C`, `2CF7C`, `2CF8A`, `2CF9A`, `2CFBA`, `2CFDE`, `2CFF2`
- **npc_vm range** (27): `A857C` (575/747/54), `A8598` (575/747/54), `A8714` (5/0/0), `A8880` (4/0/0), `A8934`, `A8946`, `A8958`, `A89AC`, `A89BC`, `A8A56`, `A8A6E`, `A8A7E`, `A8A96`, `A8AA2`, `A8ABA`, `A8AC4`, `A8C80`, `A8C9C`, `A8CB8`, `A8CF0`, `A8D0A`, `A8D1A`, `A8D24`, `A8D2E`, `A8D7C` (575/747/54), `A8DCA`, `A8E1E`

## Open questions

- Which run would reach New Game+ (N1: none does)? A scripted New Game+ save is needed, or the batch rests on the fuzz.
- The battle runs reach few AI and actor functions (N11, N12). A scripted battle against a Mettaur, and one that lands status effects, would give in-game calls.
- Plan 06's queue ids (C3-B2..B4, C4-B2..B3) are split further here. The integrator renames them in the queue table if these batches are taken.
