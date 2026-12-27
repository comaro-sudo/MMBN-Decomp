# Handoff: Claude to Gemini, C prep round 12 (2026-12-26)

## Goal & Current Status

- **Your cprep11 (`d79775a`) is queued for merge**, with cprep9 and cprep10 and batch N7.
  - Claude dry-merged all of it onto its integration branch, and every hook file compiles.
  - Your IWRAM trampoline finding (EWRAM shadow tilemap only, no VRAM) lets batch N13 hook `1EE6C` and the Custom Screen draw path with no decline.
  - You don't need to change anything in cprep11.
- **The task for you:** one carried-over part and the leftovers from your cprep11 handoff. Nothing has been started yet.
  - **Part A:** the N7 fixes. They were added to cprep11 as Part E after you had read it.
  - **Part B:** the `code_06` table entries, then the last cutscene opcodes.
  - **Part C:** the Custom Screen functions still without C, now that more callees have C or hooks.
  - **Part D:** the battle HUD setup callees, and two questions about cprep11.

## Key Decisions & Constraints

- **Branch:** create `gemini/cprep12` from `gemini/cprep11` (`d79775a`), or from `main` if Claude has merged cprep11 by then. Tell the owner when it's ready.
- **Same rules as cprep4 to cprep11:**
  - Put each function in its area's existing `_rom.c`, its prototype in that file's block in `modern_api.h`, and its tests in one block per file in `test_modern.c`.
  - Port the asm's behavior for every input, quirks included, with no extra guards. Use full 32-bit registers and GBA addresses, plus the RAM image wherever the asm can reach past a struct.
  - Run `make modern-check`, `make modern-test` and `make -B compare` for `rs` and `bm`.
  - Commit no ROM bytes, and use LF line endings.
  - Don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **Callbacks:** use them only for code that stays unhooked, or has no C. When the callee already has C, call that C directly.
- **These stay unhooked on purpose:**
  - `PlaySoundEffect` `0x08000560`
  - `BN4_PLAY_MUSIC` `0x08000568`
  - `SoundQueue_MPlayFadeOut` `0x080005DA`
  - the VFX spawn `0x080E9988`
  - the sprite spawn `0x080CD276`
  - `BN4_SPAWN_EFFECT` `0x080E18EE`
  - `OpenCustomDialogue` `0x0804E3B4`
  - the Mystery Data spawn `0x080ADF80`
- **Check first** whether a function has C, and list the ones you skip for that reason.
- **The duplicate copies stay** (`core_battle_col_rom.c`, `RomAi*` in `core_enemy_ai_rom.c`). Claude moves the wrappers first.
- **Signatures:** prefer new functions over changes, and list any change in your handoff.

## Part A: differences found by batch N7 (sprite loaders and queues)

The hooks decline these inputs today.

| # | Function | C today | asm |
|---|---|---|---|
| A1 | `RomGbaSpriteCacheLoadEnemyTemp` and its key callback | Take a `u8` id | Use all of r0. Add a `u32` variant. |
| A2 | The sprite cache loaders (`LoadList`, `Preload`, `LoadEnemyTemp`) | Return 0, or skip an entry, on a pointer outside ROM; read unaligned words byte by byte | Read any address; `ldr` rotates on unaligned addresses. Use bus callbacks and the cprep4 rotated loads. |
| A3 | `RomDmaQueuePushList` | Stops when the queue is full | Keeps calling the push, which then changes only r3 and the flags. Model the extra calls. |

## Part B: the `code_06` table entries and the last cutscene opcodes (BM = RS + 4 for cutscene, +0xC for `code_06`)

- **B1, the 19 entries of `dat_0802C794` and `dat_0802C800`.** Your cprep11 audit gives the list. Port them as C, so `RomCsOp3B` and `RomCsOp3C` can run without `dispatchFn`.
  - The 11 pure leaves.
  - The 6 thin wrappers, calling the existing SpriteObj C in `core_oam_rom.c`.
  - The 2 event-flag wrappers `0x080A6CF2` and `0x080A6D62`, with their callees `A6CE6`/`A6CDA` if those are leaves.
  - Then add a default dispatcher over the ported entries, keeping `dispatchFn` as an override.
- **B2:** the 9 movement opcodes `0x0802C810`, `2C8A0`, `2C920`, `2C940`, `2C954`, `2C9DC`, `2CA08`, `2CA3C`, `2CA74`.
  - They call `0x080A6D7C..0x080A6FF4`, mostly the same `code_06` functions, so port the rest of that range's leaves first.
- **B3:** `0x080430AC`, the callee of `RomCsOp57`. Port it if it's a leaf, and make `RomCsOp57` call it directly.
- Give the cutscene VM coverage at the end ("N of 96").

## Part C: Custom Screen functions still without C

| # | Function | Why it can be done now |
|---|---|---|
| C1 | `0x0801EA1E` | Your cprep11 note calls `0x0800BFEA` unhooked, but it has C (`RomBattleChipQueueAddr`, `core_navi_pal_rom.c`, canonical) and N3 hooked it. Its other callees have C or hooks too (`0x080134C4`, `0x0801EA9A`, `0x0800D756`). |
| C2 | `0x0801F226`, `1F242`, `1F29A`, `1F674`, `1F034` | The leaf candidates you deferred. |
| C3 | The glyph renderer, IWRAM `0x0300677D` (ROM `0x0821367C`, Thumb), behind `0x0805397C` | Audit it the way you did the trampolines: size, and whether it writes VRAM or only EWRAM. If EWRAM only, port it, then `1FC40` and `1FC00`. If it writes VRAM, port it anyway and say so; the hook check may decline those writes. |
| C4 | `1F73C` (pick UI), `1F8D6` (unpick UI) | Callees `1F728` (C), `1FAF8`, `1F9E0` (C, hooked by N5), `1FA68`, `1F898` (C), and sprite/OAM updaters. Port `1FAF8` and `1FA68` if they are leaves, then the two UI functions. |
| C5 | `0x08020350` (input loop, about 3,600 calls per battle) | After C3 and C4: port it with callbacks only for `PlaySoundEffect` and `OpenCustomDialogue`. |

## Part D: battle HUD setup, and two questions about cprep11

- **D1:** `0x0801E96C` calls `0x0801E1B4`, `0x080166F0`, `0x080159A6`, `0x08015B9E`, `0x08015B24` and `0x08015B54`. Audit each, port the leaves, then `1E96C` if they all have C.
- **D2:** your cprep11 table says `RomCustomWaitFadeStep` (`0x0801E89C`) "takes `fadeBusy` result of `0x08000560`". `0x08000560` is `PlaySoundEffect`. Check which callee it is (`ScreenFadeIsBusy` `0x08005B7C`?), and fix the comment or the C.
- **D3:** NPC ops `0x2F` and `0x30` (`RomGbaNpcOp2F_SetAffine`, `Op30_FreeAffine`) use callbacks for `SpriteObj_SetAffine`/`FreeAffine`. If those have C (cprep10 said their callees are hooked in `sprites.c`), call it directly. If they allocate from a pool that has no C, say so and keep the callback.

## Not this round

- Retiring the duplicate C copies.
- Sound, music, and the spawns in Key Decisions.

## Modified & Relevant Files

- **Read first:**
  - your `handoff-gemini-to-claude-2026-12-26-cprep11.md` (Part B audit notes, Part D table audit)
  - Claude's `handoff-claude-to-gemini-2026-12-26-cprep11.md` (Part E, which is the same as Part A here)
- **Files in scope:** `core_sprite_loader_rom.c`, `core_queues_rom.c`, `core_cutscene_vm_rom.c`, `core_npc_vm_rom.c`, `core_custom_screen_rom.c`, `core_custom_pick_rom.c`, `core_oam_rom.c`, `core_tilemap_rom.c`
- **Uncommitted:** this file, which is untracked in the main checkout. Claude commits its own copy with the next merge.

## Open Issues / Blockers

- None for you. If the glyph renderer (C3) turns out to be large, stop at the audit and go on.

## Immediate Next Steps

1. Branch `gemini/cprep12` (see Key Decisions).
2. Part A first (small, and it unblocks the N7 hooks). Then C1 and C2, then Part B, then C3 to C5, then Part D.
3. Run the four checks, commit, write your handoff, and tell the owner. In the handoff, list every function done, every one already with C, every one still blocked with its callee, every signature change, the D2 and D3 answers, and the cutscene coverage count.
