#!/usr/bin/env bash
# RT-1 identity check: mmbn-split (split + c-to-inc) against split.py + c_to_inc.py, the whole
# `make` both ways, and the Makefile's rerun/fallback rules. Run it in WSL from anywhere:
#
#   bash docs/tests/rust-port-rt1-check.sh WORK_DIR
#
# WORK_DIR  must not exist yet (e.g. /tmp/rt1-check). The script copies decomp/ and the two US
#           ROMs there and links tools/, so it never touches the repo. Delete it yourself after.
# Needs ../tools/agbcc, ../roms/, cargo, and the decomp Python venv (PY) for disasm.py.
set -uo pipefail
GAME=$(cd "$(dirname "$0")/../.." && pwd)
W=${1:?usage: rust-port-rt1-check.sh WORK_DIR}
PY=${PY:-$HOME/.venvs/mmbn4-decomp/bin/python}
mkdir "$W" || exit 1
mkdir "$W/roms" "$W/decomp" "$W/out"
cp "$GAME/roms/bn4_rs_us.gba" "$GAME/roms/bn4_bm_us.gba" "$W/roms/"
ln -s "$(readlink -f "$GAME/tools")" "$W/tools"
tar -C "$GAME/decomp" --exclude=./build --exclude=./tools/rust/target --exclude=__pycache__ -cf - . \
    | tar -C "$W/decomp" -xf -
cd "$W/decomp" || exit 1
unset MMBN_PY_TOOLS
BIN=$PWD/tools/rust/target/release/mmbn-split
fail=0

ok()  { echo "  OK    $*"; }
bad() { echo "  FAIL  $*"; fail=1; }
same() { if cmp -s "$1" "$2"; then ok "$3 ($(wc -c < "$1") B)"; else bad "$3"; diff "$1" "$2" | head -5; fi; }

echo "== 1. make -B compare, Rust (default) and Python (MMBN_PY_TOOLS=1)"
for mode in rs_tool py_tool; do
    for v in rs bm; do
        if [ $mode = py_tool ]; then export MMBN_PY_TOOLS=1; else unset MMBN_PY_TOOLS; fi
        if make -B compare VERSION=$v > "$W/out/make-$mode-$v.log" 2>&1; then
            ok "$mode $v: $(tail -1 "$W/out/make-$mode-$v.log")"
        else
            bad "$mode $v"; tail -15 "$W/out/make-$mode-$v.log"
        fi
        mkdir -p "$W/out/$mode/$v"
        cp build/$v/rom.s build/$v/externs.inc build/$v/symbols.inc build/$v/c/*.s "$W/out/$mode/$v/"
        [ $v = rs ] && cp rom.s "$W/out/$mode/$v/top-rom.s"
    done
done
unset MMBN_PY_TOOLS
# The logs prove which tool ran.
grep -q 'mmbn-split rs' "$W/out/make-rs_tool-rs.log" && ok "default ran mmbn-split" || bad "default did not run mmbn-split"
grep -q 'python3 tools/split.py' "$W/out/make-py_tool-rs.log" && ok "MMBN_PY_TOOLS=1 ran split.py" || bad "MMBN_PY_TOOLS=1 did not run split.py"
grep -q 'mmbn-split' "$W/out/make-py_tool-rs.log" && bad "MMBN_PY_TOOLS=1 still used mmbn-split"
for v in rs bm; do
    n=$(ls "$W/out/py_tool/$v" | wc -l)
    for f in "$W/out/py_tool/$v"/*; do
        same "$f" "$W/out/rs_tool/$v/$(basename "$f")" "$v $(basename "$f")"
    done
    echo "  ($v: $n intermediate files)"
done

split_cmp() {  # split_cmp <label> <version>
    local l=$1 v=$2 d="$W/out/split-$1-$2" f
    mkdir -p "$d/py" "$d/rs"
    for t in py rs; do
        if [ $t = py ]; then python3 tools/split.py $v > "$d/$t.out"; else "$BIN" $v > "$d/$t.out"; fi
        [ $? -eq 0 ] || bad "$l $v: $t split failed"
        cp build/$v/rom.s build/$v/externs.inc build/$v/symbols.inc "$d/$t/"
        cp rom.s "$d/$t/top-rom.s"
        if [ -d build/bm/norm ] && [ $v = bm ]; then cp build/bm/norm/asm/bm/*.s "$d/$t/" 2>/dev/null; fi
    done
    same "$d/py.out" "$d/rs.out" "$l $v stdout: $(cat "$d/py.out")"
    for f in "$d/py"/*; do same "$f" "$d/rs/$(basename "$f")" "$l $v $(basename "$f")"; done
}

echo "== 2. split alone, committed tree"
split_cmp merged rs
split_cmp merged bm

echo "== 3. split with not-yet-merged asm/bm/<seg>.s (BM-named, from disasm.py bm)"
for s in crt0 code_00 code_01 code_02 code_03 code_04 code_04b code_04c code_04d \
         code_05 code_06 code_07 code_08 code_09; do
    "$PY" tools/disasm.py bm "$s" --no-verify >/dev/null 2>"$W/out/disasm-$s.err" || { bad "disasm.py bm $s"; tail -3 "$W/out/disasm-$s.err"; }
done
echo "  $(ls asm/bm/*.s 2>/dev/null | wc -l) files in asm/bm/"
split_cmp unmerged bm
split_cmp unmerged rs
grep -q 'build/bm/norm/asm/bm/code_00.s' build/bm/rom.s 2>/dev/null
grep -q 'build/bm/norm/asm/bm/code_00.s' "$W/out/split-unmerged-bm/rs/rom.s" && ok "unmerged bm rom.s includes the normalized view" || bad "normalized view not included"
mkdir "$W/out/bm-views" && mv asm/bm/*.s "$W/out/bm-views/"

echo "== 4. c_to_inc: every src/*.c in every mode"
n=0; nfail=0; total=0
for c in src/*.c; do
    b=$(basename "$c" .c)
    for mode in "" "--agbcc" "--old-agbcc" "--agbcc --O1" "--old-agbcc --O1"; do
        total=$((total+1))
        tag=$b$(echo "$mode" | tr -d ' ')
        # Same output path for both (it is only written, never embedded), moved aside after.
        mkdir -p "$W/out/c/py" "$W/out/c/rs"
        python3 tools/c_to_inc.py $mode "$c" "$W/out/c/py/$tag.s" > "$W/out/c/py/$tag.log" 2>&1; rp=$?
        "$BIN" c-to-inc $mode "./$c" "$W/out/c/rs/$tag.s" > "$W/out/c/rs/$tag.log" 2>&1; rr=$?
        if [ $rp -eq 0 ] && [ $rr -eq 0 ]; then
            if cmp -s "$W/out/c/py/$tag.s" "$W/out/c/rs/$tag.s"; then n=$((n+1)); else bad "c_to_inc $mode $c differs"; fi
        elif [ $rp -ne 0 ] && [ $rr -ne 0 ]; then
            nfail=$((nfail+1)); echo "  both fail: $mode $c"
        else
            bad "c_to_inc $mode $c: exit py=$rp rs=$rr"
        fi
    done
done
ok "c_to_inc: $n identical, $nfail rejected by both, of $total"

echo "== 5. Makefile rules"
touched() {  # touched <label> <expect-regex> [make args...]
    local l=$1 re=$2; shift 2
    make build/rs/rom.s "$@" > "$W/out/rule.log" 2>&1 || { bad "$l: make failed"; tail -5 "$W/out/rule.log"; return; }
    if grep -Eq "$re" "$W/out/rule.log"; then ok "$l"; else bad "$l"; cat "$W/out/rule.log"; fi
}
make build/rs/rom.s >/dev/null 2>&1
touched "nothing changed: nothing runs" 'up to date'
sleep 1; touch tools/rust/mmbn-split/src/main.rs
touched "edited Rust source: cargo build, then split" 'cargo build'
grep -q 'mmbn-split rs' "$W/out/rule.log" && ok "... and the split reran" || bad "split did not rerun"
sleep 1; touch "$BIN"
touched "newer binary: split reruns" 'mmbn-split rs'
sleep 1; touch tools/split.py
touched "MMBN_PY_TOOLS=1 after editing split.py" 'python3 tools/split.py' MMBN_PY_TOOLS=1
touched "no cargo, fresh binary: Rust" 'mmbn-split rs' CARGO= -B
sleep 1; touch tools/rust/mmbn-split/src/main.rs
touched "no cargo, stale binary: Python" 'python3 tools/split.py' CARGO= -B

echo "== 6. modern-check and modern-test"
for t in modern-check modern-test; do
    if make -B $t > "$W/out/$t.log" 2>&1; then ok "$t: $(tail -1 "$W/out/$t.log")"; else bad "$t"; tail -10 "$W/out/$t.log"; fi
done

echo "fail=$fail"
exit $fail
