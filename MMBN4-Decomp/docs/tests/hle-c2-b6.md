# C-2 batch 6: object list, object spawning and sprite cache (2026-12-26)

Harness, per-call proof and diff: [hle-c1.md](hle-c1.md); earlier batches: [hle-c2.md](hle-c2.md).

**Result:** 17 more functions (86 hooks on this branch). All match the asm on random inputs (Red Sun) and in the game (Red Sun and Blue Moon), with 0 mismatches. The C is new and works on the game's fixed RAM: `core_object_list_rom.c` and `core_sprite_cache_rom.c` in `decomp/src/modern/`. It takes a host image of EWRAM and GBA addresses.

The list's head sentinel is at `0x02009E40`, the tail at `0x0200A4C0`, the current node at `0x0200B48C`. A node is `{prev, next}`; the object the game sees (`r5`) is node + `0x10`. The sprite cache is at `0x0200F720`: count, eight u16 keys (+4), eight data pointers (+0x14), next free data address (+0x34).

All are in `code_00`, at the same addresses in Blue Moon.

| Function | Address | Contract the wrapper keeps |
|---|---|---|
| `ObjectList_Init` | `0x0800312C` | r0 = head, r1 = tail, r2 = `&current`, r3 = 0; Z = 1 |
| `ObjectList_InsertAfterCurrent` | `0x0800337C` | push {lr}; r0 = node, r1 = current, r2 = its former next; flags of `tst`/`cmp`. No current, or current = node: the `InsertTail` result, with lr = `0x0800339F` |
| `ObjectList_InsertTail`, `InsertHead` | `0x080033A4`, `0x080033BC` | r0 = r5 - 0x10, r1 = the sentinel, r2 = the former last / first node; flags of `subs` |
| `Object_Delete` | `0x080033D4` | clears the byte at r5, returns the pool slot, unlinks (the node keeps its own links), frees the sprite's affine slot (`0x08002DBE`, `0x08025CC6`, modelled inside). 4 stack words. No slot: r0 = sprite[0x11], r1 = 3, r2 = next, r3 = sprite offset, lr = `0x08003405`. Slot: r0-r3 = slot, new mask, bit, `0x0200A42C`, lr = `0x08002DEB`. C, V of `adds r5, r5, r3` |
| `ObjectSpawn_Common` | `0x08003210` | first free pool element: mask bit, `ZeroFillByWord` (its stack words and BIOS fill; lr = `0x0800094F` stays), header from five words; r0-r3 = words 0-3, r5 = object. Pool full: r0 = kind << 4, r1 = mask address, r2 = bit, r3 = pool end, r5 = 0 |
| `ObjectSpawn_1`, `_1_Last`, `_3`, `_3_Last`, `_3_First`, `_4`, `_1_Last2` | `0x080032B8`, `D4`, `F0`, `0x0800330C`, `28`, `44`, `60` | push {r7, lr}; r0-r4 on the stack; the above, then one of the three inserts; the whole stack of the nested calls |
| `SpriteCache_Init` | `0x08002A18` | r0 = `0x0200F734`, r1 = 0, r2 = 0xFF, lr = `0x08002A49`; Z = C = 1; 9 stack words (below) |
| `SpriteCache_Lookup` | `0x08002ACA` | push {r5, lr}. Found: r0 = pointer, r1 = 4 × slot + 0x14, r2 = slot, NZCV = 0. Not found: r0 = 0, r1 = last key, r2 = 8, Z = C = 1 |
| `SpriteCache_ClearNextSlot` | `0x08002C54` | push {r0-r7, lr}; key `0xFF7F` and pointer -1 at slot `count`; N = 1. r5 = the cache |
| `SpriteCache_Stub` | `0x08002C72` | push {r5, lr} and pop; no callers |

**Declined** (the asm runs): a list, node, cache or object pointer outside EWRAM or misaligned; an object kind above 5 in `Object_Delete`; a mask that overlaps the deleted node; a spawn kind without a pool in RAM (only 1, 3 and 4 have one); spawn parameters in the dead stack.

**Not hooked:**
- `SpriteCache_LoadList` `0x08002A4A`, `Preload` `0x08002AEC`, `LoadEnemyTemp` `0x08002BA6`: they call the LZ77 wrapper `0x08111894` or `BN4_ENEMY_RECORD`.
- `BN4_OBJECT_RUNNER` `0x0800314C`: calls game code through tables. Its gating rule is the pure `RomObjectRunnerGate`.
- `ObjectPool_ClearKind` `0x0800340C` and later: outside the batch's range.

## What the check found

- **No bug in existing C**, as none of it was used. The existing host-pointer C differs from the ROM: `RomObjectListUnlink` clears the node's links (the asm does not) and has no pool mask or affine slot; `RomSpriteCacheInit` sets NULL pointers where the ROM has `0xFFFFFFFF`.
- **A BIOS stall overwrites a stack word.** In `SpriteCache_Init`, `ZeroFillByWord` leaves a zero at sp-36. The later `HalfwordFill` SWI then pushes {r2, lr} there (mGBA's HLE BIOS), so the word ends as `0x080009DB`. The wrapper writes that. It holds for mGBA's HLE BIOS only.

## Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function (Red Sun) | **0 mismatches**, 0 declined. Nested calls raise the counts of the inserts (544 to 1,312) and `ObjectSpawn_Common` (2,400) |
| Mutation, each of the 17, 20 fuzz calls | all caught on call 1 |
| Game corpus, all 86 hooks | 0 mismatches in the three runs |
| `--diff`, all hooks | converged: RS walk 6..2185, BM battle 6..848, RS forced 6..802 |
| `make modern-check`, `modern-test`, `compare` RS and BM; host GCC `-Wall -Wextra` | pass |

In-game calls (checked), RS walk / BM battle / RS forced:

| Function | Calls |
|---|---|
| `SpriteCache_Lookup` | 14 / 4 / 9 |
| `SpriteCache_Init` | 3 / 2 / 2 |
| `ObjectList_Init` | 0 / 2 / 2 |
| `ObjectList_InsertAfterCurrent`, `InsertTail` | 0 / 4 / 5 each |
| `ObjectSpawn_Common` | 0 / 4 / 5 |
| `ObjectSpawn_1` | 0 / 3 / 4 |
| `ObjectSpawn_4` | 0 / 1 / 1 |
| `Object_Delete` | 0 / 1 / 1 |

Never reached in the game, proven on random inputs only: `InsertHead`, `ObjectSpawn_1_Last`, `_3`, `_3_Last`, `_3_First`, `_1_Last2`, `SpriteCache_ClearNextSlot`, `SpriteCache_Stub`.

## Notes

- The fuzz puts its nodes and spawn words at `0x0203DC00..0x0203DFFF`. `0x0203D000..0x0203DB6F` is part of the kind-3 object pool (`0x0203C070..0x0203DB70`), so it was not used. The fuzz also writes the real list, pools and cache.
- Cycle charges are `--hle probe` times (list functions, `Object_Delete`) or instruction-count estimates.
