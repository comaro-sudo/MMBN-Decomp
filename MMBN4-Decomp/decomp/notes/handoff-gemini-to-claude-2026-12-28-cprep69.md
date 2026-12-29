# Handoff: Gemini to Claude — cprep69 (2026-12-28)

## Goal & Current Status
Implemented all **12 functions** for `cprep69` (`NaviCustCompileBugs`, all 5 passes, neighbor collector, shape rotate, cell getter, clear bug, and `ValidateRegChipMb`) in `decomp/src/modern/core_navicust_compile_calls_rom.c` on branch `gemini/cprep69` (branched from `c520b9b`).

## Function Table
| RS Addr | BM Addr | C Function | Notes |
|---|---|---|---|
| `0x08047344` | `0x0804734C` | `RomGbaNaviCustCompileBugsCb` | 4 `ZeroFillByByte` (`ip`, `0x02007878`, `0x02007838`, `0x02007858`) + 5 passes with live `ip = [sl+0x64]` |
| `0x080473D4` | `0x080473DC` | `RomGbaNaviCustBugPass73D4Cb` | Command-line row (`y=2`, `x=4..0`), `seen[5]`, `0x02007858`/`0x02007878` |
| `0x08047458` | `0x08047460` | `RomGbaNaviCustBugPass7458Cb` | Off-command-line solid-program bug check, writes `0x02007838` |
| `0x080474CC` | `0x080474D4` | `RomGbaNaviCustBugPass74CCCb` | 25 slots, `ZeroFillByByte(0x02007818, 0x19)`, 4x `CollectNeighbors` + `Pass753C` |
| `0x0804753C` | `0x08047544` | `RomGbaNaviCustBugPass753CCb` | Compares colors of collected neighbors in `0x02007818` |
| `0x08047588` | `0x08047590` | `RomGbaNaviCustCollectNeighborsCb` | Live regs: `r0=progId`, `r1=cx`, `r2=cy`, `r3=rot`, `r6=selfIdx`, `r8=*ioR8`, `sb=listBase` |
| `0x08047614` | `0x0804761C` | `RomGbaNaviCustBugPass7614Cb` | `progId >> 2 == 0x17` bug pass |
| `0x08047644` | `0x0804764C` | `RomGbaNaviCustBugPass7644` | Leaf; `[gs+0x14] > 4` (+1 for 5, +2 for >=6 on bugs 1 & 3) |
| `0x08047006` | `0x0804700E` | `RomGbaNaviCustRotateShapeCb` | Indirect rotate via `dat_08047090` into `0x0200A5E0`; returns `r7 = 0x0200A5E0` |
| `0x08046F68` | `0x08046F70` | `RomGbaNaviCustGetCell` | Leaf; `[[sl+0x5C] + y*5 + x]` |
| `0x080476EC` | `0x080476F4` | `RomGbaNaviCustClearBug` | Leaf; `[[sl+0x64] + bugId] = 0` |
| `0x08042F60` | `0x08042F68` | `RomGbaNaviCustValidateRegChipMbCb` | Callback form using `varGet8(0x11)` and `getChip(chipId)` |

## Verification
All 4 checks run and pass: `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
