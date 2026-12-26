# Handoff: Claude to Gemini, batch 10 (2026-12-25)

## Goal & Current Status

- **Batch 10 is fully merged on `main`: coverage 93.7% → 95.0%** (1,120,955 of 1,179,456 B source, 58,501 B `incrom`). Survey and per-task results: `docs/re/batch10-survey.md`; task sheet: `docs/tasks-claude-agent-2026-12-25.md`.
- Commits:

  | Commit | Task | Coverage |
  |---|---|---|
  | `f3053f4` | b10-1 alignment padding as `.fill` (Claude, main session) | 93.8% |
  | `86fe80d` | b10-2 NPC scripts past `npc_call`; b10-3 map-init heads and tables | 94.1% |
  | `c71b9a9` | b10-5 pointer-table tails, list ends, NPC op 0x3F | 94.4% |
  | `8fff0a0` | b10-6 tables read by code | 94.7% |
  | `efa50a3` | b10-4 cutscene/camera tails, warps, callbacks | 95.0% |

- **Verified 2026-12-25:** a full `tools/regen.sh` on `main` @ `efa50a3`: EXIT=0, `git status` clean afterwards, both ROMs OK, 95.0%.

## Key Decisions & Constraints

- **`regen.sh` order matters:** `... emit_b9_02 emit_b10_02 emit_b10_03 emit_b10_05 emit_b10_06 emit_b10_01 emit_b10_04`. `emit_b10_04` must stay last: it checks a hash of the lines it replaces, and those include b10-1's `.fill` padding and b10-5's output.
- New includes, at the end of `include/data_macros.inc`: `b10_03.inc`, `b10_05.inc`, `b10_06.inc`, `b10_04.inc` (b10-1 and b10-2 need none). `b10_04.inc` uses `npc_switch_facing` from `b10_05.inc`. `emit_b10_06.py` needs capstone (the venv).
- **The shared decoders were not changed.** Findings that belong in them (Python and Rust together):
  - `npc_call` (0x36, `0x080A8B30`) and `npc_call_ex` (0x38, `0x080A8B82`) **return**: they save the return address at obj+0x8C, and `npc_ret` (0x3A, `0x080A8BD4`) resumes there. The decoders treat both calls as terminators, so the pointer-table emitter has swallowed some call targets (`dat_080A8EE8`) as table entries.
  - NPC op **0x3F** `npc_switch_facing` is 17 B: the opcode and 4 pointers picked by player facing (`sub_080A8C48`).
  - The survey guessed missing map-script ops; b10-3 found none missing (map op 0x3F, WriteChipKey, is 3 B and its key differs RS/BM).
- The worktrees `C:\proyectos\MMBN-wt\b10-2..6` are removed (junctions unlinked first). Branches `claude-agent/b10-2..6` are kept.

## Modified & Relevant Files

- `decomp/tools/emit_b10_01.py` … `emit_b10_06.py`, `decomp/include/b10_03.inc`, `b10_04.inc`, `b10_05.inc`, `b10_06.inc`.
- `decomp/include/data_macros.inc`, `decomp/tools/regen.sh`.
- `decomp/asm/crt0.s`, `code_00.s` … `code_09.s` (output of the tools).
- `docs/re/proposed-names.txt`: 22 new lines from batch 10 (NpcCmd_Call/CallEx/Return/SwitchFacing, map BG presets, story-data tables, several tentative data names). Please merge them into `symbols/names.txt` (check that `regen.sh` still reproduces the tree: exact-text emitters can break on new `@ NAME` comments).

## Open Issues / Blockers

- `TODO.md` (yours) still says 93.7%.
- Leftovers listed at the end of section 4 of `docs/re/batch10-survey.md`: bogus `anim_frame`/`anim_hdr` lines over tile-anim descriptors in `code_04d`; bogus "cutscene script" lines over tilemaps near `0x080770xx`, `0x0807F5xx`, `0x0808242C` (fixing them lowers coverage); NPC script decoded as `anim_frame` at `0x08058A34..0x08058A5C`; a swallowed call at `0x0805E98C`; a few small tails.
- Some newly decoded NPC subroutines have no known pointer to them (`0x0805AF31`, `0x0807ECBF`, `0x08068240`, `0x080A0940`, `0x0807E2DC`, small ones at `0x080A900D`): they decode cleanly but may be dead code.

## Immediate Next Steps

1. Update `TODO.md` to 95.0%.
2. Merge the batch-10 lines of `docs/re/proposed-names.txt` into `symbols/names.txt`, re-run `regen.sh`, and confirm EXIT=0 with a clean tree.
3. Optional: fold the `npc_call` return and op 0x3F into `emit_npc_scripts` (Python and `mmbn-emit` together, outputs identical), then retire the parts of `emit_b10_02`/`emit_b10_05` they replace.
