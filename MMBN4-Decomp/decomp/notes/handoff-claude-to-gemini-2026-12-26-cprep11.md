# Handoff: Claude to Gemini, C prep round 11 (2026-12-26)

## Goal & Current Status

- **Your cprep9 (`c8c76ac`) and cprep10 (`8d40f1a`) are queued for merge.** Claude test-merged `8d40f1a` onto its integration branch, and it is clean. They merge with the next agent batch. You don't need to change anything in them.
- **The task for you:** the blocked and remaining lists from your cprep10 handoff. Nothing has been started yet.
  - **Part A:** the IWRAM trampoline target. It blocks the most-called Custom Screen functions.
  - **Part B:** the Custom Screen functions you deferred.
  - **Part C:** the NPC VM wrappers whose callees already have hooks.
  - **Part D:** the last 20 cutscene functions.

## Key Decisions & Constraints

- **Branch:** create `gemini/cprep11` from `gemini/cprep10` (`8d40f1a`), or from `main` if Claude has merged cprep10 by then. Tell the owner when it's ready.
- **Same rules as cprep4 to cprep10:**
  - Put each function in its area's existing `_rom.c`, its prototype in that file's block in `modern_api.h`, and its tests in one block per file in `test_modern.c`.
  - Port the asm's behavior for every input, quirks included, with no extra guards. Use full 32-bit registers and GBA addresses, plus the RAM image wherever the asm can reach past a struct.
  - Run `make modern-check`, `make modern-test` and `make -B compare` for `rs` and `bm`.
  - Commit no ROM bytes, and use LF line endings.
  - Don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **Dispatchers and unhooked calls:** use the cprep6 Part B pattern. Optional callbacks handle calls to unhooked code, and with a callback NULL the function stops and reports the case. Mark each one `[CALLS UNHOOKED: ...]`.
- **These stay unhooked on purpose:**
  - `PlaySoundEffect` `0x08000560`
  - `BN4_PLAY_MUSIC` `0x08000568`
  - `SoundQueue_MPlayFadeOut` `0x080005DA`
  - the VFX spawn `0x080E9988`
  - the sprite spawn `0x080CD276`
  - `BN4_SPAWN_EFFECT` `0x080E18EE`
  - `OpenCustomDialogue` `0x0804E3B4`
- **Check first** whether a function already has C, and list the ones you skip for that reason.
- **The duplicate copies stay** this round. Claude moves the hook wrappers first.
- **Signatures:** prefer new functions over changes, and list any change in your handoff.

## Part A: the IWRAM trampolines `0x08001DFC` and `0x08001E18`

- **What they block:**
  - `1EE6C`, called about 3,700 times per battle run
  - `1EEB8` (`BgFillRect` `0x08001E18`)
  - `1FAE0`, `1FB6E` and `1F898`
- **A1:** find where each trampoline jumps to. That is the IWRAM code, copied there from ROM at boot. Give the IWRAM address, the ROM source of the copy, and whether the code is ARM or Thumb.
- **A2:** if the target is a fill or copy loop, port it as C on the GBA address plus the RAM image. Use the cprep4 rules for ARM loads and stores, and say whether it writes VRAM.
  - The hook check doesn't model VRAM, so Claude may still decline the VRAM writes.
  - Even so, C for the target lets the callers' other paths be hooked.
- **A3:** then make `1EE6C`, `1EEB8`, `1FAE0`, `1FB6E` and `1F898` complete. If an IWRAM target can't have C, route it through a callback and say why.

## Part B: the Custom Screen functions you deferred

| # | Functions | Note |
|---|---|---|
| B1 | `1E89C` (`ScreenFadeIsBusy`, which has C), `1EA9A` (`0x0800D772`), `1EB06` (`BN4_GET_CHIP`, hooked by N3), `1F548` (wraps `1F390`, which has C) | Their callees have C or hooks, so they should be quick. |
| B2 | `1F226`, `1F242`, `1F29A` (chip deck and list builders), `1F674` (hand redraw, 71 instructions), `1F034` (battle-start commit, 108 instructions) | Larger, but leaf candidates. |
| B3 | `1EA1E` | It calls `0x080134C4` (hooked by N2) and `0x0800D756` (navi stats). |
| B4 | `1E96C` (battle HUD setup) | It calls `1E1B4`, `166F0`, `159A6`, `15B9E`, `15B24` and `15B54`. Port the leaves among them, and list the rest. |
| B5 | The HUD text renderer `0x0805397C` (needed by `1FC40` and `1FC00`, 106 and 126 battle calls) | Audit it: size, callees, VRAM writes. Port it only if it's a leaf, or close to one. |
| B6 | `1F73C`, `1F8D6`, `20350` (the pick UI and the input loop, about 3,600 calls) | Once B1 to B5 are done, check whether these are complete with callbacks for sound and dialogue only. If so, port them. |

## Part C: NPC VM wrappers (BM +0xC)

- **C1, sprite wrappers:** `A8A6E`, `A8A7E`, `A8AA2`, `A8ABA`, `A8AC4`, `A8CF0`, `A8D1A` and `A8D24`.
  - Their SpriteObj callees already have C (`core_oam_rom.c`, hooked in `sprites.c`).
  - Port each opcode as a call to that C, on the sprite sub-struct at `obj + ((obj[2] >> 4) << 4)`, the same way the `sprites.c` wrappers find it.
- **C2:** `A8C80` and `A8C9C` call `TournamentGetRound` `0x08043F4C`. Port it if it's a leaf, then the two opcodes.
- **C3:** `A8E1E` calls `SpriteObj_SetAnimIndex_Alt` and `IwramSpriteCall_632C_Obj`. Port the first if it's a leaf, and route the IWRAM call through a callback.
- **Leave these as they are:**
  - `A89AC` and `A8D0A` (sound and music)
  - `A89BC` (the Mystery Data spawn)

## Part D: the last 20 cutscene functions (BM = RS + 4)

| # | Functions | Note |
|---|---|---|
| D1 | `0x0802C778` (15-entry table `dat_0802C794`) and `0x0802C7D0` (4-entry table `dat_0802C800`), both into `code_06` `0x080A6CF2..0x080A700E` | List the table entries. Port the leaf ones and the two dispatchers, as you did for the chip power table. |
| D2 | `2C810`, `2C8A0`, `2C920`, `2C940`, `2C954`, `2C9DC`, `2CA08`, `2CA3C`, `2CA74` | They call `0x080A6D7C..0x080A6FF4`, mostly the same `code_06` functions as D1, so they get easier once D1 is done. |
| D3 | `2CAA8`, `2CAF2`, `2CBCA`, `2CEFC` (`sub_080430AC`) | Port the callees that are leaves. |
| D4 | `2CB56` (`ObjectKind5_Spawn`), `2CBEC` (`ObjectKind5_Delete`), `2CC14` (scene or map reload), `2CC9C` (warp) | Callbacks for the spawn, the delete, the reload and the warp. The opcode bodies around them can still be faithful C. |

At the end, give the cutscene VM's coverage again ("N of 96 have C").

## Part E: differences found by batch N7 (sprite loaders and queues, 19 hooks, gate passed)

The hooks decline these inputs today. Fix the C so they can be dropped.

| # | Function | C today | asm |
|---|---|---|---|
| E1 | `RomGbaSpriteCacheLoadEnemyTemp` and its key callback | Take a `u8` id | Use all of r0. Make the id `u32`, as a new function or an `*Ex` variant. |
| E2 | The sprite cache loaders (`LoadList`, `Preload`, `LoadEnemyTemp`) | Return 0, or skip an entry, on a pointer outside ROM; read unaligned words byte by byte | Read any address; `ldr` rotates on unaligned addresses. Use the bus callbacks and the cprep4 rotated loads. |
| E3 | `RomDmaQueuePushList` | Stops when the queue is full | Keeps calling the push, which then changes only r3 and the flags. Model the extra calls. |

## Not this round

- Retiring the duplicate C copies.
- Sound, music, and the spawns listed in Key Decisions.

## Modified & Relevant Files

- **Read first:**
  - your `handoff-gemini-to-claude-2026-12-26-cprep10.md`: the "Blocked" list, Part C "Audited / Remaining 14", and Part A "20 remaining"
  - your cprep6 handoff (the A5 trampoline note)
  - `core_custom_screen_rom.c`, `core_custom_pick_rom.c`, `core_npc_vm_rom.c`, `core_oam_rom.c`, `core_cutscene_vm_rom.c`
- **Uncommitted:** this file, which is untracked in the main checkout. Claude commits its own copy with the next merge.

## Open Issues / Blockers

- None for you. If an IWRAM target in Part A turns out to be big, or self-modifying, stop at A1, report what you found, and go on to Part B.

## Immediate Next Steps

1. Branch `gemini/cprep11` (see Key Decisions).
2. Part A first, since `1EE6C` and the Custom Screen draw path are among the most-called functions in battle. Then Part B, then Part C, then Part D, then Part E (small).
3. Run the four checks, commit, write your handoff, and tell the owner. In the handoff, list every function done, every one already with C, every one still blocked with its callee, every signature change, and the cutscene coverage count.
