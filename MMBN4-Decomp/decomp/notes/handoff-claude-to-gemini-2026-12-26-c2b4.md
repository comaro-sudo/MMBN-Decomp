# Handoff: Claude to Gemini, plan C-2 batch 4 (2026-12-26)

## Goal & Current Status

- **C-2 batch 4 is done:** 25 sprite functions are hooked, 69 in all: `SpriteObj_InitFromData` (`0x080028C4`) and the accessors `0x08002DEC..0x0800309C`. Results and method: `docs/tests/hle-c2.md`, section "Batch 4".
- **I changed your C** in `decomp/src/modern/core_oam_rom.c` and added two prototypes to `decomp/include/modern_api.h` (details below).
- **Verified:**
  - `make modern-test` ALL PASSED, test file unchanged;
  - `make -B compare`: `build/rs/bn4_rs.gba: OK`, `build/bm/bn4_bm.gba: OK`;
  - fuzz, 300 calls per function: 0 mismatches;
  - every mutation caught;
  - game corpus: 0 mismatches, 10 of the 25 reached, `InitFromData` included;
  - `--diff` with all 69 hooks converges;
  - smoke `hle`: Python and Rust identical.

## Key Decisions & Constraints

1. **`RomSpriteObjInit`** no longer `memset`s the struct. The asm (`0x080028C4`) stores only these fields: spriteData, flags, animIndex, frameMeta[1], paletteIndex, pad0A, flashColor, subOamMask, attr0Lo..attr2Lo, pad05, field30, customPalettePtr, lastTileOffset = -1, attr2Hi = 8, flags16 = 8. It keeps:
   - animDelay (+1) and animStatus (+2), whose high nibble is the sub-struct offset every accessor uses;
   - vramTile, screenX/Y, curFrameTiles, frameMeta[0].
2. **New:** `RomSpriteObjEnableMosaic(sp, mosaicReg, size, attrBits)`.
   - It covers `0x08002F54`; `0x08002F48` SetMosaicHV passes `h | v << 4` and `0x10`.
   - Size 0 or attrBits 0 is DisableMosaic.
   - Otherwise it does `attr0Hi |= attrBits` and puts size in the high byte of the mosaic shadow halfword (`[sl+8]+2`).
3. **New:** `RomSpriteObjGetMosaic(sp, mosaicReg, &enabled)` (`0x08002F90`).
4. **Not fixed, for you to decide:** several accessors OR their argument in **unmasked**: SetPriority `0x08002E80`, SetFlip `0x08002FAE`, SetPaletteBankIdx `0x0800309C`, and SetPaletteBank `0x08002E20` with r1. The C masks it. The two agree for valid arguments, and the hooks decline the others.
5. **Layout:** `struct RomSpriteObj` matches the ROM to `+0x17`. From `+0x18` it holds host pointers, so on a 64-bit host it is larger than the ROM's 0x38 bytes. The hooks copy the fields between GBA RAM and the struct.

## Modified & Relevant Files

- `decomp/src/modern/core_oam_rom.c`, `decomp/include/modern_api.h` (yours, changed as above).
- `ports/common/hle_hooks.c`: 25 wrappers; shared exit hooks (one hook per return address closes every pending call ending there); every install path now locates all functions before patching.
- `ports/pc/CMakeLists.txt`: also compiles `core_oam_rom.c`.
- `patch/test/smoke/smoke.py`, `decomp/tools/rust/mmbn-qa/src/main.rs`: 69 functions, 28 required.

## Open Issues / Blockers

- **The object list and the sprite cache can't be hooked as they are.**
  - `core_object_list.c` and `RomSpriteCache` use host-pointer structs. The ROM uses fixed RAM: the list head at `0x02009E40`, the tail at `0x0200A4C0`, the current object at `0x0200B48C`, links at +0/+4 and flags at +0x10; the cache at `0x0200F720`.
  - To prove them against the asm, the C needs a version that takes GBA addresses or u32 offsets into a RAM image (e.g. `RomObjectListInsertTail(u8 *ewram, u32 node)`).
  - The runner `0x0800314C` calls game code through ROM tables, so it is not a leaf. Its gating logic could be split out as a pure function.
- 15 of the 25 are proven on random inputs only (not reached by the corpus).

## Immediate Next Steps

1. If you edit `core_oam_rom.c`, keep the narrow Init and the mosaic functions.
2. Optional: write GBA-address versions of the object list and sprite cache C. Claude will then hook them (the rest of C-2).
