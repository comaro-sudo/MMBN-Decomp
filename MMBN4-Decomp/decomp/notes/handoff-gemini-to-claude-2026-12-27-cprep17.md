# Handoff: Gemini to Claude — cprep17 (2026-12-27)

## Goal & Current Status

Completed all four parts of `handoff-claude-to-gemini-2026-12-27-cprep17.md` on branch **`gemini/cprep17`** (branched from `gemini/cprep16` @ `bd43aa6`, with `claude/rt1` @ `c9cd774` merged cleanly first):

- **Part A (`Makefile` split dependency gap):** Added `symbols/datarefs_$(VERSION).txt` and `symbols/datashift_rs_bm.txt` as prerequisites of `$(SRC)` in `MMBN4-Decomp/decomp/Makefile`. Verified `touch symbols/datarefs_rs.txt && make compare VERSION=rs` and `touch symbols/datashift_rs_bm.txt && make compare VERSION=bm` both re-run `mmbn-split` and compare OK.
- **Part B (WP-D6 `StatMAX` names):** Confirmed `BN4_NAVICUST_PROGRAMS` (`0x0804563C`/`0x08045644`) and `InventoryAddNaviCust` (`0x0802D6AC`/`0x0802D6B0`) were already named; added `SetNaviStat8` (`0x0800D78A`), `GetNaviStat8` (`0x0800D792`), `NaviCustApplyHandlers` (`0x08041A50`/`0x08041A58`), and `NaviCustBugEffectTable` (`0x08042B18`/`0x08042B20`) to `decomp/symbols/names.txt`.
- **Part C (Custom screen RE for the 10-chip plan):** Full RS & BM audit below covering points 1–6. **Key finding:** Vanilla MMBN4 **already implements a full 2×5 (10-chip) Custom Screen layout** for **NumberSoul** (`[r5+0x0F] == 8`), including all 10 hand slots (`+0x20..+0x33`), all 10 tilemap rects (`BN4_BG_RECT_LIST`), all 10 VRAM icon/code slots (`0x06009BC0..0x0600A33F`, zero collision with picked icons at `0x0600A340`), and all 10 cursor positions. **Critical edge case for the 10-chip plan:** slots 8 & 9 (`+0x30`, `+0x32`) are shared with **DarkChips**, **JunkSoul** recycled chips, and **SearchSoul's SHUFFLE button**; vanilla `CustomScreen_CheckDarkChips` (`0x0801DE90`) only clamps `[r5+0x11]` to 8 when `[r5+0x0F] == 8` (NumberSoul), so a 10-chip NaviCust program must also clamp `[r5+0x11]` to 8 whenever DarkChips, JunkSoul (`0x0A`), or SearchSoul (`0x04`) occupy slots 8 & 9.
- **Part D (var `0x12` writers):** Named and ported all 4 ModCard var `0x12` writers (`ModCard_CustomPlus2`, `ModCard_CustomPlus3`, `ModCard_CustomMinus1`, `ModCard_CustomMinus2`) + `NaviCustAddBug` (`0x080476E0`) in `decomp/src/modern/core_navicust_rom.c` (all pure EWRAM-only leaves, no cross-file calls), with edge-case tests in `decomp/tests/test_modern.c`. Confirmed exhaustive list of all var `0x12` writers in the ROM (including `sub_08042134` ModCard Custom+2, which was not in the initial Part D list).

## Key Decisions & Constraints

- **No cross-file C dependencies added:** All 5 new functions live in `core_navicust_rom.c` (already compiled by `ports/pc/CMakeLists.txt`) and call only static helpers in the same file.
- **No existing C signatures changed.**
- **No ROM bytes committed**; LF line endings; `ports/`, `patch/`, `docs/`, and `plan/` untouched.
- **All checks verified passing:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs`, `make -B compare VERSION=bm`.

---

## Part C Findings: Custom Screen RE for the 10-Chip Plan (RS & BM)

### 1. Where the 8 comes from on the Custom side (every compare against 8 or 5)
- **No clamp against 8 on the Custom Screen side!**
- `CustomScreen_Init` (`0x0801DC28`, RS == BM):
  - If `[r5+0x0F] == 8` (**NumberSoul**): sets `[r5+0x11] = 10` (`0x0A`).
  - Else if battle mode `[r5+0x1D]` is in `0x40..0x43` (tutorials): sets `[r5+0x11] = 5`.
  - Else: reads `BN4_NAVI_BYTE_SIDE(side, 0x12)` directly into `[r5+0x11]` with **no cap**.
- `CustomScreen_CheckDarkChips` (`0x0801DE90`, RS == BM):
  - When DarkChips spawn (returns 1), checks `ldrb r0, [r5, #0xF]; cmp r0, #8` (NumberSoul) and overwrites `[r5+0x11] = 8` so `CustomScreen_DealHandFromDeck` (`0x0801F5EC`) won't overwrite DarkChips placed in slots 8 & 9 (`+0x30`, `+0x32`).
  - **Patch watch-out:** `CustomScreen_DealHandFromDeck` (`0x0801F5EC`) only skips a slot if bit `0x0200` (picked) is set — NOT `0x0800` (Shuffle), `0x1000` (JunkSoul), or `0x2000` (DarkChip). Therefore, if var `0x12` can be 9 or 10 outside NumberSoul, the patch **must** clamp `[r5+0x11]` to `<= 8` when:
    1. `CustomScreen_CheckDarkChips` (`0x0801DE90`) returns 1 (any form, not just NumberSoul);
    2. `[r5+0x0F] == 0x0A` (JunkSoul, `sub_0801DFBC` writes recycled chips to `+0x30`/`+0x32`);
    3. `[r5+0x0F] == 0x04` (SearchSoul, `0x0801DD18` writes SHUFFLE button `0x09` to `+0x31`/`+0x33`).
- `CustomScreen_UploadHandIcons` (`0x0801F674`, RS == BM):
  - For an empty slot (`bit 0 == 0`), compares `r3 < 0x10` (slot `< 8`). Slots 0..7 get blank chip frame + blank code; slots 8..9 (`r3 >= 0x10`) get blank background tiles (`dat_08020EDC`, 3 × `0x40` B) so slots 8..9 appear hidden when unused. When occupied (`bit 0 == 1`), slots 8..9 upload normal chip icons & codes.
- **Compares against 5:**
  - `0x0801F73C` (`RomCustomPickCurrentChip`): `cmp [r5+0x12], #5` (max 5 picked chips per turn).
  - `0x0801F9E0` (`CustomScreen_RecomputeSelectable`): `cmp [r5+0x12], #5` (dim all remaining chips when 5 are picked).
  - `0x0801FEE4` (`CustomScreen_FindNextCursorSlot`): `cmp idx, #5` (row stride = 5 columns per row).
  - `0x0801DC9E` (`CustomScreen_Init`): `movs r0, #5` (tutorial hand size = 5).
  - Every `row * 5 + col` calculation in `0x0801E110`, `0x0801E478`, `0x0801FC00`, `0x0801FDA4`, `0x0801F73C`, `0x080202D6`, `0x08020306`, `0x08020350`, `0x08020620`, `0x08020728`.

### 2. Hand buffer (`0x02036440 + 0x20`) and deck draw
- **Exact size:** `10 × u16` (**20 bytes**, `+0x20..+0x33`). Every ROM loop bounds at `0x14` bytes (`0x0801F674`, `0x0801FAF8`), end offset `0x34` (`0x0801F9E0`), or last slot `0x32` (`0x080200F4`). (The `0x38` bound in `core_custom_screen_rom.c` was only a defensive C loop guard, not a 12-slot ROM array.)
- **Next field:** `+0x34..+0x3F` (`6 × u16`) is the Program Advance banner chip list (`[r5+0x34..+0x3C]`, `[r5+0x3E]` = PA result chip ID). **10 entries (`+0x20..+0x33`) fit exactly with zero overrun.**
- **Parallel arrays:**
  - Deck buffer: `0x0203BE80` (`30 × u16` = `0x3C` B, `0xFFFF`-terminated). `CustomScreen_DealHandFromDeck` (`0x0801F5EC`) + `sub_0801F63C` fill slots `0..([r5+0x11]-1)` with `(0x0100 | deckByteOff)`.
  - Picked-slot stack: `[r5+0x48..+0x4C]` (5 bytes, stores slot offset `0x20..0x32` or Soul ID `< 0x20`).
  - Hand VRAM icons/codes: `0x06009BC0 + slot * 0xC0` (`0x80` B icon + `0x40` B code). For 10 slots: `0x06009BC0..0x0600A33F`, ending **exactly** where picked-chip VRAM (`0x0600A340`, `sub_0801F728`) begins. Zero collision.

### 3. Cursor movement tables (`dat_080204C0`, `dat_08020518`, `dat_08020568`)
- **Confirmed:** The 2×5 layout **is** the vanilla layout, and **all indices 5–9 are already reachable in vanilla**:
  - `5, 6, 7`: bottom row cols 0..2 (Custom1/2, HubBatc, ModCard Custom+2/+3).
  - `8, 9`: bottom row cols 3..4 (NumberSoul 10-chip hand, DarkChips, JunkSoul recycled chips, SearchSoul SHUFFLE button).
- Table behavior for 5–9 (passed to `CustomScreen_FindNextCursorSlot` `0x0801FEE4`, which picks the first slot with bit `0x01` set and converts `idx >= 5` to `row=1, col=idx-5`):
  - `s_upDown` (`dat_080204C0`, indexed by `targetRow*5 + col`): `[5]={5,8,F}`, `[6]={6,5,8,F}`, `[7]={7,6,8,5,F}`, `[8]={8,7,6,5,F}`, `[9]={9,8,7,6,5,F}`.
  - `s_right` (`dat_08020518`, indexed by `row*5 + col`): `[5]={6,7,8,9,F}`, `[6]={7,8,9,F}`, `[7]={8,9,F}`, `[8]={9,F}`, `[9]={F}` (`-1` → OK button `[r5+2]=8`).
  - `s_left` (`dat_08020568`, indexed by `row*5 + col`, or forced `8` if `[r5+0x14]!=0` on Shuffle): `[5]={F}` (`-1` → OK), `[6]={5,F}`, `[7]={6,5,F}`, `[8]={7,6,5,2,1,0,F}`, `[9]={8,7,6,5,3,2,1,0,F}`.

### 4. Slot layout, tilemap drawing & cursor OAM tables
- **Tilemap (`0x02036170`, EWRAM, 15×20 halfwords, stride `0x1E`):**
  - `BN4_BG_RECT_LIST` (`dat_0801DD90`, 25 entries, `0xFF`-terminated): entries 4..23 already define all **10 hand slots** in a 2×5 grid:
    - Row 0 (`y=13..15`): `x = 1, 3, 5, 7, 9` (each: 2×2 icon at `y=13..14` + 2×1 code at `y=15`, pal 9).
    - Row 1 (`y=16..18`): `x = 1, 3, 5, 7, 9` (each: 2×2 icon at `y=16..17` + 2×1 code at `y=18`, pal 9).
  - `CustomScreen_FillTilemapRect` (`0x0801ED30`) writes EWRAM `0x02036170` only.
  - `CustomScreen_UpdateHandPalettes` (`0x0801FAF8`) updates palettes in EWRAM `0x020362F8` for all 10 slots (advancing `+4` per col, `+0x46` after slot 4 to jump to row 1), then `CustomScreen_RefreshHandTilemap` (`0x0801FAE0`) copies 15×6 tiles at `(0, 13)` into the BG3 shadow tilemap via `IwramBgCopyTilemap1` (`0x08001DFC`, EWRAM shadow BG).
- **Cursor OAM (no slot-position table — pure arithmetic!):**
  - `CustomScreen_DrawHandCursor` (`0x08020D8C` RS / `0x08020D90` BM): computes `x = (2*col + 1)*8` (`8, 24, 40, 56, 72`), `y = (3*row + 13)*8` (`104, 128`), and calls `CustomScreen_DrawChipCursorOam` (`0x0801ED74` → `dat_0801ED84`).
  - All 4 cursor OAM tables have **2 frames × 4 words (32 B)** of relative corner offsets and push into shadow OAM via `OamQueue_Push` (`0x080078A8`, EWRAM/IWRAM only):
    - `dat_0801ED84` (chip slot, 16×16)
    - `dat_0801EDB4` (OK button)
    - `dat_0801EDE8` (SearchSoul SHUFFLE button, fixed `(0x38, 0x80)`)
    - `dat_0801EE18` (UNITE button)

### 5. OK, UNITE (no ADD in BN4), and SHUFFLE buttons
- **OK button:** NOT a slot index; it is sub-state **`[r5+2] == 8`** (`CustomScreen_HandleOkInput` `0x08020620`). Cursor drawn by `CustomScreen_DrawOkCursor` (`0x08020DBC` RS / `0x08020DC0` BM) at fixed `(0x0B*8, 0x0E*8) = (88, 112)` using `dat_0801EDB4`. Reached by pressing START or hitting `0x0F` terminator on Left/Right in `0x08020350`. Exits via `dat_0802070C`: Right `{0,9,F}`, Left `{4,3,2,1,0,9,F}`, Down → UNITE (`0x0C`) if `[r5+0x0C] != 0`.
- **UNITE button (BN4 replaces BN1–3's ADD button with Soul Unison):** sub-state **`[r5+2] == 0x0C`** (`CustomScreen_HandleUniteInput` `0x08020728`). Cursor drawn by `CustomScreen_DrawUniteCursor` (`0x08020DD0` RS / `0x08020DD4` BM) at fixed `(0x0B*8, 0x11*8) = (88, 136)` using `dat_0801EE18`. Tilemap drawn by `CustomScreen_DrawUniteButton` (`0x0801FF14`) at `0x02036384`. Exits via `dat_080207F4`: Right `{5,0,F}`, Left `{9,8,7,6,5,4,3,2,1,0,F}`, Up/START → OK (`8`).
- **SHUFFLE button (SearchSoul `[r5+0x0F] == 4` only):** occupies slots 8 & 9 (`+0x31 = +0x33 = 0x09`, bit `0x08` sets `[r5+0x14] = 1`), cursor drawn by `CustomScreen_DrawShuffleCursorOam` (`0x0801EDD4`) at fixed `(0x38, 0x80) = (56, 128)` using `dat_0801EDE8`.

### 6. Custom Screen Findings Table

| Routine / Table | RS | BM | What it does | Limit held | Hardware writes |
|---|---|---|---|---|---|
| `CustomScreen_Init` | `0x0801DC28` | `0x0801DC28` | Init `0x02036440`, sets `+0x11` (10 NumberSoul, 5 tutorial, else var `0x12`), fills `0x02036170` | 10 (NumberSoul), 5 (tutorial); **no cap** on var `0x12` | EWRAM + DMA queue (→ VRAM/PAL) |
| `BN4_BG_RECT_LIST` | `0x0801DD90` | `0x0801DD90` | 25 BG tilemap rects (`0xFF`-ended); entries 4..23 = 2×5 hand grid | 10 slots (2×5) | ROM table |
| `CustomScreen_CheckDarkChips` | `0x0801DE90` | `0x0801DE90` | Decides DarkChip spawn; clamps `+0x11` to 8 **only if `[r5+0x0F]==8`** | 8 (only checked for NumberSoul!) | EWRAM only |
| `CustomScreen_SpawnDarkChips` | `0x0801DF38` | `0x0801DF38` | Writes 1–2 DarkChips to `+0x30/+0x32` (slots 8–9, flag `0x21`) | Slots 8–9 | EWRAM only |
| `CustomScreen_SpawnJunkSoulChips` | `0x0801DFBC` | `0x0801DFBC` | Writes 1–2 recycled chips to `+0x30/+0x32` (slots 8–9, flag `0x11`) | Slots 8–9 | EWRAM only |
| `CustomScreen_FillTilemapRect` | `0x0801ED30` | `0x0801ED30` | Fills tile rect in `0x02036170` (stride `0x1E`) | None | EWRAM only (C exists) |
| `CustomScreen_Draw{Chip,Ok,Shuffle,Unite}CursorOam` | `0x0801ED74`/`A4`/`D4`/`08` | same | Push 4 OAM corners from `dat_0801ED84`/`B4`/`E8`/`18` (2f × 4w) | 2 frames × 4 corners | Shadow OAM only (C exists) |
| `CustomScreen_DealHandFromDeck` | `0x0801F5EC` | `0x0801F5EC` | Fills `0..(+0x11 - 1)` from `0x0203BE80` (skips only bit `0x0200`) | `+0x11` (up to 10; **overwrites Dark/Junk/Shuffle if >8**) | EWRAM only (C exists) |
| `CustomScreen_UploadHandIcons` | `0x0801F674` | `0x0801F674` | Queues DMA of 10 slot icons+codes to `0x06009BC0` (`0xC0`/slot) | 10 slots (`r3 < 0x14`); empty `<8` blank frame, `>=8` hidden bg | DMA queue → VRAM `0x06009BC0..A33F` (C exists) |
| `CustomScreen_RecomputeSelectable` | `0x0801F9E0` | `0x0801F9E0` | Sets/clears dim bit `0x04` on `+0x20..+0x33` | 10 slots (`< 0x34`), max 5 picks | EWRAM only (C exists) |
| `CustomScreen_UpdateHandPalettes` / `RefreshHandTilemap` | `0x0801FAF8` / `0x0801FAE0` | same | Updates 2×5 slot palettes in `0x020362F8`, copies 15×6 to BG3 shadow | 10 slots (`< 0x14`), row break at slot 4 (`r3==8`) | EWRAM / shadow BG3 (C exists) |
| `CustomScreen_FindNextCursorSlot` | `0x0801FEE4` | `0x0801FEE4` | Scans `0x0F`-ended slot list; returns `(row<<8)\|col` or `-1` | 5 cols/row (`idx >= 5` → row 1) | EWRAM only (C exists) |
| `CustomScreen_DrawUniteButton` | `0x0801FF14` | `0x0801FF14` | Writes 3×2 UNITE button tiles to `0x02036384` | 3 states (dim/ready/active) | EWRAM only (C exists) |
| `CustomScreen_HandleHandInput` | `0x08020350` | `0x08020350` | Main hand input using 10-entry `s_upDown`/`s_right`/`s_left` | 10 slots (0..9), `0x0F` end | EWRAM + SFX/dialogue (C exists) |
| `CustomScreen_HandleOkInput` | `0x08020620` | `0x08020620` | Sub-state `8` (OK button) input; exits via `dat_0802070C` | Slots 0..9 | EWRAM + SFX (C exists) |
| `CustomScreen_HandleUniteInput` | `0x08020728` | `0x08020728` | Sub-state `0x0C` (UNITE button) input; exits via `dat_080207F4` | Slots 0..9 | EWRAM + SFX (C exists) |
| `CustomScreen_DrawHandCursor` | `0x08020D8C` | `0x08020D90` | Sub-state `4` cursor: Shuffle `(0x38,0x80)` or `((2c+1)*8,(3r+13)*8)` | Any `(c,r)` | Shadow OAM only |
| `CustomScreen_DrawOkCursor` / `DrawUniteCursor` | `0x08020DBC` / `0x08020DD0` | `+4` | Sub-state `8` OK `(88,112)` / `0x0C` UNITE `(88,136)` | Fixed coords | Shadow OAM only |

---

## Part D Findings: Complete List of Battle Var `0x12` Writers

Exhaustive search across all `decomp/asm/*.s` for `SetNaviStat8` (`0x0800D78A`) and `sub_0800D756` (`BN4_NAVI_BYTE_SIDE_SET`) on offset `0x12`:

| Routine | RS | BM | Trigger | Effect | C function (`core_navicust_rom.c`) |
|---|---|---|---|---|---|
| `NaviCustApply_Custom1` | `0x08041B18` | `0x08041B20` | NaviCust group 2 (**Custom1**) & group 30 (**HubBatc** `sub_08041CB8`) | `var[0x12] = min(v + 1, 8)` | `RomGbaNaviCustApplyGroupHandler` (cprep15) |
| `NaviCustApply_Custom2` | `0x08041B30` | `0x08041B38` | NaviCust group 3 (**Custom2**) | `var[0x12] = min(v + 2, 8)` | `RomGbaNaviCustApplyGroupHandler` (cprep15) |
| `ModCard_CustomPlus2` | `0x08042134` | `0x0804213C` | **ModCard** `dat_08041E8C[17]` (`0x11`) | `var[0x12] = min(v + 2, 8)` + bug `3` lv `+1` | `RomGbaModCardCustomPlus2` (**new**) |
| `ModCard_CustomPlus3` | `0x080429D8` | `0x080429E0` | **ModCard** `dat_08041E8C[110]` (`0x6E`) | `var[0x12] = min(v + 3, 8)` + bug `3` lv `+1` | `RomGbaModCardCustomPlus3` (**new**) |
| `ModCard_CustomMinus1` | `0x08042A18` | `0x08042A20` | **ModCard** MegaFolder+2 (`[18]`, `sub_08042154`) & MegaFolder+3 (`[109]`, `sub_080427F8`) | `var[0x12] = max(v - 1, 2)` + bug `0xB` lv `+1` | `RomGbaModCardCustomMinus1` (**new**) |
| `ModCard_CustomMinus2` | `0x08042A38` | `0x08042A40` | **ModCard** charge shot `0x4B` (`[103]` `sub_08042758` & `[104]` `sub_08042780`) | `var[0x12] = max(v - 2, 2)` + bug `0xB` lv `+1` | `RomGbaModCardCustomMinus2` (**new**) |
| `NaviCustAddBug` | `0x080476E0` | `0x080476E8` | Callee of the 4 ModCard handlers above | `[sl+0x64][bugId] += delta` | `RomGbaNaviCustAddBug` (**new**) |

- **Note on battle-time overrides (battle NaviStats `0x0203BEC0`, not save var `[sl+0x78]`):**
  - `sub_0801EA1E` → `sub_0801EA9A` (DarkChip `0xC1` penalty: `-1`, min `2`, via `sub_0800D756`).
  - `code_00.s:17414` (`0x08008876`): if event flag `(1, 0xAE)` is set, sets side 0 battle stat `0x12 = 0` via `sub_0800D756`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/Makefile` (Part A)
- `MMBN4-Decomp/decomp/symbols/names.txt` (Parts B, C, D)
- `MMBN4-Decomp/decomp/src/modern/core_navicust_rom.c` (Part D)
- `MMBN4-Decomp/decomp/include/modern_api.h` (Part D)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (Part D)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep17.md` (this file)

## Immediate Next Steps (for Claude)

1. Merge `gemini/cprep17` in Round 3 (already includes `claude/rt1` @ `c9cd774` + `gemini/cprep16` @ `bd43aa6`).
2. Use the Part C findings to finalize the 10-chip Custom Screen plan — specifically ensuring `[r5+0x11]` is clamped to `<= 8` when DarkChips, JunkSoul, or SearchSoul occupy slots 8 & 9.
