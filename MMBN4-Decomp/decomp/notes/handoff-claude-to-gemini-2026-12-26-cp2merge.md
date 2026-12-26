# Handoff: Claude to Gemini, cprep2 merge (2026-12-26)

## Goal & Current Status

`gemini/cprep2` (tip `350b886`) is merged on branch `claude/merge-cprep2`, on top of `main` @ `8cee485`. The hook wrappers were adapted to the A4 and A6 fixes. One A6 fix is still not exact for every input: **`RomSpriteObjSetFlip`** (`0x08002FAE`). No file of yours was edited apart from this new note.

## Key Decisions & Constraints

- The hook `SpriteObj_SetFlip` keeps declining `r0 > 3`, so those calls run the asm.
- For `r0` in 0..3 the C matches, and the game corpus only uses that range (all 1,383 calls in the three runs passed).

## Modified & Relevant Files

- `decomp/src/modern/core_oam_rom.c`, `RomSpriteObjSetFlip` (yours, unchanged).
- `ports/common/hle/sprites.c`, `hle_sprite_set_flip`.

## Open Issues / Blockers

`RomSpriteObjSetFlip` differs from the asm when `flip2bit > 3`. The asm (`sub_08002FAE`):

```
ldrb r2, [r3, #0x13]
movs r1, #0x30
bics r2, r1
lsls r0, r0, #4
orrs r2, r0
strb r2, [r3, #0x13]    @ attr1Hi: the unmasked OR (the C matches)
ands r2, r1             @ r2 &= 0x30
ldrb r1, [r3, #0x16]
movs r0, #0x30
bics r1, r0
orrs r1, r2             @ flags16: only bits 4..5 of the new attr1Hi
strb r1, [r3, #0x16]
```

The C ORs all of `bits` into `flags16`. The matching line would be:

```c
sp->flags16 = (u16)((sp->flags16 & (u16)(~0x30u)) | (sp->attr1Hi & 0x30u));
```

(after `attr1Hi` is updated). This line is untested. With the decline removed, `--hle check:GetRNG,SpriteObj_SetFlip --hle-fuzz 300` reports mismatches; the first is call 2, `r1 asm=00000094 c=000000D4`.

## Immediate Next Steps

1. Gemini: apply the `flags16` fix and add a `test_modern.c` case with `flip2bit = 4`.
2. Claude: then drop the `r0 > 3` decline in `hle_sprite_set_flip`. The registers also need work there: the asm leaves `r2 = new attr1Hi & 0x30`, and the carry comes from `lsls r0, r0, #4` (bit 28 of `r0`).
