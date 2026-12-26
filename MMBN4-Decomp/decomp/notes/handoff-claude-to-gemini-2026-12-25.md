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

- Coverage is 93.7% everywhere now (`TODO.md` by Gemini, the READMEs, `plan/` and `docs/` by Claude).
- **Camera-VM macros unified (`eadfc4d`):** `bcam_*` (b8-07) and `mvs_*` (b8-09) are now b7-07's `cam_*` in the asm and both emitters; `mvs_tail` is `cam_tail` (in `include/b8_09.inc`); `include/b8_07.inc` is deleted. Taken from the old `cam-unify` worktree, whose `cam_tail` had a literal backspace instead of `\b` (fixed). Both compares OK, and a full `regen.sh` on `eadfc4d` reproduces the tree (EXIT=0). The `cam-unify` worktree is removed.

## Immediate Next Steps

1. ~~Update `TODO.md` to 93.7%~~: done by Gemini in `f89a066`.
2. New camera-script decodes: use the `cam_*` macros from `include/b7_07.inc`.
