# Plan C-2: batch 8 (N7), sprite loaders, camera scroll and the GFX queues

Batch N7 of [`plan/decomp/07-batch-survey.md`](../../plan/decomp/07-batch-survey.md). The hook harness, the per-call proof, the fuzz and the diff are those of [hle-c1.md](hle-c1.md) and [hle-c2.md](hle-c2.md).

## Batch 8 (2026-12-26)

**Result:** 19 more functions, all of the batch. All match the asm on random inputs, and on every accepted corpus call. No decomp C changed.

The C is `core_sprite_loader_rom.c`, `core_camera_scroll_rom.c`, `core_queues_rom.c` and `core_records_rom.c` (the first three added to `ports/pc/CMakeLists.txt`); the hooks are `ports/common/hle/sprite_loader.c`. `lz77_scan` and `lz77_unpack` (the BIOS's accesses and cost) moved unchanged from `save_lz77.c` to `hle_util.h`, as the loaders need them too.

| Function | Address | Contract the wrapper keeps |
|---|---|---|
| `SpriteCache_LoadList` | `0x08002A4A` | push {r4-r7, lr}, {r8, sb}; per entry {r7}, {r1, r2, r4-r6} and the BIOS stall's {r2, lr}; r0 = 1/0; r1, r2 = the caller's r8, sb; r3 = 0 or curDst + size of the refused entry; lr = the last `bl`'s return |
| `SpriteCache_Preload` | `0x08002AEC` | as above with {r8, sb, ip}; r1-r3 = r8, sb, ip |
| `SpriteCache_LoadEnemyTemp` | `0x08002BA6` | as above, plus `ClearNextSlot`'s nine words |
| `EnemyRecord` | `0x08011878` | r0 = table + 12 × id, r1 = 12 × id, flags of the `adds` |
| `CameraApplyScroll{All3, Bg01, Bg1Only, Bg0Only}` | `0x080260BC`.. (BM +4) | r1 = x or 0, r2 = y, r3 = render state, r4 = 0xFF, r5 = camera, r7 = sl |
| `SoundQueue_Clear`, `Enqueue` | `0x08000702`, `073C` | the stack words, registers and flags |
| `SoundQueue_Process`, `DmaQueue_Process` | `0x0800070E`, `0808` | **empty queue only** |
| `DmaQueue_Clear` | `0x08000800` | r0 = the count's address, r1 = 0 |
| `DmaQueue_Push{Dma3, Mode1, Mode2}` | `0x08000874`..`087C` | the entry; r3 = the control word, or the count's address when full |
| `DmaQueue_PushList{Dma3, Mode1, Mode2}` | `0x080008C4`..`08F4` | the entries; r1-r3, lr as the last push leaves them |

### Declined (the asm runs)

- Loaders: a list or formation that leaves ROM, a table offset or pointer that is not word-aligned (the asm's `ldr` rotates), a header that is not LZ77 type `0x10` or a stream the BIOS model refuses, a destination outside EWRAM or over the cache header. `LoadEnemyTemp`: an id above `0xFF` (the C takes a byte).
- `EnemyRecord`: an id above `0xFFFF`.
- Camera: `sl`, the camera or the render state not in EWRAM.
- `SoundQueue_Process` with a queued entry: it calls game code.
- `DmaQueue_Process` with a queued transfer: it writes VRAM, PRAM, OAM or the DMA registers, which check mode does not compare. **In a battle most of these calls are declined**, so the transfer path is still asm only.
- Queue writers: a negative count; a list inside the queue or longer than 200 items.

### Fuzz inputs and the write log

Sprite lists and formations must be ROM data, so the fuzz harvests them from the ROM (the list tables of `LoadList`'s callers, and formation-shaped records). It sets the cache header itself, with the heap end inside `0x0202B400`..`0x0202DBFF` (or at the budget, where nothing is unpacked). Check mode logs 1,024 changed bytes per call for these functions, so the heap is pre-filled with the unpacked bytes, about 1 in 32 changed.

For the same reason **an in-game load with real data counts as declined** in check mode (RS walk 1 of 3 `LoadList` calls, BM battle 1 `Preload`, RS forced 1 `LoadList`). One extra run was made with temporary, uncommitted changes: the loaders' log raised to `0x40000` and every pre-filled byte wrong. All three corpus runs and 100 fuzz calls per function: **0 mismatches, 0 declined loader calls**. A lasting fix is one line in `hle_core.c` (give `SpriteCache_Load*` and `SpriteCache_Preload` the LZ77 log size).

### The sprite heap and the scratch ranges

`SpriteCache_Init` is called with `0x02014000` or `0x02038800`. The loaders stop below `0x02040000` (`LoadList`) or `0x02033000` (`Preload`, `LoadEnemyTemp`). So the fuzz scratch ranges are inside what the heap may use: this batch's `0x0202B400`..`0x0202DBFF` in the low heap, and `0x0203DC00`.. and `0x0203F000`.. in the high one. In the three runs the heap reached about `0x02018BB8` (low) and `0x0203D074` (high), so the low heap never got to this batch's range, but the high heap came within `0xB8C` bytes of batch 6's nodes. The fuzz runs after the game run, so nothing is disturbed.

### Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function, RS walk and BM battle, all 249 hooks | **0 mismatches**; all 19 new functions called. Declined among them: `EnemyRecord` 16 (ids above `0xFFFF`), queued-queue calls of the two `Process` hooks |
| Mutation, each of the 19 (RS, 1,400 frames, 20 fuzz calls) | all caught |
| Game corpus, all 249 hooks | 0 mismatches in all three runs (table below) |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..1727, RS forced 6..802. BM's one extra frame, 1727, comes from `SpriteCache_Preload` (below) |
| `smoke.py -k hle` (`MMBN_PY_TOOLS=1`), `mmbn-qa smoke -k hle` | identical line from both: 2,008,311 calls of 249 functions match, 96 required reached, broken `GetRNG` caught |
| GCC `-Wall -Wextra` | clean |

The preload's frame: the hook writes the whole unpacked data at once and then charges the cycles, while the asm writes it over about 330,000 cycles. A frame that ends inside the call therefore sees different RAM; the next frame matches again. With every other hook on and only this one added, BM goes from 6..848 to 6..1727 with one more divergent frame.

| Function | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `SpriteCache_LoadList` | 3 (1 declined) | 1 | 1 (1 declined) |
| `SpriteCache_Preload` | 0 | 1 (1 declined) | 1 |
| `EnemyRecord` | 0 | 5 | 12 |
| `CameraApplyScrollAll3` / `Bg01` / `Bg1Only` / `Bg0Only` | 3 / 0 / 0 / 0 | 0 / 1 / 1 / 0 | 0 / 0 / 1 / 1 |
| `SoundQueue_Clear` | 1 | 1 | 1 |
| `SoundQueue_Process` | 3,259 (5 declined) | 5,469 (177 declined) | 3,964 (52 declined) |
| `SoundQueue_Enqueue` | 6 | 179 | 54 |
| `DmaQueue_Clear` | 3,260 | 5,470 | 3,965 |
| `DmaQueue_Process` | 3,259 (315 declined) | 5,469 (4,029 declined) | 3,964 (3,123 declined) |
| `DmaQueue_PushMode2` | 566 | 13,690 | 9,646 |
| `DmaQueue_PushListMode2` | 0 | 3 | 3 |

The other five (`LoadEnemyTemp`, `PushDma3`, `PushMode1`, the list pushes of modes 0 and 1) are not reached.

### Cycle charges

`--hle probe` medians where the corpus reaches the function: camera 32 to 42, queue process 29 and 81, enqueue 52, clears 1831 and 15, mode 2 push 90, list push 25 + 155 per item, enemy record 17. The loaders charge the BIOS model's LZ77 cost plus a per-entry overhead; on the four loading calls of the corpus this is 3 to 14 % under the probe's time, which includes the interrupts taken during the call. Large charges are burnt in slices, so interrupts land.

### Open

- `LoadEnemyTemp`, the `Push` entries of modes 0 and 1 and the list pushes of modes 0 and 1 are not reached by any run: fuzz only.
- `required`: the 10 functions the smoke runs reach themselves and no other hooked function's fuzz calls (`EnemyRecord`, `DmaQueue_Clear` and `PushMode2` are called nested).
- A queued `SoundQueue_Process` or `DmaQueue_Process` call is not proved.
