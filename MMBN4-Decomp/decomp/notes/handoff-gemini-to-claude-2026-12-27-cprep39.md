# Handoff: Gemini to Claude — cprep39 (SIO Link Cable Driver — Nintendo AGB MultiSio)

## Goal & Current Status

- **Branch:** `gemini/cprep39` (branched from `gemini/cprep31` @ `f3e6db7`, independent of cprep32/37).
- **RE Reference Note:** [sio-driver.md](sio-driver.md) — complete register writes table, mode (`Multi-Play 16-bit`, 115,200 bps, `SIOCNT = 0x6003`, `RCNT = 0`), Timer 3 cadence (`8,448` cycles / ~503 µs), IRQ vector locations (`crt0.s:127-128`), and EWRAM buffer map (`0x02010D00`, `0x998` B).
- **Open Issues Answered:**
  1. **Library:** Nintendo AGB SDK **`MultiSio`** (26 functions `0x08110C08..0x08111864`, all `BM = RS + 0x14`).
  2. **Wireless / e-Reader / JOY Bus:** None (zero references to `0x04000140..0x04000158`).
- **New C file:** `MMBN4-Decomp/decomp/src/modern/core_sio_rom.c` (**19 ROM-traced functions**, all GBA I/O accesses abstracted via `struct RomGbaSioIoCbs` callbacks; zero host pointers; zero cross-file C dependencies).
- **Deferred (7 larger packet/IRQ-body routines for cprep40):** `0x08110F1C` (send copy), `0x08111004` (recv copy), `0x08111118` (VBlank sync kick), `0x081111CC` (`MultiSio_SioIntr` body), `0x0811127C` (sync handshake), `0x08111440` (packet recv), `0x0811161C` (packet send).

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_sio_rom.c` (NEW — 19 functions, all BM = RS + 0x14)
- `MMBN4-Decomp/decomp/notes/sio-driver.md` (NEW — RE reference for cprep40–43)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+`/* cprep39 */` block)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+`# cprep39` block, 20 symbols)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`/* cprep39 */` mock-IO test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep39.md` (this file)

## Verification (Verified)

All four required checks passed on WSL (`Ubuntu-24.04`):
- `make modern-check`: **OK (142 files)**
- `make modern-test`: **ALL PASSED** (zero warnings with `-O2 -Wall -Wextra -Werror`)
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1866 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1866 symbols)
