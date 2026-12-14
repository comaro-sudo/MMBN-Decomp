#!/usr/bin/env bash
# R-2 identity check: run regen.sh's emit phase twice from the same post-disasm state, once
# with the Python emitters and once with the Rust ports (mmbn-emit), and diff the asm tree after
# every single step. Also snapshots each ported emitter's input for the benchmark.
#
#   rust-port-r2-check.sh BASE_DIR WORK_DIR RUST_BIN
#
# BASE_DIR  a directory holding decomp/ and roms/ after disasm.py + merge_bm.py (not touched)
# WORK_DIR  scratch directory (created; holds py/, rs/, snap/ and the logs)
# RUST_BIN  path of the release mmbn-emit binary
# Run it in WSL. It never touches the repo.
set -uo pipefail
BASE=$1; WORK=$2; RB=$3
PY=${PY:-$HOME/.venvs/mmbn4-decomp/bin/python}
RUST=" emit_spawn_lists emit_cutscenes emit_map_scripts emit_cutscene_scripts emit_ptr_tables emit_npc_scripts emit_desc_tables emit_versioned_npcs emit_script_gaps "
rm -rf "$WORK"; mkdir -p "$WORK/snap"
cp -r "$BASE" "$WORK/py"; cp -r "$BASE" "$WORK/rs"
LOG="$WORK/steps.tsv"; : > "$LOG"
fail=0

step() {  # step <tool> <pass>
    local t=$1 pass=$2 s m e
    s=$(date +%s%N)
    (cd "$WORK/py/decomp" && $PY "tools/$t.py" > "$WORK/py.out" 2>&1)
    m=$(date +%s%N)
    if [[ "$RUST" == *" $t "* ]]; then
        if [ "$pass" = 1 ] && [ ! -d "$WORK/snap/$t" ]; then
            # input snapshot = the state before this emitter first ran (py tree already ran it, so
            # use the rs tree, which is still at the pre-state)
            mkdir -p "$WORK/snap/$t"; cp -r "$WORK/rs/decomp/asm" "$WORK/snap/$t/asm"
        fi
        (cd "$WORK/rs/decomp" && "$RB" "$t" > "$WORK/rs.out" 2>&1)
        e=$(date +%s%N)
        if ! cmp -s "$WORK/py.out" "$WORK/rs.out"; then echo "STDOUT DIFF $t pass $pass"; fail=1; diff "$WORK/py.out" "$WORK/rs.out" | head -5; fi
        printf "%s\t%s\t%d\t%d\n" "$t" "$pass" $(( (m-s)/1000000 )) $(( (e-m)/1000000 )) >> "$LOG"
    else
        rm -rf "$WORK/rs/decomp/asm"; cp -r "$WORK/py/decomp/asm" "$WORK/rs/decomp/asm"
    fi
    if ! diff -rq "$WORK/py/decomp/asm" "$WORK/rs/decomp/asm" > "$WORK/d.txt"; then
        echo "TREE DIFF after $t pass $pass:"; head -5 "$WORK/d.txt"; fail=1
    fi
}

for pass in 1 2 3 4; do
    before=$(cat "$WORK"/py/decomp/asm/*.s | md5sum)
    for t in emit_spawn_lists emit_cutscenes emit_map_scripts emit_cutscene_scripts \
             emit_ptr_tables emit_npc_scripts emit_desc_tables emit_versioned_npcs; do
        echo "== pass $pass: $t"; step "$t" "$pass"
    done
    [ "$(cat "$WORK"/py/decomp/asm/*.s | md5sum)" = "$before" ] && break
done
for t in emit_enemy_held_chips emit_formations emit_chip_code_lists emit_event_spawns \
         emit_flag_props emit_u16_curves emit_spawn_records emit_font_widths emit_ncp_shapes \
         emit_field_layouts emit_u16_rows emit_sine_table emit_map_event_points \
         emit_prop_sprites emit_ncp_programs emit_hp_links emit_warps emit_encounters \
         emit_coll_masks emit_navi_wait emit_drop_picks emit_spawn_spots emit_fire_params emit_shop_rows \
         emit_folder_templates emit_follower_paths emit_roam_scripts emit_marker_paths emit_script_gaps; do
    [ -f "$WORK/py/decomp/tools/$t.py" ] || continue
    echo "== $t"; step "$t" 1
done
echo "FINAL tree diff:"; diff -r -x __pycache__ "$WORK/py/decomp" "$WORK/rs/decomp" > "$WORK/final.diff" && echo "  identical (diff -r empty)" || { echo "  DIFFERENT"; head "$WORK/final.diff"; fail=1; }
echo "fail=$fail"
