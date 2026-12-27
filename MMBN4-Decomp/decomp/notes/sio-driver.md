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
