#!/bin/bash
# RT-1: the whole `make -B compare` (both ROMs) with the Rust tools vs MMBN_PY_TOOLS=1.
# Usage (WSL, quiet machine): bash docs/tests/rust-port-rt1-make-bench.sh <path to MMBN4-Decomp> [out dir]
# Checks first that each tool set builds both ROMs byte-identical, and which splitter make used.
set -e
export PATH="$HOME/.cargo/bin:$PATH"
cd "$1/decomp"
OUT="${2:-/tmp}"
(cd tools/rust && cargo build --release -p mmbn-split 2>&1 | tail -1)
echo "== check: rust";   make -B compare VERSION=rs 2>&1 | grep "mmbn-split rs\|: OK\|FAIL\|rror" | sort -u; make -B compare VERSION=bm 2>&1 | grep ": OK\|FAIL\|rror"
echo "== check: python"; MMBN_PY_TOOLS=1 make -B compare VERSION=rs 2>&1 | grep "split.py\|: OK\|FAIL\|rror" | sort -u; MMBN_PY_TOOLS=1 make -B compare VERSION=bm 2>&1 | grep ": OK\|FAIL\|rror"
echo "== bench"
hyperfine --shell=bash --warmup 1 --runs 5 --export-json "$OUT/rt1-make.json" --export-markdown "$OUT/rt1-make.md" \
  -n rust   'make -B compare VERSION=rs >/dev/null 2>&1 && make -B compare VERSION=bm >/dev/null 2>&1' \
  -n python 'MMBN_PY_TOOLS=1 make -B compare VERSION=rs >/dev/null 2>&1 && MMBN_PY_TOOLS=1 make -B compare VERSION=bm >/dev/null 2>&1'
echo "== done"
