# Handoff: Gemini to Claude — cprep18 (2026-12-27)

## Goal & Current Status

Completed all parts of `handoff-claude-to-gemini-2026-12-27-cprep18.md` on branch **`gemini/cprep18`** (branched from `gemini/cprep17` @ `21584c4`):

- **Part A (C for slot-8/9 owners & hand-size init):** Added 5 EWRAM-only functions to `decomp/src/modern/core_custom_screen_rom.c` (no new `.c` file; zero new cross-file C dependencies), prototypes in `decomp/include/modern_api.h`, and edge tests in `decomp/tests/test_modern.c` exercising `RomCustomDealHandFromDeck` with hand sizes **8, 9, and 10**, **NumberSoul (`0x08`)**, **JunkSoul (`0x0A`)**, **SearchSoul (`0x04`)**, and **DarkChips ON/OFF**. The tests explicitly verify the vanilla overwrite of slots 8 & 9 whenever hand size > 8 outside NumberSoul.
- **Part B (Library completion):** Verified `GetCompletionStars` (`0x08000D28`) and all 5 library counters (`0x080373A8..0x080374F0`, BM `+8`), added missing `GetLibraryCountSecret` (`0x080374B0`/`0x080374B8`) to `names.txt`, and documented the exact Standard + Mega completion check for WP-D7 `Custom3`. (`core_library_rom.c` already has full ROM-traced C and `modern-test` coverage for all 6 routines.)
- **Part C (var `0x12` → battle NaviStat `0x12`):** Traced the full path (`BattleSync_PackLocalStats` `0x08008708` → `BattleSync_UnpackToBattleStats` `0x080087A8`, both RS == BM). **Confirmed: ZERO clamp on byte `+0x12`.**
- **Optional (Open Issues 1):** Renamed `SetNaviStat8`/`GetNaviStat8` (`0x0800D78A`/`0x0800D792`) to `NaviCustVarSet8`/`NaviCustVarGet8` in `names.txt`.
- **CLAUDE-tagged `names.txt` line restored:** Restored `BN4_FLAGS_8106760`'s original description (`32-byte flag array, 3 bytes of 3`) which had been accidentally reworded in cprep17.

## Key Decisions & Constraints

- **No new `.c` files added** (`ports/pc/CMakeLists.txt` needs no changes).
- **No new cross-file C dependencies added** (`core_custom_screen_rom.c` uses local helpers and `RomCustomTilemapFillRect` / `RomBattleGetModeFlags` already used in the same file).
- **Why only the hand-size block of `CustomScreen_Init` (`0x0801DC28`) was ported:** `0x0801DC28` calls unhooked battle/GFX routines (`0x08015B9E`, `0x080159A6`, `0x08016734`) and queues multiple VRAM/palette DMAs (`0x0801DE58`, `0x0801F674`, `0x0801F728`, `0x0801E0D4`). The pure EWRAM blocks (`RomCustomInitHandSize` `0x0801DC90..0x0801DCB4` and `RomCustomInitSearchSoulShuffle` `0x0801DD18..0x0801DD46`) are ported cleanly with exact ROM parity.
- **No ROM bytes committed; LF line endings; `ports/`, `patch/`, `docs/`, `plan/` untouched.**

---

## Part A: Slot-8/9 Owners C (`core_custom_screen_rom.c`)

| C Function | ROM Addr (RS == BM) | Scope / Hardware writes |
|---|---|---|
| `RomCustomInitHandSize` | `0x0801DC90..0x0801DCB4` | NumberSoul (`form==8`) → 10; tutorial (`0x40..0x43`) → 5; else `0x0203BEC0[side][0x12]` (no cap). EWRAM only. |
| `RomCustomInitSearchSoulShuffle` | `0x0801DD18..0x0801DD46` | If `form==4`: sets `+0x31=+0x33=9`, `+0x1A=3`, `+0x13=0`, fills 4×3 tile rect `(7,0x10)` in `0x02036170`. EWRAM only. |
| `RomCustomCheckDarkChips` | `0x0801DE90` | Tests flags `0x0074` / `0x0416`, opponent IDs (`0x08007E6E`), emotion, frame clock (`0x08007BE4`), turn; clamps `+0x11` to 8 **only if `form==8`**, then calls `RomCustomSpawnDarkChips`. EWRAM only. |
| `RomCustomSpawnDarkChips` | `0x0801DF38` | Reads ROM pick tables via `0x0801DF9C` (6 ptrs → `0x0801EBB0..0x0801ECF0`), writes `[r5+6]`, `[r5+8]`, and `0x2106`/`0x2108` into `+0x30..+0x33` (respects `0x0203F6D0` count 9/10). EWRAM + ROM read only. |
| `RomCustomSpawnJunkSoulChips` | `0x0801DFBC` (+`0x0801E040`, `0x0801E064`) | Shuffles `0x0203DB70` (`[0x020364A8]` entries), picks 1–2 weighted recycled chips by class & HP%, writes `0x11xx` into `+0x30`/`+0x32`. EWRAM only. |

---

## Part B: Library Completion for WP-D7 `Custom3`

| Routine | RS | BM | What it reads | Vanilla total | RS vs BM diff? |
|---|---|---|---|---|---|
| `GetCompletionStars` | `0x08000D28` | `0x08000D28` | Calls the 4 counters below + story/Soul/BassXX flags | Returns `r0` = count, `r1` = bitmask (`0x20` Std, `0x10` Mega) | Only Soul flag list at `0x08000DB4` differs (`0x17..0x1C` vs `0x1D..0x22`) |
| `GetLibraryCountStandard` | `0x080373A8` | `0x080373B0` | Flags `0x16C0..0x17FF`, `(flags09 & 0x40)`, `!(flags16 & 1)`, `class == 0` | **150 (`0x96`)** | Identical logic & total (**150** in both) |
| `GetLibraryCountMega` | `0x080373F0` | `0x080373F8` | Flags `0x16C0..0x17FF`, `(flags09 & 0x40)`, `!(flags16 & 1)`, excludes BM-only (`& 8`) in RS / RS-only (`& 4`) in BM, `class == 1` | **60 (`0x3C`)** | Version filter differs, **total is 60 in BOTH RS and BM** |
| `GetLibraryCountGiga` | `0x08037450` | `0x08037458` | Same version filter, `class == 2` | **5** | Version filter differs, total 5 in both |
| `GetLibraryCountSecret` | `0x080374B0` | `0x080374B8` | `(flags09 & 0x40)`, `(flags16 & 1)` | — | Newly named in `names.txt` |
| `GetLibraryCountPA` | `0x080374F0` | `0x080374F8` | Flags `0x1800..0x181D` (30 PAs) | **30 (`0x1E`)** | Identical |

### Exact unlock call for Claude's WP-D7 `Custom3`
- **Standard complete:** `bl GetLibraryCountStandard` (`0x080373A8` RS / `0x080373B0` BM); `cmp r0, #150` (`0x96`) — use **`>= 150`** (`bge`) for safety against any added chips (vanilla star check uses `== 150`).
- **Mega complete:** `bl GetLibraryCountMega` (`0x080373F0` RS / `0x080373F8` BM); `cmp r0, #60` (`0x3C`) — use **`>= 60`** (`bge`) in both RS and BM (same total 60 in both versions; `>= 60` also stays safe if Violet Eclipse registers opposite-version Mega chips).
- *(Alternative one-call check: `bl GetCompletionStars` (`0x08000D28`) and test `(r1 & 0x30) == 0x30`, which checks exact `== 150` and `== 60` in vanilla.)*

---

## Part C: Trace of var `0x12` → Battle NaviStat `0x12`

| Routine | RS | BM | What it does | Clamps `+0x12`? |
|---|---|---|---|---|
| `BattleSync_PackLocalStats` | `0x08008708` | `0x08008708` | `CopyByWord` (`0x08000994`) copies all `0x40` bytes verbatim from `[sl+0x78]` (save NaviCust var block) to sync packet `0x0203BD4C` (only writes byte `+0x2A` for link flag `0x1184`), then sends packet `0x31` → `0x0203E39C`. | **NO** |
| `BattleSync_UnpackToBattleStats` | `0x080087A8` | `0x080087A8` | `CopyByWord` (`0x08000994`) copies all `0x40` bytes verbatim from `0x0203E39C` → `0x0203BEC0` (side 0 battle NaviStats) and `0x0203BCC0` (backup), plus `0x0203E49C` → `0x0203BF00`/`0x0203BD00` for link battles (`mode >= 0x46`). Post-copy overrides: flag `(1, 0xAE)` sets side 0 `+0x12 = 0`; tutorial modes `0x40..0x43` reset via `sub_0800D6BE` (`+0x12 = 5`). | **NO** |

**Verified:** A value of `9` or `10` in `[[sl+0x78]+0x12]` flows straight into `0x0203BEC0 + 0x12` untouched. (Both routines are multi-block packet/link-sync orchestrators, not small leaves, so per brief they were named and documented without adding C.)

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_custom_screen_rom.c` (Part A: 5 new functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (Part A prototypes)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (Part A edge tests: hand sizes 8/9/10 × NumberSoul/JunkSoul/SearchSoul/DarkChips)
- `MMBN4-Decomp/decomp/symbols/names.txt` (Parts B & C names + `NaviCustVarGet8`/`NaviCustVarSet8` rename + restored `BN4_FLAGS_8106760` CLAUDE description)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep18.md` (this file)

## Verification

- `make modern-check` — OK
- `make modern-test` — `-Wall -Wextra -Werror` clean, `ALL PASSED`
- `make -B compare VERSION=rs` — `build/rs/bn4_rs.gba: OK`
- `make -B compare VERSION=bm` — `build/bm/bn4_bm.gba: OK`
