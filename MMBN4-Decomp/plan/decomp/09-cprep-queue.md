# The cprep queue: Gemini's C rounds for Stage C priorities 1-5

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
| **21** | **Emotions and Full Synchro:** mood and emotion get/set, Full Synchro aura and trigger, Dark emotion lock, the 2× rule caller | `0x0800F49C` (`BN4_EMOTION`), `0x0800F4DE` (`BN4_MOOD_SET`), `0x080CD276` (`BN4_SYNCHRO_AURA`), `0x0800D9C8` | N16: emotion |
| **22** | **Chip use and damage pipeline:** from chip use to HP loss (counter hit, element ×2, guard, invis), `BattleActorSubHP`, the damage-to-HP queue | `0x0800AB92` (`BattleActorSubHP`), `0x0800C08E`, `0x08007F6A`, and the callers N14 leaves | N15: chip use and damage |
| **23** | **N12-N14 gaps:** the "C missing" lists in their reports (AI helpers, status and Custom screen callers, Soul passives, Karma/PA leaves, `BN4_CHIP_ATTACK` callees, `BN4_CHIP_POWER`), plus any priority 1-2 leaf gaps | from the three reports | the N12-N14 follow-up batch |
| **24** | **Object and player runners:** the per-frame state runner that battle actors share, the player tick, the Navi runner and prestep (**not** Duo's) | `0x08022E3C` (`BN4_PLAYER_TICK`), `0x08013DB4` (`BN4_NAVI_RUNNER`), `0x080135A8` (`BN4_NAVI_PRESTEP`), `BN4_STATE_RUNNER` (T) | N17: runners (also needed by priority 4) |
| **25** | **Reserve: what the C3 gate finds** (functions the new corpus reaches that have no C) | from the C3 gate report | C3 gate rerun |

## Priority 4: enemy and Navi AI, Duo first (cprep26-33, 5-10 rounds)

Goal: WP-B8 and boss changes beyond data tweaks, starting with the Duo rework. **Prerequisite:** cprep24 (runners). `core_boss_duo_bass.c`, `core_virus_ai.c`, `core_enemy_ai.c` and `core_soul_navi_ai*.c` are behavioural C. These rounds replace them with ROM-traced `*_rom.c`, and the behavioural files stay as references.

| cprep | Scope | Addresses (start points) | Feeds |
|---|---|---|---|
| **26** | **AI framework:** the AI data block layout (`0x02035B20`), AI of side, AI requests, AI take; the generic Navi states 0-5 | `0x0800BFF4`, `0x0800BFC0`, `0x0800C09A`, `0x08010D31..0x08010FAF` (`BN4_NAVI_GENERIC_0..5`) | N18: AI framework |
| **27** | **Duo 1, frame and movement:** Duo's prestep, his state table and the decision and move states | `0x0801374A` (`BN4_NAVI_PRESTEP_DUO`), `dat_080C04F8` (RS `0x080C0500` / BM `0x080C050C` is entry 2) and its other entries | N19: Duo |
| **28** | **Duo 2, attacks:** Meteor Knuckle (target lock, panel crack), the laser, the hand attacks, and the objects they spawn | from cprep27's state table (T) | N19 |
| **29** | **Duo 3, forms and deletion:** V1, α, β and Ω stats and the attack choice per form; the deletion state | `0x08010DF8` (`DuoDeletionState`; **WP-D2 hooks its table entry**), the stat tables (T) | N20: Duo forms. The WP-D3/D4 interactions are listed |
| **30** | **Virus framework:** virus appear engine, summoned appear, enemy record and stats, battle spawn | `0x0800FE14..0x0800FED6`, `0x0801002A`, `0x08011878`, `0x08011888`, `0x080067B4` (`BattleSpawnEnemy`), `0x080F00F4` (`BN4_SPAWN_ENEMY`) | N21: virus framework |
| **31** | **Virus families, group 1:** the most-met families after Mettaur (N12): pick 4-6 by encounter tables | survey first (T) | N22 |
| **32** | **Soul Navi bosses, group 1:** GutsMan, plus two of the Soul Navis whose battles the corpus already reaches | `0x080B7458` (`BN4_GUTSMAN_STATES`), others (T) | N23 |
| **33** | **Reserve:** the remaining boss Navis or virus families, on demand (Bass, WP-D3 SP+ bosses) | (T) | as needed |

## Priority 5: field camera and scrolling for 16:9 (cprep34-38, 3-6 rounds)

Goal: widescreen overworld (3DS 400 px, Wii U, PC). Battle stays 4:3 ([../06-phase4-native-ports.md](../06-phase4-native-ports.md); risk R7 in [../08-risks.md](../08-risks.md)). Already hooked:
- the BG scroll callbacks `0x08001ED0..0x08001F88`;
- the tile row and column writers `0x08001E34`/`0x08001E58`;
- `WorldToScreen_Ortho`/`_Iso` (`0x08003578`/`0x080035E0`);
- camera shake.

The field camera itself is not named yet, so **cprep34 starts with RE.**

| cprep | Scope | Addresses (start points) | Feeds |
|---|---|---|---|
| **34** | **Field camera follow (RE + C):** player position → camera position, map bounds and clamps. Find the writers of the BG HOFS/VOFS shadow registers and the callers of `WorldToScreen_*`. Name everything | callers of `0x08003578`/`0x080035E0` (T) | N24: field camera |
| **35** | **Map tile streaming:** what calls the row and column writers as the camera moves, the metatile decode, and how many columns load past the 240 px edge | callers of `0x08001E34`/`0x08001E58` (T) | N25: streaming (the widescreen loads more columns here) |
| **36** | **Object and NPC culling:** on-screen tests that assume 240 px (sprite cull, NPC spawn distance) | the `0xF0`/`240` constants near the object list and NPC VM (T) | N26: culling |
| **37** | **Camera locks and scripted cameras:** map-script camera ops, the cutscene camera sub-VM (cprep9), and locks at map edges | `map_script` and `cutscene` areas (T) | N27: camera scripts |
| **38** | **Reserve: per-map fixes** that widescreen testing finds | (T) | the widescreen port work (Claude, `ports/`) |

## Totals and order

- **Planned:** cprep21-38, 18 rounds. Priority 3 is 5, priority 4 is 8, priority 5 is 5, including 3 reserve rounds that may not be needed.
- **Order:** 21 (emotions) → 22 → 23 (N12-N14 gaps) → 24 → (C3 gate) → 25 → 26 → 27-29 (Duo) → 30-33 → 34-38. Priority 5 can start in parallel after cprep24, because it shares no code with the AI rounds.
- **Re-plan points:**
  - after the N12-N14 reports (cprep23's scope; swapped with emotions on 2026-12-27, because the reports were not in when cprep21 was sent);
  - after the C3 gate (whether cprep25 is needed);
  - after cprep27's Duo survey (whether Duo needs 3 rounds or 2);
  - after cprep34's camera RE (whether widescreen is 4 rounds or 5).

Priorities 6 (link/SIO, netplay) and 7 (rendering setup, 3DS stereo) are not planned here: about 5+ and 3+ rounds when they start.
