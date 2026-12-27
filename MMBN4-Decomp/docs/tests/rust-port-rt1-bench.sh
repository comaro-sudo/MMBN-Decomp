#!/usr/bin/env bash
# RT-1 timings: split.py vs mmbn-split, c_to_inc.py vs mmbn-split c-to-inc, and a whole
# `make -B compare` both ways. Run it in WSL on a quiet machine:
#
#   bash docs/tests/rust-port-rt1-bench.sh OUT_DIR
#
# It builds inside decomp/build/ (and rewrites decomp/rom.s with the same content).
set -euo pipefail
GAME=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$(mkdir -p "${1:?usage: rust-port-rt1-bench.sh OUT_DIR}" && cd "$1" && pwd)
cd "$GAME/decomp"
unset MMBN_PY_TOOLS
BIN=tools/rust/target/release/mmbn-split
make -B compare VERSION=rs >/dev/null
make -B compare VERSION=bm >/dev/null
for v in rs bm; do
    hyperfine -N --warmup 3 --runs 20 --export-markdown "$OUT/split-$v.md" \
        "python3 tools/split.py $v" "$BIN $v"
done
for c in "--old-agbcc src/m4a_body.c" "--agbcc src/m4a_cmds.c" "src/bios_swi.c"; do
    n=$(basename "${c##* }" .c)
    hyperfine -N --warmup 3 --runs 20 --export-markdown "$OUT/c2inc-$n.md" \
        "python3 tools/c_to_inc.py $c $OUT/py.s" "$BIN c-to-inc $c $OUT/rs.s"
done
hyperfine --warmup 1 --runs 10 --export-markdown "$OUT/make-rs.md" \
    "env MMBN_PY_TOOLS=1 make -B compare VERSION=rs" "make -B compare VERSION=rs"
