# `decomp/src/modern/` Provenance Audit (Phase C-0, 2026-12-12)

Tracks which modules in `decomp/src/modern/` are **ROM-traced** (directly translated from verified `0x08xxxxxx` routines in `decomp/asm/*.s` and `docs/re/`) versus **port scaffolding** (portable game-rule drafts written from game knowledge, not yet matched to ROM code or constants).

Only **ROM-traced** modules should be hooked into the live game in Phase C-1 (`BKPT` HLE differential testing).

## Verified ROM-Traced Modules (**86 / 140**)

| Module | ROM Scope (RS / BM) | Subsystem |
|---|---|---|
| `core_actor_status_rom.c` | `0x0800AB92..0x0800C964` | `BattleActorSubHP`, `BN4_CAN_MOVE` (3 masks), `BN4_CONFUSE_STEP`, `BN4_DIRECTION`, `BN4_INVISIBLE_*`/`HIDE`/`SHOW`, `BN4_FORM_ELEMENTS` |
| `core_anim_rom.c` | `0x08002514..0x0800266C`, `0x080037FC..0x080038C0` | Palette effect slots (`0x0200A230`), screen effect (`0x0200AAC0`), overlay task (`0x020004D0`) |
| `core_area_revert_rom.c` | `0x08009870..0x08009A37` | AreaGrab column steal timers (`0x0203BF44`), inward column reversion (6→4, 1→3), 90-frame flash blink |
| `core_battle_action_rom.c` | `0x0800B950..0x0800B9B0`, `0x0800BFB6..0x0800BFD4`, `0x0800C9AC..0x0800CA60` | `BN4_SET_ACTION` (186 callers), `QueueAction7` (60), `BN4_CHIP_ATTACK_END` (65), `BN4_ATTACK_END` (61), `BN4_AI_REQUESTS_*`, `BN4_NAVI_PALETTE` (452 callers) |
| `core_battle_col_rom.c` | `0x08012DCE..0x08013054` | `BN4_BARRIER_SET`/wind strip, `Battle*StatusBits{,2}`, `WoodSoulGrassHealStep`, `PoisonAndGrassPanelStep` |
| `core_battle_coll_rom.c` | `0x0800AFBC..0x0800B0F4` | `BattleCollSetCounter` (84 callers), `ClearTimers`, `GuardTimer`, `BN4_ID_RAISE`, `CheckStunHit`, `CheckOppositeFlag` |
| `core_battle_coord_rom.c` | `0x0800AB14..0x0800AB90` | `BattleWorldToPanel`, `BattlePanelToWorld`, `ActorSyncWorldFromPanel`/`PanelFromWorld`, `SideFacingDir` (762 callers) |
| `core_battle_deck_rom.c` | `0x08007AE8..0x08007DC0` | `BattleInitDeck` (regular chip + top-15 Giga reroll), `BattleCountActorsInColRange`, `BattleCheckFleeOrPauseInput`, `BattleGetBackgroundOrMode` |
| `core_battle_field_rom.c` | `0x08009AEC..0x08009BF0`, `0x0800B230..0x0800B272`, `0x080185E0` | `BN4_PANEL_CRACK`/`BREAK`/`BREAK_FREE`, 6-slot `BN4_OBSTACLE_ADD`/`REMOVE`, `BN4_BARRIER_KINDS` |
| `core_battle_fx_rom.c` | `0x08014620..0x0801469E`, `0x0800C164` | `BattleJitterXZ` (26 callers), `BattleRelDirMask`, `BN4_PAUSED_BLINK` (10 callers), `BattleHpBugDrainStep` |
| `core_battle_hp_rom.c` | `0x0800ABBA..0x0800AC98`, `0x080CDCE4` | `BattleActorAddHP`, `BattleSumHitSlots{,HolyPanel}` (ceil-half), `BN4_HIT_TAKEN` (22 callers) |
| `core_battle_pause_rom.c` | `0x080078AC..0x08007944` | `DrawCmdQueue`, `BN4_PAUSE_BYTE` (`Set`/`Clear`/`Get`, 21 callers), `BattlePollPauseTrigger`, `BattleSidePressedStart` |
| `core_battle_queue_rom.c` | `0x08007948..0x08007F8C` | `BN4_TIME_STOP`, 2P `BattleInput` (`0x02037C40`), `BN4_SIDE_COUNT_DOWN`, `BN4_QUEUE_{HEAD,ENTER,LEAVE}` |
| `core_battle_score.c` | `code_07` battle rank / score | Busting level & rank helpers |
| `core_battle_soul.c` | `code_07` DoubleSoul table | DoubleSoul unite eligibility & flags |
| `core_battle_state_rom.c` | `0x08007A74..0x08007AE6`, `0x08007BE4..0x08007C68` | `BattleFlags` (+0x32), `BN4_STORY_BATTLE`, pre-battle meta init, `BattleGetClock`, `SideCanAppear`/`SideCanAct` (99 callers) |
| `core_battle_target_rom.c` | `0x0800F734..0x0800FC94` | `BN4_RANDOM_PANEL`, rel/abs pattern pickers, nearest-enemy-row, adj-vertical, `BN4_RANDOM_FREE_PANEL`, `BN4_ROW_PANEL_ACROSS` |
| `core_bgscroll_rom.c` | `0x08001CD8`, `0x08001D80`, `0x08001ED0..0x08001F88` | Display shadow regs (`RenderRegs`/`BlendRegs`) & all 10 `BgScroll_*` modes |
| `core_busting_rom.c` | `0x08007EEC..0x08008558`, `0x08018787` | `BattleGetModeFlags`, 2×8 `BattleStats`, multi-delete window, boss index, 3-round match, `BattleScoreBustingLevel`/`BattleCalcBustingLevel` |
| `core_camera_rom.c` | `0x08025FE0..0x08026094`, `0x080019A8..0x080019CE` | `BN4_CAMERA_SHAKE`, `BN4_SHAKE_TABLE` (RS == BM), `BN4_CAMERA_SHAKE_SET` (53 callers), `BN4_APPEAR_BITS_*` |
| `core_camera_scroll_rom.c` | `0x080260BC..0x08026142` | Camera-to-BG-scroll register writers (`All3`, `Bg01`, `Bg1Only`, `Bg0Only`; 4 pure leaves, cprep2 B3) |
| `core_chip_pack_rom.c` | `0x0801913E..0x08019538` | `ChipGive`/`ChipPackTake`/`Count`/`CountById`/`Init` (320 × 12 B) & `BN4_SP_POWER`/`BN4_DS_POWER` tiers |
| `core_chip_limit_rom.c` | `0x08008592..0x080086FC` | Battle Mega/Giga limit validator (`0x02037BD8`) & queued-chip sanitizer (`0x0184` fallback) |
| `core_custom_pick_rom.c` | `0x0801F9E0..0x0802033C` | Custom Screen chip compatibility (same-ID, same-code, `*` wildcard, `0x1B` DarkChip, kind-15 Soul), refill count, `BN4_PICK_GATE` |
| `core_custom_screen_rom.c` | `0x0801ED30..0x08020232` | Custom Screen tilemap fill, hand dealing, palette update, deck shuffle/scratch/writeback, RegChip & used-Soul bits (11 funcs, cprep2 B5) |
| `core_custom_unite_rom.c` | `0x0801EF4C..0x0801F030`, `0x0801FEE4..0x0802006C` | Custom Screen slot read/consume, deck shift, dark-pool compact, cursor scan, button state, `BN4_UNITE_CHECK` (RS/BM/VE), unite arrow anim (35 callers) |
| `core_cutscene_vm_rom.c` | `0x0802BD10..0x0802D093` | 4-thread Cutscene VM (`BN4_START_CUTSCENE`, `dat_0802C140`, 32 traced opcodes, 8 pure leaves) |
| `core_damage_rom.c` | `0x08012C94..0x080131E2` | 5×5 elemental weakness, Q4 emotion scale, Grass/Ice panel bonus, Barrier/Aura step & regen, HolyPanel halving, Lava step |
| `core_drop_rom.c` | `0x0801881D`, `0x080F5924..0x080F5F50` | `BN4_BUSTING_TABLE`, `RewardPickBustingOffset` (HP ≤ 3/8), `BN4_REWARD_ROWS` decoder, `BN4_REWARD_ROW_OF` (DS Navi drop switch) |
| `core_economy_rom.c` | `0x0802D59A..0x0802D6AA`, `0x0804BB34..0x0804BBF6` | Shadowed Zenny (cap 999,999) & BugFrag (cap 9,999) wallet ops, `ShopHasStock`, `ShopAddStockList` |
| `core_encounter_rom.c` | `0x080F5370`, `0x08018960`, `0x080189E8` | `BN4_ENCOUNTER_CHECK`, 17×8 `BN4_ENCOUNTER_CHANCE`, 22×16 `BN4_ENCOUNTER_RATES` (RS == BM) |
| `core_enemy_ai_rom.c` | `0x0800A17A..0x0800C09A`, `0x080B36E8..0x080B37F8` | Shared AI helpers (target row/col, range checks, AI request bits, side data/queue, karma tier) + Mettaur decision/wait/chase template (15 funcs, cprep2 B6) |
| `core_fade_rom.c` | `0x08005AFC..0x08005C70` | 2-channel `ScreenFade` (`0x0200A7A0`, 368 ROM callers): `Start`, `Clear`, `IsBusy`, `Stop`, `StepIn`, `StepOut` |
| `core_field_hud_rom.c` | `0x08000DC2`, `0x08009240`, `0x08009556`, `0x08014B78` | `BN4_PANEL_FIELD_STEP`, 6-channel `BN4_PANEL_ANIMATE`, RS/BM `BN4_FACE_STEP`, `SaveGameClear` |
| `core_folder_rom.c` | `0x0802EF88..0x0802F00C`, `0x08030698..0x080307D4` | Regular-chip promote/restore across 3 folders, `0xF00` pack backup/deduct, `DebugGiveAllChips`, UI entry commit |
| `core_form_rom.c` | `0x0800B924..0x0800BFC0` | `ChipIdToSoulId`, `BN4_FORM_TURNS`/`FRAMES`/`LOADOUTS`, `BN4_TURN_COUNT`, `BN4_COUNTER_WINDOW`, `BN4_ATTACK_END_CLEAR` |
| `core_hblank_rom.c` | `0x08001E7C..0x08001EC0`, `0x08002678`, `0x080060A4` | `BN4_HBLANK_DMA_SET`/stop, HBlank/VBlank/Fade callback dispatcher, `SetupCenteredWindowBox_{A,B}` |
| `core_input.c` | `code_00` joypad / memory | GBA joypad edge detection & memory helpers |
| `core_inventory.c` | `code_01`–`code_02` pack/items | Item/chip inventory add/remove/clamp |
| `core_inventory_rom.c` | `0x0802D410..0x0802D730` | 400B item bag, SubMemory (`0xA5`) SubChip caps, NCP cap 9, RegMem (`0xA2..0xA4`), HubBatch MaxHP halving, cap-99 stat |
| `core_karma_rom.c` | `0x0800F49C..0x0800F730` | `BN4_EMOTION`, `BN4_MOOD_SET`/clamps, karma-to-mood, post-battle karma update, DarkChip permanent HP drain (cap 499) |
| `core_karma_record_rom.c` | `0x0800F480` | `RomEmotionRecordArm` (`0x0203C030 + side*0x10`, adopted from N3 in cprep4) |
| `core_knockback_rom.c` | `0x0800B148..0x0800B22F` | `PanelCanPushTarget{,Strict,Air}`, `BattleResolveKnockback` (`dat_0800B218` RS == BM) |
| `core_library_rom.c` | `0x080373A8..0x080374F0`, `0x08000D28` | `GetLibraryCount{Standard,Mega,Giga,Secret,PA}`, `GetCompletionStars` (exact star bitmask `0x80..0x02`) |
| `core_map_script_vm_rom.c` | `0x0802A8D0..0x0802AFCE` | Map-Init / Continuous Script VM (`dat_0802A7D0`, 28 traced opcodes, 5 pure leaf readers, 3 dispatchers) |
| `core_math_rom.c` | `0x08000A94`, `0x08000CD6`, `0x08000CFC`, `0x080017DE`, `0x080017F8` | BCD digit count, `0xFF`/`0xFFFF` array compaction, square/circle radius tests |
| `core_mystery_data_rom.c` | `0x080ADD8C..0x080AE048` | Mystery Data 1024×2B save slots (`0x0D00..0x10FF`), GMD weighted roll, playthrough content offset (`0x44`), NG+ index advance |
| `core_navi_pal_rom.c` | `0x0800BFD6..0x0800C078` | `KarmaToPaletteIndex`, `NaviGetBasePaletteIndex` (karma + color×5), `BattleChipQueueAddr`/`BN4_AI_OF_SIDE` (72 callers) |
| `core_navi_stats_rom.c` | `0x0800D742..0x0800DB1C` | 2×64 B Navi battle stats (`0x0203BEC0`, 347 ROM callers), `BattleResetFormPassives`, FullSynchro/Undershirt step, Soul passive jump table |
| `core_navicust_rom.c` | `0x08046F68..0x0804767A` | NaviCust 5×5 grid, 4-way shape rotation, and `NaviCustCompileBugs` (all 5 MMBN4 bug rules) |
| `core_ngplus_rom.c` | `0x08000EC0..0x0800175F` | All 15 New Game+ `Backup*`/`Restore*` pairs (30 pure leaves, RS/BM `NGPLUS_POOL_SOUL_FLAG`, cprep2 B1) |
| `core_npc_vm_rom.c` | `0x080A857C..0x080A8E78` | NPC Script VM (`NpcRunScript`, `dat_080A85D0`, 44 traced opcodes, 8 pure leaves, primary + secondary dispatchers) |
| `core_number_trader_rom.c` | `0x08024FFC..0x080251D6`, `0x0804DFC8..0x0804E040` | 7,936-bit Event Flag engine (single/range/log15C0), `BN4_NUMBER_TRADER_LUT` & `NumberTraderCheckCode` |
| `core_oam_rom.c` | `0x080028C4..0x0800309C` | `SpriteObj` (`0x38` B) OAM/anim/flip/mosaic/sub-OAM APIs & 8-slot `SpriteCache` (`0x0200F720`) |
| `core_obj_hud_rom.c` | `0x080143A8..0x08014478`, `0x0801472C`, `0x08016A20` | `BN4_RESERVE_PANEL` (145 callers), `Unreserve` (169), T1/T3 sprite step (227), `BN4_HP_LOW_STEP`, RS/BM `BN4_FACE_GET` (543 callers) |
| `core_object_list.c` | `0x0800312C..0x080033D4` | Doubly-linked object list & `BN4_OBJECT_RUNNER` (`0x0800314C`, legacy host-pointer version) |
| `core_object_list_rom.c` | `0x0800312C..0x08003577` | GBA-EWRAM object list, alloc/free/spawn/unlink/runner (C2-B6) |
| `core_pa_rom.c` | `0x0801F390..0x0801F547` | `BN4_PA_CHECK`, `BN4_PA_CHECK_ROW` (`*` wildcard inference), `BN4_PA_CHECK_LISTED`, PA library event flag (`0x1800..0x181F`) |
| `core_panel_fx_rom.c` | `0x08009E38..0x08009F74` | `BN4_PANEL_BLINK_SET`, bit-`0x40` flash, `BN4_ON_FLOOR` (28 CPSR Z-flag callers), `BN4_PANEL_PATTERN`, `BN4_PANEL_COUNT` (85 callers) |
| `core_panel_grid_rom.c` | `0x08009A38..0x08009AC8`, `0x0800A3D8` | 8×5 padded panel grid `GetPtr` (105 callers), `GetFlags` (92 callers), `Write`/`Set`/`ClearFlags`, `SnapshotTypesAndOwners` |
| `core_panel_mut_rom.c` | `0x08009C4C..0x08009E36` | `PanelBreakOrCrack`, `PanelMakePoison`, `BN4_HIGHLIGHT_PANEL` (46 callers), `BN4_SET_PANEL_TYPE`, `PanelSetOwner`, `AreaArmColStealTimer` (1800f) |
| `core_panel_query_rom.c` | `0x08009E98..0x0800A2AA` | 6×3 panel bounds/mask predicates, row/col/full-grid collectors, frontmost-col & `BN4_FREE_PANELS` (397 ROM callers) |
| `core_panel_rom.c` | `0x080091BC`, `0x08009740`, `0x0800A3A8` | `BattleLoadFieldLayout`, `BN4_PANEL_FLAGS_OF`, `BN4_PANEL_STEP` (ROM-verified panel IDs `0..0xB`) |
| `core_physics_rom.c` | `0x08001760..0x08001956` | GBA BIOS `ArcTan2`/8-bit angle, Q8 `PolarToCartesian`, 4 parabolic arc solvers |
| `core_progress.c` | `0x08000C2C..0x08000C5A`, `0x08001AF8..0x08001B46`, `0x0802504C..0x080250A0` | Game time, playthrough, RNG, event flags |
| `core_projection_col.c` | `0x08003578..0x08003728` | Ortho & iso camera projection, 3D cylinder collision queue |
| `core_queues_rom.c` | `0x08000702..0x080008F4` | Deferred `SoundQueue` (`0x0200A800`, 32 slots) & `DmaQueue` (`0x0200D120`, 96 slots) |
| `core_records_rom.c` | `0x080190D0..0x0801913E`, `0x08011878` | `BN4_GET_CHIP` (142 callers, 44B), `BN4_ENEMY_RECORD` (11 callers, 12B), folder entry pack/unpack, preset folder load |
| `core_save.c` | `code_00`–`code_01` save block | Save pointer rebuild, XOR scramble, checksum |
| `core_save_gate_rom.c` | `0x08006338..0x08006642` | `ScrambleSaveImage`, RS/BM `SAVE_XOR_KEY_0..3`, `BN4_CHIP_GATE`, Zenny/BugFrag/NaviStat shadows, `CheckChipKeys` |
| `core_shop.c` | `code_02` shop stock | Shop price scaling & stock management |
| `core_side_tick_rom.c` | `0x08022D8A..0x08022F76`, `0x08014CC0` | `BN4_SIDE_RECORD` (33 callers), `BN4_PLAYER_TICK`, Plus-chip element timers, `BN4_MARKING`, `BN4_HUD_PLUS_ICON` (42 callers) |
| `core_soul_bonus_rom.c` | `0x0800C43C..0x0800C50E` | `BN4_FIND_PLAYER` (54 callers), Thunder/Metal/Aqua/Proto Soul chip bonus flags, auto-barrier & soul counter |
| `core_soul_rules_rom.c` | `0x0801FFC6`, `0x0800E194..0x0800E28A`, `0x0800D554..0x0800D634`, `0x0800D98A` | `BN4_UNITE_CHECK` leaf, Number/Guts/Wind hand chip boosts, Emotion 2× boost, Light/Dark karma gates (`470`/`480`), Synchro aura gate |
| `core_sound_rom.c` | `0x08000560..0x08000701` | `BN4_PLAY_SOUND` (872 callers), `BN4_PLAY_MUSIC`, `playmusic_again`, fade-in/out, volume, `StopAllAndClearBgm` (917 callers) |
| `core_sprite_cache_rom.c` | `0x08002A18`, `0x08002ACA`, `0x08002C54` | GBA-EWRAM 8-slot sprite cache init/lookup/clear-next-slot (C2-B6) |
| `core_sprite_loader_rom.c` | `0x08002A4A`, `0x08002AEC`, `0x08002BA6` | GBA-EWRAM sprite loaders (`LoadList`, `Preload`, `LoadEnemyTemp`) with LZ77/enemy callbacks (cprep2 B2) |
| `core_sram_save_rom.c` | `0x08048858..0x08048AC0` | `ComputeSaveChecksum`, `VerifySaveChecksum`, `WriteSaveMagic`, `VerifySaveMagic`, `SaveSystemBlock`, `LoadSystemBlock` |
| `core_status_effects_rom.c` | `0x0800AE58`, `0x08012DB2..0x08013588` | GBA-EWRAM status/ailment bitfields, `dat_08018550` timed ailments, `BN4_BARRIER_SET`, shadow timer, hit-frame reset (27 funcs, cprep2 B4) |
| `core_tilemap_rom.c` | `0x08001DE8..0x0800238C` | BG tilemap wrap writers, 4bpp 8×8 tile flip/copy, 18-slot `TileAnim` (`0x02009F50`) |
| `core_timefreeze_rom.c` | `0x08008B4C..0x0800911C` | Time-Freeze turn arbiter (`0x0203BF90`, 2×`0x50` B) & `BN4_SUPPORT_OBJECT_{BEGIN,WAIT,DONE,END}` lifecycle (52 direct callers) |
| `core_toolkit_rom.c` | `0x080060CC..0x080061AC` | `InitToolkit` (16 fixed slots), `RelocateSaveBlock` (`0x3CF0` B overlapping move), `RebuildSavePointers` (23 slots) |
| `core_tournament_rom.c` | `0x080438C4..0x080447D0` | 8-entrant bracket clear, `TournamentGetRound`, RS/BM `TournamentPickSoulPair`, `BN4_ADVANCE_ROUND`, `BN4_NEXT_OPPONENT` |
| `core_turn_transition_rom.c` | `0x08005490`, `0x08005792..0x08005828`, `0x0800B658..0x0800B7CC` | `BN4_FORM_TURN_START` (DoubleSoul/DarkSoul expiry), `HandQueueAdvance`, `CountClearPanelsAhead`, `BN4_START_BATTLE`, `BN4_OPEN_{FREE_,}BRACKET` |
| `core_util_rom.c` | `0x080003B0`, `0x08000A38..0x08000CA0` | `Joypad_Poll`, `memory_bcdConvert`, `BN4_BCD_TIME`, `FramesToHoursMinutesSeconds`, `SortByteArrayAscending`, `Shuffle*`, `WeightedRandomIndex` |
| `core_world.c` | `code_01`–`code_02` tournaments & MD | Tournament round lookup & Mystery Data slots |

## Port Scaffolding / Untraced Drafts (**54 / 140**)

Not yet traced to ROM routines; do not count as decomp coverage or hook in Phase C-1 until each function cites its ROM address and verified constants:

`core_battle_grid.c`, `core_battle_loop.c`, `core_battle_rewards.c`, `core_battle_sim.c`, `core_battle_turn.c`, `core_boss_duo_bass.c`, `core_boss_patterns.c`, `core_camera.c`, `core_chip_attacks.c`, `core_chip_attacks2.c`, `core_chip_combo.c`, `core_chip_effects.c`, `core_chip_trader.c`, `core_chips.c`, `core_counter_hit.c`, `core_custom_screen.c`, `core_cutscene_vm.c`, `core_emotion.c`, `core_enemy_ai.c`, `core_fade.c`, `core_fixed_math.c`, `core_folder.c`, `core_friendly_matches.c`, `core_key_items.c`, `core_library.c`, `core_link_battle.c`, `core_lz77.c`, `core_mail.c`, `core_map.c`, `core_map_collision.c`, `core_map_script_vm.c`, `core_navi_stats.c`, `core_navicust.c`, `core_navicust_bugs.c`, `core_net_security.c`, `core_npc_vm.c`, `core_oam_dma.c`, `core_obstacle.c`, `core_overworld_npc.c`, `core_pa_catalog.c`, `core_panel_hazards.c`, `core_pet_menu.c`, `core_projectiles.c`, `core_save_slots.c`, `core_soul_navi_ai.c`, `core_soul_navi_ai2.c`, `core_soul_passives.c`, `core_sound_mgr.c`, `core_sprite_anim.c`, `core_status_effects.c`, `core_subchips.c`, `core_text_script.c`, `core_tournament_bracket.c`, `core_virus_ai.c`.
