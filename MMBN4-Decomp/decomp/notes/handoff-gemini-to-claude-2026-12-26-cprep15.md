# Handoff: Gemini to Claude, WP-D6 Research & NaviCust Apply Step (cprep15, 2026-12-26)

## Goal & Current Status

Completed **Part A (WP-D6 reverse-engineering questions A1–A4)** and **Part B (ROM-traced C for `sub_08041974`, all 46 handlers in `dat_08041A50`, and all 5 callees `0x0804767C`/`84`/`88`, `0x08042FD0`, `0x08042F60`)** on branch **`gemini/cprep15`** (branched from `gemini/cprep14` @ `3fded3d`).

- **Verified checks:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs` (`bn4_rs.gba: OK`), `make -B compare VERSION=bm` (`bn4_bm.gba: OK`).

---

## Part A: WP-D6 Reverse-Engineering Answers

### A1. NaviCust Program Description Text Archive
- **RS archive address:** **`0x086E81A4`** (48 entries, immediately following `BN4_NAVICUST_NAMES` at `0x086E7FC8`).
- **BM archive address:** **`0x086E7C98`** (48 entries, immediately following `BN4_NAVICUST_NAMES` at `0x086E7ABC`).
- **Index rule:** **by group** (`(itemId - 0xC0) >> 2`, identical to `BN4_NAVICUST_NAMES`).
  - Verified against entry 34 (`"MegBuster\nAttack+1!"`) and entry 41 (`"MAX HP\n+50!"`).
- **Entry 40 current text (RS & BM identical, 19 bytes at archive offset `+0x52E`):**
  - Raw bytes: `e7 02 f0 00 00 21 2a 26 35 16 20 46 02 4a ed ff 00 00 e5`
  - Decoded: `<control E7 02 F0 00 00> WeapLV+1! <control ED FF 00 00><END>` (`"WeapLV+1!"`).

### A2. Does Anything Give Item IDs `0x160`–`0x163` (WeapLV+1)?
- **NO — WeapLV+1 (group 40, `0x160`–`0x163`) is 100% dead content and safe to reuse.**
- **How checked:**
  - Scanned both `bn4_rs_us.gba` and `bn4_bm_us.gba` for TextPet script opcodes `EE 1B` (`itemGiveNaviCustProgram`) and `EE 1D` (`itemSetNaviCustProgram`) with `0x60..0x63`: **0 hits** in both ROMs.
  - Checked `BN4_NAVICUST_PROGRAMS` (`docs/re/navicust-programs.md`): all 4 colour slots for group 40 have `+3 == 0` (so `sub_080477EC` give-all and `InventoryAddNaviCust` `0x0802D6AC` cannot give it).
  - Checked all `InventoryAddNaviCust` / `InventoryAddItem` callers and `code_03`/`06`/`09` shop, Number Trader, and GMD/BMD tables: **0 references** to `0x160`–`0x163`.

### A3. Is the NaviCust Inventory Kept Through New Game+?
- **YES — both the NaviCust inventory AND the placed grid/bonus are preserved through New Game+.**
- **Which NG+ stash routine covers it:**
  - `InventoryAddItem` (`0x0802D42C`) writes counts at `[sl + 0x54] + itemId` (save block `+0x14B8 + itemId`).
  - **`NgPlus_BackupEventFlags` (`0x08000EC0`) / `NgPlus_RestoreEventFlags` (`0x08000F0C`)** (in `core_ngplus_rom.c` pair #1) explicitly copies **`[sl + 0x54] + 0xC0`** for length **`0xBD` (189 bytes)** — covering item IDs **`0xC0..0x17C`** (all 47 NaviCust groups, including `0x160`–`0x163`!).
  - **`NgPlus_BackupShopAndMailData` (`0x08001224`) / `NgPlus_RestoreShopAndMailData` (`0x08001288`)** (pair #7) also backs up `[sl + 0x5C]` (grid, 0x20 B), `[sl + 0x60]` (placed list, 0xC8 B), `[sl + 0x64]` (compiled bugs, 0x10 B), `[sl + 0x68]` (1 B), `[sl + 0x6C]` (HP bonus, 2 B), and `[sl + 0x70]` (0x0E B).

### A4. Free Event Flag for "`StatMAX` Given"
- **`0x0E73` is confirmed unused** in both RS and BM:
  - **0 hits** in script flag opcodes (`F7 00`/`01`, `F6 00`/`01`, `E9 00`/`01` + `73 0E`) across both full ROMs.
  - **0 flag references** in `code_*.s` (every `73 0E` byte pair in `0x000000..0x120000` is a Thumb opcode or ROM pointer).
  - Lies in `0x0D00`–`0x10FF`, which NG+ preserves.

---

## Part B: ROM-Traced C for the NaviCust Apply Step (`core_navicust_rom.c`)

All addresses in `code_03.s` have **`BM = RS + 8`**. Note: `sub_0800D792`/`sub_0800D78A` read/write `[[sl + 0x78] + varIdx]` (battle-var table at `sl + 0x78`).

| RS Addr | BM Addr | C Function | Notes |
|---|---|---|---|
| `0x08041974` | `0x0804197C` | `RomGbaNaviCustApplyAll` | Clears `0x0200780C` (5 B); Pass 1 (`0x02007878`, `r6 = 4..0` with exclusivity dedupe via `progTableAddr`); Pass 2 (`0x02007838`, `0..24`); Pass 3 (`0x02007858`, `0..24`); reads handler pointers dynamically from ROM `handlerTableAddr` (`dat_08041A50`, never hard-coded!); calls `RomGbaNaviCustApplyHpBonus` + `RomGbaNaviCustValidateRegChipMb`. |
| `0x08041B0C..41E38` | `+8` | `RomGbaNaviCustApplyGroupHandler` & `RomGbaNaviCustApplyHandlerByAddr` | **All 46 stock handlers (groups 1..46)** ported — **zero** handlers call sound or sprites! Every one is a pure EWRAM leaf (var table `[sl+0x78]`, HP bonus `[sl+0x6C]`, and HubBatc's `SetEventFlag(0x0C49)`). Unknown/patched addresses (e.g. WP-D6's `StatMAX`) return `0` from `ApplyHandlerByAddr` or route through `dispatchFn`. |
| `0x0804767C`/`84`/`88` | `+8` | `RomGbaNaviCustCmdLineListAddr` / `Pass2ListAddr` / `Pass3ListAddr` | Return `0x02007878`, `0x02007838`, `0x02007858`. |
| `0x08042FD0` | `0x08042FD8` | `RomGbaNaviCustApplyHpBonus` | Pure EWRAM leaf: `[[sl+0x40]+0x22] = [[sl+0x44]+0x16] + *[[sl+0x6C]]`. |
| `0x08042F60` | `0x08042F68` | `RomGbaNaviCustValidateRegChipMb` | Pure EWRAM leaf: clears active folder's RegChip if its MB > `var[0x11] + [gs+0x18]`. |

### `modern-test` Coverage (`test_modern.c`)
All 4 requested tests added and passing:
1. Attack+1 ×2 + AttckMAX → var 5 ends at `4`.
2. HP+50 + HP+500 → `[sl+0x6C]` gains `550` and `[gs+0x22]` = `baseHp + 550`.
3. Same exclusivity-group program placed twice on Command Line (deduped) + once outside Command Line (runs in Pass 2).
4. Swapped entry 40 in the ROM handler table to a custom sentinel address `0x087F0001` → confirmed `dispatchFn` received `0x087F0001` (proving the table is read from ROM, not hard-coded).

---

## Modified & Relevant Files (Committed on `gemini/cprep15`)

- `MMBN4-Decomp/decomp/src/modern/core_navicust_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep15.md`
