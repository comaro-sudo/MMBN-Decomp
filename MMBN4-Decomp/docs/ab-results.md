# A/B results: Rust ports vs the originals

One row per A/B test. Rule (owner): outputs identical first; then keep the faster one, or Rust when the speeds
are within noise. Details and raw numbers are in each test's own file.

| Date | Test | Inputs | Outputs | Median time (original / Rust) | Kept | Details |
|---|---|---|---|---|---|---|
| 2026-12-13 | R-1 to R-4: host tools (regen core, emitters, coverage, QA) | see each file | identical | regen 245 s / 55 s; emitters and coverage 2.7-7x faster in Rust | Rust (`patch/build.py` stays Python) | [r1](tests/rust-port-r1.md), [r2](tests/rust-port-r2.md), [r3](tests/rust-port-r3.md), [r4](tests/rust-port-r4.md) |
| 2026-12-27 | RT-1: whole decomp build, `mmbn-split` vs Python | `make` on one tree, 5 runs each (hyperfine) | byte-identical ROMs | 14.48 s / 12.45 s (CPU 3.99 s / 2.35 s) | Rust (`MMBN_PY_TOOLS=1` keeps Python) | [rust-port-rt1.md](tests/rust-port-rt1.md) |
| 2026-12-27 | RT-3: merge gate, `mmbn-qa gate` vs the PowerShell gate | `claude/step0` at `f0ab6b4`, 521 hooks; 6 runs, order swapped each run | 0 differences in 6 runs | 1,580.0 s / 1,583.3 s (tie, 0.2%) | Rust | [rust-port-rt3.md](tests/rust-port-rt3.md) |
