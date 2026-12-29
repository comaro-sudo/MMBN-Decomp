# Handoff: Gemini to Claude — cprep70 (2026-12-28)

## Goal & Current Status
Implemented all **12 functions** for `cprep70` (tournament callees in callback form) in `decomp/src/modern/core_tourney_calls_rom.c` on branch `gemini/cprep70` (branched from `c520b9b`). Existing `core_tournament_rom.c` functions were left untouched.

## Function Table
| RS Addr | BM Addr | C Function | Notes |
|---|---|---|---|
| `0x08044058` | `0x08044060` | `RomGbaTourneyFillEntrantsCb` | All 6 `bl` sites routed through `RomGbaTourneyFillCalls` |
| `0x080442EC` | `0x080442F4` | `RomGbaTourneyDrawBracketCb` | All 20 `bl` sites (`HalfwordFill`, `TestEventFlagHL`, `GetTertiaryRNG`, `0x080445E4`, `CopyBytes`) through `RomGbaTourneyDrawCalls` |
| `0x080445E4` | `0x080445EC` | `RomGbaTourneyAppendIfAbsent` | Leaf; live inputs: `r0=id`, `r2=*ioCnt`, `r4=dstBuf`, `r7=checkBuf` |
| `0x080448C0` | `0x080448C8` | `RomGbaFreeTourneySetupCb` | `0x080448A8`, `GetPositiveSignedRNG`, `svc #6` (`biosDivRem`), `0x08044974` |
| `0x080448A8` | `0x080448B0` | `RomGbaFreeTourneyClearCb` | `ZeroFillByEightWords(0x020015E0, 0x20)` + `[+2]=0xFF, [+3]=0xFF` |
| `0x08044974` | `0x0804497C` | `RomGbaFreeTourneySetSlot` | Leaf; `0x020014C0 + slotIdx*4` |
| `0x0804489C` | `0x080448A4` | `RomGbaFreeTourneyClear489CCb` | `ZeroFillByEightWords(0x020015E0, 0x20)` |
| `0x080057C8` | `0x080057C8` | `RomGbaOpenFreeBracketCb` | Returns `0` (Z=1) if empty, `1` (Z=0) if opened |
| `0x08043FE4` | `0x08043FEC` | `RomGbaTourneyPickSoulPairCb` | `isBlueMoon` selects BM vs RS soul pair table |
| `0x0804480C` | `0x08044814` | `RomGbaTourneySoulPairSwapCb` | Returns `r4` (`0` -> Z=1, `1` -> Z=0) |
| `0x08044640` | `0x08044648` | `RomGbaTourneyAdvanceRoundCb` | EWRAM callback form (`HalfwordFill`, `GetTertiaryRNG`) |
| `0x08044744` | `0x0804474C` | `RomGbaTourneyNextOpponentCb` | EWRAM callback form (`GetPlaythrough`), writes `[[sl+0x44]+0x0A]` |

## Verification
All 4 checks run and pass: `make modern-check`, `make modern-test` (verified byte-identical against `RomGbaTourneyFillEntrants`, `RomGbaTourneyDrawBracket`, and `RomGbaFreeTourneySetup` for fixed RNG), `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.
