# Handoff: Gemini → Claude, C4-B2 & C3-B4 ROM-Traced C Prep (2026-12-26)

## 1. Goal & Current Status

- **Branch:** `gemini/cprep` (branched from `main` @ `6e1303e`; clean working tree, ready for Claude to merge).
- **Completed:** All 6 behavioural files from `handoff-claude-to-gemini-2026-12-26-cprep.md` now have ROM-traced `*_rom.c` replacements with exact GBA byte-layout structs (zero embedded host pointers), per-opcode/leaf C functions, unit tests in `decomp/tests/test_modern.c`, and provenance entries in `decomp/notes/modern-c-provenance.md` (**77 / 131** ROM-traced):
  - **C4-B2 prep (Script VMs):**
    - `decomp/src/modern/core_map_script_vm_rom.c` (`dat_0802A7D0`, `0x0802A8D0..0x0802AFCE`)
    - `decomp/src/modern/core_npc_vm_rom.c` (`sub_080A857C`/`sub_080A8598`, `dat_080A85D0`, `0x080A857C..0x080A8E78`)
    - `decomp/src/modern/core_cutscene_vm_rom.c` (`0x0802BD10..0x0802D093`, `dat_0802C140`)
  - **C3-B4 prep (Soul & Emotion rules):**
    - `decomp/src/modern/core_soul_rules_rom.c` (`0x0801FFC6`, `0x0800E194..0x0800E28A`, `0x0800D554..0x0800D634`, `0x0800D98A`), complementing existing `core_karma_rom.c`, `core_navi_stats_rom.c`, `core_soul_bonus_rom.c`, and `core_custom_unite_rom.c`.
- **Untouched:** No edits to `ports/`, `patch/`, `docs/`, `plan/`, smoke tests, or any of the 4 running agents' files (C2-B5, C2-B6, C3-B1, C4-B1).

---

## 2. Key Decisions & Constraints

- **GBA byte layouts (zero embedded pointers):**
  - `struct RomMapScriptVmRam { u8 raw[0x34]; }` — exact `0x34`-byte layout at `0x0200B490` (`+0x08` init, `+0x0C` continuous, `+0x10` secondary).
  - `struct RomNpcObjRam { u8 raw[0x98]; }` — exact `0x98`-byte NPC object layout (`+0x19` yield, `+0x1F` wait, `+0x22` waitTimer, `+0x50` primary PC, `+0x5C` secondary PC, `+0x60` flags, `+0x68` mask, `+0x8C` return address).
  - `struct RomCutsceneVmRam { u8 raw[0x84]; }` — exact `0x84`-byte Cutscene VM layout at `[sl+0x10]` (`+0x0C..+0x0F` u8 wait counters, `+0x12` curThread, `+0x14..+0x1B` u16 wait counters, `+0x1C..+0x28` 4 thread PCs, `+0x2C` wait-active bitmask, `+0x38` skip target, `+0x40` root script).
  - `struct RomBattleHandQueueDmg` — `+0x00` cursor, `+0x02` `u16 chips[6]`, `+0x26` `u16 dmg[6]` (`+0x24` relative to `chips[k]`).
- **ROM quirks preserved (documented in comments):**
  - `NpcRunScript` op `0x24` (`0x080A897C`) is a bare `push {lr}; pop {pc}` that does **not** advance `pc`.
  - `NpcRunScript` ops `0x35` (`0x080A8B02`) and `0x37` (`0x080A8B42`) store return address at `+0x8C`, then their zero loop (`+0x80..+0x8C` inclusive) immediately zeroes `+0x8C`.
  - Cutscene `WaitFramesU8` (`0x0802C3DC`) and `WaitFramesU16` (`0x0802C428`) use `subs r0, #1; bge` (signed), so `N` waits `N + 1` frames.
  - Light/Dark chip karma thresholds are **470** (`0xEB * 2`) on use (`0x0800D5DC`) and **480** (`0xF0 * 2`) on hold (`0x0800D608`), NOT 128 as the old behavioural `core_emotion.c` guessed.
  - GutsSoul `+30` (`0x0800E1CA`) boosts both Null (`0x0C`) **and Break (`0x08`)**, and WindSoul (`0x0800E208`) boosts Wind (`0x0A`) by `+10`.
- **Retirement of old behavioural files:** `core_map_script_vm.c`, `core_npc_vm.c`, `core_cutscene_vm.c`, `core_battle_soul.c`, `core_soul_passives.c`, and `core_emotion.c` were kept intact so existing `test_modern.c` tests continue passing; all 6 can be retired once those legacy test blocks are removed.
- **Answer to open question from `handoff-claude-to-gemini-2026-12-26-c2b4.md` (sprite setters masking):** Recommend **matching the asm's unmasked OR** in C (with a brief comment) rather than masking in C, so HLE hooks do not need range-decline guards and C matches the asm 1:1 on all inputs.

---

## 3. Function Index (Address, Leaf Status, Layout)

### `core_map_script_vm_rom.c` (C4-B2 prep)
| ROM Addr | C Function | Leaf? | Layout / Notes |
|---|---|---|---|
| `0x0802AF80` | `RomMapScriptReadU8` | **Leaf** | Raw ROM bytecode ptr + offset |
| `0x0802AF88` | `RomMapScriptReadS8` | **Leaf** | Raw ROM bytecode ptr + offset |
| `0x0802AF94` | `RomMapScriptReadU16` | **Leaf** | Unaligned LE u16 |
| `0x0802AFA2` | `RomMapScriptReadS16` | **Leaf** | Unaligned LE s16 |
| `0x0802AFB4` | `RomMapScriptReadU32` | **Leaf** | Unaligned LE u32 (`CutsceneReadU32`) |
| `0x0802A8D0` | `RomMsOp00_End` | **Leaf** | Returns 0 (halt) |
| `0x0802A8D4` | `RomMsOp01_Jump` | **Leaf** | Updates `*ioPc` |
| `0x0802A8E2` | `RomMsOp02_JumpIfProgressInRange` | **Leaf** | `gameState[+6]` signed range check |
| `0x0802A912..0x0802A99E` | `RomMsOp03..06_JumpIfFlag*` | Calls `EventFlag` | `RomMapScriptVmRam` + `RomEventFlags` |
| `0x0802A9CA` | `RomMsOp07_JumpIfMemEq` | **Leaf** | GBA addr u8/u16/u32 compare |
| `0x0802AB0A..0x0802ABEA` | `RomMsOp0E/0F/12/13/14/15/16_*` | **Leaf** | `gameState` / `playerZ` / `progress` compares |
| `0x0802AC98` | `RomMsOp1B_SetGs12_13` | **Leaf** | Writes `gameState[+0x12/+0x13]` |
| `0x0802ACB4..0x0802AD54` | `RomMsOp1C..21_{Set,Clear}Flag*` | Calls `EventFlag` | Single, range, negative-terminated s16 list |
| `0x0802ADAA..0x0802AE0E` | `RomMsOp24..28_Write*` | **Leaf** | GBA RAM / `gameState` / `progress` writes |
| `0x0802AEA2` | `RomMsOp36_SetSecondaryScript` | **Leaf** | Writes `vm[+0x10]` |
| `0x0802AEF6/2A/4E` | `RomMapScript{InitAndRun,RunContinuous,RunSecondary}` | Dispatcher | 28/64 opcodes traced; 36 external opcodes listed in file header |

### `core_npc_vm_rom.c` (C4-B2 prep)
| ROM Addr | C Function | Leaf? | Layout / Notes |
|---|---|---|---|
| `0x080A8E64` | `RomNpcReadU16` | **Leaf** | Unaligned LE u16 |
| `0x080A8E6E` | `RomNpcReadU32` | **Leaf** | Unaligned LE u32 |
| `0x080A85BC` | `RomNpcWaitTimerStep` | **Leaf** | `RomNpcObjRam` (`+0x22`, `+0x1F`) |
| `0x080A8D5C` | `RomNpcInitScript` | **Leaf** | `RomNpcObjRam` (`+0x50`, `+0x19/+0x18/+0x1F/+0x5C`) |
| `0x080A8D6C` | `RomNpcResumeScript` | **Leaf** | `RomNpcObjRam` (`+0x19 = 0`) |
| `0x080A8D74` | `RomNpcYieldScript` | **Leaf** | `RomNpcObjRam` (`+0x19 = 1`) |
| `0x080A8E08` | `RomNpcSaveActionForTalk` | **Leaf** | `RomNpcObjRam` (`+0x08..+0x0B`, `+0x1D/+0x1E`) |
| `0x080A8E44` | `RomNpcCheckInteractHit` | **Leaf** | `RomNpcObjRam` (`+0x4C`, `+0x58`) |
| `0x080A8700..0x080A8D42` | `RomNpcStepOpcode` | Mixed (44 ops) | 40 pure-RAM leaves + 4 `EventFlag` ops; 24 skipped ops listed in header |
| `0x080A857C` / `0x080A8598` | `RomNpcRunPrimary` / `RomNpcRunSecondary` | Dispatcher | Primary (`+0x50`/`+0x19`) & Secondary (`+0x5C`/`+0x1F`/`+0x22`) |

### `core_cutscene_vm_rom.c` (C4-B2 prep)
| ROM Addr | C Function | Leaf? | Layout / Notes |
|---|---|---|---|
| `0x0802BD10` | `RomCutsceneStart` | **Leaf** | `RomCutsceneVmRam` (`0x84` B) |
| `0x0802BD74` | `RomCutsceneEnd` | **Leaf** | Sets thread0 = 1, threads 1..3 = `0x0802C2DC`, `+0x38 = 0` |
| `0x0802BD54` | `RomCutsceneEndAndClearProgress` | **Leaf** | `RomCutsceneEnd` + zeroes `progress[+0x26/+0x28]` |
| `0x0802BD90` | `RomCutsceneFinishIfEnded` | **Leaf** | Clears `+0x1C` & `+0x40` when `+0x1C == 1` |
| `0x0802BDA2` | `RomCutsceneIsActive` | **Leaf** | Returns `+0x1C` (CPSR `Z=1` when 0) |
| `0x0802D064/74/84` | `RomCutscene{Set,Clear,Test}WaitBit` | **Leaf** | Bitmask at `+0x2C` (`TestWaitBit` sets CPSR `Z`) |
| `0x0802C3DC` / `0x0802C428` | `RomCsOp02_WaitFramesU8` / `RomCsOp03_WaitFramesU16` | **Leaf** | Signed countdown, per-thread `+0x0C`/`+0x14` |
| `0x0802CFF2` | `RomCutsceneStepFrame` | Dispatcher | 4-thread loop + SELECT skip (`+0x38`); 32/103 ops traced, 71 skipped listed |

### `core_soul_rules_rom.c` (C3-B4 prep)
| ROM Addr | C Function | Leaf? | Layout / Notes |
|---|---|---|---|
| `0x0801FFC6` | `RomSoulUniteFindForKind` | **Leaf** (calls `EventFlagTest`) | Core loop of `BN4_UNITE_CHECK` (`0x0801FF84`) |
| `0x0800E194` | `RomSoulBoostHandNull10` | Calls `GetChipRecord` | NumberSoul `+10` to Null (`0x0C`) chips |
| `0x0800E1CA` | `RomSoulBoostHandNullBreak30` | Calls `GetChipRecord` | GutsSoul `+30` to Null (`0x0C`) + Break (`0x08`) chips |
| `0x0800E208` | `RomSoulBoostHandWind10` | Calls `GetChipRecord` | WindSoul `+10` to Wind (`0x0A`) chips |
| `0x0800E244` | `RomSoulIsChargeCountReady` | **Leaf** | `aiField05 >= 5` |
| `0x0800E256` | `RomSoulArmTimer1` | **Leaf** | `form != 0 && form != 0x0F` → `aiTimer2C = 1` |
| `0x0800E26E` | `RomSoulIncChargeCount` | **Leaf** | `form != 0 && form != 0x0F && aiField05 < 5` → `++` |
| `0x0800D554..88` | `RomEmotionApplyChip2xRule` | **Leaf** | Full Synchro (`mood -> 0x99`) & Anger `0x8000` dmg bit |
| `0x0800D5DC..00` | `RomChipCheckKarmaUse470` | **Leaf** | Light/Dark karma gate at `470` (`0xEB * 2`) |
| `0x0800D608` | `RomChipCheckKarmaHeld480` | **Leaf** | `BN4_CHIP_HELD_TEST`: Light/Dark karma gate at `480` (`0xF0 * 2`) |
| `0x0800D98A` | `RomEmotionCheckSynchroAura` | **Leaf** | FullSynchro aura & Undershirt status bit 0 gate |

---

## 4. Modified & Relevant Files (on branch `gemini/cprep`)

- `MMBN4-Decomp/decomp/src/modern/core_map_script_vm_rom.c` (new)
- `MMBN4-Decomp/decomp/src/modern/core_npc_vm_rom.c` (new)
- `MMBN4-Decomp/decomp/src/modern/core_cutscene_vm_rom.c` (new)
- `MMBN4-Decomp/decomp/src/modern/core_soul_rules_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (4 new blocks appended at end)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (test block for all 4 files)
- `MMBN4-Decomp/decomp/notes/modern-c-provenance.md` (updated to `77 / 131`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep.md` (this file)

---

## 5. Immediate Next Steps (for Claude)

1. Merge `gemini/cprep` into `main` (all `modern_api.h` additions are 4 clean trailing blocks; zero overlap with C2-B5, C2-B6, C3-B1, or C4-B1).
2. Run C3-B4 and C4-B2 hook batches starting with the pure leaves listed in §3 (`RomMapScriptRead*`, `RomNpcWaitTimerStep`, `RomNpcInit/Resume/Yield/SaveAction/CheckInteract`, `RomCutsceneStart/End/Finish/IsActive/*WaitBit`, `RomSoulUniteFindForKind`, `RomChipCheckKarmaHeld480`, `RomEmotionApplyChip2xRule`, `RomEmotionCheckSynchroAura`).
3. Optionally retire the 6 old behavioural files once their legacy `test_modern.c` assertions are replaced or dropped.
