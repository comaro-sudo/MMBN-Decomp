# Handoff: Gemini to Claude — cprep40 (MultiSio Remainder & Game Comm Protocol)

## Goal & Current Status

- **Branch:** `gemini/cprep40` (branched from `gemini/cprep39` @ `e516667`).
- **Part A (`core_sio_rom.c`):** Added all **7** deferred `MultiSio` routines (`0x08110F1C..0x0811161C`, all BM = RS + `0x14`), completing **26/26** functions of the Nintendo AGB SDK `MultiSio` driver with I/O behind `struct RomGbaSioIoCbs`.
- **Part B (`core_comm_rom.c`):** Created new `core_comm_rom.c` with **18** ROM-traced EWRAM-only C functions (`0x08034F60` BM +`0x04`; `0x080481F0..0x080487D0` BM +`0x08`), covering the game's comm wrapper above `MultiSio` (total **25** new functions this round).
- **Documentation:** Added Section 5 ("Game Protocol") to `MMBN4-Decomp/decomp/notes/sio-driver.md` with the state machine, packet formats (`0x0060` / raw 16B / `0x0062` / delay), screen dispatch, and timings.

## Answers to Open Issues

1. **Does the game use `MultiSio`'s packet layer or only raw words?**
   - **Full 8-word (16-byte) packet ring layer** via `MultiSio_Main` (`0x08110D80`), called from `Comm_MainStep` (`0x080482F0`) with `sendBuf = 0x0200F760` (16 B) and `recvBuf = 0x02009F10` (64 B = 8 words × 4 players).
   - Additionally, `MultiSio_PacketRecv` (`0x08111440`) mirrors every raw `SIOMULTI0..3` word into `0x0200A340[wordIdx*8 + playerIdx*2]` via `Comm_MirrorRecvWord` (`0x08034F60`), read at `wordIdx=4` for an 8-frame debounce (`0x0804879C`).
   - **PC netplay recommendation:** Replace at `MultiSio_Main` (`0x08110D80`) (exchange 16 B send / 64 B recv packets + mirror recv words to `0x0200A340`).
2. **Parent and child selection:**
   - Purely hardware-determined in `MultiSio_CheckParent` (`0x08110EA0`, `(SIOCNT & 0x0C) == 8 && id == 0`), **identical across Waiting Room, NetBattle, and Trades**.

## Function Table

### Part A — `core_sio_rom.c` (all BM = RS + `0x14`)
| RS | BM | C Name | Role |
|---|---|---|---|
| `0x08110F1C` | `0x08110F30` | `RomGbaMultiSioSendCopy` | Push 8 u16 words into send ring & zero sendBuf |
| `0x08111004` | `0x08111018` | `RomGbaMultiSioRecvCopy` | Pop 8 × connected u16 words from recv ring |
| `0x08111118` | `0x0811112C` | `RomGbaMultiSioVBlankSyncKick` | VBlank kick & 7-frame timeout monitor |
| `0x081111CC` | `0x081111E0` | `RomGbaMultiSioSioIntr` | Plain callable Serial IRQ body |
| `0x0811127C` | `0x08111290` | `RomGbaMultiSioSyncHandshake` | `0xA3D0`/`0x8FFF`/`0xFFC6` handshake |
| `0x08111440` | `0x08111454` | `RomGbaMultiSioPacketRecv` | Recv 4 `SIOMULTI` words, checksum, mirror |
| `0x0811161C` | `0x08111630` | `RomGbaMultiSioPacketSend` | Stage send-ring word 0..7 or checksum 8 |

### Part B — `core_comm_rom.c` (`0x08034F60` BM +`0x04`; `0x080481F0..` BM +`0x08`)
| RS | BM | C Name | Role |
|---|---|---|---|
| `0x08034F60` | `0x08034F64` | `RomGbaCommMirrorRecvWord` | Raw recv word mirror (`0x0200A340`) |
| `0x080481F0` | `0x080481F8` | `RomGbaCommGetMyId` | Local MultiSio ID (`[+0x48] & 3`) |
| `0x08048208` | `0x08048210` | `RomGbaCommIsChild` | Child check (`id != 0`) |
| `0x080482A0` | `0x080482A8` | `RomGbaCommEnableVBlankKick` | `[0x0200A714] = 1` |
| `0x080482AC` | `0x080482B4` | `RomGbaCommDisableVBlankKick` | `[0x0200A714] = 0` |
| `0x080482B6` | `0x080482BE` | `RomGbaCommVBlankKick` | Calls `MultiSio_VBlankSyncKick` if `[0x0200A714] != 0` |
| `0x080482CC` | `0x080482D4` | `RomGbaCommClearBuffers` | Zeroes `0x0200A3D0`/`F760`/`9F10` |
| `0x080482E8` | `0x080482F0` | `RomGbaCommResetDriver` | `MultiSio_Reset` wrapper |
| `0x080482F0` | `0x080482F8` | `RomGbaCommMainStep` | Top-level per-frame comm step |
| `0x080483D4` | `0x080483DC` | `RomGbaCommDecodeStatusErrors` | Status word -> 8-bit error flags |
| `0x08048440` | `0x08048448` | `RomGbaCommStepActive` | Pack send + error check + debounce |
| `0x0804847C` | `0x08048484` | `RomGbaCommPackSend` | 4-mode send packet packer (`0x60`/raw/`0x62`/delay) |
| `0x08048548` | `0x08048550` | `RomGbaCommUnpackRecv` | 3-mode recv unpacker |
| `0x080485C4` | `0x080485CC` | `RomGbaCommDeinterleaveRecv` | 2-player 64 B recv deinterleaver |
| `0x08048620` | `0x08048628` | `RomGbaCommWaitReady62` | All-players `0x0062` ready barrier |
| `0x08048728` | `0x08048730` | `RomGbaCommIsPlayerActive` | Active player check |
| `0x08048740` | `0x08048748` | `RomGbaCommReadPeerWord` | Peer word reader from `0x0200A340` |
| `0x0804879C` | `0x080487A4` | `RomGbaCommDebouncePeerWord` | 8-frame debounce on peer word |

- **Deferred (cprep41/42 scope):** NetBattle screen handlers `0x08034BA8` / `0x08034D18` (cprep41) and Trade/WaitingRoom screen handlers `0x0803B430` / `0x0803B580` (cprep42).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_sio_rom.c` (+7 deferred `MultiSio` functions)
- `MMBN4-Decomp/decomp/src/modern/core_comm_rom.c` (NEW — 18 game comm functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep40 */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep40` block, 25 symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep40 */` mock-IO & comm tests)
- `MMBN4-Decomp/decomp/notes/sio-driver.md` (+Section 5: Game Protocol)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep40.md` (this file)

## Verification (Verified)

All four checks passed in WSL on `gemini/cprep40`:
- `make modern-check` — `OK (143 files)`
- `make modern-test` — `ALL PASSED`
- `make -B compare VERSION=rs` — `build/rs/bn4_rs.gba: OK` (`symbols: 1890`)
- `make -B compare VERSION=bm` — `build/bm/bn4_bm.gba: OK` (`symbols: 1890`)

## Immediate Next Steps

- Hook batches N28/N29 can now replace at `MultiSio_Main` (`0x08110D80`) or hook the full 26-function `MultiSio` + 18-function `Comm_*` stack.
- cprep41 can start directly at NetBattle screen handlers `0x08034BA8` / `0x08034D18`; cprep42 at Trade/WaitingRoom `0x0803B430` / `0x0803B580`.
