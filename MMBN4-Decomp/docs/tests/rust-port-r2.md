# R-2: generic emitters and coverage in Rust (2026-12-13)

Package R-2 of `plan/rust-tools-port.md`. Branch `claude-agent/rust-2`.

## What was ported

Subcommands of `mmbn-emit` (`decomp/tools/rust/mmbn-emit`, pure std). Run from `decomp/`: `mmbn-emit <tool> [--decomp DIR]`.

| Subcommand | Python original | Status |
|---|---|---|
| `coverage [rs\|bm]` | `coverage.py` | identical, faster |
| `emit_spawn_lists` | same name `.py` | identical, faster |
| `emit_cutscenes` | | identical, faster |
| `emit_map_scripts` | | identical, faster |
| `emit_cutscene_scripts` | | identical, faster |
| `emit_ptr_tables` | | identical, faster |
| `emit_npc_scripts` | | identical, faster |
| `emit_desc_tables` | | identical, faster |
| `emit_versioned_npcs` | | identical, faster |
| `emit_script_gaps` | | identical, faster |

All of regen.sh's looped generic phase plus `emit_script_gaps` is done. The one-off `emit_b7_*`, `emit_b8_*` and other single-table emitters stay Python. The op tables are in `src/specs.rs`, generated from the Python dicts.

## Identity proof

1. In WSL, copied the committed decomp tree, ran `disasm.py` (fast, then verified) and `merge_bm.py` for all 14 segments, as `regen.sh` does. That is the input state.
2. Duplicated it. `docs/tests/rust-port-r2-check.sh` then runs regen.sh's emit phase (the 4-pass generic loop, then the single-table emitters up to and including `emit_script_gaps`) in both copies: Python in one, Rust for the nine ported emitters in the other (non-ported ones run in the Python copy and the result is copied over). After every step it compares stdout and `diff -rq asm`.
3. Result: no stdout or tree difference at any step; the final `diff -r` (excluding `__pycache__`) is empty. The emitters did real work (all 4 passes changed the tree).
4. In the Rust copy: `make -B compare VERSION=rs` -> `build/rs/bn4_rs.gba: OK`, `VERSION=bm` -> `build/bm/bn4_bm.gba: OK`.
5. `coverage`: output byte-identical to `coverage.py` on the committed tree for both `rs` and `bm`.

(Not run: the full one-off b7/b8 tail of regen.sh; those are untouched Python.)

## Timing

`docs/tests/rust-port-r2-bench.sh`: each emitter on its saved pass-1 input, Python and Rust interleaved, 1 warm-up plus 5 timed runs, median wall ms. WSL Ubuntu, 12 cpus. Run A: load about 3 (other agents' builds around). Run B: right after a heavy check, load about 1.8 and noisier disk. Medians:

| Emitter | Python A | Rust A | Speedup A | Python B | Rust B | Speedup B |
|---|---|---|---|---|---|---|
| emit_spawn_lists | 264 | 79 | 3.3x | 334 | 123 | 2.7x |
| emit_cutscenes | 73 | 19 | 3.8x | 283 | 76 | 3.7x |
| emit_map_scripts | 170 | 31 | 5.5x | 333 | 50 | 6.7x |
| emit_cutscene_scripts | 327 | 45 | 7.3x | 1179 | 290 | 4.1x |
| emit_ptr_tables | 295 | 65 | 4.5x | 799 | 149 | 5.4x |
| emit_npc_scripts | 440 | 66 | 6.7x | 941 | 148 | 6.4x |
| emit_desc_tables | 571 | 121 | 4.7x | 1705 | 575 | 3.0x |
| emit_versioned_npcs | 101 | 26 | 3.9x | 190 | 57 | 3.3x |
| emit_script_gaps | 178 | 45 | 4.0x | 401 | 105 | 3.8x |
| coverage (committed tree) | 546 | 78 | 7.0x | | | |

Rust is 2.7x to 7x faster on every emitter. In absolute terms the whole generic phase is a few seconds, so regen.sh (dominated by `disasm.py`) gains little; the point is that it is identical and not slower.

## regen.sh

`tools/regen.sh` now calls `run_emit`: the Rust binary (`tools/rust/target/release/mmbn-emit`, `cargo build --release`) for the nine ported emitters when it exists, else Python. `MMBN_PY_TOOLS=1` forces Python. Single-table emitters are unchanged (Python).

## Notes

- Regex semantics were hand-ported (no regex crate). Non-ASCII bytes count as word characters for `\b`; no difference showed on the real tree.
- `coverage` does not need the ROMs.
