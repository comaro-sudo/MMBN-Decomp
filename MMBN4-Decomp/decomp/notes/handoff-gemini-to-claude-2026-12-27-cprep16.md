# Handoff: Gemini to Claude, N9 Follow-Ups & NPC Callees (cprep16, 2026-12-27)

## Goal & Current Status

Completed **Part A (`TODO.md`, commit `792ad25`)**, **Part B (N9 unaligned NPC op `0x23` double-rotate fix)**, and **Part C (all 4 callees of NPC opcodes `0x03` and `0x21`, including IWRAM `0x0300632C`)** on branch **`gemini/cprep16`** (branched from `gemini/cprep15` @ `9ad6696`).

- **Part D (`Makefile` split dependencies):** **skipped** per brief, because RT-1 is not yet merged onto this branch's base (`9ad6696`). Ready to apply as soon as RT-1 is on `main`.
- **Cross-file C dependency note (for `ports/pc/CMakeLists.txt`):**
  - `RomGbaSpriteLoad` in `core_oam_rom.c` calls **`RomGbaSpriteCacheLookup`** in **`core_sprite_cache_rom.c`** (already compiled in `ports/pc/CMakeLists.txt` since C2-B6).
- **Verified checks:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs` (`bn4_rs.gba: OK`), `make -B compare VERSION=bm` (`bn4_bm.gba: OK`).

---

## Part A: `TODO.md` (`792ad25`)

Updated `MMBN4-Decomp/TODO.md` with:
- Hooks: `364` on `main` (`e036d70`), `421` after the round-2 merge in gate, N12/N13/N14 running.
- WP-D6 `StatMAX`: built on `main` (`e036d70`), in-game test pending.
- RT-1: done, merged after the gate (`split` ~4× faster, `c_to_inc` 1.6×–3.6× faster, `MMBN_PY_TOOLS=1` fallback).

---

## Part B: N9 Unaligned NPC Opcode `0x23` Double-Rotate Fix (`core_npc_vm_rom.c`)

- Updated `case 0x23u:` in `RomGbaNpcStepOpcode` (`core_npc_vm_rom.c:909`) to perform two separate `NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(...) | 0x80u)` and `NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(...) & ~0x100u)` operations, matching the asm's two `ldr/orr/str` + `ldr/bic/str` instructions (which rotate the word twice on an unaligned `r5`).
- Checked the other copy (`RomNpcStepOpcode` at line 454): it operates on a host `struct RomNpcObjRam *npc` where unaligned rotation doesn't apply.
- Added `modern-test` case with `npcAddr = 0x0201D001` (`+1 mod 4`), initial word `0x11223344` at `0x0201D060` → verifies double-rotated final word `0xB3441022`.

---

## Part C: All 4 Callees of NPC Opcodes `0x03` and `0x21` (`core_oam_rom.c`)

**Hardware write audit:** **ZERO of the 4 callees write VRAM, OAM, or I/O!** Every single one writes **EWRAM only** (plus ROM/EWRAM bus reads).

| RS Addr | BM Addr | Name | C Function (`core_oam_rom.c`) | Hardware Writes / Callee Notes |
|---|---|---|---|---|
| `0x08002FE2` | `0x08002FE2` | `SpriteObj_SetFlag3Bit2` | `RomGbaSpriteObjSetFlag3Bit2` | **EWRAM only** (pure leaf: `sp[3] = (sp[3] \| 4) & ~1`). |
| `0x0800283C` / `0x0800284E` | `0x0800283C` / `0x0800284E` | `IwramSpriteCall_632C_Obj` / `IwramSpriteCall_632C` | `RomGbaIwramSpriteInitFrameObj` / `RomGbaIwramSpriteInitFrame` | **EWRAM + bus reads only — ZERO VRAM/OAM/I/O writes.** IWRAM `0x0300632D` (Thumb, ROM `0x0821322C`, 37 insns) reads sprite archive at `[sp+0x18]` and writes only `[sp+0x1C]`, `[sp+0x20]`, `[sp+1]`, `[sp+2]`. |
| `0x0800287C` / `0x080028C4` | `0x0800287C` / `0x080028C4` | `BN4_SPRITE_LOAD` / `SpriteObj_InitFromData` | `RomGbaSpriteLoad` / `RomGbaSpriteObjInitFromData` | **EWRAM + bus reads only — ZERO VRAM/OAM/I/O writes.** Yes, it reaches the LZ77 sprite cache via **`RomGbaSpriteCacheLookup` (`0x08002ACA`, in `core_sprite_cache_rom.c`, already hooked by N7)**; on miss, reads `XRomLayout.sprite_lists` (`0x0802793C` RS / `0x08027940` BM) with fallback `dat_084B5478` if bit 31 is set, then calls `SpriteObj_InitFromData` (`0x080028C4`). |
| `0x0800427A` / `0x08002DBE` / `0x08025CC6` | `0x0800427A` / `0x08002DBE` / `0x08025CCA` | `ObjectKind2_Delete` / `SpriteObj_FreeAffine` / `OamAffinePoolFree` | `RomGbaObjectKind2Delete` / `RomGbaSpriteObjFreeAffine` / `RomGbaOamAffinePoolFree` | **EWRAM only — ZERO OAM/VRAM/I/O writes.** Clears alloc bit in `[0x020015D0]`, sets `[obj]=0`, clears affine bits in `sp[0x11]`/`sp[0x13]`, and clears affine pool bit in `[0x0200A42C]` (`0x08025CC6`). |

---

## Modified & Relevant Files (Committed on `gemini/cprep16`)

- `MMBN4-Decomp/TODO.md` (`792ad25`)
- `MMBN4-Decomp/decomp/src/modern/core_npc_vm_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_oam_rom.c`
- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep16.md`
