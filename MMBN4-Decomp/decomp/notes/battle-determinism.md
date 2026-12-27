# Battle Determinism Audit (cprep43 — Rollback Netplay State Map)

Complete inventory of EWRAM state that determines a battle frame in *Mega Man Battle Network 4* (RS & BM), for rollback netplay state-save/restore design.

**Legend:** **V** = verified in disassembly (`decomp/asm/code_*.s`) and `symbols/names.txt`; **T** = tentative. All `code_00`/`code_01` addresses are identical in RS and BM; `code_07`–`code_09` addresses have BM = RS + `0x0C`.

---

## 1. Master Battle State Table

| Address | Size | Name / Role | Owner Function(s) | Logic / Cosmetic | Synced How | Status |
|---|---:|---|---|---|---|---|
| `0x02001790` | 4 B | `BN4_RNG_PRIMARY` (`ePrimaryRngSeed`) | `GetRNG` (`0x08001B00`), `GetPositiveSignedRNG` (`0x08001B16`) | **Logic** | Parent's seed copied at battle start inside `0x12345678` bulk stat transfer (`0x08008708` → `0x080087A8`) | **V** |
| `0x020015D4` | 4 B | `BN4_RNG_SECONDARY` (`eRngSecondarySeed`) | `GetSecondaryRNG` (`0x08001B30`), `ShuffleHalfwordList_SecondaryRNG` (`0x08000B4A`) | **Local Custom Screen** | **NOT synced** — each console shuffles its own folder locally (`0x08007AE8`, `0x080200F4`, `0x0802019E`), then sends chosen chips via `NetBattle_PackCustomSync` (`0x080088EA`) | **V** |
| `0x02001E98` | 4 B | `eTertiaryRngSeed` | `GetTertiaryRNG` (`0x08001B60`) | **Non-battle** | Never read in battle (only `code_03.s` Tournament Bracket `0x08043FE4..0x08044640`) | **V** |
| `0x0200A3C8` | 1 B | Mirror flag (`NetBattle_AssignLocalSide`) | `NetBattle_AssignLocalSide` (`0x08006BFC`) | **Cosmetic** | Local only (`0` on parent/P0, `1` on child/P1); flips display X so local player appears on left while sim uses canonical P0/P1 coords | **V** |
| `0x02035810` | `0xA0` B | `BN4_BATTLE_STATE` (`eBattleState`) | `BattleInitEwram` (`0x0801592C`), battle loop (`0x08006B14`) | **Logic** (except `+0x0D` local side) | Phase `+1`, `BN4_BATTLE_TIMER` (`0x02035850` u32), player ptrs `+0x44..47`, enemy slots `+0x48..57`; deterministic from synced start + packets | **V** |
| `0x020358B0` | `0xE0` B | Synced Folder P0 | `NetBattle_UnpackFolderSync` (`0x080088CA`) | **Logic** | Synced at battle start via `0x23456789` folder bulk transfer (`0x080088AE`) | **V** |
| `0x02035990` | `0xE0` B | Synced Folder P1 | `NetBattle_UnpackFolderSync` (`0x080088CA`) | **Logic** | Synced at battle start via `0x23456789` folder bulk transfer (`0x080088AE`) | **V** |
| `0x02035A70` | `0x80` B | `BN4_CONTROL_BLOCKS` (2 × `0x40` B) | Battle input / side controller | **Logic** | Driven each frame from unpacked P0/P1 lockstep packets (`0x0203AC10`/`0x0203AC20`) | **V** |
| `0x02035B20` | `0x160` B | `BN4_AI_DATA` (2 × `0xB0` B) | `BN4_NAVI_RUNNER` (`0x08013DB4`), `BN4_SET_ACTION` (`0x0800C9AC`) | **Logic** | Deterministic from synced inputs (`r6=+0x64`, `r7=+0x70` action substates/timers) | **V** |
| `0x02036406` | `0x10` B | `BN4_CUSTOM_WINDOW` + `BN4_CUSTOM_GAUGE` (`0x02036414` u16) | `SetCustGauge` (`0x08016810`) | **Mixed** (gauge=Logic, window=Cosmetic) | Gauge (`0..0x4000`) advances deterministically per frame from synced `BN4_BATTLE_NAVI` CustomSpeed | **V** |
| `0x020374B0` | `0x60` B | `plus_chips_object` | Plus-chip / battle timers | **Logic** | Deterministic from synced chip picks | **V** |
| `0x02037ABE` | `0xB0` B | `BN4_PANEL_HIGHLIGHTS`, `BN4_PANEL_BLINKS` (`0x02037B36`), `BN4_PANEL_BLINK_SIDES` (`0x02037B5E`) | `BN4_HIGHLIGHT_PANEL` (`0x08009DA0`) | **Cosmetic** | Local visual only; never read by collision/AI | **V** |
| `0x02037BC0` | `0x10` B | Local per-frame lockstep TX packet | `NetBattle_ExchangeFrame` (`0x08017B8E`) | **Sync I/O** | Packed locally each frame; transmitted over MultiSIO | **V** |
| `0x02037D10` | `0x1900` B | `BN4_T4_OBJECTS` (32 × `0xC8` B) | Object kind-4 runner (`0x08003F78`) | **Mixed** (mostly Cosmetic; some chip spawners) | Must be included in rollback snapshot because some kind-4 chip effects spawn kind-3 hitboxes | **V** |
| `0x0203AC10` | `0x20` B | Unpacked P0 (`+0x00`) & P1 (`+0x10`) lockstep RX packets | `NetBattle_ExchangeFrame` (`0x08017B8E`) | **Logic (Inputs)** | Exchanged every frame over MultiSIO | **V** |
| `0x0203AC70` | `0x400` B | `BN4_FIELD_PANELS` (4 × 8 × `0x20` B) | `BattleLoadFieldLayout` (`0x080091BC`), `RomPanelStep` (`0x08009740`) | **Logic** | Deterministic from synced start + actions (panel type, owner, crack/hole/poison/ice timers) | **V** |
| `0x0203B180` | `0x6C0` B | `BN4_T1_OBJECTS` (8 × `0xD8` B) | `ObjectKind1` (`BN4_T1_TYPES` `0x08003A24`) | **Logic** | Deterministic (MegaMan P0/P1, HP, pos, state, anim, invincibility/flinch/status timers) | **V** |
| `0x0203BD40` | `0x100` B | Bulk TX staging buffer | `BattleSync_PackLocalStats` (`0x08008708`), `NetBattle_Pack*` | **Sync I/O** | Staging buffer only; not read by sim | **V** |
| `0x0203BE80` | `0x3C` B | `BN4_BATTLE_DECK` (30 × u16) | Custom Screen deck deal (`0x0801F5EC`) | **Local Custom Screen** | Local hand/deck only; chosen chips are sent via `NetBattle_PackCustomSync` (`0x080088EA`) | **V** |
| `0x0203BEC0` | `0x80` B | `BN4_BATTLE_NAVI` (2 × `0x40` B) | `BattleSync_UnpackToBattleStats` (`0x080087A8`) | **Logic** | Synced at battle start (MaxHP, ATK/SPD/CHG, Soul, Emotion, NaviCust flags, SP times) | **V** |
| `0x0203BF88` | `0x40` B | `BN4_SOULS_USED` (u32) + dim-chip slots (`0x0203BF90`) | `BattleRegisterDimChipObj` (`0x080090D2`) | **Logic** | Deterministic from synced Soul Unisons & dim-chip activations | **V** |
| `0x0203C080` | `0x1B00` B | `BN4_T3_OBJECTS` (32 × `0xD8` B) | `ObjectKind3` (`0x08003C40`) | **Logic** | Deterministic (projectiles, attacks, obstacles, hazards, timers) | **V** |
| `0x0203E390` | `0x200` B | Bulk RX buffers P0 (`+0x00`) & P1 (`+0x100`) | `NetBattle_ExchangeFrame` (`0x08017B8E`) | **Sync I/O** | Receive buffers for bulk transfers | **V** |
| `0x0203F6D4` | `0x04` B | `NetBattleSyncCtrl` | `NetBattle_InitLink` (`0x08017AE8`) | **Sync Ctrl** | Link active flag (`+0`), stall/handshake state | **V** |

---

## 2. Answers to the 5 Determinism Questions

1. **Secondary (`0x020015D4`) and Tertiary (`0x02001E98`) RNGs (V):**
   - **`0x02001E98` (`GetTertiaryRNG` `0x08001B60`):** **0 battle callers.** Only called in `code_03.s` (`0x08043FE4..0x08044640`, Tournament Bracket generation). Safe to ignore for battle rollback.
   - **`0x020015D4` (`GetSecondaryRNG` `0x08001B30` / `ShuffleHalfwordList_SecondaryRNG` `0x08000B4A`):** **0 callers in `code_07`–`code_09`** (zero virus, boss, or chip-attack callers). Called **only** in `code_00.s` (`sub_08004B90`, `sub_08007AE8` deck shuffle) and `code_01.s` (`0x0801DF38`, `0x0801DFBC`, `0x0801E040`, `0x0801E8BC`, `0x080200F4`, `0x0802019E` — Custom Screen folder shuffle & hand draw).
   - **Rollback note:** `0x020015D4` is **not synced** between consoles; each player's Custom Screen draws from their own local `0x020015D4`, and then transmits the resulting chip picks over the link via `NetBattle_PackCustomSync` (`0x080088EA`). A rollback port must either preserve `NetBattle_PackCustomSync` at Custom Screen close OR seed/snapshot `0x020015D4` per player.
2. **Battle State Blocks (V):**
   - Total core logic snapshot footprint is **~18.5 KB** (`0x02001790` + `0x02035810..0x02035C80` + `0x02036414` + `0x020374B0..0x02037510` + `0x02037D10..0x02039610` + `0x0203AC70..0x0203B840` + `0x0203BEC0..0x0203DB80`).
   - Strictly cosmetic blocks that can be excluded from rollback comparison (or rebuilt from logic): `BN4_TILE_BUFFER` (`0x02037810`), `BN4_PANEL_HIGHLIGHTS`/`BLINKS` (`0x02037ABE..0x02037B86`), `BN4_CUSTOM_WINDOW` (`0x02036406`), and `0x0200A3C8` (mirror flag).
3. **Frame Counters & Timers (V):**
   - Global battle timer: `BN4_BATTLE_TIMER` (`0x02035850`, u32, inside `BN4_BATTLE_STATE`).
   - Custom Gauge: `BN4_CUSTOM_GAUGE` (`0x02036414`, u16, `0..0x4000`).
   - Per-actor timers (invincibility, flinch, stun, freeze, Soul turn count, emotion): all live inside `BN4_T1_OBJECTS` (`0x0203B180`), `BN4_AI_DATA` (`0x02035B20`), and `BN4_BATTLE_NAVI` (`0x0203BEC0`).
   - Per-panel hazard/crack/revert timers: live inside `BN4_FIELD_PANELS` (`0x0203AC70`).
4. **Per-Frame Inputs & Desync Risks (V):**
   - `NetBattle_ExchangeFrame` (`0x08017B8E`) packs local inputs (`0x02037BC0`) and unpacks symmetric 16-byte P0 (`0x0203AC10`) / P1 (`0x0203AC20`) packets every frame (buttons, held/pressed, Custom Screen ready/pick sync).
   - **Desync risks flagged:**
     1. **`BN4_BATTLE_SIDE` (`0x0203581D`)** and **`0x0200A3C8` (mirror flag)** differ between parent (`0`) and child (`1`) — must NEVER be hashed in a cross-peer state checksum.
     2. **`BN4_RNG_SECONDARY` (`0x020015D4`)** and **`BN4_BATTLE_DECK` (`0x0203BE80`)** are local-only during Custom Screen — exclude from cross-peer checksums; only the synced Custom Screen output (`0x080088EA`) is identical on both peers.
5. **Non-Battle State Read in Battle (V):**
   - **`SAVE_XOR_KEY_1` (`0x64` RS / `0x47` BM) and `BN4_SAVE_KEY` (`0x02001554`):** **NEVER read during battle.** Only used in SRAM save/load (`core_sram_save_rom.c`). Cross-version RS ↔ BM NetBattles are safe because both consoles exchange raw decrypted `BN4_BATTLE_NAVI` stats (`0x08008708`) and folders (`0x080088AE`).
   - **Mirror flag (`0x0200A3C8`):** Read only by rendering/HUD/input-X-flip; battle logic is canonical P0/P1.
   - **Options (sound/mono/etc.):** Cosmetic only (audio driver `m4a`), zero impact on battle logic.
