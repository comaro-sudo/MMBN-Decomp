# The cprep queue: Gemini's C rounds for Stage C priorities 1-7

Written 2026-12-27 by Claude. A **cprep** is one Gemini round of ROM-traced C. It produces:
- EWRAM-only C in `decomp/src/modern/*_rom.c`, with prototypes in `modern_api.h`;
- edge tests in `tests/test_modern.c`;
- names in `symbols/names.txt`;
- a `decomp/notes/handoff-gemini-to-claude-*.md`.

Both ROMs must stay byte-identical.

A Claude **hook batch** (N-number, [06-agent-batches.md](06-agent-batches.md)) then wraps that C as HLE hooks. Check mode in the PC port proves the hooks against the asm. The priorities come from [03-functional-c.md](03-functional-c.md) §C5. Each priority names the goal it unblocks.

**State at writing:**
- 421 hooks merged or in the merge gate;
- cprep1-19 done, cprep20 sent (the hand-boost bound fix);
- N12, N13 and N14 running.

The ROM has about 11,150 Thumb functions. Stage C converts only what a goal needs.

**Marks:** addresses are RS (BM is +8 in `code_03` and some later segments; each round checks). **T** marks a scope that has not been surveyed yet: the round's first task is to confirm it.

## Rules for every cprep

1. **Size:** 10-25 functions, or one closed subsystem, whichever is smaller. Rounds this size finish in one Gemini session.
2. **Order:** callees before callers (bottom-up, §C3). A function whose callee has no C goes to the next round, or its wrapper declines.
3. **C that check mode can prove:**
   - EWRAM/IWRAM/ROM reads are bounds-checked (`ew_ok`, ROM size);
   - loops get bounds that never cut a valid input (cprep19/20 lesson: an "unbounded to match the ROM" walk needs a terminator the wrapper guarantees, or a bound at the struct's real size);
   - no host pointers into game memory.
4. **Acceptance:**
   - `make modern-check`, `make modern-test`, and `make -B compare` for RS and BM, all OK;
   - each new function has at least one edge test (empty, full, out-of-range);
   - the handoff lists each function's address, its callers and callees, and which ones still lack C.
5. **Patch interactions:** the decomp stays vanilla. Where a Violet Eclipse patch changes a function (WP-D3 Duo rank, WP-D4 Duo Soul, WP-D7 Custom3, …), the handoff says so. The hook wrapper must then decline on the patched ROM, or the port must test on vanilla.
6. **Re-plan after each batch report:** N-batch surveys list "C missing" functions. Those go into the next cprep of the same priority, ahead of new scope.

## Priority 1-2: utility leaves, flags, save data (0-1 rounds)

Mostly done: `rng_flags`, `mem_bcd`, `save_lz77`, `ngplus` and `navi_stats` are hooked. No round of its own. Leaf gaps that N12-N14 report go at the front of **cprep23**.

## Priority 3: battle core (cprep21-25, 3-5 rounds)

Goal: the Duo rework, chip balance, and a touch Custom screen driving the real logic. Exit: the **C3 gate**, a corpus across Standard, Mega, Giga and PA chips and Soul unisons ([06-agent-batches.md](06-agent-batches.md), row C3-gate).

| cprep | Scope | Addresses (start points) | Feeds |
|---|---|---|---|
| **21** | **Emotions and Full Synchro:** mood and emotion get/set, Full Synchro aura and trigger, Dark emotion lock, the 2× rule caller | `0x0800F49C` (`BN4_EMOTION`), `0x0800F4DE` (`BN4_MOOD_SET`), `0x080CD276` (`BN4_SYNCHRO_AURA`), `0x0800D9C8` | N16: emotion **Done 2026-12-27** by Gemini: `548d9b4`, 14 functions |
| **22** | **Chip use and damage pipeline:** from chip use to HP loss (counter hit, element ×2, guard, invis), `BattleActorSubHP`, the damage-to-HP queue | The callers of `BattleActorSubHP` `0x0800AB92` (which, like `0x08007F6A`, already has C): `0x0800C194`, `0x08013A48` `BattleMegaManApplyHit`, the siblings `0x08014058`/`0x0801416C`/`0x0801427A`, `0x080E53D0`, and their leaves; the runners wait for 24. Handoff written 2026-12-27 | N15: chip use and damage **Done 2026-12-27** by Gemini: `e3cde4d`, 13 functions; follow-ups went to cprep23 (`b4f0e8f`) |
| **23** | **N12-N14 gaps:** the "C missing" lists in their reports (AI helpers, status and Custom screen callers, Soul passives, Karma/PA leaves, `BN4_CHIP_ATTACK` callees, `BN4_CHIP_POWER`), plus any priority 1-2 leaf gaps. **Carried from cprep22 (`e3cde4d`, accepted):** fix `RomBattleHpBugDrainStep` (`0x0800C164`) to count the timer in 32 bits as the asm does (`0xFF` + 1 = `0x100`, so it drains; the C wraps to 0); the deferred `0x08010C38` (3 callees without C) and `BattleMegaManApplyHit` `0x08013A48` (11)  **From N14 (`74e3abd`, C vs asm, verified by Claude for 1):** (1) the chip-key XOR is swapped: RS uses `0x64`, BM `0x47` (`include/macros.inc`), but `RomGbaWriteChipKey` (`core_pa_rom.c`) and `RomGbaPickGateCheck`/`RomGbaPickGateCheckIcon` (`core_custom_pick_rom.c`) use `isBlueMoon ? 0x64 : 0x47`, and their comments say the same; no hook on main uses them yet; (2) `RomStatusNormalizeHitPower` `0x08012860` tests bits 14/13, the asm 15/14; (3) `RomGbaChipAttackResolve`: the hand is at `0x02035CB0 + side*0x50`, and the encounter flags are read from ROM, not EWRAM; (4) `RomGbaRecalcMaxHp` truncates to u16 before the compare, the asm compares 32 bits (matters with StatMAX's +400) **Done:** `74de722` (2026-12-27, accepted): A1-A6 fixed with regression tests (Claude checked A1 against `macros.inc` and A3 against the asm's carry tests); A4 adds `RomGbaChipAttackResolveEx` with a ROM read; Part B 12 callees plus `0x08010C38`, `BattleMegaManApplyHit` and `BN4_NAVI_PRESTEP`. The N12/N13 lists go to 25. **Port follow-up (Claude):** drop N14's declines for A1-A5 once cprep23 is merged. | from the three reports and cprep22's handoff | the N12-N14 follow-up batch |
| **24** | **Object and player runners:** the per-frame state runner that battle actors share, the player tick, the Navi runner and prestep (**not** Duo's) | `0x08022E3C` (`BN4_PLAYER_TICK`), `0x08013DB4` (`BN4_NAVI_RUNNER`), `0x080135A8` (`BN4_NAVI_PRESTEP`), `BN4_STATE_RUNNER` (T) | N17: runners (also needed by priority 4). **Done:** `eee2a73` (2026-12-27, accepted): 11 callees plus `BN4_STATE_RUNNER`, `BN4_NAVI_RUNNER`, `BN4_ACTOR_RUN` (state handler as a callback); `BN4_PLAYER_TICK`'s C checked. **Deferred to 23:** `BN4_NAVI_PRESTEP` `0x080135A8` (`0x0800B0F6`, `0x080129FC`, `0x080132E6` pull in more code without C) |
| **25** | **Reserve: what the C3 gate finds** (functions the new corpus reaches that have no C), **plus the N12/N13 lists.** **From N12 (`c318861`, C vs asm, `core_enemy_ai_rom.c`):** (1) `RomGbaPanelReserve`/`Unreserve` use `0x02037A10 + (row-1)*0xA8 + (col-1)*0x1C`; the asm uses `0x0203AC70 + (row*8+col)*0x20`, reserver at `+0x14` (`core_obj_hud_rom.c` has it right); (2) `RomGbaActorSnapPosToPanel`: x = `(col*40-20)<<16`, y = `(row*24+54)<<16`; the asm has x = `(col*40-140)<<16`, y = `(row*24-20)<<16`, sign-extended; (3) `RomEnemyMettaurPanelFlags` masks the side with 1, the asm reads past the two mask pairs; (4) `RomBattleCurrentQueuedChip` returns `0xFFFF` past the queue, the asm reads on; (5) `RomAiTargetRowOrSelf` returns its own row for a non-EWRAM target, the asm reads it. Then `RomEnemyMettaurMoveCase0`/`Case1`/`MoveStep` can be used by the port (they call (1)/(2)). **From N13 (`claude/n13` `c12fbee`):** (6) `RomGbaPickGateCheckIcon` refuses a chip over the Mega/Giga limit, the asm passes it (`cmp r0, r0`); check against cprep23's version; (7) `RomStatusPanelBitClear` returns 1/0, the asm leaves the old word in r0; (8) `RomStatusApplyPanelShape`, mask path: the asm calls `0x08009ADC` with r0 = row and r1 = the caller's r8, not (col, row), and returns with r8 = the collision record; (9) `RomGbaIwramBgCopyTilemap1`/`BgFillRect` accept only EWRAM, the shadow map is in IWRAM (`[sl+0x28] = 0x03000000`); N13 wrote IWRAM C in `core_tilemap_iwram_rom.c`, so check it and retire or redirect the old ones. **C missing (N13):** `PlaySoundEffect` `0x08000560` (a callback is fine), `OpenCustomDialogue` `0x0804E3B4`, the status VFX callbacks, the shuffle path from `0x08020350`; `0x0801E96C` still blocked. | from the C3 gate report | C3 gate rerun **Done 2026-12-27:** `36e2789` (accepted): A1-A9 fixed (new `*Ex` for A3-A5, A7, A8; A9 marks the EWRAM tilemap pair superseded by N13's IWRAM C); `RomCustomHidePreview` `0x080205B8`; surveys of `OpenCustomDialogue`, the shuffle path and `0x0801E96C`'s 10 callees in its handoff. Claude checked A2 (`0x0800AB3E` sign-extends) and A6 (`pop {r0}` returns the pushed r6; Z = 1). The C3-gate part stays open |

## Priority 4: enemy and Navi AI, Duo first (cprep26-33, 5-10 rounds)

Goal: WP-B8 and boss changes beyond data tweaks, starting with the Duo rework. **Prerequisite:** cprep24 (runners). `core_boss_duo_bass.c`, `core_virus_ai.c`, `core_enemy_ai.c` and `core_soul_navi_ai*.c` are behavioural C. These rounds replace them with ROM-traced `*_rom.c`, and the behavioural files stay as references.

| cprep | Scope | Addresses (start points) | Feeds |
|---|---|---|---|
| **26** | **AI framework:** the AI data block layout (`0x02035B20`), AI of side, AI requests, AI take; the generic Navi states 0-5 | `0x0800BFF4`, `0x0800BFC0`, `0x0800C09A`, `0x08010D31..0x08010FAF` (`BN4_NAVI_GENERIC_0..5`) | N18: AI framework **Done 2026-12-27** by Gemini ahead of the handoffs: `fba6680` (5 AI/cleanup leaves, Generic Navi states 0-5, DuoDeletionState); Claude spot-checked the stack (78 new names all on real asm labels; `0x080C0E46` matches) |
| **27** | **Duo 1, frame and movement:** Duo's prestep, his state table and the decision and move states | `0x0801374A` (`BN4_NAVI_PRESTEP_DUO`), `dat_080C04F8` (RS `0x080C0500` / BM `0x080C050C` is entry 2) and its other entries | N19: Duo **Done 2026-12-27** by Gemini ahead of the handoffs: `cbff507` (15 Duo frame, decision and move functions); Claude spot-checked the stack (78 new names all on real asm labels; `0x080C0E46` matches) |
| **28** | **Duo 2, attacks:** Meteor Knuckle (target lock, panel crack), the laser, the hand attacks, and the objects they spawn | from cprep27's state table (T) | N19 **Done 2026-12-27** by Gemini ahead of the handoffs: `c4adbb1` (20 Duo attack dispatchers, panel highlighters, waiters, recoil; BM = RS + 0x0C); Claude spot-checked the stack (78 new names all on real asm labels; `0x080C0E46` matches) |
| **29** | **Duo 3, forms and deletion:** V1, α, β and Ω stats and the attack choice per form; the deletion state | `0x08010DF8` (`DuoDeletionState`; **WP-D2 hooks its table entry**), the stat tables (T) | N20: Duo forms. The WP-D3/D4 interactions are listed **Done 2026-12-27** by Gemini: `aad68c2` (24: pattern shuffle with the unaligned-`ldr` quirk, spawners, all attack sub-states, 5 spawned-object helpers). **The forms differ in data and code:** `BN4_ENEMY_STATS` `0x08011888` (12 B per enemy, RS == BM) gives V1/α/β/Ω (`0xE0`-`0xE3`) HP 2000/2500/3000/3500, tier byte `+5` 0-3, base attack `+10` 50/100/150/200 (Claude read both ROMs); the code branches on the tier (`[actor+4]`) in the pattern shuffle (`dat_080C0720`) and in Meteor Knuckle for Ω. The 7 attack objects (`0x080CD7E2`, `0x080D941C`, `0x080D9C20`, `0x080D9E9A`, `0x080DA3D2`, `0x080DA83E`, `0x080DAA6C`) are left for a later round |
| **30** | **Virus framework:** virus appear engine, summoned appear, enemy record and stats, battle spawn | `0x0800FE14..0x0800FED6`, `0x0801002A`, `0x08011878`, `0x08011888`, `0x080067B4` (`BattleSpawnEnemy`), `0x080F00F4` (`BN4_SPAWN_ENEMY`) | N21: virus framework **Done 2026-12-27** by Gemini: `27de4d0` (14: appear engines, summoned appear, enemy record, `BattleSpawnEnemy`, `BN4_SPAWN_ENEMY`) |
| **31** | **Virus families, group 1:** the most-met families after Mettaur (N12): pick 4-6 by encounter tables | survey first (T) | N22 **Done 2026-12-27** by Gemini: `f3e6db7`, `core_virus_ai_rom.c`, 28 functions (`BN4_VIRUS_PRESENT`, Billy, Shrimpy). Ranking by weighted encounters: Billy 6,272, Shrimpy 3,440, Spikey 3,240, Lark 3,104, Melody 2,440, VolGear 2,376; Spikey to VolGear are left for a 31b round. Claude review: Billy's per-level tables (`dat_080B9954` all `0x1E`, `dat_080B9960` 15/30/60/100/150/200, `dat_080B996C`) match the C for levels 0-5. For level 6 or more the asm reads past the tables and the C clamps instead; real enemies only use levels 0-5, so this is noted, not a fix. |
| **32** | **Soul Navi bosses, group 1:** GutsMan, plus two of the Soul Navis whose battles the corpus already reaches | `0x080B7458` (`BN4_GUTSMAN_STATES`), others (T) | N23 **Done 2026-12-27** by Gemini: `9cb6d1e`, `core_navi_boss_rom.c`, 27 functions: GutsMan, FireMan, AquaMan (type routines, state tables, decision states, per-level tables). **32b done 2026-12-27** (`855a75c`, `core_navi_boss_attacks_rom.c`, 29 functions): all 13 executors, 11 spawners, 5 helpers; `0x080EDD2E` is the shared `Navi_MoveChipEnd`; SP+ (WP-D3) reaches every one. |
| **31b** | **Virus families, group 2:** Spikey, "Lark", Billy's selector `0x080B960A` | cprep31's ranking | N22 **Done 2026-12-27** (`88771d4`, 22 functions). **Correction (Gemini, 31c):** the family at `0x080BA7F4` (type `0x18`, ids `0x25..0x2A`) is **Boomer**, not Lark (its attack spawns `BN4_BOOMER_SPAWN`); its `Lark_*` names and `RomGbaLark*` functions need renaming. Lark is `0x080BE34C` |
| **31c** | **Melody, VolGear** and the shared `BN4_METTAUR_HELD_OTHER` `0x080B3C1A` (Mettaur, VolGear, Dharma) and `0x080B6568` | 31b's leftovers | N22 **Done 2026-12-27** (`8ecac4d`, 25 functions), plus the full virus ranking from rank 8 to 21 (its handoff) |
| **31d** | **Next virus families** from 31c's ranking (rank 8 down, Lark first), plus the Boomer rename | 31c's ranking | N22 **Done 2026-12-27** (`10f754a`): Boomer rename of 31b's `0x080BA7F4` (`RomGbaLark*` → `RomGbaBoomer*`), plus the real Lark (`0x080BE34C`, 8 functions) and Walla (`0x080BE888`, 6). Gaia is deferred to a 31e. **31e done 2026-12-28** (`7b51328`): Gaia (T1 `0x1B`, not `0x17`), Kilby, Weather, 22 functions in `core_virus_ai_rom.c`; ranks 13-21 left for a 31f. **31f done 2026-12-28** (`97313ca`): MagTect (T1 `0x26`), Elemperor (`0x2E`), CirKill (`0x20`, `0x080BD094`), 24 functions; Spidy and ranks 17-21 left for a 31g |
| **33** | **The other boss Navis:** a survey of all of them split into rounds 33a, 33b, ..., then 33a (Roll, WindMan, ThunderMan suggested); Bass and the SP+ bosses last | `BN4_T1_TYPES` `0x08003A24` | N24+ **33 done 2026-12-27** (`97a004b`): survey of all 23 Navi types, split 33a-33j; 33a Roll, WindMan, ThunderMan (36 functions). **33b done** (`1c2ba10`): SearchMan, ProtoMan, NumberMan (30), shared `0x080EE752`; NumberMan's dice use only the primary RNG. **Next: 33c** MetalMan, JunkMan, WoodMan (finishes the 12 Soul Navis), then 33d-33j (tournament Navis, ShadeMan/LaserMan, Bass, generic Navis). **33c done** (`2dab64c`, 32 functions): MetalMan, JunkMan, WoodMan; **all 12 Soul Navis are in C**. JunkMan's `0x080C94AE` is his junk-cube spawner and does not read the JunkSoul list. **33d done** (`4ee825e`): TopMan (12) and SparkMan (10) in `core_navi_boss3_rom.c`. **33e-33h done 2026-12-28:** 33e BurnerMan, ColdMan (`e1426f9`, 22, `core_navi_boss4_rom.c`); 33f KendoMan, VideoMan (`e0705a8`, 28, `boss5`; VideoMan does not write the display shadow); 33g ShadeMan, LaserMan (`c1c1fb3`, 28, `boss6`; only LaserMan heals, via `0x0800ABBA`); 33h Bass V1, Ω, XX (`42f7e8a`, 21, `core_navi_bass_rom.c`). **33i, 33j done 2026-12-28:** 33i HealNavi 1, NormalNavi, HealNavi 2 (`a8e9379`, 27, `core_navi_generic_rom.c`; the two HealNavis are separate AIs); 33j NavShado, NavBlack (`dce5edd`, 17, `core_navi_dark_rom.c`). **The boss Navi series 33a-33j is complete.** |

## Priority 5: field camera and scrolling for 16:9 (cprep34-38, 3-6 rounds)

Goal: widescreen overworld (3DS 400 px, Wii U, PC). Battle stays 4:3 ([../06-phase4-native-ports.md](../06-phase4-native-ports.md); risk R7 in [../08-risks.md](../08-risks.md)). Already hooked:
- the BG scroll callbacks `0x08001ED0..0x08001F88`;
- the tile row and column writers `0x08001E34`/`0x08001E58`;
- `WorldToScreen_Ortho`/`_Iso` (`0x08003578`/`0x080035E0`);
- camera shake.

The field camera itself is not named yet, so **cprep34 starts with RE.**

| cprep | Scope | Addresses (start points) | Feeds |
|---|---|---|---|
| **34** | **Field camera follow (RE + C):** player position → camera position, map bounds and clamps. Find the writers of the BG HOFS/VOFS shadow registers and the callers of `WorldToScreen_*`. Name everything | callers of `0x08003578`/`0x080035E0` (T) | N24: field camera **Done 2026-12-27** by Gemini ahead of the handoffs: `285e639` (15 field camera follow, bounds, projection, BG-delta functions); Claude spot-checked the stack (78 new names all on real asm labels; `0x080C0E46` matches) |
| **35** | **Map tile streaming:** what calls the row and column writers as the camera moves, the metatile decode, and how many columns load past the 240 px edge | callers of `0x08001E34`/`0x08001E58` (T) | N25: streaming (the widescreen loads more columns here) **Done 2026-12-27** by Gemini ahead of the handoffs: `2982ed2` (11 map tile streaming and shadow tilemap writers; the 16:9 streaming offsets in its handoff); Claude spot-checked the stack (78 new names all on real asm labels; `0x080C0E46` matches) |
| **36** | **Object and NPC culling:** on-screen tests that assume 240 px (sprite cull, NPC spawn distance) | the `0xF0`/`240` constants near the object list and NPC VM (T) | N26: culling **Done 2026-12-27** by Gemini: `2a17138` (17: the IWRAM projection and cull routine `0x03005DC0`, copied from ROM `0x08212CC0`; menu-sprite cull `0x080540BC`; the bounds are X in `[-0x40, 0x131)`, Y in `[-0x20, 0xC1)`, Claude checked the menu one against the asm) |
| **37** | **Camera locks and scripted cameras:** map-script camera ops, the cutscene camera sub-VM (cprep9), and locks at map edges | `map_script` and `cutscene` areas (T) | N27: camera scripts **Done 2026-12-27** by Gemini: `6765835`, 8 functions plus 3 cam sub-VM opcodes folded in (`0x20`, `0x24`, `0x2C`; `0x18`, `0x28`, `0x38`, `0x3C` still external; **37b**, handoff written 2026-12-27: port `0x28` with a bus read of the fade table, decide the other three), and the table of direct camera setters with their 240×160 constants (its handoff) for `plan/widescreen-field.md` (S7) |
| **38** | **Reserve: per-map fixes** that widescreen testing finds | (T) | the widescreen port work (Claude, `ports/`). **Handoff written 2026-12-27** as a survey ahead of testing: what a 384×216 / 400×224 view reveals, per map (`decomp/notes/widescreen-reveal.md`), plus S7's two corrections to cprep34/36 |

## Priority 6: link cable for netplay (cprep39-43, about 5 rounds)

**When this is needed:**
- **The planned netplay works without these rounds.** [../pc-extras.md](../pc-extras.md) E-3 works at the emulator level: two mGBA cores with the SIO port linked (E-3a), lockstep over UDP through `mmbn-net` (E-3b), then rollback with mGBA save states (E-3c).
- **The rounds start in two cases:**
  - E-3c's measurement shows that a save state per frame is too slow on the ThinkPad (ARM64), so rollback has to snapshot only the game's battle state, which needs the C below;
  - the optional no-interpreter build (gate G-C, [03-functional-c.md](03-functional-c.md) §C6) is started.
- **Until then the rounds wait.** E-3 comes after v1.0.0 (owner, 2026-12-13).

The SIO code is not named yet, so **cprep39 starts with RE.**

| cprep | Scope | Addresses (start points) | Feeds |
|---|---|---|---|
| **39** | **SIO driver (RE + C):** the serial interrupt handler in the IRQ table, the writers of the SIO registers (`0x04000120..0x0400012A`), the mode (multiplay or normal 32-bit), and the transfer buffers in EWRAM. Name everything | `gIntrTableTemplate` (`0x0800022C`), `SetHBlankAndVBlankCallbacks` (`0x08001E7C`); find the SIO register writers (T) | N28: SIO leaves **Done 2026-12-27** by Gemini: `e516667`, `core_sio_rom.c`, 19 functions. It is Nintendo's AGB SDK `MultiSio` library (26 functions `0x08110C08..0x08111864`, BM = RS + 0x14); IO behind `RomGbaSioIoCbs`; `decomp/notes/sio-driver.md`. **Deferred to cprep40:** 7 larger routines (send/recv copy, VBlank sync kick, the SIO IRQ body, sync handshake, packet send/recv) |
| **40** | **Link protocol:** the comm state machine (connect, handshake, sync, timeout, disconnect) and the packet format | from cprep39 (T) | N29: link protocol **Done 2026-12-27** by Gemini: `b8012e5`, 25 functions: the last 7 `MultiSio` routines (26/26) and 18 game comm routines in `core_comm_rom.c`. The game uses `MultiSio_Main` `0x08110D80` with 16 B packets (send ring `0x0200F760`, recv `0x02009F10`, mirror `0x0200A340`): the PC netplay cut is `MultiSio_Main`. `sio-driver.md` §5. **41 and 42: handoffs written**, both from `b8012e5` |
| **41** | **NetBattle sync:** the per-frame input exchange, the RNG seed sync, the battle-stat pack and unpack | `0x08008708` (`BattleSync_PackLocalStats`), `0x080087A8` (`BattleSync_UnpackToBattleStats`; both cprep18, RS == BM), the input exchange (T) | N30; a game-level rollback snapshot list. **Done 2026-12-27** by Gemini: `845a5b4`, `core_netbattle_rom.c`, 15 functions; symmetric lockstep, primary RNG synced at battle start |
| **42** | **Trading and the Waiting Room:** chip and Navi trades, the received-Navi path | `0x0803F15C..0x0803FA90` (`WaitingRoom*`), `BN4_TRADED_NAVIS` (`0x02006F40`). **WP-B6 patches `WaitingRoomReceiveTradedNavi`** (slot bounds guard): the wrapper declines on the patched ROM | N31 **Done 2026-12-27** by Gemini: `add8aad` |
| **43** | **Reserve: determinism audit.** Every piece of battle state a rollback must restore (RAM blocks outside the battle structs, timers, the RNG), listed with its address and size | from cprep41 (T) | E-3c design. **Done 2026-12-27** by Gemini: `db6f8d1`, `decomp/notes/battle-determinism.md` (~18.5 KB rollback footprint; the secondary RNG `0x020015D4` is local to each console's Custom Screen, only the picks are synced; the tertiary RNG has no battle callers; `SAVE_XOR_KEY_1` is not read in battle) |

## Priority 7: rendering setup for 3DS stereo (cprep44-47, about 3-4 rounds)

**When this is needed:**
- **A basic stereo works without these rounds.** [../06-phase4-native-ports.md](../06-phase4-native-ports.md) asks for a per-layer depth (−2.0 / −0.5 / 0 / +1.0, scaled by the 3D slider). The 3DS port can read the depth per frame from the BG and OBJ registers the game writes (DISPCNT, BGxCNT priorities), with no game C.
- **The rounds give per-scene control.** The plan notes that "layers differ per scene": which BG is the floor, the walls or an overlay changes by map and by menu. Tuning depth per scene needs those setup routines named and in C.
- **They start with the 3DS port work** (Phase 4, after NDS shares the platform layer).

| cprep | Scope | Addresses (start points) | Feeds |
|---|---|---|---|
| **44** | **Register shadows and commit (RE + C):** the shadow block for DISPCNT, BGxCNT, blend and window, the commit each frame, the blend clears, the HBlank and VBlank callbacks | `Render_CommitRegisters` (`0x08001CD8`), `ClearBlendRegs` (`0x08001D80`), `SetHBlankAndVBlankCallbacks` (`0x08001E7C`), `IwramBgCopyTilemap1/2` (`0x08001DFC`/`0x08001E06`) | N32: render setup **Done 2026-12-27** by Gemini: `070ce15`, `core_render_regs_rom.c`, 18 functions; one shadow block (`0x0200B150`/`0x02010BC0`/`0x0200A220`), no dirty flags; HBlank effects in only 4 scenes; `decomp/notes/display-registers.md`. **`ClearBlendRegs` `0x08001D80` is already hooked** (`camera_bg.c`): N32 must not hook it again |
| **45** | **Per-scene layer setup:** the BG setup at map init (which BG holds what), the battle BG (`BN4_BATTLE_BG_SCROLL`, `0x08085488`), and the menu and PET screens | the map-init path (`BN4_MAP_LEAVE` `0x08005040` and its sibling init, T), battle init (T) | N33; a per-scene layer table. **Done 2026-12-27** by Gemini: `2fb4801`, `core_scene_bg_rom.c`, 10 functions; the table is §6 of `decomp/notes/display-registers.md` |
| **46** | **OBJ depth cues:** OAM priority bits, semi-transparency and blend per sprite, windows and mosaic where they change what is in front | `SpriteObj_SetBlendMode` (`0x08002CEA`), `SpriteObj_SetSemiTransparent` (`0x08002D22`), the OAM queue (`0x080078A8`) | N34 **Done 2026-12-27** by Gemini: `8417d43`, `core_sprite_depth_rom.c`, 6 functions (`OamQueue_Push`/`Reset` `0x080078A8`/`0x080078CC`, the IWRAM cull), `decomp/notes/sprite-depth.md` |
| **47** | **Reserve: per-scene depth data** for the 3DS port: a table of scene → layer roles, built from cprep45's routines | (T) | the 3DS port (Claude, `ports/`). **Done 2026-12-28** by Gemini: `3387282`, `core_scene_depth_rom.c` (`RomGbaSceneDepthClassify`), `display-registers.md` §6 fixed and §7 added. **47b done 2026-12-28** by Gemini (`262f39c`): battle BG2 panels and BG3 Custom Screen, overworld BG1 floor and BG2 foreground, OBJ depths `{0,1,2,2}` (overworld) and `{0,1,2,3}` (battle); [stereo-depth.md](../../docs/tests/stereo-depth.md) |
| **48** | **EWRAM forms of map-script ops 04/06/1E/1F/20/21** (any count, any flag byte in EWRAM), for the HLE relax leftovers | `0x0802A942`, `0x0802A99E`, `0x0802ACF8`..`0x0802AD54` (`code_02`) | the map-script hooks, [hle-relax.md](../../docs/tests/hle-relax.md). **Done 2026-12-28** by Gemini (`40b0331`); the hooks use it (relax 2) |
| **49** | **Fix `RomGbaBattleCheckSoulUniteReq`** (reads the AI record, the asm `[[actor+0x58]+0x44]`) and sweep cprep22-24 for the same mistake | `0x0800B8B0`, `0x0800BFD0` | N15 part 2, [hle-n15.md](../../docs/tests/hle-n15.md). **Done 2026-12-28** by Gemini (`32bc62e`), with two more functions with the same mistake (`0x08010C38`, `0x08013A48`); the hook uses it (N15 part 2) |
| **31g** | **Viruses:** the T1 `0x07`, `0x15`, `0x21` families (Spidy among them) | 31f's table | N22. **Done 2026-12-28** by Gemini (`4e24cd4`): Moloko `0x07`, Dharma `0x15`, Trumpy `0x21` |
| **31h** | **Viruses:** the T1 `0x27`, `0x28`, `0x39` families, new `core_virus_ai2_rom.c`; closes the virus list | 31f's table | N22. **Done 2026-12-28** by Gemini (`d4188d9`): Spidy `0x27`, BomBoy `0x28`, WindBox `0x39`; every virus family now has C |
| **51** | **UBSan:** the negative left shifts in `core_camera_rom.c`, `core_battle_fx_rom.c`, `core_navi_boss2_rom.c` | the sanitizer run | the 3DS/Wii U compilers. **Done 2026-12-28** by Gemini (`4e607d3`); the sweep lists two more files (`core_cutscene_vm_rom.c`, `core_physics_rom.c`) |
| **52** | **Two C bugs from N15 part 2:** `RomTimeFreezeSlotGet`'s 12-byte struct (the asm's stride is `0x50`; EWRAM forms for the time-freeze functions), and `RomGbaBattleCheckIcePanelSlide`'s panel base (`0x0203AD90`, `GetPanelPtr` uses `0x0203AC70`), plus sweeps | `0x080090FE`, `0x0801335A`, `0x0800A3D8` | N15 part 3. **Done 2026-12-28** by Gemini (`3ad4011`): 12 time-freeze functions in EWRAM form, the panel base fixed in 4 functions; the hooks use it (N15 part 3) |
| **53** | **`RomGbaBattleCheckDarkHoleCleanse`'s panel base** (`0x0203AD90`, the asm's `GetPanelPtr` uses `0x0203AC70`), found by 52's sweep; **part B:** a callback form of `RomGbaBattleStepAngerMode` | `0x08013318`, `0x0800A3D8`, `0x0800C560` | N15. Handoff 2026-12-28 **Done 2026-12-28** by Gemini: `574b8e0`; merged in `claude/merge8` (`87f6050`); 53B hooked (N15 part 4); DarkHoleCleanse's last step still differs: cprep61 |
| **54** | **Callback forms** of `RomGbaBattleSideBugDrainStep` and `RomGbaBattleActorTimeStopJitterStep` (every `bl` through a pointer, in asm order), so their hooks can run the callees through their own hooks | `0x0800C194`, `0x080117FC` | N15. Handoff 2026-12-28 **Done 2026-12-28** by Gemini: `851c3e5`; merged (`87f6050`); both hooked (N15 part 4) |
| **55** | **Wire every cutscene opcode** into `RomCutsceneStepFrame` (70 of 103 have C but aren't dispatched); unhooked callees through callbacks; the file's UBSan shifts | `0x0802CFF2`, `BN4_CUTSCENE_COMMANDS` `0x0802C140` | the frame-stepper hook (relax leftover). Handoff 2026-12-28 **Done 2026-12-28** by Gemini: `5a1d469`; merged (`87f6050`); the stepper hook is still to do |
| **56** | **The last UBSan shift** from 51's sweep, `core_physics_rom.c:288` | — | the 3DS/Wii U compilers. Handoff 2026-12-28 **Done 2026-12-28** by Gemini: `176b174`; merged (`87f6050`) |
| **57** | **The object spawn layer:** the seven spawn wrappers around `BN4_SPAWN_COMMON`, the kind-5 pool, `Object_SpawnList`, `Object_DeleteKindsByMask`, `TileAnim_StartList`, `BN4_SPAWN_EFFECT` | `0x080032B8`–`0x08003360`, `0x08004460`, `0x0800449A`, `0x080034E4`, `0x08003516`, `0x08002500`, `0x080E18EE`, `0x080E9988` | the most-called unhooked callees (~800 `bl` sites). Handoff 2026-12-28 **Done 2026-12-28** by Gemini: `1415c5a`; merged in `claude/merge9` (`7b7109e`); kind-5 spawn and both effect spawners hooked (N15 part 5); the spawn wrappers were already hooked |
| **58** | **Scene-change requests** between `BN4_START_BATTLE` and `BN4_OPEN_BRACKET` (14 functions, incl. `warp`), `BN4_STORY_BATTLE`, `MapSpawnNPCs`, the key-flag walk | `0x080054EE`–`0x08005774`, `0x08007BEC`, `0x0802A3D2`, `0x0802A4C8` | cutscene and map-script op hooks. Handoff 2026-12-28 **Done 2026-12-28** by Gemini: `00380d8`; merged (`7b7109e`); the 6 leaves hooked (N15 part 5), the composites wait on fade/sound/flag hooks |
| **59** | **`OpenCustomDialogue`** and its two missing callees | `0x0804E3B4`, `0x0804E660`, `0x0805393C` | 65 callers; the Custom screen's dialogue callback. Handoff 2026-12-28 **Done 2026-12-28** by Gemini: `987a5a9`; merged (`7b7109e`); `0x0804E660` hooked, `OpenCustomDialogue` waits on DMA/copy hooks |
| **60** | **`BN4_START_TOURNAMENT`** and five missing callees (entrant check, fill, two pools, the draw, Free Tournament setup) | `0x08043FA0`, `0x08043EEC`, `0x08044058`, `0x0804422C`, `0x0804428C`, `0x080442EC`, `0x080448C0` | the tournament flow. Handoff 2026-12-28 **Done 2026-12-28** by Gemini: `1e4ff97`; merged (`7b7109e`); not hooked yet |
| **61** | **`BattleCheckDarkHoleCleanse`'s last step:** the C stores the type itself; the asm calls `SetPanelType` (type-0 check, `+0x12 = 0xBE`, `PanelUpdateFlags`). Fix it, and add a callback form | `0x08013318`, `0x08009DC4` | the last N15 hook. Handoff 2026-12-28 |
| **62** | **Fill/copy leaves, `ObjectKind2_Spawn`, NPC spawn list, overlay reset:** C and callback forms | `0x0800090C`–`0x080009C4`, `0x08004224`, `0x08003856`, `0x08026748`, `0x08026774`, `0x0802A410`, `0x0802A438` | NpcSpawnList, MapSpawnNPCs, scene teardowns, OpenCustomDialogue, tournament fills. Handoff 2026-12-28 |
| **63** | **Cutscene and map-script callee leaves**, and the preset-folder loader chain | `0x080A6E28`–`0x080A6FF4`, `0x080276F2`, `0x0802BCCC`, `0x0802D508`, `0x080430AC`, `0x080192BC` | cutscene op hooks, then the frame stepper. Handoff 2026-12-28 |
| **64** | **Save-stats rebuild `0x08035130`** and its callees, callback forms | `0x08035130`, `0x08036CC0`, `0x08041E50`–`0x08041E6A`, `0x08042A58`, `0x08042A94`, `0x08041974` | scene requests (all three teardowns), ops 61–63. Handoff 2026-12-28 |
| **65** | **Mod Card effect handlers** and a dispatcher per table | `dat_08041E8C`, `dat_08042B18` | the indirect calls under 64. Handoff 2026-12-28 |
| **66** | **Scene-teardown leaves and `BN4_START_BATTLE`** in callback form | `0x08048AE4`, `0x0802D094`, `0x0802D76C`, `0x08000284`, `0x08001E94`, `0x08002028`, `0x08002554`, `0x0800264E`, `0x08001CB4`, `0x08005490` | scene teardowns, `warp`, start-battle. Handoff 2026-12-28 |
| **67** | **Music and screen-effect / overlay composites** | `0x08000568`, `0x080005B0`, `0x080005DA`, `0x080005F2`, `0x08002614`, `0x08002630`, `0x08003808`, `0x08003834` | cutscene and map-script music/effect ops. Handoff 2026-12-28 |
| **68** | **TileAnim start, stop, update and the six handlers** | `0x08002048`, `0x08002098`, `0x080020C0`, `0x08002168`–`0x080024E4`, `0x08002524` | `TileAnim_Start` / `StartList`. Handoff 2026-12-28 |
| **69** | **NaviCust bug compile and its passes** | `0x08047344`–`0x08047644`, `0x08047006`, `0x08046F68`, `0x080476EC`, `0x08042F60` | the save-stats rebuild `0x08035130`. Handoff 2026-12-28 |
| **70** | **Tournament callees in callback form** | `0x08044058`, `0x080442EC`, `0x080448C0`, `0x08043FE4`, `0x08044640`, `0x08044744`, `0x080057C8` | the tournament flow. Handoff 2026-12-28 |
| **71** | **Chip and item gates, folder unpack, inventory add/get** | `0x080063C8`, `0x08006380`, `0x08006394`, `0x080063E8`, `0x08019130`, `0x08019214`, `0x0801922C`, `0x0802D42C`, `0x0802D4A8`, `0x0802D570` | inventory and chip-pack ops. Handoff 2026-12-28 |
| **72** | **Small cutscene-op callees** | `0x08043190`–`0x080431B4`, `0x0802BDE8`, `0x0802BDFA`, `0x08025FCA`, `0x0804E558`, `0x08053908`, `0x080A6D7C`, `0x0802519C` | cutscene op hooks, then the frame stepper. Handoff 2026-12-28 |
| **73** | **Sprite-object API**, plus kind-0/2 delete callback forms | `0x080027B8`–`0x0800307C`, `0x08025CA4`, `0x08025CD6`, `0x0800390E`, `0x0800427A` | high-traffic sprite hooks. Handoff 2026-12-28 |
| **74** | **Collision work area and battle-object leaves** | `0x08012496`, `0x080129AC`, `0x080129FC`, `0x08012A98`, `0x08013058`, `0x08012F44`, `0x08009E8C`, `0x0800C208`, `0x080A9038` and 13 more | battle hooks. Handoff 2026-12-28 |
| **75** | **Map-script and cutscene wait / condition ops**, EWRAM callback forms | `0x0802AA24`–`0x0802AD8E`, `0x0802C478`–`0x0802C582`, `0x0800266C`, `0x080038C0` | op hooks, then the frame stepper. Handoff 2026-12-29 |
| **76** | **Map-script effect ops** | `0x0802AE2A`–`0x0802AEC6`, `0x0802CD02`–`0x0802CD8C`, `0x0802CEB0`–`0x0802CFDE` | op hooks. Handoff 2026-12-29 |
| **77** | **Cutscene dialogue, scene, story and tournament ops** | `0x0802C6DE`–`0x0802C752`, `0x0802CC14`–`0x0802CF9A`, `0x08005792`, `0x0800EB98` | op hooks. Handoff 2026-12-29 |
| **78** | **Cutscene actor ops and kind-5 sub-handlers** | `0x0802C6A2`–`0x0802CBEC`, `0x080A6EDC`, `0x080A6DDA` | op hooks. Handoff 2026-12-29 |
| **79** | **Action, sprite-step and side helpers** (struct C → EWRAM) | `0x0800C9AC`, `0x080143FC`, `0x0800C9FC`, `0x0800CA28` and 15 more | the most-called battle hooks. Handoff 2026-12-29 |
| **80** | **Panel, collectors and obstacle registry** (EWRAM) | `0x0800F734`, `0x0800A0D8`, `0x08009AEC`, `0x0800B230` and 14 more | panel hooks. Handoff 2026-12-29 |
| **81** | **Battle pre-step composites and collision callees** | `0x080137BC`, `0x0801393E`, `0x0801457E`, `0x0801309E` and 13 more | `BN4_PRESTEP`, type routines. Handoff 2026-12-29 |
| **82** | **Wallet, inventory, library, save checks** (EWRAM) | `0x0802D478`–`0x0802D698`, `0x080373A8`–`0x080374F0`, `0x080064xx` and more | shop, reward and menu hooks. Handoff 2026-12-29 |
| **83** | **Tick, camera-reader and record leaves** (EWRAM) | `0x0800265A`, `0x0800389E`, `0x0802C0F0`–`0x0802C124` and more | per-frame hooks. Handoff 2026-12-29 |
| **84** | **Chip-attack, spawn and HUD helpers** (no C) | `0x080E2D26`, `0x0800D406`, `0x08015ABC`, `0x080164B4` and 11 more | chip and spawn hooks. Handoff 2026-12-29 |
| **85** | **`code_02` map engine** (no C) | `0x08021A02`–`0x0802DF2C` (16) | map hooks. Handoff 2026-12-29 |
| **86** | **`0x0802F714` and screen helpers** | `0x0802F714`, `0x08031710`–`0x08035848` | high-traffic menu hooks. Handoff 2026-12-29 |
| **87** | **`code_03` screen functions, part 1** | `0x08037BC4`–`0x0803B3E0` | screen hooks. Handoff 2026-12-29 |
| **88** | **`code_03` screen functions, part 2** | `0x0803D344`–`0x0804131C` | screen hooks. Handoff 2026-12-29 |
| **89** | **`code_03` functions, part 3** | `0x08045068`–`0x0804E678` | screen and text-window hooks. Handoff 2026-12-29 |
| **90** | **Object and effect helpers** (no C) | `0x0809DE74`–`0x0810CD98` (15) | object hooks. Handoff 2026-12-29 |
| **91** | **Engine start-up and low `code_00` helpers** | `0x080019D0`–`0x0800ADA8` (17) (first to last row, not contiguous) | new-game, battle set-up, actor hooks. Handoff 2026-12-29 |
| **92** | **Battle actor helpers** | `0x0800AFB0`–`0x0800F910` (21) (first to last row, not contiguous) | actor state hooks, chip-attack callers. Handoff 2026-12-29 |
| **93** | **Battle HUD, navi attack records** | `0x080159B0`–`0x08023106` (22) (first to last row, not contiguous) | HUD and navi attack hooks. Handoff 2026-12-29 |
| **94** | **Graphics loads and collision geometry** | `0x08025318`–`0x080275F8` (23) (first to last row, not contiguous) | field physics, sprite-load hooks. Handoff 2026-12-29 |
| **95** | **HUD, inventory, PET menu drawing** | `0x08029342`–`0x080300B4` (28) (first to last row, not contiguous) | PET menu and folder hooks. Handoff 2026-12-29 |
| **96** | **Library, list, link-session helpers** | `0x0803036C`–`0x08035000` (23) (first to last row, not contiguous) | menu and link screen hooks. Handoff 2026-12-29 |
| **97** | **Mod Card screen, chip detail panels** | `0x08035A94`–`0x080389B8` (14) (first to last row, not contiguous) | Mod Card and chip info hooks. Handoff 2026-12-29 |
| **98** | **Link and trade helpers** | `0x0803A894`–`0x0803D384` (18) (first to last row, not contiguous) | link and trade hooks. Handoff 2026-12-29 |
| **99** | **Trade, shop, chip trader screens** | `0x0803D4F4`–`0x0803FBF0` (22) (first to last row, not contiguous) | shop and trader hooks. Handoff 2026-12-29 |
| **100** | **Menu input, folder counts, text reset** | `0x08040134`–`0x08043BFC` (17) (first to last row, not contiguous) | menu and folder hooks. Handoff 2026-12-29 |
| **101** | **NaviCust tests, shop and pack lists, text drawing** | `0x08047000`–`0x08053B74` (26) (first to last row, not contiguous) | NaviCust and list screen hooks. Handoff 2026-12-29 |
| **102** | **Field and overworld helpers** | `0x0809EE90`–`0x080A90F4` (32) (first to last row, not contiguous) | roam script, player field hooks. Handoff 2026-12-29 |
| **103** | **Virus and object helpers, part 1** | `0x080B1B26`–`0x080BFDD4` (25) (first to last row, not contiguous) | virus object hooks. Handoff 2026-12-29 |
| **104** | **Virus and object helpers, part 2** | `0x080C04C0`–`0x080CFD2A` (23) (first to last row, not contiguous) | virus and panel effect hooks. Handoff 2026-12-29 |
| **105** | **Attack-object spawns, part 1** | `0x080D3130`–`0x080DCC2A` (26) (first to last row, not contiguous) | attack hooks. Handoff 2026-12-29 |
| **106** | **Attack-object spawns, part 2** | `0x080DD73C`–`0x080F17E4` (21) (first to last row, not contiguous) | attack and effect hooks. Handoff 2026-12-29 |
| **107** | **Navi chip damage, menu sprite plates** | `0x080F2758`–`0x08107F00` (19) (first to last row, not contiguous) | Navi chip and menu sprite hooks. Handoff 2026-12-29 |
| **108** | **Menu screen helpers** | `0x081082A4`–`0x08110388` (20) (first to last row, not contiguous) | PET sub-screen hooks. Handoff 2026-12-29 |
| **109** | **Text-window commands, part 1 (flow and skip forms)** | `0x0804E9D8`–`0x08051570` (49) (first to last row, not contiguous) | dialogue interpreter hook. Handoff 2026-12-29 |
| **110** | **Text-window commands, part 2** | `0x0804FAD0`–`0x080514CC` (69) (first to last row, not contiguous) | dialogue interpreter hook. Handoff 2026-12-29 |
| **111** | **NaviCust run-screen states (table `0x080478C8`)** | `0x0804795C`–`0x08048028` (37) (first to last row, not contiguous) | NaviCust run hook. Handoff 2026-12-29 |
| **112** | **Chip-routine spawn wrappers (table `0x080220E0`)** | `0x080E206C`–`0x080EADD2` (71) (first to last row, not contiguous) | chip-use hooks. Handoff 2026-12-29 |
| **113** | **Power-attack and form handlers (95 power, 25 form, 77 empty)** | `0x0800B63E`–`0x0800E17E` (197) (first to last row, not contiguous) | charge-shot and form-change hooks. Handoff 2026-12-29 |

## Totals and order

- **Planned:** cprep21-47, 27 rounds.

  | Priority | Rounds | Count | Reserve rounds |
  |---|---|---|---|
  | 3, battle core | 21-25 | 5 | 1 |
  | 4, enemy and Navi AI | 26-33 | 8 | 1 |
  | 5, field camera | 34-38 | 5 | 1 |
  | 6, link cable | 39-43 | 5 | 1 |
  | 7, rendering setup | 44-47 | 4 | 1 |

  The 5 reserve rounds may not be needed.
- **Order:**
  - 21 (emotions) → 22 → 23 (N12-N14 gaps) → 24 → (C3 gate) → 25 → 26 → 27-29 (Duo) → 30-33 → 34-38.
  - Priority 5 can start in parallel after cprep24, because it shares no code with the AI rounds.
  - **Priorities 6 and 7 are conditional.** 6 starts only if E-3c's rollback needs game-level state, or for gate G-C. 7 starts with the 3DS port. The emulator-level netplay and a basic register-driven stereo need neither.
- **Re-plan points:**
  - after the N12-N14 reports (cprep23's scope; swapped with emotions on 2026-12-27, because the reports were not in when cprep21 was sent);
  - after the C3 gate (whether cprep25 is needed);
  - after cprep27's Duo survey (whether Duo needs 3 rounds or 2);
  - after cprep34's camera RE (whether widescreen is 4 rounds or 5);
  - after the E-3c rollback measurement (whether priority 6 starts at all);
  - when the 3DS port starts (priority 7).
- **Writing the handoffs:** one round at a time. While Gemini works on round N, Claude drafts round N+1 if its scope does not depend on N, then adds N's review verdict before sending.
