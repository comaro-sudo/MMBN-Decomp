#!/usr/bin/env bash
# R-2 benchmark: median wall time of the Python and the Rust version of each generic emitter on the
# same input (the snapshots rust-port-r2-check.sh saved). Run in WSL, on a quiet machine if possible.
#
#   rust-port-r2-bench.sh WORK_DIR RUST_BIN [RUNS]
#
# WORK_DIR  the directory rust-port-r2-check.sh used (holds py/ and snap/<emitter>/asm)
set -uo pipefail
WORK=$1; RB=$2; RUNS=${3:-5}
PY=${PY:-$HOME/.venvs/mmbn4-decomp/bin/python}
B="$WORK/bench"; rm -rf "$B"; mkdir -p "$B"; cp -r "$WORK/py/decomp" "$B/decomp"; cp -r "$WORK/py/roms" "$B/roms"
echo "load: $(cut -d' ' -f1-3 /proc/loadavg)  cpus: $(nproc)"
median() { sort -n | awk '{a[NR]=$1} END{print a[int((NR+1)/2)]}'; }
printf "%-24s %10s %10s %8s\n" emitter py_ms rust_ms speedup
for d in "$WORK"/snap/*/; do
    t=$(basename "$d")
    pyt=(); rst=()
    # warm-up run of each (not counted)
    for kind in warm count; do
        for i in $(seq 1 $RUNS); do
            [ "$kind" = warm ] && [ "$i" -gt 1 ] && break
            rm -rf "$B/decomp/asm"; cp -r "$d/asm" "$B/decomp/asm"
            s=$(date +%s%N); (cd "$B/decomp" && $PY "tools/$t.py" >/dev/null 2>&1); e=$(date +%s%N)
            [ "$kind" = count ] && pyt+=($(( (e-s)/1000000 )))
            rm -rf "$B/decomp/asm"; cp -r "$d/asm" "$B/decomp/asm"
            s=$(date +%s%N); (cd "$B/decomp" && "$RB" "$t" >/dev/null 2>&1); e=$(date +%s%N)
            [ "$kind" = count ] && rst+=($(( (e-s)/1000000 )))
        done
    done
    pm=$(printf "%s\n" "${pyt[@]}" | median); rm_=$(printf "%s\n" "${rst[@]}" | median)
    printf "%-24s %10s %10s %7sx\n" "$t" "$pm" "$rm_" "$(awk "BEGIN{printf \"%.1f\", $pm/($rm_>0?$rm_:1)}")"
done
# coverage on the committed tree is separate (see rust-port-r2.md)
