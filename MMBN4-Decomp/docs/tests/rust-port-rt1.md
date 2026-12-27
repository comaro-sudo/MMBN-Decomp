# RT-1: the decomp build path in Rust (2026-12-26)

Rust port round 2, package RT-1. `make` now runs `mmbn-split` instead of `python3 tools/split.py`
and `python3 tools/c_to_inc.py`. The Python tools stay as the references (`MMBN_PY_TOOLS=1`).

## What changed

- `decomp/tools/rust/mmbn-split`: `split` was already a port of `split.py` (R-2). New subcommand
  `c-to-inc` (`src/c2inc.rs`) ports `c_to_inc.py`. agbcc, old_agbcc, `arm-none-eabi-cpp` and
  `arm-none-eabi-gcc` stay external.
- One parity fix: the Rust `incrom` rebase also accepted `0X`, which `merge_bm.py` does not.
- `decomp/Makefile`: uses the binary by default. With cargo on the PATH, make builds it when it is
  missing or older than its sources; without cargo it uses an up-to-date binary if there is one,
  and Python otherwise. `$(SRC)` and every `build/<v>/c/*.s` depend on the binary, so an edited
  Rust source or a newer binary reruns the steps.

Windows and WSL share `tools/rust/target/` without trouble: the outputs have different names
(`mmbn-split.exe` and `mmbn-split`), and after building on one side the other stays fresh
(checked both ways). No separate `--target-dir`.

## Identity proof

`bash docs/tests/rust-port-rt1-check.sh /tmp/rt1-check` (in WSL; works on a copy). Result
2026-12-26: `fail=0`.

| Check | RS | BM |
|---|---|---|
| `make -B compare`, Rust | OK | OK |
| `make -B compare`, `MMBN_PY_TOOLS=1` | OK | OK |
| `rom.s`, `externs.inc`, `symbols.inc`, `build/<v>/c/*.s` between the two builds (and top `rom.s` for RS) | identical (20 files) | identical (19 files) |
| `split` run directly, committed tree (files and stdout) | identical | identical |
| `split` with 14 not-yet-merged `asm/bm/<seg>.s` (from `disasm.py bm --no-verify`), including the normalized `build/bm/norm/` files | identical | identical |

`c_to_inc`: every `src/*.c` (16 files) in the modes default, `--agbcc`, `--old-agbcc`,
`--agbcc --O1` and `--old-agbcc --O1`: 61 outputs identical; the other 19 combinations are
rejected by the compiler with both tools (they are not modes the Makefile uses for those files).

Makefile rules: nothing reruns when nothing changed; an edited Rust source rebuilds and reruns;
a newer binary reruns; `MMBN_PY_TOOLS=1` runs `split.py` after it is edited; without cargo a
fresh binary is used and a stale one falls back to Python. `modern-check` (140 files) and
`modern-test` pass.

## Timings

`docs/tests/rust-port-rt1-bench.sh`, 2026-12-26 22:28-22:32, WSL Ubuntu-24.04, tree on `/mnt/c`,
3 warm-up runs and 20 runs, no other heavy job seen (sampled every 10 s). hyperfine 2.0 printed
means, not medians.

| Step | Python (mean ± σ) | Rust (mean ± σ) | Rust is |
|---|---|---|---|
| `split rs` | lost (see below) | lost (see below) | 4.0x faster |
| `split bm` | 2.149 ± 0.363 s | 0.510 ± 0.096 s | 4.2x faster |
| `c_to_inc --old-agbcc src/m4a_body.c` | 237.0 ± 22.9 ms | 146.3 ± 39.1 ms | 1.6x faster |
| `c_to_inc --agbcc src/m4a_cmds.c` | 217.3 ± 28.4 ms | 100.3 ± 8.8 ms | 2.2x faster |
| `c_to_inc src/bios_swi.c` (gcc) | 230.2 ± 144.8 ms | 64.3 ± 20.3 ms | 3.6x faster |

The top of the 2026-12-26 log, with the two `split rs` means, was overwritten; only its ratio
survived.

### The whole build (2026-12-27)

`docs/tests/rust-port-rt1-make-bench.sh`, 2026-12-27 16:12-16:14, WSL Ubuntu-24.04, tree on `/mnt/c`
(main `ee1240e`), hyperfine 2.0 with `--shell=bash`, 1 warm-up and 5 runs each. Quiet machine: no
agent, gate or Gemini job running. One run = `make -B compare` for RS, then BM.

- **Identity first:** both tool sets build both ROMs OK (`bn4_rs.gba: OK`, `bn4_bm.gba: OK`), and
  the make output shows each used its own splitter (`mmbn-split rs` and `c-to-inc`; `python3
  tools/split.py rs`).

| Tools | Runs (s) | Median wall | Mean ± σ | Median CPU |
|---|---|---|---|---|
| Rust (default) | 12.39, 12.70, 12.45, 12.74, 12.41 | **12.45 s** | 12.54 ± 0.17 s | 2.35 s |
| Python (`MMBN_PY_TOOLS=1`) | 14.60, 14.94, 14.46, 14.45, 14.48 | **14.48 s** | 14.59 ± 0.21 s | 3.99 s |

- **Result:** Rust's slowest run is faster than Python's fastest, so the difference is real: the
  whole build is **about 14% faster** (2.0 s per RS+BM build), with about 40% less CPU time. The
  tools are a small part of the build; most of it is the assembler and linker, which both share.

**Decision:** Rust is the default: identical output and faster in every step measured.
