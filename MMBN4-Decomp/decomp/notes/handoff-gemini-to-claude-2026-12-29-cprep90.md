# Handoff: Gemini to Claude — cprep90 (`core_obj_helper_rom.c`)

Written 2026-12-29 by Gemini. Branch: `gemini/cprep90` (base `c520b9b`).

## Goal & Current Status

Implemented all 15 `code_06`–`code_10` object and effect helper functions in `decomp/src/modern/core_obj_helper_rom.c`, declared them in `decomp/include/modern_api.h` (`/* cprep90 */`), and added unit tests + call-order/call-count checks in `decomp/tests/test_modern.c`.

### Verified
- All 15 functions traced directly against `asm/code_06.s`, `asm/code_07.s`, `asm/code_09.s`, and `asm/code_10.s`, and verified with `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, and `make -B compare VERSION=bm`.

### Tentative
- None.

## Function Summary, Signature Fixes & Register Outputs

| RS | BM | C Name | Signature / Fix Notes | Return / Register Outputs |
|---|---|---|---|---|
| `0x080B52E4` | `0x080B52F0` | `RomGbaHeldChipTest` | Leaf `(ewram, r5)`. | `r0`: `(s32)(s16)[r5+0x2A] + 1` (`0` if `-1`). |
| `0x080B54D0` | `0x080B54DC` | `RomGbaHeldChipLoadAttackRegsCb` | Added `rom`, `romSize`, and output struct `RomGbaHeldChipAttackRegs` for `r0,r1,r2,r4,r6,r7`. | Populates `r0` (col), `r1` (row), `r2` (`[chip+4]`), `r4` (`[chip+0x10]`), `r6` (`([chip+0xA]<<16)+[chip+0x1A]`), `r7` (chipId). |
| `0x080C502C` | `0x080C5038` | `RomGbaObjSpawn47ClearFlag4Cb` | Dropped unused `r1,r2,r4` (callee `sub_080E70D6` uses `r3=0,r5,r6`). | `r0`: spawned object EWRAM addr or `0`. |
| `0x080A5150` | `0x080A515C` | `RomGbaObjStepAndNotifyCF7CCb` | Dropped unused `slAddr`; added live `r0` (`flag`) missed by register scan. | `void`. |
| `0x080A6C6C` | `0x080A6C78` | `RomGbaOverworldNpcSetStateOrPending` | Leaf `(ewram, newState, r5)`. | `void`. |
| `0x080A6E64` | `0x080A6E70` | `RomGbaPlayerNpcClearField0C` | Leaf `(ewram, slAddr)`. | `void`. |
| `0x080A6F7A` | `0x080A6F86` | `RomGbaOverworldStateGetField1A` | Leaf `(ewram, slAddr)`. | `r0`: byte `[[sl+0x40]+0x1A]` (sets Z flag). |
| `0x080A8E92` | `0x080A8E9E` | `RomGbaOverworldNpcFindById` | Leaf `(ewram, targetId)`. | `r0`: matching NPC EWRAM addr (`0x02006140 + i*0xD8`) or `0`. |
| `0x0809DE74` | `0x0809DE80` | `RomGbaCutsceneBoxDrawCb` | Dropped unused `rom`/`romSize`; takes RS/BM `tilemap1Addr`, `tilemap2Addr`, `extraAddr`. | `void`. |
| `0x0809F244` | `0x0809F250` | `RomGbaEventFlagCountRange436Cb` | Embedded `dat_0809F0B4` (`{0,3,6,9}`, identical in RS/BM). | Returns count + base (asm leaves result in `r4`). |
| `0x0809F278` | `0x0809F284` | `RomGbaEventFlagCountRange159Cb` | Embedded `dat_0809F2F4` (`{4,5,6,12}`), `dat_0809F2A8`, `dat_0809F0B8` (identical in RS/BM). | Returns count + base (asm leaves result in `r4`). |
| `0x08107F98` | `0x08107FA4` | `RomGbaLerpHalfStep` | Pure math leaf `(s32 cur, s32 target)`; dropped unused `ewram`. | `r0`: stepped value or `cur`. |
| `0x081093B8` | `0x081093C4` | `RomGbaSpriteSet3DigitSubOamMaskCb` | Routes BIOS `svc #6` through `biosDivRem` callback and `0x08002FF8` through `setSubOamMask`. | `void`. |
| `0x0810C420` | `0x0810C434` | `RomGbaObjInitSpriteRowCb` | Dropped unused `rom`/`romSize`/`r0`; embedded 8-entry `dat_0810C454` (`0x00..0x70`). | `void`. |
| `0x0810CD98` | `0x0810CDAC` | `RomGbaSlotTable14C0GetByte1` | Leaf `(ewram, idx)`. | `r0`: byte at `0x020014C0 + idx*4 + 1`. |

## Modified & Relevant Files
- `MMBN4-Decomp/decomp/src/modern/core_obj_helper_rom.c` (new)
- `MMBN4-Decomp/decomp/include/modern_api.h` (appended `/* cprep90 */`)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (appended `tc90_*` and `{ /* cprep90 */ }`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-29-cprep90.md` (new)

## Open Issues / Blockers
- None.

## Immediate Next Steps
- Merge `gemini/cprep90` after `cprep66`–`cprep74` and hook the 15 functions in the PC port.
