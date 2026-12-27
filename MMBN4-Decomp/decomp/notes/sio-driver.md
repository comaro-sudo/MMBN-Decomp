# MMBN4 SIO (Link Cable) Driver Reference (`MultiSio`, `code_10.s`)

Verified from US Red Sun (`0x08110C08..0x08111864`) and US Blue Moon (all `BM = RS + 0x14`).

## 1. Library & Mode
- **Library:** Nintendo AGB SDK **`MultiSio`** (16-bit Multi-Play SIO, 4-player capable, **no JOY Bus / e-Reader** — zero references to `0x04000140..0x04000158`).
- **Mode:** 16-bit Multi-Play at **115,200 bps** (`RCNT = 0x0000`, `SIOCNT = 0x6003` = Multi-Play `0x2000` | IRQ enable `0x4000` | baud `0x0003`).
- **Same mode across Waiting Room, NetBattle, and Trades** (single `MultiSio_Init` at `0x08110C88`).

## 2. Interrupts & Timing (Rollback / Netplay Reference)
- **IRQ Vectors (`crt0.s:127-128`):** Serial IRQ (`0x081111CC` `MultiSio_SioIntr`) and Timer 3 IRQ (`0x081111BC` `MultiSio_TimerIntr`).
- **Timer 3 cadence (parent only):** `TM3CNT_L = 0xFF7C` (132 ticks), `TM3CNT_H = 0x0041` (`/64` prescaler + IRQ; bit 7 `0x80` toggled per packet). Period = `132 × 64 = 8,448` CPU cycles (~503 µs).
- **Error threshold:** `MultiSio_HasLinkError` (`0x08111850`) trips when `[0x02010CF0]` (send errors) > 5 OR `[0x02010CF4]` (recv errors) > 5.

## 3. Register Writes Table
| Register | Address | Value Written | Function (RS / BM) | When |
|---|---|---|---|---|
| `REG_RCNT` | `0x04000134` | `0x0000` | `MultiSio_Init` (`0x08110C88` / `+0x14`) | Enter Multi-Play mode |
| `REG_SIOCNT` | `0x04000128` | `0x2000` then `\|= 0x4003` (`0x6003`) | `MultiSio_Init` | 16-bit Multi-Play, 115200 bps, IRQ on |
| `REG_SIOCNT` | `0x04000128` | `0x2000` | `MultiSio_Disable` (`0x08110C08`) | Disable link |
| `REG_SIOCNT` | `0x04000128` | `\|= 0x0080` | `MultiSio_StartTransfer` (`0x0811126C`) | Parent triggers transfer |
| `REG_SIOMLT_SEND` | `0x0400012A` | `0x0000` | `MultiSio_Init` / `MultiSio_Main` state 2 cmd 2 | Clear outgoing word |
| `REG_SIOMULTI0..3` | `0x04000120..27` | `0x00000000` × 2 | `MultiSio_Init` | Clear incoming words |
| `REG_TM3CNT_L` | `0x0400010C` | `0xFF7C` | `MultiSio_TimerInit` / `MultiSio_TimerStop` | Reload 132-tick cadence |
| `REG_TM3CNT_H` | `0x0400010E` | `0x0000` / `0x0041` / `\|=0x80` / `&=0xFF7F` | `Disable` / `TimerInit` / `TimerRestart` / `TimerStop` | Control Timer 3 |
| `REG_IE` | `0x04000200` | `&= 0xFF3F` / `\|= 0x0080` / `\|= 0x0040` | `Disable` / `Init` / `TimerInit` | Toggle Serial (bit 7) & Timer 3 (bit 6) IRQs |
| `REG_IF` | `0x04000202` | `0x00C0` | `MultiSio_Disable` | Ack Timer 3 + Serial IRQs |

## 4. EWRAM Buffer Map
| Address | Size | Purpose |
|---|---|---|
| `0x020078B0..0x020078BC` | 12 B | Saved `REG_IME` (`+0`) & IRQ scratch flags (`+2,+3,+5,+6,+8,+A`) |
| `0x02010CF0` / `0x02010CF4` | 1 B each | Send / Recv error counters (`> 5` => error) |
| `0x02010CF8` | 4 B | Saved transfer state |
| `0x02010CFC` | 1 B | Retry / frame counter |
| `0x02010D00` | `0x998` B | `MultiSioArea`: `+0` type (0=child/8=parent), `+1` state (0..4), `+2` id (0..3), `+3` connected, `+0x28/+0x29` send/recv idx, `+0x2A..2D` player status, `+0x30` send ring (`8×30 u16`, idle `0xEFFF`), `+0x210/+0x211` send rd/wr idx, `+0x214` (`0x02010F14`) recv ring (`4×8×30 u16`, idle `0xEFFF`), `+0x994/+0x995` recv rd/wr idx |

## 5. Game Protocol (`Comm_*`, `code_03.s` `0x080481F0..0x080487D0`, BM = RS + `0x08`)

### Replacement Level Answer
- **BN4 uses `MultiSio`'s full 8-word (16-byte) packet ring layer (`MultiSio_Main` `0x08110D80`), NOT raw single words.**
- `Comm_MainStep` (`0x080482F0`) passes `sendBuf = 0x0200F760` (16 B = 8 × `u16`) and `recvBuf = 0x02009F10` (64 B = 8 words × 4 players × `u16`) to `MultiSio_Main`.
- In addition, `MultiSio_PacketRecv` (`0x08111440`) mirrors every raw `SIOMULTI0..3` word into `0x0200A340[wordIdx*8 + playerIdx*2]` via `Comm_MirrorRecvWord` (`0x08034F60`, BM + `0x04`), which `Comm_ReadPeerWord` (`0x08048740`) reads at `wordIdx = 4` for an 8-frame debounce (`0x0804879C`).
- **Recommendation for PC netplay:** Replace at `MultiSio_Main` (`0x08110D80`) (exchange 16-byte send packets / 64-byte recv packets + mirror recv words to `0x0200A340`). This covers Waiting Room, NetBattle, and Trades uniformly without emulating Timer 3 or `SIOCNT`.

### Parent / Child Selection
- **Purely hardware/cable-determined in `MultiSio` (identical across every screen):** `MultiSio_CheckParent` (`0x08110EA0`) checks `(SIOCNT & 0x0C) == 8 && id == 0` (SI terminal low = Parent/P0, SI terminal high = Child/P1..P3).

### State Machine & Timings
| Stage | `MultiSio` State (`[0x02010D01]`) | `CommState` (`0x0200A3D0`) | What It Sends / Waits For | Timeout / Cadence |
|---|---|---|---|---|
| **Idle / Reset** | `0` -> `1` | `Comm_ClearBuffers` + `Comm_ResetDriver` | Zeroes `0x0200A3D0` (0x58 B), `0x0200F760` (0x10 B), `0x02009F10` (0x40 B) | Immediate |
| **Connect & Handshake** | `1` -> `2` (`SyncHandshake` `0x0811127C`) | `[+6]=1` (after `[+0xC]` countdown if event flag `0x118B` set) | Exchanges `0xA3D0` (idle), `0x8FFF` (ready `[+0x10]=1`), or `0xFFC6`; requires `connected >= 2` stable across 2 ticks + P0 == `0x8FFF` | **7 VBlanks** (`[0x020078B2] > 6` in `MultiSio_VBlankSyncKick` `0x08111118`) -> disconnect (`[+0x15]=2`) |
| **Session Header** | `3` (parent start) -> `4` (active) | `txMode=0` (`0x080484B0`), `rxMode=0` (`0x08048570`) | Word 0 = `0x0060`, Word 1 = `[+0xA]`, Words 2–3 = `[+0x1C]`, Words 4–5 = `[+0x20]`, Words 6–7 = `[+0x44]` | 1 packet per frame (8 words + checksum = 9 Timer 3 ticks = ~4.53 ms) |
| **Active Payload** | `4` (active) | `txMode=4` (`0x080484F0`), `rxMode=4` (`0x080485C4` or screen handler) | 16-byte raw payload from `[comm+0x34]`; deinterleaved into `[comm+0x38]` / `[comm+0x3C]` | 8-frame debounce on peer word 4 (`0x0804879C`) |
| **Ready Barrier** | `4` (active) | `txMode=8` (`0x08048518`), `rxMode=8` (`0x08048620`) | Word 0 = `0x0062`, Word 1 = `[+0xA]`, Word 2 = `[+0x1C]`; sets `[comm+8]=1` when all active players send `0x0062` | Decrements `[comm+0xC]` each frame after ready |
| **Delay / Cooldown** | `4` (active) | `txMode=0xC` (`0x08048528`) | Sends 8 zero words while decrementing `[comm+0x54]` -> switches to `txMode=4` when 0 | `[comm+0x54]` frames |
| **Error / Disconnect** | `MultiSio_HasLinkError` (`>5` errors) or status bits 16..22 | `Comm_MainStep` returns `4` (fatal) or `8` (transient) or `0x10` (screen abort) | Screen callers (`WaitingRoom*`, NetBattle, Trade) abort session, call `Comm_ClearBuffers` + `MultiSio_Disable`, and display the link-error dialogue | Immediate on `res == 4` or `> 5` errors |

### Screen Dispatch (`CommState[+2]`)
- `rxMode=0` (`dat_08048584`): `1` -> `0x08034BA8` (NetBattle), `2` -> `0x0803B430` (Trade/Waiting Room), `0/3/4` -> noop (`0x08048598`).
- `rxMode=4` (`dat_080485B0`): `1` -> `0x08034D18` (NetBattle payload — cprep41 entry point), `2` -> `0x0803B580` (Trade payload — cprep42 entry point), `0/3/4` -> `Comm_DeinterleaveRecv` (`0x080485C4`).

## 6. Trades & Waiting Room (`core_trade_rom.c`, `code_03.s` `0x0803F15C..0x0803FA90`, `0x08044618..0x08044B40`, BM = RS + `0x08`)

### Answers to Open Issues
1. **Chip-trade anti-cheat key (`WriteChipKey` `0x080063B4`):** **Yes, re-signed on the receiving console.** When a traded chip is added to the pack (`code_01.s:15552`/`15582`/`15629`/`16350`), the receiver calls `WriteChipKey` (`0x080063B4`) with its own version's XOR key (RS `0x64` / BM `0x47`), so RS ↔ BM chip trades pass anti-cheat cleanly.
2. **Cross-version Soul Navis in Waiting Room:** **Yes — by design.** `WaitingRoomValidateIncomingNavi` (`0x0803F9B0`) validates against the 12-entry table `dat_0803FA84` covering all 6 RS + 6 BM Soul Navis (`0x84, 0x90, 0x9C, 0xA8, 0x80, 0x88, 0xA0, 0xAC, 0x94, 0x8C, 0x98, 0xA4`), allowing up to 2 copies per Navi (rejecting duplicate `(trainerId, enemyId)` with `0xF4`, cap exceeded or invalid ID with `0xF2`, full 7-slot room with `0xF3`). Received Navis are stored in `0x020014F0` (7 × 2 B `{slot1, naviIdx}`) and mirrored to `BN4_TRADED_NAVIS` (`0x02006F40`) by `SyncTradedNavisToPool` (`0x0803F948`).

### Waiting Room Traded-Navi Packet Offsets (`[state+0x38]`)
| Header Offset | Size | Payload Copied By `WaitingRoomReceiveTradedNavi` (`0x0803FA90`) | Destination |
|---|---|---|---|
| `+0x02` (`u16` off) | `0x40` B | Traded Navi's NaviCust data | `[sl+0x78] + slot1 * 0x40` |
| `+0x04` (`u16` off) | `0xE0` B | Traded Navi's Folder | `[sl+0x7C] + slot1 * 0xE0` |
| `+0x06` (`u16` off) | `0x2C` B | Traded Navi's Stats/Record | `0x02007230 + slot1 * 0x2C` |
| `+0x08` (`u16` off) | `4` B | Sender Trainer ID | `[sl+0x44] + 0x70 + slot1 * 4` |
| `+0x0A` (`u16` off) | `1` B | Incoming Soul Navi Enemy ID (`dat_0803FA84`) | Mapped to `0..11` -> `0x020014F0 + (slot1-1)*2 + 1` |
| `+0x0C` (`u16` off) | `0x2C` B | Traded Navi's Extra/Name data | `0x02037C80 + slot1 * 0x2C` |

### Patch Interactions
- **`wp_b6_waiting_room_guard.asm`:** Patches the first 8 bytes of `WaitingRoomReceiveTradedNavi` (`0x0803FA90` / BM `0x0803FA98`) to validate `1 <= r6 <= 7` before `(r6 - 1) * 2`, returning `r0 = 1` on invalid slot. Vanilla C keeps the vanilla control flow (with host `ew_ok` safety).
- **`wp_d4_free_tournament.asm` / `wp_b1_friendly_matches.asm`:** Read `BN4_TRADED_NAVIS` (`0x02006F40`) / `IsNaviTraded` (`0x08044618`) / `FreeTournamentClassifyEntrant` (`0x08044AFC`) without altering their vanilla code.

## 6. NetBattle Sync (`core_netbattle_rom.c`, `0x08006BFC..0x08008A22`, `0x08017AE8..0x08017C64`, RS == BM)

### Answers to Open Issues
1. **Symmetric vs. Parent-driven:** **Symmetric lockstep at the game layer.** Every frame, BOTH consoles pack their own 16-byte packet at `0x02037BC0`, call `Comm_MainStep` (`0x080482F0`), and unpack BOTH P0 (`0x0203AC10`) and P1 (`0x0203AC20`) into `sub_08007964(side, keys)`. Only the underlying `MultiSio` wire framing is Timer-3-paced by P0.
2. **RNG Seed:** **Parent's `BN4_RNG_PRIMARY` (`0x02001790`) is synced at battle start** (NOT a fixed constant). `BattleSync_PackLocalStats` (`0x08008708`) packs `0x02001790` into bulk word 1; once both sides receive magic `0x12345678`, `BattleSync_UnpackToBattleStats` (`0x080087A8`) writes **P0's** `0x0203E394` into `0x02001790` on both consoles. `BN4_RNG_SECONDARY` (`0x020015D4`, visual) and `eTertiaryRngSeed` (`0x02001E98`) are not synced.

### Per-Frame 16-Byte Packet (`0x02037BC0` send / `0x0203AC10` P0 recv / `0x0203AC20` P1 recv)
| Offset | Size | Field | Unpack Target |
|---|---|---|---|
| `+0x00` | `u16` | Held keypad bitmask (`[sl+4]+0`; `keys & 0xFC00` != 0 marks valid packet) | `sub_08007964(side, keys)` |
| `+0x02` | `s8` | Piggybacked bulk-transfer word index (`count-1..0`, or `-1` idle) | Index into `0x0203E390` (P0) / `0x0203E490` (P1) |
| `+0x04` | `u32` | Bulk-transfer payload word (`[0x0203BD40 + idx*4]`) | `[0x0203E390 + idx*4]` / `[0x0203E490 + idx*4]` |
| `+0x08` | `u8` | Local battle state (`[battleState+0x11]`) | `[battleState+0x14]` (P0) / `[battleState+0x15]` (P1) |
| `+0x0A` | `u16` | Debounced peer word (`[0x0200A3D0+0x16]`) | `sideRecord[side]+0x2C` (`0x020374DC` / `0x0203768C`) |
| `+0x0C` | `u16` | `MultiSio_GetSendErrCount` (`0x02010CF0`) | Telemetry |
| `+0x0E` | `u16` | `MultiSio_GetRecvErrCount` (`0x02010CF4`) | Telemetry |

### Stall Rule & Turn Sequence
- **Late/transient frame (`commStatus == 8`):** `RomGbaNetBattleExchangeFrame` (`0x08017B8E`) skips unpacking both sides (frame stalls/repeats local pack) until next valid frame (`commStatus == 2`).
- **Disconnect (`commStatus == 4`):** Triggered by `MultiSio` 7-VBlank timeout (`0x08111118`), `>5` errors (`0x08111850`), or P0/P3 missing in mode `0x47` (`0x08017B20`) -> battle aborts.
- **Battle Start & Turn Sequence:**
  1. `0x08006BF0`: `RomGbaNetBattleInitLink` (`0x08017AE8`) activates link (`[0x0203F6D4] = 1`).
  2. `0x08006BFC`: `RomGbaNetBattleAssignLocalSide` sets `[battleState+0xD]` & mirror flag `0x0200A3C8` (`0`=P0, `1`=P1), then `BattleSync_PackLocalStats` (`0x08008708`) queues stats + `0x02001790` RNG with magic `0x12345678`.
  3. `0x08006C24`: Waits for `CheckSyncMagic(0x12345678)` -> unpacks stats & P0 RNG (`0x080087A8`) -> `PackFolderSync` (`0x080088AE`, magic `0x23456789`, `0x39` words = 57 frames).
  4. `0x08006C48`: Waits for `CheckSyncMagic(0x23456789)` -> unpacks both 0xE0-byte folders (`0x080088CA`) -> enters battle loop.
  5. **Each Custom Screen / Turn:** `PackCustomSync` (`0x080088EA`, `0x25` words = 37 frames) exchanges selected chips & hand state; combat frames run 1:1 lockstep via `0x08017B20` + `0x08017B8E`.
  6. **Cross-version (RS ↔ BM):** Chip IDs in `0x020358B0`/`5990` and Soul IDs in `BattleSync_PackLocalStats` are transmitted raw (no XOR chip key `0x64`/`0x47` in battle packets — chip key is save-only).
- **Patch interaction (`wp_b1_friendly_matches.asm`):** WP-B1 launches offline friendly matches (`mode 0x3D < 0x46`) and does NOT touch any `0x08006BFC..0x08008A22` or `0x08017AE8..0x08017C64` address.
