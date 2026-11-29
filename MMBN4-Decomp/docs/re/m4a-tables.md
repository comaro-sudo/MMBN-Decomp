# code_10 blocks `0x0810FA34` and `0x081105C4`: not m4a tables

Task 5 of `docs/tasks-claude-agent-2026-11-29.md`. Date 2026-11-29. Addresses are Red Sun US (RS) unless noted. Source: `git show HEAD:MMBN4-Decomp/decomp/asm/code_10.s` plus the US ROMs (read only, nothing copied here).

## Answer

Neither block is an m4a table. The real m4a tables (`gScaleTable` `dat_0820A214`, `gFreqTable` `dat_0820A2C8`, `gCgbScaleTable` `dat_0820A310`, `gCgbFreqTable` `dat_0820A394`, `gNoiseTable` `dat_0820A3AC`) already live at `0x0820A2xx` and are named in `decomp/src/m4a_*.c`. Both blocks sit in the game code just before the m4a code (which starts around `0x08111A34`, `_call_via_r1`). They are data of two small UI screens, so pokeemerald-style m4a names do not fit. **Verified** (code readers and ROM bytes).

The two addresses are in different versions' numbering: `datarefs_bm.txt` has `0810FA34` and `datarefs_rs.txt` has `081105C4`. They are two different blocks of the same RS asm. In BM the same bytes sit at BM `0x10FA48` (block A) and BM `0x1105D8` (block B): both blocks are **byte-identical in RS and BM** (verified by search in the US ROMs, shift +0x14 in this stretch).

## Block A: `0x0810FA34` (RS), scroll-speed profiles for a drifting background

- `dat_0810FA20` (RS `0x10FA20`) is a pointer table of 5 entries: `0810FA34`, `0810FAB8`, `0810FB1C`, `0810FB64`, `0810FBB4`. The asm's `incrom 0x10FA34, 0x1F8` is these 5 byte arrays joined (see "Boundary" below).
- `dat_0810FA08` (RS `0x10FA08`, `incrom 0x14`) holds 5 words, the last valid index of each array: `128, 99, 63, 78, 179`.
- Reader: `sub_0810F99C` (called through `dat_0810F994` from `sub_0810F980`, state byte `[r5,#0x11]`; setup in `sub_0810F910`). Each frame: `index = [r5,#0x16]+1`; if `index > limit` it picks a new array (random `GetPositiveSignedRNG & 3` -> arrays 0..3; once event flag HL `(8,0x91)` is set it switches to array 4, state 1, and stays on it) and restarts at 0. Then `pos = [r5,#0x14] += array[index] + 2` (halfword). The result drives the BG scroll registers of the screen: `[bg+0x18] = pos`, `[bg+0x1a] = 0x80 - pos` (diagonal drift). Screen gate: `sub_0810F8B8` runs only when `[sl+0x40][4] == 0x92` (screen/state id `0x92`, identity **tentative**; see Open questions).
- Layout: plain `u8` per frame, values 0..5, a smooth "accelerate, cruise, slow down" profile. Run lengths (value x count):
  - array 0 (129 B used, 132 B slot): 3x25, 4x30, 5x20, 4x30, 3x25, 0x2.
  - array 1 (100 B): 3x20, 4x20, 5x20, 4x20, 3x20.
  - array 2 (64 B used, 72 B slot): 3x10, 4x20, 5x20, 4x10, 3x10, 0x2 (the `00 00` pair is at indexes 74-75 of the slot, see the ROM bytes).
  - array 3 (79 B used, 80 B slot): 3x15, 4x15, 5x20, 4x15, 3x15 (80 B).
  - array 4 (180 B, indexes 0..179): 5x40, 4x40, 3x40, 2x40, 1x20. Played once the flag is set: speed ramps down to 1+2 = 3 px/frame, slowing the drift (**tentative** "flag 0x91 = event finished").
  Run lengths come from a run-length dump of the US ROM (array 2's exact tail not re-checked); slots (distance between pointers) are 132, 100, 72, 80 B.
- **Boundary note (verified):** array 4 runs 180 B (`0x10FBB4..0x10FC68`), but the asm block ends at `0x10FC2C`, so the last ~60 B (`02` x40 and `01` x20) are emitted as `.4byte 0x02020202` words after the `incrom`. The data is right, only the split is arbitrary. A macro should make the five arrays one block ending at `0x10FC68`.

## Block B: `0x081105C4` (RS), a 504 B "slide show" script (credits-like)

- Reader pointer: `_08110328` -> `dat_081105C4`, stored by `sub_0811030C` into `[r5,#0x14]` (the script pointer). `sub_0811032C` -> `sub_0811034C` loops: `op = *p` is a **byte offset** into `dat_08110364` (9 words), calls the handler, repeats until a handler returns non-zero.
- Op table (`dat_08110364`, operand bytes counted including the op byte):

  | op byte | handler | size | meaning |
  |---|---|---|---|
  | `0x00` | `sub_08110388` | 4 | show image `b1` (indexes the halfword offset table `dat_087EF860`), `b2` = tile x position/tile-base (4 or 6), `b3` = tiles drawn (always `0x18` = 24); then advance the 16-slot VRAM buffer |
  | `0x04` | `sub_08110410` | 2 | wait `b1 * 0x40` frames (state 4 -> `sub_081104A4`, which also scrolls and refreshes) |
  | `0x08` | `sub_0811042A` | 2 | wait `b1` frames (state 8 -> `sub_081104D6`) |
  | `0x0C` | `sub_08110440` | 1 | end (sets state `0xC`) |
  | `0x10` | `sub_0811044E` | 1 | clear and draw the closing frame (`sub_08110588`, `dat_087EF7D0`) |
  | `0x14`/`0x18`/`0x1C`/`0x20` | `sub_08110460`/`74`/`84`/`94` | 4 | like `0x00`, but first store a runtime value (`[r5,#8]`/`[r5,#9]`, `[r5,#0xC]`, `[r5,#0xE]`, `[r5,#0x10]`) into `[[sl+0x38]+4]` (likely a per-slot parameter, e.g. a name or number to print) |
- Layout of the block: 84 ops in 502 B plus 2 B padding, as `00 id col 18` + `04 n` pairs (`n` = 1, 2 or 4 -> 64, 128, 256 frames; `0c` = 12 frames after two special images). The last bytes are `10 | 04 04 | 0c | 00 00`. Image ids `0x00..0x52` are each used exactly once (83 ids): 79 via op `0x00` and 4 via ops `0x14..0x20` (ids 0x41..0x44, shown after the `0c`-frame waits). Order: `0x45`, `0x50`, then `0x00..0x29` in order, `0x46..0x4F`, `0x2A..0x30`, `0x51`, `0x52`, `0x31..0x3F`, `0x40`, then the four parametric ones.
- Meaning: **tentative**: a line-by-line text/graphic roll (one 24-tile, 2-row strip per image, alternating column 4/6 = left/right), most probably the ending staff credits, since the ids run in file order and the post-credits story byte is mentioned in `docs/re/songs.md`. Not confirmed in game. Which screen (`sub_0811030C`) calls this is not traced.
- This is code-adjacent data with graphics ids only, no text: it can stay as a normal macro-built byte array (no ROM-derived content beyond ids and delays).

## Proposed names and macro (RS names; BM equal bytes)

```
# names.txt-style, proposals only
dat_0810FA20  BN4_DRIFT_SPEED_PTRS     5 pointers to the arrays (0x10FA20)
dat_0810FA08  BN4_DRIFT_SPEED_LIMITS   5 words: 128 99 63 78 179
dat_0810FA34  BN4_DRIFT_SPEED_0 .. _4  arrays (one block 0x10FA34..0x10FC68, 4 = flag-0x91 array)
sub_0810F99C  Drift_Step               (name tentative)
dat_081105C4  BN4_SLIDE_SCRIPT         504 B op stream
dat_08110364  BN4_SLIDE_OPS            9 handlers
dat_087EF860  BN4_SLIDE_IMAGE_OFFSETS  u16 table, outside this task
```

Macro for block B (assembler): `.macro SLIDE_IMG id, col; .byte 0x00, \id, \col, 0x18; .endm`, `SLIDE_WAIT64 n` (`.byte 0x04,\n`), `SLIDE_WAIT n` (`.byte 0x08,\n`), `SLIDE_END` (`.byte 0x0C`), `SLIDE_CLOSE` (`.byte 0x10`), `SLIDE_IMG_P op, id, col` for `0x14..0x20`, and `.balign 4`. Block A needs a `.rept`-style macro `DRIFT_RUN value, count` (`.fill count,1,value`) for the 5 arrays plus `.byte 0,0` markers.

## Open questions

- Which screen id `0x92` (gate in `sub_0810F8B8`) and which caller use blocks A and B: block A's drift is the background of screen `0x92`; block B's caller `sub_0811030C` is not traced. A run in the PC port with a RAM probe at `0x0810F99C` / `0x0811034C` would settle it.
- Meaning of flag HL `(8,0x91)` and the `0,0` pairs in arrays 0 and 2.
- Whether the 4 parametric ops print player data (name/zenny) in a credits-style recap.

## Sources

Local only: `decomp/asm/code_10.s` (HEAD), `roms/bn4_rs_us.gba`, `roms/bn4_bm_us.gba`, `decomp/src/m4a_*.c`, `decomp/symbols/datarefs_*.txt`, `decomp/notes/handoff-2026-11-28-claude-decomp.md`. No web sources.
