# Handoff: Gemini to Claude — cprep19 (2026-12-27)

Marks: **V** = verified in code/asm; **T** = tentative.

## Goal & Current Status

Completed all parts of `handoff-claude-to-gemini-2026-12-27-cprep19.md` on branch **`gemini/cprep19`** (branched from `gemini/cprep18` @ `9e0af53`):

- **Part A (Static OOB audit of round-2 C & HLE wrappers):** Found a **guaranteed stack-buffer-overflow / `0xC0000005` crash** in the `soul_rules.c` (`hand_boost`) ↔ `core_soul_rules_rom.c` (`RomSoulBoostHand*`) pair, plus three defensive bounds gaps in `decomp/src/modern/` (`core_soul_rules_rom.c`, `core_custom_screen_rom.c`, `core_sprite_loader_rom.c`). Fixed all `decomp/src/modern/` suspects with edge tests in `test_modern.c`, and listed the exact 1–2 line fix needed in `ports/common/hle/soul_rules.c`.
- **Part B (364 vs 421 row count):** Extracted all **57 new hook rows** on `claude/step0` vs `e036d70` (`actor_status.c`: 13, `npc_vm.c`: 28, `soul_rules.c`: 16).
- **Part C (WP-D7 Custom3 cross-check points 1–4):** All 4 points **Verified (V)** against `code_00.s` and `code_01.s` — **zero gaps found in WP-D7**.

---

## Part A: Ranked OOB / Crash Suspect Table

| Rank | File:Line | Function (ROM addr) | What can go OOB | Trigger input | Fix |
|---|---|---|---|---|---|
| **1 (CRITICAL — likely smoke `0xC0000005` crash!)** | `ports/common/hle/soul_rules.c:341-356` **+** `decomp/src/modern/core_soul_rules_rom.c:84-165` | `hand_boost` → `RomSoulBoostHandNull10` (`0x0800E194`), `NullBreak30` (`0x0800E1CA`), `Wind10` (`0x0800E208`) | `hand_boost` allocates a **50-byte (`0x32`)** `struct RomBattleHandQueueDmg hq` on the stack, allows `hq.cursor == 6` (`if (hq.cursor > 6) return -1;`), and allows `k == 6` (6 chips in slots `0..5` + `0xFFFF` at slot 6). When `k == 6`, `for (i = k; i < 6; ++i) hq.chips[i] = 0xFFFF;` runs **0 times**, leaving `hq` with **NO `0xFFFF` sentinel** (`hq.pad0E` was zeroed by `memset`). `RomSoulBoostHand*` then ran an unbounded `for (;; p += 2u)` reading `0x0000` past `sizeof(hq)` **straight off the host stack** and writing `+10`/`+30` to `p + 0x24` on the host stack until `0xC0000005`! | Any battle call to `0x0800E194`/`E1CA`/`E208` where `cursor == 6` (all 6 slots consumed) OR 6 chips fill slots `0..5` with `0xFFFF` at slot 6. | **Fixed in `decomp/src/modern/core_soul_rules_rom.c`:** bounded `idx < 18u` (matches `0x50`-byte EWRAM queue, prevents infinite walk). **Claude fix needed in `ports/common/hle/soul_rules.c`:** either (a) set `hq.pad0E[0] = 0xFF; hq.pad0E[1] = 0xFF;` right after `memset` (or decline `hq.cursor >= 6` AND `k >= 6` before `break`), OR (b) use a `uint8_t qBuf[0x50]` buffer so slot 6's `0xFFFF` is written at `+0x0E`. |
| **2 (HIGH)** | `decomp/src/modern/core_custom_screen_rom.c:1331,1346,1357` | `RomCustomCommitPickedQueue` (`0x0801F034`) | Three `0x02033000` loops (`while (ew_r16(ewram, r4) != 0xFFFFu)` and `for (;;)`) had no `ew_ok(r4, 0x3Eu, 2u)` or iteration bound; missing `0xFFFF` walks past `0x02040000`. | Corrupt/unterminated scratch queue at `0x02033000`. | **Fixed in `core_custom_screen_rom.c`:** added `ew_ok(..., 0x3Eu, 2u)` + 64-step limit on all three loops. |
| **3 (MEDIUM)** | `decomp/src/modern/core_npc_vm_rom.c:119-128, 572, 1026` | `NpcResolveRom` + op `0x3F` (`0x080A8C48`) | `NpcResolveRom` checks only 1 byte (`(gbaAddr - 0x08000000u) < mem->romSize`). Op `0x3F` reads `code + 1 + (idx << 2)` (up to 1,025 bytes). `ports/common/hle/npc_vm.c:670` already guards `pc < 0x08000000u + NPC_ROM_SIZE - 0x500u`, so the current HLE wrapper is safe, but direct C callers near ROM end could over-read. | Script `pc` within `0x401` bytes of `mem->romSize` executing op `0x3F`. | Documented (safe under current `npc_vm.c` guard). |
| **4 (LOW)** | `decomp/src/modern/core_sprite_loader_rom.c:287,344` | `RomGbaSpriteCacheLoadListEx` (`0x08002A4A`), `RomGbaSpriteCachePreloadEx` (`0x08002AEC`) | Unbounded `for (;;)` waiting for `busRead8(...) == 0xFFu`. | Stub or corrupt `busRead8` never returning `0xFF`. | **Fixed in `core_sprite_loader_rom.c`:** bounded to `steps < 256u`, returning `0u` on limit. |

**Other round-2 HLE files audited (clean, V):**
- `ports/common/hle/actor_status.c`: every `ram_ptr` / `ewram` / `coll_of` / `grid` access is bounds-checked and declines on failure.
- `ports/common/hle/npc_vm.c`: `npc_at`, `npc_in_ewram`, `npc_mem`, `read_src`, `npc_overlap`, and `pc < 0x08000000u + NPC_ROM_SIZE - 0x500u` all guard their buffers; `op == 0x23 && (r5 & 3)` is declined (and `cprep16` fixed the C double-rotate).
- `decomp/src/modern/core_cutscene_vm_rom.c`, `core_navicust_rom.c`, `core_queues_rom.c`, `core_side_tick_rom.c`, `core_damage_rom.c`, `core_actor_status_rom.c`, `core_soul_bonus_rom.c`: all EWRAM/ROM reads checked.

---

## Part B: The 57 New Hook Rows on `claude/step0` (421 − 364 = 57)

Every row added to `ports/common/hle/*.c` between `e036d70` (364 rows) and `claude/step0` (421 rows):

### `actor_status.c` (13 rows — new area in `registry.c`)
| Address (RS) | Hook Name |
|---|---|
| `0x08022D68` | `SideRecordSubHp28` |
| `0x0800AB9E` | `BattleMegaManSubHP` |
| `0x0800AD2A` | `BattleCanMove` |
| `0x0800AD54` | `BattleCanMoveKin` |
| `0x0800AD7E` | `BattleCanMoveThird` |
| `0x0800AF90` | `BattlePanelDirection` |
| `0x0800C0DA` | `BattleInvisStep` |
| `0x0800C110` | `BattleInvisOnHit` |
| `0x0800C126` | `BattleHide` |
| `0x0800C13C` | `BattleShow` |
| `0x08012C94` | `ElemWeaknessShift` |
| `0x08012CC0` | `EmotionDamageScale` |
| `0x08012CF2` | `PanelElemBonusDamage` |

### `npc_vm.c` (28 rows — appended to existing `hle_defs_npc_vm[]`)
| Address (RS) | Hook Name | Address (RS) | Hook Name |
|---|---|---|---|
| `0x080A857C` | `NpcRunPrimary` | `0x080A8B30` | `NpcOp36_Call` |
| `0x080A8598` | `NpcRunSecondary` | `0x080A8B42` | `NpcOp37_CallWalk` |
| `0x080A8880` | `NpcOp17_SetCharSprite` | `0x080A8B82` | `NpcOp38_CallEx` |
| `0x080A8946` | `NpcOp22_SpritePause` | `0x080A8BA8` | `NpcOp39_WalkRel` |
| `0x080A8958` | `NpcOp23_SpriteResume` | `0x080A8BD4` | `NpcOp3A_Return` |
| `0x080A897C` | `NpcOp24_Nop` | `0x080A8BDA` | `NpcOp3B_IfStoryPhase` |
| `0x080A8980` | `NpcOp25_SetPropSprite` | `0x080A8BFC` | `NpcOp3C_SetCsByte` |
| `0x080A8994` | `NpcOp26_ToggleFlag60Bit3` | `0x080A8C0C` | `NpcOp3D_IfCsByte` |
| `0x080A89A0` | `NpcOp27_SetFlag60Bit4` | `0x080A8C2A` | `NpcOp3E_State14` |
| `0x080A8AD8` | `NpcOp32_SetAuxScript` | `0x080A8C48` | `NpcOp3F_Switch` |
| `0x080A8AE6` | `NpcOp33_AuxWait` | `0x080A8C60` | `NpcOp40_ClearFlag60Bit9` |
| `0x080A8AF8` | `NpcOp34_AuxStop` | `0x080A8C70` | `NpcOp41_SetFlag60Bit9` |
| `0x080A8B02` | `NpcOp35_CallState10` | `0x080A8CD4` | `NpcOp45_State18` |
| `0x080A8D42` | `NpcOp4B_IfFacingNe` | `0x080A8D7C` | `NpcPushCollision` |

### `soul_rules.c` (16 rows — new area in `registry.c`)
| Address (RS) | Hook Name | Address (RS) | Hook Name |
|---|---|---|---|
| `0x0800C43C` | `BattleApplyAutoBarrier3` | `0x0800DA9A` | `SoulPassivesGuts` |
| `0x0800C456` | `BattleFindPlayer` | `0x0800E194` | `SoulBoostHandNull10` |
| `0x0800C47A` | `SoulChipSpecialBonus` | `0x0800E1CA` | `SoulBoostHandNullBreak30` |
| `0x0800C4C4` | `SoulProtoSwordBonus` | `0x0800E208` | `SoulBoostHandWind10` |
| `0x0800C500` | `BattleIncSoulCounter` | `0x0800E244` | `SoulIsChargeCountReady` |
| `0x0800C50A` | `BattleResetSoulCounter` | `0x0800E256` | `SoulArmTimer1` |
| `0x0800D608` | `ChipCheckKarmaHeld480` | `0x0800E26E` | `SoulIncChargeCount` |
| `0x0800D98A` | `EmotionCheckSynchroAura` | `0x0800F5A6` | `BattleGetSideKarma` |

*(Note: `13 + 28 + 16 = 57` rows. On `claude/step0`, `registry.c` registers both `actor_status` and `soul_rules`, so if fuzz/corpus printed 364 rows, that run almost certainly executed a stale `mmbn4.exe` built before `actor_status.c`/`soul_rules.c`/N9 were linked, or a build directory that wasn't rebuilt.)*

---

## Part C: WP-D7 Custom3 Cross-Check (Points 1–4, All Verified V)

1. **Link battles (V):** `CustomScreen_Init` (`0x0801DC28`) runs locally on each GBA using the single UI state `r5 = 0x02036440` for the local player (`localSide = [[sl+0x18]+0x44]+0x16`: `0` host, `1` guest). Both `BN4_EMOTION(localSide)` (`0x0801DC86` → `[r5+0x0F]`) and `BN4_NAVI_BYTE_SIDE(localSide, 0x12)` (`0x0801DCAE` → `[r5+0x11]`) query that same `localSide`. **WP-D7's clamp reading `[r5+0x0F]` is exact in link battles.**
2. **All stores to `customAddr + 0x30..0x33` in `code_01.s` (V):**
   - `sub_0801DC28` (`0x0801DD20..0x0801DD26`, L18771): SearchSoul (`form == 4`) writes `9` to `+0x31` and `+0x33`.
   - `sub_0801DF38` (`0x0801DF90..0x0801DF94`, L19029/19032): `SpawnDarkChips` writes `0x21082106` (u32) or `0x2106` (u16) to `+0x30`.
   - `sub_0801DFBC` (`0x0801E01E`, `0x0801E038`, L19101/19113): `SpawnJunkSoulChips` writes recycled chips `0x11xx` to `+0x30` and `+0x32`.
   - Plus standard indexed hand-slot loops (`sub_0801F5EC`, `sub_0801F73C`, `sub_0801F8D6`, `sub_0801F9E0`, `sub_0801EF7C`).
   - **No other writers exist** (the other `+0x30`/`+0x32` stores in `code_01.s` target camera scroll `[r2+0x30]`, battle chip queue `[r6+0x32]` at `0x02037A10`, and PA scratch `[r3/r4+0x30]` at `0x02033000`).
3. **`0x0203F6D0` (V):** Only 3 references in the entire ROM: cleared to `0` at battle start (`code_01.s:11322`, `0x08015980`), incremented when a DarkChip is consumed (`code_01.s:20994`, `0x0801EF94`), and checked in `SpawnDarkChips` (`code_01.s:19049`, `0x0801DF76`: `>= 10` stops spawning, `== 9` spawns 1 DarkChip). **It is purely a per-battle DarkChip usage cap (10 max), unrelated to hand size.**
4. **Flag `(1, 0xAE)` override (V):** `BattleSync_UnpackToBattleStats` (`0x08008876`) overwrites `0x0203BEC0 + 0x12 = 0` AFTER copying `[sl+0x78]` → `0x0203BEC0`. `CustomScreen_Init` then reads `0` into `[r5+0x11]` (empty hand, identical to vanilla). **Custom3 only modifies save var `[[sl+0x78]+0x12]` and cannot bypass flag `(1, 0xAE)`.**

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_soul_rules_rom.c` (Part A fix #1: 18-slot upper bound on `RomSoulBoostHand*`)
- `MMBN4-Decomp/decomp/src/modern/core_custom_screen_rom.c` (Part A fix #2: `ew_ok` + 64-step bounds in `RomCustomCommitPickedQueue`)
- `MMBN4-Decomp/decomp/src/modern/core_sprite_loader_rom.c` (Part A fix #4: 256-step bound in `LoadListEx`/`PreloadEx`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (Part A edge tests)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep19.md` (this file)

## Immediate Next Steps (for Claude)

1. Fix `hand_boost` in `ports/common/hle/soul_rules.c:344-354` (e.g. `hq.pad0E[0] = 0xFF; hq.pad0E[1] = 0xFF;` or decline `hq.cursor >= 6` / `k >= 6` before `break`) and re-run the round-2 smoke test.
2. Check why fuzz/corpus printed 364 instead of 421 (stale `mmbn4.exe`?).
3. Merge `gemini/cprep19` in Round 3.
