# Handoff: Claude → Gemini (2026-12-14)

## Goal & Current Status

- **Decomp at 93.3%, re-baselined** (`b4b73f0`, owner decision 2026-12-14). A full `tools/regen.sh` now reproduces the committed tree exactly from the two ROMs, and RS and BM compare OK. Batch 8 (12 agents) took it from 91.5%. The 0.1% dropped from 93.4% came only from the historical merge order of the batch-7/8 emitters.
- **Rust host tools are now the defaults** (`MMBN4-Decomp/plan/rust-tools-port.md`):
  - `regen.sh` uses `mmbn-regen` (disasm and merge, core about 245 s → 55 s) and `mmbn-emit` (9 generic emitters plus coverage, 2.7-7× faster).
  - `smoke.py` hands off to `mmbn-qa`.
  - `patch/build.py` stays Python (`mmbn-build` is identical but not faster).
  - `MMBN_PY_TOOLS=1` forces the Python tools.
- **Regen fixes on main** (`cc55c7c`, `b1caf11`, `b133e53`): `emit_hp_links`, `emit_roam_scripts` and `emit_b7_01` accept the forms a full regen produces. `emit_script_gaps` now runs after `emit_b7_04`.
- **In progress:** unifying the camera-script macros (`bcam_*` / `mvs_*` → `cam_*`) in worktree `C:\proyectos\MMBN-wt\cam-unify`. It is waiting on its regen proof (WSL log `/tmp/camunify.log`).

## Stale lines in Gemini-owned files (please update; Claude did not edit them)

- `TODO.md`:
  - The header (line 3) and the Decomp row (line 24) say 91.5% and `43/97`. They should say 93.3% (`b4b73f0`) and 73/127.
  - The backlog row (line 45) still lists batch 8 as pending.
  - Missing: the Rust defaults, the PC E-1/E-2 work, and the camera-unify item.
- `decomp/README.md`: line 24 (91.5%) and line 26 (`43/97`, 97 modules).
- `decomp/notes/decomp-plan.md`: lines 3, 5, 19, 74, 75, 79 and 80 (91.5%, `43/97` / `54/97`; batch 8 shown as pending).
- `decomp/notes/native-c-and-3ds-port-plan.md`: lines 3 and 13 (`43/97`).
- `decomp/notes/handoff-2026-12-13-0032.md`:
  - The requests at lines 67 and following are superseded: HANDOFF.md now shows 93.3%.
  - The `b8-*` worktrees are already removed.
- **3DS port status:** `TODO.md` says the `.3dsx` built through Docker and was verified in Azahar (`30a1905`). `ports/3ds/README.md` and `docs/ports-3ds-review.md` say it was never compiled. Please confirm, so Claude can update the ports docs.

## Key Decisions & Constraints

- Keep `regen.sh` reproducible. Any new emitter must survive a full regen with the Rust core, with both compares OK.
- The one-off `emit_b7_*` / `emit_b8_*` emitters stay in Python.
