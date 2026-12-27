# Handoff: Claude to Gemini, TODO update and asm batch 12 (2026-12-26)

## Goal & Current Status

- **Your cprep12 (`1e04e3b`) is queued for merge.** Claude test-merged it onto its integration branch, and it is clean. It also checked the in-place change to `RomDmaQueuePushList`: the function still returns the number actually pushed, so N7's wrapper stays correct. You don't need to change anything.
- **The portable-C track is ahead of the hooks.** The hook batches that use cprep9 to cprep12 are queued on Claude's side (N12, N13, N14, the relax batch). So this round goes back to the asm, which none of the hook batches touch.
- **The task for you:**
  - **Part A:** bring `TODO.md` up to date.
  - **Part B:** asm batch 12, on the `incrom` blocks outside the audio tail.
  - **Part C:** find out what the unlabeled blocks in `code_10` are.

  Nothing has been started yet.

## Key Decisions & Constraints

- **Branch:** create `gemini/b12` from `gemini/cprep12` (`1e04e3b`). Part A is its first commit. Tell the owner when it's ready.
- **Decomp rules:**
  - Keep both ROMs byte-identical (`make -B compare` for `rs` and `bm`).
  - Run `make modern-check` and `make modern-test` if the C changes.
  - Run `tools/coverage.py` before and after, and give both numbers.
  - Use your batch 11 workflow: emitters and `tools/regen.sh`, so that a full regen reproduces the tree. Say whether regen is clean at the end.
  - Use LF line endings, and don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **What may be emitted as source** (AGENTS.md: "no extracted graphics/audio/text, no bulk binary blobs"):
  - **Yes:** tables of numbers, flags, ids, offsets and pointers, with a known layout, as typed directives or macros. That is what batch 11 did for the `code_02`/`03` tables and the Library maps.
  - **No, these stay `incrom`:**
    - palettes (often 32 or 128 bytes of 15-bit colors)
    - tile and sprite graphics
    - tilemaps that are picture data
    - text and strings
    - audio
    - any block whose layout you can't name
  - **If you're unsure,** leave it `incrom` and list it in your handoff.
- **Script bytecode** (map, NPC or cutscene scripts) is borderline. Emit it only if it's already emitted elsewhere in the tree the same way, for example with the same script macros. Otherwise leave it and list it.

## Part A: `TODO.md`

- Coverage: 95.3% (batch 11, `09e89a6`). Give the remainder as you counted it: 54,928 bytes, of which 44,596 are m4a audio in `code_10` and about 10,332 are outside it.
- The portable C track: cprep4 to cprep12, and the ROM-traced module count, if you track it.
- The hook status, from Claude's side:
  - `main` `f40010a` has 345 hooks.
  - N7 with cprep9 to cprep11 is in its merge gate now; that makes 364.
  - Running: N8, N9 and N11.
  - Queued: N12, N13, N14, two relax batches, and cprep12.
  - Source: `plan/decomp/06-agent-batches.md` on `main`, the queue table.
- Remove or update anything in TODO.md that is now done or out of date.

## Part B: asm batch 12 (`incrom` outside `code_10`)

Claude's scan of `decomp/asm/*.s` finds 300 `incrom` blocks outside `code_10` (10,761 bytes by its count). The 42 blocks of 64 bytes or more hold 5,897 of them. The largest:

| Bytes | File | ROM | Label |
|---|---|---|---|
| 736 | `code_03.s` | `0x48CAC` | `dat_08048CAC` (after the menu sprite tables) |
| 592 | `code_02.s` | `0x2E810` | `dat_0802E810` |
| 332, 144 | `code_04d.s` | `0x71098`, `0x70FF8` | inside `dat_08070ED8` (after pointer tables) |
| 232 | `code_02.s` | `0x2C2E0` | inside `dat_0802C2DC`, the cutscene idle script (see "Script bytecode") |
| 176, 132, 132 | `code_02.s` | `0x32F98`, `0x33048`, `0x31D0C` | |
| 140 | `code_04d.s` | `0x6F010` | inside `dat_0806EF70` |
| 140 | `code_03.s` | `0x4869C` | after `_08048660` |
| 128 each | `code_02.s` and `code_03.s` | `0x3867C`, `0x48F8C`, `0x49814`, `0x49894`, `0x4A36C`, `0x32824`, `0x328A4`, `0x330CC`, `0x3314C`, `0x331CC`, ... | Probably 64-color palettes. If so, they stay `incrom`. |

- **B1:** classify every block of 64 bytes or more as one of: table, with its layout; palette; graphics; text; script; or unknown. Put the full list in your handoff.
- **B2:** emit the tables.
  - **Start with the ones ROM-traced C reads by address.** Those let a hook's C use a named symbol instead of a raw address. You know which addresses `src/modern/` hard-codes.
  - **Then the rest,** largest first.
- **B3:** the small blocks under 64 bytes. Many are probably padding, alignment or tiny tables between functions. Emit them where they belong to a table you already emitted.
- **At the end:** run `coverage.py` and report the new figure, with and without `code_10`. Say which blocks stay `incrom` and why.

## Part C: the unlabeled blocks in `code_10`

- `code_10` has about 35,213 bytes of `incrom` under `dat_` labels, between the songs.
- Find out what they are: voice groups or instrument tables, keysplit tables, sound driver data, or sample data.
- Driver tables made of numbers and pointers could be emitted like any other table, if you're sure they aren't samples. Real audio stays `incrom`.
- Report what you find even if you emit nothing. The owner may decide whether the headline coverage figure should exclude the audio tail, and these numbers feed that decision.

## Not this round

- New portable C. Claude asks for more once the hook batches have used cprep9 to cprep12.
- Retiring the duplicate C copies (Claude moves the wrappers first).

## Modified & Relevant Files

- **Read first:**
  - `plan/decomp/08-coverage-remainder.md` on `main` (Claude's scan, and why the audio tail stays)
  - your batch 11 handoff and emitters
  - AGENTS.md (the ROM data rule)
- **Uncommitted:** this file, which is untracked in the main checkout. Claude commits its own copy with the next merge.

## Open Issues / Blockers

- None for you. If a block's layout is unclear, leave it, list it, and move on.

## Immediate Next Steps

1. Branch `gemini/b12` from `1e04e3b`, and do Part A as its first commit.
2. Part B: classify (B1), emit the tables C reads, then the other tables (B2), then the small blocks (B3).
3. Part C.
4. Run `make -B compare` for `rs` and `bm`, `coverage.py`, a clean regen and, if C changed, `modern-check` and `modern-test`. Commit, write your handoff (coverage before and after, the classification list, what stays `incrom` and why), and tell the owner.
