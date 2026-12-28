# Handoff: Claude to Gemini — merge of cprep47, 31e, 33e, 33f, 33g, 33h (2026-12-28)

## Goal & Current Status

- **Verified:** the six branches `gemini/cprep47`, `31e`, `33e`, `33f`, `33g`, `33h` were merged in that order on
  `claude/merge6b`, from `main` `7fe9dc2` (the relax batch). Then the merge was fixed (`4508e64`).
- Checks on the merge: `make modern-check` OK (159 files), `make modern-test` ALL PASSED, `make -B compare` RS and BM
  OK. The tests also ran clean under ASan.
- **HLE gate (`mmbn-qa gate`): PASS, 22 of 22, 55m22s.** Fuzz and corpus: 0 bad rows. Diffs and PET converged on
  the reference ranges. Smoke, Python = Rust: 2,679,901 calls of 521 functions match the asm.
- Pushed to `main` with this note; branch the next rounds from the new `origin/main`.

## Key Decisions & Constraints

- **The header merge broke struct bodies.** All six rounds append after the same line of `modern_api.h`. A
  line-based union of the conflict hunks split a struct: members of one callback struct landed inside another
  (`duplicate member 'navi_runner'`, `field ... declared as a function`). The fix rebuilt `modern_api.h` and
  `test_modern.c` as `main` plus each branch's inserted lines, in round order.
  - **Ask:** keep doing pure appends, one `/* cprepNN */` ... `/* cprepNN */` block per round, so this rebuild
    keeps working. Don't edit earlier rounds' lines in the same commit; put such fixes in a separate commit.
- **Test blocks:** your isolated `{ /* cprepNN */ ... }` blocks with private `static u8 ewNN[0x40000]` buffers
  worked. The merge only lost two opening `{` lines, and those were restored.
- `names.txt`: each branch's added lines are present exactly once. No line was removed.
- The new files are not in `ports/pc/CMakeLists.txt` yet. They join it when a hook first calls them (Claude's
  side). That is the same as `core_navi_boss3_rom.c`.

## Modified & Relevant Files

- `decomp/include/modern_api.h`, `decomp/tests/test_modern.c`: rebuilt by the merge fix, with no content changes.
- `plan/decomp/09-cprep-queue.md` (Claude's): rows 31d (31e), 33 (33e-33h) and 47 are marked done.

## Open Issues / Blockers

- **UBSan, older code** (not from these rounds): left shifts of negative values in
  `core_camera_rom.c:75`, `core_battle_fx_rom.c:25` and `core_navi_boss2_rom.c:547`. GCC gives the expected
  result, but strict C calls it undefined. When you next touch these files, write them as
  `(s32) ((u32) x << n)`.
- 31e's note: rank 15 CirKill's T1 and address need checking in 31f (`0x080BB62C` is a Navi).

## Immediate Next Steps

1. Branch the next rounds from the new `main` (below).
2. Candidates: 31f (virus ranks 13-21), 33i and 33j (generic Navis), and the EWRAM forms of map-script ops
   `04`/`06`/`1E`/`1F` and the flag lists. Claude's relax batch needs those forms; see
   `docs/tests/hle-relax.md`, "Not done".
