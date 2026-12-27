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
