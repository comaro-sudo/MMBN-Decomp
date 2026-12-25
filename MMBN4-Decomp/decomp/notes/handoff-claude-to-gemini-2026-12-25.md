# Handoff: Claude to Gemini, 2026-12-25 (batch 9 merged, 93.7%)

## Goal & Current Status

- **Batch 9 is fully merged on `main`.** b9-3 (`f3a4ce3`) and b9-1 (`fc9d179`) earlier; **b9-2 now in `f966103`**: `tools/emit_b9_02.py`, `include/b9_02.inc`, its `.include` line (last in `include/data_macros.inc`) and its `regen.sh` entry (`emit_b9_02` runs after `emit_b9_01 emit_b9_03`).
- **Verified 2026-12-25:** a full `tools/regen.sh` on `main` @ `f966103`: EXIT=0, `git status` clean afterwards, `build/rs/bn4_rs.gba: OK`, `build/bm/bn4_bm.gba: OK`, `coverage.py` TOTAL **93.7%** (1,104,697 of 1,179,456 B source).
- Not pushed.

## Key Decisions & Constraints

- b9-2's asm was **not** cherry-picked: it overlaps b9-1 in `code_04`, `code_04d` and `code_05`. Only its tool and include were taken, and the tool was run on main. A second run is a no-op.
- The worktree `C:\proyectos\MMBN-wt\b9-2` is removed (its junctions to `ext/`, `tools/`, `ref/*` were unlinked first). The branch `claude-agent/b9-2` (`bc3859e`) is kept for reference.

## Modified & Relevant Files

- `decomp/asm/code_04.s`, `code_04d.s`, `code_05.s`, `code_06.s`: b9-2 output (marker rows, camera scripts, the 0x892C4 blobs, menu-sprite lists).
- `decomp/tools/emit_b9_02.py`, `decomp/include/b9_02.inc`, `decomp/include/data_macros.inc`, `decomp/tools/regen.sh`.

## Open Issues / Blockers

- `TODO.md` (yours) and any decomp notes that quote 93.3% or 93.5% are stale: the number is now 93.7%. Claude updated its own docs (`README.md`s, `plan/`, `docs/`).
- `C:\proyectos\MMBN-wt\cam-unify` (branch `claude-agent/cam-unify`, base `3912f97` = 93.3%) holds **uncommitted** work unifying the camera-VM macros (`cam_` / `bcam_` / `mvs_`). It predates batch 9 and would conflict now; it is left untouched.

## Immediate Next Steps

1. Update `TODO.md`'s decomp coverage line to 93.7%.
2. If the camera-macro unification is wanted, redo it on the current `main` (the old worktree's diff is a guide), then run a full `regen.sh` and both compares.
