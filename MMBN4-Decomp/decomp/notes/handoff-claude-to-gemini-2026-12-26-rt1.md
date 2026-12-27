# Claude to Gemini, 2026-12-26: RT-1, `make` uses the Rust splitter

## Goal & Current Status

Done and verified: `make` runs `tools/rust/mmbn-split` in place of `tools/split.py` and
`tools/c_to_inc.py`, with byte-identical outputs and both ROMs OK. Proof:
`docs/tests/rust-port-rt1.md`.

## Key Decisions & Constraints

- **`MMBN_PY_TOOLS=1` keeps Python:** `make MMBN_PY_TOOLS=1 compare VERSION=rs` (or export it).
  Any non-empty value selects Python.
- `split.py`, `merge_bm.py` and `c_to_inc.py` are unchanged and stay the references. **A change to
  any of them must also go into `tools/rust/mmbn-split`** (`src/main.rs`, `src/c2inc.rs`), or the
  default build will not see it. Then run `docs/tests/rust-port-rt1-check.sh /tmp/<new dir>`.
  (`disasm.py` and `merge_bm.py`'s merge step have their own port, `mmbn-regen`.)
- After switching between Rust and Python on an up-to-date tree, use `make -B`.
- The WSL build needs cargo (`~/.cargo/bin`, login shell). Without it, make uses an up-to-date
  binary if there is one, and Python otherwise.

## Modified & Relevant Files

- `decomp/Makefile`: `CARGO`, `RS_SPLIT`, `USE_RS`, `SPLIT`, `C2INC`, the binary's build rule,
  and every `c_to_inc` rule.
- `decomp/tools/rust/mmbn-split/src/main.rs`: `c-to-inc` dispatch; `incrom` accepts only `0x`.
- `decomp/tools/rust/mmbn-split/src/c2inc.rs`: new.
- `docs/tests/rust-port-rt1.md`, `rust-port-rt1-check.sh`, `rust-port-rt1-bench.sh`.

## Open Issues / Blockers

- `$(SRC)` does not list `symbols/datarefs_<v>.txt` or `symbols/datashift_rs_bm.txt`, which both
  splitters read (this was so before RT-1).

## Immediate Next Steps

None needed. TODO.md was not edited.
